#include "infrastructure/storage/preferences.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <string_view>
#include <sys/stat.h>
#include <utility>

namespace trinity {

namespace {
constexpr std::size_t kLimit = 256 * 1024;
enum class Status { Missing, Valid, Damaged, Newer, Error };

int inspect(const std::string& path, struct stat& info) {
#ifdef __3DS__
    return stat(path.c_str(), &info);
#else
    return lstat(path.c_str(), &info);
#endif
}

bool ensureDirectory(const std::string& path, bool create) {
    if (path.empty() || path.find('\0') != std::string::npos) return false;
    std::size_t start = 0;
#ifdef __3DS__
    if (path.compare(0, 6, "sdmc:/") == 0) start = 6;
    else if (path.front() == '/') start = 1;
    else return false;
    const std::string_view relative = std::string_view(path).substr(start);
    if (relative.substr(0, relative.find('/')) != "trinity" ||
        relative.find_first_of(":\\") != relative.npos) return false;
#endif
    while (start < path.size()) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end - start);
        if (part == "..") return false;
        if (!part.empty() && part != ".") {
            const auto prefix = path.substr(0, end);
            struct stat info{};
            if (inspect(prefix, info) == 0) {
                if (!S_ISDIR(info.st_mode)) return false;
            } else {
                if (errno != ENOENT) return false;
                if (!create) return true;  // No files to inspect below a missing directory.
                if (mkdir(prefix.c_str(), 0755) != 0) return false;
            }
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return true;
}

std::string_view nextLine(std::string_view& input) {
    const auto end = input.find('\n');
    auto line = input.substr(0, end);
    input.remove_prefix(end == input.npos ? input.size() : end + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    return line;
}

Status classify(std::string_view bytes) {
    if (bytes.find('\0') != bytes.npos) return Status::Damaged;
    auto line = nextLine(bytes);
    if (line == "version=1") {
        // The last line is always "end=1": without it the file was cut short.
        while (!bytes.empty() && (bytes.back() == '\n' || bytes.back() == '\r')) bytes.remove_suffix(1);
        const bool complete = bytes == "end=1" || (bytes.size() > 6 && bytes.substr(bytes.size() - 6) == "\nend=1");
        return complete ? Status::Valid : Status::Damaged;
    }
    if (line.substr(0, 8) != "version=") return Status::Damaged;
    line.remove_prefix(8);
    if (line.empty() || line.front() == '0' || line.find_first_not_of("0123456789") != line.npos) {
        return Status::Damaged;
    }
    return Status::Newer;
}

Preferences parse(std::string_view bytes) {
    Preferences result;
    result.gbaFolders.clear();
    result.ndsFolders.clear();
    nextLine(bytes);
    while (!bytes.empty()) {
        const auto line = nextLine(bytes);
        const auto pos = line.find('=');
        if (pos == line.npos) continue;
        const auto key = line.substr(0, pos);
        const auto value = line.substr(pos + 1);
        if (key == "gba_folder") result.gbaFolders.emplace_back(value);
        else if (key == "nds_folder") result.ndsFolders.emplace_back(value);
        else if (key == "favorite") result.favorites.emplace_back(value);
        else if (key == "selected_id") result.selectedId = value;
        else if (key == "recent") result.recent.emplace_back(value);
        else if (key == "download_covers") result.downloadCovers = value != "0";
        else if (key == "language") result.language = value == "pt" ? Language::Portuguese : Language::English;
    }
    return result;
}

bool encode(const Preferences& prefs, std::string& bytes) {
    bytes = "version=1\n";
    auto append = [&](std::string_view key, const std::string& value) {
        if (value.size() > kLimit || bytes.size() + key.size() + value.size() + 1 > kLimit ||
            value.find_first_of("\r\n\0", 0, 3) != value.npos) return false;
        bytes += key;
        bytes += value;
        bytes += '\n';
        return true;
    };
    for (const auto& path : prefs.gbaFolders) if (!append("gba_folder=", path)) return false;
    for (const auto& path : prefs.ndsFolders) if (!append("nds_folder=", path)) return false;
    for (const auto& id : prefs.favorites) if (!append("favorite=", id)) return false;
    for (const auto& id : prefs.recent) if (!append("recent=", id)) return false;
    if (!prefs.downloadCovers && !append("download_covers=", "0")) return false;
    if (prefs.language == Language::Portuguese && !append("language=", "pt")) return false;
    return append("selected_id=", prefs.selectedId) && append("end=", "1");
}

struct Copy {
    std::string path;
    std::string bytes;
    Status status;

    explicit Copy(std::string name) : path(std::move(name)) { status = read(); }

    Status read() {
        struct stat info{};
        if (inspect(path, info) != 0) return errno == ENOENT ? Status::Missing : Status::Error;
        if (!S_ISREG(info.st_mode) || info.st_size < 0) return Status::Error;
        const bool tooBig = static_cast<std::uintmax_t>(info.st_size) > kLimit;
        auto* file = std::fopen(path.c_str(), "rb");
        if (!file) return Status::Error;
        if (tooBig) {  // never ours, but a newer Trinity may write more: only its first line matters
            char start[32];
            const std::size_t size = std::fread(start, 1, sizeof(start), file);
            const bool failed = std::ferror(file) != 0;
            if (std::fclose(file) != 0 || failed) return Status::Error;
            return classify({start, size}) == Status::Newer ? Status::Newer : Status::Damaged;
        }
        bytes.resize(info.st_size);
        const bool ok = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
                        std::fgetc(file) == EOF && !std::ferror(file);
        if (std::fclose(file) != 0 || !ok) return Status::Error;
        return classify(bytes);
    }

    bool preserve(const std::string& directory) {
        if (status != Status::Damaged) return status != Status::Error;
        const auto base = directory + "/preferences.damaged";
        auto target = base;
        struct stat info{};
        for (unsigned i = 1; inspect(target, info) == 0; ++i) target = base + "." + std::to_string(i);
        if (errno != ENOENT || std::rename(path.c_str(), target.c_str()) != 0) return false;
        status = Status::Missing;
        return true;
    }
};

struct Copies {
    Copy current;
    Copy backup;
    Copy temp;

    explicit Copies(const std::string& dir)
        : current(dir + "/preferences.ini"), backup(dir + "/preferences.bak"), temp(dir + "/preferences.tmp") {}

    bool newer() const {
        return current.status == Status::Newer || backup.status == Status::Newer || temp.status == Status::Newer;
    }

    bool preserveDamage(const std::string& dir) {
        return current.preserve(dir) && backup.preserve(dir) && temp.preserve(dir);
    }
};

bool writeVerified(const std::string& path, const std::string& bytes) {
    auto* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool flushed = std::fflush(file) == 0;
    if (std::fclose(file) != 0 || !flushed || !written) return false;
    const Copy check(path);
    return check.status == Status::Valid && check.bytes == bytes;
}
}  // namespace

PreferencesStore::PreferencesStore(std::string directory) : directory_(std::move(directory)) {}

LoadStatus PreferencesStore::load(Preferences& out) {
    out = Preferences{};
    if (!ensureDirectory(directory_, false)) {
        readOnly_ = true;
        return LoadStatus::Unreadable;
    }
    Copies copies(directory_);
    readOnly_ = copies.newer();
    if (readOnly_) return LoadStatus::NewerVersion;
    const bool empty = copies.current.status == Status::Missing && copies.backup.status == Status::Missing &&
                       copies.temp.status == Status::Missing;
    if (empty) return LoadStatus::Defaults;
    // A copy we could not read may still be good. Saving over it would lose it for good.
    const bool unreadable = copies.current.status == Status::Error || copies.backup.status == Status::Error ||
                            copies.temp.status == Status::Error;
    if (unreadable) readOnly_ = true;
    else copies.preserveDamage(directory_);
    for (const auto* copy : {&copies.current, &copies.backup, &copies.temp}) {
        if (copy->status != Status::Valid) continue;
        out = parse(copy->bytes);
        if (unreadable) return LoadStatus::Unreadable;
        return copy == &copies.current ? LoadStatus::Loaded : LoadStatus::Recovered;
    }
    return unreadable ? LoadStatus::Unreadable : LoadStatus::Reset;
}

bool PreferencesStore::save(const Preferences& preferences) {
    std::string bytes;
    if (readOnly_ || !encode(preferences, bytes) || !ensureDirectory(directory_, true)) return false;
    Copies copies(directory_);
    readOnly_ = copies.newer();
    if (readOnly_ || !copies.preserveDamage(directory_)) return false;

    auto& current = copies.current;
    const auto& backup = copies.backup;
    const auto& temp = copies.temp;
    // A first save may have stopped with only a verified temporary file.
    if (current.status == Status::Missing && backup.status == Status::Missing && temp.status == Status::Valid) {
        if (std::rename(temp.path.c_str(), current.path.c_str()) != 0) return false;
        current.status = Status::Valid;
    }
    if (!writeVerified(temp.path, bytes)) return false;
    // Keep the backup in place when it is the only committed copy.
    if (current.status == Status::Valid) {
        if (backup.status == Status::Valid && std::remove(backup.path.c_str()) != 0) return false;
        if (std::rename(current.path.c_str(), backup.path.c_str()) != 0) return false;
    }
    return std::rename(temp.path.c_str(), current.path.c_str()) == 0;
}

}  // namespace trinity
