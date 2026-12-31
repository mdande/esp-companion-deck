#pragma once
#include <Arduino.h>
struct MockUpdate {
    std::function<void(size_t, size_t)> progress; size_t size = 0, delivered = 1000; bool ended = false;
    bool begin(size_t s) { size = s; return true; }
    void onProgress(std::function<void(size_t, size_t)> f) { progress = f; }
    size_t writeStream(int) { for (int i = 0; i <= 60; i++) progress(size * i / 100, size); return delivered; }
    void abort() {}
    bool end() { return ended = true; }
};
extern MockUpdate Update;
