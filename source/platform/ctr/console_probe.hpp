#pragma once

#include "domain/console_info.hpp"

namespace trinity::ctr {

// Read-only queries through documented services. Nothing here writes to SD or NAND.
ConsoleInfo probeConsole();

}  // namespace trinity::ctr
