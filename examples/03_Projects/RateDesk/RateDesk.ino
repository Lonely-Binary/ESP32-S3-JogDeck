// RateDesk - exchange rates on your desk: up to 8 currencies, today's change, and where each sits in 1 to 10 years.
/*
  A rate board for your currency against up to 8 others, like the boards in
  an old bank: 1 AUD = 4.7312 CNY on split-flap cards, the change since the
  day before, and where today's rate sits between the lowest and highest of
  the last 1, 3, 5 or 10 years. It only shows the rate: no buying, no
  selling, no advice.

  Three screens for each currency, a press of the wheel goes to the next:
    RATE      UP / DOWN: the next currency
    TREND     UP / DOWN: this currency's period, 1Y 3Y 5Y 10Y (the range bar too)
    CONVERT   UP / DOWN: the amount, 1, 5, 10, 20 ... 10K and on (hold UP / DOWN
              to go faster). Hold the wheel: type the amount, digit by digit,
              and which way (AUD -> CNY or CNY -> AUD)
  Each currency keeps its own period, amount and way round.
  Hold the wheel on RATE or TREND: the menu - SWAP, ALERT, SOUND, BRIGHTNESS,
  UP COLOR, UPDATE NOW, PHONE SETTINGS, APPS. In the menu, hold goes back.
  Auto rotate (phone page): RATE goes on to the next currency every 10 or
  30 s while nobody touches the wheel.

  Rates: the European Central Bank's reference rates (one a working day,
  about 16:00 Frankfurt time), from Frankfurter (api.frankfurter.dev, free,
  no key). The first time it gets ten years of days (about 70 KB) and keeps
  them in flash; after that only the new days. Wi-Fi is on only while it
  fetches, then off. With no Wi-Fi it shows the last rate it has, marked
  OFFLINE with its date.

  Alerts: a target rate for each currency (menu ALERT, or the phone page).
  When a rate gets there, the screen, the speaker and the light on the back
  say so until the wheel is pressed. A new 1-year (3, 5, 10) high or low of
  any currency gets its own moment: gold for a high, ice blue for a low.

  Settings on a phone: hold the wheel in while JogDeck starts, or menu
  PHONE SETTINGS. Board: ESP32-S3 DevKitC N16R8. Tools: Flash Size 16MB,
  PSRAM OPI PSRAM, Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".
  Design: JogDeck Rate Desk, "Departure Board". Fonts: Big Shoulders Display
  and Barlow Condensed (SIL Open Font License 1.1), in Assets.h.

  MIT License - Lonely Binary
*/
#define APP_VERSION "1.2.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <time.h>

#include "Rates.h"
#include "Ui.h"

// (declared here, before the functions, for the Arduino IDE)
enum Mode { M_BOOT, M_SETUP, M_HOME, M_MENU, M_OPTIONS, M_EDIT, M_PHONE, M_CELEB, M_ALERT };
enum OptKind { O_SOUND, O_BRIGHT, O_COLOR, O_ALERT };
enum EditKind { E_AMOUNT, E_ALERT };

JogDeckSettings settings("RateDesk", APP_VERSION);
static uint16_t *fb;
static RateView v;

// ── Currencies (all that the ECB publishes) ─────────────────────────────────
static const char *const CODES[] = {"USD", "EUR", "CNY", "JPY", "GBP", "AUD", "NZD", "CAD", "CHF", "HKD",
                                    "SGD", "KRW", "THB", "INR", "MYR", "IDR", "PHP", "ILS", "TRY", "ZAR",
                                    "BRL", "MXN", "SEK", "NOK", "DKK", "ISK", "PLN", "CZK", "HUF", "RON"};
#define CODE_COUNT 30
static const char *CURRENCIES =
    "USD US dollar|EUR Euro|CNY Chinese yuan|JPY Japanese yen|GBP British pound|AUD Australian dollar|"
    "NZD New Zealand dollar|CAD Canadian dollar|CHF Swiss franc|HKD Hong Kong dollar|SGD Singapore dollar|"
    "KRW South Korean won|THB Thai baht|INR Indian rupee|MYR Malaysian ringgit|IDR Indonesian rupiah|"
    "PHP Philippine peso|ILS Israeli shekel|TRY Turkish lira|ZAR South African rand|BRL Brazilian real|"
    "MXN Mexican peso|SEK Swedish krona|NOK Norwegian krone|DKK Danish krone|ISK Icelandic krona|"
    "PLN Polish zloty|CZK Czech koruna|HUF Hungarian forint|RON Romanian leu";

// ── Settings ────────────────────────────────────────────────────────────────
#define MAX_WATCH RATES_PAIRS
struct Config {
  char mine[4] = "CNY";
  char watch[MAX_WATCH][4] = {"AUD"};   // the others, in the order the wheel goes
  int  watchN = 1;
  bool swap = false;              // false: 1 other = ? mine
  int  range = 0;                 // the period of the pair on the screen (each keeps its own)
  bool redUp = true;
  int  sound = 2;                 // 0 off, 1 low, 2 mid, 3 high
  int  bright = 80;
  bool glow = true;
  int  rotate = 0;                // seconds, 0 off
} cfg;

// An alert for each currency (by its place in CODES), in the direction shown:
// 1 top = ? bottom, for 1 of the top (not the 1K of the cards)
struct Alert { bool on = false, below = false; double rate = 0; };
static Alert alerts[CODE_COUNT];

static int cur = 0;                       // the pair on the screen
static const char *theirs() { return cfg.watch[cur]; }
static int codeIndex(const char *c) {
  for (int i = 0; i < CODE_COUNT; i++) if (!strcmp(CODES[i], c)) return i;
  return -1;
}
static Alert &curAlert() { return alerts[codeIndex(theirs())]; }

static char alertHelp[200] = "One for each currency, as JogDeck shows the rate: AUD<4.30 USD>7.25. Or ALERT in the menu.";
static const char *WATCH_HELP =
    "Up to 8, in the order UP / DOWN goes: AUD USD EUR JPY. All: USD EUR CNY JPY GBP AUD NZD CAD CHF HKD SGD "
    "KRW THB INR MYR IDR PHP ILS TRY ZAR BRL MXN SEK NOK DKK ISK PLN CZK HUF RON";
static const uint8_t VOLUME[] = {0, 12, 30, 60};
static const char *const SOUND_NAMES[] = {"OFF", "LOW", "MID", "HIGH"};
static const int BRIGHT_STEPS[] = {10, 25, 50, 75, 100};
static const int ROTATE_S[] = {0, 10, 30};

static void declareSettings() {
  settings.choice("mine", "My currency", CURRENCIES, 2, "The money you count in.");
  settings.text("watch", "Currencies to watch", "AUD USD EUR JPY", WATCH_HELP);
  settings.choice("swap", "Direction", "1 other = ? mine (1 AUD = 4.73 CNY)|1 mine = ? other (1 CNY = 0.21 AUD)", 0,
                  "Or SWAP in the menu on JogDeck (hold the wheel).");
  settings.choice("rotate", "Auto rotate", "Off|Every 10 seconds|Every 30 seconds", 0,
                  "While nobody touches the wheel, RATE goes on to the next currency.");
  settings.choice("upcolor", "UP COLOR", "Red is up, green is down|Green is up, red is down", 0,
                  "Red up is the habit in China, green up in most other places.");
  settings.text("alerts", "Alerts", "", alertHelp);
  settings.choice("sound", "Sound", "Off|Low|Mid|High", 2, "Off is silent: no clicks, no chime, no alert sound.");
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.toggle("glow", "Light on the back", true,
                  "Very dim: the up colour on an up day, the down colour on a down day. Amber while an alert rings.");
}

// "aud, usd eur" -> AUD USD EUR (known codes, not your own, each once, up to 8)
static void parseWatch(const String &text) {
  cfg.watchN = 0;
  String t = text;
  t.toUpperCase();
  int n = t.length();
  for (int i = 0; i < n && cfg.watchN < MAX_WATCH;) {
    if (!isalpha((unsigned char)t[i])) { i++; continue; }
    int j = i;
    while (j < n && isalpha((unsigned char)t[j])) j++;
    if (j - i == 3) {
      char c[4] = {t[i], t[i + 1], t[i + 2], 0};
      bool dup = !strcmp(c, cfg.mine);
      for (int k = 0; k < cfg.watchN; k++) if (!strcmp(cfg.watch[k], c)) dup = true;
      if (!dup && codeIndex(c) >= 0) strcpy(cfg.watch[cfg.watchN++], c);
    }
    i = j;
  }
  if (!cfg.watchN) strcpy(cfg.watch[cfg.watchN++], strcmp(cfg.mine, "USD") ? "USD" : "EUR");
}

// "AUD<4.30 USD>=7.25" (also <= >= and the signs): an alert for each code
static void parseAlerts(const String &text) {
  for (auto &a : alerts) a = Alert();
  String t = text;
  t.toUpperCase();
  t.replace(",", ".");
  t.replace("\u2264", "<");
  t.replace("\u2265", ">");
  int n = t.length();
  for (int i = 0; i + 3 < n; i++) {
    if (!isalpha((unsigned char)t[i]) || (i && isalpha((unsigned char)t[i - 1]))) continue;
    char c[4] = {t[i], t[i + 1], t[i + 2], 0};
    int k = codeIndex(c);
    if (k < 0) continue;
    int j = i + 3;
    while (j < n && t[j] == ' ') j++;
    if (j >= n || (t[j] != '<' && t[j] != '>')) continue;
    bool below = t[j] == '<';
    j++;
    while (j < n && (t[j] == '=' || t[j] == ' ')) j++;
    double r = atof(t.c_str() + j);
    if (r > 0) { alerts[k].on = true; alerts[k].below = below; alerts[k].rate = r; }
  }
}
static String alertsText() {
  String out;
  for (int k = 0; k < CODE_COUNT; k++) {
    if (!alerts[k].on) continue;
    char a[24];
    snprintf(a, sizeof a, "%s%s%s%.6g", out.length() ? " " : "", CODES[k], alerts[k].below ? "<" : ">", alerts[k].rate);
    out += a;
  }
  return out;
}

static void readSettings() {
  int m = constrain((int)settings.getInt("mine"), 0, CODE_COUNT - 1);
  strcpy(cfg.mine, CODES[m]);
  parseWatch(settings.get("watch"));
  cfg.swap = settings.getInt("swap") == 1;
  cfg.rotate = ROTATE_S[constrain((int)settings.getInt("rotate"), 0, 2)];
  cfg.redUp = settings.getInt("upcolor") == 0;
  parseAlerts(settings.get("alerts"));
  cfg.sound = constrain((int)settings.getInt("sound"), 0, 3);
  cfg.bright = constrain((int)settings.getInt("bright"), 5, 100);
  cfg.glow = settings.getBool("glow");
}

// ── Sounds: made at the start, played from memory ───────────────────────────
#define SND_RATE 16000
enum Snd { S_CLICK, S_TICK, S_CHORD, S_HIGH, S_LOW, S_ALERT, S_COUNT };
static uint8_t *sndWav[S_COUNT];
static size_t sndLen[S_COUNT];

static void put32(uint8_t *p, uint32_t x) { p[0] = x; p[1] = x >> 8; p[2] = x >> 16; p[3] = x >> 24; }
static void put16(uint8_t *p, uint16_t x) { p[0] = x; p[1] = x >> 8; }

// a bell: a sine and an inharmonic partial that dies sooner
static float bellNote(float f, float t, float tau) {
  if (t < 0) return 0;
  float a = t < 0.004f ? t / 0.004f : 1;
  return a * expf(-t / tau) * (sinf(2 * PI * f * t) + 0.35f * sinf(2 * PI * f * 2.76f * t) * expf(-t / 0.06f));
}

static void makeSound(int k, int ms) {
  int n = SND_RATE * ms / 1000;
  sndLen[k] = 44 + n * 2;
  uint8_t *h = (uint8_t *)heap_caps_malloc(sndLen[k], MALLOC_CAP_SPIRAM);
  if (!h) { sndLen[k] = 0; return; }
  sndWav[k] = h;
  memcpy(h, "RIFF", 4); put32(h + 4, 36 + n * 2); memcpy(h + 8, "WAVEfmt ", 8);
  put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 1); put32(h + 24, SND_RATE);
  put32(h + 28, SND_RATE * 2); put16(h + 32, 2); put16(h + 34, 16);
  memcpy(h + 36, "data", 4); put32(h + 40, n * 2);
  static const float UP5[] = {784, 988, 1175, 1319, 1568}, DOWN5[] = {880, 740, 659, 554, 440};
  uint32_t seed = 777 + k;
  float lp = 0;
  for (int i = 0; i < n; i++) {
    float t = (float)i / SND_RATE, x = 0;
    seed = seed * 1664525 + 1013904223;
    float noise = ((int32_t)seed >> 8) / 8388608.0f;
    lp += 0.35f * (noise - lp);
    switch (k) {
      case S_CLICK:   // a soft "ta": a muffled tap, 20 ms
        x = lp * expf(-t / 0.0025f) * 1.4f + sinf(2 * PI * 1500 * t) * expf(-t / 0.003f) * 0.5f;
        break;
      case S_TICK:    // a small "tick", 10 ms
        x = sinf(2 * PI * 3200 * t) * expf(-t / 0.0012f) * 0.7f + noise * expf(-t / 0.0005f) * 0.25f;
        break;
      case S_CHORD:   // a soft rising chord, C E G, 450 ms
        for (int j = 0; j < 3; j++) {
          static const float F[] = {523.25f, 659.25f, 783.99f};
          float tt = t - j * 0.09f;
          if (tt > 0) x += 0.33f * (tt < 0.01f ? tt / 0.01f : 1) * expf(-tt / 0.16f) * (sinf(2 * PI * F[j] * tt) + 0.2f * sinf(4 * PI * F[j] * tt));
        }
        break;
      case S_HIGH:    // five bells going up, 1 s
      case S_LOW:     // five going down
        for (int j = 0; j < 5; j++) x += 0.4f * bellNote(k == S_HIGH ? UP5[j] : DOWN5[j], t - j * 0.15f, 0.22f);
        break;
      case S_ALERT:   // ding-dong, clear but not shrill
        x = 0.55f * bellNote(1319, t, 0.3f) + 0.55f * bellNote(1047, t - 0.28f, 0.35f);
        break;
    }
    int s = (int)(x * 20000);
    put16(h + 44 + i * 2, (uint16_t)(int16_t)constrain(s, -32767, 32767));
  }
}

static void makeSounds() {
  makeSound(S_CLICK, 20);
  makeSound(S_TICK, 10);
  makeSound(S_CHORD, 450);
  makeSound(S_HIGH, 1000);
  makeSound(S_LOW, 1000);
  makeSound(S_ALERT, 800);
}

static void play(Snd s, int level = -1) {
  if (level < 0) level = cfg.sound;
  if (!level || !sndLen[s]) return;
  if (s == S_TICK && JogDeck.speaker.playing()) return;     // fast steps: no queue of ticks
  JogDeck.speaker.volume(VOLUME[level]);
  JogDeck.speaker.playWav(sndWav[s], sndLen[s]);
}

// ── The rates, as shown ─────────────────────────────────────────────────────
static Rates::Day hist[RATES_MAX];         // the pair on the screen
static Rates::Day *scratch = nullptr;      // the others, one at a time (PSRAM)
static int histN = 0;
static uint32_t histVer = 0;
static float trendBuf[RATES_MAX];
static double nowRate = 0;                // in the direction shown, 1 top = ? bottom
static int unitMul = 1;
static uint16_t lastDay = 0;
static const int RANGE_DAYS[] = {365, 1096, 1827, 3653};
static const char *const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

static double shown(float canonical) { return cfg.swap ? 1.0 / canonical : canonical; }

// Fill the view from the days we have
static void derive() {
  strcpy(v.top, cfg.swap ? cfg.mine : theirs());
  strcpy(v.bottom, cfg.swap ? theirs() : cfg.mine);
  strcpy(v.watched, theirs());
  v.pairIdx = cur;
  v.pairCount = cfg.watchN;
  v.redUp = cfg.redUp;
  v.range = cfg.range;
  v.have = histN > 0;
  if (!histN) { v.haveChange = false; v.date[0] = 0; for (auto &r : v.ranges) r.ok = false; v.trendN = 0; return; }
  nowRate = shown(hist[histN - 1].rate);
  lastDay = hist[histN - 1].day;
  // small rates: show 100 or 1K of the top currency
  unitMul = 1;
  while (nowRate * unitMul < 0.1 && unitMul < 100000) unitMul *= 10;
  if (unitMul >= 1000) snprintf(v.unit, sizeof v.unit, "%dK", (unitMul / 1000) % 1000);
  else snprintf(v.unit, sizeof v.unit, "%d", unitMul % 100000);
  double r = nowRate * unitMul;
  v.rate = r;
  v.dec = r < 10 ? 4 : r < 100 ? 3 : r < 1000 ? 2 : r < 10000 ? 1 : 0;
  v.haveChange = histN > 1;
  if (v.haveChange) {
    double before = shown(hist[histN - 2].rate) * unitMul;
    v.change = r - before;
    v.changePct = (r - before) / before * 100;
    // the cards show dec decimals: a change smaller than that is no change
    if (fabs(v.change) < 0.5 * pow(10, -v.dec)) v.change = 0;
  }
  int y, m, d;
  Rates::dateOf(lastDay, y, m, d);
  snprintf(v.date, sizeof v.date, "%d %s", d, MONTHS[m - 1]);
  for (int k = 0; k < 4; k++) {
    UiRange &R = v.ranges[k];
    float lo = 1e30f, hi = -1e30f;
    int n = 0, below = 0;
    for (int i = histN - 1; i >= 0 && hist[i].day > lastDay - RANGE_DAYS[k]; i--) {
      float x = shown(hist[i].rate) * unitMul;
      if (x < lo) lo = x;
      if (x > hi) hi = x;
      if (i < histN - 1) { n++; if (x < r) below++; }
    }
    R.ok = n > 0;
    R.lo = lo;
    R.hi = hi;
    R.pct = n ? (int)lround(below * 100.0 / n) : 0;
  }
  // the line for TREND
  int n = 0;
  int from = histN;
  while (from > 0 && hist[from - 1].day > lastDay - RANGE_DAYS[cfg.range]) from--;
  for (int i = from; i < histN; i++) trendBuf[n++] = shown(hist[i].rate) * unitMul;
  v.trend = trendBuf;
  v.trendN = n;
}

// A new top or bottom of these days: the longest range it beats (0 none). high: a top.
static int recordYears(const Rates::Day *d, int n, bool &high) {
  if (n < 30) return 0;
  static const int YEARS[] = {10, 5, 3, 1};
  double now = shown(d[n - 1].rate);
  uint16_t last = d[n - 1].day;
  for (int j = 0; j < 4; j++) {
    int k = 3 - j;
    double hi = -1e30, lo = 1e30;
    int c = 0;
    for (int i = n - 2; i >= 0 && d[i].day > last - RANGE_DAYS[k]; i--) {
      double x = shown(d[i].rate);
      if (x > hi) hi = x;
      if (x < lo) lo = x;
      c++;
    }
    // only if we really have that much history
    if (c < 200 * YEARS[j]) continue;
    if (now > hi) { high = true; return YEARS[j]; }
    if (now < lo) { high = false; return YEARS[j]; }
  }
  return 0;
}

// ── Modes ───────────────────────────────────────────────────────────────────
static Mode mode = M_BOOT;
enum Page { P_RATE, P_TREND, P_CONVERT };
static int page = P_RATE;
static uint32_t modeAt = 0, lastInput = 0;
static Preferences prefs;

static void setMode(Mode m, uint32_t now) { mode = m; modeAt = now; }

// ── Wi-Fi only while it is needed ───────────────────────────────────────────
static bool wifiOn = false, ntpStarted = false;
static bool simOffline = false;            // serial "off": as if there were no Wi-Fi
static bool isOnline() { return settings.online() && !simOffline; }
static bool wifiSaved() { return settings.wifiName()[0] != 0; }

static void wifiUp() {
  if (wifiOn) return;
  settings.begin(0);                       // start joining, don't wait
  if (settings.setupOpen() && wifiSaved()) settings.closeSetup();
  wifiOn = true;
  ntpStarted = false;
}
static void wifiDown() {
  if (!wifiOn) return;
  settings.end();
  wifiOn = false;
}

// ── Updates: on start, then once the ECB has published the next day ─────────
static bool updating = false, updateFailed = false;
static uint32_t updateAt = 0, nextUpdate = 0;
static uint32_t phoneUntil = 0;            // the phone screen closes itself (0: it stays)
#define JOIN_MS 25000
#define RATES_MS 30000

static bool clockValid() { return time(nullptr) > 1700000000; }

// The ECB day we should have by now (UTC; the rates come about 16:00 CET)
static uint16_t expectedDay() {
  time_t t = time(nullptr);
  struct tm tm;
  gmtime_r(&t, &tm);
  uint16_t d = Rates::dayOf(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  if (tm.tm_hour * 60 + tm.tm_min < 15 * 60 + 30) d--;        // not out yet today
  while (Rates::weekday(d) == 0 || Rates::weekday(d) == 6) d--;
  return d;
}
// ms until the next working day's rates should be out (15:40 UTC)
static uint32_t msToNextRates() {
  time_t t = time(nullptr);
  struct tm tm;
  gmtime_r(&t, &tm);
  long secs = (15 * 3600 + 40 * 60) - (tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec);
  uint16_t d = Rates::dayOf(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  if (secs <= 0) { secs += 86400; d++; }
  while (Rates::weekday(d) == 0 || Rates::weekday(d) == 6) { secs += 86400; d++; }
  return (uint32_t)secs * 1000UL + (esp_random() % 600) * 1000UL;   // and up to 10 min, not all at once
}

static void startUpdate(uint32_t now) {
  if (updating) return;
  if (!simOffline) {                          // serial "off": no Wi-Fi, so the join times out
    wifiUp();
    Rates::update(cur);                       // the one on the screen first
  }
  updating = true;
  updateAt = now;
  v.syncing = true;
}
static bool keepWifi() { return mode == M_PHONE || mode == M_SETUP || mode == M_BOOT; }


// Called every loop while updating: done, failed or still going
static void updateLoop(uint32_t now) {
  if (!updating) return;
  if (isOnline() && !ntpStarted) { configTime(0, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
  bool joinTimeout = !isOnline() && now - updateAt > JOIN_MS;
  bool rateTimeout = now - updateAt > JOIN_MS + RATES_MS * (uint32_t)cfg.watchN;
  bool done = !Rates::busy() && Rates::lastAttemptMs() && (int32_t)(Rates::lastAttemptMs() - updateAt) >= 0;
  if (!done && !joinTimeout && !rateTimeout) return;
  // fetched, but the clock is not set yet: keep the Wi-Fi up to 5 s more for the time
  static uint32_t doneAt = 0;
  if (done && !clockValid() && !rateTimeout) {
    if (!doneAt) doneAt = now;
    if (now - doneAt < 5000) return;
  }
  doneAt = 0;
  if (done && Rates::lastResult() > 0) {
    updateFailed = false;
    nextUpdate = now + (clockValid() ? (lastDay >= expectedDay() ? msToNextRates() : 3600000UL) : 4 * 3600000UL);
  } else {
    updateFailed = true;
    nextUpdate = now + 30 * 60000UL;          // try again in half an hour
    Serial.printf("update failed: %s\n", joinTimeout ? "no Wi-Fi" : Rates::lastError());
  }
  updating = false;
  v.syncing = false;
  if (!keepWifi()) wifiDown();
}

// ── Every pair: its last day and rate, alerts and records ──────────────────
struct PairInfo { uint32_t ver = 0; int count = 0; uint16_t lastDay = 0; float last = 0; };
static PairInfo info[MAX_WATCH];
static bool ack[MAX_WATCH];                // pressed away; again once the rate went back
static uint32_t lastSwitch = 0, curSaveAt = 0;

static String prefKey(char kind, const char *code) { return String(kind) + code; }

// What each currency keeps: its period ("p"), CONVERT amount ("m") and way round ("r")
static double amount = 1000;
static bool convRev = false;               // false: AUD -> CNY (theirs to mine); true: CNY -> AUD
static uint32_t rangeSaveAt = 0, amountSaveAt = 0;
static void savePair() {                    // the wheel's changes, a moment later
  if (rangeSaveAt) { rangeSaveAt = 0; prefs.putUChar(prefKey('p', theirs()).c_str(), cfg.range); }
  if (amountSaveAt) {
    amountSaveAt = 0;
    prefs.putDouble(prefKey('m', theirs()).c_str(), amount);
    prefs.putBool(prefKey('r', theirs()).c_str(), convRev);
  }
}

// Show pair i
static void selectPair(int i, uint32_t now) {
  if (i < 0 || i >= cfg.watchN) i = 0;
  savePair();                               // what the last one changed is its own
  cur = i;
  cfg.range = constrain((int)prefs.getUChar(prefKey('p', theirs()).c_str(), 0), 0, 3);
  amount = prefs.getDouble(prefKey('m', theirs()).c_str(), 1000);
  convRev = prefs.getBool(prefKey('r', theirs()).c_str(), false);
  histN = Rates::copy(cur, hist, RATES_MAX, &histVer);
  derive();
  lastSwitch = now;
}

// The pairs changed (start, or the phone page): load them, keep the one on the screen
static uint32_t celebPending = 0;
static int celebYearsOf[MAX_WATCH];
static bool celebHighOf[MAX_WATCH];
static void configurePairs(const char *keep, uint32_t now) {
  Rates::configure(cfg.mine, cfg.watch, cfg.watchN);
  int c = 0;
  for (int i = 0; i < cfg.watchN; i++) {
    info[i] = PairInfo();
    ack[i] = prefs.getBool(prefKey('a', cfg.watch[i]).c_str(), false);
    if (!strcmp(cfg.watch[i], keep)) c = i;
  }
  celebPending = 0;
  selectPair(c, now);
}

// ── Alert ───────────────────────────────────────────────────────────────────
static uint32_t alertBeepAt = 0;
static int alertPair = 0;
static bool alertTest = false;             // rung from the serial port: no rate behind it

static bool beyond(int i) {
  const Alert &A = alerts[codeIndex(cfg.watch[i])];
  if (!A.on || !info[i].count) return false;
  double r = shown(info[i].last);
  return A.below ? r <= A.rate : r >= A.rate;
}
static void checkAlert(uint32_t now) {
  if (mode == M_ALERT) {                     // ringing: stop by itself if the rate went back
    if (!alertTest && (alertPair >= cfg.watchN || !beyond(alertPair))) { JogDeck.speaker.stop(); setMode(M_HOME, now); }
    return;
  }
  if (mode == M_BOOT || mode == M_SETUP || mode == M_CELEB || celebPending) return;   // records first
  for (int i = 0; i < cfg.watchN; i++) {
    if (!alerts[codeIndex(cfg.watch[i])].on || !info[i].count) continue;
    if (!beyond(i)) {
      if (ack[i]) { ack[i] = false; prefs.putBool(prefKey('a', cfg.watch[i]).c_str(), false); }
      continue;
    }
    if (ack[i]) continue;
    alertPair = i;
    alertTest = false;
    selectPair(i, now);
    page = P_RATE;
    setMode(M_ALERT, now);
    alertBeepAt = now;
    return;
  }
}
static void stopAlert(uint32_t now) {
  if (alertPair < cfg.watchN) {
    ack[alertPair] = true;
    prefs.putBool(prefKey('a', cfg.watch[alertPair]).c_str(), true);
  }
  JogDeck.speaker.stop();
  setMode(M_HOME, now);
}

// ── New days: roll the cards, a chord, maybe a record ───────────────────────
static int celebYears = 0;
static bool celebHigh = true;

static void onNewDays(int i, const Rates::Day *d, int n, uint16_t before, uint32_t now) {
  if (!n || d[n - 1].day == before) return;
  uint16_t last = d[n - 1].day;
  if (i == cur && mode == M_HOME && page == P_RATE && before) uiSync(now);   // a new day: the cards roll to it
  // a record? once a day for each currency
  bool high = true;
  int years = recordYears(d, n, high);
  String key = prefKey('c', cfg.watch[i]);
  if (years && prefs.getUShort(key.c_str(), 0) != last) {
    prefs.putUShort(key.c_str(), last);
    celebPending |= 1u << i;
    celebYearsOf[i] = years;
    celebHighOf[i] = high;
  }
}

// What the rates task has new, for every pair
static void takeRates(uint32_t now) {
  if (!scratch) scratch = (Rates::Day *)heap_caps_malloc(RATES_MAX * sizeof(Rates::Day), MALLOC_CAP_SPIRAM);
  for (int i = 0; i < cfg.watchN; i++) {
    if (Rates::version(i) == info[i].ver) continue;
    uint16_t before = info[i].count ? info[i].lastDay : 0;
    const Rates::Day *d;
    int n;
    uint32_t ver;
    if (i == cur) {
      n = histN = Rates::copy(i, hist, RATES_MAX, &ver);
      histVer = ver;
      derive();
      d = hist;
    } else if (scratch) {
      n = Rates::copy(i, scratch, RATES_MAX, &ver);
      d = scratch;
    } else continue;                         // no room: only the one on the screen
    info[i].ver = ver;
    info[i].count = n;
    if (n) { info[i].lastDay = d[n - 1].day; info[i].last = d[n - 1].rate; }
    onNewDays(i, d, n, before, now);
  }
}

// A record waiting: show it (one after another, each its own currency)
static void nextCelebration(uint32_t now) {
  if (!celebPending || mode != M_HOME) return;
  int i = 0;
  while (!(celebPending & (1u << i))) i++;
  celebPending &= ~(1u << i);
  if (i >= cfg.watchN) return;
  selectPair(i, now);
  page = P_RATE;
  celebYears = celebYearsOf[i];
  celebHigh = celebHighOf[i];
  setMode(M_CELEB, now);
  play(celebHigh ? S_HIGH : S_LOW);
}

// ── The convert ladder: 1, 5, 10, 20, 50 ... 10K, then 10K steps, then 100K ─
static double ladder[64];
static int ladderN = 0;

static void makeLadder() {
  static const int FIRST[] = {1, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000};
  for (int x : FIRST) ladder[ladderN++] = x;
  for (int x = 20000; x <= 100000; x += 10000) ladder[ladderN++] = x;
  for (int x = 200000; x <= 900000; x += 100000) ladder[ladderN++] = x;
}
static void shortNum(char *out, size_t n, double x) {
  if (x >= 1000 && fmod(x, 1000) == 0) snprintf(out, n, "%.0fK", x / 1000);
  else if (x == floor(x)) snprintf(out, n, "%.0f", x);
  else snprintf(out, n, "%.2f", x);
}
static void stepAmount(int dir, int jumps) {
  for (int j = 0; j < jumps; j++) {
    double next = amount;
    if (dir > 0) { for (int i = 0; i < ladderN; i++) if (ladder[i] > amount + 1e-6) { next = ladder[i]; break; } }
    else { for (int i = ladderN - 1; i >= 0; i--) if (ladder[i] < amount - 1e-6) { next = ladder[i]; break; } }
    amount = next;
  }
}
static void convertView() {
  double r = histN ? hist[histN - 1].rate : 0;      // 1 theirs = r mine
  v.amount = amount;
  v.result = convRev ? (r > 0 ? amount / r : 0) : amount * r;
  strcpy(v.convFrom, convRev ? cfg.mine : theirs());
  strcpy(v.convTo, convRev ? theirs() : cfg.mine);
  // the step of the ladder here (a typed amount between two: the step of that gap)
  int k = 0;
  while (k < ladderN && ladder[k] <= amount + 1e-6) k++;
  double step = k == 0 ? ladder[0] : k >= ladderN ? ladder[ladderN - 1] - ladder[ladderN - 2] : ladder[k] - ladder[k - 1];
  shortNum(v.step, sizeof v.step, step);
}

// ── Menu ────────────────────────────────────────────────────────────────────
enum Item { I_SWAP, I_ALERT, I_SOUND, I_BRIGHT, I_COLOR, I_UPDATE, I_PHONE, I_APPS, I_COUNT };
static const char *const ITEMS[] = {"SWAP", "ALERT", "SOUND", "BRIGHTNESS", "UP COLOR", "UPDATE NOW", "PHONE SETTINGS", "APPS"};
static_assert(sizeof ITEMS / sizeof ITEMS[0] == I_COUNT, "one label for each menu item");
static char valueText[I_COUNT][24];
static const char *values[I_COUNT];
static int menuSel = 0;

static void fmtRate(char *out, size_t n, double r) {
  double x = r * unitMul;
  int dec = x < 10 ? 4 : x < 100 ? 3 : x < 1000 ? 2 : x < 10000 ? 1 : 0;
  snprintf(out, n, "%.*f", dec, x);
}
static void menuValues() {
  snprintf(valueText[I_SWAP], 24, "%s → %s", v.top, v.bottom);
  char a[16];
  snprintf(a, sizeof a, amount == floor(amount) ? "%.0f" : "%.2f", amount);
  const Alert &A = curAlert();
  if (A.on) { fmtRate(a, sizeof a, A.rate); snprintf(valueText[I_ALERT], 24, "%s %s %s", theirs(), A.below ? "≤" : "≥", a); }
  else snprintf(valueText[I_ALERT], 24, "%s OFF", theirs());
  snprintf(valueText[I_SOUND], 24, "%s", SOUND_NAMES[cfg.sound]);
  snprintf(valueText[I_BRIGHT], 24, "%d%%", cfg.bright);
  snprintf(valueText[I_COLOR], 24, "%s", cfg.redUp ? "RED UP" : "GREEN UP");
  if (updating) snprintf(valueText[I_UPDATE], 24, "UPDATING");
  else if (updateFailed) snprintf(valueText[I_UPDATE], 24, "OFFLINE · %s", v.date);
  else snprintf(valueText[I_UPDATE], 24, "ECB %s", v.date);
  valueText[I_PHONE][0] = 0;
  if (JogDeckApps.updateAvailable()) snprintf(valueText[I_APPS], 24, "NEW %s", JogDeckApps.latest());
  else valueText[I_APPS][0] = 0;
  for (int i = 0; i < I_COUNT; i++) values[i] = valueText[i];
}

// Options (SOUND, BRIGHTNESS, UP COLOR, ALERT): what they were, to undo on HOLD
static OptKind optKind;
static int optSel = 0, optWas = 0;
static const char *const OPT_SOUND[] = {"OFF", "LOW", "MID", "HIGH"};
static const char *const OPT_BRIGHT[] = {"10%", "25%", "50%", "75%", "100%"};
static const char *const OPT_COLOR[] = {"RED UP", "GREEN UP"};
static const char *const OPT_ALERT[] = {"OFF", "ABOVE", "BELOW"};

static void openOptions(OptKind k, uint32_t now) {
  optKind = k;
  switch (k) {
    case O_SOUND: optSel = cfg.sound; break;
    case O_BRIGHT: optSel = 0; for (int i = 0; i < 5; i++) if (cfg.bright >= BRIGHT_STEPS[i] - 5) optSel = i; break;
    case O_COLOR: optSel = cfg.redUp ? 0 : 1; break;
    case O_ALERT: optSel = curAlert().on ? (curAlert().below ? 2 : 1) : 0; break;
  }
  optWas = optSel;
  setMode(M_OPTIONS, now);
}
static void optionsView() {
  static const char *const *LISTS[] = {OPT_SOUND, OPT_BRIGHT, OPT_COLOR, OPT_ALERT};
  static const int COUNTS[] = {4, 5, 2, 3};
  static const char *TITLES[] = {"SOUND", "BRIGHT", "UP COLOR", "ALERT"};
  static const int ICONS[] = {0, 1, 3, 2};
  v.opts = LISTS[optKind];
  v.optCount = COUNTS[optKind];
  v.optSel = optSel;
  strcpy(v.optTitle, TITLES[optKind]);
  v.optIcon = ICONS[optKind];
}
static void optionPreview() {          // as you move: hear it, see it
  if (optKind == O_SOUND) play(S_TICK, optSel);
  else if (optKind == O_BRIGHT) JogDeck.brightness(BRIGHT_STEPS[optSel]);
  else play(S_TICK);
}

// Edit, digit by digit: EXACT AMOUNT, or the ALERT rate
static EditKind editKind;
static int editDec = 2;
static void openEdit(EditKind k, uint32_t now) {
  editKind = k;
  if (k == E_AMOUNT) {
    char raw[16];
    snprintf(raw, sizeof raw, "%09.2f", amount > 999999.99 ? 999999.99 : amount);   // 001250.00
    snprintf(v.editText, sizeof v.editText, "%.3s,%s", raw, raw + 3);
    strcpy(v.editCode, convRev ? cfg.mine : theirs());
    strcpy(v.editTo, convRev ? theirs() : cfg.mine);
    v.editDir = true;
    strcpy(v.editTitle1, "EXACT");
    strcpy(v.editTitle2, "AMOUNT");
  } else {
    double x = (curAlert().rate > 0 ? curAlert().rate : nowRate) * unitMul;
    editDec = v.dec;
    int ints = 1;
    for (double t = nowRate * unitMul; t >= 10; t /= 10) ints++;
    ints++;                                  // room to grow
    snprintf(v.editText, sizeof v.editText, "%0*.*f", ints + 1 + editDec, editDec, x);
    if (editDec == 0) snprintf(v.editText, sizeof v.editText, "%0*.0f", ints, x);
    strcpy(v.editCode, v.top);
    v.editDir = false;
    strcpy(v.editTitle1, "ALERT");
    strcpy(v.editTitle2, curAlert().below ? "AT OR BELOW" : "AT OR ABOVE");
  }
  // start on the first digit that is not a leading zero
  v.editPos = 0;
  int n = strlen(v.editText);
  for (int i = 0; i < n; i++) {
    char c = v.editText[i];
    if (c >= '1' && c <= '9') { v.editPos = i; break; }
    if (c == '.') { v.editPos = i > 0 ? i - 1 : 0; break; }
  }
  setMode(M_EDIT, now);
}
static double editValue() {
  String s = v.editText;
  s.replace(",", "");
  return s.toDouble();
}

// ── Saving what the wheel changed (on the phone page too) ───────────────────
static void saveAlerts() {
  settings.set("alerts", alertsText());
  ack[cur] = false;
  prefs.putBool(prefKey('a', theirs()).c_str(), false);
}
static void doSwap() {
  cfg.swap = !cfg.swap;
  settings.set("swap", cfg.swap ? 1L : 0L);
  // the alerts keep meaning the same: the other way round
  for (auto &A : alerts)
    if (A.rate > 0) { A.rate = 1.0 / A.rate; A.below = !A.below; }
  settings.set("alerts", alertsText());
  derive();
}
static void alertHelpText() {
  if (!histN) return;
  char a[16];
  snprintf(a, sizeof a, "%.4g", nowRate);
  snprintf(alertHelp, sizeof alertHelp,
           "One for each currency, as JogDeck shows the rate for 1 %s: %s<%s rings at %s %s or less, %s>%s at or above. "
           "Several: AUD<4.30 USD>7.25. Or ALERT in the menu.",
           v.top, theirs(), a, a, v.bottom, theirs(), a);
}

// ── The wheel ───────────────────────────────────────────────────────────────
static uint32_t lastStepAt = 0;
static int stepRun = 0;
static bool drawNow = false;               // draw the next frame straight away

// APPS: the library's own screen, to update RateDesk or install another project.
// It joins Wi-Fi if needed and turns it off again; installing restarts JogDeck.
// Otherwise it comes back here, wheel let go, with the screen to draw again.
static void openApps() {
  JogDeckApps.open();
  uint32_t now = millis();
  lastInput = now;                         // the 30 s menu timeout and the idle look count from now
  lastStepAt = 0;
  stepRun = 0;
  JogDeck.brightness(cfg.bright);
  setMode(M_MENU, now);
  drawNow = true;                          // the Apps screen drew over everything
}

static void wheelHome(JogEvent e, uint32_t now) {
  if (e == JOG_CENTER) { page = (page + 1) % 3; uiEnter(now); play(S_CLICK); return; }   // RATE > TREND > CONVERT
  if (e == JOG_HOLD) {
    play(S_CLICK);
    if (page == P_CONVERT) openEdit(E_AMOUNT, now);         // type the amount
    else { menuSel = 0; setMode(M_MENU, now); }
    return;
  }
  int dir = e == JOG_DOWN ? 1 : -1;
  if (page == P_RATE && cfg.watchN > 1) {   // RATE: the next currency
    selectPair((cur + dir + cfg.watchN) % cfg.watchN, now);
    curSaveAt = now + 5000;
    play(S_TICK);
    return;
  }
  if (page == P_CONVERT) {
    // holding: the steps come faster, then jump 2, then 4 at a time
    stepRun = now - lastStepAt < 250 ? stepRun + 1 : 0;
    lastStepAt = now;
    int jumps = stepRun > 20 ? 4 : stepRun > 8 ? 2 : 1;
    stepAmount(-dir, jumps);                 // UP is more
    amountSaveAt = now + 3000;
    play(S_TICK);
  } else {
    cfg.range = (cfg.range + dir + 4) % 4;
    derive();
    rangeSaveAt = now + 3000;
    play(S_TICK);
  }
}

static void wheelMenu(JogEvent e, uint32_t now) {
  if (e == JOG_UP) { menuSel = (menuSel + I_COUNT - 1) % I_COUNT; play(S_TICK); }
  else if (e == JOG_DOWN) { menuSel = (menuSel + 1) % I_COUNT; play(S_TICK); }
  else if (e == JOG_HOLD) { setMode(M_HOME, now); play(S_CLICK); }
  else if (e == JOG_CENTER) {
    play(S_CLICK);
    switch (menuSel) {
      case I_SWAP: doSwap(); break;
      case I_ALERT: openOptions(O_ALERT, now); break;
      case I_SOUND: openOptions(O_SOUND, now); break;
      case I_BRIGHT: openOptions(O_BRIGHT, now); break;
      case I_COLOR: openOptions(O_COLOR, now); break;
      case I_UPDATE: startUpdate(now); page = P_RATE; setMode(M_HOME, now); break;
      case I_PHONE: wifiUp(); phoneUntil = 0; setMode(M_PHONE, now); break;
      case I_APPS: openApps(); break;
    }
  }
}

static void wheelOptions(JogEvent e, uint32_t now) {
  if (e == JOG_UP || e == JOG_DOWN) {
    int n = optKind == O_SOUND ? 4 : optKind == O_BRIGHT ? 5 : optKind == O_COLOR ? 2 : 3;
    optSel = constrain(optSel + (e == JOG_DOWN ? 1 : -1), 0, n - 1);
    optionPreview();
    return;
  }
  if (e == JOG_HOLD) {                       // back, unchanged
    if (optKind == O_BRIGHT) JogDeck.brightness(cfg.bright);
    setMode(M_MENU, now);
    return;
  }
  // press: keep it
  switch (optKind) {
    case O_SOUND: cfg.sound = optSel; settings.set("sound", (long)optSel); break;
    case O_BRIGHT: cfg.bright = BRIGHT_STEPS[optSel]; settings.set("bright", (long)cfg.bright); JogDeck.brightness(cfg.bright); break;
    case O_COLOR: cfg.redUp = optSel == 0; settings.set("upcolor", cfg.redUp ? 0L : 1L); derive(); break;
    case O_ALERT:
      if (optSel == 0) { curAlert().on = false; saveAlerts(); break; }
      curAlert().below = optSel == 2;
      openEdit(E_ALERT, now);                // then the rate itself
      play(S_CLICK);
      return;
  }
  play(S_CLICK);
  setMode(M_MENU, now);
}

static void wheelEdit(JogEvent e, uint32_t now) {
  int n = strlen(v.editText);
  auto isDigit = [](char c) { return c >= '0' && c <= '9'; };
  if (e == JOG_CENTER) {                     // the next place: (the way round,) then each digit
    if (v.editPos < 0) { v.editPos = 0; while (!isDigit(v.editText[v.editPos])) v.editPos++; }
    else {
      int p = v.editPos;
      do p++; while (p < n && !isDigit(v.editText[p]));
      if (p >= n) { p = 0; while (!isDigit(v.editText[p])) p++; if (v.editDir) p = -1; }
      v.editPos = p;
    }
    play(S_TICK);
  } else if ((e == JOG_UP || e == JOG_DOWN) && v.editPos < 0) {   // the way round
    convRev = !convRev;
    strcpy(v.editCode, convRev ? cfg.mine : theirs());
    strcpy(v.editTo, convRev ? theirs() : cfg.mine);
    play(S_TICK);
  } else if (e == JOG_UP || e == JOG_DOWN) {
    char &c = v.editText[v.editPos];
    c = '0' + ((c - '0') + (e == JOG_UP ? 1 : 9)) % 10;
    play(S_TICK);
  } else if (e == JOG_HOLD) {                // done
    double x = editValue();
    play(S_CLICK);
    if (editKind == E_AMOUNT) {
      if (x > 0) amount = x;
      amountSaveAt = now;                    // keep it (and the way round) for this currency
      savePair();
      page = P_CONVERT;
      setMode(M_HOME, now);
    } else {
      if (x > 0) { curAlert().rate = x / unitMul; curAlert().on = true; }
      saveAlerts();
      page = P_RATE;
      setMode(M_HOME, now);
    }
  }
}

// ── Starting up: WI-FI, then RATES, then HOME ───────────────────────────────
static int bootStep = 0;
static uint32_t stepAt = 0, homeAt = 0;
static bool bootSynced = false;

static void goHome(uint32_t now) {
  setMode(M_HOME, now);
  page = P_RATE;
  uiEnter(now);
  if (!updating) wifiDown();
  // a new network: show where the settings page is, for 10 seconds
  if (isOnline() && prefs.getString("net", "") != settings.wifiName()) {
    prefs.putString("net", settings.wifiName());
    wifiUp();
    phoneUntil = now + 10000;
    setMode(M_PHONE, now);
  }
  // records wait in nextCelebration()
}

static void bootLoop(JogEvent e, uint32_t now) {
  v.bootDetail[0] = v.bootKeys[0] = v.bootStatus[0] = 0;
  v.bootFailed = false;
  bool cache = histN > 0;
  uint32_t t = now - stepAt;
  if (bootStep == 0) {
    if (settings.setupOpen() && !wifiSaved()) { setMode(M_SETUP, now); return; }
    if (isOnline()) { bootStep = 1; stepAt = now; startUpdate(now); return; }
    v.bootProgress = 0.33f * (t < JOIN_MS ? (float)t / JOIN_MS : 1);
    if (t > JOIN_MS) {
      v.bootFailed = true;
      bool seen = WiFi.status() != WL_NO_SSID_AVAIL;
      snprintf(v.bootDetail, sizeof v.bootDetail, seen ? "Can't join %.16s" : "Can't find %.16s", settings.wifiName());
      snprintf(v.bootKeys, sizeof v.bootKeys, "PRESS retry  HOLD new Wi-Fi%s", cache ? "  DOWN offline" : "");
    }
    if (e == JOG_HOLD) { settings.openSetup(); setMode(M_SETUP, now); return; }
    if (e == JOG_CENTER && t > JOIN_MS) { stepAt = now; settings.closeSetup(); }
    if (cache && ((e == JOG_DOWN && t > 3000) || (t > JOIN_MS + 20000 && now - lastInput > 20000))) {
      updateFailed = true;
      updating = false;
      v.syncing = false;
      nextUpdate = now + 30 * 60000UL;
      goHome(now);
    }
    return;
  }
  // step 1: the rates
  bool gotRates = !updating && !updateFailed;
  v.have = gotRates && histN > 0;
  if (bootStep == 1) {
    v.bootProgress = 0.33f + 0.52f * (t < RATES_MS ? (float)t / RATES_MS : 1);
    if (updating && cfg.watchN > 1) snprintf(v.bootStatus, sizeof v.bootStatus, "%d/%d", Rates::fetchedPairs(), cfg.watchN);
    if (gotRates && histN) {
      if (!bootSynced) { bootSynced = true; uiSync(now); }
      strcpy(v.bootStatus, v.date);
      if (uiSyncLocked(now)) { play(S_CHORD); bootStep = 2; homeAt = now + 700; v.bootProgress = 1; }
    } else if (!updating && (updateFailed || !histN)) {
      v.bootFailed = true;
      snprintf(v.bootDetail, sizeof v.bootDetail, "%s", Rates::lastResult() < 0 ? Rates::lastError() : "no Wi-Fi");
      snprintf(v.bootKeys, sizeof v.bootKeys, "PRESS retry%s", cache ? "  DOWN offline" : "");
      if (e == JOG_CENTER) { stepAt = now; updateFailed = false; startUpdate(now); }
      if (cache && (e == JOG_DOWN || (now - lastInput > 20000 && t > 20000))) goHome(now);
    }
    return;
  }
  v.bootProgress = 1;
  strcpy(v.bootStatus, v.date);
  if ((int32_t)(now - homeAt) >= 0) goHome(now);
}

// ── The light on the back ───────────────────────────────────────────────────
static void backLight(uint32_t now) {
  static uint32_t want = 0xFFFFFFFF, at = 0;
  if (now - at < 40) return;
  at = now;
  uint8_t r = 0, g = 0, b = 0;
  if (mode == M_ALERT) {                          // amber, breathing slowly
    float k = 0.06f + 0.5f * (0.5f - 0.5f * cosf((now - modeAt) / 2400.0f * 2 * PI));
    r = 245 * k; g = 166 * k * 0.6f; b = 35 * k * 0.3f;
  } else if (cfg.glow && v.haveChange && v.change != 0 && mode != M_BOOT && mode != M_SETUP) {
    bool upDay = v.change > 0;
    bool red = upDay == cfg.redUp;
    if (red) { r = 38; g = 9; b = 8; } else { r = 5; g = 32; b = 12; }    // about 15 %
  }
  uint32_t c = (r << 16) | (g << 8) | b;
  if (c != want) { want = c; JogDeck.rgb(r, g, b); }
}

// ── Serial debug ────────────────────────────────────────────────────────────
// u d c h       wheel up / down / press / hold;  U D C  hold or let go
// shot          the screen as RLE: "SHOT 284 76 <bytes>\n" + [count, lo, hi]... + "\nEND"
// s             status;  off / on  pretend the Wi-Fi is gone / back
// update        fetch now;  fake <rate>  a made-up next day at this rate
// alert         ring the alert now;  high / low  the record moment;  nocel  forget the records shown
// set <key> <value>   change a setting as the page would
static JogEvent simQueue[8];
static uint8_t simCount = 0;
static int simHeld = 0;
static uint32_t simNext = 0, simPressAt = 0;
static bool simHoldFired = false;
static void simPush(JogEvent e) { if (simCount < 8) simQueue[simCount++] = e; }

static JogEvent readWheel(uint32_t now) {
  if ((simHeld == 1 || simHeld == -1) && (int32_t)(now - simNext) >= 0) { simPush(simHeld == 1 ? JOG_UP : JOG_DOWN); simNext = now + 120; }
  if (simHeld == 2 && !simHoldFired && now - simPressAt >= 600) { simHoldFired = true; simPush(JOG_HOLD); }
  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE && simCount) { e = simQueue[0]; memmove(simQueue, simQueue + 1, --simCount * sizeof(JogEvent)); }
  return e;
}

static void sendShot() {
  uint32_t bytes = 0;
  for (int i = 0; i < UI_W * UI_H;) { int n = 1; while (i + n < UI_W * UI_H && n < 255 && fb[i + n] == fb[i]) n++; bytes += 3; i += n; }
  Serial.printf("SHOT %d %d %lu\n", UI_W, UI_H, (unsigned long)bytes);
  uint8_t out[192];
  int k = 0;
  for (int i = 0; i < UI_W * UI_H;) {
    int n = 1;
    while (i + n < UI_W * UI_H && n < 255 && fb[i + n] == fb[i]) n++;
    out[k++] = n; out[k++] = fb[i] & 255; out[k++] = fb[i] >> 8;
    if (k >= 189) { Serial.write(out, k); k = 0; }
    i += n;
  }
  if (k) Serial.write(out, k);
  Serial.println("\nEND");
}

static void applySettings(uint32_t now);
static void serialDebug(uint32_t now) {
  static char line[96];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < sizeof line - 1) line[len++] = ch; continue; }
    if (!len) continue;
    line[len] = 0;
    len = 0;
    const char *arg = strchr(line, ' ');
    if (!strcmp(line, "u")) simPush(JOG_UP);
    else if (!strcmp(line, "d")) simPush(JOG_DOWN);
    else if (!strcmp(line, "c")) simPush(JOG_CENTER);
    else if (!strcmp(line, "h")) simPush(JOG_HOLD);
    else if (!strcmp(line, "U")) { simHeld = simHeld == 1 ? 0 : 1; simNext = now; }
    else if (!strcmp(line, "D")) { simHeld = simHeld == -1 ? 0 : -1; simNext = now; }
    else if (!strcmp(line, "C")) {
      if (simHeld == 2) { simHeld = 0; if (!simHoldFired) simPush(JOG_CENTER); }
      else { simHeld = 2; simPressAt = now; simHoldFired = false; }
    }
    else if (!strcmp(line, "shot")) sendShot();
    else if (!strcmp(line, "s")) {
      Serial.printf("mode %d page %d  %s/%s (%d of %d) swap %d  days %d last %s rate %.5f  range %d  rotate %d\n", mode, page,
                    theirs(), cfg.mine, cur + 1, cfg.watchN, cfg.swap, histN, v.date, nowRate, cfg.range, cfg.rotate);
      for (int i = 0; i < cfg.watchN; i++) {
        const Alert &A = alerts[codeIndex(cfg.watch[i])];
        Serial.printf("  %s days %d rate %.5f  alert %s%s%.6g ack %d\n", cfg.watch[i], info[i].count, shown(info[i].last),
                      A.on ? "" : "off ", A.below ? "<" : ">", A.rate, ack[i]);
      }
      Serial.printf("wifi %s%s  updating %d failed %d  next in %ld s  clock %d  heap %lu psram %lu\n", wifiOn ? "on " : "off",
                    settings.online() ? " online" : "", updating, updateFailed, (long)((int32_t)(nextUpdate - now) / 1000),
                    clockValid(), (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
    }
    else if (!strcmp(line, "off")) simOffline = true;
    else if (!strcmp(line, "on")) simOffline = false;
    else if (!strcmp(line, "update")) startUpdate(now);
    else if (!strncmp(line, "fake", 4) && arg) { float r = atof(arg + 1); Rates::fakeDay(cur, cfg.swap ? 1 / r : r); }
    else if (!strcmp(line, "alert")) { alertPair = cur; alertTest = true; setMode(M_ALERT, now); alertBeepAt = now; }
    else if (!strcmp(line, "nocel")) { for (int i = 0; i < cfg.watchN; i++) prefs.remove(prefKey('c', cfg.watch[i]).c_str()); }
    else if (!strcmp(line, "high") || !strcmp(line, "low")) {
      celebHigh = line[0] == 'h'; celebYears = 1; setMode(M_CELEB, now); play(celebHigh ? S_HIGH : S_LOW);
    }
    else if (!strncmp(line, "set ", 4)) {
      const char *k = line + 4, *val = strchr(k, ' ');
      if (val) { String key(k, val - k); settings.set(key.c_str(), String(val + 1)); applySettings(now); }
    }
    else Serial.printf("? %s\n", line);
  }
}

// ── Setup and loop ──────────────────────────────────────────────────────────
static void applySettings(uint32_t now) {
  char keep[4], m[4];
  strcpy(keep, theirs());
  strcpy(m, cfg.mine);
  char was[MAX_WATCH][4];
  int wasN = cfg.watchN;
  memcpy(was, cfg.watch, sizeof was);
  static Alert before[CODE_COUNT];
  memcpy(before, alerts, sizeof before);
  readSettings();
  JogDeck.brightness(cfg.bright);
  bool changed = strcmp(m, cfg.mine) || wasN != cfg.watchN || memcmp(was, cfg.watch, sizeof was);
  if (changed) {
    configurePairs(keep, now);
    if (mode != M_BOOT && mode != M_SETUP) startUpdate(now);
  }
  derive();
  // an alert that changed may ring again (the others stay pressed away)
  for (int i = 0; i < cfg.watchN; i++) {
    int k = codeIndex(cfg.watch[i]);
    const Alert &a = alerts[k], &b = before[k];
    if (a.on == b.on && a.below == b.below && a.rate == b.rate) continue;
    ack[i] = false;
    prefs.putBool(prefKey('a', cfg.watch[i]).c_str(), false);
  }
}

void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("RateDesk needs the screen buffer (PSRAM: OPI PSRAM).");
    while (true) delay(1000);
  }
  makeSounds();
  makeLadder();
  declareSettings();
  settings.load();
  settings.files();                        // starts LittleFS: the rates are kept there
  readSettings();
  JogDeck.brightness(cfg.bright);
  prefs.begin("ratedesk", false);
  Rates::begin();
  uint32_t now = millis();
  configurePairs(prefs.getString("cur", "").c_str(), now);
  bool heldIn = JogDeck.held(JOG_CENTER);
  wifiUp();                                // join, don't wait: the start screen shows it
  if (heldIn || !wifiSaved()) { if (!settings.setupOpen()) settings.openSetup(); setMode(M_SETUP, now); }
  else setMode(M_BOOT, now);
  stepAt = now;
  Serial.println("RateDesk ready. Debug: u d c h, U D C, shot, s, off, on, update, fake <rate>, alert, high, low, nocel, set <key> <value>");
}

void loop() {
  uint32_t now = millis();
  serialDebug(now);
  settings.loop();
  if (settings.changed()) applySettings(now);
  JogEvent e = readWheel(now);
  if (e != JOG_NONE) lastInput = now;

  takeRates(now);
  updateLoop(now);
  if (!updating && nextUpdate && (int32_t)(now - nextUpdate) >= 0 && (mode == M_HOME || mode == M_MENU)) {
    nextUpdate = 0;
    startUpdate(now);
  }
  if ((rangeSaveAt && (int32_t)(now - rangeSaveAt) >= 0) || (amountSaveAt && (int32_t)(now - amountSaveAt) >= 0)) savePair();
  if (curSaveAt && (int32_t)(now - curSaveAt) >= 0) { curSaveAt = 0; prefs.putString("cur", theirs()); }
  // auto rotate: the next currency while nobody touches the wheel
  uint32_t every = cfg.rotate * 1000UL;
  if (every && cfg.watchN > 1 && mode == M_HOME && page == P_RATE && now - lastInput >= every && now - lastSwitch >= every)
    selectPair((cur + 1) % cfg.watchN, now);
  nextCelebration(now);
  alertHelpText();
  checkAlert(now);

  switch (mode) {
    case M_BOOT: bootLoop(e, now); break;
    case M_SETUP:
      if (isOnline() && wifiSaved()) {        // a phone gave it a Wi-Fi: on with the start
        settings.closeSetup();
        bootStep = 1; stepAt = now; startUpdate(now);
        setMode(M_BOOT, now);
      } else if (e == JOG_CENTER && wifiSaved()) {    // back to joining the saved one
        settings.closeSetup();
        bootStep = 0; stepAt = now;
        setMode(M_BOOT, now);
      }
      break;
    case M_HOME:
      if (e != JOG_NONE) wheelHome(e, now);
      if (uiSyncLocked(now)) play(S_CHORD);       // a new day's rate has rolled in
      break;
    case M_MENU:
      if (e != JOG_NONE) wheelMenu(e, now);
      else if (now - lastInput > 30000) setMode(M_HOME, now);
      break;
    case M_OPTIONS: if (e != JOG_NONE) wheelOptions(e, now); break;
    case M_EDIT: if (e != JOG_NONE) wheelEdit(e, now); break;
    case M_PHONE: {
      bool timeUp = phoneUntil ? (int32_t)(now - phoneUntil) >= 0 : now - modeAt > 180000;
      if (e != JOG_NONE || timeUp) {
        if (e == JOG_HOLD && !phoneUntil && !isOnline()) { settings.openSetup(); setMode(M_SETUP, now); break; }
        phoneUntil = 0;
        setMode(M_HOME, now);
        if (!updating) wifiDown();
        if (e != JOG_NONE) play(S_CLICK);
      }
      break;
    }
    case M_CELEB:
      if (e != JOG_NONE || now - modeAt > 2500) { celebYears = 0; setMode(M_HOME, now); uiEnter(now); }
      break;
    case M_ALERT:
      if (e != JOG_NONE) stopAlert(now);
      else if ((int32_t)(now - alertBeepAt) >= 0) {
        alertBeepAt = now + 2000;
        play(S_ALERT, cfg.sound);
      }
      JogDeck.stayAwake();
      break;
  }
  backLight(now);

  // ── what the screen shows ──
  v.offline = updateFailed && !updating;
  v.idle = now - lastInput > 60000;
  v.range = cfg.range;
  v.celebHigh = celebHigh;
  v.celebYears = celebYears ? celebYears : 1;
  switch (mode) {
    case M_BOOT: v.screen = UI_BOOT; v.bootStep = bootStep; break;
    case M_SETUP: {
      v.screen = UI_SETUP;
      strcpy(v.title, "JOIN WI-FI");
      String ap = settings.apName();
      ap.toUpperCase();
      snprintf(v.sub, sizeof v.sub, "%s  ·  SCAN OR OPEN", ap.c_str());
      String a = settings.address();
      a.replace("http://", "");
      snprintf(v.addr, sizeof v.addr, "%s", a.c_str());
      snprintf(v.hint, sizeof v.hint, "%s", wifiSaved() ? "PRESS = BACK" : "");
      break;
    }
    case M_PHONE: {
      v.screen = UI_PHONE;
      strcpy(v.title, "PHONE SETTINGS");
      if (isOnline()) {
        snprintf(v.sub, sizeof v.sub, "SCAN OR OPEN IN A BROWSER");
        String a = settings.address();
        a.replace("http://", "");
        snprintf(v.addr, sizeof v.addr, "%s", a.c_str());
      } else {
        String w = settings.wifiName();
        w.toUpperCase();
        snprintf(v.sub, sizeof v.sub, "JOINING %.24s …", w.c_str());
        snprintf(v.addr, sizeof v.addr, "%s", now - modeAt > JOIN_MS ? "NO WI-FI" : "");
      }
      snprintf(v.hint, sizeof v.hint, "%s", !isOnline() && now - modeAt > JOIN_MS ? "HOLD = NEW WI-FI" : "HOLD = BACK");
      break;
    }
    case M_HOME:
      v.screen = page == P_RATE ? UI_RATE : page == P_TREND ? UI_TREND : UI_CONVERT;
      if (page == P_CONVERT) convertView();
      break;
    case M_MENU:
      v.screen = UI_MENU;
      menuValues();
      v.items = ITEMS;
      v.values = values;
      v.itemCount = I_COUNT;
      v.sel = menuSel;
      break;
    case M_OPTIONS: v.screen = UI_OPTIONS; optionsView(); break;
    case M_EDIT: v.screen = UI_EDIT; break;
    case M_CELEB: v.screen = UI_CELEBRATE; break;
    case M_ALERT: {
      v.screen = UI_ALERT;
      char a[12];
      const Alert &A = curAlert();
      fmtRate(a, sizeof a, A.rate);
      snprintf(v.target, sizeof v.target, "TARGET %s %s", A.below ? "≤" : "≥", a);
      break;
    }
  }
  if (mode != M_BOOT) v.have = histN > 0;

  // ── draw: up to 30 frames a second while something moves, else 4 ──
  static uint32_t lastFrame = 0;
  static bool moving = true;
  uint32_t gap = moving ? 33 : 250;
  if (now - lastFrame < gap && e == JOG_NONE && !drawNow) { delay(1); return; }
  drawNow = false;
  lastFrame = now;
  moving = uiDraw(fb, v, now);
  if (v.screen == UI_SETUP || (v.screen == UI_PHONE && isOnline())) {
    settings.drawQr(1, 1, 74, LB_BLACK, LB_WHITE);
    uiScanLine(fb, now);
    moving = true;
  }
  JogDeck.display.flush();
}
