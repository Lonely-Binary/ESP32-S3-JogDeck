// Ticker - stock and crypto prices scrolling across the screen
/*
  Stock and crypto prices scrolling across JogDeck, like the board outside
  an exchange. It only shows prices: no trading, no advice.

  The wheel
    nothing            the ticker scrolls
    up / down          stop, and show the previous / next symbol in detail
    press              back to the ticker (in the ticker: update now)
    hold               in detail: chart range 1D, 1W, 1M
                       in the ticker: a menu - SETTINGS PAGE (its address and
                       a code to scan), green-up or red-up colours, back

  Settings: a web page on your phone. With no Wi-Fi saved, JogDeck opens its
  own network and shows a code to scan. After that the page is at
  http://jogdeck.local: Wi-Fi, watchlist (up to 10), currency, colours,
  scroll speed, a stock data key, the big move threshold and its beep.
  Hold the wheel in while JogDeck starts to set up Wi-Fi again.

  Prices: crypto from CoinGecko's public API (no key). Stocks from Twelve
  Data with your own free key; without one, stocks show NO KEY. Stock
  prices can be delayed, and a closed market shows CLOSED with the last
  price and when it opens again (US markets).

  Board: ESP32-S3 DevKitC N16R8 (16 MB flash, 8 MB OPI PSRAM).
  Design: JogDeck Ticker, direction B "Terminal Grid". Font: JetBrains Mono
  (SIL OFL 1.1), made into Assets.h by tools/make_assets.py.

  MIT License - Lonely Binary
*/
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <WiFi.h>
#include <time.h>
#include "Model.h"
#include "Ui.h"
#include "Market.h"

JogDeckSettings settings("Ticker");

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

// Time zones for the clock: shown name | POSIX rule
static const char *TZ_NAMES = "UTC|London|Berlin|New York|Chicago|Denver|Los Angeles|Tokyo|Shanghai|Hong Kong|Singapore|Sydney|Auckland";
static const char *TZ_RULES[] = {
  "UTC0", "GMT0BST,M3.5.0/1,M10.5.0", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0",
  "CST6CDT,M3.2.0,M11.1.0", "MST7MDT,M3.2.0,M11.1.0", "PST8PDT,M3.2.0,M11.1.0", "JST-9", "CST-8", "HKT-8",
  "<+08>-8", "AEST-10AEDT,M10.1.0,M4.1.0/3", "NZST-12NZDT,M9.5.0,M4.1.0/3",
};
static char budgetHelp[200] = "Free plan: 800 a day.";   // rewritten when settings change
static const char *CURRENCIES = "USD|EUR|GBP|AUD|CAD|JPY|CNY|HKD|SGD|CHF|NZD|KRW|INR";

#include "Debug.h"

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
  settings.choice("currency", "Currency", CURRENCIES, 0,
                  "For crypto. Stocks show in their own market's currency.");
  settings.choice("colors", "Up and down colours", "Green is up, red is down|Red is up, green is down", 0);
  settings.choice("speed", "Scroll speed", "Slow|Normal|Fast", 1);
  settings.secret("apikey", "Stock data key",
                  "Stock prices come from Twelve Data. Make a free key at twelvedata.com and paste it here. "
                  "Crypto needs no key.");
  settings.number("budget", "Stock data calls a day", 800, 50, 100000, budgetHelp);
  settings.number("bigmove", "Big move (%)", 5, 1, 50, "A move at least this big gets its own colours.");
  settings.toggle("beep", "Beep on a big move", false);
  settings.choice("tz", "Time zone", TZ_NAMES, 0, "For the clock");
}

// ── Screen ──────────────────────────────────────────────────────────────────
static void setupLines() {
  const char *m1 = settings.message(1), *m2 = settings.message(2);
  if (!strncmp(m1, "Join ", 5)) {         // nobody has joined yet: the design's words
    strlcpy(v.line1, "Scan, or join", sizeof v.line1);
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
  v.online = settings.online();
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
  if (bigNow && soundOn) {
    // two short tones: rising for up, falling for down
    JogDeck.speaker.tone(bigDir > 0 ? 1200 : 1600, 80);
    JogDeck.speaker.tone(0, 60);
    JogDeck.speaker.tone(bigDir > 0 ? 1600 : 1200, 80);
  }
}

static Screen pickScreen() {
  if (settings.setupOpen()) return S_SETUP;
  if (v.screen == S_MENU || v.screen == S_INFO) return v.screen;
  if (!v.online && !haveRound && !status.failed) return S_JOINING;
  if (count == 0) return S_EMPTY;
  bool any = false;
  for (int i = 0; i < count; i++) any |= items[i].has || items[i].err[0];
  if (!any && !status.failed) return S_LOADING;
  return v.screen == S_DETAIL ? S_DETAIL : S_TICKER;
}

// ── Wheel ───────────────────────────────────────────────────────────────────
static void handle(JogEvent e) {
  if (e == JOG_NONE) return;
  lastInput = millis();
  static const char *names[] = {"none", "up", "down", "press", "hold"};
  Serial.printf("wheel %s\n", names[e]);
  if (v.screen == S_TICKER) {
    if (e == JOG_UP || e == JOG_DOWN) {
      int i = uiItemAt(items, count, v, 40);  // the one in view
      v.sel = i;
      v.screen = S_DETAIL;
    } else if (e == JOG_CENTER) {
      Market::refreshNow();
    } else if (e == JOG_HOLD) {
      v.menuSel = 0;
      v.screen = S_MENU;
    }
  } else if (v.screen == S_MENU) {
    if (e == JOG_UP) v.menuSel = (v.menuSel + 2) % 3;
    else if (e == JOG_DOWN) v.menuSel = (v.menuSel + 1) % 3;
    else if (e == JOG_HOLD) v.screen = S_TICKER;
    else if (e == JOG_CENTER) {
      if (v.menuSel == 0) {
        strlcpy(v.infoTitle, "SETTINGS PAGE", sizeof v.infoTitle);
        v.screen = S_INFO;
        infoUntil = millis() + 180000;     // three minutes, or until the wheel moves
      } else if (v.menuSel == 1) {
        v.redUp = !v.redUp;
        settings.set("colors", v.redUp ? 1L : 0L);
        v.hintUntil = millis() + 1500;
        v.screen = S_TICKER;
      } else {
        v.screen = S_TICKER;
      }
    }
  } else if (v.screen == S_INFO) {
    v.screen = S_TICKER;                   // any move goes back
  } else if (v.screen == S_DETAIL) {
    if (e == JOG_UP) v.sel = (v.sel + count - 1) % count;
    else if (e == JOG_DOWN) v.sel = (v.sel + 1) % count;
    else if (e == JOG_CENTER) { v.screen = S_TICKER; scrollAt = millis(); }
    else if (e == JOG_HOLD) v.range = (Range)((v.range + 1) % 3);
  }
}

// ── Main ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("Ticker needs the screen buffer (PSRAM).");
    while (true) delay(1000);
  }
  JogDeck.speaker.volume(40);
  declareSettings();
  settings.load();
  // the joining screen while begin() waits for the Wi-Fi
  updateStatus();
  v.screen = S_JOINING;
  uiDraw(fb, items, 0, v);
  JogDeck.display.flush();
  Market::begin();
  applySettings();
  settings.begin();
  configTzTime(getenv("TZ"), "pool.ntp.org", "time.google.com");
  strlcpy(v.address, settings.online() ? "jogdeck.local" : settings.apName(), sizeof v.address);
  scrollAt = millis();
}

void loop() {
  settings.loop();
  if (settings.changed()) applySettings();
  dbgPoll();
  handle(JogDeck.jog());
  handle(dbgEvent());

  uint32_t now = millis();
  if (now - lastFrame < 25) { delay(1); return; }   // 40 frames a second
  uint32_t dt = now - lastFrame;
  lastFrame = now;

  updateStatus();
  takePrices();
  // the settings page's address, and a look at it each time Wi-Fi comes up
  static bool wasOnline = false;
  if (v.online) {
    strlcpy(v.wifi, settings.wifiName(), sizeof v.wifi);
    String a = settings.address();
    a.replace("http://", "");
    strlcpy(v.ip, a.c_str(), sizeof v.ip);
  } else {
    v.ip[0] = 0;
  }
  if (v.online && !wasOnline && !settings.setupOpen()) {
    strlcpy(v.infoTitle, "CONNECTED - SETTINGS AT", sizeof v.infoTitle);
    v.screen = S_INFO;
    infoUntil = now + 8000;
  }
  wasOnline = v.online;
  Screen s = pickScreen();
  if (s == S_DETAIL && now - lastInput > 60000) s = S_TICKER;   // back after a minute
  if (s == S_MENU && now - lastInput > 20000) s = S_TICKER;
  if (s == S_INFO && (int32_t)(now - infoUntil) > 0) s = S_TICKER;
  if (s != v.screen) {
    v.screen = s;
    scrollAt = now;
  }
  if (v.screen == S_TICKER && (int32_t)(v.hintUntil - now) <= 0 && dt < 200) {
    int total = uiStripWidth(items, count, v);
    v.scroll += pxPerSecond * dt / 1000.0f;
    if (total > 0 && v.scroll >= total) v.scroll -= total;
  }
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
  v.failed = status.failed;
  v.lastOk = status.lastOk;
  v.retryIn = status.retryAt ? (int)((int32_t)(status.retryAt - now) / 1000) : 0;
  if (v.retryIn < 0) v.retryIn = 0;
  if (v.screen == S_SETUP) {
    setupLines();
    strlcpy(v.address, settings.online() ? "jogdeck.local" : settings.apName(), sizeof v.address);
  } else if (settings.online()) {
    strlcpy(v.address, "jogdeck.local", sizeof v.address);
  }

  uint32_t t0 = micros();
  uiDraw(fb, items, count, v);
  if (v.screen == S_SETUP || (v.screen == S_INFO && v.ip[0])) settings.drawQr(1, 1, 74, LB_BLACK, LB_WHITE);
  JogDeck.display.flush();
  dbgFrame(micros() - t0);
}
