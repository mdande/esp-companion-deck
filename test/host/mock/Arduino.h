// The library's own Arduino stand-in (its test/host/mock), plus what the deck uses.
#pragma once
#include_next <Arduino.h>
#include <algorithm>
#include <functional>

#define LOW 0
#define HIGH 1
#define OUTPUT 1
#define INPUT_PULLUP 2
#define constrain(v, lo, hi) std::min(std::max(v, lo), hi)
struct Restart {};
struct DeckEsp : MockEsp
{
    void restart() { throw Restart(); }
    unsigned getFreeHeap() { return 150000; }
    unsigned getMaxAllocHeap() { return 90000; }
};
extern DeckEsp g_esp;
#define ESP g_esp
extern int g_bootPin, g_backlight;
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void analogWrite(int, int) {}
inline int digitalRead(int) { return g_bootPin; }
inline void ledcAttach(int, int, int) {}
inline void ledcWrite(int, int duty) { g_backlight = duty; }
#define pdPASS 1
inline int xTaskCreate(void (*task)(void *), const char *, int, void *arg, int, void *) { task(arg); return pdPASS; } // at once
inline void vTaskDelete(void *) {}
void delay(uint32_t ms); // moves the clock on
struct MockSerial { void begin(int) {} template <class... A> void printf(const char *, A...) {} };
extern MockSerial Serial;
