// Render every SkySpotter screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/sky_preview && /tmp/sky_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens
// (01a_nearest_widebody ... 11_menu), with the design's sample texts, so the two
// can be compared side by side (tools/compare.py).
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
static void shot(const UiView &v, const char *name, uint32_t t = 100000) {
  uiDraw(fb, v, t);
  save(name);
}
// A stand-in code like the design's (29 x 29 with three finders)
static uint8_t qr[29 * 29];
static void fakeQr() {
  uint32_t a = 7;
  for (int y = 0; y < 29; y++)
    for (int x = 0; x < 29; x++) {
      bool fin = (x < 7 && y < 7) || (x >= 22 && y < 7) || (x < 7 && y >= 22);
      bool on;
      if (fin) {
        int fx = x >= 22 ? x - 22 : x, fy = y >= 22 ? y - 22 : y;
        on = fx == 0 || fx == 6 || fy == 0 || fy == 6 || (fx >= 2 && fx <= 4 && fy >= 2 && fy <= 4);
      } else { a = a * 1664525 + 1013904223; on = (a >> 24) < 123; }
      qr[y * 29 + x] = on;
    }
}
static UiPlane P(uint8_t cls, float track, const char *cs, const char *type, const char *alt, const char *dist, float e,
                 float n) {
  UiPlane p;
  p.cls = cls; p.track = track; p.east = e; p.north = n;
  strcpy(p.callsign, cs); strcpy(p.type, type); strcpy(p.alt, alt); strcpy(p.dist, dist);
  return p;
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  fakeQr();
  static UiView base;
  // ── 1 · nearest ──
  UiView v = base;
  v.screen = UI_NEAREST;
  v.cls = CL_WIDE; v.track = 300; v.climb = 1;
  strcpy(v.callsign, "QFA81"); strcpy(v.route, "SYD \xE2\x80\x94 SIN"); v.routeKnown = true;
  strcpy(v.line3, "QANTAS \xC2\xB7 A330-300"); strcpy(v.alt, "37000");
  strcpy(v.distNum, "12"); strcpy(v.dir, "NE");
  shot(v, "01a_nearest_widebody");
  UiView n = v;
  v.cls = CL_HELI; v.track = 0; v.climb = -1; v.low = true; v.routeKnown = false;
  strcpy(v.callsign, "RSCU22"); strcpy(v.route, "LOCAL FLIGHT"); strcpy(v.line3, "AIR AMBULANCE \xC2\xB7 AW139");
  strcpy(v.alt, "1500"); strcpy(v.distNum, "3"); strcpy(v.dir, "NW");
  shot(v, "01b_nearest_helicopter");
  // ── 2 · radar ──
  v = n;
  v.screen = UI_RADAR;
  v.planes[0] = P(CL_WIDE, 300, "QFA81", "A330-300", "FL370", "12", 8.5f, 8.5f);
  v.planes[1] = P(CL_NARROW, 120, "JST514", "A320", "FL120", "17", -13.8f, 15.1f);
  v.planes[2] = P(CL_NARROW, 200, "VOZ1", "B738", "FL200", "20", -3.4f, 20.6f);
  v.planes[3] = P(CL_PROP, 60, "RXA6741", "SAAB 340", "9500", "21", -18.6f, 5.7f);
  v.planes[4] = P(CL_NARROW, 250, "QLK", "DH8D", "8000", "21", 19.5f, 5.0f);
  v.planeCount = 5; v.nearestIdx = 0;
  shot(v, "02_radar", 100000 - 0);
  // ── 3 · list ──
  v.screen = UI_LIST;
  v.rows[0] = P(CL_WIDE, 0, "QFA81", "A330-300", "FL370", "12", 0, 0);
  v.rows[1] = P(CL_NARROW, 0, "JST514", "A320", "FL120", "17", 0, 0);
  v.rows[2] = P(CL_PROP, 0, "RXA6741", "SAAB 340", "9500", "21", 0, 0);
  v.rowCount = 3; v.sel = 0; v.first = 0; v.count = 9;
  shot(v, "03_list");
  // ── 4 · detail ──
  v = n;
  v.screen = UI_DETAIL;
  strcpy(v.airline, "QANTAS"); strcpy(v.status, "ON TIME");
  strcpy(v.from, "SYD"); strcpy(v.to, "SIN"); strcpy(v.fromCity, "SYDNEY"); strcpy(v.toCity, "SINGAPORE");
  v.progress = 52 / 156.0f;
  v.page = 0; shot(v, "04_1_detail_flight");
  strcpy(v.speed, "486"); strcpy(v.hdg, "300\xC2\xB0"); strcpy(v.vs, "+1200 FPM"); strcpy(v.sqk, "3021");
  v.page = 1; shot(v, "04_2_detail_data");
  strcpy(v.typeName, "AIRBUS A330-300"); strcpy(v.seats, "277"); strcpy(v.rangeKm, "11,750"); strcpy(v.year, "1992");
  strcpy(v.fun, "Crosses oceans on two engines");
  v.page = 2; shot(v, "04_3_detail_type");
  strcpy(v.reg, "VH-QPK"); v.qr = qr; v.qrSize = 29;
  v.page = 3; shot(v, "04_4_detail_registration");
  // ── 5 · stats ──
  v = base;
  v.screen = UI_STATS;
  v.total = 128;
  const char *tn[5] = {"A320", "737", "A330", "787", "DASH 8"};
  int tc[5] = {34, 29, 18, 12, 9};
  for (int i = 0; i < 5; i++) { strcpy(v.topName[i], tn[i]); v.topCount[i] = tc[i]; }
  v.topN = 5;
  v.page = 0; shot(v, "05_1_stats_top5");
  v.classCount[CL_NARROW] = 63; v.classCount[CL_WIDE] = 34; v.classCount[CL_PROP] = 15; v.classCount[CL_HELI] = 6;
  v.classCount[CL_BIZ] = 5; v.classCount[CL_LIGHT] = 3; v.classCount[CL_CARGO] = 2;
  v.page = 1; shot(v, "05_2_stats_class");
  strcpy(v.recVal[0], "41000"); strcpy(v.recUnit[0], "FT"); strcpy(v.recSub[0], "SIA231 \xC2\xB7 787");
  strcpy(v.recVal[1], "598"); strcpy(v.recUnit[1], "KT"); strcpy(v.recSub[1], "QFA1 \xC2\xB7 A380");
  strcpy(v.recVal[2], "1.8"); strcpy(v.recUnit[2], "KM"); strcpy(v.recSub[2], "HEMS2 \xC2\xB7 HELI");
  v.page = 2; shot(v, "05_3_stats_records");
  int h[24] = {1, 0, 0, 0, 1, 4, 9, 13, 12, 10, 9, 8, 9, 8, 8, 10, 14, 17, 18, 13, 10, 6, 4, 3};
  for (int i = 0; i < 24; i++) v.hist[i] = h[i] * 14 / 18;
  v.hist[18] = 14;
  v.busiest = 18;
  v.page = 3; shot(v, "05_4_stats_24h");
  // ── 6 · alerts ──
  v = n;
  v.screen = UI_OVERHEAD;
  strcpy(v.line3, "QFA81 \xC2\xB7 A330"); strcpy(v.distNum, "2.1"); strcpy(v.alt, "4500 FT"); v.climb = -1;
  v.alertAt = 0;
  shot(v, "06a_alert_overhead", 3000);
  v = n;
  v.screen = UI_RARE;
  v.cls = CL_SUPER;
  strcpy(v.callsign, "QFA1"); strcpy(v.typeName, "AIRBUS A380"); strcpy(v.fun, "Largest airliner flying");
  strcpy(v.distNum, "18"); strcpy(v.dir, "SW");
  shot(v, "06b_alert_rare");
  // ── 7 · empty ──
  v = base;
  v.screen = UI_EMPTY;
  strcpy(v.line, "RANGE 25 KM"); strcpy(v.corner, "NEXT CHECK 0:20"); strcpy(v.sub, "NO PLANES NEARBY");
  shot(v, "07_empty_sky", 0);
  // ── 8 · refreshing, offline ──
  v = n;
  v.badge = BADGE_SYNC;
  shot(v, "08a_refreshing", 250);
  v.badge = BADGE_OFFLINE; v.dim = true;
  strcpy(v.badgeText, "OFFLINE \xC2\xB7 4 MIN");
  shot(v, "08b_offline");
  // ── 9 · first use ──
  v = base;
  v.screen = UI_SETUP;
  v.qr = qr; v.qrSize = 25;
  strcpy(v.title, "SET YOUR SKY"); strcpy(v.sub, "Scan to set location & range"); strcpy(v.line, "WI-FI \xC2\xB7 JOGDECK-SETUP");
  shot(v, "09_first_use");
  // ── 11 · menu ──
  v = base;
  v.screen = UI_MENU;
  static const char *items[4] = {"PHONE SETUP", "SHOW", "ALERT SOUND", "APPS"};
  static const char *vals[4] = {"QR", "ALL", "ON", "OPEN"};
  v.items = items; v.values = vals; v.itemCount = 4; v.sel = 1;
  shot(v, "11_menu");
  // ── extra: not in the design ──
  v = base;
  v.screen = UI_WAIT;
  strcpy(v.title, "LOOKING UP"); strcpy(v.line, "RANGE 25 KM"); strcpy(v.sub, "ASKING ADSB.LOL");
  shot(v, "x_wait");
  v = base;
  v.screen = UI_ABOUT;
  strcpy(v.title, "SKYSPOTTER 1.0.0");
  strcpy(v.sub, "Positions: adsb.lol, ODbL 1.0  \xC2\xB7  Routes: adsbdb.com");
  strcpy(v.line, "Type facts written by Lonely Binary");
  shot(v, "x_about");
  return 0;
}
