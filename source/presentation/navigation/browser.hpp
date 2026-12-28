#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "application/library.hpp"

namespace trinity {

enum class Screen { Library, Erase, About };  // Erase asks first
enum class Action { Up, Down, NextTab, PreviousTab, Play, Erase, Back, ToggleFavorite, About };

// What is selected and what is on screen. No drawing and no libctru, so it is tested on the Mac.
class Browser {
public:
    static constexpr std::size_t kTabs = 3;  // all of them only show GBA
    static constexpr std::size_t kRecentTab = 0, kGamesTab = 1, kFavoritesTab = 2;
    static constexpr std::size_t kVisibleRows = 6;

    explicit Browser(Library& library, std::string selectedId = {});

    void handle(Action action);
    void selectTab(std::size_t tab);
    // First tap selects, a tap on the selected row plays it.
    void tapRow(std::size_t visibleRow);
    // Moves the list under the finger. The selection stays unless it would leave the screen.
    void scroll(int rows);
    // The letters the list goes through, in its order. Empty in the recent tab, which is not in alphabetical order.
    const std::string& letters() const { return letters_; }
    char letter() const { return selected() ? indexLetter(selected()->displayName) : '#'; }
    void goToLetter(char letter);  // to its first game
    void refresh();  // after the library changed; keeps the chosen game selected, wherever it moved to

    Screen screen() const { return screen_; }
    std::size_t tab() const { return tab_; }
    // True once after Play was pressed on a game.
    bool takePlayRequest() { return std::exchange(playRequested_, false); }
    // True once after the player confirmed that the selected game is to be deleted.
    bool takeEraseRequest() { return std::exchange(eraseRequested_, false); }
    // True once after Y on the console screen, which turns the downloads on or off.
    bool takeCoverSwitch() { return std::exchange(coverSwitch_, false); }
    // True once after X on the console screen.
    bool takeLanguageSwitch() { return std::exchange(languageSwitch_, false); }
    // True once after going to a letter, even the current one: it says where the player is.
    bool takeJump() { return std::exchange(jumped_, false); }
    const std::vector<const GameEntry*>& games() const { return games_; }
    std::size_t selectedIndex() const { return selected_; }
    std::size_t firstVisible() const { return first_; }
    const std::string& selectedId() const { return selectedId_; }
    const std::string& title(std::size_t index) const { return titles_[index]; }  // of games()[index], for the screen
    const GameEntry* selected() const { return games_.empty() ? nullptr : games_[selected_]; }

private:
    void select(std::size_t index);
    void show(std::size_t index);

    Library& library_;
    Screen screen_ = Screen::Library;
    std::size_t tab_ = kGamesTab;
    bool playRequested_ = false;
    bool eraseRequested_ = false;
    bool jumped_ = false;
    bool coverSwitch_ = false;
    bool languageSwitch_ = false;
    std::vector<const GameEntry*> games_;
    std::vector<std::string> titles_;
    std::string letters_;
    std::string selectedId_;  // what the player chose; may be missing from the current tab
    std::size_t selected_ = 0;
    std::size_t first_ = 0;
};

}  // namespace trinity
