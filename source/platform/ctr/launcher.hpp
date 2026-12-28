#pragma once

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

    // `draw` shows one frame and waits for the screen; it is called for as long as Trinity keeps the console.
    // Preferences must be saved before this: a GBA game takes over from inside it.
    // Returns what to tell the player if the game cannot be opened; empty means: exit now.
    std::string open(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave) const;

private:
    std::string start(const GameEntry& game, const std::function<void()>& draw, const std::function<void()>& leave) const;
    std::string openGba(const std::string& path, const std::function<void()>& draw, const std::function<void()>& leave) const;

    ConsoleInfo console_;
    GbaEngineFiles engine_;
};

}  // namespace trinity::ctr
