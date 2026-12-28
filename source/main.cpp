#include <3ds.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "domain/game_info.hpp"
#include "domain/language.hpp"
#include "infrastructure/catalog/catalog_file.hpp"
#include "infrastructure/catalog/rom_scanner.hpp"
#include "infrastructure/storage/old_folder.hpp"
#include "infrastructure/storage/log_file.hpp"
#include "infrastructure/storage/preferences.hpp"
#include "infrastructure/storage/save_probe.hpp"
#include "platform/ctr/console_probe.hpp"
#include "platform/ctr/cover_downloader.hpp"
#include "platform/ctr/cover_reader.hpp"
#include "platform/ctr/launcher.hpp"
#include "platform/ctr/preferences_writer.hpp"
#include "presentation/canvas.hpp"
#include "presentation/navigation/browser.hpp"
#include "presentation/screens/screens.hpp"

extern "C" {
extern const u8 games_txt[];
extern const u32 games_txt_size;
}

namespace {

struct Binding {
    u32 key;
    trinity::Action action;
};

constexpr Binding kPressed[] = {
    {KEY_A, trinity::Action::Play},           {KEY_B, trinity::Action::Back},
    {KEY_Y, trinity::Action::ToggleFavorite}, {KEY_X, trinity::Action::Erase},
    {KEY_L, trinity::Action::PreviousTab},    {KEY_R, trinity::Action::NextTab},
    {KEY_SELECT, trinity::Action::About},
};
// The covers are side by side, so left and right go to the next one as well.
constexpr Binding kRepeated[] = {
    {KEY_UP, trinity::Action::Up},     {KEY_DOWN, trinity::Action::Down},
    {KEY_LEFT, trinity::Action::Up},   {KEY_RIGHT, trinity::Action::Down},
};

constexpr std::size_t kLongRead = 12;        // new games from which the player is told to wait
constexpr std::size_t kEntriesPerFrame = 4;  // keeps the interface responsive on a slow card
constexpr std::size_t kMostTwins = 12;       // copies of a game whose differences always fit in the question about deleting one
constexpr const char* kCoverFolder = "sdmc:/trinity/boxes";
constexpr const char* kSaveFolder = "sdmc:/3ds/open_agb_firm/saves";
constexpr const char* kConfigFolder = "sdmc:/trinity/config";
constexpr const char* kLogFile = "sdmc:/trinity/log.txt";
constexpr const char* kCatalogFile = "sdmc:/trinity/config/games.txt";

// What the finger is doing since it went down.
struct Gesture {
    enum { None, Letters, List } on = None;
    bool moved = false;
    int startX = 0, startY = 0;        // startY follows the rows that were already dragged
    std::string gameId, selectedId;    // under the finger, and the chosen one: the list may change before it leaves
};
Gesture gesture;

std::string idOf(const trinity::GameEntry* game) { return game ? game->id : std::string(); }

void readInput(trinity::Browser& browser, const trinity::Status& status) {
    const u32 down = hidKeysDown();
    const bool touching = (hidKeysHeld() & KEY_TOUCH) != 0;
    const u32 repeated = hidKeysDownRepeat();  // reading it clears it: once per frame
    // A button ends whatever the finger was doing.
    for (const Binding& binding : kPressed) {
        if (down & binding.key) return gesture = {}, browser.handle(binding.action);  // one per frame: each screen must be seen before it is answered
    }
    if (browser.screen() == trinity::Screen::About && (down & (KEY_LEFT | KEY_RIGHT))) {  // the languages are side by side
        const auto wanted = down & KEY_RIGHT ? trinity::Language::Portuguese : trinity::Language::English;
        if (wanted != trinity::language) return gesture = {}, browser.handle(trinity::Action::Erase);
    }
    for (const Binding& binding : kRepeated) {
        if (repeated & binding.key) return gesture = {}, browser.handle(binding.action);
    }

    if (down & ~KEY_TOUCH) return void(gesture = {});  // the buttons that do nothing here as well

    if (gesture.on == Gesture::List && (!touching || (down & KEY_TOUCH))) {  // the finger left: a tap, if nothing changed meanwhile
        const Gesture tap = std::exchange(gesture, {});
        const trinity::GameEntry* game = trinity::gameAt(browser, tap.startX, tap.startY);
        if (!tap.moved && game && game->id == tap.gameId && idOf(browser.selected()) == tap.selectedId) {
            return trinity::handleTouch(browser, tap.startX, tap.startY);
        }
    }
    if (!touching) return void(gesture = {});
    touchPosition touch;
    hidTouchRead(&touch);
    if (down & KEY_TOUCH) {
        gesture = {};
        if (trinity::onNotice(status, touch.py)) return;
        gesture.startX = touch.px, gesture.startY = touch.py;
        if (trinity::onLetters(browser, touch.px, touch.py)) {
            gesture.on = Gesture::Letters;
            trinity::touchLetters(browser, touch.py, false);
        } else if (trinity::onList(browser, touch.px, touch.py)) {
            gesture.on = Gesture::List;
            gesture.gameId = idOf(trinity::gameAt(browser, touch.px, touch.py)), gesture.selectedId = idOf(browser.selected());
        } else {
            trinity::handleTouch(browser, touch.px, touch.py);
        }
    } else if (gesture.on == Gesture::Letters) {
        gesture.moved = gesture.moved || std::abs(touch.py - gesture.startY) >= 4;
        if (gesture.moved) trinity::touchLetters(browser, touch.py, true);
    } else if (gesture.on == Gesture::List) {
        gesture.moved = gesture.moved || std::abs(gesture.startY - touch.py) >= 8 || std::abs(gesture.startX - touch.px) >= 8;
        if (gesture.moved) gesture.startY -= trinity::dragList(browser, gesture.startY - touch.py);
    }
}

// Every game once, starting with the ones after the selected.
std::vector<std::string> codesByDistance(const trinity::Library& library, const trinity::Browser& browser) {
    std::vector<const trinity::GameEntry*> games = browser.games();
    std::rotate(games.begin(), games.begin() + browser.selectedIndex(), games.end());
    trinity::LibraryFilter gba;
    gba.platform = trinity::Platform::Gba;
    for (const trinity::GameEntry* game : library.query(gba)) games.push_back(game);
    std::vector<std::string> codes;
    std::set<std::string> seen;
    for (const trinity::GameEntry* game : games) {
        if (seen.insert(game->code).second) codes.push_back(game->code);
    }
    return codes;
}

// How smooth the screen was while covers were coming down, for the log.
class FrameWatch {
public:
    void begin(bool watching) { began_ = osGetTime(), watching_ = watching; }  // after aptMainLoop, where the HOME Menu may hold us for minutes
    void end() {
        if (watching_) {
            const u64 took = osGetTime() - began_;
            worst_ = std::max(worst_, took);
            ++frames_;
            if (took > 100) ++slow_;
        }
    }

    // Only while no download is writing to the log.
    void report() {
        if (frames_ > 0) {
            trinity::appendLog(kLogFile, "tela, com capas baixando: " + std::to_string(frames_) + " quadros, " +
                               std::to_string(slow_) + " acima de 100 ms, o pior de " + std::to_string(worst_) + " ms");
        }
        worst_ = 0, frames_ = slow_ = 0;
        watching_ = false;
    }

private:
    u64 began_ = 0, worst_ = 0;
    int frames_ = 0, slow_ = 0;
    bool watching_ = false;
};

std::string describe(const trinity::ctr::CoverDownloader& covers, bool wanted) {
    using State = trinity::ctr::CoverDownloader::State;
    if (!wanted) return {};
    if (covers.state() == State::NoInternet) return trinity::say("No internet", "Sem internet");
    return covers.state() == State::Working && covers.left() > 0 ? trinity::language == trinity::Language::Portuguese ? "Faltam " + std::to_string(covers.left()) : std::to_string(covers.left()) + " left" : std::string();
}

}  // namespace

int main() {
    trinity::adoptOldFolder("sdmc:/lireos-trinity", "sdmc:/trinity");  // before anything reads or writes there
    trinity::Canvas canvas;
    if (!canvas.ready()) return 1;

    trinity::PreferencesStore store(kConfigFolder);
    trinity::Preferences preferences;
    store.load(preferences);
    trinity::language = preferences.language;

    trinity::Library library;
    library.setFavorites(preferences.favorites);
    library.setRecent(preferences.recent);
    std::set<std::string> known;
    for (trinity::GameEntry& game : trinity::loadCatalog(kCatalogFile)) {
        // A suspicious file is read every time: the player may have replaced it with a good copy.
        if (game.availability == trinity::Availability::PendingValidation) known.insert(game.id);
        library.upsert(std::move(game));
    }
    trinity::Browser browser(library, preferences.selectedId);
    browser.selectTab(trinity::Browser::kRecentTab);
    if (browser.games().empty()) browser.selectTab(trinity::Browser::kGamesTab);
    trinity::RomScanner scanner(preferences.gbaFolders, std::move(known));
    bool listChecked = false;  // against the card

    bool downloadCovers = preferences.downloadCovers;
    trinity::ctr::PreferencesWriter writer(store);
    const auto current = [&] {
        trinity::Preferences next = preferences;
        next.favorites = library.favorites();
        next.selectedId = browser.selectedId();
        next.recent = library.recent();
        next.downloadCovers = downloadCovers;
        next.language = trinity::language;
        return next;
    };
    bool cardBehind = false;  // a writing failed, maybe halfway: it has to be done again even if the player changed back
    // The writing that just ended. Only what reached the card counts as saved.
    const auto finishWriting = [&] {
        const bool saved = writer.finish();
        cardBehind = !saved;
        if (saved) preferences = writer.writing();
        return saved;
    };
    // Until this, a writing that is still going may fail, and unsaved() does not know.
    const auto settle = [&] {
        if (!writer.idle()) writer.wait(), finishWriting();
    };
    // The screen waits: only for what cannot go on without it.
    const auto save = [&] {
        settle();
        writer.start(current());
        writer.wait();
        return finishWriting();
    };
    trinity::Status status;
    // Once the scan ends. True if games are gone: the browser has to look at the library again.
    const auto checkList = [&] {
        if (listChecked || !scanner.progress().done) return false;
        listChecked = true;
        if (scanner.progress().unreadable) return false;  // games that were not seen may still be there
        const bool gone = library.keepOnly(scanner.found());
        mkdir("sdmc:/trinity", 0777);  // usually there already, from the preferences
        mkdir(kConfigFolder, 0777);
        trinity::saveCatalog(kCatalogFile, library.query({}));
        return gone;
    };
    const auto tellProgress = [&] {
        const trinity::ScanProgress& scan = scanner.progress();
        const bool telling = !scan.done && scan.fresh >= kLongRead;
        const std::size_t known = scan.listed - scan.fresh;
        status.readTotal = telling ? static_cast<int>(scan.fresh) : 0;
        status.readDone = telling && scan.files > known ? static_cast<int>(scan.files - known) : 0;
        status.readAgain = known > 0;
    };
    // What the player set on purpose and the card does not have yet.
    const auto unsaved = [&] {
        const trinity::Preferences& last = writer.idle() ? preferences : writer.writing();
        return (writer.idle() && cardBehind) || library.favorites() != last.favorites || library.recent() != last.recent || downloadCovers != last.downloadCovers ||
               trinity::language != last.language;
    };
    status.console = trinity::ctr::probeConsole();
    status.saved = trinity::savedNames(kSaveFolder);
    const trinity::ctr::Launcher launcher(status.console);

    trinity::ctr::CoverReader reader(kCoverFolder);
    std::string arrived;  // a cover that finished downloading while the reader was looking for it
    trinity::ctr::CoverDownloader covers(kCoverFolder);
    FrameWatch watch;
    int stillFrames = 0;  // since the player last moved
    bool coversAsked = false;
    int offlineFrames = 0;  // since the downloads gave up
    std::set<std::string> withoutCover;
    std::string described;  // id of the game that status.info is about
    bool saveAsked = false;   // to be written as soon as the writer is free
    bool saveHidden = false;  // the player already read that the card does not take the preferences
    bool saveTold = false;    // the failure was on the screen, and not under another notice
    std::set<std::string> twins;  // the other copies the question was about
    bool asked = false;    // the question about deleting it is on the screen
    hidSetRepeatParameters(18, 6);
    hidScanInput();  // the A that opened Trinity may still be down: it must not open a game
    // aptMainLoop handles HOME, sleep and power; it returns false when the system asks us to close.
    while (aptMainLoop()) {
        watch.begin(covers.busy() && covers.state() == trinity::ctr::CoverDownloader::State::Working);
        if (!covers.busy()) watch.report();
        hidScanInput();
        const bool pressed = hidKeysDown() != 0;
        touchPosition finger;
        hidTouchRead(&finger);
        const bool dismissed = (hidKeysDown() & KEY_TOUCH) && status.notice.empty() && trinity::onNotice(status, finger.py);  // it covers buttons: a tap takes it away
        const auto favorites = pressed ? library.favorites() : std::vector<std::string>();
        if (status.readTotal > 0) gesture = {};
        else readInput(browser, status);  // the list is still changing under the player's fingers
        // The same frame may change the list and ask to play: whatever draws next needs the carousel to match the list.
        status.carousel.follow(browser.selectedIndex(), browser.games().size(), browser.tab());
        if (browser.takeJump()) status.letterFrames = 60;
        else if (pressed) status.letterFrames = 0;
        else if (status.letterFrames > 0) --status.letterFrames;
        if (pressed) status.notice.clear();
        // The player was told that the card does not take the changes: from then on nothing stops them.
        const bool told = saveTold || saveHidden;
        if (hidKeysDown() & KEY_START) {
            settle();
            if (told || !unsaved() || save()) break;
            status.saveFailed = saveTold = true;
            status.notice = trinity::say("Changes not saved. START leaves anyway.", "Não salvou as mudanças. START sai mesmo assim.");
        }
        stillFrames = hidKeysHeld() != 0 || !status.carousel.settled() ? 0 : std::min(stillFrames + 1, 1000);
        covers.setQuiet(stillFrames > 20);
        const auto draw = [&] {
            trinity::drawScreens(canvas, browser, status);
            ++status.openingFrame;
        };
        const bool play = browser.takePlayRequest();
        std::optional<trinity::GameEntry> game;  // a copy: the list may change, or lose it, while the rest loads
        if (play) {
            game = *browser.selected();
            status.opening = true;
            status.openingFrame = 0;
            // Only the whole list tells if another game has the same name.
            // HOME, the lid and POWER still work while it waits.
            while (!scanner.progress().done && aptMainLoop()) {
                for (auto& game : scanner.step(kEntriesPerFrame)) library.upsert(std::move(game));
                browser.refresh();
                status.carousel.follow(browser.selectedIndex(), browser.games().size(), browser.tab());
                tellProgress();
                draw();
            }
            tellProgress();
            if (checkList()) {
                browser.refresh();
                status.carousel.follow(browser.selectedIndex(), browser.games().size(), browser.tab());
            }
        }
        if (play && aptShouldClose()) break;
        if (play && !scanner.found().count(game->id)) {  // it was on the kept list only
            status.notice = scanner.progress().unreadable ? trinity::say("The SD card did not answer: open Trinity again", "O cartão não respondeu: abra o Trinity de novo") : trinity::say("Game not found on the SD card", "Jogo não encontrado no cartão");
        } else if (play && library.sharesSaveName(*game)) {
            status.notice = trinity::say("Repeated name: rename one of the files.", "Nome repetido: renomeie um dos arquivos.");
        } else if (play) {
            covers.cancel();
            while ((covers.busy() || !(reader.idle() || reader.ready())) && aptMainLoop()) draw();  // the network has to be closed before the console changes mode
            if (aptShouldClose()) break;
            covers.join();
            watch.report();
            coversAsked = false;  // if the game does not open, they go on
            draw(), draw();  // the second waits for the first to reach the screen
            const auto recent = library.recent();
            settle();
            const bool matters = unsaved();  // a favorite or a setting, not only the game that is about to be played
            library.markPlayed(game->id);
            // The game may take over from inside open(): this is the last chance to save, and to say that it failed.
            if (!save() && matters && !told) {
                saveTold = true;
                status.notice = trinity::say("Changes not saved. A plays anyway.", "Não salvou as mudanças. A joga mesmo assim.");
            } else {
                status.notice = launcher.open(*game, draw, [&] { status.leaving = true; });
                status.leaving = false;
                if (status.notice.empty()) break;
            }
            library.setRecent(recent);  // it was not played after all
            saveHidden = false, status.saveFailed = unsaved() && !save();
        }
        status.opening = false;
        // After a failure every press tries again, and the notice stays until the card takes it or a tap hides it.
        if (pressed) {
            if (dismissed) saveHidden = true, status.saveFailed = false;
            if (library.favorites() != favorites) saveHidden = false;  // a new failure is news
            saveAsked = saveAsked || unsaved();
        }

        bool changed = false;
        if (!scanner.progress().done) {
            auto found = scanner.step(kEntriesPerFrame);
            if (!found.empty()) status.reading = found.back().displayName;
            for (auto& game : found) library.upsert(std::move(game));
            changed = !found.empty();
        }
        if (checkList()) changed = true;
        if (changed) {
            browser.refresh();  // the browser points into the library: always before it is used again
            status.carousel.follow(browser.selectedIndex(), browser.games().size(), browser.tab());
        }
        status.scanning = !scanner.progress().done;
        tellProgress();
        status.folderUnreadable = scanner.progress().unreadable;

        // What the question about deleting says. Returns whether it is not what it said before.
        const auto readQuestion = [&](const trinity::GameEntry& entry) {
            const auto before = std::make_tuple(status.saveGoes, status.saveShared, twins);
            const bool saved = trinity::hasSaveFiles(kSaveFolder, entry.path);
            const bool shared = library.sharesSaveName(entry);
            status.saveGoes = saved && !shared;
            status.saveShared = saved && shared;
            status.twinFolder = library.folderApart(entry);
            status.folder = trinity::wholeFolder(entry.path);
            status.folderMarks = library.foldersPart(entry);
            twins = library.twins(entry);
            return before != std::make_tuple(status.saveGoes, status.saveShared, twins);
        };
        if (browser.takeEraseRequest()) {
            const trinity::GameEntry gone = *browser.selected();  // a copy: the library is about to forget it
            if (!scanner.progress().done) {
                status.notice = trinity::say("Wait for the list to finish loading.", "Espere a lista terminar de carregar.");
            } else if (scanner.progress().unreadable || !scanner.found().count(gone.id)) {  // a game that was not seen may share the save
                status.notice = trinity::say("The SD card did not answer: open Trinity again", "O cartão não respondeu: abra o Trinity de novo");
            } else if (readQuestion(gone)) {  // the scan found or lost a copy just now: the answer was to another question
                browser.handle(trinity::Action::Erase);
                status.notice = trinity::say("The list changed. Check and confirm again.", "A lista mudou. Confira e confirme de novo.");
            } else if (twins.size() > kMostTwins) {
                status.notice = trinity::say("Too many copies: delete it on a computer.", "Cópias demais: apague pelo computador.");
            } else if (unlink(gone.path.c_str()) != 0 && errno != ENOENT) {
                trinity::appendLog(kLogFile, "apagar " + gone.path + ": erro " + std::to_string(errno));
                status.notice = trinity::say("Could not delete the game.", "Não consegui apagar o jogo.");
            } else {
                // The engine names the save after the file: a game of the same name in another folder still uses it.
                // And only what the question said: the list may have changed since.
                const bool clean = !status.saveGoes || library.sharesSaveName(gone) || trinity::eraseSave(kSaveFolder, gone.path);
                if (gone.favorite) library.toggleFavorite(gone.id);
                library.forget(gone.id);
                const bool listed = trinity::saveCatalog(kCatalogFile, library.query({}));  // if not, the next scan notices
                trinity::appendLog(kLogFile, "apagado " + gone.path + (clean ? "" : ", mas o save ficou") + (listed ? "" : ", lista antiga"));
                saveHidden = false, status.saveFailed = unsaved() && !save();
                status.saved = trinity::savedNames(kSaveFolder);
                browser.refresh();
                status.carousel.follow(browser.selectedIndex(), browser.games().size(), browser.tab());
                status.notice = clean ? trinity::say("Game deleted.", "Jogo apagado.") : trinity::say("Game deleted, but the save stayed on the card.", "Jogo apagado, mas o save ficou no cartão.");
            }
        }

        if (browser.takeLanguageSwitch()) {
            using trinity::Language;
            trinity::language = trinity::language == Language::English ? Language::Portuguese : Language::English;
            saveHidden = false, saveAsked = true;
        }
        const bool switched = browser.takeCoverSwitch();
        if (switched && !downloadCovers && !trinity::ctr::wifiConnected()) {
            status.notice = trinity::say("No Wi-Fi. Connect the console first.", "Sem Wi-Fi. Conecte o console para ligar.");
        } else if (switched) {
            downloadCovers = !downloadCovers;
            saveHidden = false, saveAsked = true;
            covers.cancel();
            coversAsked = false;
        }
        if (writer.ready()) {
            const bool saved = finishWriting();
            if (saved) saveHidden = false;
            status.saveFailed = !saved && !saveHidden;
        }
        if (saveAsked && writer.idle()) {
            saveAsked = false;
            if (unsaved()) writer.start(current());
            else status.saveFailed = false;  // changed back before the card took it
        }
        const bool offline = covers.state() == trinity::ctr::CoverDownloader::State::NoInternet;
        offlineFrames = offline && !covers.busy() ? offlineFrames + 1 : 0;
        if (offlineFrames > 30 * 60) coversAsked = false;  // the Wi-Fi may be on by now
        if (downloadCovers && !coversAsked && !status.scanning && !covers.busy()) {
            coversAsked = true;
            covers.start(codesByDistance(library, browser));
        }
        for (const std::string& code : covers.takeFinished()) {
            withoutCover.erase(code);
            if (!reader.idle() && reader.code() == code) arrived = code;
        }
        status.downloadCovers = downloadCovers;
        status.covers = describe(covers, downloadCovers);

        // At most one new cover per frame, and never while they slide: even the copy would make them stutter.
        if (status.carousel.settled()) {
            const std::vector<std::string> wanted = trinity::shownCovers(browser, status.carousel);
            const bool room = canvas.roomForCover(wanted);  // if not, the next frame will have some
            if (reader.ready() && room) {
                const std::string code = reader.code();
                const std::vector<u8> cover = reader.take();
                if (!cover.empty()) canvas.loadCover(code, cover, wanted);
                if (!canvas.hasCover(code) && arrived != code) withoutCover.insert(code);
                arrived.clear();
            }
            for (const std::string& code : wanted) {
                if (!reader.idle() || !room) break;
                if (!canvas.hasCover(code) && !withoutCover.count(code)) reader.request(code);
            }
        }
        const trinity::GameEntry* chosen = browser.selected();
        if (described != (chosen ? chosen->id : "")) {
            described = chosen ? chosen->id : "";
            const std::string_view table(reinterpret_cast<const char*>(games_txt), games_txt_size);
            status.info = chosen ? trinity::findGameInfo(table, chosen->code).value_or(trinity::GameInfo()) : trinity::GameInfo();
        }
        const bool asking = chosen && browser.screen() == trinity::Screen::Erase;
        if (asking && (!asked || changed)) {  // the scan may still find another game that uses the save
            readQuestion(*chosen);
            struct stat file{};
            const bool sized = stat(chosen->path.c_str(), &file) == 0;
            status.fileSize = sized ? std::to_string(std::max<long long>(1, (file.st_size + 524288LL) / 1048576)) + " MB" : "";
        }
        asked = asking;
        trinity::drawScreens(canvas, browser, status);
        if (!status.saveFailed) saveTold = false;
        else if (status.notice.empty()) saveTold = true;
        watch.end();
    }
    covers.cancel();
    covers.join();
    watch.report();
    settle();
    if (browser.selectedId() != preferences.selectedId || unsaved()) {
        // The system is closing us and nothing can be shown any more: insist once.
        if (!save() && !save()) trinity::appendLog(kLogFile, "preferencias nao gravadas na saida");
    }
    return 0;
}
