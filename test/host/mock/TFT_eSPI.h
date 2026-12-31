// A panel in memory. Draws text with TFT_eSPI's own free fonts, so pictures look right.
#pragma once
#include <Arduino.h>
#include <cassert>
#include <vector>
#define PROGMEM
typedef struct { uint32_t bitmapOffset; uint8_t width, height, xAdvance; int8_t xOffset, yOffset; } GFXglyph;
typedef struct { uint8_t *bitmap; GFXglyph *glyph; uint16_t first, last; uint8_t yAdvance; } GFXfont;
#include "FreeSans9pt7b.h"
#include "FreeSans12pt7b.h"
#include "FreeSansBold18pt7b.h"
#define TFT_BLACK 0x0000
#define TFT_WHITE 0xFFFF
#define MC_DATUM 4
struct TFT_eSPI {
    static constexpr int W = BOARD_SCREEN_W, H = BOARD_SCREEN_H;
    std::vector<uint16_t> px = std::vector<uint16_t>(W * H);
    const GFXfont *font = nullptr; uint16_t color = 0; bool inverted = false; int writing = 0, textTooWide = 0;
    void init() {} void setRotation(int) {} bool initDMA() { return true; }
    void invertDisplay(bool i) { inverted = i; }
    void setSwapBytes(bool) {} void startWrite() { writing++; } void endWrite() { writing--; } void dmaWait() {}
    void dot(int x, int y, uint16_t c) { assert(x >= 0 && y >= 0 && x < W && y < H); px[y * W + x] = c; }
    void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) dot(x + i, y + j, c); }
    void fillScreen(uint16_t c) { fillRect(0, 0, W, H, c); }
    void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
    void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
    void drawRect(int x, int y, int w, int h, uint16_t c) { drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c); drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c); }
    void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
        auto e = [](int ax, int ay, int bx, int by, int x, int y) { return (bx - ax) * (y - ay) - (by - ay) * (x - ax); };
        for (int y = std::min({y0, y1, y2}); y <= std::max({y0, y1, y2}); y++) for (int x = std::min({x0, x1, x2}); x <= std::max({x0, x1, x2}); x++) {
            int a = e(x0, y0, x1, y1, x, y), b = e(x1, y1, x2, y2, x, y), d = e(x2, y2, x0, y0, x, y);
            if ((a >= 0 && b >= 0 && d >= 0) || (a <= 0 && b <= 0 && d <= 0)) dot(x, y, c); } }
    static uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }
    void pushImage(int x, int y, int w, int h, uint16_t *d) { assert(writing > 0); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { uint16_t c = d[j * w + i]; dot(x + i, y + j, c >> 8 | c << 8); } }
    void pushImageDMA(int x, int y, int w, int h, uint16_t *d) { pushImage(x, y, w, h, d); }
    void setTextColor(uint16_t c) { color = c; } void setTextDatum(int) {} void setFreeFont(const GFXfont *f) { font = f; }
    void drawString(const String &s, int cx, int cy) {
        int width = 0; for (unsigned i = 0; i < s.length(); i++) width += font->glyph[s[i] - font->first].xAdvance;
        if (width > W) textTooWide++;
        int x = cx - width / 2, base = cy - font->glyph['A' - font->first].yOffset / 2;
        for (unsigned i = 0; i < s.length(); i++) { const GFXglyph &g = font->glyph[s[i] - font->first]; int bit = 0;
            for (int j = 0; j < g.height; j++) for (int k = 0; k < g.width; k++, bit++)
                if (font->bitmap[g.bitmapOffset + bit / 8] & (0x80 >> bit % 8)) { int X = x + g.xOffset + k, Y = base + g.yOffset + j; if (X >= 0 && X < W && Y >= 0 && Y < H) dot(X, Y, color); }
            x += g.xAdvance; } }
    uint16_t getTouchRawZ(); uint8_t getTouchRaw(uint16_t *x, uint16_t *y);
};
