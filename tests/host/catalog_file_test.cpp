#include "application/library.hpp"
#include "fixtures.hpp"
#include "infrastructure/catalog/catalog_file.hpp"
#include "infrastructure/catalog/rom_scanner.hpp"

using namespace trinity;
using namespace fixtures;

namespace {
std::vector<GameEntry> scanAll(RomScanner& scanner) {
    std::vector<GameEntry> games;
    while (!scanner.progress().done) {
        for (auto& game : scanner.step(4)) games.push_back(std::move(game));
    }
    return games;
}
}  // namespace

void testCatalogFile() {
    TempDir dir;
    const auto roms = makeDir(dir.path + "/roms"), file = dir.path + "/games.txt";
    assert(loadCatalog(file).empty());
    writeFile(roms + "/Pokémon.gba", std::string(0x200, 'x'));  // readable, with a wrong header
    writeFile(roms + "/Zelda.GBA", std::string(0x200, 'y'));
    writeFile(roms + "/broken.gba", "tiny");

    Library first;
    RomScanner scan({roms});
    for (auto& game : scanAll(scan)) first.upsert(std::move(game));
    assert(first.size() == 3 && scan.found().size() == 3);
    assert(saveCatalog(file, first.query({})));
    const std::string saved = readFile(file);
    assert(saveCatalog(file, first.query({})) && readFile(file) == saved && !exists(file + ".part"));

    // The next time: the readable ones at once, and only what is new gets read.
    Library second;
    std::set<std::string> known;
    for (auto& game : loadCatalog(file)) {
        const GameEntry* same = first.find(game.id);
        assert(same && same->path == game.path && same->displayName == game.displayName && same->code == game.code &&
               same->availability == game.availability && same->platform == game.platform);
        known.insert(game.id);
        second.upsert(std::move(game));
    }
    assert(second.size() == 2);
    assert(unlink((roms + "/Zelda.GBA").c_str()) == 0);
    writeFile(roms + "/New.gba", std::string(0x200, 'z'));
    second.setFavorites({"gba:" + roms + "/Zelda.GBA"});
    RomScanner again({roms}, known);
    const auto news = scanAll(again);
    assert(news.size() == 2 && again.progress().files == 3 && again.progress().listed == 3 &&
           again.progress().fresh == 2);  // the new one, and the broken one once more
    for (const auto& game : news) second.upsert(game);
    assert(second.keepOnly(again.found()) && !second.keepOnly(again.found()));
    assert(second.size() == 3 && !second.find("gba:" + roms + "/Zelda.GBA") && second.favorites().size() == 1);
    assert(saveCatalog(file, second.query({})) && loadCatalog(file).size() == 2);

    // Cut short or damaged anywhere: no list, never a wrong one.
    for (std::size_t size = 0; size + 1 < saved.size(); ++size) {
        writeFile(file, saved.substr(0, size));
        assert(loadCatalog(file).empty());
    }
    for (const char* bad : {"catalog=2\nend=0\n", "catalog=1\ngba\tok\tAGB-X\nend=1\n", "catalog=1\nend=0\nmore\n", "catalog=1\ngba\tok\t\t.gba\nend=1\n", "catalog=1\nnds\tok\t\t/a.gba\nend=1\n",
                            "catalog=1\ngba\tok\tNTR-ABCD\t/a.gba\nend=1\n", "catalog=1\ngba\tok\tAGB-/../\t/a.gba\nend=1\n"}) {
        writeFile(file, bad);
        assert(loadCatalog(file).empty());
    }
    writeFile(file, "catalog=1\ngba\tok\tAGB-ABCD\t/a.GBA\nend=1\n");
    assert(loadCatalog(file).size() == 1);

    // A known game that became a folder with games.
    assert(unlink((roms + "/New.gba").c_str()) == 0);
    writeFile(makeDir(roms + "/New.gba") + "/inside.gba", std::string(0x200, 'w'));
    RomScanner third({roms}, {"gba:" + roms + "/New.gba"});
    scanAll(third);
    assert(third.found().count("gba:" + roms + "/New.gba/inside.gba") && !third.found().count("gba:" + roms + "/New.gba"));
    assert(!saveCatalog(dir.path + "/none/games.txt", second.query({})));
    std::puts("Game list: kept, checked against the card, and damage passed");
}
