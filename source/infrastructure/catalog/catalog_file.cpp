#include "infrastructure/catalog/catalog_file.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <sys/stat.h>
#include <utility>

#include "infrastructure/storage/whole_file.hpp"

namespace trinity {

namespace {
constexpr long kLargest = 2 * 1024 * 1024;
constexpr std::string_view kFirstLine = "catalog=1";

std::string readAll(const std::string& path) {
    struct stat info{};
    if (stat(path.c_str(), &info) != 0 || info.st_size <= 0 || info.st_size > kLargest) return {};
    std::string bytes(info.st_size, '\0');
    return readStart(path.c_str(), bytes.data(), bytes.size()) == info.st_size ? bytes : std::string();
}

std::string_view nextLine(std::string_view& input) {
    const auto end = input.find('\n');
    const auto line = input.substr(0, end);
    input.remove_prefix(end == input.npos ? input.size() : end + 1);
    return line;
}

std::string encode(const std::vector<const GameEntry*>& games) {
    std::string bytes(kFirstLine);
    bytes += '\n';
    std::size_t count = 0;
    for (const GameEntry* game : games) {
        const bool readable = game->availability == Availability::PendingValidation || game->availability == Availability::Suspicious;
        if (!readable || (game->path + game->code).find_first_of("\t\r\n\0", 0, 4) != std::string::npos) continue;
        bytes += game->platform == Platform::Gba ? "gba\t" : "nds\t";
        bytes += game->availability == Availability::Suspicious ? "?\t" : "ok\t";
        bytes += game->code + '\t' + game->path + '\n';
        ++count;
    }
    return bytes + "end=" + std::to_string(count) + '\n';
}
}  // namespace

std::vector<GameEntry> loadCatalog(const std::string& path) {
    const std::string bytes = readAll(path);
    std::string_view rest = bytes;
    if (nextLine(rest) != kFirstLine || bytes.find('\0') != bytes.npos) return {};
    std::vector<GameEntry> games;
    while (!rest.empty()) {
        std::string_view line = nextLine(rest);
        // The last line tells how many there are: without it the file was cut short.
        if (line.substr(0, 4) == "end=") return rest.empty() && line.substr(4) == std::to_string(games.size()) ? games : std::vector<GameEntry>();
        std::string_view parts[4];
        for (int i = 0; i < 4; ++i) {
            const auto tab = i < 3 ? line.find('\t') : line.size();
            if (tab == line.npos) return {};
            parts[i] = line.substr(0, tab);
            line.remove_prefix(i < 3 ? tab + 1 : tab);
        }
        const auto [platform, state, code, file] = parts;
        const auto name = file.substr(file.rfind('/') + 1);  // the whole of it without a '/'
        if ((platform != "gba" && platform != "nds") || (state != "ok" && state != "?") || name.size() <= 4) return {};
        std::string extension(name.substr(name.size() - 3));
        for (char& c : extension) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        }
        const std::string_view maker = platform == "gba" ? "AGB-" : "NTR-";
        if (extension != platform || name[name.size() - 4] != '.' || (!code.empty() && (code.size() != 8 || code.substr(0, 4) != maker))) return {};
        for (const char c : code.substr(std::min<std::size_t>(4, code.size()))) {
            if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9')) return {};
        }
        GameEntry game;
        game.platform = platform == "gba" ? Platform::Gba : Platform::Nds;
        game.id = std::string(platform) + ':' + std::string(file);
        game.path = file;
        game.displayName = name.substr(0, name.size() - 4);
        game.availability = state == "?" ? Availability::Suspicious : Availability::PendingValidation;
        game.code = code;
        games.push_back(std::move(game));
    }
    return {};
}

bool saveCatalog(const std::string& path, const std::vector<const GameEntry*>& games) {
    const std::string bytes = encode(games);
    if (readAll(path) == bytes) return true;
    const std::string part = path + ".part";
    std::FILE* file = std::fopen(part.c_str(), "wb");
    if (!file) return false;
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    // The card has no replacing rename. Losing the file between the two only costs a full scan.
    if (std::fclose(file) == 0 && written && (std::remove(path.c_str()), std::rename(part.c_str(), path.c_str()) == 0)) return true;
    std::remove(part.c_str());
    return false;
}

}  // namespace trinity
