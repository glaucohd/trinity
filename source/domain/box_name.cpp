#include "domain/box_name.hpp"

namespace trinity {

std::string_view findBoxName(std::string_view table, std::string_view code) {
    if (code.size() != 8 || code.substr(0, 4) != "AGB-") return {};
    code.remove_prefix(4);
    while (!table.empty()) {
        const std::string_view line = table.substr(0, table.find('\n'));
        table.remove_prefix(line.size() < table.size() ? line.size() + 1 : line.size());
        if (line.substr(0, 4) == code && line.substr(4, 1) == "|") return line.substr(5);
    }
    return {};
}

}  // namespace trinity
