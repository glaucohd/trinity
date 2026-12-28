#include "presentation/navigation/browser.hpp"

#include <algorithm>
#include <utility>

namespace trinity {

Browser::Browser(Library& library, std::string selectedId) : library_(library), selectedId_(std::move(selectedId)) {
    refresh();
}

void Browser::refresh() {
    LibraryFilter filter;
    filter.platform = Platform::Gba;
    filter.favoritesOnly = tab_ == kFavoritesTab;
    filter.recentOnly = tab_ == kRecentTab;
    games_ = library_.query(filter);
    titles_ = library_.titles(games_);
    letters_.clear();
    for (const GameEntry* game : games_) {
        const char letter = indexLetter(game->displayName);
        if (tab_ != kRecentTab && (letters_.empty() || letters_.back() != letter)) letters_ += letter;
    }

    const auto same = std::find_if(games_.begin(), games_.end(), [&](const GameEntry* game) { return game->id == selectedId_; });
    if (same != games_.end()) {
        show(same - games_.begin());
    } else {
        eraseRequested_ = false;  // the confirmation was for the game that left, not for the one that takes its place
        if (screen_ == Screen::Erase) screen_ = Screen::Library;  // never ask about another game than the chosen one
        show(games_.empty() ? 0 : std::min(selected_, games_.size() - 1));
    }
}

void Browser::select(std::size_t index) {
    selectedId_ = games_[index]->id;
    show(index);
}

void Browser::goToLetter(char letter) {
    if (screen_ != Screen::Library) return;
    const auto first = std::find_if(games_.begin(), games_.end(), [&](const GameEntry* game) { return indexLetter(game->displayName) == letter; });
    if (first == games_.end()) return;
    select(first - games_.begin());
    jumped_ = true;
}

void Browser::show(std::size_t index) {
    selected_ = index;
    if (selected_ < first_) first_ = selected_;
    if (selected_ >= first_ + kVisibleRows) first_ = selected_ - kVisibleRows + 1;
    const std::size_t last = games_.size() > kVisibleRows ? games_.size() - kVisibleRows : 0;
    first_ = std::min(first_, last);
}

void Browser::selectTab(std::size_t tab) {
    playRequested_ = false;
    if (screen_ != Screen::Library || tab >= kTabs || tab == tab_) return;
    tab_ = tab;
    selected_ = first_ = 0;  // where a tab without the chosen game opens
    refresh();
}

void Browser::tapRow(std::size_t visibleRow) {
    playRequested_ = false;
    const std::size_t index = first_ + visibleRow;
    if (screen_ != Screen::Library || visibleRow >= kVisibleRows || index >= games_.size()) return;
    if (index == selected_) {
        handle(Action::Play);
    } else {
        select(index);
    }
}

void Browser::scroll(int rows) {
    if (screen_ != Screen::Library || games_.size() <= kVisibleRows) return;
    const int last = static_cast<int>(games_.size() - kVisibleRows);
    first_ = static_cast<std::size_t>(std::clamp(static_cast<int>(first_) + rows, 0, last));
    const std::size_t inside = std::clamp(selected_, first_, first_ + kVisibleRows - 1);
    if (inside != selected_) select(inside);
}

void Browser::handle(Action action) {
    if (screen_ == Screen::Erase) {
        playRequested_ = false;
        eraseRequested_ = action == Action::Play && selected();
        if (eraseRequested_ || action == Action::Back) screen_ = Screen::Library;
        return;
    }
    eraseRequested_ = false;
    playRequested_ = action == Action::Play && screen_ == Screen::Library && selected();
    if (playRequested_) selectedId_ = selected()->id;  // where to be when the player comes back
    if (screen_ == Screen::About) {
        if (action == Action::ToggleFavorite) coverSwitch_ = true;
        if (action == Action::Erase) languageSwitch_ = true;
        if (action == Action::Back || action == Action::About) screen_ = Screen::Library;
        return;
    }

    switch (action) {
        case Action::Up:
            if (!games_.empty()) select(selected_ == 0 ? games_.size() - 1 : selected_ - 1);
            break;
        case Action::Down:
            if (!games_.empty()) select(selected_ + 1 == games_.size() ? 0 : selected_ + 1);
            break;
        case Action::NextTab: selectTab((tab_ + 1) % kTabs); break;
        case Action::PreviousTab: selectTab((tab_ + kTabs - 1) % kTabs); break;
        case Action::ToggleFavorite:
            if (!selected()) break;
            selectedId_ = selected()->id;
            library_.toggleFavorite(selectedId_);
            refresh();
            break;
        case Action::Erase:
            if (!selected()) break;
            selectedId_ = selected()->id;
            screen_ = Screen::Erase;
            break;
        case Action::About: screen_ = Screen::About; break;
        case Action::Back:  // nothing before the list: HOME leaves, L and R change tabs
        case Action::Play: break;
    }
}

}  // namespace trinity
