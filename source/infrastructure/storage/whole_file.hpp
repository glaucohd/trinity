#pragma once

#include <cstddef>
#include <fcntl.h>
#include <unistd.h>

namespace trinity {

// Up to `size` bytes from the start of a file, asking the card for all of them at once: stdio would split them into many
// small requests. Returns how many there were, or -1.
inline long readStart(const char* path, void* target, std::size_t size) {
    const int file = open(path, O_RDONLY);
    if (file < 0) return -1;
    std::size_t done = 0;
    while (done < size) {
        const auto got = read(file, static_cast<char*>(target) + done, size - done);
        if (got < 0) {
            close(file);
            return -1;
        }
        if (got == 0) break;
        done += static_cast<std::size_t>(got);
    }
    return close(file) == 0 ? static_cast<long>(done) : -1;
}

}  // namespace trinity
