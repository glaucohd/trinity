#include "presentation/screens/screens.hpp"

#include "domain/language.hpp"
#include "presentation/navigation/letter_rail.hpp"
#include "presentation/theme.hpp"

#include <algorithm>
#include <cmath>

namespace trinity {

namespace {

using Align = Canvas::Align;
using Icon = Canvas::Icon;

// Bottom screen, 320 x 240.
constexpr int kMargin = 10, kRowW = 300;
constexpr int kBandH = 38;
constexpr int kTabMiddle[] = {75, 156, 237};
constexpr int kRowY = 43, kRowH = 26, kRowStep = 27;
constexpr int kLettersX = 288, kLettersW = 26, kLettersY = 43, kLetterH = 16;
constexpr int kFooterLine = 205, kFooterMiddle = 223;
constexpr int kGearX = 19, kHintX = 57, kHintY = 145, kHintA = 254;           // the list
constexpr int kHintBack = 14, kHintSwitch = 118, kHintLanguage = 220;          // the other screens
constexpr int kValueY = 43, kValueStep = 27, kLanguageRow = 4, kCoversRow = 5;
constexpr int kNoticeY = 204;
constexpr int kLanguageX = 150, kLanguageW = 78;  // two buttons side by side
constexpr int kEraseButtonX = 70, kEraseButtonY = 102, kEraseButtonH = 34;

// Only about the file. If the console is the problem, pressing A says which.
bool canPlay(const GameEntry& game) {
    return game.availability != Availability::Invalid && game.availability != Availability::Missing;
}

// Empty when there is nothing to warn about.
const char* problemOf(const GameEntry& game) {
    switch (game.availability) {
        case Availability::PendingValidation: return "";
        case Availability::Suspicious: return say("Suspicious file: it may not open", "Arquivo suspeito: pode não abrir");
        case Availability::Invalid: return say("Unreadable file", "Arquivo ilegível");
        case Availability::Missing: return say("Not found on the SD card", "Não encontrado no cartão");
    }
    return "";
}

// The chosen box is large in the centre; the others shrink and fade as they leave it.
void drawCarousel(Canvas& canvas, const Browser& browser, const Carousel& carousel) {
    struct Box {
        int slot;
        float offset;
    };
    std::vector<Box> boxes;
    const int middle = static_cast<int>(std::lround(carousel.position()));
    for (int slot = middle - 2; slot <= middle + 2; ++slot) {
        const float offset = static_cast<float>(slot) - carousel.position();
        if (carousel.has(slot) && std::fabs(offset) < 2.0f) boxes.push_back({slot, offset});
    }
    std::sort(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return std::fabs(a.offset) > std::fabs(b.offset); });
    for (const Box& box : boxes) {
        const float away = std::fabs(box.offset), near = std::min(away, 1.0f), far = std::max(away - 1.0f, 0.0f);
        const float shift = near * 132 + far * 56;
        const GameEntry& game = *browser.games()[carousel.game(box.slot)];
        canvas.cover(game.code, 200 + (box.offset < 0 ? -shift : shift), 109, 134 - near * 34 - far * 24,
                     near * 0.42f + far * 0.58f);
    }
}

// A line that steps up near its right end.
void stepLine(Canvas& canvas, int x0, int x1, int x2, int y, u32 color) {
    canvas.rect(x0, y, x1 - x0, 1, color);
    canvas.line(x1, y, x1 + 8, y - 8, color);
    canvas.rect(x1 + 8, y - 8, x2 - x1 - 8, 1, color);
}

// In place of the covers, which would jump around while the list fills up.
void drawReading(Canvas& canvas, const Status& status) {
    constexpr int kLeft = 70, kWidth = 260, kTop = 122;
    canvas.text(status.readAgain ? say("Reading the new games", "Lendo os jogos novos") : say("Reading your games", "Lendo os seus jogos"), 200, 88, Font::Title, theme::kText, Align::Center);
    canvas.roundRect(kLeft, kTop, kWidth, 12, 6, theme::kBand);
    const int done = std::min(status.readDone, status.readTotal);
    canvas.roundRect(kLeft, kTop, std::max(12, kWidth * done / status.readTotal), 12, 6, theme::kAccent);
    canvas.text(std::to_string(done) + say(" of ", " de ") + std::to_string(status.readTotal), 200, 152, Font::Body, theme::kText, Align::Center);
    canvas.text(say("This may take a while.", "Isso pode levar um tempo."), 200, 178, Font::Small, theme::kTextSecondary, Align::Center);
    canvas.text(say("Next time, the list opens right away.", "Da próxima vez, a lista abre na hora."), 200, 196, Font::Small, theme::kTextSecondary, Align::Center);
}

// The save, on the list: 11 x 11.
void disk(Canvas& canvas, int x, int y, u32 color, u32 behind) {
    canvas.roundRect(x, y, 11, 11, 2, color);
    canvas.rect(x + 3, y + 1, 5, 3, behind);
    canvas.rect(x + 4, y + 6, 3, 3, behind);
}

bool hasSave(const Status& status, const GameEntry& game) { return status.saved.count(game.displayName) != 0; }

// "Action · 2004 · Has a save": only what is known.
std::string describe(const GameEntry& game, const Status& status) {
    std::string line;
    for (const std::string& part : {genreName(status.info.genre), status.info.year, std::string(hasSave(status, game) ? say("Has a save", "Tem save") : "")}) {
        if (!part.empty()) line += (line.empty() ? "" : "  ·  ") + part;
    }
    return line;
}

void drawTop(Canvas& canvas, const Browser& browser, const Status& status) {
    canvas.rect(0, 0, 400, 37, theme::kBand);
    canvas.icon(Icon::Wordmark, 14, 12, theme::kText);
    canvas.rect(108, 9, 1, 19, theme::kAccent);
    canvas.handheld(118, 6);
    stepLine(canvas, 174, 322, 388, 28, theme::kAccent);
    canvas.icon(Icon::Slashes, 360, 6, theme::kAccent);

    if (status.readTotal > 0) return drawReading(canvas, status);
    const GameEntry* game = browser.selected();
    if (!game) {
        const bool favorites = browser.tab() == Browser::kFavoritesTab;
        const bool recent = browser.tab() == Browser::kRecentTab;
        const char* title = favorites ? say("No favorites", "Nenhum favorito") : recent ? say("Nothing played yet", "Nada jogado ainda") : say("No GBA games", "Nenhum jogo de GBA");
        const char* hint = favorites ? say("Press Y on a game to add it", "Pressione Y em um jogo para adicioná-lo") : recent ? say("The last games you open stay here", "Os últimos jogos que você abrir ficam aqui") : say("Put .gba files in the roms/gba folder", "Coloque arquivos .gba na pasta roms/gba");
        if (!favorites && !recent && status.folderUnreadable) title = say("Incomplete reading", "Leitura incompleta"), hint = say("The SD card did not answer everything", "O cartão não respondeu a tudo");
        if (status.scanning) title = say("Looking for games", "Procurando jogos"), hint = say("Reading the SD card", "Lendo o cartão");
        canvas.text(title, 200, 112, Font::Title, theme::kText, Align::Center);
        canvas.text(hint, 200, 142, Font::Small, theme::kTextSecondary, Align::Center);
        return;
    }

    drawCarousel(canvas, browser, status.carousel);

    constexpr int kMost = 300, kStar = 24;
    const auto lines = canvas.wrap(browser.title(browser.selectedIndex()), Font::Body, game->favorite ? kMost - kStar : kMost, 1);
    const std::string name = lines.empty() ? "" : lines.front();
    const int width = canvas.textWidth(name, Font::Body) + (game->favorite ? kStar : 0);
    canvas.text(name, 200 - width / 2, 188, Font::Body, theme::kText);
    if (game->favorite) canvas.icon(Icon::Star, 200 + width / 2 - 15, 180, theme::kAccent);
    const std::string problem = problemOf(*game);
    canvas.text(problem.empty() ? describe(*game, status) : problem, 200, 206, Font::Small,
                problem.empty() ? theme::kTextSecondary : theme::kWarning, Align::Center);
    canvas.text(say("SELECT: settings", "SELECT: ajustes"), 14, 227, Font::Small, theme::kTextSecondary);
    canvas.text(std::to_string(browser.selectedIndex() + 1) + say(" of ", " de ") + std::to_string(browser.games().size()), 386, 227, Font::Small,
                theme::kTextSecondary, Align::Right);
}

void shoulder(Canvas& canvas, char button, int x) {
    canvas.roundRect(x, 11, 22, 16, 4, theme::kAccent);
    canvas.key(button, x + 11, 19, theme::kOnAccent);
}

void drawTabs(Canvas& canvas, const Browser& browser) {
    const char* const names[] = {say("Recent", "Recentes"), say("Games", "Jogos"), say("Favorites", "Favoritos")};
    canvas.rect(0, 0, 320, kBandH, theme::kBand);
    shoulder(canvas, 'L', 8);
    shoulder(canvas, 'R', 290);
    for (std::size_t tab = 0; tab < Browser::kTabs; ++tab) {
        const bool open = tab == browser.tab();
        canvas.text(names[tab], kTabMiddle[tab], 19, Font::Body, open ? theme::kText : theme::kTextSecondary, Align::Center);
        if (open) canvas.rect(kTabMiddle[tab] - 34, kBandH - 4, 68, 3, theme::kAccent);
    }
}

LetterRail railOf(const Browser& browser) {
    const std::size_t letters = browser.letters().size();
    return {letters < 2 ? 0 : static_cast<int>(letters)};
}

void drawLetters(Canvas& canvas, const Browser& browser) {
    const LetterRail rail = railOf(browser);
    canvas.roundRect(kLettersX, kLettersY, kLettersW, rail.cells() * kLetterH, 6, theme::kBand);
    const int here = rail.cellOf(static_cast<int>(browser.letters().find(browser.letter())));
    for (int cell = 0; cell < rail.cells(); ++cell) {
        const int middle = kLettersY + cell * kLetterH + kLetterH / 2;
        if (cell == here) canvas.roundRect(kLettersX + 2, middle - 8, kLettersW - 4, 16, 4, theme::kAccent);
        // Where the player is always shows, even if there was no room for that letter.
        const char letter = cell == here ? browser.letter() : browser.letters()[static_cast<std::size_t>(rail.written(cell))];
        canvas.text(std::string(1, letter), kLettersX + kLettersW / 2, middle, Font::Small, cell == here ? theme::kOnAccent : theme::kTextSecondary, Align::Center);
    }
}

// Button letter in a circle plus its label, greyed out while the action does nothing.
void hint(Canvas& canvas, char button, const char* label, int x, bool enabled = true, int middle = kFooterMiddle) {
    canvas.roundRect(x, middle - 9, 18, 18, 9, enabled ? theme::kAccent : theme::kDivider);
    canvas.key(button, x + 9, middle, enabled ? theme::kOnAccent : theme::kTextSecondary);
    canvas.text(label, x + 23, middle, Font::Small, enabled ? theme::kText : theme::kTextSecondary);
}

void drawFooter(Canvas& canvas) { canvas.rect(kMargin, kFooterLine, kRowW, 1, theme::kAccent); }

void split(Canvas& canvas, int x) { canvas.rect(x, kFooterMiddle - 8, 1, 16, theme::kDivider); }

// The rows make room for the letters.
int rowWidth(const Browser& browser) { return railOf(browser).letters > 0 ? kLettersX - 6 - kMargin : kRowW; }

void drawLibrary(Canvas& canvas, const Browser& browser, const Status& status) {
    drawTabs(canvas, browser);
    const auto& games = browser.games();
    const bool letters = railOf(browser).letters > 0;
    const int width = rowWidth(browser);
    for (std::size_t row = 0; row < Browser::kVisibleRows && browser.firstVisible() + row < games.size(); ++row) {
        const std::size_t index = browser.firstVisible() + row;
        const GameEntry& game = *games[index];
        const int y = kRowY + static_cast<int>(row) * kRowStep;
        const bool selected = index == browser.selectedIndex();
        if (selected) {
            canvas.roundRect(kMargin, y, width, kRowH, 2, theme::kSelected);
            canvas.rect(kMargin, y, 5, kRowH, theme::kAccent);
        }
        const bool last = row + 1 == Browser::kVisibleRows || index + 1 == games.size();
        if (!last && !selected && index + 1 != browser.selectedIndex()) canvas.rect(kMargin, y + kRowH, width, 1, theme::kDivider);  // the chosen row needs none
        int end = kMargin + width - 8;
        if (game.favorite) canvas.icon(Icon::Star, end -= 15, y + 5, theme::kAccent), end -= 5;
        if (hasSave(status, game)) {
            end -= 11;
            disk(canvas, end, y + 8, selected ? theme::kAccent : theme::kTextSecondary, selected ? theme::kSelected : theme::kBackground);
            end -= 5;
        }
        const u32 ink = canPlay(game) ? theme::kText : theme::kTextSecondary;
        canvas.text(browser.title(index), 24, y + kRowH / 2, Font::Body, ink, Align::Left, end - 24);
    }
    if (letters) {
        drawLetters(canvas, browser);
    } else if (games.size() > Browser::kVisibleRows) {
        constexpr int kTrack = static_cast<int>(Browser::kVisibleRows) * kRowStep - 1;
        const int size = std::max(12, kTrack * static_cast<int>(Browser::kVisibleRows) / static_cast<int>(games.size()));
        const int offset = (kTrack - size) * static_cast<int>(browser.firstVisible()) /
                           static_cast<int>(games.size() - Browser::kVisibleRows);
        canvas.rect(314, kRowY + offset, 2, size, theme::kAccent);
    }
    if (status.letterFrames > 0 && browser.selected()) {
        const int middle = kRowY + static_cast<int>(Browser::kVisibleRows) * kRowStep / 2;
        canvas.roundRect(228, middle - 24, 48, 48, 8, theme::kAccent);
        canvas.text(std::string(1, browser.letter()), 252, middle, Font::Title, theme::kOnAccent, Align::Center);
    }

    drawFooter(canvas);
    canvas.icon(Icon::Gear, kGearX, kFooterMiddle - 9, theme::kAccent);  // opens the settings with the stylus
    if (browser.selected()) {
        hint(canvas, 'X', say("Delete", "Apagar"), kHintX);
        hint(canvas, 'A', say("Play", "Jogar"), kHintA, canPlay(*browser.selected()));
        hint(canvas, 'Y', browser.selected()->favorite ? say("Unfavorite", "Desfavoritar") : say("Favorite", "Favoritar"), kHintY);
        split(canvas, kHintX - 7);
        split(canvas, kHintY - 7);
        split(canvas, kHintA - 7);
    }
}

// In place of the list, whose buttons do nothing until the read is over.
void drawWait(Canvas& canvas, const Status& status) {
    canvas.rect(0, 0, 320, kBandH, theme::kBand);
    canvas.text(say("Preparing the list", "Preparando a lista"), kMargin + 4, 19, Font::Body, theme::kText);
    canvas.icon(Icon::Slashes, 282, 14, theme::kAccent);
    canvas.text(say("Please wait", "Aguarde um pouco"), 160, 96, Font::Title, theme::kText, Align::Center);
    canvas.text(say("The games show up here when it is done.", "Os jogos aparecem aqui quando terminar."), 160, 124, Font::Small, theme::kTextSecondary, Align::Center);
    canvas.roundRect(kMargin, 152, kRowW, kRowH, 6, theme::kBand);
    if (!status.reading.empty()) canvas.text(say("Reading: ", "Lendo: ") + status.reading, 160, 152 + kRowH / 2, Font::Small, theme::kText, Align::Center, kRowW - 24);
    drawFooter(canvas);
}

void drawTitle(Canvas& canvas, const std::string& title) {
    canvas.rect(0, 0, 320, kBandH, theme::kBand);
    canvas.text(title, kMargin + 4, 19, Font::Body, theme::kText, Align::Left, 262);
    canvas.icon(Icon::Slashes, 282, 14, theme::kAccent);
}

void drawValueRow(Canvas& canvas, const char* label, const std::string& value, int row) {
    const int y = kValueY + row * kValueStep;
    canvas.text(label, kMargin + 4, y + 13, Font::Small, theme::kTextSecondary);
    canvas.text(value, kMargin + kRowW - 4, y + 13, Font::Body, theme::kText, Align::Right, kRowW - 20 - canvas.textWidth(label, Font::Small));
    canvas.rect(kMargin, y + 26, kRowW, 1, theme::kDivider);
}

// A path in up to `most` lines, broken anywhere. If it is longer, the start is what goes.
std::vector<std::string> pathLines(const Canvas& canvas, const std::string& path, int width, std::size_t most) {
    std::vector<std::string> lines(1);
    for (std::size_t at = 0; at < path.size();) {
        std::size_t next = at + 1;
        while (next < path.size() && (static_cast<unsigned char>(path[next]) & 0xC0) == 0x80) ++next;  // a whole letter
        const std::string letter = path.substr(at, next - at);
        if (canvas.textWidth(lines.back() + letter, Font::Small) > width) lines.emplace_back();
        lines.back() += letter;
        at = next;
    }
    if (lines.size() > most) {
        lines.erase(lines.begin(), lines.end() - static_cast<std::ptrdiff_t>(most));
        std::string& first = lines.front();
        while (!first.empty() && canvas.textWidth("..." + first, Font::Small) > width) {
            do first.erase(0, 1);
            while (!first.empty() && (static_cast<unsigned char>(first.front()) & 0xC0) == 0x80);
        }
        first = "..." + first;
    }
    return lines;
}

// The folder in two lines. If it does not fit, what is left out is never what tells it from the others.
std::vector<std::string> folderLines(const Canvas& canvas, const Status& status, int width) {
    constexpr std::size_t kLines = 2;
    std::vector<std::string> lines = pathLines(canvas, status.folder, width, kLines + 1);
    for (std::size_t letters = 48; lines.size() > kLines && letters >= 1; letters -= letters > 8 ? 4 : 1) {
        lines = pathLines(canvas, aroundMarks(status.folder, status.folderMarks, letters), width, kLines + 1);
    }
    return lines.size() > kLines ? pathLines(canvas, status.folder, width, kLines) : lines;
}

void drawErase(Canvas& canvas, const GameEntry& game, const Status& status) {
    const std::string from = say("Delete from ", "Apagar de ");
    drawTitle(canvas, status.twinFolder.empty() ? say("Delete game", "Apagar jogo")
                                                : from + status.twinFolder);
    if (status.twinFolder.empty()) {
        int y = 58;
        for (const std::string& line : canvas.wrap(game.displayName, Font::Title, kRowW - 20, 2)) {
            canvas.text(line, 160, y, Font::Title, theme::kText, Align::Center);
            y += 24;
        }
    } else {  // there is another one of the same name: the whole path leaves no doubt
        canvas.text(game.displayName, 160, 52, Font::Body, theme::kText, Align::Center, kRowW - 20);
        int y = 71;
        for (const std::string& line : folderLines(canvas, status, kRowW - 20)) {
            canvas.text(line, 160, y, Font::Small, theme::kTextSecondary, Align::Center);
            y += 15;
        }
    }
    const std::string freed = status.fileSize.empty() ? "" : " (" + status.fileSize + ")";
    canvas.text(say("The game", "O jogo") + freed + (status.saveGoes ? say(" and its save will be deleted.", " e o save serão apagados.") : say(" will be deleted.", " será apagado.")), 160, 158, Font::Small,
                theme::kText, Align::Center);
    canvas.text(status.saveShared ? say("The save stays: a game of the same name uses it.", "O save fica: outro jogo de mesmo nome usa ele.") : say("This cannot be undone.", "Não dá para desfazer."), 160, 178, Font::Small, theme::kTextSecondary, Align::Center);
    canvas.roundRect(kEraseButtonX, kEraseButtonY, 320 - 2 * kEraseButtonX, kEraseButtonH, 8, theme::kDanger);
    canvas.roundRect(kEraseButtonX + 22, kEraseButtonY + kEraseButtonH / 2 - 9, 18, 18, 9, theme::kOnDanger);
    canvas.key('A', kEraseButtonX + 31, kEraseButtonY + kEraseButtonH / 2, theme::kDanger);
    canvas.text(say("Delete for good", "Apagar de vez"), kEraseButtonX + 50, kEraseButtonY + kEraseButtonH / 2, Font::Body, theme::kOnDanger);
    drawFooter(canvas);
    hint(canvas, 'B', say("Cancel", "Cancelar"), kHintBack);
}

void drawCoversRow(Canvas& canvas, const Status& status) {
    const int y = kValueY + kCoversRow * kValueStep, right = kMargin + kRowW - 4;
    const bool on = status.downloadCovers;
    canvas.text(say("Download covers", "Baixar capas automático"), kMargin + 4, y + 13, Font::Small, theme::kTextSecondary);
    canvas.text(status.covers, right - 44, y + 13, Font::Small, theme::kText, Align::Right, 100);
    canvas.roundRect(right - 36, y + 4, 36, 18, 9, on ? theme::kAccent : theme::kDivider);
    canvas.roundRect(right - (on ? 15 : 33), y + 7, 12, 12, 6, on ? theme::kOnAccent : theme::kTextSecondary);
    canvas.rect(kMargin, y + 26, kRowW, 1, theme::kDivider);
}

// Everything in both languages, for who cannot read the current one.
void drawLanguageRow(Canvas& canvas) {
    const int y = kValueY + kLanguageRow * kValueStep;
    canvas.text("Language / Idioma", kMargin + 4, y + 13, Font::Small, theme::kTextSecondary);
    canvas.roundRect(kLanguageX, y + 2, 2 * kLanguageW, 22, 6, theme::kBand);
    for (const Language each : {Language::English, Language::Portuguese}) {
        const int x = kLanguageX + (each == Language::Portuguese ? kLanguageW : 0);
        const bool chosen = each == language;
        if (chosen) canvas.roundRect(x + 2, y + 4, kLanguageW - 4, 18, 4, theme::kAccent);
        canvas.text(each == Language::Portuguese ? "Português" : "English", x + kLanguageW / 2, y + 13, Font::Small,
                    chosen ? theme::kOnAccent : theme::kText, Align::Center);
    }
    canvas.rect(kMargin, y + 26, kRowW, 1, theme::kDivider);
}

void drawAbout(Canvas& canvas, const Status& status) {
    const ConsoleInfo& info = status.console;
    drawTitle(canvas, say("Console and settings", "Console e ajustes"));
    drawValueRow(canvas, "Console", describe(info.model) + "  ·  " + describe(info.region), 0);
    drawValueRow(canvas, say("System", "Sistema"), info.systemVersion.value_or(say("Unknown", "Desconhecido")), 1);
    drawValueRow(canvas, "Luma3DS", describeLuma(info), 2);
    drawValueRow(canvas, "Trinity", TRINITY_VERSION, 3);
    drawLanguageRow(canvas);
    drawCoversRow(canvas, status);
    drawFooter(canvas);
    hint(canvas, 'B', say("Back", "Voltar"), kHintBack);
    hint(canvas, 'Y', status.downloadCovers ? say("Turn off", "Desligar") : say("Turn on", "Ligar"), kHintSwitch);
    hint(canvas, 'X', say("Language", "Idioma"), kHintLanguage);
    split(canvas, kHintSwitch - 7);
    split(canvas, kHintLanguage - 7);
}

// The name is on the top screen. No percentage: nobody knows how long the switch takes.
void drawOpening(Canvas& canvas, const GameEntry& game, int frame, bool leaving) {
    stepLine(canvas, 12, 214, 308, 26, theme::kAccent);
    canvas.icon(Icon::Slashes, 281, 5, theme::kAccent);
    canvas.cover(game.code, 160, 94, 112, 0);
    canvas.text(say("Opening the game", "Abrindo o jogo"), 160, 168, Font::Body, theme::kText, Align::Center);
    if (leaving) {  // no bar: it would stop halfway and look like a crash
        canvas.text(say("Please wait...", "Aguarde..."), 160, 189, Font::Small, theme::kTextSecondary, Align::Center);
    } else {
        // A light that crosses the track, clipped at both ends.
        constexpr int kTrackX = 63, kTrackW = 194, kLight = 70;
        canvas.outline(kTrackX - 3, 183, kTrackW + 6, 12, 6, theme::kDivider, theme::kBackground);
        const int head = frame * 4 % (kTrackW + kLight);
        const int from = std::max(0, head - kLight), to = std::min(kTrackW, head);
        if (to - from >= 6) canvas.roundRect(kTrackX + from, 186, to - from, 6, 2, theme::kAccent);
    }
    canvas.icon(Icon::Slashes, 12, 213, theme::kAccent);
    stepLine(canvas, 12, 86, 308, 227, theme::kAccent);
}

}  // namespace

std::vector<std::string> shownCovers(const Browser& browser, const Carousel& carousel) {
    std::vector<std::string> codes{kNoCover};
    for (const int away : {0, 1, -1, 2, -2, 3, -3}) {
        const int slot = carousel.target() + away;
        if (!carousel.has(slot)) continue;
        const std::string& code = browser.games()[carousel.game(slot)]->code;
        if (!code.empty()) codes.push_back(code);
    }
    return codes;
}

void drawScreens(Canvas& canvas, const Browser& browser, const Status& status) {
    canvas.beginFrame();
    canvas.beginTop();
    drawTop(canvas, browser, status);
    canvas.beginBottom();
    if (status.opening && browser.selected()) {
        drawOpening(canvas, *browser.selected(), status.openingFrame, status.leaving);
    } else if (status.readTotal > 0) {
        drawWait(canvas, status);
    } else if (browser.screen() == Screen::About) {
        drawAbout(canvas, status);
    } else if (browser.screen() == Screen::Erase && browser.selected()) {
        drawErase(canvas, *browser.selected(), status);
    } else {
        drawLibrary(canvas, browser, status);
    }
    const std::string notice = status.opening          ? ""
                               : !status.notice.empty() ? status.notice
                               : status.saveFailed      ? say("Could not save to the SD card", "Não consegui salvar no cartão")
                                                        : "";
    if (!notice.empty()) {
        canvas.roundRect(kMargin, kNoticeY, kRowW, 32, 4, theme::kWarning);
        canvas.text(notice, 160, kNoticeY + 16, Font::Small, theme::kOnAccent, Align::Center, kRowW - 16);
    }
    canvas.endFrame();
}

bool onLetters(const Browser& browser, int x, int y) {
    return browser.screen() == Screen::Library && x >= kLettersX - 4 && y >= kLettersY && y < kLettersY + railOf(browser).cells() * kLetterH;
}

bool onList(const Browser& browser, int x, int y) {
    return browser.screen() == Screen::Library && x >= kMargin && x < kMargin + rowWidth(browser) && y >= kRowY && y < kFooterLine;
}

const GameEntry* gameAt(const Browser& browser, int x, int y) {
    const std::size_t index = browser.firstVisible() + static_cast<std::size_t>(std::max(0, y - kRowY) / kRowStep);
    return onList(browser, x, y) && index < browser.games().size() ? browser.games()[index] : nullptr;
}

bool onNotice(const Status& status, int y) { return (!status.notice.empty() || status.saveFailed) && y >= kNoticeY; }

int dragList(Browser& browser, int up) {
    const int rows = up / kRowStep;
    browser.scroll(rows);
    return rows * kRowStep;
}

void touchLetters(Browser& browser, int y, bool slid) {
    const LetterRail rail = railOf(browser);
    if (rail.letters == 0) return;
    const int height = rail.cells() * kLetterH, down = y - kLettersY;
    const int here = rail.cellOf(static_cast<int>(browser.letters().find(browser.letter())));
    if (!slid && std::clamp(down / kLetterH, 0, rail.cells() - 1) == here) return browser.goToLetter(browser.letter());  // what is written there
    const char letter = browser.letters()[static_cast<std::size_t>(slid ? rail.slid(down, height) : rail.tapped(down, height))];
    if (!slid || letter != browser.letter()) browser.goToLetter(letter);
}

void handleTouch(Browser& browser, int x, int y) {
    if (browser.screen() == Screen::Erase) {
        const bool erase = x >= kEraseButtonX && x < 320 - kEraseButtonX && y >= kEraseButtonY && y < kEraseButtonY + kEraseButtonH;
        if (erase) browser.handle(Action::Play);
        else if (y >= kFooterLine && x < kHintSwitch - 7) browser.handle(Action::Back);
        return;
    }
    if (y >= kFooterLine) {
        if (browser.screen() == Screen::About) {
            return browser.handle(x < kHintSwitch - 7 ? Action::Back : x < kHintLanguage - 7 ? Action::ToggleFavorite : Action::Erase);
        }
        if (x < kHintX - 7) return browser.handle(Action::About);
        if (x < kHintY - 7) return browser.handle(Action::Erase);
        const bool play = x >= kHintA - 7;
        browser.handle(play ? Action::Play : Action::ToggleFavorite);
        return;
    }
    if (browser.screen() == Screen::About && y >= kValueY + kLanguageRow * kValueStep) {
        if (y >= kValueY + kCoversRow * kValueStep) return browser.handle(Action::ToggleFavorite);
        const Language touched = x >= kLanguageX + kLanguageW ? Language::Portuguese : Language::English;
        if (x >= kLanguageX && touched != language) browser.handle(Action::Erase);
        return;
    }
    if (browser.screen() != Screen::Library) return;
    if (y < kBandH) {
        browser.selectTab(x < (kTabMiddle[0] + kTabMiddle[1]) / 2 ? 0 : x < (kTabMiddle[1] + kTabMiddle[2]) / 2 ? 1 : 2);
    } else if (y >= kRowY && x >= kMargin && x < kMargin + rowWidth(browser)) {
        browser.tapRow((y - kRowY) / kRowStep);
    }
}

}  // namespace trinity
