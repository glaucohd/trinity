#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace trinity {

// Pixels of a cover made by tools/covers/make_cover.py: "LTC1", then 256 x 256 RGB565 in GPU tile order.
// Empty if the file is missing or is not exactly that.
std::vector<std::uint8_t> readCover(const std::string& path);

// Adds the same picture at half the size, 128 x 128, right after the pixels of readCover: the GPU skips pixels when it
// draws the whole one much smaller, and small letters break. Leaves anything else as it is.
void addHalf(std::vector<std::uint8_t>& pixels);
constexpr std::size_t kCoverWithHalf = 256 * 256 * 2 * 5 / 4;

// Almost square, as the front of a GBA box is, and not tiny.
bool boxShaped(int width, int height);

// The same file from a picture: 3 bytes per pixel, rows from the top. `file` has room for kCoverFileSize. False
// if it is not boxShaped.
constexpr std::size_t kCoverFileSize = 4 + 256 * 256 * 2;
bool makeCover(const std::uint8_t* rgb, int width, int height, std::uint8_t* file);

// Leaves the finished file at `path`, or nothing. Never replaces one that is there.
bool writeCover(const std::string& path, const std::uint8_t* file);

}  // namespace trinity
