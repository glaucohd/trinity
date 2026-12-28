#pragma once

#include <string>
#include <vector>

#include "domain/language.hpp"

namespace trinity {

struct Preferences {
    std::vector<std::string> gbaFolders{"sdmc:/roms/gba"};
    std::vector<std::string> ndsFolders{"sdmc:/roms/nds"};
    std::vector<std::string> favorites;
    std::string selectedId;
    std::vector<std::string> recent;  // last played first
    bool downloadCovers = true;
    Language language = Language::English;
};

enum class LoadStatus {
    Loaded,
    Defaults,     // no file yet
    Recovered,    // main file missing or damaged, the previous copy was used
    Reset,        // nothing usable: defaults, and the damaged file was kept aside
    Unreadable,   // the card did not let us read what is there: whatever loaded is shown, and save() must refuse
    NewerVersion  // written by a newer Trinity: defaults in memory, and save() must refuse
};

class PreferencesStore {
public:
    explicit PreferencesStore(std::string directory);  // e.g. "sdmc:/trinity/config"

    LoadStatus load(Preferences& out);
    bool save(const Preferences& preferences);  // false on any failure; the previous copy stays valid

private:
    std::string directory_;
    bool readOnly_ = false;
};

}  // namespace trinity
