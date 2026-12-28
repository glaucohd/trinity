#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace trinity {

struct GbaEnginePaths {
    std::string lumaConfig;  // only read
    std::string firm;        // where Luma looks for a replacement of the console's GBA firmware
    std::string launch;      // names the game; the engine reads and deletes it
    std::string note;        // what we put in `firm`, so that only our own file is ever removed
    std::string temp;
};

// The files behind opening a GBA game: our engine goes to luma/agb.firm for one launch. The engine deletes it as it
// starts, and clean() deletes whatever an interrupted launch left. A file someone else put there is never touched.
class GbaEngineFiles {
public:
    explicit GbaEngineFiles(GbaEnginePaths paths);

    bool externalFirmsEnabled() const;
    // How far the last launch got, for the log; call it before clean(). Empty if there was none.
    std::string lastLaunch() const;
    // False if something of ours is still there.
    bool clean() const;
    // The long part of install(), done ahead: writes the engine under a name nobody loads and reads it back.
    // Nothing else here may run at the same time.
    bool prepare(const std::uint8_t* firm, std::size_t size) const;
    // `clock` is the console's time as HH:MM, for the engine's panel. `prepared`: prepare() worked with this same engine.
    // Returns what to tell the player if it failed; empty means everything was written and read back.
    std::string install(const std::string& romPath, const std::string& clock, const std::uint8_t* firm, std::size_t size, bool prepared = false) const;

private:
    bool cleanLaunch() const;  // all but the copy that prepare() leaves
    GbaEnginePaths paths_;
};

}  // namespace trinity
