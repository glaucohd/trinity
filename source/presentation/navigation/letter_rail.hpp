#pragma once

#include <algorithm>

namespace trinity {

// The letters beside a list. There is room for ten, so with more some are left out: a tap goes to a written one, and
// sliding the finger goes through all of them. No drawing and no libctru, so it is tested on the Mac.
struct LetterRail {
    static constexpr int kMostCells = 10;

    int letters = 0;  // how many the list has

    int cells() const { return std::min(letters, kMostCells); }
    // Which letter is written in a cell. The first and the last always are.
    int written(int cell) const { return cells() < 2 ? 0 : (cell * (letters - 1) + (cells() - 1) / 2) / (cells() - 1); }
    // The cell a letter belongs to, written or not.
    int cellOf(int letter) const {
        int cell = cells() - 1;
        while (cell > 0 && written(cell) > letter) --cell;
        return cell;
    }
    // Under a finger `y` pixels below the top of a rail of that height.
    int tapped(int y, int height) const { return written(part(y, height, cells())); }
    int slid(int y, int height) const { return part(y, height, letters); }

private:
    static int part(int y, int height, int parts) { return std::clamp(y * parts / height, 0, std::max(parts - 1, 0)); }
};

}  // namespace trinity
