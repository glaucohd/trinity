#include "domain/game_info.hpp"

namespace trinity {

std::optional<GameInfo> findGameInfo(std::string_view table, std::string_view code) {
    if (code.size() != 8 || code.substr(0, 4) != "AGB-") return std::nullopt;
    code.remove_prefix(4);
    while (!table.empty()) {
        std::string_view line = table.substr(0, table.find('\n'));
        table.remove_prefix(line.size() < table.size() ? line.size() + 1 : line.size());
        if (line.substr(0, 4) != code || line.substr(4, 1) != "|") continue;
        line.remove_prefix(5);
        GameInfo info;
        for (std::string* field : {&info.year, &info.players, &info.genre, &info.developer}) {
            const std::string_view value = line.substr(0, line.find('|'));
            *field = value;
            line.remove_prefix(value.size() < line.size() ? value.size() + 1 : value.size());
        }
        return info;
    }
    return std::nullopt;
}

}  // namespace trinity
