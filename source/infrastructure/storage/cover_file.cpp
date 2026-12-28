#include "infrastructure/storage/cover_file.hpp"

#include <sys/stat.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include "infrastructure/storage/whole_file.hpp"

namespace trinity {

std::vector<std::uint8_t> readCover(const std::string& path) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(kCoverWithHalf);  // once: addHalf needs no more
    bytes.resize(kCoverFileSize + 1);  // one more, to notice a longer file
    if (readStart(path.c_str(), bytes.data(), bytes.size()) != static_cast<long>(kCoverFileSize) ||
        std::memcmp(bytes.data(), "LTC1", 4) != 0) return {};
    bytes.pop_back();
    bytes.erase(bytes.begin(), bytes.begin() + 4);
    return bytes;
}

void addHalf(std::vector<std::uint8_t>& pixels) {
    constexpr std::size_t kSide = 256, kTiles = kSide / 8, kWhole = kSide * kSide * 2;
    if (pixels.size() != kWhole) return;
    pixels.resize(kCoverWithHalf);
    // In Z order each four pixels in a row are a square of 2 x 2, and each tile becomes a quarter of a new one.
    for (std::size_t tile = 0; tile < kTiles * kTiles; ++tile) {
        const std::size_t x = tile % kTiles, y = tile / kTiles;
        const std::size_t to = (y / 2 * (kTiles / 2) + x / 2) * 64 + (y % 2 * 2 + x % 2) * 16;
        for (std::size_t square = 0; square < 16; ++square) {
            unsigned r = 2, g = 2, b = 2;  // rounds to the nearest
            for (std::size_t i = 0; i < 4; ++i) {
                const std::size_t at = (tile * 64 + square * 4 + i) * 2;
                const unsigned color = pixels[at] | pixels[at + 1] << 8;
                r += color >> 11, g += color >> 5 & 63, b += color & 31;
            }
            const unsigned color = r / 4 << 11 | g / 4 << 5 | b / 4;
            pixels[kWhole + (to + square) * 2] = color & 255;
            pixels[kWhole + (to + square) * 2 + 1] = color >> 8;
        }
    }
}

bool boxShaped(int width, int height) {
    return width >= 32 && height >= 32 && width <= height * 2 && height <= width * 2;
}

bool makeCover(const std::uint8_t* rgb, int width, int height, std::uint8_t* file) {
    constexpr int kSide = 256;
    if (!boxShaped(width, height)) return false;
    // GBA boxes are square: a small difference is a loose crop. The wide Japanese ones get black bars instead.
    const bool square = width * 100 >= height * 85 && width * 100 <= height * 118;
    const int longest = std::max(width, height);
    const int wide = square ? kSide : kSide * width / longest, high = square ? kSide : kSide * height / longest;
    const int fromLeft = (kSide - wide) / 2, fromTop = (kSide - high) / 2;
    std::memset(file, 0, kCoverFileSize);
    std::memcpy(file, "LTC1", 4);
    for (int row = 0; row < high; ++row) {
        const int y = fromTop + row, top = row * height / high, bottom = std::max(top + 1, (row + 1) * height / high);
        for (int column = 0; column < wide; ++column) {
            const int x = fromLeft + column, left = column * width / wide, right = std::max(left + 1, (column + 1) * width / wide);
            unsigned sum[3] = {};
            for (int line = top; line < bottom; ++line) {
                const std::uint8_t* pixel = rgb + (static_cast<std::size_t>(line) * width + left) * 3;
                for (int i = left; i < right; ++i, pixel += 3) {
                    for (int c = 0; c < 3; ++c) sum[c] += pixel[c];
                }
            }
            const unsigned count = (bottom - top) * (right - left);
            const unsigned r = sum[0] / count, g = sum[1] / count, b = sum[2] / count;
            const unsigned color = r >> 3 << 11 | g >> 2 << 5 | b >> 3;
            unsigned at = (y / 8 * (kSide / 8) + x / 8) * 64;  // tiles of 8 x 8, each in Z order
            for (int bit = 0; bit < 3; ++bit) at |= (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
            file[4 + at * 2] = color & 255;
            file[5 + at * 2] = color >> 8;
        }
    }
    return true;
}

bool writeCover(const std::string& path, const std::uint8_t* file) {
    struct stat info{};
    if (stat(path.c_str(), &info) == 0 || errno != ENOENT) return false;
    const std::string part = path + ".part";
    std::FILE* out = std::fopen(part.c_str(), "wb");
    if (!out) return false;
    const bool written = std::fwrite(file, 1, kCoverFileSize, out) == kCoverFileSize;
    if (std::fclose(out) == 0 && written && std::rename(part.c_str(), path.c_str()) == 0) return true;
    std::remove(part.c_str());
    return false;
}

}  // namespace trinity
