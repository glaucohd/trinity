#pragma once

#include <string>
#include <vector>

#include "domain/game_entry.hpp"

namespace trinity {

// The games of the last complete scan, so that the list is there at once the next time. Only a copy of what the card
// has: a damaged or missing file reads as an empty list, and the scan makes it again.
std::vector<GameEntry> loadCatalog(const std::string& path);

// Leaves out the games that could not be read, which deserve another try. Writes nothing if the file is already right.
bool saveCatalog(const std::string& path, const std::vector<const GameEntry*>& games);

}  // namespace trinity
