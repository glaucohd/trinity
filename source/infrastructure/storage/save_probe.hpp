#pragma once

#include <set>
#include <string>

namespace trinity {

// Names, without extension, of the ROMs that have a save: one look at the folder, for a mark on the list.
std::set<std::string> savedNames(const std::string& folder);

// `folder` is the engine's folder of saves.
// Whether eraseSave() has anything to delete: also a copy that the engine would bring back.
bool hasSaveFiles(const std::string& folder, const std::string& romPath);

// Deletes the save of this ROM and the copies the engine keeps of it. False if any is still there.
bool eraseSave(const std::string& folder, const std::string& romPath);

}  // namespace trinity
