#include "fixtures.hpp"
#include "infrastructure/storage/log_file.hpp"

using namespace trinity;
using namespace fixtures;

void testLogFile() {
    TempDir dir;
    const auto path = dir.path + "/log.txt";
    appendLog(path, "um");
    appendLog(path, "dois");
    assert(readFile(path) == "um\ndois\n");
    writeFile(path, std::string(40 * 1024, 'x'));
    appendLog(path, "novo");
    assert(readFile(path) == "novo\n");
    appendLog(dir.path + "/none/log.txt", "nada");
    std::puts("Log: append, limit and missing folder passed");
}
