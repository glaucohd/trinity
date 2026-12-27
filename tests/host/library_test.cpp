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
    const std::size_t before = library.size();
    library.forget("gone");
    library.forget("never there");
    assert(library.size() == before - 1 && !library.find("gone"));
    library.upsert({"gone", Platform::Gba, "Returned", "/gone.gba"});
    assert(library.find("gone")->favorite);
    std::puts("Library: sorting, filters, upsert and missing favorites passed");
}
