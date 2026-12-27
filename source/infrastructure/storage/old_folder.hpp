#pragma once

#include <string>

namespace trinity {

// Earlier versions kept favorites, covers and the log in another folder. Renames it; if the new one already
// exists, only what it lacks is moved. Nothing is replaced. Returns true if anything moved.
bool adoptOldFolder(const std::string& oldPath, const std::string& newPath);

}  // namespace trinity
