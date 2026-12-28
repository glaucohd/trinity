#pragma once

#include <string_view>

namespace trinity {

// Name of a game's box art in the libretro-thumbnails repository, without ".png"; empty if there is none.
// The table is assets/data/boxes.txt: one "BPRE|Pokemon - FireRed Version (USA, Europe)" per line, sorted. The code is a
// GameEntry's: "AGB-BPRE".
std::string_view findBoxName(std::string_view table, std::string_view code);

}  // namespace trinity
