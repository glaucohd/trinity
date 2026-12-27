#pragma once

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <limits.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace fixtures {

inline void writeFile(const std::string& path, const std::string& data) {
    auto* file = std::fopen(path.c_str(), "wb");
    assert(file);
    assert(std::fwrite(data.data(), 1, data.size(), file) == data.size());
    assert(std::fclose(file) == 0);
}

inline std::string readFile(const std::string& path) {
    auto* file = std::fopen(path.c_str(), "rb");
    assert(file);
    std::string data;
    char buf[4096];
    while (auto n = std::fread(buf, 1, sizeof(buf), file)) data.append(buf, n);
    assert(!std::ferror(file));
    assert(std::fclose(file) == 0);
    return data;
}

inline bool exists(const std::string& path) {
    struct stat info{};
    return lstat(path.c_str(), &info) == 0;
}

inline std::string makeDir(const std::string& path) {
    assert(mkdir(path.c_str(), 0700) == 0);
    return path;
}

class TempDir {
public:
    std::string path;

    TempDir() {
        char pattern[] = "/tmp/trinity-test-XXXXXX";
        char absolute[PATH_MAX];
        assert(mkdtemp(pattern));
        assert(realpath(pattern, absolute));
        path = absolute;
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    ~TempDir() { cleanup(path); }

private:
    static void cleanup(const std::string& folder) {
        auto* dir = opendir(folder.c_str());
        assert(dir);
        while (auto* item = readdir(dir)) {
            const std::string name = item->d_name;
            if (name == "." || name == "..") continue;
            const auto file = folder + "/" + name;
            struct stat info{};
            assert(lstat(file.c_str(), &info) == 0);
            if (S_ISDIR(info.st_mode)) cleanup(file);
            else assert(unlink(file.c_str()) == 0);
        }
        assert(closedir(dir) == 0);
        assert(rmdir(folder.c_str()) == 0);
    }
};

}  // namespace fixtures
