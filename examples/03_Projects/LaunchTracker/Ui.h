// LaunchTracker drawing: every screen of the design ("Departure Board",
// 284 x 76), pixel by pixel, and its motion. Plain C++ (no Arduino), so
// tools/preview.cpp can run it on a computer.
//
// The sketch fills a UiView (texts already made: local times, names) and
// calls uiDraw() every frame. The drawing keeps its own small animation state
// (flipping digits, the liftoff), timed with the millis() it is given.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen : uint8_t {
  UI_HOME,      // the next launch: T- countdown, NET date, HOLD, or T+ after liftoff
  UI_LIST,      // upcoming or past launches, the chosen one big
  UI_DETAIL,    // one launch, 4 pages: mission, vehicle, about, webcast
  UI_STATS,     // 3 pages: this year, per month, all time
  UI_ALERT,     // LAUNCH ALERT: 1 hour / 10 minutes before
  UI_FINAL,     // the last 10 seconds, full screen
  UI_LIFTOFF,   // the liftoff animation (2.8 s)
  UI_SETUP,     // first start: scan to set up Wi-Fi and the time zone
  UI_PHONE,     // PHONE SETTINGS: the code and address of the settings page
  UI_MENU,      // the long-press menu
  UI_ABOUT,     // the data source and the version
  UI_WAIT,      // no launch data yet: joining Wi-Fi, loading, rate limit
};

enum UiRocket : uint8_t { ROCKET_F9, ROCKET_FH, ROCKET_SS, ROCKET_OTHER };

enum UiStatus : uint8_t {
  LS_GO, LS_TBD, LS_TBC, LS_HOLD, LS_FLIGHT,       // upcoming
  LS_SUCCESS, LS_FAILURE, LS_PARTIAL,              // past
  LS_UNKNOWN,
};

enum UiHomeMode : uint8_t {
  HOME_COUNT,   // T- 2D 14:05:33 (the time is known to the minute)
  HOME_NET,     // NET DEC 20: only the day, month or quarter is known
  HOME_HOLD,    // HOLD: the countdown stopped, dimmed
  HOME_PLUS,    // T+ 00:02:31 after liftoff
};

enum UiBadge : uint8_t {
  BADGE_AGE,        // "UPD 3M"
  BADGE_UPDATING,   // a blinking square and UPDATING
  BADGE_OFFLINE,    // NO WI-FI, red
  BADGE_STALE,      // "DATA 2H OLD", amber box
  BADGE_NONE,
};

struct UiRow {                 // one line of a list
  uint8_t rocket = ROCKET_F9, status = LS_GO;
  char name[40] = "";          // "STARLINK 15-21"
  char when[16] = "";          // upcoming: "IN 14H"
  char date[16] = "";          // "20 DEC 07:30"
};

struct UiView {
  UiScreen screen = UI_WAIT;
  // ── the top right corner (home) ──
  uint8_t badge = BADGE_AGE;
  char    badgeText[16] = "";  // "UPD 3M", "DATA 2H OLD"
  // ── one launch: home, alert, final, liftoff, details ──
  uint8_t rocket = ROCKET_F9, status = LS_GO;
  char    mission[40] = "";    // "STARLINK 15-21", "FLIGHT 12"
  char    site[24] = "";       // "CAPE CANAVERAL"
  // ── home ──
  uint8_t homeMode = HOME_COUNT;
  int32_t secs = 0;            // to T-0 (COUNT, HOLD, FINAL, ALERT) or since it (PLUS)
  char    netText[12] = "";    // HOME_NET: "DEC 20", "DEC", "Q4", "2027"
  char    line[48] = "";       // bottom left: "SAT 20 DEC \xC2\xB7 07:30 AEDT"
  // ── list ──
  bool    past = false;
  int     sel = 0, count = 0;  // the chosen one, of how many
  UiRow   rows[3];             // the chosen one and the two after it
  int     rowCount = 0;
  // ── details ──
  int     page = 0;            // 0 mission, 1 vehicle, 2 about, 3 webcast
  char    kind[48] = "";       // "COMMUNICATIONS \xC2\xB7 LOW EARTH ORBIT"
  char    vehicle[32] = "";    // "B1093 \xC2\xB7 FLIGHT 18"
  char    landing[32] = "";    // "DRONE SHIP LANDING"
  char    pad[40] = "";        // "SLC-40 \xC2\xB7 CAPE CANAVERAL"
  const char *about = "";      // a few sentences, wrapped by the drawing
  bool    detailLoading = false;   // still asking for the details
  uint8_t web = 0;             // 0 no link yet, 1 a link, 2 live now
  char    webLine[40] = "";    // "WEBCAST OPENS AT T-15 MIN"
  const uint8_t *qr = nullptr; // the webcast's code: qrSize x qrSize, 1 = dark
  int     qrSize = 0;
  // ── stats ──
  bool    statsValid = false;
  int     year = 2026, yearTotal = 0, f9 = 0, fh = 0, ss = 0;
  char    success[12] = "";    // "99.3%"
  char    month[4] = "DEC";
  int     monthCount = 0;
  int     perMonth[12] = {0};
  int     curMonth = 11;       // 0 = January
  int     allTime = 0, ssAll = 0;
  // ── alert ──
  char    alertIn[16] = "";    // "IN 10 MIN"
  // ── liftoff ──
  uint32_t liftAt = 0;         // millis() when T-0 was reached
  char    liftTime[24] = "";   // "07:30:04 AEDT"
  // ── setup / phone / wait / about ──
  char    title[40] = "";
  char    big[32] = "";
  char    sub[48] = "";
  // ── menu ──
  const char *const *items = nullptr;
  const char *const *values = nullptr;
  int     itemCount = 0;
};

// Draw the whole screen. Returns true while something moves (keep drawing).
bool uiDraw(uint16_t *fb, const UiView &v, uint32_t now);
// The liftoff takes this long; then the sketch goes back to the home screen.
#define UI_LIFTOFF_MS 2800
// Lines the about text takes at the drawing's width (for the scroll)
int uiAboutLines(const char *text);
