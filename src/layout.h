// Where the keys and the page bar are, worked out from the board's numbers.
#pragma once
#include <stdint.h>

namespace layout
{
constexpr int kColumns = DECK_COLUMNS;
constexpr int kRows = DECK_ROWS;
constexpr int kCell = DECK_CELL;
constexpr int kKeys = kColumns * kRows;
constexpr int kGutter = 2;                   // black border around each image; the pressed ring is drawn in it
constexpr int kImage = kCell - 2 * kGutter;  // the bitmap size asked of Companion
constexpr int kGridX = (BOARD_SCREEN_W - kColumns * kCell) / 2;
constexpr int kBarY = kRows * kCell;
constexpr int kBarH = BOARD_SCREEN_H - kBarY;
constexpr bool kHasBar = kBarH >= 24;
constexpr int kBarButtonW = 120;

static_assert(kGridX >= 0 && kBarH >= 0, "the key grid does not fit on this screen");

// What a touch can land on: a key (0 and up), or one of these.
constexpr int kNothing = -1;
constexpr int kPagePrevious = -2;
constexpr int kPageNext = -3;
constexpr int kLabel = -4; // the middle of the page bar

// The two buttons of a question
constexpr int kChoiceY = 200, kChoiceW = 190, kChoiceH = 80;
constexpr int kChoiceNoX = BOARD_SCREEN_W / 2 - 10 - kChoiceW, kChoiceYesX = BOARD_SCREEN_W / 2 + 10;

inline int cellX(int key) { return kGridX + (key % kColumns) * kCell; }
inline int cellY(int key) { return (key / kColumns) * kCell; }

inline int hitTest(int x, int y)
{
    if (y >= kBarY)
    {
        if (!kHasBar)
            return kNothing;
        if (x < kBarButtonW)
            return kPagePrevious;
        return x >= BOARD_SCREEN_W - kBarButtonW ? kPageNext : kLabel;
    }
    if (y < 0 || x < kGridX || x >= kGridX + kColumns * kCell)
        return kNothing;
    return (y / kCell) * kColumns + (x - kGridX) / kCell;
}

inline bool inChoice(int left, int x, int y)
{
    return x >= left && x < left + kChoiceW && y >= kChoiceY && y < kChoiceY + kChoiceH;
}
} // namespace layout
