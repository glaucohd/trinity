#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace trinity {

// What follows "BPRE|" in a table with one line per game, sorted by its four-letter code; nothing if it is not there.
// The code is a GameEntry's: "AGB-BPRE". A missing line and an empty one are told apart by data().
inline std::string_view tableLine(std::string_view table, std::string_view code) {
    if (code.size() != 8 || code.substr(0, 4) != "AGB-") return {};
    code.remove_prefix(4);
    std::size_t low = 0, high = table.size();  // both at the start of a line, or at the end of the table
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2;
        const std::size_t before = middle == low ? table.npos : table.rfind('\n', middle - 1);
        const std::size_t start = before == table.npos || before < low ? low : before + 1;
        const std::size_t end = std::min(table.find('\n', start), table.size());
        const std::string_view line = table.substr(start, end - start);
        const int order = line.substr(0, 4).compare(code);
        if (order == 0) return line.substr(4, 1) == "|" ? line.substr(5) : std::string_view();
        if (order < 0) low = std::min(end + 1, table.size());
        else high = start;
    }
    return {};
}

}  // namespace trinity
