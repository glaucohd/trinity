#include <sys/stat.h>
#include <unistd.h>

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

#include "domain/box_name.hpp"
#include "infrastructure/storage/cover_file.hpp"

using namespace trinity;

void testCoverDownload() {
    std::ifstream input("assets/data/boxes.txt");
    const std::string table((std::istreambuf_iterator<char>(input)), {});
    assert(findBoxName(table, "AGB-BPRE") == "Pokemon - FireRed Version (USA, Europe)");
    assert(findBoxName(table, "AGB-0000").empty());  // homemade games share it
    assert(findBoxName(table, "AGB-ZZZZ").empty() && findBoxName(table, "NTR-BPRE").empty() && findBoxName(table, "").empty());
    std::istringstream lines(table);
    std::string previous;
    for (std::string line; std::getline(lines, line); previous = line.substr(0, 4)) {  // sorted, and every one is found
        assert(previous < line.substr(0, 4) && findBoxName(table, "AGB-" + line.substr(0, 4)) == line.substr(5));
    }
    assert(findBoxName("AAAA|One\nBBBB|Two", "AGB-BBBB") == "Two" && findBoxName("AAAA", "AGB-AAAA").empty());

    // Left half red, right half blue, one green pixel's worth in the top left corner.
    const int side = 512;
    std::vector<std::uint8_t> rgb(side * side * 3);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) rgb[(y * side + x) * 3 + (x < 2 && y < 2 ? 1 : x < side / 2 ? 0 : 2)] = 255;
    }
    std::vector<std::uint8_t> file(kCoverFileSize), other(kCoverFileSize);
    const auto fits = [&](int width, int height) { return makeCover(rgb.data(), width, height, other.data()); };
    assert(makeCover(rgb.data(), side, side, file.data()));
    const auto at = [&](int index) { return file[4 + index * 2] | file[5 + index * 2] << 8; };
    assert(at(0) == 0x07E0 && at(1) == 0xF800 && at(2) == 0xF800);
    assert(at(15 * 64 + 63) == 0xF800 && at(16 * 64) == 0x001F && at(256 * 256 - 1) == 0x001F);
    assert(fits(200, 190) && fits(511, 500));
    assert(!fits(512, 250) && !fits(16, 16));
    assert(fits(512, 256));  // 64 black rows, the picture, 64 black rows
    const auto wide = [&](int index) { return other[4 + index * 2] | other[5 + index * 2] << 8; };
    assert(wide(0) == 0 && wide(8 * 32 * 64) == 0x07E0 && wide(8 * 32 * 64 + 1) == 0xF800 && wide(256 * 256 - 1) == 0);

    char folder[] = "/tmp/trinity-cover-XXXXXX";
    assert(mkdtemp(folder));
    const std::string path = std::string(folder) + "/AGB-TEST.cover";
    assert(writeCover(path, file.data()));
    assert(readCover(path) == std::vector<std::uint8_t>(file.begin() + 4, file.end()));
    assert(!writeCover(path, file.data()));  // what is there stays
    struct stat info{};
    assert(stat((path + ".part").c_str(), &info) != 0);
    assert(!writeCover(std::string(folder) + "/none/x.cover", file.data()));
    std::remove(path.c_str());
    rmdir(folder);
    std::puts("Cover download: names, pixels and files passed");
}
