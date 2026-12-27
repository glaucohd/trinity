#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace trinity {

enum class ConsoleModel { Old3ds, Old3dsXl, New3ds, Old2ds, New3dsXl, New2dsXl };
enum class Region { Japan, Americas, Europe, Australia, China, Korea, Taiwan };

// An empty field means the console did not answer, never a guess.
struct ConsoleInfo {
    std::optional<ConsoleModel> model;
    std::optional<Region> region;
    std::optional<std::string> systemVersion;
    std::optional<std::uint32_t> lumaVersion;  // packed: major << 24 | minor << 16 | build << 8
    std::optional<bool> lumaOnSd;
};

std::optional<ConsoleModel> modelFromRaw(std::uint8_t raw);
std::optional<Region> regionFromRaw(std::uint8_t raw);

std::string describe(const std::optional<ConsoleModel>& model);
std::string describe(const std::optional<Region>& region);
std::string describeLuma(const ConsoleInfo& info);

}  // namespace trinity
