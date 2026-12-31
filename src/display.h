// The panel, its backlight and the board's LED. Everything here runs on the loop task.
#pragma once
#include <TFT_eSPI.h>

#include "companion-satellite.hpp"

namespace display
{
extern TFT_eSPI tft;

void begin();
void setBrightness(uint8_t percent);
void toggleInvert(); // some panels show colours inverted; the choice is saved
void setLed(bool red, bool green, bool blue);

// The deck
void drawGrid();
void drawKey(int key, const SatelliteControlState &state);
void drawKeyRing(int key, bool pressed);
void drawBar(const String &label, int pressed); // pressed: layout::kPagePrevious, kPageNext or kNothing

// A full-screen message
void drawMessage(const String &title, const String &line1 = "", const String &line2 = "", const String &line3 = "");
void drawQuestion(const String &title, const String &line, const String &no, const String &yes); // buttons: layout::kChoice...
void drawProgress(int percent); // a bar under a message
} // namespace display
