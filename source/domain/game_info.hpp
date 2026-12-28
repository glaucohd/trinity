#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace trinity {

// What the built-in table knows about a game. A field it does not know is empty.
struct GameInfo {
    std::string year;
    std::string players;  // most at once
    std::string genre;
    std::string developer;
};

// The table is assets/data/games.txt: one "BPRE|2004|5|RPG|Game Freak" per line, sorted. The code is a GameEntry's: "AGB-BPRE".
std::optional<GameInfo> findGameInfo(std::string_view table, std::string_view code);

// The table has the genres in Portuguese. This is the one to show.
std::string genreName(const std::string& genre);

}  // namespace trinity
