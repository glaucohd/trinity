#include "infrastructure/storage/save_probe.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>

namespace trinity {

namespace {
// The engine names it after the ROM, with .sav in place of the extension.
std::string savePath(const std::string& folder, const std::string& romPath) {
    const std::string name = romPath.substr(romPath.rfind('/') + 1);
    return folder + "/" + name.substr(0, name.rfind('.')) + ".sav";
}

// Those of save_file.h, of the engine. The copies first: one that stayed behind would come back as the save.
constexpr const char* kSaveFiles[] = {".trinity-tmp", ".trinity-bak", ".trinity-old", ""};
}  // namespace

std::set<std::string> savedNames(const std::string& folder) {
    std::set<std::string> names;
    DIR* directory = opendir(folder.c_str());
    if (!directory) return names;
    while (const dirent* file = readdir(directory)) {
        const std::string name = file->d_name;
        if (name.size() > 4 && name.front() != '.' && name.compare(name.size() - 4, 4, ".sav") == 0) names.insert(name.substr(0, name.size() - 4));
    }
    closedir(directory);
    return names;
}

bool hasSaveFiles(const std::string& folder, const std::string& romPath) {
    struct stat info{};
    for (const char* copy : kSaveFiles) {
        if (stat((savePath(folder, romPath) + copy).c_str(), &info) == 0 || (errno != ENOENT && errno != ENOTDIR)) return true;
    }
    return false;
}

bool eraseSave(const std::string& folder, const std::string& romPath) {
    bool gone = true;
    for (const char* copy : kSaveFiles) {
        if (unlink((savePath(folder, romPath) + copy).c_str()) != 0 && errno != ENOENT && errno != ENOTDIR) gone = false;
    }
    return gone;
}

}  // namespace trinity
