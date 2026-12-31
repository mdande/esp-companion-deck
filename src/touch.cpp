#include "touch.h"

#include <Preferences.h>
#include <algorithm>
#include <cmath>

#include "display.h"

namespace touch
{
namespace
{
using display::tft;

// Pressure: a touch starts above the first and lasts until it drops below the second.
constexpr uint16_t kPressZ = 600, kReleaseZ = 300;
constexpr uint32_t kReleaseMs = 30; // a finger that bounces off for less than this never left
constexpr int kStableRaw = 80;      // two readings this close are a settled touch (about 9 px)
constexpr uint32_t kTapTimeoutMs = 60000;

// Screen pixels from raw readings: x = a*rx + b*ry + c, y = d*rx + e*ry + f
struct Affine
{
    float a, b, c, d, e, f;
    Point apply(float rx, float ry) const { return {(int)lroundf(a * rx + b * ry + c), (int)lroundf(d * rx + e * ry + f)}; }
};
// Only until the first calibration
Affine affine = {0, BOARD_SCREEN_W / 3500.0f, -30, BOARD_SCREEN_H / 3500.0f, 0, -20};

struct Raw
{
    int x, y;
};

Raw readRaw()
{
    uint16_t xs[5], ys[5];
    for (int i = 0; i < 5; i++)
        tft.getTouchRaw(&xs[i], &ys[i]);
    std::sort(xs, xs + 5);
    std::sort(ys, ys + 5);
    return {xs[2], ys[2]};
}

bool down = false;
uint32_t lastContactMs = 0;
bool havePrevious = false;
Raw previous;
Raw settled;

// The debounced touch in raw readings
bool readSettled(Raw &at)
{
    bool contact = tft.getTouchRawZ() > (down ? kReleaseZ : kPressZ);
    if (contact)
    {
        Raw now = readRaw();
        // The pressure has to hold through the reading, or the position is of a lifting finger
        contact = tft.getTouchRawZ() > kReleaseZ;
        if (contact)
        {
            lastContactMs = millis();
            bool stable = havePrevious && abs(now.x - previous.x) < kStableRaw && abs(now.y - previous.y) < kStableRaw;
            previous = now;
            havePrevious = true;
            if (stable)
            {
                settled = now;
                down = true;
            }
        }
    }
    if (!contact)
    {
        havePrevious = false;
        if (down && millis() - lastContactMs >= kReleaseMs)
            down = false;
    }
    at = settled;
    return down;
}

void drawCross(const Point &p, uint16_t color)
{
    tft.drawFastHLine(p.x - 12, p.y, 25, color);
    tft.drawFastVLine(p.x, p.y - 12, 25, color);
}

// BOOT, while the crosses are up, swaps the panel's colours: the only way to put a panel
// right whose colours are inverted without building the firmware again.
void pollInvertButton()
{
    static bool wasDown = true; // it may still be held from the press that opened this
    bool isDown = digitalRead(BOARD_PIN_BOOT) == LOW;
    if (isDown && !wasDown)
        display::toggleInvert();
    wasDown = isDown;
}

// One tap, averaged. False after a minute without one.
bool readTap(Raw &result)
{
    Raw at;
    uint32_t start = millis();
    while (readSettled(at))
        delay(5);
    for (;;)
    {
        long sumX = 0, sumY = 0;
        int samples = 0;
        while (readSettled(at))
        {
            sumX += at.x;
            sumY += at.y;
            samples++;
            delay(5);
        }
        if (samples >= 8)
        {
            result = {(int)(sumX / samples), (int)(sumY / samples)};
            return true;
        }
        if (millis() - start > kTapTimeoutMs)
            return false;
        pollInvertButton();
        delay(5);
    }
}

// The affine that takes three raw points to three screen points
bool solve(const Raw *r, const Point *s, Affine &out)
{
    float x1 = r[1].x - r[0].x, y1 = r[1].y - r[0].y, x2 = r[2].x - r[0].x, y2 = r[2].y - r[0].y;
    float det = x1 * y2 - x2 * y1;
    if (fabsf(det) < 1000.0f * 1000.0f) // the taps were (nearly) on one line or in one place
        return false;
    auto row = [&](float s0, float s1, float s2, float &a, float &b, float &c) {
        a = ((s1 - s0) * y2 - (s2 - s0) * y1) / det;
        b = ((s2 - s0) * x1 - (s1 - s0) * x2) / det;
        c = s0 - a * r[0].x - b * r[0].y;
    };
    row(s[0].x, s[1].x, s[2].x, out.a, out.b, out.c);
    row(s[0].y, s[1].y, s[2].y, out.d, out.e, out.f);
    return true;
}
} // namespace

bool begin()
{
    Preferences prefs;
    prefs.begin("deck", true);
    Affine saved;
    bool found = prefs.getBytesLength("touch") == sizeof(saved) && prefs.getBytes("touch", &saved, sizeof(saved)) == sizeof(saved);
    prefs.end();
    if (found)
        affine = saved;
    return found;
}

bool read(Point &at)
{
    Raw raw;
    if (!readSettled(raw))
        return false;
    at = affine.apply(raw.x, raw.y);
    at.x = constrain(at.x, 0, BOARD_SCREEN_W - 1);
    at.y = constrain(at.y, 0, BOARD_SCREEN_H - 1);
    return true;
}

bool calibrate()
{
    constexpr int kInset = 30, kFarX = BOARD_SCREEN_W - 1 - kInset, kFarY = BOARD_SCREEN_H - 1 - kInset;
    const Point crosses[4] = {{kInset, kInset}, {kFarX, kInset}, {kFarX, kFarY}, {kInset, kFarY}};
    String title = "Tap each cross";
    for (;;)
    {
        display::drawMessage(title, "Use a fingernail or a stylus", "", "Background not black? Press BOOT");
        Raw raw[4];
        for (int i = 0; i < 4; i++)
        {
            drawCross(crosses[i], TFT_WHITE);
            if (!readTap(raw[i]))
                return false;
            drawCross(crosses[i], TFT_BLACK);
        }
        // Three taps give the calibration, the fourth proves it
        Affine result;
        bool ok = solve(raw, crosses, result);
        if (ok)
        {
            Point check = result.apply(raw[3].x, raw[3].y);
            ok = abs(check.x - crosses[3].x) <= 25 && abs(check.y - crosses[3].y) <= 25;
        }
        if (ok)
        {
            affine = result;
            Preferences prefs;
            prefs.begin("deck", false);
            prefs.putBytes("touch", &affine, sizeof(affine));
            prefs.end();
            return true;
        }
        title = "Once more, please";
    }
}
} // namespace touch
