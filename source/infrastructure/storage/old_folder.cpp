#include "infrastructure/storage/old_folder.hpp"

#include <cerrno>
#include <cstdio>
#include <sys/stat.h>

namespace trinity {

namespace {
bool moveIfFree(const std::string& from, const std::string& to) {
    struct stat info{};
    if (stat(to.c_str(), &info) == 0 || errno != ENOENT) return false;
    return stat(from.c_str(), &info) == 0 && S_ISDIR(info.st_mode) && std::rename(from.c_str(), to.c_str()) == 0;
}
}  // namespace

bool adoptOldFolder(const std::string& oldPath, const std::string& newPath) {
    if (moveIfFree(oldPath, newPath)) return true;
    bool moved = false;
    for (const char* part : {"/config", "/boxes"}) moved |= moveIfFree(oldPath + part, newPath + part);
    return moved;
}

}  // namespace trinity
