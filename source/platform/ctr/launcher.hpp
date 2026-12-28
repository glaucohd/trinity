#pragma once

#include <3ds.h>

#include <functional>
#include <string>

#include "domain/console_info.hpp"
#include "domain/game_entry.hpp"
#include "infrastructure/storage/gba_engine_files.hpp"

namespace trinity::ctr {

// Hands the console over to a GBA game. Installs nothing: it puts our engine (gba/) in luma/agb.firm and asks the system
// to switch to its GBA mode. The engine deletes that file as it starts; holding HOME in the game saves and restarts into
// the HOME Menu.
class Launcher {
public:
    explicit Launcher(const ConsoleInfo& console);
    ~Launcher();
    Launcher(const Launcher&) = delete;
    Launcher& operator=(const Launcher&) = delete;

    // Leaves the engine written on the card while the player chooses, in a thread of its own. Only the first call counts,
    // and open() works the same without it, only slower.
    void prepare();

    // `draw` shows one frame and waits for the screen; it is called for as long as Trinity keeps the console.
    // Preferences must be saved before this: a GBA game takes over from inside it.
    // Returns what to tell the player if the game cannot be opened; empty means: exit now.
    std::string open(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave);

private:
    std::string start(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave);
    std::string openGba(const std::string& path, const std::function<void()>& draw, const std::function<void()>& leave);
    bool takePrepared();  // waits for the thread; true once at most, if the copy is there

    ConsoleInfo console_;
    GbaEngineFiles engine_;
    bool asked_ = false, isNew_ = false;
    Thread thread_ = nullptr;
    bool prepared_ = false;  // these two belong to the thread until it is joined
    u64 prepareMs_ = 0;
};

}  // namespace trinity::ctr
