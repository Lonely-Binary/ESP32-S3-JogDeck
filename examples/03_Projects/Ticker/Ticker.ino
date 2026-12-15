// Ticker - stock and crypto prices scrolling across the screen
/*
  Stock and crypto prices scrolling across JogDeck, like the board outside
  an exchange. It only shows prices: no trading, no advice.

  Three views (settings page or the menu): the ticker scrolling, one symbol
  filling the screen, or each in turn filling the screen.

  The wheel
    press              brightness: then up / down, down to 0 = screen off.
                       When the screen is off, a press lights it again.
    up / down          ticker: stop, and show that symbol in detail
                       one big / take turns: the previous / next symbol
    hold               a menu - SETTINGS PAGE (its address and a code to
                       scan), APPS (update or install over Wi-Fi), VIEW,
                       COLORS, UPDATE NOW, ADD WI-FI, BACK
    in detail          up / down: previous / next, press: back,
                       hold: chart range 1D, 1W, 1M

  Starting up, the screen shows each step (Wi-Fi, then prices): what it is
  doing, and when it does not work, why and what the wheel can do. In a new
  place, ADD WI-FI keeps the watchlist and the other networks (up to 5).
  With no Wi-Fi at all, it shows the last prices it saved, marked OFFLINE.

  Settings: a web page on your phone. With no Wi-Fi saved, JogDeck opens its
  own network and shows a code to scan. After that the page is at
  http://jogdeck.local: Wi-Fi, watchlist (up to 10), view, brightness and a
  night light with its hours, currency, colours, scroll speed, a stock data
  key, the big move threshold and its beep.
  Hold the wheel in while JogDeck starts to set up Wi-Fi again.

  Prices: crypto from Binance's public market data (CoinGecko when Binance
  can't be reached), no key. Stocks from Twelve Data with your own free key;
  without one, stocks show NEED KEY. Stock prices can be delayed, and a
  closed market shows CLOSED with the last price and when it opens again
  (US markets).

  Board: ESP32-S3 DevKitC N16R8 (16 MB flash, 8 MB OPI PSRAM).
  Design: JogDeck Ticker, direction B "Terminal Grid". Font: JetBrains Mono
  (SIL OFL 1.1), made into Assets.h by tools/make_assets.py.

  MIT License - Lonely Binary
*/
#define APP_VERSION "1.4.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <WiFi.h>
#include <Preferences.h>
#include <time.h>
#include "Model.h"
#include "Ui.h"
#include "Market.h"

JogDeckSettings settings("Ticker", APP_VERSION);

static uint16_t *fb;
static Item items[MAX_ITEMS];
static int count = 0;
static MarketStatus status;
static View v;
static uint32_t lastVersion = 0xFFFFFFFF;
static uint32_t lastInput = 0, lastFrame = 0, scrollAt = 0, infoUntil = 0;
static float pxPerSecond = 40;
static bool soundOn = false;
static bool wasBig[MAX_ITEMS];
static bool haveRound = false;   // the first prices have arrived

// Starting up, step by step
#define JOIN_MS   25000          // then say it did not work (it keeps trying)
#define PRICES_MS 20000
#define OFFLINE_AFTER_MS 60000   // failed and nobody about: show the saved prices
static bool startDone = false;
static uint32_t stepAt = 0;
static bool simOffline = false;  // serial "off": as if there were no Wi-Fi
static bool isOnline() { return settings.online() && !simOffline; }

// Brightness
static int dayPct = 80, nightPct = 10, nightFrom = 22 * 60, nightTo = 7 * 60;
static int lightNow = -1;        // what the backlight is set to
static int lastLit = 80;         // the day level before it was turned to 0
static uint32_t wakeUntil = 0;   // a press lit the screen for a while at night
static bool forceNight = false;  // serial "night"

// The view, and taking turns
static uint32_t turnAt = 0, turnMs = 8000;
static uint32_t selSaveAt = 0;   // remember the symbol shown, once the wheel rests

// Time zones for the clock: shown name | POSIX rule
static const char *TZ_NAMES = "UTC|London|Berlin|New York|Chicago|Denver|Los Angeles|Tokyo|Shanghai|Hong Kong|Singapore|Sydney|Auckland";
static const char *TZ_RULES[] = {
  "UTC0", "GMT0BST,M3.5.0/1,M10.5.0", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0",
  "CST6CDT,M3.2.0,M11.1.0", "MST7MDT,M3.2.0,M11.1.0", "PST8PDT,M3.2.0,M11.1.0", "JST-9", "CST-8", "HKT-8",
  "<+08>-8", "AEST-10AEDT,M10.1.0,M4.1.0/3", "NZST-12NZDT,M9.5.0,M4.1.0/3",
};
static char budgetHelp[200] = "Free plan: 800 a day.";   // rewritten when settings change
static const char *CURRENCIES = "USD|EUR|GBP|AUD|CAD|JPY|CNY|HKD|SGD|CHF|NZD|KRW|INR";

static int minutesOf(const String &hhmm) {      // "22:30" -> 1350, else -1
  int h, m;
  if (sscanf(hhmm.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}
static bool isNight() {
  if (forceNight) return true;
  time_t t = time(nullptr);
  if (t < 1700000000 || nightFrom < 0 || nightTo < 0 || nightFrom == nightTo) return false;   // no clock yet
  struct tm tm;
  localtime_r(&t, &tm);
  int m = tm.tm_hour * 60 + tm.tm_min;
  return nightFrom < nightTo ? (m >= nightFrom && m < nightTo) : (m >= nightFrom || m < nightTo);
}

#include "Debug.h"

// ── The prices, kept for a start with no Wi-Fi ──────────────────────────────
struct Saved {
  char    sym[8];
  uint8_t stock, closed;
  double  price, change, pct;
  int64_t asOf, nextOpen;
};
struct SavedSet {
  uint8_t n;
  int64_t when;                  // unix seconds of the prices
  Saved   s[MAX_ITEMS];
};
static int64_t savedWhen = 0;
static uint32_t savedAtMs = 0;

static void savePrices() {
  SavedSet set = {};
  for (int i = 0; i < count && set.n < MAX_ITEMS; i++) {
    const Item &it = items[i];
    if (!it.has) continue;
    Saved &o = set.s[set.n++];
    strlcpy(o.sym, it.sym, sizeof o.sym);
    o.stock = it.stock;
    o.closed = it.closed;
    o.price = it.price;
    o.change = it.change;
    o.pct = it.pct;
    o.asOf = it.asOf;
    o.nextOpen = it.nextOpen;
  }
  if (!set.n) return;
  set.when = status.lastOk;
  Preferences p;
  if (p.begin("ticker-saved", false)) {
    p.putBytes("prices", &set, sizeof set);
    p.end();
  }
  savedWhen = set.when;
  savedAtMs = millis();
  Serial.printf("saved %d prices for a start with no Wi-Fi\n", set.n);
}

// Show the saved prices: true if there were any for this watchlist
static bool useSavedPrices() {
  static SavedSet set;
  Preferences p;
  size_t got = 0;
  if (p.begin("ticker-saved", true)) {
    got = p.getBytes("prices", &set, sizeof set);
    p.end();
  }
  if (got != sizeof set || !set.n) return false;
  static Item list[MAX_ITEMS];
  for (int i = 0; i < set.n && i < MAX_ITEMS; i++) {
    list[i] = Item();
    strlcpy(list[i].sym, set.s[i].sym, sizeof list[i].sym);
    list[i].stock = set.s[i].stock;
    list[i].has = true;
    list[i].closed = set.s[i].closed;
    list[i].price = set.s[i].price;
    list[i].change = set.s[i].change;
    list[i].pct = set.s[i].pct;
    list[i].asOf = set.s[i].asOf;
    list[i].nextOpen = set.s[i].nextOpen;
  }
  Market::seed(list, set.n, set.when);
  return true;
}

static bool haveSaved() {
  Preferences p;
  bool ok = false;
  if (p.begin("ticker-saved", true)) {
    ok = p.getBytesLength("prices") == sizeof(SavedSet);
    p.end();
  }
  return ok;
}
static bool savedExists = false;

// ── Settings ────────────────────────────────────────────────────────────────
static bool knownCoin(const String &s) {
  static const char *coins[] = {"BTC", "ETH", "SOL", "XRP", "DOGE", "ADA", "BNB", "TRX", "AVAX", "DOT", "LTC",
                                "LINK", "TON", "SHIB", "XLM", "BCH", "UNI", "ATOM", "NEAR", "XMR", "SUI", "PEPE"};
  for (const char *c : coins)
    if (s == c) return true;
  return false;
}

static void applySettings() {
  char syms[MAX_ITEMS][8];
  bool stock[MAX_ITEMS];
  int n = 0;
  for (int i = 0; i < settings.lines("symbols") && n < MAX_ITEMS; i++) {
    if (!settings.rowOn("symbols", i)) continue;   // switched off on the page
    String s = settings.line("symbols", i, 0);
    String kind = settings.line("symbols", i, 1);
    s.trim();
    s.toUpperCase();
    kind.trim();
    kind.toLowerCase();
    String clean;
    for (char c : s)
      if (isalnum((unsigned char)c) || c == '.' || c == '-') clean += c;
    if (!clean.length()) continue;
    if (clean.length() > 7) clean = clean.substring(0, 7);
    strlcpy(syms[n], clean.c_str(), sizeof syms[n]);
    if (kind.startsWith("s")) stock[n] = true;
    else if (kind.startsWith("c")) stock[n] = false;
    else stock[n] = !knownCoin(clean);
    n++;
  }
  String cur = settings.get("currency");
  String key = settings.get("apikey");
  key.trim();
  long budget = settings.getInt("budget");
  int stocks = 0;
  for (int i = 0; i < n; i++) stocks += stock[i];
  Market::configure(syms, stock, n, cur.c_str(), key.c_str(), budget);
  v.stockEvery = Market::planMinutes(stocks, budget);
  // what that means, under the budget field on the settings page
  if (!stocks)
    snprintf(budgetHelp, sizeof budgetHelp, "No stocks on the watchlist, so no calls are used.");
  else
    snprintf(budgetHelp, sizeof budgetHelp,
             "Free plan: 800. With %d stock%s: every %d min while the market is open "
             "(about %ld calls a day, a tenth kept for charts). No calls while it is closed.",
             stocks, stocks == 1 ? "" : "s", v.stockEvery, (long)stocks * ((390 + v.stockEvery - 1) / v.stockEvery));
  strlcpy(v.currency, cur.c_str(), sizeof v.currency);
  v.redUp = settings.getInt("colors") == 1;
  static const float speeds[] = {20, 40, 60};
  long sp = settings.getInt("speed");
  pxPerSecond = speeds[sp < 0 || sp > 2 ? 1 : sp];
  v.bigPct = settings.getInt("bigmove");
  soundOn = settings.getBool("beep");
  long tz = settings.getInt("tz");
  if (tz < 0 || tz >= (long)(sizeof TZ_RULES / sizeof *TZ_RULES)) tz = 0;
  setenv("TZ", TZ_RULES[tz], 1);
  tzset();
  v.mode = (ViewMode)constrain(settings.getInt("view"), 0, 2);
  turnMs = constrain(settings.getInt("turn"), 3, 60) * 1000UL;
  dayPct = constrain(settings.getInt("bright"), 0, 100);
  nightPct = constrain(settings.getInt("nightpct"), 0, 100);
  nightFrom = minutesOf(settings.get("nightfrom"));
  nightTo = minutesOf(settings.get("nightto"));
  if (dayPct > 0) lastLit = dayPct;
  memset(wasBig, 0, sizeof wasBig);
  haveRound = false;
  lastVersion = 0xFFFFFFFF;
  if (v.sel >= n) v.sel = 0;
  Serial.printf("settings: %d symbols, %s, %s, speed %.0f px/s, big %.0f%%, key %s\n", n, cur.c_str(),
                v.redUp ? "red up" : "green up", pxPerSecond, v.bigPct, key.length() ? "set" : "none");
}

static void declareSettings() {
  settings.rows("symbols", "Watchlist", "symbol:upper:7|type:choice:Crypto,Stock|on:toggle",
                "BTC | Crypto | 1\nETH | Crypto | 1\nSOL | Crypto | 1", MAX_ITEMS,
                "Shown in this order. Switch one off to hide it and keep it.");
  settings.rowsHint("symbols", "BTC,ETH,SOL,XRP,DOGE,ADA,BNB,LTC,LINK,DOT");
  settings.rowsGuess("symbols", "Crypto=BTC,ETH,SOL,XRP,DOGE,ADA,BNB,TRX,AVAX,DOT,LTC,LINK,TON,SHIB,XLM,BCH,UNI,ATOM,NEAR,XMR,SUI,PEPE;Stock=*");
  settings.choice("view", "Display", "Scroll all|One at a time, big|Take turns, big", 0,
                  "One at a time: up / down on JogDeck picks which. Also in the menu (hold the wheel in).");
  settings.number("turn", "Take turns every (seconds)", 8, 3, 60);
  settings.number("bright", "Brightness (%)", 80, 0, 100,
                  "Or on JogDeck: press the wheel in, then up / down. 0 turns the screen off; a press lights it again.");
  settings.number("nightpct", "Night light (%)", 10, 0, 100,
                  "The brightness at night. 0 = screen off at night; a press lights it for 30 seconds.");
  settings.time("nightfrom", "Night from", "22:00", "The same time in both turns the night light off.");
  settings.time("nightto", "Night until", "07:00");
  settings.choice("currency", "Currency", CURRENCIES, 0,
                  "For crypto. Stocks show in their own market's currency.");
  settings.choice("colors", "Up and down colours", "Green is up, red is down|Red is up, green is down", 0);
  settings.choice("speed", "Scroll speed", "Slow|Normal|Fast", 1);
  settings.secret("apikey", "Stock data key",
                  "Stock prices come from Twelve Data. Get a free key (800 calls a day) at "
                  "https://twelvedata.com/register then paste it here. Crypto needs no key.");
  settings.number("budget", "Stock data calls a day", 800, 50, 100000, budgetHelp);
  settings.number("bigmove", "Big move (%)", 5, 1, 50, "A move at least this big gets its own colours.");
  settings.toggle("beep", "Beep on a big move", false);
  settings.choice("tz", "Time zone", TZ_NAMES, 0, "For the clock");
}

// ── Screen ──────────────────────────────────────────────────────────────────
static void setupLines() {
  const char *m1 = settings.message(1), *m2 = settings.message(2);
  if (!strncmp(m1, "Join ", 5)) {         // nobody has joined yet: the design's words
    strlcpy(v.line1, v.wifiSaved ? "List kept. Scan, or join" : "Scan, or join", sizeof v.line1);
    String ap = settings.apName();
    ap.toUpperCase();
    strlcpy(v.line2, ap.c_str(), sizeof v.line2);
  } else {
    strlcpy(v.line1, m1, sizeof v.line1);
    strlcpy(v.line2, m2, sizeof v.line2);
  }
}

static void updateStatus() {
  v.now = millis();
  v.online = isOnline();
  v.wifiSaved = settings.wifiName()[0] != 0;
  struct tm tm;
  time_t t = time(nullptr);
  if (t > 1700000000) {
    localtime_r(&t, &tm);
    snprintf(v.clock, sizeof v.clock, "%02d:%02d", tm.tm_hour, tm.tm_min);
  }
  static uint32_t batAt = 0;
  if (!batAt || millis() - batAt > 10000) {
    batAt = millis();
    int p = JogDeck.batteryPercent();
    v.batteryBars = p < 15 ? 0 : (p < 45 ? 1 : (p < 75 ? 2 : 3));
  }
}

// New prices: flash the ones that moved, beep when one becomes a big move
static void takePrices() {
  static Item before[MAX_ITEMS];
  int before_n = count;
  memcpy(before, items, sizeof(Item) * count);
  count = Market::snapshot(items, status);
  if (status.version == lastVersion) return;
  lastVersion = status.version;
  bool any = false, bigNow = false;
  int bigDir = 0;
  for (int i = 0; i < count; i++) {
    Item &it = items[i];
    any |= it.has;
    if (i < before_n && !strcmp(before[i].sym, it.sym) && before[i].has && it.has && before[i].price != it.price) {
      v.flashAt[i] = millis();
      v.flashDir[i] = it.price > before[i].price ? 1 : -1;
    }
    bool big = it.has && !it.closed && fabs(it.pct) >= v.bigPct;
    if (big && !wasBig[i] && haveRound) { bigNow = true; bigDir = it.pct < 0 ? -1 : 1; }
    wasBig[i] = big;
  }
  if (any) haveRound = true;
  if (bigNow && soundOn && !isNight()) {   // quiet at night
    // two short tones: rising for up, falling for down
    JogDeck.speaker.tone(bigDir > 0 ? 1200 : 1600, 80);
    JogDeck.speaker.tone(0, 60);
    JogDeck.speaker.tone(bigDir > 0 ? 1600 : 1200, 80);
  }
}

static Screen pickScreen() {
  if (settings.setupOpen()) return S_SETUP;
  if (v.screen == S_MENU || v.screen == S_INFO) return v.screen;
  if (!startDone) return S_START;
  if (count == 0) return S_EMPTY;
  if (v.screen == S_DETAIL) return S_DETAIL;
  return v.mode == V_SCROLL ? S_TICKER : S_BIG;
}

// ── Starting up: Wi-Fi, then prices ─────────────────────────────────────────
// Never a blank screen: each step says what it is doing and for how long, and
// when it does not work, why and what the wheel can do about it.
static void goOffline() {
  v.offline = useSavedPrices();
  startDone = true;
  Serial.printf("start: going on %s\n", v.offline ? "with the saved prices" : "with no prices");
}

static void startStep(uint32_t now) {
  bool on = isOnline();
  bool any = false;
  for (int i = 0; i < count; i++) any |= items[i].has || items[i].err[0];
  if (on && (any || count == 0)) {          // done
    startDone = true;
    return;
  }
  int step = on ? 1 : 0;
  if (step != v.startStep) { v.startStep = step; stepAt = now; }
  uint32_t t = now - stepAt;
  const char *net = settings.wifiName();
  bool saved = net[0] != 0;
  v.startProgress = -1;
  v.startDetail[0] = 0;
  if (step == 0 && !saved) {
    v.startFailed = true;
    snprintf(v.startMain, sizeof v.startMain, "No Wi-Fi saved yet");
    snprintf(v.startDetail, sizeof v.startDetail, "A phone gives JogDeck the Wi-Fi.");
    snprintf(v.startKeys, sizeof v.startKeys, "PRESS set up Wi-Fi");
  } else if (step == 0) {
    v.startFailed = t > JOIN_MS;
    if (!v.startFailed) {
      snprintf(v.startMain, sizeof v.startMain, "Joining %.20s", net);
      snprintf(v.startDetail, sizeof v.startDetail, "%lu s", (unsigned long)(t / 1000));
      v.startProgress = (float)t / JOIN_MS;
      snprintf(v.startKeys, sizeof v.startKeys, "HOLD add Wi-Fi%s", savedExists ? "  DOWN last prices" : "");
    } else {   // still trying by itself; a press tries again now
      bool seen = WiFi.status() != WL_NO_SSID_AVAIL;
      snprintf(v.startMain, sizeof v.startMain, seen ? "Can't join %.20s" : "Can't find %.20s", net);
      snprintf(v.startDetail, sizeof v.startDetail, "%s",
               seen ? "Wrong password? Still trying." : "New place? Your list stays.");
      snprintf(v.startKeys, sizeof v.startKeys, "HOLD add Wi-Fi%s", savedExists ? "  DOWN last prices" : "");
    }
  } else {
    v.startFailed = t > PRICES_MS;
    if (!v.startFailed) {
      snprintf(v.startMain, sizeof v.startMain, "Getting %d price%s", count, count == 1 ? "" : "s");
      String a = settings.address();
      a.replace("http://", "");
      snprintf(v.startDetail, sizeof v.startDetail, "On %.12s  %s", net, a.c_str());
      v.startProgress = (float)t / PRICES_MS;
      v.startKeys[0] = 0;
    } else {
      snprintf(v.startMain, sizeof v.startMain, "No price answer");
      snprintf(v.startDetail, sizeof v.startDetail, "Wi-Fi is on. Internet? Trying.");
      snprintf(v.startKeys, sizeof v.startKeys, "PRESS retry%s", savedExists ? "  DOWN last prices" : "");
    }
  }
}

static void startWheel(JogEvent e, uint32_t now) {
  bool saved = settings.wifiName()[0] != 0;
  if (v.startStep == 0 && !saved) {
    if (e == JOG_CENTER || e == JOG_HOLD) settings.openSetup();
    return;
  }
  if (e == JOG_HOLD && v.startStep == 0) settings.openSetup();
  else if (e == JOG_DOWN && savedExists && (v.startFailed || v.startStep == 0)) goOffline();
  else if (e == JOG_CENTER && v.startFailed) {           // try again now
    stepAt = now;
    if (v.startStep == 0) settings.closeSetup();       // tries the saved Wi-Fi again
    else Market::refreshNow();
  }
}

// ── Brightness ──────────────────────────────────────────────────────────────
static int lightTarget(uint32_t now) {
  if ((int32_t)(wakeUntil - now) > 0) return nightPct > 30 ? nightPct : 30;
  return isNight() ? nightPct : dayPct;
}

static void applyLight(uint32_t now) {
  int want = lightTarget(now);
  if (want == lightNow) return;
  if (lightNow <= 0 && want > 0) lastFrame = 0;  // draw at once on waking
  lightNow = want;
  JogDeck.brightness(want);
}

// The panel: up / down change the level in use (night or day) by 10 %
static void brightStep(int d) {
  int &lv = v.brightNight ? nightPct : dayPct;
  lv = constrain((lv + 5) / 10 * 10 + d * 10, 0, 100);
  if (!v.brightNight && lv > 0) lastLit = lv;
  v.brightPct = lv;
}
static void brightSave() {
  settings.set(v.brightNight ? "nightpct" : "bright", (long)(v.brightNight ? nightPct : dayPct));
}

// ── Wheel ───────────────────────────────────────────────────────────────────
static void openMenu() {
  v.menuSel = 0;
  v.screen = S_MENU;
}

// APPS: the library's own screen, to update Ticker or install another project.
// Installing restarts JogDeck; otherwise it comes back here, wheel let go, and
// the menu is drawn again from scratch.
static void openApps() {
  JogDeckApps.open();
  uint32_t now = millis();
  lastInput = now;                         // the 20 s menu timeout counts from now
  lastFrame = 0;                           // draw at once
  scrollAt = now;
  turnAt = now;
  v.brightUntil = 0;
  v.hintUntil = 0;
  dbgQueued = JOG_NONE;                    // serial-debug wheel moves from before
  dbgRepeat[0] = dbgRepeat[1] = false;
  v.screen = S_MENU;
}

static void handle(JogEvent e) {
  if (e == JOG_NONE) return;
  uint32_t now = millis();
  lastInput = now;
  static const char *names[] = {"none", "up", "down", "press", "hold"};
  Serial.printf("wheel %s\n", names[e]);

  // the brightness panel is open
  if ((int32_t)(v.brightUntil - now) > 0) {
    if (e == JOG_UP) brightStep(+1);
    else if (e == JOG_DOWN) brightStep(-1);
    else { v.brightUntil = 0; brightSave(); return; }
    v.brightUntil = now + 3000;
    return;
  }
  // the screen is off: any touch of the wheel lights it, and does nothing else
  if (lightNow == 0) {
    if (isNight()) wakeUntil = now + 30000;
    else {
      dayPct = lastLit > 0 ? lastLit : 50;
      settings.set("bright", (long)dayPct);
    }
    return;
  }

  if (v.screen == S_START) { startWheel(e, now); return; }
  if (v.screen == S_EMPTY) {
    if (e == JOG_HOLD) openMenu();
    return;
  }
  if (v.screen == S_SETUP) {
    if (e == JOG_CENTER && v.wifiSaved) settings.closeSetup();   // back, keep trying the saved ones
    return;
  }
  if (v.screen == S_TICKER || v.screen == S_BIG) {
    if (e == JOG_CENTER) {
      v.brightNight = isNight() && (int32_t)(wakeUntil - now) <= 0;
      v.brightPct = v.brightNight ? nightPct : dayPct;
      v.brightUntil = now + 3000;
    } else if (e == JOG_HOLD) {
      openMenu();
    } else if (v.screen == S_TICKER) {         // up / down: that symbol in detail
      v.sel = uiItemAt(items, count, v, 40);
      v.screen = S_DETAIL;
    } else if (count) {                        // the previous / next one, big
      v.sel = (v.sel + (e == JOG_UP ? count - 1 : 1)) % count;
      turnAt = now;
      selSaveAt = now + 5000;
    }
  } else if (v.screen == S_MENU) {
    if (e == JOG_UP) v.menuSel = (v.menuSel + MENU_ROWS - 1) % MENU_ROWS;
    else if (e == JOG_DOWN) v.menuSel = (v.menuSel + 1) % MENU_ROWS;
    else if (e == JOG_HOLD) v.screen = S_TICKER;
    else if (e == JOG_CENTER) {
      switch (v.menuSel) {
        case MR_SETTINGS:
          strlcpy(v.infoTitle, "SETTINGS PAGE", sizeof v.infoTitle);
          v.screen = S_INFO;
          infoUntil = now + 180000;            // three minutes, or until the wheel moves
          break;
        case MR_APPS:
          openApps();
          break;
        case MR_VIEW:                          // the view: stays in the menu to show it
          v.mode = (ViewMode)((v.mode + 1) % 3);
          settings.set("view", (long)v.mode);
          turnAt = now;
          break;
        case MR_COLORS:
          v.redUp = !v.redUp;
          settings.set("colors", v.redUp ? 1L : 0L);
          v.hintUntil = now + 1500;
          v.screen = S_TICKER;
          break;
        case MR_UPDATE:
          Market::refreshNow();
          v.screen = S_TICKER;
          break;
        case MR_WIFI:
          settings.openSetup();
          v.screen = S_TICKER;
          break;
        default:
          v.screen = S_TICKER;
      }
    }
  } else if (v.screen == S_INFO) {
    v.screen = S_TICKER;                   // any move goes back
  } else if (v.screen == S_DETAIL) {
    if (e == JOG_UP) v.sel = (v.sel + count - 1) % count;
    else if (e == JOG_DOWN) v.sel = (v.sel + 1) % count;
    else if (e == JOG_CENTER) { v.screen = S_TICKER; scrollAt = now; }
    else if (e == JOG_HOLD) v.range = (Range)((v.range + 1) % 3);
  }
}

// The symbol shown big, kept for the next start
static void loadSel() {
  Preferences p;
  if (!p.begin("ticker-saved", true)) return;
  String sym = p.getString("sel", "");
  p.end();
  for (int i = 0; i < count; i++)
    if (sym == items[i].sym) v.sel = i;
}
static void saveSel() {
  if (v.sel >= count) return;
  Preferences p;
  if (p.begin("ticker-saved", false)) {
    p.putString("sel", items[v.sel].sym);
    p.end();
  }
}

// ── Main ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("Ticker needs the screen buffer (PSRAM).");
    while (true) delay(1000);
  }
  JogDeck.speaker.volume(40);
  declareSettings();
  settings.load();
  savedExists = haveSaved();
  Market::begin();
  applySettings();
  count = Market::snapshot(items, status);
  loadSel();
  applyLight(millis());
  // Start joining, but don't wait: the screen shows each step. Held in at
  // power-on, the library opens setup (to change the Wi-Fi); otherwise it
  // opens setup only when no Wi-Fi is saved.
  bool held = digitalRead(JOGDECK_PIN_CENTER);
  settings.begin(0);
  if (settings.setupOpen() && !held && settings.wifiName()[0]) settings.closeSetup();
  configTzTime(getenv("TZ"), "pool.ntp.org", "time.google.com");
  stepAt = millis();
  scrollAt = millis();
}

void loop() {
  settings.loop();
  if (settings.changed()) applySettings();
  dbgPoll();
  handle(JogDeck.jog());
  handle(dbgEvent());

  uint32_t now = millis();
  applyLight(now);
  if (now - lastFrame < 25) { delay(1); return; }   // 40 frames a second
  uint32_t dt = now - lastFrame;
  lastFrame = now;

  updateStatus();
  takePrices();
  if (!startDone && !settings.setupOpen()) {
    startStep(now);
    // failed, nobody about, and prices saved before: show those
    if (v.startFailed && savedExists && now - lastInput > OFFLINE_AFTER_MS && now - stepAt > OFFLINE_AFTER_MS)
      goOffline();
  }
  if (v.online && v.offline && haveRound) v.offline = false;   // fresh prices again
  // keep the prices now and then, for a start with no Wi-Fi
  if (v.online && haveRound && status.lastOk && status.lastOk != savedWhen &&
      (!savedAtMs || now - savedAtMs > 600000))
    savePrices();
  if (selSaveAt && (int32_t)(now - selSaveAt) > 0) { selSaveAt = 0; saveSel(); }

  // the settings page's address, and a look at it when Wi-Fi comes up
  static bool wasOnline = false, infoPending = false;
  if (v.online) {
    strlcpy(v.wifi, settings.wifiName(), sizeof v.wifi);
    String a = settings.address();
    a.replace("http://", "");
    strlcpy(v.ip, a.c_str(), sizeof v.ip);
  } else {
    v.ip[0] = 0;
  }
  // only the first time, or on another network: not after every short drop
  static char infoNet[34] = "";
  if (v.online && !wasOnline && !settings.setupOpen() && strcmp(infoNet, settings.wifiName())) {
    strlcpy(infoNet, settings.wifiName(), sizeof infoNet);
    infoPending = true;
  }
  wasOnline = v.online;
  if (infoPending && startDone && v.online && v.screen != S_MENU) {
    infoPending = false;
    strlcpy(v.infoTitle, "CONNECTED - SETTINGS AT", sizeof v.infoTitle);
    v.screen = S_INFO;
    infoUntil = now + 8000;
  }
  Screen s = pickScreen();
  if (s == S_DETAIL && now - lastInput > 60000) s = S_TICKER;   // back after a minute
  if (s == S_MENU && now - lastInput > 20000) s = S_TICKER;
  if (s == S_INFO && (int32_t)(now - infoUntil) > 0) s = S_TICKER;
  if (s == S_TICKER && v.mode != V_SCROLL && startDone && count) s = S_BIG;
  if (s != v.screen) {
    v.screen = s;
    scrollAt = now;
  }
  // the brightness panel closed by itself: keep the new level
  static bool panelWas = false;
  bool panel = (int32_t)(v.brightUntil - now) > 0;
  if (panelWas && !panel && v.brightUntil) brightSave();
  panelWas = panel;

  if (v.screen == S_TICKER && (int32_t)(v.hintUntil - now) <= 0 && dt < 200) {
    int total = uiStripWidth(items, count, v);
    v.scroll += pxPerSecond * dt / 1000.0f;
    if (total > 0 && v.scroll >= total) v.scroll -= total;
  }
  v.turnPart = -1;
  if (v.screen == S_BIG && v.mode == V_TURNS && count > 1) {
    if (now - turnAt >= turnMs) { turnAt = now; v.sel = (v.sel + 1) % count; }
    v.turnPart = (float)(now - turnAt) / turnMs;
  }
  if (v.sel >= count) v.sel = 0;
  static int chartFor = -1;
  static uint32_t chartSince = 0;
  if (v.screen == S_DETAIL) {
    Market::wantChart(v.sel, v.range);
    int key = v.sel * 3 + v.range;
    if (key != chartFor) { chartFor = key; chartSince = now; }
    v.chartSlow = v.sel < count && items[v.sel].chart[v.range].n == 0 && now - chartSince > 25000;
  } else {
    Market::wantChart(-1, R_DAY);
    chartFor = -1;
  }

  v.updating = status.updating;
  if (v.updating && !v.updatingSince) v.updatingSince = now;
  if (!v.updating) v.updatingSince = 0;
  // no Wi-Fi with prices on screen: they are old, say so
  bool anyData = false;
  for (int i = 0; i < count; i++) anyData |= items[i].has;
  v.failed = status.failed || (!v.online && anyData);
  v.lastOk = status.lastOk;
  v.retryIn = status.retryAt ? (int)((int32_t)(status.retryAt - now) / 1000) : 0;
  if (v.retryIn < 0) v.retryIn = 0;
  if (v.screen == S_SETUP) {
    setupLines();
    strlcpy(v.address, settings.online() ? "jogdeck.local" : settings.apName(), sizeof v.address);
  } else if (settings.online()) {
    strlcpy(v.address, "jogdeck.local", sizeof v.address);
  }

  if (lightNow == 0) return;               // screen off: nothing to draw
  uint32_t t0 = micros();
  uiDraw(fb, items, count, v);
  if (v.screen == S_SETUP || (v.screen == S_INFO && v.ip[0])) settings.drawQr(1, 1, 74, LB_BLACK, LB_WHITE);
  JogDeck.display.flush();
  dbgFrame(micros() - t0);
}
