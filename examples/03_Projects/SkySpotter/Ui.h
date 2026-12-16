// SkySpotter drawing: every screen of the design (direction C, "Glass
// cockpit", 284 x 76), pixel by pixel, and its motion. Plain C++ (no Arduino),
// so tools/preview.cpp can run it on a computer.
//
// The sketch fills a UiView (texts already made: units, names, routes) and
// calls uiDraw() every frame. The drawing keeps no state of its own: the
// motion (radar sweep, SYNC arc, the plane gliding across) comes from the
// millis() it is given.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen : uint8_t {
  UI_NEAREST,   // the nearest plane: shape on a compass ring, callsign, route, altitude, distance
  UI_RADAR,     // the half-arc map, you at the bottom centre
  UI_LIST,      // every plane by distance, three rows at a time
  UI_DETAIL,    // one plane, 4 pages: flight, flight data, aircraft type, registration code
  UI_STATS,     // today, 4 pages: top 5 types, by class, records, 24 hours
  UI_OVERHEAD,  // alert: a plane within a few km
  UI_RARE,      // alert: a rare type
  UI_EMPTY,     // no planes in range
  UI_SETUP,     // first use / PHONE SETUP: the code to scan and three lines
  UI_MENU,      // the long-press menu
  UI_WAIT,      // no data yet: joining Wi-Fi, loading, no location set
  UI_ABOUT,     // where the data comes from, and the version
};

// The kind of aircraft: picks the shape and the class colour
enum UiClass : uint8_t { CL_NARROW, CL_WIDE, CL_SUPER, CL_PROP, CL_BIZ, CL_LIGHT, CL_HELI, CL_CARGO, CL_COUNT };

enum UiBadge : uint8_t { BADGE_NONE, BADGE_SYNC, BADGE_OFFLINE };

struct UiPlane {               // one plane on the radar or in the list
  uint8_t cls = CL_NARROW;
  float   track = 0;           // degrees from north (where it is heading)
  float   east = 0, north = 0; // from you, in the radar's unit (km, nm or mi)
  char    callsign[10] = "";   // "QFA81"
  char    type[14] = "";       // "A330-300"
  char    alt[8] = "";         // "FL370", "9500"
  char    dist[8] = "";        // "12"
};

struct UiView {
  UiScreen screen = UI_WAIT;
  uint8_t  badge = BADGE_NONE;
  char     badgeText[24] = ""; // "OFFLINE \xC2\xB7 4 MIN"
  bool     dim = false;        // offline: the numbers greyed

  // ── one plane: nearest, detail, alerts ──
  uint8_t cls = CL_WIDE;
  float   track = 0;
  int8_t  climb = 0;           // 1 climbing, -1 descending, 0 level
  bool    low = false;         // a low flyer: amber accents
  char    callsign[10] = "";   // "QFA81"
  char    route[24] = "";      // "SYD \xE2\x80\x94 SIN", "LOCAL FLIGHT", "ROUTE UNKNOWN"
  bool    routeKnown = false;
  char    line3[40] = "";      // "QANTAS \xC2\xB7 A330-300"
  char    alt[10] = "";        // "37000"
  char    distNum[8] = "";     // "12", "2.1"
  char    distUnit[4] = "KM";
  char    dir[4] = "";         // "NE"

  // ── radar ──
  UiPlane planes[24];
  int     planeCount = 0;
  int     nearestIdx = -1;     // which of planes[] is highlighted
  float   facing = 0;          // the direction at the top of the arc (degrees)
  float   range = 25;          // the arc's radius, in the planes' unit
  char    rangeText[8] = "25";
  char    traffic[12] = "5 TFC";

  // ── list ──
  UiPlane rows[3];
  int     rowCount = 0;
  int     sel = 0, count = 0;  // the chosen row and how many there are
  int     first = 0;           // the index of rows[0]

  // ── detail ──
  int     page = 0;
  char    airline[24] = "";    // "QANTAS"
  char    status[16] = "";     // "CLIMBING", "CRUISING", "DESCENDING"
  char    from[5] = "", to[5] = "";            // "SYD", "SIN"
  char    fromCity[16] = "", toCity[16] = "";  // "SYDNEY"
  float   progress = -1;       // 0..1 along the route, < 0 unknown
  char    altLabel[16] = "ALTITUDE \xC2\xB7 FT";
  char    speed[8] = "";       // "486"
  char    speedLabel[16] = "SPEED \xC2\xB7 KT";
  char    hdg[8] = "";         // "300\xC2\xB0"
  char    vs[16] = "";         // "+1200 FPM"
  char    sqk[6] = "";         // "3021"
  char    typeName[28] = "";   // "AIRBUS A330-300"
  char    seats[8] = "", rangeKm[10] = "", year[6] = "";   // "277", "11,750", "1992"
  char    rangeUnit[4] = "KM";
  char    fun[40] = "";        // "Crosses oceans on two engines"
  char    reg[12] = "";        // "VH-QPK"
  const uint8_t *qr = nullptr; // qrSize x qrSize, 1 = dark
  int     qrSize = 0;

  // ── stats ──
  int     total = 0;
  char    topName[5][10] = {};
  int     topCount[5] = {0};
  int     topN = 0;
  int     classCount[CL_COUNT] = {0};
  char    recVal[3][8] = {};   // "41000", "598", "1.8"
  char    recUnit[3][4] = {};  // "FT", "KT", "KM"
  char    recSub[3][24] = {};  // "SIA231 \xC2\xB7 787"
  int     hist[24] = {0};
  int     busiest = -1;        // hour, -1 none yet

  // ── alerts ──
  uint32_t alertAt = 0;        // millis() when it started (the glide)

  // ── empty, wait, setup, about ──
  char    title[32] = "";
  char    sub[48] = "";
  char    line[48] = "";
  char    corner[24] = "";     // empty sky: "NEXT CHECK 0:20"

  // ── menu ──
  const char *const *items = nullptr;
  const char *const *values = nullptr;
  int     itemCount = 0;
};

// Draw the whole screen.
void uiDraw(uint16_t *fb, const UiView &v, uint32_t now);
// The class names for the stats ("NARROW", "WIDE", ...)
const char *uiClassName(uint8_t cls);
