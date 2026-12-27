#include "application/library.hpp"
#include "domain/rom_header.hpp"
#include "fixtures.hpp"
#include "infrastructure/catalog/rom_scanner.hpp"

#include <cstdint>
#include <map>

using namespace trinity;
using namespace fixtures;

namespace {
std::string gbaHeader() {
    std::string data(0xC0, 0);
    data[0xA0] = 1;
    data[0xB2] = static_cast<char>(0x96);
    data[0xBC] = 3;
    data[0xBD] = 0x4D;
    return data;
}

std::string ndsHeader() {
    std::string data(512, 0);
    for (int i = 0; i < 0x15E; ++i) data[i] = static_cast<char>(i);
    // Fixed CRC for the repeating 00..FF sequence, computed independently.
    data[0x15E] = 0x06;
    data[0x15F] = 0x31;
    return data;
}

void testHeaders() {
    auto header = gbaHeader();
    auto check = [&](Platform platform) {
        return checkRomHeader(platform, reinterpret_cast<const std::uint8_t*>(header.data()), header.size());
    };
    assert(check(Platform::Gba) == Availability::PendingValidation);
    header[0xA0]++;
    assert(check(Platform::Gba) == Availability::Suspicious);
    header[0xB2]--;  // Restore the checksum but break the fixed byte.
    assert(check(Platform::Gba) == Availability::Suspicious);
    header.pop_back();
    assert(check(Platform::Gba) == Availability::Invalid);
    header = ndsHeader();
    assert(check(Platform::Nds) == Availability::PendingValidation);
    header[0x160] = 1;
    assert(check(Platform::Nds) == Availability::PendingValidation);
    header[0x15D] ^= 1;
    assert(check(Platform::Nds) == Availability::Suspicious);
    header.pop_back();
    assert(check(Platform::Nds) == Availability::Invalid);
}

struct Snapshot {
    std::uint64_t hash = 14695981039346656037ULL;
    timespec modified;

    explicit Snapshot(const std::string& file) {
        for (unsigned char byte : readFile(file)) {
            hash ^= byte;
            hash *= 1099511628211ULL;
        }
        struct stat info{};
        assert(stat(file.c_str(), &info) == 0);
#ifdef __APPLE__
        modified = info.st_mtimespec;
#else
        modified = info.st_mtim;
#endif
    }

    void verify(const std::string& file) const {
        Snapshot after(file);
        assert(hash == after.hash);
        assert(modified.tv_sec == after.modified.tv_sec && modified.tv_nsec == after.modified.tv_nsec);
    }
};

void testFolders() {
    assert(normalizePath("sdmc:////./roms/./a//") == "sdmc:/roms/a");
    assert(normalizePath("/./one/..name//") == "/one/..name");
    assert(normalizePath("sdmc:/./") == "sdmc:/");
    assert(normalizePath("///") == "/");
    assert(normalizePath("relative").empty() && normalizePath("sdmc:roms").empty());
    assert(normalizePath("/one/../two").empty() && normalizePath("sdmc:/..").empty());
    assert(normalizePath(std::string("/a\0b", 4)).empty());
    assert(RomScanner({}).progress().done);

    TempDir tmp;
    const auto root = makeDir(tmp.path + "/gba");
    const auto sub = makeDir(root + "/sub");
    const auto name = std::string(185, 'a') + " ação = 1";
    const auto gba = root + "/" + name + ".GBA";
    const auto nds = sub + "/game.NdS";
    writeFile(gba, gbaHeader() + std::string(4096, 'x'));
    writeFile(nds, ndsHeader());
    const Snapshot beforeGba(gba), beforeNds(nds);
    writeFile(root + "/broken.gba", std::string(192, 0));
    writeFile(root + "/broken.nds", std::string(512, 0));
    writeFile(root + "/empty.gba", "");
    writeFile(root + "/short.nds", "abc");
    writeFile(root + "/file.nds.txt", "");
    writeFile(root + "/.hidden.nds", "");
    writeFile(makeDir(root + "/.private") + "/hidden.gba", "");
    writeFile(root + "/locked.gba", gbaHeader());
    assert(chmod((root + "/locked.gba").c_str(), 0000) == 0);
    assert(symlink(gba.c_str(), (sub + "/link.gba").c_str()) == 0);
    assert(symlink(root.c_str(), (sub + "/loop").c_str()) == 0);
    assert(symlink(root.c_str(), (tmp.path + "/alias").c_str()) == 0);
    assert(mkfifo((sub + "/pipe.gba").c_str(), 0600) == 0);

    auto nested = root;
    for (int i = 0; i < 8; ++i) nested = makeDir(nested + "/d");
    writeFile(nested + "/allowed.gba", gbaHeader());
    writeFile(makeDir(nested + "/d") + "/deep.nds", ndsHeader());

    RomScanner scanner({root, root + "//./", sub, tmp.path + "/absent", tmp.path + "/alias/sub"});
    assert(scanner.step(0).empty() && !scanner.progress().done);
    Library games;
    for (int i = 0; i < 100 && !scanner.progress().done; ++i) {
        auto found = scanner.step(1);
        assert(found.size() <= 1);
        for (auto& game : found) games.upsert(game);
    }
    assert(scanner.progress().done && scanner.step(1).empty());
    assert(scanner.progress().files == 8 && games.query({}).size() == 8);
    assert((scanner.progress().errors == std::vector<std::string>{tmp.path + "/absent", tmp.path + "/alias/sub"}));
    assert(games.find("gba:" + gba)->displayName == name);
    assert(games.find("nds:" + nds)->platform == Platform::Nds);
    assert(games.find("nds:" + nds)->availability == Availability::PendingValidation);
    assert(games.find("gba:" + nested + "/allowed.gba"));
    assert(games.find("gba:" + root + "/broken.gba")->availability == Availability::Suspicious);
    assert(games.find("nds:" + root + "/broken.nds")->availability == Availability::Suspicious);
    assert(games.find("gba:" + root + "/empty.gba")->availability == Availability::Invalid);
    assert(games.find("nds:" + root + "/short.nds")->availability == Availability::Invalid);
    if (geteuid() != 0) assert(games.find("gba:" + root + "/locked.gba")->availability == Availability::Invalid);
    beforeGba.verify(gba);
    beforeNds.verify(nds);
}

void testSdPathAndIgnoredItems() {
    TempDir tmp;
    char original[PATH_MAX];
    assert(getcwd(original, sizeof(original)));
    assert(chdir(tmp.path.c_str()) == 0);
    makeDir("sdmc:");
    makeDir("sdmc:/roms");
    for (int i = 0; i < 20; ++i) writeFile("sdmc:/roms/." + std::to_string(i) + ".nds", "");
    writeFile("sdmc:/roms/Title.nds", ndsHeader());
    RomScanner scanner({"sdmc:/roms", "sdmc:////roms/."});
    int steps = 0;
    while (!scanner.progress().done) {
        ++steps;
        assert(steps <= 30);
        for (const auto& game : scanner.step(1)) {
            assert(game.id == "nds:sdmc:/roms/Title.nds");
            assert(game.availability == Availability::PendingValidation);
        }
    }
    assert(steps >= 4 && scanner.progress().listed == 1 && scanner.progress().fresh == 1 && scanner.progress().files == 1 && scanner.progress().errors.empty());
    assert(chdir(original) == 0);
}

void testBudget() {
    TempDir temp;
    std::map<std::string, Snapshot> files;
    for (int i = 0; i < 500; ++i) {
        const auto path = temp.path + "/" + std::to_string(i) + ".gba";
        writeFile(path, gbaHeader());
        files.emplace(path, Snapshot(path));
    }
    RomScanner scanner({temp.path, temp.path});
    int steps = 0;
    while (!scanner.progress().done) {
        ++steps;
        assert(steps <= 100);
        auto games = scanner.step(7);
        assert(games.size() <= 7 && scanner.progress().files == 500 - files.size() + games.size());
        for (const auto& game : games) {
            auto found = files.find(game.path);
            assert(found != files.end());
            found->second.verify(game.path);
            files.erase(found);
        }
    }
    assert(files.empty() && steps >= 72 && scanner.progress().listed == 500 && scanner.progress().errors.empty());
    std::printf("Scanner: 500 files in %d steps of at most 7, hashes and mtimes unchanged\n", steps);
}
}  // namespace

void testScanner() {
    testHeaders();
    testFolders();
    testSdPathAndIgnoredItems();
    testBudget();
}
