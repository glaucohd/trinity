#include "application/library.hpp"

#include <cassert>
#include <cstdio>

using namespace trinity;

void testLibrary() {
    Library library;
    assert(library.query({}).empty());
    assert(!library.toggleFavorite("missing"));
    library.setFavorites({"z", "gone", "z"});
    library.upsert({"z", Platform::Nds, "Alpha", "/Alpha.nds"});
    library.upsert({"b", Platform::Gba, "aLPHa", "/aLPHa.gba"});
    library.upsert({"c", Platform::Gba, "Alphabet", "/Alphabet.gba"});
    library.upsert({"a", Platform::Gba, "Ação", "/Ação.gba", Availability::Invalid, true});
    library.upsert({"d", Platform::Nds, "bETA", ""});
    assert(library.count(Platform::Nds) == 2 && library.count(Platform::Gba) == 3);
    assert(!library.find("gone") && !library.toggleFavorite("gone"));
    assert((library.favorites() == std::vector<std::string>{"a", "gone", "z"}));
    assert(library.find("z")->favorite && !library.find("b")->favorite);
    auto all = library.query({});
    assert(all.size() == 5);
    assert(all[0]->id == "b" && all[1]->id == "z" && all[2]->id == "c");
    assert(all[3]->id == "a" && all[4]->id == "d");
    for (const auto& [name, letter] : {std::pair<const char*, char>{"The Legend of Zelda", 'T'}, {"zelda", 'Z'},
                                       {"Theme Park", 'T'}, {"Época", 'E'}, {"época", 'E'}, {"Ñu", 'N'}, {"×", '#'}, {"007", '#'}, {"", '#'}, {"\xC3", '#'}, {"ポ", '#'}}) {
        assert(indexLetter(name) == letter);
    }
    assert(library.query({Platform::Gba, false, false, "pHa"}).size() == 2);
    assert(library.query({Platform::Nds, true, false, "ALP"}).size() == 1);
    assert(library.query({Platform::Gba, true, false, "ALP"}).empty());
    assert(library.query({{}, true, false, "ação"}).size() == 1);
    assert(library.query({{}, false, false, "AÇÃO"}).empty());
    assert(library.toggleFavorite("b"));
    library.upsert({"b", Platform::Gba, "Renamed", "/b.gba"});
    assert(library.find("b")->favorite && library.find("b")->displayName == "Renamed");
    assert(library.count(Platform::Gba) == 3);
    assert(!library.toggleFavorite("b"));
    library.setFavorites({"gone"});
    assert(library.query({{}, true, false, ""}).empty());
    library.upsert({"gone", Platform::Gba, "Returned", "/gone.gba"});
    assert(library.find("gone")->favorite);
    library.upsert({"x/Zero", Platform::Gba, "Zero", "/x/Zero.gba"});
    library.upsert({"nds", Platform::Nds, "Zero", "/Zero.nds"});
    assert(!library.sharesSaveName(*library.find("x/Zero")));
    library.upsert({"y/ZERO", Platform::Gba, "ZERO", "/y/ZERO.gba"});
    library.upsert({"y/Zero 2", Platform::Gba, "Zero 2", "/y/Zero 2.gba"});
    assert(library.sharesSaveName(*library.find("x/Zero")) && library.sharesSaveName(*library.find("y/ZERO")));
    assert(!library.sharesSaveName(*library.find("y/Zero 2")));
    library.upsert({"x/Pokemon", Platform::Gba, "Pokémon", "/x/Pokémon.gba"});
    library.upsert({"y/Pokemon", Platform::Gba, "Pokèmon", "/y/Pokèmon.gba"});
    assert(!library.sharesSaveName(*library.find("x/Pokemon")));
    library.upsert({"z/Pokemon", Platform::Gba, "POKÉMON", "/z/POKÉMON.gba"});
    assert(library.sharesSaveName(*library.find("x/Pokemon")) && !library.sharesSaveName(*library.find("y/Pokemon")));

    const auto apart = [](std::vector<std::string> paths) {  // what the question about deleting the first one says
        Library repeated;
        for (const std::string& path : paths) repeated.upsert({path, Platform::Gba, "Game", path});
        return repeated.folderApart(*repeated.find(paths[0]));
    };
    assert(apart({"sdmc:/roms/Game.gba"}).empty());
    assert(apart({"sdmc:/c/USA/Nintendo/Game.gba", "sdmc:/c/EUR/Nintendo/Game.gba"}) == "USA/Nintendo");
    assert(apart({"sdmc:/c/EUR/Nintendo/Game.gba", "sdmc:/c/USA/Nintendo/Game.gba"}) == "EUR/Nintendo");
    assert(apart({"sdmc:/c/Games of the USA/Game.gba", "sdmc:/c/Games of the EUR/Game.gba"}) == "... of the USA");
    assert(apart({"sdmc:/Game.gba", "sdmc:/roms/Game.gba"}) == "/" && apart({"sdmc:/roms/Game.gba", "sdmc:/Game.gba"}) == "roms");
    assert(apart({"sdmc:/roms/Game.gba", "sdmc:/roms/gba/Game.gba"}) == "roms");
    assert(apart({"sdmc:/roms/gba/Game.gba", "sdmc:/roms/Game.gba"}) == "roms/gba");
    const std::string set = "sdmc:/Nintendo Game Boy Advance - Colecao Completa/";
    assert(apart({set + "USA/Game.gba", set + "EUR/Game.gba", "sdmc:/Outros/Game.gba"}) == "USA");
    assert(apart({"sdmc:/Outros/Game.gba", set + "USA/Game.gba", set + "EUR/Game.gba"}) == "Outros");
    assert(apart({"sdmc:/P/USA/Game.gba", "sdmc:/P/EUR/Game.gba", "sdmc:/Q/USA/Game.gba", "sdmc:/Q/EUR/Game.gba"}) == "P/USA");
    assert(apart({"Game.gba", "sdmc:/roms/Game.gba"}) == "/");  // a damaged list
    assert(apart({"/a/ççççççççx/Game.gba", "/a/ççççççççy/Game.gba"}) == "...ççççx");

    const auto window = [](std::vector<std::string> paths, std::size_t letters) {
        Library repeated;
        for (const std::string& path : paths) repeated.upsert({path, Platform::Gba, "Game", path});
        const GameEntry& first = *repeated.find(paths[0]);
        return aroundMarks(wholeFolder(first.path), repeated.foldersPart(first), letters);
    };
    const std::string wide(60, 'w');
    // Different near the start, and the same for much longer than two lines hold.
    assert(window({"sdmc:/" + wide + "/USA/" + wide + "/" + wide + "/Game.gba", "sdmc:/" + wide + "/EUR/" + wide + "/" + wide + "/Game.gba"}, 5) == "...wwww/USA/w...");
    // Three copies: apart from one near the start, from the other near the end.
    assert(window({"/P/" + wide + "/USA/Game.gba", "/Q/" + wide + "/USA/Game.gba", "/P/" + wide + "/EUR/Game.gba"}, 4) == "/P/ww...www/USA/");
    assert(window({"/roms/Game.gba", "/roms/gba/Game.gba"}, 4) == "/roms/");
    assert(window({"/a/b/Game.gba", "/a/c/Game.gba"}, 40) == "/a/b/" && wholeFolder("Game.gba") == "/");
    assert(window({"/" + wide + "çççx/Game.gba", "/" + wide + "çççy/Game.gba"}, 3) == "...ççx/");
    {   // A new copy that changes neither where the folders part nor the shared save is still another copy.
        Library repeated;
        for (const char* path : {"/roms/A/USA/Game.gba", "/roms/B/USA/Game.gba", "/else/B/USA/Game.gba"}) repeated.upsert({path, Platform::Gba, "Game", path});
        const GameEntry first = *repeated.find("/roms/A/USA/Game.gba");
        const auto marks = repeated.foldersPart(first);
        const auto twins = repeated.twins(first);
        repeated.upsert({"/else/A/USA/Game.gba", Platform::Gba, "Game", "/else/A/USA/Game.gba"});
        assert(repeated.foldersPart(first) == marks && repeated.twins(first) != twins && twins.size() == 2);
    }
    const std::size_t before = library.size();
    library.forget("gone");
    library.forget("never there");
    assert(library.size() == before - 1 && !library.find("gone"));
    library.upsert({"gone", Platform::Gba, "Returned", "/gone.gba"});
    assert(library.find("gone")->favorite);
    std::puts("Library: sorting, filters, upsert and missing favorites passed");
}
