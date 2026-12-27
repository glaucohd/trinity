#include "fixtures.hpp"
#include "infrastructure/storage/old_folder.hpp"

using namespace trinity;
using namespace fixtures;

void testOldFolder() {
    TempDir dir;
    const std::string before = dir.path + "/before", after = dir.path + "/after";
    assert(!adoptOldFolder(before, after) && !exists(after));  // a first installation
    makeDir(before);
    makeDir(before + "/config");
    writeFile(before + "/config/preferences.ini", "favorites");
    assert(adoptOldFolder(before, after) && !exists(before) && readFile(after + "/config/preferences.ini") == "favorites");
    makeDir(before);
    writeFile(before + "/x", "old");
    assert(!adoptOldFolder(before, after) && readFile(before + "/x") == "old");  // both exist: nothing moves
    assert(readFile(after + "/config/preferences.ini") == "favorites");
    makeDir(before + "/boxes");
    makeDir(before + "/config");
    writeFile(before + "/boxes/a.cover", "a");
    assert(adoptOldFolder(before, after) && readFile(after + "/boxes/a.cover") == "a" && exists(before + "/config"));
    assert(readFile(after + "/config/preferences.ini") == "favorites" && !adoptOldFolder(before, after));
    std::puts("Old folder: first start, rename and conflict passed");
}
