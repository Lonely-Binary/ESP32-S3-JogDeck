// NetScope screens, drawn pixel by pixel into a 284 x 76 RGB565 frame buffer.
// Plain C++ (no Arduino), so tools/preview.cpp can draw every screen on a computer.
// The program fills a UiView with what to show (texts, numbers, rows), Ui draws it.
#pragma once
#include <stdint.h>
#include <stddef.h>

static const int UI_W = 284, UI_H = 76;

// Colours of direction B "SONAR" (RGB 888; drawn as RGB565)
enum UiColour : uint32_t {
  C_BG = 0x0D0803, C_AMB = 0xFFB224, C_HOT = 0xFFE2A8, C_MID = 0xC78A1C, C_DIM = 0xA8741A, C_DEEP = 0x7A5214,
  C_GRID = 0x3A2408, C_FAINT = 0x241605, C_RED = 0xFF5A36, C_REDDIM = 0x5A1E10, C_OK = 0x7FE0C8,
  C_QRDARK = 0x0D0803, C_QRLIGHT = 0xFFF1D6, C_WHITE = 0xFFF4E0
};

enum UiScreen : uint8_t {
  UI_MENU,        // the tool menu and the long-press menu (sonar arc)
  UI_WIFI,        // WIFI SCAN: big card left, list right (also SIGNAL HUNT's pick list)
  UI_NETDETAIL,   // one network, live signal curve
  UI_CHANNELS,    // 13 channels, the best one boxed
  UI_HUNT,        // SIGNAL HUNT meter
  UI_WHOSON,      // radar, count, devices
  UI_DEVDETAIL,   // one device
  UI_WATCH,       // NEW DEVICE ALERT: watching
  UI_ALERT,       // a new device joined (full screen)
  UI_MESSAGE,     // icon + header + big line + two lines (many small states)
  UI_HEALTH,      // verdict + latency graph
  UI_OUTAGE,      // 24 h timeline
  UI_PICK,        // big card left, list right: PORT CHECK and FIND IT pick lists
  UI_PORTS,       // PORT CHECK running / result, port column on the right
  UI_BLE,         // BLE SCAN
  UI_TRACKSCAN,   // TRACKER CHECK running
  UI_STEPS,       // TRACKER CHECK: what to do
  UI_FIND,        // FIND IT heat bar
  UI_GUEST,       // GUEST QR
};

// Icons (Assets.h order)
enum UiIcon : uint8_t {
  IC_WIFISCAN, IC_CHANNELS, IC_HUNT, IC_WHOSON, IC_NEWDEV, IC_HEALTH, IC_OUTAGE, IC_PORTS, IC_BLE, IC_TRACKER,
  IC_FINDIT, IC_GUEST, IC_WIFIOFF, IC_PHONE, IC_SOUND, IC_APPS, IC_CHECK, IC_SHIELD, IC_TAG, IC_NONE = 0xFF
};
// Bluetooth type glyphs (10 px)
enum UiBleType : uint8_t { BT_HEAD, BT_WATCH, BT_PHONE, BT_TAG, BT_BEACON, BT_UNKNOWN };

enum UiFontId : uint8_t { F_M12, F_M13, F_B12, F_B13, F_B14, F_B24, F_B26, F_B32, F_B34, F_B40 };

struct UiRow {
  char name[33];
  char right[8];        // "-42", ".23"
  char sub[40];         // the second line of a big row (".77 · KESTREL")
  int16_t dbm;          // signal bars
  uint8_t icon;         // a Bluetooth type glyph, or IC_NONE
  bool sortRow;         // the "SORT: SIGNAL" row of WIFI SCAN
  bool bad;             // an open / WEP network (red mark)
  bool isNew;           // a new device (NEW)
  bool hot;             // the sub line in the hot colour (a tracker)
};

struct UiBlip { int16_t a; uint8_t r; bool big; uint32_t col; };
struct UiSeg  { int16_t a, b; };          // minutes of the day
struct UiPort { uint16_t port; uint8_t state; bool risky; };   // state: 0 waiting, 1 open, 2 shut
static const int UI_MAX_ROWS = 64;

struct UiView {
  uint8_t screen = UI_MENU;
  // texts most screens use
  char header[48] = "";     // small label at the top
  char title[40] = "";      // the big line
  char line2[64] = "";
  char line3[64] = "";
  uint32_t titleCol = C_AMB, line2Col = C_MID, line3Col = C_DIM;

  // ── menu ──
  uint8_t icon = IC_NONE;
  const float *angles = nullptr;   // dot angles on the arc
  const uint8_t *groups = nullptr; // group of each dot
  uint8_t dots = 0;
  float sweep = 0;                 // where the sweep points (deg)

  // ── lists ──
  UiRow *rows = nullptr;           // all rows; Ui shows the window around sel
  int rowCount = 0, sel = 0;
  int slide = 0;                   // WHO'S ON: a new row sliding in (px)

  // ── WIFI SCAN ──
  bool scanning = false;
  int found = 0;
  float progress = 0;              // 0..1
  int16_t dbm = 0, peak = 0;
  uint8_t channel = 0;
  char enc[8] = "";
  bool encBad = false;
  char badNote[32] = "";
  char mac[20] = "";
  int8_t curve[139];               // network detail: dBm, oldest first; -128 = none
  // ── CHANNELS ──
  int8_t chan[14][8];              // per channel: the networks' dBm, strongest first
  uint8_t chanN[14];
  uint8_t best = 0;
  // ── HUNT / FIND ──
  int rate = 1;                    // beeps a second
  bool beepOn = false;
  float level = 0;                 // FIND IT: 0..1
  char word[16] = "";
  // ── WHO'S ON / radar ──
  int count = 0, newCount = 0;
  UiBlip blips[48];
  int blipCount = 0;
  bool newestFirst = false;
  // ── MESSAGE ──
  uint8_t msgIcon = IC_NONE;
  uint32_t msgIconCol = C_AMB;
  int16_t msgX = 40, msgIconX = 4, titleY = 18, line2Y = 44, line3Y = 60;
  uint8_t titleFont = F_B24, line2Font = F_M12, line3Font = F_M12;
  bool ping = false;               // a calm ping ring around the icon (tracker found)
  // ── HEALTH ──
  uint8_t verdict = 0;             // 0 OK, 1 SLOW, 2 DOWN, 3 waiting
  int16_t lat[60];                 // ms, -1 no reply, -2 no sample yet
  int8_t checks[3];                // GW, DNS, IP: 1 ok, 0 failed, -1 not known yet
  char loss[12] = "";
  // ── OUTAGE ──
  UiSeg segs[32];
  int segCount = 0, segSel = -1;
  int nowMin = 0, fromMin = 0;     // the monitored part of today
  // ── PORTS ──
  UiPort ports[12];
  int portCount = 0, portFirst = 0, portsDone = 0;
  bool running = false;
  // ── TRACKER ──
  int elapsed = 0, total = 1200;
  // ── GUEST QR ──
  const uint8_t *qr = nullptr;
  int qrSize = 0;
  bool qrBox = false;              // leave the QR square for the program (phone setup)
  char crowd[8] = "";              // BLE SCAN: "~12"
};

// Draw the view. t: milliseconds, for the animations.
void uiDraw(uint16_t *fb, const UiView &v, uint32_t t);
// Width of a text in a font (for fitting texts in the program)
int uiTextWidth(uint8_t font, const char *s);
// Cut a text to a width with "…"
void uiFit(char *s, size_t n, uint8_t font, int maxW);
// The arc angles of the tool menu (12) and the long-press menu (3)
extern const float UI_MENU_A[12];
extern const uint8_t UI_MENU_G[12];
extern const float UI_SET_A[3];
extern const uint8_t UI_SET_G[3];
// RGB 888 -> RGB565, as the design reduces it
static inline uint16_t ui565(uint32_t c) {
  return (uint16_t)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c & 0xFF) >> 3));
}
