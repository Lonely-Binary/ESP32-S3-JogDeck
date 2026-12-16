// Render every LaunchTracker screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp Ui.cpp -o /tmp/lt_preview && /tmp/lt_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens
// (01_home-f9 ... 29_menu), with the design's sample texts, so the two can be
// compared side by side (tools/compare.py).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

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
static uint32_t T = 100000;
static void shot(UiView &v, const char *name) {   // settled: no flip in progress
  uiDraw(fb, v, T);
  T += 1000;
  uiDraw(fb, v, T);
  save(name);
  T += 1000;
}
static void fakeQr(int x0, int y0, int seed) {   // stands in for the real code
  uint32_t a = seed;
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
          for (int i = 0; i < 2; i++) fb[(y0 + 8 + y * 2 + j) * UI_W + x0 + 8 + x * 2 + i] = 0x0841;
    }
}
static uint8_t qrBits[29 * 29];

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  static UiView v;
  // ── home ──
  v.screen = UI_HOME;
  v.rocket = ROCKET_F9; v.status = LS_GO; v.homeMode = HOME_COUNT;
  strcpy(v.mission, "STARLINK 15-21"); strcpy(v.site, "CAPE CANAVERAL");
  v.secs = 2 * 86400 + 14 * 3600 + 5 * 60 + 33;
  strcpy(v.line, "MON 22 DEC \xC2\xB7 08:00 AEDT");
  v.badge = BADGE_AGE; strcpy(v.badgeText, "UPD 3M");
  shot(v, "01_home-f9");
  v.rocket = ROCKET_SS; strcpy(v.mission, "FLIGHT 12"); strcpy(v.site, "STARBASE");
  v.secs = 14 * 3600 + 5 * 60 + 33;
  strcpy(v.line, "SAT 20 DEC \xC2\xB7 07:30 AEDT");
  shot(v, "02_home-ss");
  v.homeMode = HOME_NET; v.status = LS_TBD; strcpy(v.netText, "DEC 20"); strcpy(v.line, "TIME TBD \xC2\xB7 AEDT");
  shot(v, "03_net");
  v.homeMode = HOME_HOLD; v.status = LS_HOLD; v.secs = 3 * 3600 + 12 * 60 + 48;
  strcpy(v.line, "WAS 07:30 \xC2\xB7 NEW TIME TBD");
  shot(v, "04_hold");
  // ── lists ──
  v.screen = UI_LIST; v.past = false; v.count = 10; v.sel = 0; v.rowCount = 3;
  v.rows[0] = UiRow{ROCKET_SS, LS_GO, "FLIGHT 12", "IN 14H", "20 DEC 07:30"};
  v.rows[1] = UiRow{ROCKET_F9, LS_GO, "STARLINK 15-21", "IN 2D 14H", "22 DEC 08:00"};
  v.rows[2] = UiRow{ROCKET_FH, LS_GO, "USSF-491", "IN 3D 20H", "23 DEC 13:45"};
  shot(v, "05_upcoming");
  v.sel = 1;
  v.rows[0] = UiRow{ROCKET_F9, LS_GO, "STARLINK 15-21", "IN 2D 14H", "22 DEC 08:00"};
  v.rows[1] = UiRow{ROCKET_FH, LS_GO, "USSF-491", "IN 3D 20H", "23 DEC 13:45"};
  v.rows[2] = UiRow{ROCKET_F9, LS_GO, "TRANSPORTER-17", "IN 4D", "24 DEC 04:10"};
  shot(v, "06_upcoming-2");
  v.past = true; v.count = 6; v.sel = 0;
  v.rows[0] = UiRow{ROCKET_F9, LS_SUCCESS, "STARLINK 15-19", "", "17 DEC 21:02"};
  v.rows[1] = UiRow{ROCKET_F9, LS_FAILURE, "SKYLINK DEMO", "", "12 DEC 10:00"};
  v.rows[2] = UiRow{ROCKET_F9, LS_PARTIAL, "BANDWAGON-5", "", "09 DEC 03:30"};
  shot(v, "07_past");
  // ── details ──
  v.screen = UI_DETAIL; v.rocket = ROCKET_F9; strcpy(v.mission, "STARLINK 15-21");
  strcpy(v.kind, "COMMUNICATIONS \xC2\xB7 LOW EARTH ORBIT");
  strcpy(v.vehicle, "B1093 \xC2\xB7 FLIGHT 18"); strcpy(v.landing, "DRONE SHIP LANDING");
  strcpy(v.pad, "SLC-40 \xC2\xB7 CAPE CANAVERAL");
  v.about = "24 broadband satellites to a low orbit shell. The first stage lands on a drone ship about 8 minutes after "
            "liftoff. The second stage deploys the satellites about an hour later.";
  v.page = 0; shot(v, "08_d0");
  v.page = 1; shot(v, "09_d1");
  v.page = 2; T = 300000; uiDraw(fb, v, T); save("10_d2"); T += 1000;
  v.page = 3; v.web = 2; strcpy(v.webLine, "WEBCAST OPENS AT T-15 MIN");
  for (int i = 0; i < 29 * 29; i++) qrBits[i] = 0;
  v.qr = qrBits; v.qrSize = 29;
  uiDraw(fb, v, T); fakeQr(208, 0, 5); save("11_d3"); T += 1000;
  // ── stats ──
  v.screen = UI_STATS; v.statsValid = true; v.year = 2026; v.yearTotal = 142; v.f9 = 134; v.fh = 2; v.ss = 6;
  strcpy(v.success, "99.3%"); strcpy(v.month, "DEC"); v.monthCount = 10; v.curMonth = 11;
  const int pm[12] = {26, 28, 33, 31, 31, 33, 31, 36, 28, 31, 31, 26};
  for (int i = 0; i < 12; i++) v.perMonth[i] = pm[i];
  v.allTime = 757; v.ssAll = 12;
  v.page = 0; shot(v, "12_s0");
  v.page = 1; shot(v, "13_s1");
  v.page = 2; shot(v, "14_s2");
  // ── alert, final, liftoff ──
  v.screen = UI_ALERT; v.rocket = ROCKET_SS; strcpy(v.mission, "FLIGHT 12"); strcpy(v.site, "STARBASE");
  v.secs = 9 * 60 + 58; strcpy(v.alertIn, "IN 10 MIN"); strcpy(v.line, "STARBASE \xC2\xB7 07:30 AEDT");
  shot(v, "15_alert");
  v.screen = UI_FINAL; v.secs = 10; shot(v, "16_t10");
  v.secs = 9; uiDraw(fb, v, T); T += 1000; v.secs = 8; uiDraw(fb, v, T); v.secs = 9; uiDraw(fb, v, T + 40);
  save("17_t9flip"); T += 2000;
  v.secs = 3; shot(v, "18_t3");
  v.screen = UI_LIFTOFF; strcpy(v.liftTime, "07:30:04 AEDT");
  const int at[4] = {0, 400, 1200, 2000};
  const char *ln[4] = {"19_lf0", "20_lf1", "21_lf2", "22_lf3"};
  for (int i = 0; i < 4; i++) { v.liftAt = T; uiDraw(fb, v, T + at[i]); save(ln[i]); T += 5000; }
  for (int i = 0; i <= 56; i++) {   // the motion, 50 ms apart
    char nm[32]; snprintf(nm, sizeof nm, "m_liftoff_%03d", i);
    v.liftAt = T; uiDraw(fb, v, T + i * 50); save(nm);
  }
  T += 5000;
  v.screen = UI_HOME; v.homeMode = HOME_PLUS; v.status = LS_FLIGHT; v.secs = 151;
  strcpy(v.line, "LIFTOFF 07:30:04 AEDT"); v.badge = BADGE_AGE;
  shot(v, "23_lhome");
  v.homeMode = HOME_COUNT; v.status = LS_GO; v.secs = 14 * 3600 + 5 * 60 + 33; strcpy(v.line, "SAT 20 DEC \xC2\xB7 07:30 AEDT");
  v.badge = BADGE_UPDATING; T = 200000; uiDraw(fb, v, T); save("24_updating");
  v.badge = BADGE_OFFLINE; shot(v, "25_offline");
  v.badge = BADGE_STALE; strcpy(v.badgeText, "DATA 2H OLD"); shot(v, "26_stale");
  // ── setup, menu ──
  v.screen = UI_SETUP; strcpy(v.title, "WELCOME TO LAUNCH TRACKER"); strcpy(v.big, "SET UP ON PHONE");
  strcpy(v.sub, "SCAN \xC2\xB7 WI-FI & TIME ZONE");
  uiDraw(fb, v, T); fakeQr(0, 0, 9); save("27_setup");
  static const char *items[] = {"PHONE SETTINGS", "SHOW", "ALERT SOUND", "APPS", "ABOUT"};
  static const char *values[] = {"", "ALL", "ON", "OPEN", "1.0.0"};
  v.screen = UI_MENU; v.items = items; v.values = values; v.itemCount = 5; v.sel = 1;
  // the design shows ALERT SOUND then APPS under SHOW
  static const char *items2[] = {"PHONE SETTINGS", "SHOW", "ALERT SOUND", "APPS", "ABOUT"};
  v.items = items2;
  shot(v, "29_menu");
  // ── extra states, not in the design ──
  v.screen = UI_ABOUT; strcpy(v.sub, "VERSION 1.0.0"); shot(v, "x_about");
  v.screen = UI_WAIT; strcpy(v.big, "LOADING"); strcpy(v.line, "ASKING LAUNCH LIBRARY 2 FOR THE NEXT LAUNCHES");
  v.badge = BADGE_UPDATING; uiDraw(fb, v, 400); save("x_wait");
  v.screen = UI_HOME; v.rocket = ROCKET_FH; strcpy(v.mission, "USSF-491"); strcpy(v.site, "KENNEDY");
  v.homeMode = HOME_COUNT; v.status = LS_TBC; v.badge = BADGE_AGE; strcpy(v.badgeText, "UPD 12M");
  v.secs = 23 * 86400 + 3600; strcpy(v.line, "TUE 13 JAN \xC2\xB7 01:45 AEDT"); shot(v, "x_home_fh");
  v.screen = UI_LIST; v.past = false; v.sel = 3; v.count = 10;
  v.rows[0] = UiRow{ROCKET_F9, LS_GO, "SDA TRANCHE 1 TRACKING LAYER A", "IN 14D", "31 DEC"};
  v.rows[1] = UiRow{ROCKET_SS, LS_GO, "FLIGHT 16", "IN 20D", "05 JAN 08:00"};
  shot(v, "x_list_long");
  v.screen = UI_DETAIL; v.page = 3; v.web = 0; v.qr = nullptr; v.qrSize = 0; strcpy(v.webLine, "CHECK BACK NEAR LAUNCH");
  shot(v, "x_d3_nolink");
  return 0;
}
