#include "presentation/navigation/browser.hpp"
#include "presentation/navigation/letter_rail.hpp"

#include <cassert>
#include <cstdio>

using namespace trinity;

void testBrowser() {
    Library library;
    Browser browser(library, "n5");
    for (Action action : {Action::Up, Action::Down, Action::Play, Action::Erase, Action::ToggleFavorite}) {
        browser.handle(action);  // an empty library must be harmless
    }
    assert(!browser.selected() && browser.screen() == Screen::Library && !browser.takePlayRequest());

    // Games arrive during the scan: the remembered one is selected as soon as it shows up, and stays selected.
    for (int i = 9; i >= 0; --i) {
        const std::string n = std::to_string(i);
        library.upsert({"n" + n, Platform::Gba, "Game " + n, "/" + n});
        browser.refresh();
        assert(i > 5 || browser.selected()->id == "n5");
    }
    assert(browser.selectedIndex() == 5 && browser.firstVisible() <= 5 && browser.firstVisible() + Browser::kVisibleRows > 5);

    browser.handle(Action::Play);
    assert(browser.takePlayRequest() && !browser.takePlayRequest() && browser.screen() == Screen::Library);
    browser.handle(Action::ToggleFavorite);
    assert(browser.screen() == Screen::Library && library.favorites().size() == 1);

    // Two tabs, and only GBA in both: a DS file on the card, or an old favorite of another system, never shows.
    library.upsert({"nds:x", Platform::Nds, "Other", "/x"});
    library.toggleFavorite("nds:x");
    browser.refresh();
    assert(browser.games().size() == 10 && library.favorites().size() == 2);
    browser.handle(Action::NextTab);
    assert(browser.tab() == Browser::kFavoritesTab && browser.games().size() == 1 && browser.selected()->id == "n5");
    browser.handle(Action::PreviousTab);
    assert(browser.tab() == Browser::kGamesTab && browser.selected()->id == "n5");
    const auto favorites = library.favorites();
    browser.handle(Action::About);
    browser.handle(Action::ToggleFavorite);
    assert(browser.takeCoverSwitch() && !browser.takeCoverSwitch() && library.favorites() == favorites);
    assert(!browser.takeLanguageSwitch());
    browser.handle(Action::Erase);  // on that screen X changes the language and never deletes
    assert(browser.screen() == Screen::About && browser.takeLanguageSwitch() && !browser.takeLanguageSwitch());
    browser.handle(Action::Back);
    browser.selectTab(Browser::kFavoritesTab);
    {
        Browser other(library, "n1");  // chosen among the games, then a favorite is played without moving
        other.selectTab(Browser::kFavoritesTab);
        assert(other.selectedId() == "n1");
        other.handle(Action::Play);
        assert(other.takePlayRequest() && other.selectedId() == "n5");
    }
    browser.handle(Action::ToggleFavorite);
    assert(browser.games().empty() && !browser.selected() && library.favorites().size() == 1);
    browser.handle(Action::Back);  // does nothing in the list
    assert(browser.tab() == Browser::kFavoritesTab && browser.screen() == Screen::Library);
    browser.handle(Action::PreviousTab);
    assert(browser.tab() == Browser::kGamesTab);

    // Wraps both ways and keeps the selection on screen.
    browser.selectTab(Browser::kGamesTab);
    for (int i = 0; i < 25; ++i) {
        browser.handle(i < 12 ? Action::Up : Action::Down);
        assert(browser.selectedIndex() >= browser.firstVisible());
        assert(browser.selectedIndex() < browser.firstVisible() + Browser::kVisibleRows);
    }

    // Touch: the first tap selects, the second plays; taps outside the list do nothing.
    browser.selectTab(Browser::kFavoritesTab);
    {
        Browser list(library);
        list.selectTab(Browser::kGamesTab);
        while (list.selectedIndex() != 0) list.handle(Action::Up);
        const std::size_t last = list.games().size() - Browser::kVisibleRows;
        list.scroll(1);  // the first row left the screen: the choice goes with the finger
        assert(list.firstVisible() == 1 && list.selectedIndex() == 1 && !list.takePlayRequest());
        list.scroll(1000);
        assert(list.firstVisible() == last && list.selectedIndex() == last);
        list.scroll(-1000);
        assert(list.firstVisible() == 0 && list.selectedIndex() == std::min(last, Browser::kVisibleRows - 1));
        list.handle(Action::About);
        list.scroll(1);
        assert(list.firstVisible() == 0);
    }
    browser.tapRow(0);
    assert(browser.screen() == Screen::Library && !browser.selected());
    browser.selectTab(Browser::kGamesTab);
    browser.tapRow(browser.selectedIndex() == browser.firstVisible() ? 1 : 0);
    assert(browser.screen() == Screen::Library);
    browser.tapRow(browser.selectedIndex() - browser.firstVisible());
    assert(browser.screen() == Screen::Library && browser.takePlayRequest());
    {  // the game leaves the list right after the player confirmed: its neighbor must not be deleted
        Library few;
        few.upsert({"a", Platform::Gba, "A", "/a.gba"});
        few.upsert({"b", Platform::Gba, "B", "/b.gba"});
        Browser other(few, "a");
        for (Action action : {Action::Erase, Action::Play}) other.handle(action);
        few.forget("a");
        other.refresh();
        assert(!other.takeEraseRequest() && other.screen() == Screen::Library && other.selected()->id == "b");
    }
    {
        const std::string chosen = browser.selected()->id;
        browser.handle(Action::Erase);
        assert(browser.screen() == Screen::Erase && !browser.takeEraseRequest());
        const bool favorite = browser.selected()->favorite;
        for (Action other : {Action::ToggleFavorite, Action::Down, Action::Erase, Action::NextTab, Action::About}) browser.handle(other);
        assert(browser.screen() == Screen::Erase && browser.selected()->id == chosen && browser.selected()->favorite == favorite);
        browser.handle(Action::Back);
        assert(browser.screen() == Screen::Library && !browser.takeEraseRequest());
        browser.handle(Action::Erase);
        browser.handle(Action::Play);  // confirms, and must not open the game
        assert(!browser.takePlayRequest() && browser.takeEraseRequest() && !browser.takeEraseRequest());
        assert(browser.screen() == Screen::Library && browser.selected()->id == chosen);
    }
    {
        Library many;
        for (const char* name : {"Advance", "Astro", "Boktai", "Órbita", "Metroid", "The Legend", "007"}) many.upsert({name, Platform::Gba, name, name});
        Browser other(many, "Astro");
        assert(other.letters() == "#ABMOT" && other.letter() == 'A');
        for (const char* wanted : {"Metroid", "Órbita", "007", "Advance", "Advance"}) {
            other.goToLetter(indexLetter(wanted));
            assert(other.takeJump() && !other.takeJump() && other.selected()->id == wanted && other.selectedId() == wanted);
        }
        other.goToLetter('Q');
        assert(!other.takeJump() && other.selected()->id == "Advance");
        other.handle(Action::Down);  // one game, not one letter
        assert(!other.takeJump() && other.selected()->id == "Astro");
        other.handle(Action::Erase);
        other.goToLetter('T');
        assert(!other.takeJump() && other.selected()->id == "Astro");
        other.handle(Action::Back);

        // Recent: the last played first, no letters, and it opens on the first when the chosen game is not there.
        for (const char* played : {"Boktai", "Metroid", "gone", "Boktai"}) many.markPlayed(played);
        assert((many.recent() == std::vector<std::string>{"Boktai", "gone", "Metroid"}));
        other.selectTab(Browser::kRecentTab);
        assert(other.letters().empty() && other.games().size() == 2 && other.selected()->id == "Boktai" && other.selectedId() == "Astro");
        other.handle(Action::Down);
        many.markPlayed("Metroid");  // did not open: it is the first now, and still the selected one
        other.refresh();
        assert(other.selectedIndex() == 0 && other.selected()->id == "Metroid");
        for (int i = 0; i < 20; ++i) many.markPlayed(std::to_string(i));
        assert(many.recent().size() == Library::kMostRecent && many.recent().front() == "19");
        Library none;
        Browser empty(none);
        empty.goToLetter('A');
        assert(!empty.takeJump() && empty.letters().empty());
    }
    {
        const std::pair<const char*, const char*> names[] = {
            {"Metroid Fusion (USA)", "Metroid Fusion"},          {"Sonic (USA, Europe) (En,Ja,Fr)", "Sonic"},
            {"Pokemon - Ruby Version (Rev 2)", "Pokemon - Ruby Version"}, {"Zelda (PT-BR)", "Zelda"},
            {"Mario (BR) (DUB)", "Mario (BR) (DUB)"},            {"(USA)", "(USA)"},
            {"Mother 1 (Demo)", "Mother 1 (Demo)"},              {"Vazio ()", "Vazio ()"}, {"", ""},
        };
        for (const auto& name : names) assert(withoutRegion(name.first) == name.second);
        Library twins;  // the region stays where it tells two games apart, on every tab
        for (const char* name : {"Kong", "Kong (USA)", "Metroid (USA)"}) twins.upsert({name, Platform::Gba, name, name});
        Browser other(twins);
        assert(other.title(0) == "Kong" && other.title(1) == "Kong (USA)" && other.title(2) == "Metroid");
        twins.markPlayed("Kong (USA)");
        other.selectTab(Browser::kRecentTab);
        assert(other.title(0) == "Kong (USA)");
    }
    for (int letters = 1; letters <= 27; ++letters) {
        const LetterRail rail{letters};
        assert(rail.written(0) == 0 && rail.written(rail.cells() - 1) == letters - 1);
        for (int cell = 0; cell < rail.cells(); ++cell) {
            assert(rail.cellOf(rail.written(cell)) == cell && (cell == 0 || rail.written(cell) > rail.written(cell - 1)));
            assert(rail.tapped((2 * cell + 1) * 80 / rail.cells(), 160) == rail.written(cell));
        }
        int last = -1;
        for (int y = 0; y < 160; ++y) {  // no letter is out of reach
            assert(rail.slid(y, 160) == last || rail.slid(y, 160) == last + 1);
            last = rail.slid(y, 160);
        }
        assert(last == letters - 1 && rail.slid(-5, 160) == 0 && rail.slid(900, 160) == last && rail.tapped(900, 160) == last);
    }
    std::puts("Browser: selection during scan, tabs, favorites, wrap and touch passed");
}
