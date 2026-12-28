#include "fixtures.hpp"
#include "infrastructure/storage/preferences.hpp"

#include <csignal>
#include <sys/resource.h>

using namespace trinity;
using namespace fixtures;

namespace {
constexpr std::size_t kLimit = 256 * 1024;
const std::string current = "/preferences.ini";
const std::string backup = "/preferences.bak";
const std::string temp = "/preferences.tmp";
const std::string damaged = "/preferences.damaged";

void checkEqual(const Preferences& a, const Preferences& b) {
    assert(a.gbaFolders == b.gbaFolders && a.ndsFolders == b.ndsFolders);
    assert(a.favorites == b.favorites && a.selectedId == b.selectedId && a.recent == b.recent);
    assert(a.downloadCovers == b.downloadCovers && a.language == b.language);
}

void testCycles() {
    TempDir root;
    const auto dir = root.path + "/trinity/config";
    Preferences prefs, loaded;
    loaded.selectedId = "stale";
    assert(PreferencesStore(dir).load(loaded) == LoadStatus::Defaults);
    assert(!exists(dir));
    checkEqual(loaded, Preferences{});
    prefs.gbaFolders = {"/Pasta com espaço = 1", "sdmc:/ação"};
    prefs.ndsFolders = {"/A", "/B"};
    prefs.favorites = {"gba:/ação = 1.gba", "nds:/absent.nds"};
    std::string previous;
    for (int i = 0; i < 10; ++i) {
        prefs.selectedId = prefs.favorites[i % 2];
        prefs.recent.insert(prefs.recent.begin(), "gba:/jogo " + std::to_string(i) + ".gba");
        prefs.downloadCovers = i % 3;
        prefs.language = i % 2 ? Language::Portuguese : Language::English;
        if (i == 9) prefs.ndsFolders.clear();
        assert(PreferencesStore(dir).save(prefs));
        assert(!exists(dir + temp));
        if (i > 0) assert(readFile(dir + backup) == previous);
        previous = readFile(dir + current);
        assert(previous.find("version=1\n") == 0);
        assert(PreferencesStore(dir).load(loaded) == LoadStatus::Loaded);
        checkEqual(prefs, loaded);
    }
    for (const auto& value : {std::string("bad\nkey=1"), std::string("a\0b", 3), std::string(kLimit, 'z')}) {
        prefs.selectedId = value;
        assert(!PreferencesStore(dir).save(prefs));
        assert(readFile(dir + current) == previous && !exists(dir + temp));
    }
    writeFile(dir + current, "version=1\r\nignored\r\nunknown=23\r\ngba_folder=/A=B\r\n"
                             "gba_folder=/C\r\nfavorite= a=b \r\nselected_id=ação=2\r\nend=1\r\n");
    assert(PreferencesStore(dir).load(loaded) == LoadStatus::Loaded);
    assert((loaded.gbaFolders == std::vector<std::string>{"/A=B", "/C"}));
    assert(loaded.selectedId == "ação=2" && loaded.favorites == std::vector<std::string>{" a=b "});
}

void testInterruptions() {
    const std::string old = "version=1\nselected_id=old\nend=1\n";
    const std::string next = "version=1\nselected_id=next\nend=1\n";
    const std::string prior = "version=1\nselected_id=prior\nend=1\n";
    // On-disk snapshots also cover a buffered write that has not reached the file yet.
    struct Stage {
        std::string ini, bak, tmp;
        LoadStatus status;
        std::string expected;
    };
    const Stage stages[] = {
        {old, prior, "", LoadStatus::Loaded, "old"},                 // open
        {old, prior, "vers", LoadStatus::Loaded, "old"},             // short write
        {old, prior, next, LoadStatus::Loaded, "old"},               // flush, close or verify
        {old, "", next, LoadStatus::Loaded, "old"},                  // remove backup
        {"", old, next, LoadStatus::Recovered, "old"},               // rotate current
        {next, old, "", LoadStatus::Loaded, "next"},                 // promote temporary
        {"", "", next, LoadStatus::Recovered, "next"},               // first save
        {"bad", old, next, LoadStatus::Recovered, "old"},            // damaged current
        {"version=1\n", old, "", LoadStatus::Recovered, "old"},      // current cut short
        {"", old, "version=1\nselected_id=n", LoadStatus::Recovered, "old"},
    };
    for (const auto& stage : stages) {
        TempDir dir;
        if (!stage.ini.empty()) writeFile(dir.path + current, stage.ini);
        if (!stage.bak.empty()) writeFile(dir.path + backup, stage.bak);
        if (!stage.tmp.empty() || stage.bak == prior) writeFile(dir.path + temp, stage.tmp);
        Preferences prefs;
        assert(PreferencesStore(dir.path).load(prefs) == stage.status);
        assert(prefs.selectedId == stage.expected);
        if (stage.ini == "bad") assert(readFile(dir.path + damaged) == "bad");
        // Retrying must keep the last usable copy even if only .bak or .tmp existed.
        prefs.selectedId = "retry";
        assert(PreferencesStore(dir.path).save(prefs));
        assert(readFile(dir.path + backup) == (stage.expected == "next" ? next : old));
        assert(PreferencesStore(dir.path).load(prefs) == LoadStatus::Loaded);
        assert(prefs.selectedId == "retry");
    }
}

void testDamage() {
    TempDir dir;
    Preferences prefs;
    const auto ini = dir.path + current;
    std::string limit = "version=1\nunknown=";
    limit.resize(kLimit - 7, 'x');
    limit += "\nend=1\n";
    writeFile(ini, limit);
    assert(PreferencesStore(dir.path).load(prefs) == LoadStatus::Loaded);
    const std::string cases[] = {"", "broken", "version=0", "version=1x", "version=1\n", "version=1\nfavorite=a\nselected_id=weekend=1", "key=a\nversion=1\n",
                                 std::string("version=1\n\0", 11), limit + "x"};
    unsigned index = 0;
    for (const auto& bytes : cases) {
        writeFile(ini, bytes);
        assert(PreferencesStore(dir.path).load(prefs) == LoadStatus::Reset);
        checkEqual(prefs, Preferences{});
        assert(!exists(ini));
        assert(readFile(dir.path + damaged + (index ? "." + std::to_string(index) : "")) == bytes);
        ++index;
    }
    writeFile(ini, "bad");
    assert(PreferencesStore(dir.path).save(prefs));
    assert(readFile(dir.path + damaged + "." + std::to_string(index)) == "bad");
    assert(readFile(dir.path + damaged).empty());
}

void testFutureVersion() {
    for (const auto& file : {current, backup, temp}) {
        TempDir dir;
        std::string future = "version=23\nnew_key=value\n";
        if (file == backup) future.resize(kLimit + 10, 'x');  // also when it is larger than ours can be
        writeFile(dir.path + current, "bad");
        writeFile(dir.path + file, future);
        PreferencesStore store(dir.path);
        Preferences prefs;
        prefs.selectedId = "old";
        assert(!PreferencesStore(dir.path).save(prefs));  // Without load.
        assert(store.load(prefs) == LoadStatus::NewerVersion);
        checkEqual(prefs, Preferences{});
        assert(!store.save(prefs));
        assert(readFile(dir.path + file) == future);
        if (file != current) assert(readFile(dir.path + current) == "bad");
        if (file != temp) assert(!exists(dir.path + temp));
        if (file != backup) assert(!exists(dir.path + backup));
        assert(!exists(dir.path + damaged));
    }
}

void testShortWrite() {
    TempDir dir;
    Preferences prefs;
    prefs.selectedId = "previous";
    PreferencesStore store(dir.path);
    assert(store.save(prefs));
    const auto before = readFile(dir.path + current);

    // Limit only this test process. The OS rejects the remainder of the temporary write.
    struct rlimit saved{};
    assert(getrlimit(RLIMIT_FSIZE, &saved) == 0);
    auto limited = saved;
    limited.rlim_cur = 4;
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    assert(handler != SIG_ERR);
    assert(setrlimit(RLIMIT_FSIZE, &limited) == 0);
    prefs.selectedId = "new";
    const bool success = store.save(prefs);
    assert(setrlimit(RLIMIT_FSIZE, &saved) == 0);
    assert(std::signal(SIGXFSZ, handler) != SIG_ERR);

    assert(!success && readFile(dir.path + current) == before);
    assert(readFile(dir.path + temp).size() <= 4);
    assert(PreferencesStore(dir.path).load(prefs) == LoadStatus::Loaded);
    assert(prefs.selectedId == "previous");
    assert(exists(dir.path + damaged));
}

// A card that fails for a moment must not cost the player their favorites.
void testUnreadable() {
    if (geteuid() == 0) return;
    TempDir dir;
    Preferences prefs;
    prefs.favorites = {"gba:/a.gba"};
    assert(PreferencesStore(dir.path).save(prefs));
    const auto before = readFile(dir.path + current);
    assert(chmod((dir.path + current).c_str(), 0) == 0);
    PreferencesStore store(dir.path);
    Preferences loaded;
    assert(store.load(loaded) == LoadStatus::Unreadable && loaded.favorites.empty());
    assert(chmod((dir.path + current).c_str(), 0600) == 0);
    assert(!store.save(loaded) && !store.save(loaded));
    assert(readFile(dir.path + current) == before && !exists(dir.path + temp));
    assert(PreferencesStore(dir.path).load(loaded) == LoadStatus::Loaded && loaded.favorites == prefs.favorites);
}

void testFailures() {
    TempDir dir;
    Preferences prefs;
    prefs.selectedId = "original";
    PreferencesStore store(dir.path);
    assert(store.save(prefs));
    const auto before = readFile(dir.path + current);
    prefs.selectedId = "replacement";
    if (geteuid() != 0) {
        assert(chmod(dir.path.c_str(), 0500) == 0);
        assert(!store.save(prefs));
        assert(chmod(dir.path.c_str(), 0700) == 0);
        assert(readFile(dir.path + current) == before && !exists(dir.path + temp));
    } else {
        std::puts("Skipped permission checks as root");
    }
    assert(symlink((dir.path + current).c_str(), (dir.path + temp).c_str()) == 0);
    assert(!store.save(prefs));
    assert(readFile(dir.path + current) == before);
    assert(unlink((dir.path + temp).c_str()) == 0);
    makeDir(dir.path + backup);
    assert(!store.save(prefs));
    assert(readFile(dir.path + current) == before);
}
}  // namespace

void testPreferences() {
    testCycles();
    testInterruptions();
    testDamage();
    testFutureVersion();
    testShortWrite();
    testUnreadable();
    testFailures();
    std::puts("Preferences: 10 cycles, recovery, damage, future versions and write failures passed");
}
