// Model.h - what Ticker knows about prices, and what the screen shows.
// Plain C++ with no Arduino parts, so the drawing code also runs on a computer.
#pragma once
#include <stdint.h>

#define MAX_ITEMS   10
#define CHART_PTS   48

enum Range : uint8_t { R_DAY, R_WEEK, R_MONTH };

struct Chart {
  float    pts[CHART_PTS];  // oldest first
  uint8_t  n = 0;           // 0 = none yet
  float    hi = 0, lo = 0;
  uint32_t at = 0;          // millis() when it arrived
  bool     failed = false;  // the last try did not work
  char     why[16] = {0};   // what to show instead: "NEEDS API KEY", "RATE LIMIT" ...
};

struct Item {
  char     sym[8] = {0};    // "BTC", "AAPL" - upper case, up to 6 letters
  bool     stock = false;   // stock, or else crypto
  bool     has = false;     // a price has arrived
  char     err[10] = {0};   // "NO KEY", "UNKNOWN" ... when it has no price
  double   price = 0, change = 0, pct = 0;
  bool     closed = false;  // the market is closed (stocks)
  int64_t  asOf = 0;        // when the price was made (unix seconds)
  int64_t  nextOpen = 0;    // when the market opens again (unix seconds), 0 = unknown
  char     cgId[40] = {0};  // the coin's id at the crypto price server
  Chart    chart[3];        // D, W, M
};

enum Screen : uint8_t { S_TICKER, S_DETAIL, S_SETUP, S_START, S_BIG, S_EMPTY, S_MENU, S_INFO };
enum ViewMode : uint8_t { V_SCROLL, V_ONE, V_TURNS };
// The menu's rows, top to bottom
enum MenuRow : uint8_t { MR_SETTINGS, MR_APPS, MR_VIEW, MR_COLORS, MR_UPDATE, MR_WIFI, MR_BACK, MENU_ROWS };

struct View {
  Screen   screen = S_START;
  uint32_t now = 0;              // millis()
  float    scroll = 0;           // ticker offset, pixels
  int      sel = 0;              // the item shown in detail
  Range    range = R_DAY;
  bool     redUp = false;        // red means up (else green means up)
  float    bigPct = 5;           // a move at least this big gets the big style
  // status
  bool     online = false;
  bool     updating = false;
  uint32_t updatingSince = 0;
  bool     failed = false;       // the last update did not work
  int64_t  lastOk = 0;           // unix seconds of the last good update
  int      retryIn = 0;          // seconds
  int      batteryBars = 3;      // 0 - 3
  char     clock[6] = "--:--";
  char     currency[4] = "USD";
  // price change flashes
  uint32_t flashAt[MAX_ITEMS] = {0};
  int8_t   flashDir[MAX_ITEMS] = {0};
  // the colour direction hint, shown until this time
  uint32_t hintUntil = 0;
  // setup screen
  const uint8_t *qr = nullptr;   // size x size modules, 1 = dark
  int      qrSize = 0;
  char     line1[40] = {0}, line2[40] = {0};
  char     address[40] = "jogdeck.local";
  int      symbols = 0;          // for the loading screen
  bool     chartSlow = false;    // the chart has been loading for too long
  int      stockEvery = 0;       // minutes between stock updates while open
  // the menu (hold in the ticker) and the settings address screen
  int      menuSel = 0;          // a row of the menu, 0 .. MENU_ROWS - 1
  char     ip[24] = {0};         // "192.168.1.23"
  char     wifi[34] = {0};       // the network it is on
  char     infoTitle[24] = "SETTINGS PAGE";
  bool     wifiSaved = false;    // a Wi-Fi is saved: setup only adds one
  // starting up: Wi-Fi, then prices, step by step (like FlipClock)
  int      startStep = 0;        // 0 Wi-Fi, 1 prices
  bool     startFailed = false;  // this step did not work (yet): say why
  float    startProgress = -1;   // 0..1 for the bar, < 0 no bar
  char     startMain[40] = {0};  // "Joining Home"
  char     startDetail[64] = {0};// "12 s", "Is it on and in range? Still trying."
  char     startKeys[64] = {0};  // "PRESS retry  HOLD add Wi-Fi"
  // one symbol filling the screen
  ViewMode mode = V_SCROLL;
  float    turnPart = -1;        // take turns: how far to the next one, 0..1
  // brightness, changed with a press of the wheel
  uint32_t brightUntil = 0;      // the brightness panel shows until then
  int      brightPct = 80;       // the level being set
  bool     brightNight = false;  // it is the night level being set
  bool     offline = false;      // showing the prices saved before, no Wi-Fi
};

// Format a price into at most about 7 characters, as the design says.
void formatPrice(double v, char *out, int n);
// The same number of decimals as formatPrice(ref), with a sign: "+2,222"
void formatChange(double v, double ref, char *out, int n);
void formatPct(double v, char *out, int n);   // "+2.31%"
