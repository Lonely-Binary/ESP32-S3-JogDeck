// Radio - a little internet radio with a tuning dial
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../../01_Basics/README.md
// Library: Lonely Binary JogDeck
//
// You need a small speaker in the SPEAKER connector, and Wi-Fi. It plays MP3
// and AAC streams, and HLS stations (.m3u8 links, as the stations of mainland
// China send); AAC uses the Helix decoder of the ESP8266Audio library
// (install it from the Library Manager).
//   UP / DOWN   next / previous station: the pointer slides along the dial
//   press in    pause, play
//   hold        volume; then UP / DOWN, and press (or wait) to go back
//   hold twice  (hold again in volume) the settings page's address and code;
//               press to go back. The radio keeps playing.
//   hold 3 times  (hold again on the address) APPS: press to update Radio, or
//               install another project, over Wi-Fi; UP / DOWN / hold go back
//
// The first time, the screen shows a code: scan it with your phone, pick your
// Wi-Fi on the page that opens, and JogDeck remembers it. After that the same
// page is at http://jogdeck.local: change the stations there (name, genre and
// stream of each), the volume, the brightness and the clock. Hold the wheel in
// while JogDeck starts to set up the Wi-Fi again.
//
// Each station glows in the colour of its genre. Left alone while it plays,
// the screen dims to the night screen: the music as big glowing columns, with
// the time and the date; any touch wakes it. Chinese station names and song
// titles are shown (UTF-8, or GBK from the station).
//
// On the Serial Monitor (115200), for testing without touching the board:
//   u d c h   flick up, flick down, press, hold      U / D   hold up / down (again: let go)
//   t 7       go to station 7                        stat    how it is going
//   shot      the screen, as 284 x 76 RGB565 bytes after a line "SHOT 284 76"

#define APP_VERSION "1.5.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <WiFi.h>
#include <time.h>
#include "Screen.h"
#include "Stations.h"
#include "RadioStream.h"
#include "Chinese.h"

// The clock's time zone, until it is set on the page: a POSIX TZ string, e.g.
// "CST-8" (China), "GMT0BST,M3.5.0/1,M10.5.0" (UK), "EST5EDT,M3.2.0,M11.1.0" (US East)
#ifndef TIME_ZONE
#define TIME_ZONE "UTC0"
#endif

#define SPI_HZ          40000000   // the screen's SPI clock
#define FRAME_MS        33         // ~30 frames a second at most
#define NIGHT_FRAME_MS  50         // 20 on the night screen: calm, and light on the CPU
#define TUNE_MS         650        // the pointer's slide
#define FAIL_MS         3000       // a station that does not answer: skip after this
#define VOLUME_MS       3000       // volume closes by itself after this
#define ADDRESS_MS      180000     // the settings address closes by itself after this
#define BOOT_ADDRESS_MS 5000       // ... and after joining the Wi-Fi at start
#define APPS_MS         30000      // APPS closes by itself after this
#define WIFI_WAIT_MS    15000      // Wi-Fi gone this long: show the setup code
#define NIGHT_BRIGHT    12         // percent
#ifndef REPORT_MS
#define REPORT_MS       10000      // how often to print how it is going
#endif

JogDeckSettings settings("Radio", APP_VERSION);
RadioStream radio;
static uint16_t frame[SCREEN_W * SCREEN_H];

Station  stations[MAX_STATIONS];
int      stationCount = 0;

Mode     mode = MODE_CONNECT;
uint32_t modeAt = 0;             // when mode began
int      channel = 1;            // 1 - stationCount
float    cursorFrom = 0;         // where the pointer started its slide
int      direction = 1;
bool     paused = false;
int      volume = 40;
int      bright = 100;
uint32_t nightAfterMs = 120000, sleepAfterMs = 600000;
uint32_t volumeAt = 0;           // the last turn in the volume screen
uint32_t savedAt = 0;            // something to keep, since then
bool     stationWanted = true;   // play the station once there is Wi-Fi
bool     setupByUs = false;      // we opened setup because the Wi-Fi went away
uint32_t wifiLostAt = 0;
int      battery = 100;
bool     charging = false;
char     track[192] = "";
uint32_t drawUs = 0;             // how long the last frame took
bool     clockSet = false;       // the clock asks the internet for the time
uint32_t addressUntil = 0;       // showing the settings address until then (0: not)
bool     addressShown = false;   // shown once after joining the Wi-Fi at start

const Station &station() { return stations[channel - 1]; }

void setMode(Mode m) {
    if (m == mode) return;
    if (mode == MODE_NIGHT) JogDeck.brightness(bright);
    if (m == MODE_NIGHT) JogDeck.brightness(NIGHT_BRIGHT);
    mode = m;
    modeAt = millis();
}

// ── Settings ─────────────────────────────────────────────────────────────────

// Capitals for a-z only: the bytes of Chinese (UTF-8) stay as they are
static void upper(String &s) {
    for (unsigned i = 0; i < s.length(); i++)
        if (s[i] >= 'a' && s[i] <= 'z') s[i] = s[i] - 'a' + 'A';
}

// At most `most` bytes, cut between whole characters, never inside a Chinese one
static void fitUtf8(String &s, size_t most) {
    size_t n = utf8Fit(s.c_str(), most);
    if (n < s.length()) s.remove(n);
}

// One line of the list: "NAME | GENRE | URL" or "NAME | URL"
static bool parseStation(const String &name, const String &b, const String &c, Station &s) {
    String genre = c.length() ? b : String(""), url = c.length() ? c : b;
    genre.trim();
    url.trim();
    if (!url.startsWith("http")) return false;
    String n = name;
    n.trim();
    upper(n);
    upper(genre);
    fitUtf8(n, sizeof(s.name) - 1);
    fitUtf8(genre, sizeof(s.genre) - 1);
    strlcpy(s.name, n.length() ? n.c_str() : "RADIO", sizeof(s.name));
    strlcpy(s.genre, genre.length() ? genre.c_str() : "RADIO", sizeof(s.genre));
    strlcpy(s.url, url.c_str(), sizeof(s.url));
    s.color = genreColor(s.genre);
    s.titles = strcmp(s.genre, "NEWS") != 0;
    return true;
}

// Tidies the station rows: a line saved as "NAME | URL" (before 1.4.0) becomes
// "NAME |  | URL", and the lines pasted into "Add stations" join the end of the
// list (a name already there is skipped). Then the paste box is emptied.
static void tidyStations() {
    String out, seen = "\n";
    int kept = 0;
    bool changed = false;
    auto add = [&](String name, String genre, String url, bool on) {
        name.trim(); genre.trim(); url.trim();
        if (!url.startsWith("http") && genre.startsWith("http")) { url = genre; genre = ""; }
        String full = name;
        fitUtf8(name, NAME_BYTES);           // so the page does not cut a Chinese character in two
        if (name != full) changed = true;
        upper(name);
        upper(genre);
        String low = name;
        low.toLowerCase();
        if (!name.length() || !url.startsWith("http") || seen.indexOf("\n" + low + "\n") >= 0 ||
            kept >= MAX_STATIONS) { changed = true; return; }
        seen += low + "\n";
        if (kept++) out += '\n';
        out += name + " | " + genre + " | " + url + " | " + (on ? "1" : "0");
    };
    for (int i = 0, n = settings.lines("stations"); i < n; i++) {
        String b = settings.line("stations", i, 1), c = settings.line("stations", i, 2);
        if (b.startsWith("http")) changed = true;
        add(settings.line("stations", i, 0), b, c, settings.rowOn("stations", i));
    }
    for (int i = 0, n = settings.lines("add"); i < n; i++, changed = true)
        add(settings.line("add", i, 0), settings.line("add", i, 1), settings.line("add", i, 2), true);
    if (settings.lines("add")) settings.set("add", "");
    if (changed && kept) settings.set("stations", out);
}

void loadStations() {
    stationCount = 0;
    tidyStations();
    int n = settings.lines("stations");
    for (int i = 0; i < n && stationCount < MAX_STATIONS; i++) {
        if (!settings.rowOn("stations", i)) continue;      // switched off on the page
        if (parseStation(settings.line("stations", i, 0), settings.line("stations", i, 1),
                         settings.line("stations", i, 2), stations[stationCount]))
            stationCount++;
    }
    if (!stationCount) {                     // nothing usable: the ones it came with
        String all = DEFAULT_STATIONS;
        int at = 0;
        while (at < (int)all.length() && stationCount < MAX_STATIONS) {
            int end = all.indexOf('\n', at);
            if (end < 0) end = all.length();
            String line = all.substring(at, end), part[3];
            for (int p = 0, from = 0; p < 3; p++) {
                int bar = line.indexOf('|', from);
                part[p] = bar < 0 ? line.substring(from) : line.substring(from, bar);
                from = bar < 0 ? line.length() : bar + 1;
            }
            if (parseStation(part[0], part[1], part[2], stations[stationCount])) stationCount++;
            at = end + 1;
        }
    }
    channel = constrain(channel, 1, stationCount);
}

void applySettings() {
    char oldUrl[200];
    strlcpy(oldUrl, stationCount ? station().url : "", sizeof(oldUrl));
    static bool first = true;
    if (first) channel = settings.getInt("channel");     // later, the wheel decides
    first = false;
    loadStations();
    volume = settings.getInt("volume");
    JogDeck.speaker.volume(volume);
    bright = settings.getInt("bright");
    if (mode != MODE_NIGHT) JogDeck.brightness(bright);
    nightAfterMs = settings.getInt("night") * 60000UL;
    sleepAfterMs = settings.getInt("sleep") * 60000UL;
    clockSet = false;                        // (again) once there is Wi-Fi
    cursorFrom = slotX(channel, stationCount);
    if (oldUrl[0] && strcmp(oldUrl, station().url)) stationWanted = true;   // play the new one
}

// ── Stations ─────────────────────────────────────────────────────────────────

// Slide to the next (+1) or previous (-1) station. It is played when the
// pointer has landed, so flicking past a few stations costs nothing.
void tune(int step) {
    float progress = (millis() - modeAt) / (float)TUNE_MS;
    cursorFrom = mode == MODE_TUNE ? cursorX(cursorFrom, channel, stationCount, progress)
                                   : slotX(channel, stationCount);
    channel = ((channel - 1 + step) % stationCount + stationCount) % stationCount + 1;
    direction = step > 0 ? 1 : -1;
    paused = false;
    radio.stop();
    mode = MODE_PLAY;                      // so setMode() restarts the clock
    setMode(MODE_TUNE);
    savedAt = millis();
}

void playStation() {
    radio.play(station().url);
    radio.pause(paused);
    stationWanted = false;
    if (!addressUntil) setMode(MODE_CONNECT);
}

// The settings page's address and code, over the radio, which keeps playing
void showAddress(uint32_t ms) {
    addressUntil = millis() + ms;
    if (!addressUntil) addressUntil = 1;
    setMode(MODE_SETUP);
}

// What the screen shows when nothing special is going on
Mode restingMode() {
    RadioStream::State s = radio.state();
    if (s == RadioStream::FAILED) return MODE_FAIL;
    if (s != RadioStream::PLAYING) return MODE_CONNECT;
    if (paused) return MODE_PAUSE;
    if (battery <= 10 && !charging) return MODE_LOW;
    return MODE_PLAY;
}

// ── The wheel ────────────────────────────────────────────────────────────────

JogEvent fromSerial = JOG_NONE;          // the Serial Monitor can work the wheel too

// APPS, pressed: the Apps screen takes the display and the wheel until the wheel
// is held (an install restarts JogDeck instead). The stream stops first, so the
// download has the Wi-Fi to itself; then the station starts again from scratch.
void openApps() {
    radio.stop();
    radio.hiss(0);
    JogDeckApps.open();
    fromSerial = JOG_NONE;
    addressUntil = 0;
    stationWanted = true;                  // update() plays it again (paused stays paused)
    setMode(MODE_CONNECT);
}

void handleWheel() {
    JogEvent e = JogDeck.jog();
    if (e == JOG_NONE && fromSerial != JOG_NONE) {
        e = fromSerial;
        fromSerial = JOG_NONE;
        JogDeck.stayAwake();
    }
    if (e == JOG_NONE) return;
    if (mode == MODE_NIGHT) {              // the first touch only wakes it
        setMode(restingMode());
        return;
    }
    if (mode == MODE_SETUP) {              // any touch closes the address; hold: APPS
        if (addressUntil) {
            addressUntil = 0;
            setMode(e == JOG_HOLD ? MODE_APPS : restingMode());
        }
        return;
    }
    if (mode == MODE_APPS) {               // press: the Apps screen; anything else: back
        if (e == JOG_CENTER) openApps();
        else setMode(restingMode());
        return;
    }

    if (e == JOG_UP || e == JOG_DOWN) {
        int step = e == JOG_UP ? 1 : -1;
        if (mode == MODE_VOLUME) {
            volume = constrain(volume + step * 5, 0, 100);
            JogDeck.speaker.volume(volume);
            volumeAt = millis();
            savedAt = millis();
        } else {
            tune(step);
        }
    } else if (e == JOG_CENTER) {
        if (mode == MODE_VOLUME) setMode(restingMode());
        else if (mode == MODE_FAIL) tune(1);
        else if (mode != MODE_TUNE) {
            paused = !paused;
            radio.pause(paused);
            if (mode == MODE_PLAY || mode == MODE_LOW || mode == MODE_PAUSE) setMode(restingMode());
        }
    } else if (e == JOG_HOLD) {
        if (mode == MODE_VOLUME) showAddress(ADDRESS_MS);
        else if (mode == MODE_PLAY || mode == MODE_PAUSE || mode == MODE_LOW || mode == MODE_CONNECT) {
            volumeAt = millis();
            setMode(MODE_VOLUME);
        }
    }
}

// ── What happens by itself ───────────────────────────────────────────────────

void update() {
    uint32_t now = millis(), in = now - modeAt;
    settings.loop();
    if (settings.changed()) applySettings();
    bool online = settings.online();

    // Wi-Fi
    if (online) {
        wifiLostAt = 0;
        if (!clockSet) {                     // not before: it needs the network running
            configTzTime(settings.get("tz").c_str(), "pool.ntp.org", "time.google.com");
            clockSet = true;
        }
        if (setupByUs) { settings.closeSetup(); setupByUs = false; }
        if (mode == MODE_SETUP && !addressUntil) { stationWanted = true; setMode(MODE_CONNECT); }
        if (stationWanted && mode != MODE_TUNE) playStation();
        if (!addressShown) {                 // where the settings page is, for a moment
            addressShown = true;
            showAddress(BOOT_ADDRESS_MS);
        }
        if (addressUntil && (int32_t)(now - addressUntil) >= 0) {
            addressUntil = 0;
            setMode(restingMode());
        }
    } else {
        if (!wifiLostAt) wifiLostAt = now;
        if (addressUntil) {                  // no address to show without the Wi-Fi
            addressUntil = 0;
            setMode(MODE_CONNECT);
        }
        if (!settings.setupOpen() && now - wifiLostAt > WIFI_WAIT_MS) {
            settings.openSetup();
            setupByUs = true;
        }
        stationWanted = true;
        if (settings.setupOpen()) {
            setMode(MODE_SETUP);
            return;
        }
        if (mode != MODE_TUNE && mode != MODE_VOLUME) setMode(MODE_CONNECT);
    }

    switch (mode) {
        case MODE_TUNE:
            if (in >= TUNE_MS) {
                if (online) playStation();
                else setMode(MODE_CONNECT);
            }
            break;
        case MODE_CONNECT:
        case MODE_PLAY:
        case MODE_PAUSE:
        case MODE_LOW:
            if (online) setMode(restingMode());
            break;
        case MODE_FAIL:
            if (in >= FAIL_MS) tune(1);
            break;
        case MODE_VOLUME:
            if (now - volumeAt >= VOLUME_MS) setMode(restingMode());
            break;
        case MODE_APPS:
            if (in >= APPS_MS) setMode(restingMode());
            break;
        case MODE_NIGHT:
            if (radio.state() != RadioStream::PLAYING || paused) setMode(restingMode());
            break;
        default:
            break;
    }

    // Alone for a while
    uint32_t idle = JogDeck.idle();
    if ((mode == MODE_PLAY || mode == MODE_LOW) && nightAfterMs && idle > nightAfterMs) setMode(MODE_NIGHT);
    if (mode == MODE_PAUSE && sleepAfterMs && idle > sleepAfterMs) {
        radio.stop();
        JogDeck.speaker.end();
        JogDeck.sleep();                     // UP or a press starts the radio again
    }

    // Static between stations: loud while the pointer moves, then softer
    float hiss = 0;
    if (online && !paused) {
        if (mode == MODE_TUNE) hiss = 1;
        else if (mode == MODE_CONNECT) hiss = in < 1500 ? 1 - in / 1500.0f * 0.7f : 0.3f;
    }
    radio.hiss(hiss);

    // Keep the station and the volume, a little after the last change
    if (savedAt && now - savedAt > 3000) {
        settings.set("channel", (long)channel);
        settings.set("volume", (long)volume);
        savedAt = 0;
    }
}

// ── The screen ───────────────────────────────────────────────────────────────

// A song title (UTF-8; RadioStream has already turned GBK or Latin-1 into it) for the
// screen: ASCII in capitals, accented letters as plain ones, curly quotes and
// dashes as plain ones, Chinese (and kana) kept if the font has it, else "?".
void cleanTitle(const char *in, char *out, size_t size) {
    static const char latin1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
    size_t n = 0;
    out[0] = 0;
    while (*in) {
        const char *from = in;
        uint32_t c = utf8Next(in);
        if (c < 0x80) c = toupper(c);
        else if (c >= 0xC0 && c <= 0xFF) c = latin1[c - 0xC0];
        else if (c == 0x2018 || c == 0x2019) c = '\'';
        else if (c == 0x201C || c == 0x201D) c = '"';
        else if (c == 0x2013 || c == 0x2014) c = '-';
        else if (c == 0x00B7 || c == 0x30FB) c = '.';
        else if (!cjkGlyph(c)) c = '?';
        else {                                // kept as it came: whole, or not at all
            size_t k = in - from;
            if (n + k >= size) break;
            memcpy(out + n, from, k);
            n += k;
            out[n] = 0;
            continue;
        }
        if (n + 1 >= size) break;
        out[n++] = (char)c;
        out[n] = 0;
    }
    while (n && out[n - 1] == ' ') out[--n] = 0;
    if (!strcmp(out, "-")) out[0] = 0;
}

int wifiBars() {
    if (!settings.online()) return 0;
    int rssi = WiFi.RSSI();
    return rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
}

void draw() {
    uint32_t now = millis();
    const Station &s = station();

    char raw[192], clock[8] = "--:--", date[16] = "", setupLine[40], ip[20] = "";
    radio.title(raw, sizeof(raw));
    cleanTitle(raw, track, sizeof(track));
    struct tm t;
    if (getLocalTime(&t, 0) && t.tm_year > 120) {       // in the time zone set on the page
        static const char *days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
        static const char *months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                       "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
        snprintf(clock, sizeof(clock), "%02d:%02d", t.tm_hour, t.tm_min);
        snprintf(date, sizeof(date), "%s %d %s", days[t.tm_wday % 7], t.tm_mday, months[t.tm_mon % 12]);
    }
    bool online = settings.online();
    cleanTitle(settings.message(online ? 2 : 1), setupLine, sizeof(setupLine));
    if (online) strlcpy(ip, WiFi.localIP().toString().c_str(), sizeof(ip));

    View v = {};
    v.mode = mode;
    v.ms = now;
    v.channel = channel;
    v.channels = stationCount;
    v.name = s.name;
    v.genre = s.genre;
    v.color = s.color;
    v.track = s.titles ? track : "";
    v.cursorFrom = cursorFrom;
    v.direction = direction;
    v.progress = (now - modeAt) / (float)TUNE_MS;
    v.buffered = radio.buffered();
    v.connectWord = settings.online() ? "BUFFERING" : "JOINING WI-FI";
    v.countdown = 3 - (int)((now - modeAt) / 1000);
    if (v.countdown < 1) v.countdown = 1;
    v.nextChannel = channel % stationCount + 1;
    v.volume = volume;
    radio.bands(v.bands);
    radio.fineBands(v.fine);
    v.wifiBars = wifiBars();
    v.battery = battery;
    v.charging = charging;
    v.lowBattery = battery <= 10 && !charging;
    v.clock = clock;
    v.date = date;
    v.ip = online ? ip : "";
    v.setupTop = online ? "SETTINGS PAGE" : "NO WI-FI";
    v.setupBig = online ? ip : "SCAN TO SET UP";
    v.setupLine = setupLine;
    if (mode == MODE_SETUP && addressUntil && (now / 3000) % 2) v.setupLine = "HOLD FOR APPS";   // every 3 s

    drawScreen(v, frame);
    JogDeck.display.pushImage(0, 0, SCREEN_W, SCREEN_H, frame);
    if (mode == MODE_SETUP) settings.drawQr(1, 1, 74, LB_RGB(4, 9, 8), LB_WHITE);
    JogDeck.display.flush();
}

// ── Testing from the Serial Monitor ──────────────────────────────────────────

void report() {
    static const char *states[] = {"idle", "connecting", "buffering", "playing", "failed"};
    static const char *modes[] = {"play", "pause", "tune", "connect", "fail", "volume", "low", "night", "setup", "apps"};
    static uint32_t lastReceived = 0, lastAt = 0;
    uint32_t received = radio.received(), now = millis();
    uint32_t kbit = lastAt ? (received - lastReceived) * 8 / (now - lastAt + 1) : 0;
    Serial.printf("Radio: CH %02d/%02d %s, screen %s, stream %s, buffer %lu B, in %lu kbit/s, "
                  "ran dry %lu, volume %d, frame %lu ms, free %u KB + %u KB PSRAM\n",
                  channel, stationCount, station().name, modes[mode], states[radio.state()],
                  (unsigned long)radio.fill(), (unsigned long)kbit, (unsigned long)radio.dry(), volume,
                  (unsigned long)drawUs / 1000, (unsigned)(ESP.getFreeHeap() / 1024),
                  (unsigned)(ESP.getFreePsram() / 1024));
    lastReceived = received;
    lastAt = now;
}

void serialCommands() {
    static char line[24];
    static uint8_t n = 0;
    static JogEvent holding = JOG_NONE;
    static uint32_t nextRepeat = 0;

    while (Serial.available()) {
        char ch = Serial.read();
        if (ch != '\n' && ch != '\r') {
            if (n < sizeof(line) - 1) line[n++] = ch;
            continue;
        }
        line[n] = 0;
        n = 0;
        if (!strcmp(line, "u")) fromSerial = JOG_UP;
        else if (!strcmp(line, "d")) fromSerial = JOG_DOWN;
        else if (!strcmp(line, "c")) fromSerial = JOG_CENTER;
        else if (!strcmp(line, "h")) fromSerial = JOG_HOLD;
        else if (!strcmp(line, "U") || !strcmp(line, "D")) {
            JogEvent e = line[0] == 'U' ? JOG_UP : JOG_DOWN;
            holding = holding == e ? JOG_NONE : e;
            if (holding) { fromSerial = holding; nextRepeat = millis() + 400; }
        } else if (line[0] == 't' && line[1] == ' ') {
            int to = constrain(atoi(line + 2), 1, stationCount);
            if (to != channel) tune(to - channel);
        } else if (!strcmp(line, "stat")) report();
        else if (!strcmp(line, "shot")) {
            const uint16_t *fb = JogDeck.display.framebuffer();
            if (!fb) fb = frame;
            Serial.printf("SHOT %d %d\n", SCREEN_W, SCREEN_H);
            Serial.write((const uint8_t *)fb, SCREEN_W * SCREEN_H * 2);
            Serial.println();
        }
    }
    // Held: repeat like the real wheel, after 400 ms, then every 120 ms
    if (holding && fromSerial == JOG_NONE && (int32_t)(millis() - nextRepeat) >= 0) {
        fromSerial = holding;
        nextRepeat = millis() + 120;
    }
}

// ─────────────────────────────────────────────────────────────────────────────

void setup() {
    Serial.begin(115200);
    JogDeck.display.setSpiHz(SPI_HZ);
    JogDeck.begin();
    JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project

    settings.rows("stations", "Stations", "name:upper:48|genre:upper:15|stream:text:199|on:toggle",
                  DEFAULT_STATIONS, MAX_STATIONS,
                  "A name for the screen (Chinese works too, up to 16 characters), a genre and a "
                  "free stream over http:// (https is not "
                  "supported): MP3 or AAC, 64 kbit/s AAC plays best. http:// HLS links (.m3u8) "
                  "work too. Genres with a colour: JAZZ, "
                  "ELECTRONIC, LOFI, AMBIENT, SOUL, CLASSICAL, DISCO, COUNTRY, NEWS (no song titles). "
                  "Switch a station off to take it off the dial without losing it. Song titles in "
                  "Chinese are shown too.");
    settings.list("add", "Add many stations at once", "",
                  "Paste one a line: NAME | GENRE | http://stream (or NAME | http://stream); "
                  "a stream may be an HLS link (.m3u8). "
                  "They join the end of the list above when you save.");
    settings.number("channel", "Station to start with", 6, 1, MAX_STATIONS);
    settings.number("volume", "Volume", 40, 0, 100, "Small speakers sound best well below 100.");
    settings.number("bright", "Screen brightness (%)", 100, 10, 100);
    settings.number("night", "Dim to the night clock after (minutes, 0 = never)", 2, 0, 60,
                    "The night screen: the music as big glowing columns, with the time and the date.");
    settings.number("sleep", "Sleep when paused for (minutes, 0 = never)", 10, 0, 120);
    settings.text("tz", "Time zone", TIME_ZONE,
                  "For the clock and the date. A POSIX TZ string: CST-8 (China), HKT-8 (Hong Kong), "
                  "GMT0BST,M3.5.0/1,M10.5.0 (UK), "
                  "EST5EDT,M3.2.0,M11.1.0 (US East), UTC0.");
    settings.load();
    applySettings();
    stationWanted = true;

    // Show "joining Wi-Fi" while it joins, then the radio or the setup code
    mode = MODE_CONNECT;
    modeAt = millis();
    if (!radio.begin()) Serial.println("Radio: not enough memory for the stream");
    draw();
    settings.begin();
    if (settings.setupOpen()) setMode(MODE_SETUP);
}

void loop() {
    static uint32_t lastFrame = 0, lastBattery = 0, lastReport = 0;
    serialCommands();
    handleWheel();
    update();

    if (millis() - lastBattery > 5000 || !lastBattery) {
        battery = JogDeck.batteryPercent();
        charging = JogDeck.charging();
        lastBattery = millis();
    }
    if (millis() - lastFrame >= (mode == MODE_NIGHT ? NIGHT_FRAME_MS : FRAME_MS)) {
        lastFrame = millis();
        uint32_t start = micros();
        draw();
        drawUs = micros() - start;
    }
    if (millis() - lastReport >= REPORT_MS) {
        lastReport = millis();
        report();
    }
    delay(1);
}
