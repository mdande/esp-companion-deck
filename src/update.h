// Updates from the project's GitHub releases.
//
// A background task looks for a newer release now and then. Installing one restarts the
// deck and downloads it before Companion connects, when all of the memory is free. A new
// version that doesn't get as far as joining the Wi-Fi is rolled back by the bootloader.
#pragma once
#include <Arduino.h>

namespace update
{
// Compares "1.2.3" versions by number
bool isNewer(const char *candidate, const char *current);

void loop();             // call often: starts the checks and collects their results
const String &version(); // the newer release that was found, or ""
String pageUrl();        // its page on GitHub

void requestInstall();     // restarts the deck to install version()
void installIfRequested(); // in setup(), once on Wi-Fi: installs, restarts; returns if there is nothing to do or it failed
void confirmRunning();     // this version works: keep it
} // namespace update
