#pragma once

#include <set>
#include <string>
#include <vector>

#include "domain/console_info.hpp"
#include "domain/game_info.hpp"
#include "infrastructure/storage/save_probe.hpp"
#include "presentation/canvas.hpp"
#include "presentation/navigation/browser.hpp"
#include "presentation/navigation/carousel.hpp"

namespace trinity {

struct Status {
    ConsoleInfo console;
    GameInfo info;                  // of the selected game
    std::set<std::string> saved;    // names of the games with a save
    bool saveGoes = false;          // deleting the selected game deletes a save as well
    bool saveShared = false;        // it does not, because another game uses it
    std::string twinFolder;         // folder of this one, if there is another of the same name
    std::vector<std::string> folderLines;  // the whole path of that folder, from folderLines()
    std::string fileSize;           // of the same game, empty if the card did not tell
    Carousel carousel;
    bool downloadCovers = true;
    std::string covers;             // what the downloads are doing, if anything
    bool scanning = false;
    int readDone = 0, readTotal = 0;  // progress of a long read of the card; no total: nothing worth telling
    std::string reading;              // the last game read
    bool readAgain = false;           // some games were known already: only the new ones are read
    bool saveFailed = false;
    bool opening = false;           // a game was chosen and is being opened
    bool leaving = false;           // from here on nothing of ours runs until the engine starts: the last picture stays
    int letterFrames = 0;           // how long the letter just touched stays on the list
    int openingFrame = 0;           // moves the bar
    std::string notice;             // why a game did not open; cleared by the next press
    bool folderUnreadable = false;  // a folder exists, but the card failed while reading it
};

// The rows of the list. They answer when the finger leaves, because it may be there to drag them.
bool onList(const Browser& browser, int x, int y);
const GameEntry* gameAt(const Browser& browser, int x, int y);  // of the row there, if any
// A notice covers the buttons at the bottom: they must not answer under it.
bool onNotice(const Status& status, int y);
// `up` is how far the finger went, in pixels. Returns the part that became whole rows.
int dragList(Browser& browser, int up);
// A folder in up to two lines of the question. If it does not fit, what is left out is never what tells it from the
// others, at `marks`. Measures letter by letter: once per question, not once per frame.
std::vector<std::string> folderLines(const Canvas& canvas, const std::string& folder, const std::vector<std::size_t>& marks);
void drawScreens(Canvas& canvas, const Browser& browser, const Status& status);
void handleTouch(Browser& browser, int x, int y);
bool onLetters(const Browser& browser, int x, int y);
// A finger on the letters beside the list, just down or, if `slid`, moving over them.
void touchLetters(Browser& browser, int y, bool slid);
// Codes of the pictures on the top screen and of the next to slide in, by urgency.
std::vector<std::string> shownCovers(const Browser& browser, const Carousel& carousel);

}  // namespace trinity
