#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "domain/game_entry.hpp"

namespace trinity {

struct LibraryFilter {
    std::optional<Platform> platform;
    bool favoritesOnly = false;
    bool recentOnly = false;  // the last played first, instead of sorted
    std::string search;  // case-insensitive for ASCII; empty matches everything
};

// Where a name is in the alphabet: 'A' to 'Z', without accents, or '#' for anything else.
char indexLetter(const std::string& name);

// "Metroid Fusion" for "Metroid Fusion (USA)": without the regions, languages and revisions at the end of a file name.
std::string_view withoutRegion(std::string_view name);

// "/roms/gba/" for "sdmc:/roms/gba/Game.gba".
std::string wholeFolder(const std::string& path);

// Only the `letters` bytes on each side of every mark, with "..." where something is left out.
std::string aroundMarks(const std::string& text, const std::vector<std::size_t>& marks, std::size_t letters);

// In-memory catalog. Knows nothing about files, preferences or the screen.
class Library {
public:
    // Adds or replaces by id, keeping the favorite flag.
    void upsert(GameEntry entry);
    // Forgets the games that are not in `ids`, but not that they were favorites. Returns whether there were any.
    bool keepOnly(const std::set<std::string>& ids);
    void forget(const std::string& id);  // the same for one game
    void setFavorites(const std::vector<std::string>& ids);
    bool toggleFavorite(const std::string& id);  // returns the new state; false if the id is unknown
    std::vector<std::string> favorites() const;  // sorted, includes ids that were not found

    static constexpr std::size_t kMostRecent = 10;
    void setRecent(std::vector<std::string> ids);
    void markPlayed(const std::string& id);
    const std::vector<std::string>& recent() const { return recent_; }  // last first, includes ids that were not found

    std::size_t size() const { return entries_.size(); }
    std::size_t count(Platform platform) const;
    const GameEntry* find(const std::string& id) const;
    // Another GBA file with the same name in another folder: the engine names the save after the file, so both would
    // write to the same one. The card does not tell upper from lower case.
    bool sharesSaveName(const GameEntry& game) const;
    // The folder of a game that shares its name, from where it stops being equal to the folders of the others:
    // "USA/GBA" for "/roms/USA/GBA" and "/roms/EUR/GBA". Empty if no other game has that name.
    std::string folderApart(const GameEntry& game) const;
    std::set<std::string> twins(const GameEntry& game) const;  // ids of the others of the same name
    // Where wholeFolder() of a game stops being equal to that of each other game of the same name. Sorted, once each.
    std::vector<std::size_t> foldersPart(const GameEntry& game) const;
    // Sorted by indexLetter, then by name, case-insensitive for ASCII, id as the tie-breaker. Valid until the next change.
    std::vector<const GameEntry*> query(const LibraryFilter& filter) const;
    // What to call each of them on the screen: withoutRegion(), unless that is also the name of another game.
    std::vector<std::string> titles(const std::vector<const GameEntry*>& games) const;

private:
    std::vector<GameEntry> entries_;
    std::vector<std::string> favorites_;
    std::vector<std::string> recent_;
};

}  // namespace trinity
