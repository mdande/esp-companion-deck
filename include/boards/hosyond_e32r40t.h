// Hosyond / lcdwiki E32R40T: ESP32-32E, 4 MB flash, no PSRAM, 4.0" 320x480 ST7796
// with XPT2046 resistive touch on the same SPI bus.
//
// Everything the firmware knows about the board is here. platformio.ini includes this
// file ahead of every source, C and C++, because TFT_eSPI takes its pins from macros
// that the library and the firmware have to agree on. So: macros only.
#pragma once

// --- TFT_eSPI ---------------------------------------------------------------
#define USER_SETUP_LOADED 1
#define ST7796_DRIVER
#define TFT_WIDTH 320
#define TFT_HEIGHT 480
#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS 15
#define TFT_DC 2
#define TFT_RST -1 // wired to the ESP32's own reset
#define TOUCH_CS 33
#define USE_HSPI_PORT
#define SPI_FREQUENCY 40000000
#define SPI_READ_FREQUENCY 16000000
#define SPI_TOUCH_FREQUENCY 2500000
#define LOAD_GLCD
#define LOAD_GFXFF

// --- The rest of the board --------------------------------------------------
#define BOARD_NAME "Hosyond 4.0"
#define BOARD_ID "hosyond40" // the env in platformio.ini, and the name of its release files
#define BOARD_ROTATION 1 // landscape; 3 is the same turned upside down
#define BOARD_SCREEN_W 480
#define BOARD_SCREEN_H 320
#define BOARD_PIN_BACKLIGHT 27
#define BOARD_BACKLIGHT_HZ 1000 // at 20 kHz this board's backlight goes almost dark
#define BOARD_PIN_BOOT 0
#define BOARD_PIN_LED_R 22 // the LED lights when its pins are low
#define BOARD_PIN_LED_G 16
#define BOARD_PIN_LED_B 17
#define BOARD_PIN_AMP_OFF 4 // high turns the speaker amplifier off

// --- The key grid -----------------------------------------------------------
// Square cells; what is left at the bottom is the page bar (at least 24 px, or none).
// 5 x 3 cells of 96 leaves 32 px for it. 6 x 4 cells of 80 fills the glass without one.
#ifndef DECK_COLUMNS
#define DECK_COLUMNS 5
#define DECK_ROWS 3
#define DECK_CELL 96
#endif
