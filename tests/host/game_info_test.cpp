#include "fixtures.hpp"
#include "domain/game_info.hpp"
#include "domain/language.hpp"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

#include "infrastructure/storage/save_probe.hpp"

using namespace trinity;

void testGameInfo() {
    std::ifstream file("assets/data/games.txt");
    const std::string table{std::istreambuf_iterator<char>(file), {}};
    const auto fireRed = findGameInfo(table, "AGB-BPRE");
    assert(fireRed && fireRed->year == "2004" && fireRed->players == "5" && fireRed->genre == "RPG" && fireRed->developer == "Game Freak");
    assert(!findGameInfo(table, "") && !findGameInfo(table, "AGB-") && !findGameInfo(table, "NTR-BPRE") && !findGameInfo("", "AGB-BPRE"));
    std::istringstream lines(table);
    std::string previous;
    for (std::string line; std::getline(lines, line);) {  // every genre in use has an English name
        const std::string code = line.substr(0, 4);
        assert(previous < code && findGameInfo(table, "AGB-" + code)->year == findGameInfo(line, "AGB-" + code)->year);  // sorted, and every one is found
        previous = code;
        const std::string genre = findGameInfo(line, "AGB-" + line.substr(0, 4))->genre;
        const bool same = genre.empty() || genre == "RPG" || genre == "Pinball" || genre == "Casual";
        assert((genreName(genre) == genre) == same);
        language = Language::Portuguese;
        assert(genreName(genre) == genre);
        language = Language::English;
    }
    const auto last = findGameInfo("AAAA|||Luta|\nBBBB|2001||", "AGB-BBBB");  // cut short, without a last line break
    assert(last && last->year == "2001" && last->players.empty() && last->genre.empty() && last->developer.empty());
    assert(findGameInfo("AAAA", "AGB-AAAA") == std::nullopt);

    const std::string folder = "build/test-saves";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    std::ofstream(folder + "/A.b.sav") << "x";
    std::ofstream(folder + "/Empty.sav").flush();
    assert((savedNames(folder) == std::set<std::string>{"A.b", "Empty"}) && savedNames(folder + "/none").empty());
    fixtures::writeFile(folder + "/A.b.sav.trinity-bak", "older");
    fixtures::writeFile(folder + "/A.b.c.sav", "of another game");
    assert(hasSaveFiles(folder, "sdmc:/roms/gba/A.b.gba") && !hasSaveFiles(folder, "sdmc:/roms/gba/Never.gba"));
    assert(eraseSave(folder, "sdmc:/roms/gba/A.b.gba"));
    assert(!std::filesystem::exists(folder + "/A.b.sav.trinity-bak") && fixtures::readFile(folder + "/A.b.c.sav") == "of another game");
    assert(!hasSaveFiles(folder, "sdmc:/roms/gba/A.b.gba"));
    assert(eraseSave(folder, "sdmc:/roms/gba/A.b.gba") && eraseSave(folder + "/none", "sdmc:/roms/gba/A.b.gba"));
    std::filesystem::remove_all(folder);
    std::puts("Game info: table, unknown codes and saves passed");
}
