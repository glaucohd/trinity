#include "domain/box_name.hpp"

#include "domain/table_line.hpp"

namespace trinity {

std::string_view findBoxName(std::string_view table, std::string_view code) { return tableLine(table, code); }

}  // namespace trinity
