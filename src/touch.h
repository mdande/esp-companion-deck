// The resistive touch panel: debounced touches in screen pixels, and its calibration.
#pragma once
#include <stdint.h>

namespace touch
{
struct Point
{
    int x, y;
};

bool begin(); // false when the panel has never been calibrated

// Call often. True while a finger is down; `at` is where it is.
bool read(Point &at);

// Four crosses to tap. Saves the result and returns true, or keeps the old calibration and
// returns false after a minute without a tap. Works out swapped and mirrored axes too.
bool calibrate();
} // namespace touch
