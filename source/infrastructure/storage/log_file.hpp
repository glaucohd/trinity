#pragma once

#include <string>

namespace trinity {

// Adds one line to a text file on the card, starting over when it gets big. A failure is ignored: the log must never
// get in the way of opening a game.
void appendLog(const std::string& path, const std::string& line);

}  // namespace trinity
