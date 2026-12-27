#pragma once

#include <cstdint>
#include <string>

namespace trinity {

enum class Platform : std::uint8_t { Gba, Nds };

enum class Availability : std::uint8_t {
    PendingValidation,  // readable, but no launch backend has been proven for it yet
    Suspicious,         // readable, header check failed: may be homebrew or a damaged dump
    Invalid,            // empty, too small or unreadable
    Missing,            // known from the preferences, not found by the last complete scan
};

struct GameEntry {
    std::string id;           // "gba:" or "nds:" + normalized path; stable between runs
    Platform platform = Platform::Gba;
    std::string displayName;  // UTF-8: file name without extension
    std::string path;         // normalized
    Availability availability = Availability::PendingValidation;
    bool favorite = false;
    std::string code = {};  // "AGB-BZME", "NTR-...": names the cover file; empty if the game has none
};

}  // namespace trinity
