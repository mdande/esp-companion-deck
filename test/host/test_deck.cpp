// Runs the deck's own code (all of src/) against an in-memory panel and a scripted
// Companion: calibration, registration, PNG and raw keys, presses, pages, a lost connection.
// Leaves pictures of the screen in build/*.ppm.
#include <Arduino.h>
#include <AsyncTCP.h>
#include <Preferences.h>
#include <Ticker.h>
#include <deque>
#include <fstream>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <optional>
#include <string_view>
#define private public
#include "companion-satellite.hpp"
#undef private
#include "../../src/main.cpp"
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>

MockGitHub g_github;
MockUpdate Update;
int g_confirmed = 0;
extern const uint8_t kStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t kEnd[] asm("_binary_x509_crt_bundle_end");
const uint8_t kStart[1] = {}, kEnd[1] = {};

uint32_t g_mockMillis = 1000;
bool g_mockVerbose = false;
DeckEsp g_esp;
MockSerial Serial;
MockWiFi WiFi;
int g_bootPin = HIGH, g_backlight = 0;
void Satellite::beginWebConfig() {}
void Satellite::endWebConfig() {}
void Satellite::beginMdns() {}

static int checks = 0, failures = 0;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

// --- The finger. Its panel has swapped and mirrored axes, with some noise.
struct Tap { uint32_t from, to; int x, y; };
static std::deque<Tap> taps;
static const Tap *tapNow() { for (auto &t : taps) if (g_mockMillis >= t.from && g_mockMillis < t.to) return &t; return nullptr; }
uint16_t TFT_eSPI::getTouchRawZ() { return tapNow() ? 1500 : 0; }
uint8_t TFT_eSPI::getTouchRaw(uint16_t *x, uint16_t *y) {
    const Tap *t = tapNow(); static int n; n = (n * 31 + 7) % 13;
    if (!t) { *x = 0; *y = 8191; return 1; }
    *x = 3700 - t->y * 10.5 + n; *y = 300 + t->x * 7.1 - n; return 1;
}
void delay(uint32_t ms) { g_mockMillis += ms; }
static bool portal = false;
bool WiFiManager::autoConnect(const char *) { ap(this); portal = true; save(); return true; }

static void shot(const char *name) {
    std::ofstream f(std::string("build/") + name + ".ppm", std::ios::binary);
    f << "P6\n" << TFT_eSPI::W << " " << TFT_eSPI::H << "\n255\n";
    for (uint16_t c : display::tft.px) { char p[3] = {char((c >> 11) * 255 / 31), char((c >> 5 & 63) * 255 / 63), char((c & 31) * 255 / 31)}; f.write(p, 3); }
}
static std::string b64(const std::string &s) {
    static const char *t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o;
    for (size_t i = 0; i < s.size(); i += 3) { uint32_t v = 0; int n = std::min<size_t>(3, s.size() - i); for (int k = 0; k < 3; k++) v = v << 8 | (k < n ? (uint8_t)s[i + k] : 0);
        for (int k = 0; k < 4; k++) o += k <= n ? t[v >> (18 - 6 * k) & 63] : '='; } return o; }
static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }

static AsyncClient *client() { return satellite._client; }
static void run(uint32_t ms) { uint32_t end = g_mockMillis + ms, tick = g_mockMillis; while (g_mockMillis < end) { if (g_mockMillis - tick >= 250) { tick = g_mockMillis; satellite._ticker.fire(); } loop(); } }
static std::string sent() { std::string s = client()->written; client()->written.clear(); client()->simulateAck(s.size()); return s; }
static bool has(const std::string &s, const char *what) { return s.find(what) != std::string::npos; }
static std::string id;
static void registerDeck(const char *caps) {
    client()->simulateConnect();
    client()->simulateData("BEGIN CompanionVersion=4.3.0 ApiVersion=1.12.0\n"); client()->simulateData(caps);
    std::string s = sent(); size_t a = s.find("DEVICEID=\"") + 10; id = s.substr(a, s.find('"', a) - a);
    printf("%s\n", s.substr(0, s.find('\n')).c_str());
    CHECK(has(s, "KEYS_TOTAL=15")); CHECK(has(s, "KEYS_PER_ROW=5")); CHECK(has(s, "BITMAPS=92")); CHECK(has(s, "CAN_CHANGE_PAGE"));
    client()->simulateData("ADD-DEVICE OK DEVICEID=\"" + id + "\"\n"); run(20);
    CHECK(deckShown);
}
static void key(int i, const std::string &bitmap, const char *pg = "3") {
    client()->simulateData("KEY-STATE DEVICEID=\"" + id + "\" KEY=" + std::to_string(i) + " TYPE=BUTTON LOCATION=\"" + pg + "/" + std::to_string(i / 5) + "/" + std::to_string(i % 5) + "\" COLOR=#102030 BITMAP=\"" + bitmap + "\"\n"); run(5);
}
static uint16_t at(int x, int y) { return display::tft.px[y * TFT_eSPI::W + x]; }
static void tap(int x, int y, int ms) { taps = {{g_mockMillis + 5, g_mockMillis + 5 + ms, x, y}}; }

int main() {
    // First start: colours swapped with BOOT is not pressed here; four taps, the crosses' own places
    int cx[] = {30, 449, 449, 30}, cy[] = {30, 30, 289, 289};
    for (int i = 0; i < 4; i++) taps.push_back({2000u + i * 500, 2200u + i * 500, cx[i], cy[i]});
    g_github.latest = "https://github.com/mdande/esp-companion-deck/releases"; // no releases yet
    setup();
    CHECK(g_confirmed == 1);
    CHECK(Preferences::store().count("deck/touch") == 1); CHECK(portal);
    CHECK(client() && client()->host_ == "192.168.1.10" && client()->port_ == 16622);
    for (auto [x, y] : {std::pair{10, 10}, {240, 160}, {470, 310}, {100, 250}}) {
        tap(x, y, 100); touch::Point p{}; bool got = false; for (int i = 0; i < 15; i++) { got |= touch::read(p); delay(5); }
        CHECK(got && abs(p.x - x) <= 4 && abs(p.y - y) <= 4); delay(200); touch::read(p); delay(50); touch::read(p); }
    run(50); shot("looking");

    registerDeck("CAPS BITMAP_FORMATS=\"rgb,png\"\n");
    for (int i = 0; i < 14; i++) key(i, "data:image/png;base64," + b64(slurp("build/keys/" + std::to_string(i) + ".png")));
    CHECK(page == "3");
    // Each picture has a 4 px corner of a colour of its own: all four corners prove the whole image was drawn
    for (int i = 0; i < 14; i++) { uint16_t c = TFT_eSPI::color565(8 * i + 100, 255 - 8 * i, 60); int x = layout::cellX(i) + 2, y = layout::cellY(i) + 2;
        CHECK(at(x, y) == c && at(x + 91, y) == c && at(x, y + 91) == c && at(x + 91, y + 91) == c); CHECK(at(x - 1, y) == 0); }
    std::string raw; for (int i = 0; i < 92 * 92; i++) { raw += char(i % 92 * 2); raw += char(i / 92 * 2); raw += char(120); }
    key(14, b64(raw)); CHECK(at(layout::cellX(14) + 2 + 91, layout::cellY(14) + 2 + 91) == TFT_eSPI::color565(182, 182, 120));

    sent(); tap(240, 150, 300); run(100); // key 7, held
    std::string s = sent(); CHECK(has(s, "KEY-PRESS") && has(s, "KEY=7") && (has(s, "PRESSED=1") || has(s, "PRESSED=true"))); shot("deck");
    taps[0].x = 300; run(100); CHECK(!has(sent(), "KEY-PRESS")); // drifts onto key 8: still key 7's press
    run(300); s = sent(); CHECK(has(s, "KEY=7") && (has(s, "PRESSED=0") || has(s, "PRESSED=false"))); CHECK(at(layout::cellX(7), layout::cellY(7)) == 0);
    tap(450, 310, 100); run(300); s = sent(); CHECK(has(s, "CHANGE-PAGE") && has(s, "DIRECTION=1") && !has(s, "KEY-PRESS"));
    tap(20, 310, 100); run(300); CHECK(has(sent(), "DIRECTION=0"));
    key(0, "data:image/png;base64," + b64(slurp("build/keys/0.png")), "4"); CHECK(page == "4");

    key(3, "data:image/png;base64,AAAA"); CHECK(at(layout::cellX(3) + 40, 40) == TFT_eSPI::color565(0x10, 0x20, 0x30)); // junk: the key's colour

    client()->simulateData("BRIGHTNESS DEVICEID=\"" + id + "\" VALUE=10\n"); run(20); CHECK(g_backlight == 25);
    client()->simulateRemoteClose(); run(100); CHECK(!deckShown); CHECK(g_backlight == 40 * 255 / 100); // a message can be read
    WiFi.state = 0; run(20); shot("wifi"); WiFi.state = WL_CONNECTED;
    run(6000); registerDeck("CAPS\n"); CHECK(g_backlight == 25);

    // BOOT: held past a second and let go, the keys come back over a new connection
    g_bootPin = LOW; run(1500); CHECK(!deckShown); shot("hold"); g_bootPin = HIGH; run(1000);
    registerDeck("CAPS\n");
    // A short press calibrates; bad taps are refused, good ones taken
    for (int i = 0; i < 4; i++) taps.push_back({g_mockMillis + 1000 + i * 400, g_mockMillis + 1200 + i * 400, 100 + i, 100});
    for (int i = 0; i < 4; i++) taps.push_back({g_mockMillis + 3000 + i * 400, g_mockMillis + 3200 + i * 400, cx[i], cy[i]});
    uint32_t t0 = g_mockMillis; g_bootPin = LOW; run(100); g_bootPin = HIGH; run(20); CHECK(g_mockMillis - t0 > 4000 && g_mockMillis - t0 < 6000);
    taps.clear();

    // Updates: versions compare by number, and only a newer release is offered
    CHECK(update::isNewer("0.2.10", "0.2.9") && update::isNewer("1.0.0", "0.9.9") && !update::isNewer("0.2.4", "0.2.4") && !update::isNewer("0.2.3", "0.2.4") && !update::isNewer("junk", "0.2.4"));
    registerDeck("CAPS\n"); CHECK(update::version() == "");
    std::string tag = "https://github.com/mdande/esp-companion-deck/releases/tag/v";
    auto day = [] { g_mockMillis += 24 * 60 * 60 * 1000; client()->simulateData("PONG\n"); loop(); loop(); };
    g_github.latest = tag + "0.2.4"; day(); CHECK(update::version() == "");
    tap(240, 310, 100); run(300); CHECK(deckShown); // nothing to offer: the label does nothing
    if (!surface.isRegistered()) { run(6000); registerDeck("CAPS\n"); }
    sent(); g_github.latest = tag + "0.2.5"; day(); CHECK(update::version() == "0.2.5"); s = sent();
    CHECK(has(s, "FIRMWARE-UPDATE-INFO") && deckShown); shot("bar");
    tap(240, 310, 100); run(300); CHECK(asking); shot("question"); s = sent(); CHECK(!has(s, "KEY-PRESS"));
    tap(100, 240, 100); run(300); CHECK(!asking && !Preferences::store().count("deck/install")); // Not now
    run(1000); registerDeck("CAPS\n"); tap(240, 310, 100); run(300); CHECK(asking); run(31000); CHECK(!asking); // no answer
    shot("offer"); tap(240, 100, 100); run(300); CHECK(asking); // without Companion, the message is tapped
    bool restarted = false; tap(380, 240, 100); try { run(300); } catch (Restart) { restarted = true; }
    CHECK(restarted && Preferences::store()["deck/install"] == "0.2.5");
    // After the restart: installs and restarts again
    restarted = false; try { update::installIfRequested(); } catch (Restart) { restarted = true; }
    CHECK(restarted && Update.ended && g_github.requested == "https://github.com/mdande/esp-companion-deck/releases/download/v0.2.5/companion-deck-hosyond40.bin");
    CHECK(Preferences::store()["deck/install"] == "");
    update::installIfRequested(); // and only once
    // A release without the file, and a cut-off download: carry on with the old version
    Update.ended = false; Preferences::store()["deck/install"] = "0.2.5"; g_github.fileStatus = 404; update::installIfRequested(); CHECK(!Update.ended);
    Preferences::store()["deck/install"] = "0.2.5"; g_github.fileStatus = 200; Update.delivered = 500; update::installIfRequested(); CHECK(!Update.ended); shot("failed");
    CHECK(display::tft.textTooWide == 0); CHECK(display::tft.writing == 0);
    printf("%d checks, %d failed\n", checks, failures);
    fflush(stdout);
    _Exit(failures != 0); // the deck is never taken down, so neither is it here
}
