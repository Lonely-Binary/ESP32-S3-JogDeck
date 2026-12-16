// Render every NetScope screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/ns_preview && /tmp/ns_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens
// (01_menu_wifi-scan ... 17c_phone-setup), with the design's invented sample data
// (no real networks, devices or addresses), so the two can be compared side by
// side (tools/compare.py).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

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
    uint8_t px[3] = {(uint8_t)(((c >> 11) & 31) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}
static UiView V;
static void shot(const char *name, uint32_t t) {
  uiDraw(fb, V, t);
  save(name);
}
static void reset() { V = UiView(); }
static void cp(char *d, const char *s) { strcpy(d, s); }

// the prototype's random numbers (so the curves match)
struct Rnd {
  uint32_t s;
  explicit Rnd(uint32_t seed) : s(seed) {}
  double operator()() { s = s * 1664525u + 1013904223u; return s / 4294967296.0; }
};
static double ease(double x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return 1 - pow(1 - x, 3); }

struct Net { const char *n; int d, ch; const char *e, *mac; };
static const Net NETS[] = {
    {"HOME-5A2C", -42, 6, "WPA2", "3A:7F:21:C4:90:1B"}, {"HOME-GUEST", -45, 6, "WPA3", "3A:7F:21:C4:90:1C"},
    {"Flat_3B", -57, 1, "WPA2", "9E:04:B2:11:7D:52"},   {"Cafe_Free", -63, 1, "OPEN", "D2:6A:0F:38:E1:09"},
    {"Studio-Net", -66, 6, "WPA3", "72:C8:55:9A:03:E4"}, {"OldPrinter", -70, 3, "WEP", "1C:B0:7E:42:66:A8"},
    {"Neighbor2G", -73, 6, "WPA2", "A4:2D:91:0C:5F:37"}, {"Lab_Mesh", -74, 1, "WPA2", "5E:13:C7:84:29:B0"},
    {"Garden-Ext", -76, 4, "WPA2", "C6:88:3A:E2:17:4D"}, {"Unit12", -78, 6, "WPA2", "0A:F5:62:9B:D3:21"},
    {"Shop-POS", -80, 2, "WPA2", "E8:41:0D:76:BA:5C"},   {"Car-Hotspot", -81, 11, "WPA2", "36:9C:E4:05:28:F1"},
    {"Library", -84, 7, "WPA3", "8B:27:51:CF:90:6E"},    {"TestAP", -86, 5, "OPEN", "42:DA:16:B3:7A:08"},
    {"Office-2", -88, 1, "WPA2", "F0:5B:98:21:4C:E3"},   {"Flat_7A", -90, 13, "WPA2", "6D:A3:0E:57:B9:12"}};
static const int NN = 16;
struct Dev { const char *n; int ip; const char *v, *mac, *seen; bool nw; };
static const Dev DEVS[] = {
    {"Living Room TV", 23, "LUMEN", "3C:9A:17:42:B8:05", "41 d", 0}, {"Unknown", 77, "KESTREL", "92:4E:D1:0B:6C:3A", "just now", 1},
    {"Desk Laptop", 12, "ORBIT", "B4:61:2C:E9:07:D8", "120 d", 0},   {"Kitchen Speaker", 41, "NOVA", "58:0F:A3:71:9E:24", "64 d", 0},
    {"Garage Cam", 54, "KESTREL", "92:4E:D1:5A:13:F0", "18 d", 0},   {"Phone \xC2\xB7 Mei", 31, "ORBIT", "B4:61:2C:0D:88:41", "120 d", 0},
    {"Phone \xC2\xB7 Sam", 32, "PIXELA", "1E:C2:7B:93:40:AA", "98 d", 0}, {"Unknown", 88, "NOVA", "58:0F:A3:E2:31:7C", "2 h", 1},
    {"Thermostat", 60, "LUMEN", "3C:9A:17:0E:5D:96", "200 d", 0},    {"Game Console", 44, "ORBIT", "B4:61:2C:7F:A2:13", "75 d", 0},
    {"Printer", 9, "NOVA", "58:0F:A3:44:C6:0B", "300 d", 0},         {"Smart Plug", 66, "KESTREL", "92:4E:D1:B7:29:E5", "33 d", 0},
    {"Tablet", 27, "PIXELA", "1E:C2:7B:5D:F1:62", "50 d", 0},        {"Router", 1, "LUMEN", "3C:9A:17:00:00:01", "400 d", 0}};
static const int ND = 14;
static UiRow rows[UI_MAX_ROWS];

static void netRow(UiRow &r, const Net &n) {
  r = UiRow();
  cp(r.name, n.n);
  snprintf(r.right, sizeof r.right, "%d", n.d);
  r.dbm = n.d;
  r.icon = IC_NONE;
  r.bad = !strcmp(n.e, "OPEN") || !strcmp(n.e, "WEP");
}
static void wifiList(int sel) {
  reset();
  V.screen = UI_WIFI;
  cp(V.header, "16 NETS \xC2\xB7 2 HIDDEN");
  rows[0] = UiRow();
  rows[0].sortRow = true;
  cp(rows[0].name, "SORT: SIGNAL");
  for (int i = 0; i < NN; i++) netRow(rows[i + 1], NETS[i]);
  V.rows = rows; V.rowCount = NN + 1; V.sel = sel;
  if (sel == 0) { cp(V.line2, "NOW: BY SIGNAL"); cp(V.line3, "PRESS: BY NAME"); return; }
  const Net &n = NETS[sel - 1];
  cp(V.title, n.n); V.dbm = n.d; V.channel = n.ch; cp(V.enc, n.e);
  V.encBad = !strcmp(n.e, "OPEN") || !strcmp(n.e, "WEP");
  cp(V.badNote, !strcmp(n.e, "OPEN") ? "NO PASSWORD \xC2\xB7 CARE" : "OLD LOCK \xC2\xB7 NOT SAFE");
  cp(V.line3, "PRESS FOR DETAILS");
}
static void menu(int sel, bool settings) {
  reset();
  V.screen = UI_MENU;
  static const char *G[4] = {"WI-FI", "MY NETWORK", "BLUETOOTH", "EXTRAS"};
  static const char *N[12] = {"WIFI SCAN", "CHANNELS", "SIGNAL HUNT", "WHO'S ON", "NEW DEVICE ALERT", "HEALTH", "OUTAGE LOG",
                              "PORT CHECK", "BLE SCAN", "TRACKER CHECK", "FIND IT", "GUEST QR"};
  static const char *S[12] = {"networks around you", "find the quietest channel", "walk toward the router",
                              "devices on your Wi-Fi", "know when someone joins", "ping, loss and DNS",
                              "every drop, day and night", "spot risky open ports", "bluetooth around you",
                              "is a tag following you?", "locate your own earbuds", "scan to join guest Wi-Fi"};
  if (settings) {
    static const char *SN[3] = {"PHONE SETUP", "SOUND: ON", "APPS"};
    static const char *SS[3] = {"Wi-Fi, guest QR, names", "beeps and alert tone", "back to all JogDeck apps"};
    static const uint8_t SI[3] = {IC_PHONE, IC_SOUND, IC_APPS};
    snprintf(V.header, sizeof V.header, "SETTINGS  %d/3", sel + 1);
    cp(V.title, SN[sel]); cp(V.line2, SS[sel]); V.icon = SI[sel];
    V.angles = UI_SET_A; V.groups = UI_SET_G; V.dots = 3; V.sel = sel; V.sweep = UI_SET_A[sel];
    return;
  }
  snprintf(V.header, sizeof V.header, "%s  %02d/12", G[UI_MENU_G[sel]], sel + 1);
  cp(V.title, N[sel]); cp(V.line2, S[sel]); V.icon = sel;
  V.angles = UI_MENU_A; V.groups = UI_MENU_G; V.dots = 12; V.sel = sel; V.sweep = UI_MENU_A[sel];
}
static void blipsFor(int n) {
  Rnd r(7);
  V.blipCount = n;
  for (int i = 0; i < n; i++) {
    int a = (int)floor(r() * 360), rr = 8 + (int)floor(r() * 22);
    V.blips[i] = {(int16_t)a, (uint8_t)rr, DEVS[i].nw, DEVS[i].nw ? (uint32_t)C_HOT : (uint32_t)C_AMB};
  }
}
static void devRow(UiRow &r, const Dev &d) {
  r = UiRow();
  cp(r.name, d.n);
  snprintf(r.right, sizeof r.right, ".%d", d.ip);
  snprintf(r.sub, sizeof r.sub, ".%d \xC2\xB7 %s", d.ip, d.v);
  r.isNew = d.nw;
  r.icon = IC_NONE;
}
static void message(uint8_t ic, uint32_t icol, int ix, int x) {
  reset();
  V.screen = UI_MESSAGE;
  V.msgIcon = ic; V.msgIconCol = icol; V.msgIconX = ix; V.msgX = x;
}
static void healthData(const char *mode) {
  Rnd r(!strcmp(mode, "down") ? 3 : !strcmp(mode, "slow") ? 5 : 9);
  for (int i = 0; i < 60; i++) {
    double v = !strcmp(mode, "slow") ? 140 + r() * 160 : 16 + r() * 14;
    if (!strcmp(mode, "ok") && i == 37) v = 70;
    if (!strcmp(mode, "down") && i >= 42) { V.lat[i] = -1; continue; }
    if (!strcmp(mode, "down") && i > 34) v = 90 + r() * 200;
    V.lat[i] = (int16_t)lround(v);
  }
}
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

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  fakeQr();
  // ── 1 · menu ──
  menu(0, false); shot("01_menu_wifi-scan", 300);
  menu(3, false); shot("01b_menu_whos-on", 300);
  menu(4, false); shot("01c_menu_new-device-alert", 300);
  menu(11, false); shot("01d_menu_guest-qr", 300);
  // ── 2 · WIFI SCAN ──
  wifiList(1); shot("02_wifi-scan_list", 0);
  wifiList(6); shot("02b_wifi-scan_open-network", 0);
  wifiList(0); shot("02c_wifi-scan_sort-row", 0);
  {
    reset();
    V.screen = UI_WIFI; V.scanning = true;
    double p = 1300 / 2400.0;
    int found = (int)floor(ease(p) * NN);
    cp(V.header, "SCANNING 2.4 GHz"); cp(V.title, "SCANNING");
    snprintf(V.line2, sizeof V.line2, "%02d FOUND", found);
    V.progress = (float)p;
    for (int k = 0; k < 4; k++) netRow(rows[k], NETS[found - 4 + k]);
    V.rows = rows; V.rowCount = 4;
    shot("02d_wifi-scan_scanning", 1300);
  }
  // ── 3 · network detail ──
  {
    reset();
    V.screen = UI_NETDETAIL;
    const Net &n = NETS[0];
    cp(V.title, n.n); V.dbm = n.d; cp(V.mac, n.mac); V.channel = n.ch; cp(V.enc, n.e);
    Rnd r(n.mac[0] * 7);
    double v = n.d;
    for (int i = 0; i < 139; i++) { v += (r() - 0.5) * 6; v = v * 0.85 + n.d * 0.15; V.curve[i] = (int8_t)lround(v); }
    // the design's curve is fractional: keep the shape by drawing the rounded values
    shot("03_network-detail", 0);
  }
  // ── 4 · channels ──
  {
    reset();
    V.screen = UI_CHANNELS;
    double score[14] = {0};
    for (int i = 0; i < NN; i++) {
      double p = pow(10, (NETS[i].d + 100) / 20.0);
      for (int c = 1; c <= 13; c++) { int dd = abs(c - NETS[i].ch); if (dd < 4) score[c] += p * (1 - dd / 4.0); }
      int c = NETS[i].ch;
      if (V.chanN[c] < 8) V.chan[c][V.chanN[c]] = (int8_t)NETS[i].d;
      V.chanN[c]++;
    }
    int best = 1;
    for (int c : {1, 6, 11}) if (score[c] < score[best]) best = c;
    V.best = best; V.progress = 1;
    shot("04_channels", 0);
  }
  // ── 5 · signal hunt ──
  reset();
  V.screen = UI_HUNT; cp(V.header, "HUNT \xC2\xB7 HOME-5A2C"); V.dbm = -58; V.peak = -51;
  cp(V.line2, "dBm   PEAK -51"); cp(V.line3, "6 BEEPS/S"); V.beepOn = true;
  shot("05_signal-hunt", 200);
  // ── 6 · WHO'S ON ──
  reset();
  V.screen = UI_WHOSON;
  for (int i = 0; i < ND; i++) devRow(rows[i], DEVS[i]);
  V.rows = rows; V.rowCount = ND; V.sel = 1; V.count = ND; V.newCount = 2; V.sweep = 96;
  blipsFor(ND);
  shot("06_whos-on_list", 800);
  reset();
  V.screen = UI_WHOSON;
  for (int k = 0; k < 12; k++) devRow(rows[k], DEVS[11 - k]);
  V.rows = rows; V.rowCount = 12; V.sel = 0; V.count = 12; V.newCount = 2; V.sweep = 0; V.slide = 4;
  blipsFor(12);
  shot("06b_whos-on_scanning", 0);
  reset();
  V.screen = UI_DEVDETAIL;
  cp(V.header, "DEVICE 01/14"); cp(V.title, "Living Room TV"); cp(V.line2, "192.168.1.23"); cp(V.mac, "3C:9A:17:42:B8:05");
  cp(V.line3, "LUMEN \xC2\xB7 first seen 41 d ago");
  shot("06c_device-detail", 0);
  // ── 7 · new device ──
  reset();
  V.screen = UI_WATCH; cp(V.header, "NEW DEVICE ALERT"); cp(V.title, "WATCHING");
  cp(V.line2, "12 KNOWN \xC2\xB7 LIGHT + SOUND ON"); cp(V.line3, "PRESS: TEST ALERT"); V.ping = true;
  shot("07_new-device_watching", 600);
  reset();
  V.screen = UI_ALERT; cp(V.title, "NEW DEVICE"); cp(V.line2, "Unknown \xC2\xB7 .77"); cp(V.line3, "KESTREL \xC2\xB7 just joined");
  shot("07b_new-device_alert", 100);
  message(IC_CHECK, C_OK, 4, 40);
  cp(V.title, "REMEMBERED"); V.titleCol = C_OK; V.line2Y = 46;
  cp(V.line2, ".77 is now a known device"); cp(V.line3, "RENAME IT IN PHONE SETUP");
  shot("07c_new-device_remembered", 0);
  // ── 8 · health ──
  const char *modes[3] = {"ok", "slow", "down"};
  const char *names[3] = {"08_health_ok", "08b_health_slow", "08c_health_down"};
  const char *l2[3] = {"ROUTER 3  NET 24 ms", "ROUTER 4  NET 212 ms", "ROUTER 3  NET -- ms"};
  const char *ls[3] = {"LOSS 0%", "LOSS 4%", "LOSS 100%"};
  for (int m = 0; m < 3; m++) {
    reset();
    V.screen = UI_HEALTH; V.verdict = m;
    cp(V.header, "HEALTH \xC2\xB7 LAST 60 s");
    cp(V.title, m == 0 ? "NETWORK OK" : m == 1 ? "SLOW" : "DOWN");
    V.titleFont = m == 0 ? F_B24 : F_B32;
    cp(V.line2, l2[m]); cp(V.loss, ls[m]);
    V.checks[0] = 1; V.checks[1] = V.checks[2] = m == 2 ? 0 : 1;
    healthData(modes[m]);
    shot(names[m], 0);
  }
  // ── 9 · outage log ──
  reset();
  V.screen = UI_OUTAGE; V.count = 3; cp(V.title, "OUTAGES TODAY"); cp(V.line2, "WEEK 7 \xC2\xB7 41 MIN DOWN");
  cp(V.header, "14:22 \xC2\xB7 6 MIN"); cp(V.line3, "3 OF 3");
  V.segs[0] = {130, 134}; V.segs[1] = {580, 582}; V.segs[2] = {862, 868}; V.segCount = 3; V.segSel = 2;
  V.nowMin = 1110; V.fromMin = 0;
  shot("09_outage-log", 0);
  // ── 10 · port check ──
  reset();
  V.screen = UI_PICK; cp(V.header, "PICK A DEVICE");
  for (int i = 0; i < ND; i++) { devRow(rows[i], DEVS[i]); }
  V.rows = rows; V.rowCount = ND; V.sel = 4;
  cp(V.title, "Garage Cam"); cp(V.line2, "192.168.1.54"); cp(V.line3, "PRESS: START");
  shot("10_port-check_pick", 0);
  UiPort P[8] = {{23, 1, true}, {80, 1, false}, {443, 1, false}, {554, 1, false}, {22, 2, false}, {1900, 2, false}, {8080, 2, false}, {3389, 2, false}};
  reset();
  V.screen = UI_PORTS; V.running = true; cp(V.header, "PORT CHECK \xC2\xB7 Garage Cam");
  cp(V.title, "CHECKING"); cp(V.line2, "3 OF 8 PORTS");
  for (int i = 0; i < 8; i++) { V.ports[i] = P[i]; if (i >= 3) V.ports[i].state = 0; }
  V.portCount = 8; V.portsDone = 3;
  shot("10b_port-check_running", 0);
  reset();
  V.screen = UI_PORTS; cp(V.header, "PORT CHECK \xC2\xB7 Garage Cam .54");
  cp(V.title, "TELNET OPEN"); V.titleCol = C_RED; cp(V.line2, "TURN IT OFF IN THE CAMERA APP");
  cp(V.line3, "1 RISKY \xC2\xB7 4 OPEN \xC2\xB7 8 CHECKED");
  for (int i = 0; i < 8; i++) V.ports[i] = P[i];
  V.portCount = 8;
  shot("10c_port-check_risky", 0);
  V.ports[0].state = 2;
  cp(V.header, "PORT CHECK \xC2\xB7 Desk Laptop .12");
  cp(V.title, "ALL CLEAR"); V.titleCol = C_OK; cp(V.line2, "NO RISKY PORTS FOUND");
  cp(V.line3, "3 OPEN \xC2\xB7 8 CHECKED");
  shot("10d_port-check_clear", 0);
  // ── 11 · BLE ──
  {
    reset();
    V.screen = UI_BLE; V.count = 37; cp(V.crowd, "~12");
    struct B { const char *n; uint8_t t; int d; } BL[9] = {{"Fit Band 4", BT_WATCH, -52}, {"Unnamed", BT_PHONE, -58},
        {"My Earbuds", BT_HEAD, -61}, {"Unnamed", BT_TAG, -66}, {"Shop Beacon", BT_BEACON, -70}, {"Unnamed", BT_UNKNOWN, -72},
        {"Car Kit", BT_HEAD, -77}, {"Unnamed", BT_WATCH, -81}, {"Unnamed", BT_PHONE, -84}};
    static const char *TN[6] = {"HEADPHONES", "WATCH", "PHONE", "TRACKER", "BEACON", "UNKNOWN"};
    for (int i = 0; i < 9; i++) {
      rows[i] = UiRow();
      cp(rows[i].name, BL[i].n); rows[i].icon = BL[i].t;
      snprintf(rows[i].right, sizeof rows[i].right, "%d", BL[i].d);
      snprintf(rows[i].sub, sizeof rows[i].sub, "%s \xC2\xB7 %d dBm", TN[BL[i].t], BL[i].d);
      rows[i].hot = BL[i].t == BT_TAG;
    }
    V.rows = rows; V.rowCount = 9; V.sel = 3;
    shot("11_ble-scan", 0);
  }
  // ── 12 · tracker ──
  reset();
  V.screen = UI_TRACKSCAN; V.elapsed = 462; V.total = 1200;
  V.blips[0] = {40, 18, false, C_DIM}; V.blips[1] = {200, 24, false, C_DIM}; V.blips[2] = {300, 10, false, C_DIM}; V.blipCount = 3;
  cp(V.header, "TRACKER CHECK"); cp(V.title, "CHECKING"); cp(V.line2, "07:42 / 20:00"); cp(V.line3, "3 passed by, none stayed");
  shot("12_tracker_checking", 700);
  message(IC_SHIELD, C_OK, 8, 48);
  cp(V.header, "TRACKER CHECK \xC2\xB7 20 MIN"); cp(V.title, "NO TRACKERS"); V.titleCol = C_OK;
  cp(V.line2, "FOLLOWING YOU"); V.line2Font = F_B14; V.line2Y = 42; V.line2Col = C_OK;
  cp(V.line3, "4 tags passed by and left");
  shot("12b_tracker_safe", 0);
  message(IC_TAG, C_AMB, 8, 48);
  cp(V.header, "TRACKER CHECK \xC2\xB7 20 MIN"); cp(V.title, "1 TRACKER");
  cp(V.line2, "SEEN FOR 18 MIN"); V.line2Font = F_B14; V.line2Y = 42; V.line2Col = C_AMB;
  cp(V.line3, "PRESS: WHAT TO DO"); V.ping = true;
  shot("12c_tracker_found", 300);
  reset();
  V.screen = UI_STEPS; cp(V.header, "WHAT TO DO  1/3"); cp(V.title, "Check bags, pockets"); cp(V.line2, "and your car.");
  cp(V.line3, "DOWN: NEXT STEP"); V.sel = 0; V.count = 3;
  shot("12d_tracker_steps", 0);
  // ── 13 · find it ──
  {
    reset();
    V.screen = UI_PICK; cp(V.header, "FIND IT \xC2\xB7 MY DEVICES");
    const char *mn[3] = {"My Earbuds", "Fit Band 4", "Keys Tag"};
    uint8_t mt[3] = {BT_HEAD, BT_WATCH, BT_TAG};
    for (int i = 0; i < 3; i++) { rows[i] = UiRow(); cp(rows[i].name, mn[i]); rows[i].icon = mt[i]; }
    V.rows = rows; V.rowCount = 3; V.sel = 0;
    cp(V.title, "My Earbuds"); cp(V.line2, "HEADPHONES"); cp(V.line3, "PRESS: START");
    shot("13_find-it_pick", 0);
    reset();
    V.screen = UI_FIND; cp(V.header, "FIND IT \xC2\xB7 My Earbuds"); V.dbm = -61; V.level = (-61 + 90) / 55.0f;
    cp(V.word, "WARMER"); cp(V.line3, "6 BEEPS/S"); cp(V.line2, "PEAK -55"); V.beepOn = false;
    shot("13b_find-it", 100);
  }
  // ── 14 · guest QR ──
  reset();
  V.screen = UI_GUEST; cp(V.header, "GUEST WI-FI"); cp(V.title, "HOME-GUEST"); cp(V.line2, "SCAN TO JOIN");
  cp(V.line3, "password set in phone setup"); V.qr = qr; V.qrSize = 29;
  shot("14_guest-qr", 0);
  // ── 15 · no Wi-Fi ──
  message(IC_WIFIOFF, C_DIM, 4, 40);
  cp(V.header, "MY NETWORK"); cp(V.title, "NOT ON WI-FI"); cp(V.line2, "Add your Wi-Fi in phone setup");
  cp(V.line3, "MENU \xE2\x86\x92 HOLD \xE2\x86\x92 PHONE SETUP");
  shot("15_no-wifi", 0);
  // ── 17 · long-press menu ──
  menu(0, true); shot("17_long-press-menu", 300);
  menu(1, true); shot("17b_long-press-menu_sound", 300);
  message(IC_PHONE, C_AMB, 4, 40);
  cp(V.header, "PHONE SETUP \xC2\xB7 JOIN WI-FI"); cp(V.title, "JOGDECK-5A2C"); cp(V.line2, "then open 192.168.4.1");
  cp(V.line3, "HOLD: DONE");
  shot("17c_phone-setup", 0);
  return 0;
}
