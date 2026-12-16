// Render every SpaceNow screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp Orbit.cpp -o /tmp/sn_preview && /tmp/sn_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens
// (screen_01_iss ... screen_12_menu), with the design's sample texts, so the two
// can be compared side by side (tools/compare.py).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "../Orbit.h"
#include "../Ui.h"

static uint16_t fb[UI_W * UI_H];
static std::string dir;

static void save(const char *name) {
  std::string path = dir + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); exit(1); }
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t px[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}
static void shot(UiView &v, const char *name, uint32_t t = 1000) {
  uiDraw(fb, v, t);
  save(name);
}
static void fakeQr() {   // stands in for the real code (the sketch draws it with the settings library)
  uint32_t a = 7;
  for (int y = 0; y < 29; y++)
    for (int x = 0; x < 29; x++) {
      bool fin = (x < 7 && y < 7) || (x >= 22 && y < 7) || (x < 7 && y >= 22);
      bool on;
      if (fin) {
        int fx = x >= 22 ? x - 22 : x, fy = y >= 22 ? y - 22 : y;
        on = fx == 0 || fx == 6 || fy == 0 || fy == 6 || (fx >= 2 && fx <= 4 && fy >= 2 && fy <= 4);
      } else { a = a * 1664525 + 1013904223; on = (a >> 24) < 123; }
      if (on)
        for (int j = 0; j < 2; j++)
          for (int i = 0; i < 2; i++) fb[(9 + y * 2 + j) * UI_W + 9 + x * 2 + i] = 0;
    }
}
static void row(UiRow &r, const char *a, const char *b, const char *c, const char *d, const char *e,
                uint8_t ta = T_GREEN, uint8_t tb = T_GREEN, uint8_t tc = T_GREEN, uint8_t td = T_GREEN,
                uint8_t te = T_GREEN) {
  snprintf(r.c[0], 24, "%s", a);
  snprintf(r.c[1], 24, "%s", b);
  snprintf(r.c[2], 24, "%s", c);
  snprintf(r.c[3], 24, "%s", d);
  snprintf(r.c[4], 24, "%s", e);
  r.tone[0] = ta; r.tone[1] = tb; r.tone[2] = tc; r.tone[3] = td; r.tone[4] = te;
}

// The ground track from real elements, at a time the station is over the South Pacific
static void fillTrack(UiView &v, const char *tleFile, double t) {
  FILE *f = fopen(tleFile, "rb");
  static char text[512];
  size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
  text[n] = 0;
  if (f) fclose(f);
  Tle tle;
  if (!tleParseText(tle, text)) { fprintf(stderr, "no TLE %s\n", tleFile); return; }
  SatState s;
  satAt(tle, t, s);
  v.satLat = s.lat;
  v.satLon = s.lon;
  for (int k = 0; k < 2; k++) {
    v.trackN[k] = 0;
    for (int i = 0; i < 48; i++) {
      double tt = k ? t + i * 60 : t - i * 60;
      satAt(tle, tt, s);
      v.track[k][v.trackN[k]][0] = s.lat;
      v.track[k][v.trackN[k]][1] = s.lon;
      v.trackN[k]++;
    }
  }
  double la, lo;
  sunSubPoint(t, la, lo);
  v.sunLat = la;
  v.sunLon = lo;
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  const char *tleIss = argc > 2 ? argv[2] : "iss.tle";
  const char *tleCss = argc > 3 ? argv[3] : "css.tle";
  static UiView v;
  // ── 1 ISS ──
  v.screen = UI_ISS;
  v.home = true; v.homeLat = -33.87f; v.homeLon = 151.21f;
  fillTrack(v, tleIss, 1797393000);
  strcpy(v.over, "SOUTH PACIFIC");
  strcpy(v.bottom, "5,365 KM AWAY"); v.bottomSplit = 5;
  strcpy(v.passLabel, "PASS IN"); strcpy(v.passBig, "02:40");
  strcpy(v.passLine1, "21:14 SW\xE2\x86\x92NE"); strcpy(v.passLine2, "68\xC2\xB0 \xC2\xB7 5 MIN");
  v.passSoon = true;
  shot(v, "screen_01_iss");
  strcpy(v.stale, "ORBIT DATA 3 DAYS OLD");
  shot(v, "screen_09c_iss");
  v.stale[0] = 0;
  v.tiangong = true;
  fillTrack(v, tleCss, 1797400000);
  strcpy(v.over, "INDIAN OCEAN");
  strcpy(v.bottom, "9,993 KM AWAY");
  strcpy(v.passLabel, "NEXT PASS"); strcpy(v.passBig, "FRI");
  strcpy(v.passLine1, "05:31 W\xE2\x86\x92SE"); strcpy(v.passLine2, "31\xC2\xB0 \xC2\xB7 3 MIN");
  v.passSoon = false;
  shot(v, "screen_01b_iss");
  v.tiangong = false;
  // ── passes ──
  v.screen = UI_ISS_LIST;
  strcpy(v.title, "ISS \xC2\xB7 VISIBLE PASSES"); strcpy(v.titleRight, "SYDNEY");
  int pc[5] = {6, 72, 118, 186, 227};
  memcpy(v.cols, pc, sizeof pc);
  row(v.rows[0], "TONIGHT", "21:14", "SW\xE2\x86\x92NE", "68\xC2\xB0", "5M", T_AMBER, T_AMBER);
  row(v.rows[1], "THU", "20:27", "WSW\xE2\x86\x92NE", "41\xC2\xB0", "4M", T_AMBER, T_AMBER);
  row(v.rows[2], "FRI", "21:15", "W\xE2\x86\x92NNE", "22\xC2\xB0", "3M", T_AMBER, T_AMBER);
  v.rowCount = 3; v.sel = 0; v.moreBelow = true; v.moreAbove = false;
  shot(v, "screen_02_issDetail");
  // ── alert ──
  v.screen = UI_ALERT;
  strcpy(v.title, "ISS PASS \xC2\xB7 GET OUTSIDE");
  strcpy(v.alertBig, "09:59"); strcpy(v.alertLine, "RISES 21:14 \xC2\xB7 MAX 68\xC2\xB0");
  strcpy(v.lookDir, "NW"); v.lookAz = 315;
  shot(v, "screen_03_alert");
  v.screen = UI_PASS;
  strcpy(v.lookDir, "W"); v.lookAz = 291; v.lookEl = 62; strcpy(v.leftText, "3:10 LEFT");
  shot(v, "screen_03b_passNow");
  // ── people ──
  v.screen = UI_PEOPLE;
  v.peopleTotal = 10;
  strcpy(v.st1Right, "7"); strcpy(v.st2Right, "CHN \xC2\xB7 3");
  strcpy(v.names1, "A. KOVAC SVN \xC2\xB7 M. OKAFOR NGA \xC2\xB7 L. BRANDT GER \xC2\xB7 J. REYES USA");
  strcpy(v.names2, "WEI J. \xC2\xB7 ZHAO L. \xC2\xB7 SUN H.");
  shot(v, "screen_04_people", 0);
  v.screen = UI_PEOPLE_LIST;
  strcpy(v.title, "DAYS IN SPACE"); strcpy(v.titleRight, "10 PEOPLE");
  int pp[5] = {6, 112, 153, -265, 0};
  memcpy(v.cols, pp, sizeof pp);
  row(v.rows[0], "A. KOVAC", "SVN", "ISS", "142 D", "", T_GREEN, T_DIM, T_DIM, T_AMBER);
  row(v.rows[1], "M. OKAFOR", "NGA", "ISS", "142 D", "", T_GREEN, T_DIM, T_DIM, T_AMBER);
  row(v.rows[2], "L. BRANDT", "GER", "ISS", "98 D", "", T_GREEN, T_DIM, T_DIM, T_AMBER);
  v.sel = 0;
  shot(v, "screen_04b_peopleDetail");
  // ── sky ──
  v.screen = UI_SKY;
  v.moonLit = 0.62f; v.moonWaxing = true; v.south = true;
  strcpy(v.moonPct, "62%"); strcpy(v.moonLine, "\xE2\x86\x91" "14:02"); strcpy(v.darkLine, "21:05");
  v.planetCount = 3;
  v.planet[0] = 2; strcpy(v.planetName[0], "VEN"); strcpy(v.planetDir[0], "W"); strcpy(v.planetTime[0], "20:40");
  v.planet[1] = 4; strcpy(v.planetName[1], "JUP"); strcpy(v.planetDir[1], "NE"); strcpy(v.planetTime[1], "23:10");
  v.planet[2] = 5; strcpy(v.planetName[2], "SAT"); strcpy(v.planetDir[2], "W"); strcpy(v.planetTime[2], "21:30");
  shot(v, "screen_05_sky");
  v.screen = UI_SKY_LIST;
  strcpy(v.title, "TONIGHT \xC2\xB7 SYDNEY"); v.titleRight[0] = 0;
  int sc[5] = {6, 113, -250, 0, 0};
  memcpy(v.cols, sc, sizeof sc);
  row(v.rows[0], "SUNSET", "", "20:05", "", "", T_GREEN, T_DIM, T_AMBER);
  row(v.rows[1], "DARK", "", "21:05", "", "", T_GREEN, T_DIM, T_AMBER);
  row(v.rows[2], "MOON", "SETS", "01:47", "", "", T_GREEN, T_DIM, T_AMBER);
  v.sel = 1; v.moreBelow = true;
  shot(v, "screen_05b_skyDetail");
  // ── space weather ──
  v.screen = UI_WEATHER;
  v.kp = 2;
  float calm[24] = {2, 2, 1, 1, 2, 2, 3, 2, 2, 1, 1, 1, 2, 2, 2, 3, 3, 2, 2, 1, 2, 2, 2, 2};
  memcpy(v.kpBars, calm, sizeof calm);
  strcpy(v.aurora1, "AURORA"); strcpy(v.aurora2, "UNLIKELY"); strcpy(v.sunText, "QUIET"); v.sunTone = T_GREEN;
  shot(v, "screen_06_weather", 0);
  v.kp = 7;
  float storm[24] = {3, 3, 4, 4, 5, 5, 6, 6, 5, 6, 7, 7, 8, 7, 7, 6, 7, 7, 7, 6, 7, 7, 7, 7};
  memcpy(v.kpBars, storm, sizeof storm);
  strcpy(v.aurora1, "STORM"); strcpy(v.aurora2, "LOOK UP"); strcpy(v.sunText, "M-FLARE"); v.sunTone = T_AMBER;
  shot(v, "screen_06b_weather", 0);
  v.screen = UI_WEATHER_LIST;
  strcpy(v.title, "AURORA \xC2\xB7 WHAT KP MEANS"); v.titleRight[0] = 0;
  int wc[5] = {6, 82, -258, 0, 0};
  memcpy(v.cols, wc, sizeof wc);
  row(v.rows[0], "KP 4-5", "HIGH LAT", "TAS", "", "", T_GREEN, T_AMBER, T_DIM);
  row(v.rows[1], "KP 6", "POSSIBLE", "VIC", "", "", T_GREEN, T_AMBER, T_DIM);
  row(v.rows[2], "KP 7-9", "STORM", "NSW", "", "", T_GREEN, T_AMBER, T_DIM);
  v.sel = 2; v.moreAbove = true; v.moreBelow = false;
  shot(v, "screen_06c_weatherDetail");
  // ── asteroids ──
  v.screen = UI_ROCKS;
  v.rockCount = 6; strcpy(v.rockName, "2026 XK3"); strcpy(v.rockDist, "4.2\xC3\x97 MOON");
  strcpy(v.rockLine, "BUS-SIZE \xC2\xB7 11 KM/S"); v.rockPha = true;
  shot(v, "screen_07_asteroids");
  v.screen = UI_ROCKS_LIST;
  strcpy(v.title, "FLYBYS TODAY \xC2\xB7 \xC3\x97 MOON"); v.titleRight[0] = 0;
  int rc[5] = {6, 91, 140, 238, 0};
  memcpy(v.cols, rc, sizeof rc);
  row(v.rows[0], "2026 XK3", "4.2\xC3\x97", "BUS", "PHA", "", T_GREEN, T_AMBER, T_DIM, T_AMBER);
  row(v.rows[1], "2026 XA1", "9.8\xC3\x97", "HOUSE", "", "", T_GREEN, T_AMBER, T_DIM, T_AMBER);
  row(v.rows[2], "2026 WR7", "15\xC3\x97", "CAR", "", "", T_GREEN, T_AMBER, T_DIM, T_AMBER);
  v.sel = 0; v.moreAbove = false; v.moreBelow = true;
  shot(v, "screen_07b_asteroidsDetail");
  // ── Voyager ──
  v.screen = UI_VOYAGER;
  v.voyager = 1; strcpy(v.voyKm, "25,412,803,125"); strcpy(v.voySignal, "23 H 32 MIN"); strcpy(v.voyYears, "49 YRS OUT");
  shot(v, "screen_08_voyager");
  v.voyager = 2; strcpy(v.voyKm, "21,368,440,517"); strcpy(v.voySignal, "19 H 47 MIN");
  shot(v, "screen_08b_voyager");
  // ── updating, offline, setup ──
  v.screen = UI_UPDATING;
  v.big[0] = 0; strcpy(v.line1, "ORBIT \xC2\xB7 CREW \xC2\xB7 SPACE WX"); strcpy(v.corner, "2/4");
  v.steps = 4; v.stepsDone = 2; v.spinner = true;
  shot(v, "screen_09_updating");
  v.screen = UI_OFFLINE;
  strcpy(v.line1, "ISS POSITION STILL LIVE"); strcpy(v.line2, "RETRY IN 0:26");
  shot(v, "screen_09b_offline");
  v.screen = UI_SETUP;
  strcpy(v.big, "SCAN ME"); strcpy(v.line1, "SET CITY & TIME ZONE"); strcpy(v.line2, "WI-FI JOGDECK-7F2A");
  strcpy(v.corner, "1/2");
  uiDraw(fb, v, 0);
  fakeQr();
  save("screen_10_firstRun");
  // ── menu ──
  v.screen = UI_MENU;
  static const char *items[] = {"PHONE SETUP", "ALERT", "SOUND", "AUTO PAGES", "APPS"};
  static const char *values[] = {"", "10 MIN", "ON", "OFF", ""};
  for (int i = 0; i < 5; i++) { v.items[i] = items[i]; v.values[i] = values[i]; }
  v.itemCount = 5; v.item = 1;
  shot(v, "screen_12_menu");
  return 0;
}
