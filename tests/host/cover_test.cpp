#include "fixtures.hpp"
#include "domain/rom_header.hpp"
#include "infrastructure/storage/cover_file.hpp"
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
    std::puts("Covers: exact files only passed");
}
