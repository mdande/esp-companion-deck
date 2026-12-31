#include "update.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <Update.h>
#include <WiFi.h>
#include <atomic>
#include <esp_ota_ops.h>

#include "display.h"

// The root certificates that come with the ESP32 core
extern const uint8_t kRootsStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t kRootsEnd[] asm("_binary_x509_crt_bundle_end");

// Tells the core not to accept a new version by itself at startup: confirmRunning() does
extern "C" bool verifyRollbackLater()
{
    return true;
}

namespace update
{
namespace
{
#define RELEASES "https://github.com/mdande/esp-companion-deck/releases"

constexpr uint32_t kFirstCheckMs = 15 * 1000;
constexpr uint32_t kRetryMs = 60 * 60 * 1000;
constexpr uint32_t kCheckMs = 24 * 60 * 60 * 1000;
constexpr size_t kTlsHeap = 80 * 1024, kTlsBlock = 40 * 1024; // a check waits until this much is free

String available;

// From the task to the loop. The task owns `found` while it is RUNNING, the loop otherwise.
enum { IDLE, RUNNING, DONE, FAILED };
std::atomic<int> state{IDLE};
char found[24];

void beginSecure(NetworkClientSecure &client)
{
    client.setCACertBundle(kRootsStart, kRootsEnd - kRootsStart);
    client.setHandshakeTimeout(15);
}

// The page of the latest release redirects to .../releases/tag/v1.2.3, which says all there
// is to know without GitHub's API and its limits.
bool findLatest()
{
    NetworkClientSecure client;
    beginSecure(client);
    HTTPClient http;
    const char *wanted[] = {"Location"};
    http.setUserAgent("companion-deck");
    http.setTimeout(10000);
    if (!http.begin(client, RELEASES "/latest"))
        return false;
    http.collectHeaders(wanted, 1);
    int status = http.GET();
    String location = http.header("Location");
    http.end();
    if (status != 302)
        return false;
    found[0] = 0;
    const char *tag = strstr(location.c_str(), "/tag/v"); // absent when there are no releases
    if (tag)
        snprintf(found, sizeof(found), "%s", tag + 6);
    return true;
}

void checkTask(void *)
{
    state = findLatest() ? DONE : FAILED;
    vTaskDelete(nullptr);
}

// Returns what went wrong, or nullptr
const char *install(const String &version)
{
    NetworkClientSecure client;
    beginSecure(client);
    HTTPClient http;
    http.setUserAgent("companion-deck");
    http.setTimeout(15000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, RELEASES "/download/v" + version + "/companion-deck-" BOARD_ID ".bin"))
        return "Could not reach GitHub";
    int status = http.GET();
    int size = http.getSize();
    if (status != 200 || size <= 0)
        return status > 0 ? "The release has no file for this deck" : "Could not reach GitHub";
    if (!Update.begin(size))
        return "The new version does not fit";
    Update.onProgress([](size_t done, size_t total) { display::drawProgress(done * 100 / total); });
    if (Update.writeStream(http.getStream()) != (size_t)size)
    {
        Update.abort();
        return "The download was cut off";
    }
    return Update.end() ? nullptr : "The download was damaged";
}
} // namespace

bool isNewer(const char *candidate, const char *current)
{
    int a[3] = {}, b[3] = {};
    if (sscanf(candidate, "%d.%d.%d", &a[0], &a[1], &a[2]) != 3 || sscanf(current, "%d.%d.%d", &b[0], &b[1], &b[2]) != 3)
        return false;
    for (int i = 0; i < 3; i++)
        if (a[i] != b[i])
            return a[i] > b[i];
    return false;
}

void loop()
{
    static uint32_t last = millis();
    static uint32_t wait = kFirstCheckMs;
    int now = state;
    if (now == DONE || now == FAILED)
    {
        if (now == DONE)
            available = isNewer(found, DECK_VERSION) ? found : "";
        wait = now == DONE ? kCheckMs : kRetryMs;
        last = millis();
        state = IDLE;
        Serial.printf("Update check: %s\n", now == FAILED ? "failed" : available.length() ? available.c_str() : "up to date");
    }
    else if (now == IDLE && millis() - last >= wait)
    {
        if (WiFi.status() != WL_CONNECTED || ESP.getFreeHeap() < kTlsHeap || ESP.getMaxAllocHeap() < kTlsBlock)
        {
            wait += 5000; // busy: soon
            return;
        }
        state = RUNNING;
        if (xTaskCreate(checkTask, "update", 10 * 1024, nullptr, 1, nullptr) != pdPASS)
            state = FAILED;
    }
}

const String &version() { return available; }

String pageUrl() { return RELEASES "/tag/v" + available; }

void requestInstall()
{
    Preferences prefs;
    prefs.begin("deck", false);
    prefs.putString("install", available);
    prefs.end();
    ESP.restart();
}

void installIfRequested()
{
    Preferences prefs;
    prefs.begin("deck", false);
    String version = prefs.getString("install", "");
    if (version.length())
        prefs.putString("install", ""); // once: a failure must not repeat at every start
    prefs.end();
    if (version.length() == 0)
        return;

    display::setBrightness(100);
    display::drawMessage("Updating", "Version " + version, "", "Leave the deck plugged in");
    const char *problem = install(version);
    if (!problem)
    {
        display::drawMessage("Updated", "Restarting");
        delay(1000);
        ESP.restart();
    }
    Serial.printf("Update failed: %s\n", problem);
    display::drawMessage("Not updated", problem, "The deck keeps its old version");
    delay(6000);
}

void confirmRunning() { esp_ota_mark_app_valid_cancel_rollback(); }
} // namespace update
