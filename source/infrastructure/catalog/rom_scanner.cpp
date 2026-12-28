#include "infrastructure/catalog/rom_scanner.hpp"

#include <cerrno>
#include <cstdio>
#include <deque>
#include <dirent.h>
#include <set>
#include <sys/stat.h>
#include <utility>

#include "domain/rom_header.hpp"

namespace trinity {

std::string normalizePath(const std::string& path) {
    if (path.find('\0') != std::string::npos) return {};
    const bool sd = path.compare(0, 6, "sdmc:/") == 0;
    if (!sd && (path.empty() || path.front() != '/')) return {};
    std::string result = sd ? "sdmc:/" : "/";
    std::size_t start = result.size();
    while (start < path.size()) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end - start);
        if (part == "..") return {};
        if (!part.empty() && part != ".") {
            if (result.back() != '/') result += '/';
            result += part;
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return result;
}

namespace {
constexpr unsigned kMaxDepth = 8;
constexpr int kNamesPerItem = 8;  // a name costs far less than reading a file

struct Folder {
    std::string path;
    unsigned depth;
};

bool inspect(const std::string& path, struct stat& info) {
#ifdef __3DS__
    // The SD filesystem is FAT and has no symbolic links.
    return stat(path.c_str(), &info) == 0;
#else
    return lstat(path.c_str(), &info) == 0;
#endif
}

DIR* openFolder(const std::string& path) {
#ifndef __3DS__
    // Check ancestors too: lstat on the last component alone would follow parent links.
    std::size_t end = 0;
    do {
        end = path.find('/', end + 1);
        struct stat info{};
        if (!inspect(path.substr(0, end), info) || !S_ISDIR(info.st_mode)) return nullptr;
    } while (end != std::string::npos);
#endif
    return opendir(path.c_str());
}

Availability readHeader(const std::string& path, Platform platform, std::string& code) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return Availability::Invalid;
    std::uint8_t bytes[kNdsHeaderSize];
    const auto size = platform == Platform::Gba ? kGbaHeaderSize : kNdsHeaderSize;
    // Avoid stdio reading ahead into the ROM body.
    char buffer[kNdsHeaderSize];
    const bool ok = std::setvbuf(file, buffer, _IOFBF, size) == 0 &&
                    std::fread(bytes, 1, size, file) == size && !std::ferror(file);
    if (std::fclose(file) != 0 || !ok) return Availability::Invalid;
    code = romCode(platform, bytes, size);
    return checkRomHeader(platform, bytes, size);
}

bool romName(const std::string& name) {
    if (name.size() <= 4) return false;
    auto ext = name.substr(name.size() - 4);
    for (char& c : ext) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return ext == ".gba" || ext == ".nds";
}

std::string folderKey(std::string path) {
#ifdef __3DS__
    if (path.front() == '/') path.insert(0, "sdmc:");
    for (char& c : path) {
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
#endif
    return path;
}
}  // namespace

struct RomScanner::State {
    ScanProgress progress;
    std::set<std::string> roots;
    std::set<std::string> known;
    std::set<std::string> found;
    std::deque<Folder> pending;
    DIR* dir = nullptr;
    struct Name {
        std::string text;
        bool maybeFolder;
    };
    std::deque<Name> names;  // of the first pending folder, still to visit
    bool listedAll = false;         // of that folder

    // Every name first, so that the player can be told how many games there are to read.
    void list(const std::string& folder, const std::string& name, unsigned char type) {
        const bool isFolder = type == DT_DIR;
        if (name.empty() || name.front() == '.') return;
        if (type == DT_REG && !romName(name)) return;  // a picture, a text: no need to ask the card about it
        if (!isFolder && romName(name)) {
            ++progress.listed;
            const auto path = folder + (folder.back() == '/' ? "" : "/") + name;
            for (const char* platform : {"gba:", "nds:"}) {
                const std::string id = platform + path;
                if (type != DT_REG || !known.count(id)) continue;
                found.insert(id);
                ++progress.files;
                return;
            }
            ++progress.fresh;
        }
        names.push_back({name, type != DT_REG});
    }

    ~State() {
        if (dir) closedir(dir);
    }

    void visit(const Folder& folder, const std::string& name, bool maybeFolder, std::vector<GameEntry>& games) {
        auto path = folder.path + (folder.path.back() == '/' ? "" : "/") + name;
        struct stat info{};
        const bool there = inspect(path, info);
        if (there && S_ISDIR(info.st_mode)) {
            // An explicitly configured subfolder gets its own full depth budget.
            if (folder.depth < kMaxDepth && !roots.count(folderKey(path))) {
                pending.push_back({std::move(path), folder.depth + 1});
            }
            return;
        }
        if (!there && (maybeFolder || !romName(name))) {  // there may be games inside
            progress.unreadable = true;
            return;
        }
        if ((there && !S_ISREG(info.st_mode)) || !romName(name)) return;
        auto ext = name.substr(name.size() - 4);
        for (char& c : ext) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        }

        GameEntry game;
        game.platform = ext == ".gba" ? Platform::Gba : Platform::Nds;
        game.id = (ext == ".gba" ? "gba:" : "nds:") + path;
        game.path = std::move(path);
        game.displayName = name.substr(0, name.size() - 4);
        game.availability = there ? readHeader(game.path, game.platform, game.code) : Availability::Invalid;
        found.insert(game.id);
        games.push_back(std::move(game));
        ++progress.files;
    }
};

RomScanner::RomScanner(std::vector<std::string> folders, std::set<std::string> known) : state_(std::make_unique<State>()) {
    state_->known = std::move(known);
    for (const auto& folder : folders) {
        auto path = normalizePath(folder);
        if (path.empty()) {
            state_->progress.errors.push_back(folder);
        } else if (state_->roots.insert(folderKey(path)).second) {
            state_->pending.push_back({std::move(path), 0});
        }
    }
    state_->progress.done = state_->pending.empty();
}

RomScanner::~RomScanner() = default;

std::vector<GameEntry> RomScanner::step(std::size_t maxItems) {
    auto& s = *state_;
    std::vector<GameEntry> games;
    for (std::size_t i = 0; i < maxItems && !s.pending.empty(); ++i) {
        const auto& folder = s.pending.front();
        if (s.listedAll) {
            if (!s.names.empty()) {
                const State::Name name = std::move(s.names.front());
                s.names.pop_front();
                s.visit(folder, name.text, name.maybeFolder, games);
            }
            if (s.names.empty()) {
                s.listedAll = false;
                s.pending.pop_front();
            }
            continue;
        }
        if (!s.dir) {
            errno = 0;
            s.dir = openFolder(folder.path);
            if (!s.dir) {
                if (errno != ENOENT) s.progress.unreadable = true;
                s.progress.errors.push_back(folder.path);
                s.pending.pop_front();
            }
            continue;
        }
        for (int count = 0; count < kNamesPerItem; ++count) {
            errno = 0;
            if (const auto* item = readdir(s.dir)) {
                s.list(folder.path, item->d_name, item->d_type);
                continue;
            }
            bool failed = errno != 0;
#ifdef __3DS__
            // libctru archive_dirnext also uses ENOENT to signal end of directory.
            if (errno == ENOENT) failed = false;
#endif
            if (closedir(s.dir) != 0 || failed) {
                s.progress.errors.push_back(folder.path);
                s.progress.unreadable = true;
            }
            s.dir = nullptr;
            s.listedAll = true;
            break;
        }
    }
    s.progress.done = s.pending.empty();
    return games;
}

const ScanProgress& RomScanner::progress() const { return state_->progress; }

const std::set<std::string>& RomScanner::found() const { return state_->found; }

}  // namespace trinity
