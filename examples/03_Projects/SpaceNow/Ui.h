// SpaceNow drawing: every screen of the design ("Mission Control", 284 x 76),
// pixel by pixel. Plain C++ (no Arduino), so tools/preview.cpp can run it on a
// computer.
//
// The sketch fills a UiView (texts already made: local times, names, numbers)
// and calls uiDraw() every frame. The drawing keeps its own small animation
// state (blinking markers, the pulse ring, the spinner), timed with the
// millis() it is given.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen : uint8_t {
  UI_ISS,          // 1 the station on the world map, the next visible pass
  UI_ISS_LIST,     //   its next visible passes
  UI_ALERT,        //   a pass in 10 minutes: get outside, look NW
  UI_PASS,         //   a pass now: where to look, how high
  UI_PEOPLE,       // 2 people in space, by station
  UI_PEOPLE_LIST,  //   days in space, each
  UI_SKY,          // 3 tonight: the Moon, the planets
  UI_SKY_LIST,     //   sunset, dark, the Moon, the planets, one per line
  UI_WEATHER,      // 4 space weather: Kp, 24 hours of bars, aurora, the Sun
  UI_WEATHER_LIST, //   what Kp means
  UI_ROCKS,        // 5 asteroids today, the closest
  UI_ROCKS_LIST,   //   all of today's
  UI_VOYAGER,      // 6 Voyager 1 or 2: the distance ticking
  UI_UPDATING,     // loading the data (first start)
  UI_OFFLINE,      // NO WI-FI
  UI_SETUP,        // first start / PHONE SETUP: a code to scan
  UI_MENU,         // the long-press menu
  UI_WAIT,         // a plain message (no location yet ...)
};
#define UI_PAGES 6

enum UiTone : uint8_t { T_GREEN, T_AMBER, T_RED, T_DIM };

struct UiRow {                  // one line of a list: up to 5 columns
  char    c[5][24];
  uint8_t tone[5];              // colour of each column when the row is chosen (T_DIM: as the others)
};

struct UiView {
  UiScreen screen = UI_WAIT;
  int      page = 0;            // 0..5: the dots on the right
  // ── ISS / Tiangong ──
  bool     tiangong = false;
  char     over[28] = "";       // "SOUTH PACIFIC"
  float    satLat = 0, satLon = 0;
  float    homeLat = 0, homeLon = 0;
  bool     home = false;        // a location is set
  float    track[2][96][2];     // the ground track: [0] behind, [1] ahead; lat, lon
  int      trackN[2] = {0, 0};
  float    sunLat = 0, sunLon = 0;   // the point under the Sun (day and night on the map)
  char     bottom[32] = "";     // "5,365 KM AWAY", "ALT 418 KM", "27,580 KM/H"
  int      bottomSplit = 0;     // letters of bottom drawn brighter (the number)
  char     passLabel[16] = "";  // "PASS IN", "NEXT PASS"
  char     passBig[8] = "";     // "02:40", "FRI"
  char     passLine1[20] = "";  // "21:14 SW\xE2\x86\x92NE"
  char     passLine2[20] = "";  // "68\xC2\xB0 \xC2\xB7 5 MIN"
  bool     passSoon = false;    // amber (a visible pass is near), else dim
  char     stale[32] = "";      // "ORBIT DATA 3 DAYS OLD": an amber bar over the map
  // ── alert and pass now ──
  char     alertBig[8] = "";    // "09:59"
  char     alertLine[32] = "";  // "RISES 21:14 \xC2\xB7 MAX 68\xC2\xB0"
  char     lookDir[4] = "";     // "NW"
  float    lookAz = 0, lookEl = 0;
  char     leftText[12] = "";   // "3:10 LEFT"
  // ── lists (details, menu) ──
  char     title[32] = "";      // left of the top line
  char     titleRight[24] = ""; // right of it
  UiRow    rows[3];
  int      rowCount = 0;
  int      sel = 0;             // which of the three rows is chosen (-1: none)
  bool     moreAbove = false, moreBelow = false;
  int      cols[5] = {6, 72, 118, 186, 227};   // x of each column; negative: right-aligned at -x
  // ── people ──
  int      peopleTotal = 0;
  char     st1[16] = "ISS", st2[16] = "TIANGONG";
  char     st1Right[16] = "", st2Right[16] = "";   // "7", "CHN \xC2\xB7 3"
  char     names1[200] = "", names2[200] = "";      // scroll when too long
  // ── sky ──
  float    moonLit = 0.5f;      // 0..1
  bool     moonWaxing = true;
  bool     south = false;       // seen from the south: the Moon's lit side is the other way
  char     moonPct[8] = "";     // "62%"
  char     moonLine[20] = "";   // "\xE2\x86\x91" "14:02"
  char     darkLine[20] = "";   // "21:05"
  uint8_t  planet[3] = {0, 0, 0};  // 1 mercury .. 5 saturn, 0 none
  char     planetName[3][8], planetDir[3][4], planetTime[3][8];
  int      planetCount = 0;
  // ── space weather ──
  int      kp = 0;              // now, 0..9
  float    kpBars[24];          // the last 24 hours, oldest first (the last is now)
  char     aurora1[16] = "", aurora2[16] = "";   // "AURORA" "UNLIKELY" / "STORM" "LOOK UP"
  char     sunText[12] = "";    // "QUIET", "M-FLARE"
  uint8_t  sunTone = T_GREEN;
  // ── asteroids ──
  int      rockCount = 0;
  char     rockName[16] = "";   // "2026 XK3"
  char     rockDist[16] = "";   // "4.2\xC3\x97 MOON"
  char     rockLine[32] = "";   // "BUS-SIZE \xC2\xB7 11 KM/S"
  bool     rockPha = false;
  // ── Voyager ──
  int      voyager = 1;
  char     voyKm[24] = "";      // "25,412,803,125"
  char     voySignal[24] = "";  // "23 H 32 MIN"
  char     voyYears[16] = "";   // "49 YRS OUT"
  // ── updating / offline / setup / wait ──
  char     big[24] = "";
  char     line1[40] = "", line2[40] = "";
  char     corner[8] = "";      // "2/4"
  int      steps = 0, stepsDone = 0;
  bool     spinner = false;
  bool     qrLight = true;      // UI_SETUP: the light square for the code (drawn by the sketch)
  // ── menu ──
  const char *items[12];
  const char *values[12];
  int      itemCount = 0, item = 0;
};

// Draw the whole screen. Returns true while something moves (keep drawing).
bool uiDraw(uint16_t *fb, const UiView &v, uint32_t now);
// Over which country or sea: "AUSTRALIA", "SOUTH PACIFIC"
const char *uiPlaceName(float lat, float lon);
// Width of a text in the 12 px font (for cutting names to fit)
int uiTextW12(const char *s);
// The Voyager number's box (the part of the screen that changes every frame)
#define UI_VOY_Y0 26
#define UI_VOY_Y1 50
