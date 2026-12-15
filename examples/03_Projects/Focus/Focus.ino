// Focus - a pomodoro timer for your desk, in the "Tide" look
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
//   Tools > Flash Size: 16MB, PSRAM: OPI PSRAM,
//   Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)
// Library: Lonely Binary JogDeck
//
// Focus for 25 minutes, rest for 5, and after four rounds take a long break.
// The colour block is the time that is left: it recedes like the tide.
//
//   press in      start / pause; when the bell rings: next part
//   UP / DOWN     on the start screen: focus length, 5 to 90 minutes
//   hold          give up this part; on the start screen: today's tally;
//                 on the tally: the settings page; on the settings page: APPS
//                 (press to update Focus or install another project, over Wi-Fi)
//
// Settings (a web page, over JogDeck's own Wi-Fi or yours): the lengths,
// rounds before the long break, sound and volume, the light on the back, and
// setting the clock from the internet so TODAY starts at midnight. Holding
// the wheel in while JogDeck starts also opens the settings.
//
// It goes to sleep after a minute on the start screen. Press the wheel in or
// push it UP to wake it; today's count and the round are kept.

#define APP_VERSION "1.3.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <Preferences.h>
#include <time.h>
#include "ui.h"

// ── Timings (from the design) ───────────────────────────────────────────────
#define FRAME_MS          40         // 25 frames a second
#define SLEEP_IDLE_MS     60000      // start screen untouched this long: sleep prompt
#define SLEEP_COUNT_S     10         // the prompt counts down this long
#define PAUSED_IDLE_MS    300000     // paused and untouched this long: sleep prompt
#define RING_IDLE_MS      900000     // bell unanswered this long: sleep prompt
#define MENU_IDLE_MS      60000      // tally screen: back to start
#define SETUP_IDLE_MS     300000     // settings screen: back to start
#define APPS_IDLE_MS      60000      // APPS screen: back to start
#define OVERLAY_MS        3000       // low battery / charging screen
#define TAP_MS            120
#define FLICK_MS          150
#define HOLD_MS           600
#define LOW_BATTERY       10         // %

JogDeckSettings settings("Focus", APP_VERSION);

// ── Settings ────────────────────────────────────────────────────────────────
// Time zones for the clock: what the page shows | the POSIX rule
static const char *const ZONES[][2] = {
  {"Sydney, Melbourne, Canberra", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
  {"Brisbane", "AEST-10"},
  {"Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
  {"Darwin", "ACST-9:30"},
  {"Perth", "AWST-8"},
  {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
  {"Tokyo, Seoul", "JST-9"},
  {"Beijing, Hong Kong, Singapore", "CST-8"},
  {"Bangkok, Jakarta", "<+07>-7"},
  {"India", "IST-5:30"},
  {"Dubai", "<+04>-4"},
  {"Moscow", "MSK-3"},
  {"Berlin, Paris, Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"London, Dublin, Lisbon", "GMT0BST,M3.5.0/1,M10.5.0"},
  {"UTC", "UTC0"},
  {"Sao Paulo", "<-03>3"},
  {"New York, Toronto", "EST5EDT,M3.2.0,M11.1.0"},
  {"Chicago, Mexico City", "CST6CDT,M3.2.0,M11.1.0"},
  {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
  {"Phoenix", "MST7"},
  {"Los Angeles, Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
  {"Honolulu", "HST10"},
};
#define ZONE_COUNT (int)(sizeof(ZONES) / sizeof(ZONES[0]))

struct Config {
  int  focus = 25, shortBreak = 5, longBreak = 15, rounds = 4;
  bool sound = true;
  int  volume = 40;
  bool light = true;
  bool clock = false;
  int  zone = 0;
} cfg;

static String zoneOptions() {
  String s;
  for (int i = 0; i < ZONE_COUNT; i++) {
    if (i) s += "|";
    s += ZONES[i][0];
  }
  return s;
}

static void declareSettings() {
  static String zones = zoneOptions();          // must outlive the page
  settings.number("focus", "Focus (minutes)", 25, 5, 90, "Also set on JogDeck: push UP or DOWN on the start screen.");
  settings.number("short", "Short break (minutes)", 5, 1, 30);
  settings.number("long", "Long break (minutes)", 15, 5, 60);
  settings.number("rounds", "Rounds before a long break", 4, 2, 6);
  settings.toggle("sound", "Sound", true, "A chime when a part starts and ends.");
  settings.number("volume", "Volume (%)", 40, 5, 100);
  settings.toggle("light", "Light on the back", true, "Glows in the colour of the part you are in.");
  settings.toggle("clock", "Set the clock from the internet", false,
                  "Uses your Wi-Fi for a moment when JogDeck starts. TODAY then counts from midnight, "
                  "and is kept when the battery runs out. Off: TODAY counts from when it was switched on.");
  settings.choice("zone", "Time zone", zones.c_str(), 0, "For the midnight of TODAY.");
}

static void readSettings() {
  cfg.focus      = constrain(settings.getInt("focus"), 5, 90);
  cfg.shortBreak = constrain(settings.getInt("short"), 1, 30);
  cfg.longBreak  = constrain(settings.getInt("long"), 5, 60);
  cfg.rounds     = constrain(settings.getInt("rounds"), 2, 6);
  cfg.sound      = settings.getBool("sound");
  cfg.volume     = constrain(settings.getInt("volume"), 5, 100);
  cfg.light      = settings.getBool("light");
  cfg.clock      = settings.getBool("clock");
  cfg.zone       = constrain(settings.getInt("zone"), 0, ZONE_COUNT - 1);
  JogDeck.speaker.volume(cfg.volume);
  setenv("TZ", ZONES[cfg.zone][1], 1);
  tzset();
}

// ── What is kept while JogDeck sleeps ───────────────────────────────────────
#define KEPT_MAGIC 0xF0C05EED
struct Kept {
  uint32_t magic;
  int      mins, today, round;
  uint32_t day;                // the day today counts, yyyymmdd (0: no clock)
  bool     paused;             // slept while paused: come back paused
  uint8_t  phase;
  int32_t  remainMs, totalMs;
};
RTC_DATA_ATTR Kept kept;

// ── State ───────────────────────────────────────────────────────────────────
uint16_t *fb;
View     v;                    // what the screen shows
Screen   scr = SCR_READY;
Phase    phase = PH_FOCUS;
int      mins = 25, today = 0, round_ = 1;
int32_t  remainMs = 0, totalMs = 1;
bool     paused = false, nextLong = false, ringing = false;
uint32_t doneAt = 0, ringStart = 0, nextRing = 0;
uint32_t lastInput = 0, sleepStart = 0;
Screen   sleepFrom = SCR_READY;
uint32_t overlayUntil = 0;
uint32_t tapAt = 0, upAt = 0, downAt = 0, pressAt = 0;
bool     pressing = false, holdFired = false;
uint32_t minsChangedAt = 0;
bool     minsDirty = false;
uint32_t savedAt = 0;
uint32_t day = 0;              // yyyymmdd that today counts, 0 = since power on
int      battery = 100;
bool     charging = false;
int      fakeBattery = -1, fakeCharging = -1;   // from the serial debug
uint32_t speed = 1;                             // ditto: time runs this much faster
bool     clockAsked = false;
bool     appsAsked = false;        // APPS pressed: open the Apps screen at the top of the next loop

Preferences store;             // today's count, so it outlives a flat battery

// ── Clock and today's count ─────────────────────────────────────────────────
static bool clockValid() { return time(nullptr) > 1700000000; }

static uint32_t dayKey() {
  if (!clockValid()) return 0;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

static void saveToday() {
  store.putUInt("day", day);
  store.putInt("n", today);
}

// The clock is right (just set, or still running from before a sleep): count
// today from midnight, and keep what was counted earlier today.
static void clockArrived() {
  uint32_t key = dayKey();
  if (!key || key == day) return;
  int stored = store.getUInt("day", 0) == key ? store.getInt("n", 0) : 0;
  today = day == 0 ? max(today, stored) : stored;   // since power on -> today
  day = key;
  saveToday();
  Serial.printf("clock: %lu, today %d\n", (unsigned long)day, today);
}

static void checkMidnight() {
  uint32_t key = dayKey();
  if (key && day && key != day) {
    day = key;
    today = 0;
    saveToday();
  }
}

static void todayLines(const char *&l1, const char *&l2) {
  static char a[8], b[12];
  if (!day) { l1 = "SINCE"; l2 = "POWER ON"; return; }
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  strftime(a, sizeof a, "%a", &t);
  strftime(b, sizeof b, "%b %d", &t);
  for (char *p = a; *p; p++) *p = toupper(*p);
  for (char *p = b; *p; p++) *p = toupper(*p);
  if (b[4] == '0') memmove(b + 4, b + 5, strlen(b + 4));   // "DEC 03" -> "DEC 3"
  l1 = a; l2 = b;
}

// ── Sound and light ─────────────────────────────────────────────────────────
static void chime(const float *hz, int n, uint32_t ms) {
  if (!cfg.sound) return;
  for (int i = 0; i < n; i++) {
    JogDeck.speaker.tone(hz[i], ms);
    JogDeck.speaker.tone(0, 20);
  }
}
static void soundStart()      { static const float n[] = {660, 880};      chime(n, 2, 80); }
static void soundFocusEnd()   { static const float n[] = {523, 659, 784}; chime(n, 3, 140); }
static void soundBreakEnd()   { static const float n[] = {784, 587};      chime(n, 2, 140); }

static float ledR, ledG, ledB;
static uint8_t ledShown[3] = {1, 1, 1};

static void ledTarget(float &r, float &g, float &b, uint32_t now) {
  r = g = b = 0;
  if (!cfg.light) return;
  auto set = [&](uint32_t hex, float k) {
    r = ((hex >> 16) & 255) * k; g = ((hex >> 8) & 255) * k; b = (hex & 255) * k;
  };
  uint32_t col = phase == PH_BREAK ? 0x7BE0AD : phase == PH_LONG ? 0x9CB6FF : 0xE8452C;
  float wave2 = (1 - cosf(now / 2000.0f * 2 * PI)) / 2;     // 2 s
  float wave4 = (1 - cosf(now / 4000.0f * 2 * PI)) / 2;     // 4 s
  switch (scr) {
    case SCR_READY: case SCR_TODAY: case SCR_SETUP: case SCR_WIFI: case SCR_APPS:
      set(0xFFE6C8, 0.08f); break;                          // warm white
    case SCR_RUN:
      set(col, paused ? 0.03f + 0.22f * wave4 : 0.25f); break;
    case SCR_DONE:
      set(0xE8452C, ringing ? 0.05f + 0.45f * wave2 : 0.25f); break;
    case SCR_BRKDONE:
      set(0x7BE0AD, ringing ? 0.05f + 0.45f * wave2 : 0.25f); break;
    default: break;                                          // sleep: off
  }
}

static void updateLed(uint32_t now, uint32_t dt) {
  float r, g, b;
  ledTarget(r, g, b, now);
  float k = min(1.0f, dt / 300.0f);                         // ~1 s to settle
  ledR += (r - ledR) * k; ledG += (g - ledG) * k; ledB += (b - ledB) * k;
  uint8_t c[3] = {(uint8_t)lroundf(ledR), (uint8_t)lroundf(ledG), (uint8_t)lroundf(ledB)};
  if (memcmp(c, ledShown, 3)) {
    memcpy(ledShown, c, 3);
    JogDeck.rgb(c[0], c[1], c[2]);
  }
}

// ── Battery ─────────────────────────────────────────────────────────────────
static void readBattery() {
  static uint32_t at = 0;
  static float avg = -1;
  if (at && millis() - at < 2000) return;
  at = millis();
  int p = JogDeck.batteryPercent();
  avg = avg < 0 ? p : avg * 0.7f + p * 0.3f;
  battery = fakeBattery >= 0 ? fakeBattery : (int)lroundf(avg);
  // The charge signal flickers (e.g. when nearly full): believe a change only
  // after it has lasted 4 s, and greet the charger only after 30 s without it
  static bool raw = false;
  static uint32_t rawAt = 0, offSince = 0;
  bool chg = fakeCharging >= 0 ? fakeCharging : JogDeck.charging();
  if (chg != raw) { raw = chg; rawAt = millis(); Serial.printf("charge pin %d\n", chg); }
  bool fake = fakeCharging >= 0;
  if (raw != charging && (fake || millis() - rawAt >= 4000)) {
    if (raw && (fake || (offSince && millis() - offSince >= 30000))) overlayUntil = millis() + OVERLAY_MS;   // plugged in
    charging = raw;
    offSince = charging ? 0 : millis();
  }
  if (!raw && !charging && !offSince) offSince = millis();   // unplugged since power-on
}

static void lowCheck() {
  if (battery <= LOW_BATTERY && !charging) overlayUntil = millis() + OVERLAY_MS;
}

// ── The timer ───────────────────────────────────────────────────────────────
static void storeMins() {
  if (!minsDirty) return;
  minsDirty = false;
  settings.set("focus", (long)mins);
  cfg.focus = mins;
}

static void startPhase(Phase p) {
  phase = p;
  totalMs = (p == PH_FOCUS ? mins : p == PH_BREAK ? cfg.shortBreak : cfg.longBreak) * 60000L;
  remainMs = totalMs;
  paused = false;
  ringing = false;
  JogDeck.speaker.stop();
  scr = SCR_RUN;
  soundStart();
  lowCheck();
}

static void finish() {
  ringing = true;
  ringStart = millis();
  nextRing = ringStart + 5000;
  remainMs = 0;
  if (phase == PH_FOCUS) {
    checkMidnight();
    today++;
    saveToday();
    nextLong = round_ >= cfg.rounds;
    scr = SCR_DONE;
    doneAt = millis();
    soundFocusEnd();
  } else {
    scr = SCR_BRKDONE;
    soundBreakEnd();
  }
  lowCheck();
}

// The round after a break (or a skipped one)
static void nextRound() {
  if (phase == PH_LONG || (phase == PH_FOCUS && nextLong)) round_ = 1;
  else round_ = min(round_ + 1, cfg.rounds);
}

static void ring(uint32_t now) {
  if (!ringing) return;
  uint32_t on = now - ringStart;
  if (on > 600000) { ringing = false; return; }                // 10 minutes: enough
  if ((int32_t)(now - nextRing) >= 0) {
    nextRing = now + (on < 60000 ? 5000 : 30000);             // gentle, but not missed
    if (scr == SCR_DONE) soundFocusEnd(); else soundBreakEnd();
  }
}

// ── Settings screen and Wi-Fi ───────────────────────────────────────────────
static void showWifi(const char *a, const char *b) {
  v.screen = SCR_WIFI;
  v.msg1 = a; v.msg2 = b;
  v.t = millis();
  drawView(fb, v);
  JogDeck.display.flush();
}

// ap: open JogDeck's own setup network (wheel held at power-on); otherwise
// join your Wi-Fi, and open the setup network only if that does not work
static void enterSetup(bool ap) {
  storeMins();
  scr = SCR_SETUP;
  if (ap) settings.openSetup();
  else if (!settings.online() && !settings.setupOpen()) {
    showWifi("JOINING", "YOUR WI-FI");
    settings.begin(8000);
  }
  clockAsked = false;
}

static void leaveSetup() {
  if (settings.setupOpen()) settings.closeSetup();
  settings.end();
  scr = SCR_READY;
}

// Hold on the settings screen: the APPS screen. Your Wi-Fi stays joined for it;
// JogDeck's own setup network closes.
static void enterApps() {
  if (settings.setupOpen()) settings.closeSetup();
  scr = SCR_APPS;
}

static void leaveApps() {
  settings.end();
  scr = SCR_READY;
}

// At power-on, when the clock should come from the internet
static void syncClock() {
  showWifi("SETTING", "THE CLOCK");
  bool joined = settings.begin(8000);
  if (settings.setupOpen()) settings.closeSetup();    // no Wi-Fi: no clock, carry on
  if (joined) {
    configTzTime(ZONES[cfg.zone][1], "pool.ntp.org", "time.google.com");
    for (uint32_t t0 = millis(); millis() - t0 < 8000 && !clockValid();) {
      settings.loop();
      showWifi("SETTING", "THE CLOCK");
      delay(40);
    }
  }
  settings.end();
}

// ── Sleep ───────────────────────────────────────────────────────────────────
static void goToSleep() {
  storeMins();
  kept.magic = KEPT_MAGIC;
  kept.mins = mins; kept.today = today; kept.round = round_; kept.day = day;
  kept.paused = sleepFrom == SCR_RUN && paused;
  kept.phase = phase; kept.remainMs = remainMs; kept.totalMs = totalMs;
  if (sleepFrom == SCR_DONE || sleepFrom == SCR_BRKDONE) nextRound();
  JogDeck.speaker.stop();
  JogDeck.rgb(0, 0, 0);
  settings.end();
  v.screen = SCR_OFF;
  drawView(fb, v);
  JogDeck.display.flush();
  JogDeck.sleep();
}

// ── Input: the wheel, or the serial debug ───────────────────────────────────
static JogEvent simQueue[8];
static uint8_t  simCount = 0;
static int      simHeld = 0;              // 1 up, -1 down, 2 centre
static uint32_t simNext = 0;

static void simPush(JogEvent e) { if (simCount < 8) simQueue[simCount++] = e; }

// The Apps screen takes the display and the wheel until the wheel is held (an
// install restarts JogDeck instead). Then the start screen, from scratch.
static void openApps() {
  JogDeck.speaker.stop();
  JogDeckApps.open();
  settings.end();                         // Focus keeps Wi-Fi off outside the settings
  scr = SCR_READY;
  overlayUntil = 0;
  pressing = holdFired = false;
  simHeld = 0; simCount = 0;
  tapAt = upAt = downAt = 0;
  lastInput = millis();                   // the minute before sleep starts now
}

static JogEvent readWheel(uint32_t now) {
  if (simHeld == 1 || simHeld == -1) {
    if ((int32_t)(now - simNext) >= 0) {
      simPush(simHeld == 1 ? JOG_UP : JOG_DOWN);
      simNext = now + 120;
    }
  }
  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE && simCount) {
    e = simQueue[0];
    memmove(simQueue, simQueue + 1, --simCount * sizeof(JogEvent));
  }
  // the long-press bar under the thumb
  bool c = JogDeck.held(JOG_CENTER) || simHeld == 2;
  if (c && !pressing) { pressing = true; pressAt = now; holdFired = false; }
  if (!c) pressing = false;
  if (e == JOG_HOLD) holdFired = true;
  if (simHeld == 2 && !holdFired && now - pressAt >= HOLD_MS) { holdFired = true; e = JOG_HOLD; }
  return e;
}

static void onTap(uint32_t now) {
  tapAt = now;
  if (overlayUntil) { overlayUntil = 0; return; }
  switch (scr) {
    case SCR_SLEEP:   scr = sleepFrom; break;
    case SCR_TODAY:   scr = SCR_READY; break;
    case SCR_SETUP:   leaveSetup(); break;
    case SCR_APPS:    appsAsked = true; break;
    case SCR_READY:   storeMins(); startPhase(PH_FOCUS); break;
    case SCR_DONE:    startPhase(nextLong ? PH_LONG : PH_BREAK); break;
    case SCR_BRKDONE: nextRound(); startPhase(PH_FOCUS); break;
    case SCR_RUN:     paused = !paused; break;
    default:          scr = SCR_READY; break;
  }
}

static void giveUp() {
  ringing = false;
  paused = false;
  JogDeck.speaker.stop();
  scr = SCR_READY;
}

static void onHold() {
  overlayUntil = 0;
  switch (scr) {
    case SCR_READY:   storeMins(); scr = SCR_TODAY; break;
    case SCR_TODAY:   enterSetup(false); break;
    case SCR_SETUP:   enterApps(); break;
    case SCR_APPS:    leaveApps(); break;
    case SCR_SLEEP:   scr = sleepFrom; break;
    case SCR_RUN:     if (phase != PH_FOCUS) nextRound(); giveUp(); break;   // a skipped break still counts the round
    case SCR_DONE:    nextRound(); giveUp(); break;
    case SCR_BRKDONE: nextRound(); giveUp(); break;
    default: break;
  }
}

static void onFlick(int dir, uint32_t now) {
  if (overlayUntil) { overlayUntil = 0; return; }
  if (scr == SCR_SLEEP) { scr = sleepFrom; return; }
  if (scr == SCR_TODAY) { scr = SCR_READY; return; }
  if (scr != SCR_READY) return;                    // never while running
  int m = dir > 0 ? (mins / 5 + 1) * 5 : ((mins + 4) / 5 - 1) * 5;
  mins = constrain(m, 5, 90);
  minsDirty = true;
  minsChangedAt = now;
  if (dir > 0) upAt = now; else downAt = now;
}

// ── Serial debug ────────────────────────────────────────────────────────────
// u d c h      flick up / down, press, long press
// U D C        hold up / down / in; the same letter again lets go
// shot         the screen as RLE: "SHOT 284 76 <bytes>\n" + [count, lo, hi]...
// s            status, frame time, heap, PSRAM
// j [s]        jump to s seconds left (default 65)
// x n          time runs n times faster (1 = normal)
// bat n|-1     pretend the battery is at n %;  chg 0|1|-1  charging
// today n      set today's count;  sleep  the sleep prompt now
static uint32_t drawUs = 0, flushUs = 0, frames = 0, fpsAt = 0, fps = 0;

static void sendShot() {
  // count the bytes first, then send them
  uint32_t bytes = 0;
  for (int i = 0; i < SW * SH;) {
    int n = 1;
    while (i + n < SW * SH && n < 255 && fb[i + n] == fb[i]) n++;
    bytes += 3;
    i += n;
  }
  Serial.printf("SHOT %d %d %lu\n", SW, SH, (unsigned long)bytes);
  uint8_t out[192];
  int k = 0;
  for (int i = 0; i < SW * SH;) {
    int n = 1;
    while (i + n < SW * SH && n < 255 && fb[i + n] == fb[i]) n++;
    out[k++] = n; out[k++] = fb[i] & 255; out[k++] = fb[i] >> 8;
    if (k >= 189) { Serial.write(out, k); k = 0; }
    i += n;
  }
  if (k) Serial.write(out, k);
  Serial.println("\nEND");
}

static const char *screenName(Screen s) {
  static const char *n[] = {"ready", "run", "done", "break-over", "today", "sleep", "off", "battery", "setup", "wifi", "apps"};
  return n[s];
}

static void status() {
  Serial.printf("screen %s%s  phase %d  round %d/%d  left %ld/%ld s  paused %d  ringing %d  mins %d  today %d  day %lu\n",
                screenName(scr), overlayUntil ? "+battery" : "", phase, round_, cfg.rounds, (long)(remainMs / 1000),
                (long)(totalMs / 1000), paused, ringing, mins, today, (unsigned long)day);
  Serial.printf("fps %lu  draw %lu us  flush %lu us  heap %u  psram %u  battery %d%% %s  wifi %s%s\n",
                (unsigned long)fps, (unsigned long)drawUs, (unsigned long)flushUs, ESP.getFreeHeap(), ESP.getFreePsram(),
                battery, charging ? "charging" : "", settings.online() ? "online " : "", settings.setupOpen() ? "setup" : "");
}

static void serialDebug(uint32_t now) {
  static char line[32];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < sizeof line - 1) line[len++] = ch; continue; }
    line[len] = 0;
    len = 0;
    if (!line[0]) continue;
    lastInput = now;
    char *arg = strchr(line, ' ');
    long n = arg ? atol(arg + 1) : -1;
    if (!strcmp(line, "u")) simPush(JOG_UP);
    else if (!strcmp(line, "d")) simPush(JOG_DOWN);
    else if (!strcmp(line, "c")) simPush(JOG_CENTER);
    else if (!strcmp(line, "h")) simPush(JOG_HOLD);
    else if (!strcmp(line, "U")) { simHeld = simHeld == 1 ? 0 : 1; if (simHeld) { simPush(JOG_UP); simNext = now + 400; } }
    else if (!strcmp(line, "D")) { simHeld = simHeld == -1 ? 0 : -1; if (simHeld) { simPush(JOG_DOWN); simNext = now + 400; } }
    else if (!strcmp(line, "C")) {
      if (simHeld == 2) { simHeld = 0; if (!holdFired) simPush(JOG_CENTER); }
      else simHeld = 2;
    }
    else if (!strcmp(line, "shot")) sendShot();
    else if (!strcmp(line, "s")) status();
    else if (line[0] == 'j' && (!line[1] || line[1] == ' ')) { if (scr == SCR_RUN) remainMs = (n < 0 ? 65 : n) * 1000L; }
    else if (line[0] == 'x' && line[1] == ' ') speed = n < 1 ? 1 : n;
    else if (!strncmp(line, "bat", 3)) { fakeBattery = n; readBattery(); }
    else if (!strncmp(line, "chg", 3)) { fakeCharging = n; }
    else if (!strncmp(line, "today", 5)) { today = n < 0 ? 0 : n; saveToday(); }
    else if (!strcmp(line, "sleep")) { sleepFrom = scr == SCR_SLEEP ? sleepFrom : scr; scr = SCR_SLEEP; sleepStart = now; }
    else Serial.printf("? %s\n", line);
  }
}

// ── Setup and loop ──────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("Focus needs the screen buffer (PSRAM).");
    while (true) delay(1000);
  }
  store.begin("focus_day");
  declareSettings();
  settings.load();
  readSettings();
  mins = cfg.focus;

  bool woke = JogDeck.wokeBy() != WOKE_NOT && kept.magic == KEPT_MAGIC;
  if (woke) {
    mins = kept.mins; today = kept.today; round_ = kept.round; day = kept.day;
    if (kept.paused) {
      phase = (Phase)kept.phase; remainMs = kept.remainMs; totalMs = kept.totalMs;
      paused = true;
      scr = SCR_RUN;
    }
  } else {
    // since power on, unless the clock knows the day (see clockArrived)
    today = 0;
    day = 0;
  }
  round_ = constrain(round_, 1, cfg.rounds);
  readBattery();

  bool heldIn = JogDeck.wokeBy() == WOKE_NOT && JogDeck.held(JOG_CENTER);
  if (heldIn) enterSetup(true);                     // wheel held in at power-on
  else if (cfg.clock && !clockValid() && !woke) syncClock();
  if (clockValid()) clockArrived();
  lastInput = millis();
  Serial.println("Focus ready. Debug: u d c h, U D C, shot, s, j, x, bat, chg, today, sleep");
}

void loop() {
  static uint32_t last = millis(), nextFrame = 0, minuteAt = 0;
  if (appsAsked) {                        // before the clock is read, so nothing below sees the time it took
    appsAsked = false;
    openApps();
    last = millis();
  }
  uint32_t now = millis();
  uint32_t dt = now - last;
  last = now;

  serialDebug(now);
  if (scr == SCR_SETUP || settings.online() || settings.setupOpen()) settings.loop();
  if (settings.changed()) {
    readSettings();
    if (!minsDirty) mins = cfg.focus;
    round_ = constrain(round_, 1, cfg.rounds);
    savedAt = now;
  }

  // the wheel
  JogEvent e = readWheel(now);
  if (e != JOG_NONE) lastInput = now;
  if (e == JOG_CENTER) onTap(now);
  else if (e == JOG_HOLD) onHold();
  else if (e == JOG_UP) onFlick(1, now);
  else if (e == JOG_DOWN) onFlick(-1, now);
  if (pressing) lastInput = now;

  // time
  if (scr == SCR_RUN && !paused) {
    remainMs -= (int32_t)(dt * speed);
    if (remainMs <= 0) finish();
  }
  ring(now);
  readBattery();
  if (minsDirty && now - minsChangedAt > 3000) storeMins();
  if (now - minuteAt > 30000) {
    minuteAt = now;
    if (clockValid()) { if (!day) clockArrived(); checkMidnight(); }
  }
  if (scr == SCR_SETUP && settings.online() && cfg.clock && !clockValid() && !clockAsked) {
    clockAsked = true;
    configTzTime(ZONES[cfg.zone][1], "pool.ntp.org", "time.google.com");
  }
  if (overlayUntil && (int32_t)(now - overlayUntil) >= 0) overlayUntil = 0;

  // going to sleep
  uint32_t idle = now - lastInput;
  if (scr == SCR_READY && idle > SLEEP_IDLE_MS) { sleepFrom = SCR_READY; scr = SCR_SLEEP; sleepStart = now; }
  if (scr == SCR_RUN && paused && idle > PAUSED_IDLE_MS) { sleepFrom = SCR_RUN; scr = SCR_SLEEP; sleepStart = now; }
  if ((scr == SCR_DONE || scr == SCR_BRKDONE) && idle > RING_IDLE_MS) {
    ringing = false; sleepFrom = scr; scr = SCR_SLEEP; sleepStart = now;
  }
  if (scr == SCR_TODAY && idle > MENU_IDLE_MS) scr = SCR_READY;
  if (scr == SCR_SETUP && idle > SETUP_IDLE_MS) leaveSetup();
  if (scr == SCR_APPS && idle > APPS_IDLE_MS) leaveApps();
  if (scr == SCR_SLEEP && now - sleepStart >= SLEEP_COUNT_S * 1000UL) goToSleep();

  updateLed(now, dt);

  // draw
  if ((int32_t)(now - nextFrame) < 0) return;
  nextFrame = now + FRAME_MS;
  v.screen = overlayUntil ? SCR_BATTERY : scr;
  v.phase = phase;
  v.t = now;
  v.mins = mins;
  v.today = today;
  v.round = round_;
  v.rounds = cfg.rounds;
  v.remainMs = remainMs;
  v.totalMs = totalMs;
  v.paused = paused;
  v.since = now - doneAt;
  v.nextLong = nextLong;
  v.ringing = ringing;
  v.battery = battery;
  v.charging = charging;
  v.sleepLeft = SLEEP_COUNT_S - (int)((now - sleepStart) / 1000);
  v.tapLeft = now - tapAt < TAP_MS ? TAP_MS - (now - tapAt) : 0;
  v.hold = pressing && !holdFired && now - pressAt > 80 ? min<uint32_t>(1000, (now - pressAt) * 1000 / HOLD_MS) : 0;
  v.upLeft = now - upAt < FLICK_MS ? 1 : 0;
  v.downLeft = now - downAt < FLICK_MS ? 1 : 0;
  todayLines(v.line1, v.line2);
  if (scr == SCR_SETUP) {
    v.msg1 = settings.message(1);
    v.msg2 = settings.message(2);
    v.saved = savedAt && now - savedAt < 3000;
  }
  uint32_t t0 = micros();
  drawView(fb, v);
  if (v.screen == SCR_SETUP) settings.drawQr(QR_X, QR_Y, QR_SIZE, LB_RGB(0x10, 0x0C, 0x0C), LB_RGB(0xF4, 0xF0, 0xEC));
  uint32_t t1 = micros();
  JogDeck.display.flush();
  drawUs = t1 - t0;
  flushUs = micros() - t1;
  frames++;
  if (now - fpsAt >= 5000) {
    fps = frames * 1000 / (now - fpsAt);
    frames = 0;
    fpsAt = now;
  }
}
