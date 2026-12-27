#pragma once

#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "domain/game_entry.hpp"

namespace trinity {

struct ScanProgress {
    bool done = false;
    std::size_t files = 0;           // ROM files dealt with so far
    std::size_t listed = 0;          // ROM files whose name was seen; grows with every folder opened
    std::size_t fresh = 0;           // those of them that are not known and have to be read
    std::vector<std::string> errors;  // folders that could not be read, without aborting the scan
    bool unreadable = false;  // something failed for a reason other than the folder not existing
};

// Read-only and incremental: the UI calls step() once per frame, so a large collection never blocks it.
class RomScanner {
public:
    // Files whose id is in `known` are only looked up by name: neither opened nor returned by step().
    explicit RomScanner(std::vector<std::string> folders, std::set<std::string> known = {});
    ~RomScanner();
    RomScanner(const RomScanner&) = delete;
    RomScanner& operator=(const RomScanner&) = delete;

    // Reads up to maxItems files, or a few more names of a folder instead of each, and returns the games found among them.
    std::vector<GameEntry> step(std::size_t maxItems);
    const ScanProgress& progress() const;
    const std::set<std::string>& found() const;  // ids of every game seen so far, known or not

private:
    struct State;
    std::unique_ptr<State> state_;
};

// Collapses "//" and "/./". Empty result if the path is relative or contains "..".
std::string normalizePath(const std::string& path);

}  // namespace trinity
