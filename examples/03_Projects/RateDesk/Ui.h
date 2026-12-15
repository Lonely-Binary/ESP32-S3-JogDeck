// RateDesk drawing: every screen of the design, pixel by pixel, and its motion.
// Plain C++ (no Arduino), so tools/preview.cpp can run it on a computer.
//
// The sketch fills a RateView each frame and calls uiDraw(). The drawing keeps
// its own animation state: when a number in the view changes, its cards flip;
// when the range changes, the marker slides; and so on. Times are millis().
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen : uint8_t {
  UI_BOOT,       // the word mark, WI-FI > RATES > HOME and a progress bar
  UI_SETUP,      // no Wi-Fi yet: the code to join JogDeck's own network
  UI_PHONE,      // PHONE SETTINGS: the code and address of the settings page
  UI_RATE,       // 1 AUD = 4.7312 CNY, today's change, the range bar
  UI_CONVERT,    // 1,000 AUD = 4,731.20 CNY and the step
  UI_TREND,      // the line over 1Y / 3Y / 5Y / 10Y
  UI_CELEBRATE,  // NEW 1-YEAR HIGH (gold) / LOW (ice blue)
  UI_ALERT,      // the target rate was reached: PRESS TO STOP
  UI_MENU,       // the drum of menu items
  UI_OPTIONS,    // one menu item's choices in boxes (SOUND, BRIGHTNESS ...)
  UI_EDIT,       // digit by digit: EXACT AMOUNT, ALERT RATE
};

struct UiRange {               // one time range, in the direction shown
  float lo = 0, hi = 0;        // lowest and highest (scaled like the rate)
  int   pct = 0;               // the rate now is above this % of its days
  bool  ok = false;
};

struct RateView {
  UiScreen screen = UI_BOOT;
  // ── the pair ──
  char  top[4] = "AUD";        // 1 AUD = ...
  char  bottom[4] = "CNY";     // ... CNY
  char  watched[4] = "AUD";    // the other currency (top or bottom, as swapped)
  int   pairIdx = 0, pairCount = 1;   // which of the watched ones, of how many
  char  unit[8] = "1";         // "1", "100", "1K": how many of top (small rates)
  bool  have = false;          // a rate to show
  float rate = 0;              // in the direction shown, times the unit
  int   dec = 4;               // decimals of the rate
  float change = 0, changePct = 0;
  bool  haveChange = false;
  char  date[12] = "";         // "14 DEC": the ECB day of the rate
  int   range = 0;             // 0 1Y, 1 3Y, 2 5Y, 3 10Y
  UiRange ranges[4];
  bool  redUp = true;          // red is up (China) or green is up
  bool  offline = false;       // the last update failed: the old rate, dimmed
  bool  syncing = false;       // fetching right now (a quiet dot)
  bool  idle = false;          // nobody has touched the wheel for a while
  // ── TREND: the days of the range, oldest first, scaled like the rate ──
  const float *trend = nullptr;
  int   trendN = 0;
  // ── CONVERT ──
  double amount = 1000, result = 0;
  char  convFrom[4] = "AUD", convTo[4] = "CNY";   // amount in convFrom = result in convTo
  char  step[8] = "1K";
  // ── CELEBRATE ──
  bool  celebHigh = true;
  int   celebYears = 1;
  // ── ALERT ──
  char  target[32] = "";       // "TARGET ≥ 4.8000"
  // ── BOOT ──
  int   bootStep = 0;          // 0 WI-FI, 1 RATES, 2 HOME
  float bootProgress = 0;      // the bar, 0..1
  bool  bootFailed = false;
  char  bootStatus[24] = "";   // after RATES: "14 DEC", or after WI-FI when it is stuck
  char  bootDetail[64] = "";   // a second line: what is wrong
  char  bootKeys[64] = "";     // and what the wheel does about it
  // ── SETUP / PHONE ──
  char  title[24] = "JOIN WI-FI";
  char  sub[48] = "";
  char  addr[40] = "";
  char  hint[24] = "";
  // ── MENU ──
  const char *const *items = nullptr;   // labels
  const char *const *values = nullptr;  // the value on the right ("" for none)
  int   itemCount = 0, sel = 0;
  // ── OPTIONS ──
  char  optTitle[16] = "SOUND";
  int   optIcon = 0;           // 0 speaker, 1 sun, 2 bell, 3 arrows
  const char *const *opts = nullptr;
  int   optCount = 0, optSel = 0;
  // ── EDIT ──
  char  editText[20] = "001,250.00";    // digits and separators
  int   editPos = 4;           // the character being changed
  char  editCode[4] = "AUD";
  bool  editDir = false;       // an amount: the way round is the first place (editPos -1)
  char  editTo[4] = "CNY";
  char  editTitle1[12] = "EXACT", editTitle2[12] = "AMOUNT";
};

// Draw the whole screen. Returns true while something moves (keep drawing).
bool uiDraw(uint16_t *fb, const RateView &v, uint32_t now);

// The scramble, then lock left to right, of the big digits (start-up, and a
// new day's rate). Calls back once, when the last digit locks (for the chord).
void uiSync(uint32_t now);
bool uiSyncLocked(uint32_t now);
// Over the setup / phone code, after the sketch drew it at (1, 1): the scan line
void uiScanLine(uint16_t *fb, uint32_t now);
// Restart the one-off motions of a screen (the arrow's breath, the line drawing)
void uiEnter(uint32_t now);
// How long a cell of the flap row has been flipping: the sketch plays a click
int uiFlapsLanded();
