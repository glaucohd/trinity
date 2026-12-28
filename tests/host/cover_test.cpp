#include "fixtures.hpp"
#include "domain/rom_header.hpp"
#include "infrastructure/storage/cover_file.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace trinity;

void testCovers() {
    const char* path = "build/test.cover";
    const auto write = [path](const char* magic, std::size_t size) {
        std::FILE* file = std::fopen(path, "wb");
        const std::vector<char> body(size, 7);
        std::fwrite(magic, 1, 4, file);
        std::fwrite(body.data(), 1, body.size(), file);
        std::fclose(file);
    };
    write("LTC1", 0x20000);
    assert(readCover(path).size() == 0x20000 && readCover(path)[9] == 7);
    write("LTC1", 0x20001);
    assert(readCover(path).empty());
    write("LTC1", 100);
    assert(readCover(path).empty());
    write("NOPE", 0x20000);
    assert(readCover(path).empty() && readCover("build/missing.cover").empty());

    // The half: a ramp to the right and another down, and each point is the average of the four under it.
    std::vector<std::uint8_t> rgb(256 * 256 * 3), file(kCoverFileSize);
    for (int i = 0; i < 256 * 256; ++i) rgb[i * 3] = i % 256, rgb[i * 3 + 1] = i / 256, rgb[i * 3 + 2] = 255;
    assert(makeCover(rgb.data(), 256, 256, file.data()));
    std::vector<std::uint8_t> pixels(file.begin() + 4, file.end());
    const std::vector<std::uint8_t> whole = pixels;
    addHalf(pixels);
    assert(pixels.size() == kCoverWithHalf && std::equal(whole.begin(), whole.end(), pixels.begin()));
    const auto read = [&](std::size_t start, int side, int x, int y) {
        std::size_t at = (y / 8 * (side / 8) + x / 8) * 64;
        for (int bit = 0; bit < 3; ++bit) at |= (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
        return pixels[start + at * 2] | pixels[start + at * 2 + 1] << 8;
    };
    for (int y = 0; y < 128; ++y) {
        for (int x = 0; x < 128; ++x) {
            int r = 2, g = 2;
            for (int i = 0; i < 4; ++i) {
                const int from = read(0, 256, x * 2 + i % 2, y * 2 + i / 2);
                r += from >> 11, g += from >> 5 & 63;
            }
            assert(read(whole.size(), 128, x, y) == (r / 4 << 11 | g / 4 << 5 | 31));
        }
    }
    std::vector<std::uint8_t> none;
    addHalf(none);
    assert(none.empty());
    std::puts("Covers: exact files only, and their half passed");
}
