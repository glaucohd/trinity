#include "infrastructure/storage/log_file.hpp"

#include <cstdio>
#include <sys/stat.h>

namespace trinity {

namespace {
constexpr long kMaxSize = 32 * 1024;
}

void appendLog(const std::string& path, const std::string& line) {
    struct stat info{};
    const bool big = stat(path.c_str(), &info) == 0 && info.st_size > kMaxSize;
    std::FILE* file = std::fopen(path.c_str(), big ? "wb" : "ab");
    if (!file) return;
    std::fprintf(file, "%s\n", line.c_str());
    std::fclose(file);
}

}  // namespace trinity
