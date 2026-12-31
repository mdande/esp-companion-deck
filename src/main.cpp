// Companion Deck: a touchscreen button deck for Bitfocus Companion.
//
// Companion draws the keys and this shows them, and touches go back as presses, over the
// Satellite API (the companion-microsatellite library). The flow of the setup and of this
// file started from that library's examples/cyd. The board's facts are in include/boards/.

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include "companion-satellite.hpp"
#include "display.h"
#include "layout.h"
#include "touch.h"
#include "update.h"

namespace
{
constexpr uint32_t kWifiSetupTimeoutS = 300; // then restart, and try the saved network again
constexpr uint32_t kBootShortMs = 1000;
constexpr uint32_t kBootResetMs = 3000;
constexpr uint32_t kQuestionMs = 30000; // an unanswered question goes away
constexpr uint8_t kMessageBrightness = 40; // messages are never dimmer than this

// The longest message: a raw RGB key in base64, and 1 KB for the rest of it
constexpr size_t kMaxLine = (size_t)layout::kImage * layout::kImage * 4 + 1024;

Satellite satellite("companion-deck");
SatelliteSurface surface(satellite, "Companion Deck", [] {
    SatelliteSurfaceConfig config;
    config.totalKeys = layout::kKeys;
    config.keysPerRow = layout::kColumns;
    config.sendColors = true;
    config.sendText = false;
    config.supportsBrightness = true;
    config.bitmapSize = layout::kImage;
    config.bitmapFormat = "png";
    if (layout::kHasBar)
        config.canChangePageLabel = "Page buttons on the deck";
    return config;
}());

WiFiManager wifiManager;
WiFiManagerParameter companionParam("companion", "Companion's IP address (optional)", "", 64);

bool deckShown = false;  // the keys are on the screen, not a message
String messageShown;     // which message is, so it is drawn once
String page;             // the page the keys are on, when Companion says
int touched = layout::kNothing;
bool wasTouched = false;
uint8_t brightness = 100;
bool asking = false; // the question about an update is on the screen
uint32_t askedAtMs = 0;
String toldUpdate; // the update this connection to Companion was told about

String barLabel()
{
    String label = page.length() ? "Page " + page : String("Companion");
    return update::version().length() ? label + "  -  update ready" : label;
}

void showMessage(const String &title, const String &line1 = "", const String &line2 = "", const String &line3 = "")
{
    String all = title + "\n" + line1 + "\n" + line2 + "\n" + line3;
    if (!deckShown && all == messageShown)
        return;
    deckShown = false;
    messageShown = all;
    display::setBrightness(std::max(brightness, kMessageBrightness));
    display::drawMessage(title, line1, line2, line3);
}

void showDeck()
{
    deckShown = true;
    asking = false;
    messageShown = "";
    page = "";
    display::setBrightness(brightness);
    display::drawGrid();
    display::drawBar(barLabel(), layout::kNothing);
}

// Something else was drawn over the keys. Companion sends them all again on a new connection.
void reloadDeck()
{
    deckShown = false;
    asking = false;
    messageShown = "";
    satellite.setTarget(satellite.getTargetHostname(), satellite.getTargetPort());
}

void onKey(const SatelliteControlState &state)
{
    if (!deckShown || state.index >= layout::kKeys)
        return;
    display::drawKey(state.index, state);
    if (state.index == 0 && state.location)
    {
        // "page/row/column"
        const String &location = *state.location;
        unsigned slash = 0;
        while (slash < location.length() && location[slash] != '/')
            slash++;
        String now = location.substring(0, slash);
        if (now != page)
        {
            page = now;
            display::drawBar(barLabel(), touched);
        }
    }
}

// What the deck is waiting for, until Companion has it
void showConnection()
{
    using State = SatelliteConnectionState;
    bool blink = millis() / 500 % 2;
    if (WiFi.status() != WL_CONNECTED)
    {
        display::setLed(false, false, true);
        showMessage("Connecting to Wi-Fi", WiFi.SSID(), "", "Hold BOOT for 3 seconds to set up another network");
        return;
    }
    String self = "This deck: " + WiFi.localIP().toString() + ", version " DECK_VERSION;
    if (update::version().length())
        self = "Version " + update::version() + " is ready: tap to install it";
    if (satellite.getConnectionState() == State::REJECTED)
    {
        display::setLed(true, false, false);
        showMessage("Companion is too old", "This deck needs Companion 4.3", "or later", self);
        return;
    }
    display::setLed(false, blink, blink);
    if (satellite.getTargetHostname().length() == 0)
        showMessage("Add me in Companion", "Surfaces, then Discover:", "look for this deck there", self);
    else
        showMessage("Looking for Companion", satellite.getTargetHostname() + ":" + String(satellite.getTargetPort()), "", self);
}

// "host" or "host:port", from the setup page
void applyCompanionAddress(String host)
{
    host.trim();
    if (host.length() == 0)
        return;
    long port = Satellite::kCompanionPort;
    if (const char *colon = strrchr(host.c_str(), ':'))
    {
        port = atol(colon + 1);
        host = host.substring(0, colon - host.c_str());
        if (port <= 0 || port > 65535)
            port = Satellite::kCompanionPort;
    }
    satellite.setTarget(host, port);
}

void setupWiFi(String &companionAddress)
{
    char name[24];
    snprintf(name, sizeof(name), "Companion-Deck-%04X", (unsigned)(ESP.getEfuseMac() >> 32 & 0xffff));
    static String apName;
    apName = name;

    showMessage("Connecting to Wi-Fi");
    display::setLed(false, false, true);

    wifiManager.addParameter(&companionParam);
    std::vector<const char *> menu = {"wifi", "exit"};
    wifiManager.setMenu(menu);
    wifiManager.setTitle("Companion Deck");
    wifiManager.setHostname(name);
    wifiManager.setConnectTimeout(20);
    wifiManager.setConfigPortalTimeout(kWifiSetupTimeoutS);
    wifiManager.setAPCallback([](WiFiManager *) {
        showMessage("Wi-Fi setup", "On your phone, join the network", apName, "If no page opens, go to http://192.168.4.1");
    });
    wifiManager.setSaveParamsCallback([&companionAddress] { companionAddress = companionParam.getValue(); });
    if (!wifiManager.autoConnect(apName.c_str()))
        ESP.restart();
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false); // power saving holds updates back by up to a few hundred ms
}

// BOOT: a short press calibrates the touch panel, holding it forgets the Wi-Fi network.
// True while it is being held.
bool handleBoot()
{
    static bool down = false;
    static uint32_t since = 0;
    static uint32_t held = 0;
    bool now = digitalRead(BOARD_PIN_BOOT) == LOW;
    if (now)
    {
        if (!down)
            since = millis();
        down = true;
        asking = false;
        held = millis() - since;
        if (held >= kBootResetMs)
        {
            showMessage("Forgetting the Wi-Fi", "Restarting into setup");
            wifiManager.resetSettings();
            delay(500);
            ESP.restart();
        }
        if (held >= kBootShortMs)
            showMessage("Keep holding", "to forget the Wi-Fi network", String((kBootResetMs - held) / 1000 + 1), "Let go to cancel");
        return true;
    }
    if (!down)
        return false;
    down = false;
    if (held < 30) // a bounce
        return false;
    if (held < kBootShortMs)
    {
        display::setBrightness(100);
        touch::calibrate();
    }
    reloadDeck();
    return false;
}

void askToUpdate()
{
    deckShown = false;
    messageShown = "";
    asking = true;
    askedAtMs = millis();
    display::setBrightness(std::max(brightness, kMessageBrightness));
    display::drawQuestion("Update the deck?", "Version " + update::version() + ", it takes about a minute", "Not now", "Install");
}

// New results of the update check
void handleUpdate()
{
    update::loop();
    if (asking && millis() - askedAtMs > kQuestionMs)
        reloadDeck();
    if (deckShown && toldUpdate != update::version())
    {
        toldUpdate = update::version();
        display::drawBar(barLabel(), touched);
        surface.reportFirmwareUpdateInfo(toldUpdate.length() ? update::pageUrl() : String()); // Companion shows it too
    }
}

// A press belongs to the key it started on until the finger lifts, however it drifts.
void handleTouch()
{
    touch::Point at;
    bool down = touch::read(at);
    if (down && !wasTouched && asking)
    {
        if (layout::inChoice(layout::kChoiceYesX, at.x, at.y))
            update::requestInstall();
        else if (layout::inChoice(layout::kChoiceNoX, at.x, at.y))
            reloadDeck();
    }
    else if (down && !wasTouched && !deckShown)
    {
        // Without Companion there is no page bar to tap, so the message does it
        if (update::version().length() && WiFi.status() == WL_CONNECTED && digitalRead(BOARD_PIN_BOOT) == HIGH)
            askToUpdate();
    }
    else if (down && !wasTouched)
    {
        touched = layout::hitTest(at.x, at.y);
        if (touched >= 0)
        {
            surface.buttonAction(touched, SatelliteAction::PRESSED);
            display::drawKeyRing(touched, true);
        }
        else if (touched == layout::kLabel)
        {
            touched = layout::kNothing;
            if (update::version().length())
                askToUpdate();
        }
        else if (touched != layout::kNothing)
        {
            surface.changePage(touched == layout::kPageNext ? SatellitePageDirection::NEXT : SatellitePageDirection::PREVIOUS);
            display::drawBar(barLabel(), touched);
        }
    }
    else if (!down && touched != layout::kNothing)
    {
        int was = touched;
        touched = layout::kNothing;
        if (was >= 0)
            surface.buttonAction(was, SatelliteAction::RELEASED);
        if (deckShown && was >= 0)
            display::drawKeyRing(was, false);
        else if (deckShown)
            display::drawBar(barLabel(), layout::kNothing);
    }
    wasTouched = down;
}
} // namespace

void setup()
{
    Serial.begin(115200);
    Serial.printf("\nCompanion Deck " DECK_VERSION " on " BOARD_NAME ", free heap %u\n", (unsigned)ESP.getFreeHeap());
    pinMode(BOARD_PIN_BOOT, INPUT_PULLUP);
    display::begin();
    if (!touch::begin())
        touch::calibrate();

    String companionAddress;
    setupWiFi(companionAddress);
    update::confirmRunning();
    update::installIfRequested();
    applyCompanionAddress(companionAddress); // ahead of begin(), so it replaces the saved one

    surface.setOnRegistered([] {
        toldUpdate = "";
        showDeck();
    });
    surface.setOnKeyStateChange(onKey);
    surface.setOnKeysClear([] {
        if (deckShown)
            showDeck();
    });
    surface.setOnBrightnessSet([](uint8_t percent) {
        brightness = percent;
        if (deckShown)
            display::setBrightness(percent);
    });

    SatelliteOptions options;
    options.maxLineLength = kMaxLine;
    options.maxQueuedBytes = 80 * 1024; // two raw keys, or dozens of PNG ones
    satellite.begin(options);
    Serial.printf("Ready: %s, free heap %u, largest block %u\n", WiFi.localIP().toString().c_str(),
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

void loop()
{
    satellite.loop(); // draws the keys that arrived
    bool held = handleBoot();
    handleTouch();
    handleUpdate();
    if (surface.isRegistered() && WiFi.status() == WL_CONNECTED)
        display::setLed(false, false, false);
    else if (!held && !asking)
        showConnection();
    delay(5);
}
