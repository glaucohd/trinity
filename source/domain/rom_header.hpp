#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "domain/game_entry.hpp"

namespace trinity {

constexpr std::size_t kGbaHeaderSize = 0xC0;
constexpr std::size_t kNdsHeaderSize = 0x200;

// Game code printed on the cartridge, such as "AGB-BZME". Empty if the header has none.
std::string romCode(Platform platform, const std::uint8_t* data, std::size_t size);
Availability checkRomHeader(Platform platform, const std::uint8_t* data, std::size_t size);

}  // namespace trinity
