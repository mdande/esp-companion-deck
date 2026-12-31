#include "display.h"

#include <PNGdec.h>
#include <Preferences.h>

#include "layout.h"

namespace display
{
TFT_eSPI tft;

namespace
{
constexpr uint16_t kBackground = TFT_BLACK;
constexpr uint16_t kEmptyKey = 0x10A2; // a very dark grey, so unused keys can be seen
constexpr uint16_t kRing = 0xFD20;     // orange
constexpr uint16_t kBarColor = 0x18E3;
constexpr uint16_t kDim = 0xAD55;
constexpr uint16_t kChoiceColor = 0x4208, kYesColor = 0x0320; // grey, green
constexpr uint8_t kLedLevel = 24; // out of 255: full brightness glares

bool inverted = false;
bool dmaReady = false;

// Image rows are collected into bands. Each goes to the panel by DMA while the next is
// decoded into the other one. The rows are in the panel's byte order.
constexpr int kBandRows = 16;
uint16_t bands[2][kBandRows * layout::kImage];

class BandWriter
{
  public:
    BandWriter(int x, int y, int width) : _x(x), _y(y), _width(width) { tft.startWrite(); }
    ~BandWriter()
    {
        flush();
        tft.dmaWait();
        tft.endWrite();
    }
    uint16_t *nextRow() { return bands[_band] + _rows * _width; }
    void rowDone()
    {
        if (++_rows == kBandRows)
            flush();
    }

  private:
    void flush()
    {
        if (_rows == 0)
            return;
        if (dmaReady)
            tft.pushImageDMA(_x, _y, _width, _rows, bands[_band]);
        else
            tft.pushImage(_x, _y, _width, _rows, bands[_band]);
        _y += _rows;
        _rows = 0;
        _band ^= 1;
    }
    int _x, _y, _width;
    int _band = 0, _rows = 0;
};

// The PNG file is read straight out of the received base64 text, a piece at a time, so it
// never needs a buffer of its own. PNGdec itself is about 38 KB, most of it zlib's window.
PNG png;
std::string_view pngText;

void *pngOpen(const char *, int32_t *size)
{
    *size = satellite_protocol::base64DecodedLength(pngText);
    return &pngText;
}
void pngClose(void *) {}
int32_t pngSeek(PNGFILE *file, int32_t position)
{
    file->iPos = position;
    return position;
}
int32_t pngRead(PNGFILE *file, uint8_t *out, int32_t length)
{
    int32_t done = 0;
    length = std::min(length, file->iSize - file->iPos);
    while (done < length)
    {
        // 4 characters hold 3 bytes: decode whole groups around the bytes that are wanted
        uint8_t piece[192];
        size_t group = file->iPos / 3, skip = file->iPos % 3;
        SatelliteEncodedData text(pngText.substr(group * 4, sizeof(piece) / 3 * 4));
        size_t got = text.decode(piece, sizeof(piece));
        if (got <= skip)
            break;
        int32_t n = std::min<int32_t>(got - skip, length - done);
        memcpy(out + done, piece + skip, n);
        done += n;
        file->iPos += n;
    }
    return done;
}
int pngRow(PNGDRAW *draw)
{
    BandWriter *writer = static_cast<BandWriter *>(draw->pUser);
    png.getLineAsRGB565(draw, writer->nextRow(), PNG_RGB565_BIG_ENDIAN, 0x000000);
    writer->rowDone();
    return 1;
}

bool drawPng(int x, int y, const SatelliteEncodedData &bitmap)
{
    if (bitmap.mimeType() != "image/png")
        return false;
    pngText = bitmap.base64();
    if (png.open("", pngOpen, pngClose, pngRead, pngSeek, pngRow) != PNG_SUCCESS)
        return false;
    bool ok = png.getWidth() == layout::kImage && png.getHeight() == layout::kImage;
    if (ok)
    {
        BandWriter writer(x, y, layout::kImage);
        ok = png.decode(&writer, 0) == PNG_SUCCESS;
    }
    png.close();
    return ok;
}

// Raw RGB, from a Companion that can't send PNG (Satellite API before 1.12).
bool drawRaw(int x, int y, const SatelliteEncodedData &bitmap)
{
    constexpr int kSize = layout::kImage;
    if (bitmap.isDataUrl() || bitmap.decodedLength() != (size_t)kSize * kSize * 3)
        return false;
    std::string_view text = bitmap.base64();
    uint8_t rgb[kSize * 3]; // a row is a whole number of base64 groups: 4 characters per pixel
    BandWriter writer(x, y, kSize);
    for (int row = 0; row < kSize; row++)
    {
        if (SatelliteEncodedData(text.substr((size_t)row * kSize * 4, kSize * 4)).decode(rgb, sizeof(rgb)) != sizeof(rgb))
            return false;
        uint16_t *out = writer.nextRow();
        for (int i = 0; i < kSize; i++)
        {
            uint16_t c = tft.color565(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
            out[i] = c >> 8 | c << 8;
        }
        writer.rowDone();
    }
    return true;
}
} // namespace

void begin()
{
#ifdef BOARD_PIN_AMP_OFF
    pinMode(BOARD_PIN_AMP_OFF, OUTPUT);
    digitalWrite(BOARD_PIN_AMP_OFF, HIGH);
#endif
    ledcAttach(BOARD_PIN_BACKLIGHT, BOARD_BACKLIGHT_HZ, 8);
    ledcWrite(BOARD_PIN_BACKLIGHT, 0); // dark until there is a picture
    setLed(false, false, false);

    Preferences prefs;
    prefs.begin("deck", true);
    inverted = prefs.getBool("invert", false);
    prefs.end();

    tft.init();
    tft.setRotation(BOARD_ROTATION);
    tft.invertDisplay(inverted);
    tft.setSwapBytes(false); // image rows are already in the panel's byte order
    dmaReady = tft.initDMA();
    tft.fillScreen(kBackground);
    setBrightness(100);
}

void setBrightness(uint8_t percent)
{
    ledcWrite(BOARD_PIN_BACKLIGHT, std::min<int>(percent, 100) * 255 / 100);
}

void toggleInvert()
{
    inverted = !inverted;
    tft.invertDisplay(inverted);
    Preferences prefs;
    prefs.begin("deck", false);
    prefs.putBool("invert", inverted);
    prefs.end();
}

void setLed(bool red, bool green, bool blue)
{
    analogWrite(BOARD_PIN_LED_R, red ? 255 - kLedLevel : 255);
    analogWrite(BOARD_PIN_LED_G, green ? 255 - kLedLevel : 255);
    analogWrite(BOARD_PIN_LED_B, blue ? 255 - kLedLevel : 255);
}

void drawGrid()
{
    tft.fillScreen(kBackground);
    for (int key = 0; key < layout::kKeys; key++)
        tft.fillRect(layout::cellX(key) + layout::kGutter, layout::cellY(key) + layout::kGutter,
                     layout::kImage, layout::kImage, kEmptyKey);
}

void drawKey(int key, const SatelliteControlState &state)
{
    int x = layout::cellX(key) + layout::kGutter, y = layout::cellY(key) + layout::kGutter;
    if (state.bitmap && (drawPng(x, y, *state.bitmap) || drawRaw(x, y, *state.bitmap)))
        return;
    uint16_t fill = state.keyColor ? tft.color565(state.keyColor->r, state.keyColor->g, state.keyColor->b) : kEmptyKey;
    tft.fillRect(x, y, layout::kImage, layout::kImage, fill);
}

void drawKeyRing(int key, bool pressed)
{
    int x = layout::cellX(key), y = layout::cellY(key);
    for (int i = 0; i < layout::kGutter; i++)
        tft.drawRect(x + i, y + i, layout::kCell - 2 * i, layout::kCell - 2 * i, pressed ? kRing : kBackground);
}

void drawBar(const String &label, int pressed)
{
    if (!layout::kHasBar)
        return;
    constexpr int top = layout::kBarY + 2, height = layout::kBarH - 2, middle = top + height / 2;
    constexpr int width = layout::kBarButtonW, right = BOARD_SCREEN_W - width;
    uint16_t previous = pressed == layout::kPagePrevious ? kRing : kBarColor;
    uint16_t next = pressed == layout::kPageNext ? kRing : kBarColor;
    tft.fillRect(0, layout::kBarY, BOARD_SCREEN_W, layout::kBarH, kBackground);
    tft.fillRect(2, top, width - 4, height, previous);
    tft.fillTriangle(width / 2 - 8, middle, width / 2 + 6, middle - 8, width / 2 + 6, middle + 8, TFT_WHITE);
    tft.fillRect(right + 2, top, width - 4, height, next);
    tft.fillTriangle(right + width / 2 + 8, middle, right + width / 2 - 6, middle - 8, right + width / 2 - 6, middle + 8, TFT_WHITE);
    tft.setFreeFont(&FreeSans9pt7b);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(kDim);
    tft.drawString(label, BOARD_SCREEN_W / 2, middle);
}

void drawMessage(const String &title, const String &line1, const String &line2, const String &line3)
{
    constexpr int x = BOARD_SCREEN_W / 2, y = BOARD_SCREEN_H / 2;
    tft.fillScreen(kBackground);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE);
    tft.setFreeFont(&FreeSansBold18pt7b);
    tft.drawString(title, x, y - 60);
    tft.setFreeFont(&FreeSans12pt7b);
    tft.drawString(line1, x, y);
    tft.drawString(line2, x, y + 32);
    tft.setFreeFont(&FreeSans9pt7b);
    tft.setTextColor(kDim);
    tft.drawString(line3, x, y + 90);
}

void drawQuestion(const String &title, const String &line, const String &no, const String &yes)
{
    using namespace layout;
    drawMessage(title, line);
    tft.fillRect(kChoiceNoX, kChoiceY, kChoiceW, kChoiceH, kChoiceColor);
    tft.fillRect(kChoiceYesX, kChoiceY, kChoiceW, kChoiceH, kYesColor);
    tft.setFreeFont(&FreeSans12pt7b);
    tft.setTextColor(TFT_WHITE);
    tft.drawString(no, kChoiceNoX + kChoiceW / 2, kChoiceY + kChoiceH / 2);
    tft.drawString(yes, kChoiceYesX + kChoiceW / 2, kChoiceY + kChoiceH / 2);
}

void drawProgress(int percent)
{
    static int shown = -1;
    percent = constrain(percent, 0, 100);
    if (percent == shown)
        return;
    shown = percent;
    constexpr int width = 300, x = (BOARD_SCREEN_W - width) / 2, y = BOARD_SCREEN_H / 2 + 30;
    tft.fillRect(x, y, width, 12, kBarColor);
    tft.fillRect(x, y, width * percent / 100, 12, kRing);
}
} // namespace display
