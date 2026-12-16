// Draw every MacDeck screen on a computer, with the design's sample data, to
// compare with the design's PNGs (tools/compare.py).
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp Ui.cpp -o /tmp/md_preview && /tmp/md_preview out/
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
    uint8_t px[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}
static void shot(const UiView &v, const char *name) { uiDraw(fb, v); save(name); }

static void sample(UiView &v) {
  strcpy(v.mac, "STUDIO MAC");
  v.awake = true;
  v.cpu = 37; v.memPct = 68; v.diskFree = 312; v.battery = 84;
  strcpy(v.netValue, "12"); strcpy(v.netUnit, "M");
  for (int i = 0; i < 16; i++) {
    v.hCpu[i] = 30 + (int)(40 * fabs(sin(i * 0.7))) ;
    v.hMem[i] = 60 + i;
    v.hDisk[i] = 88;
    v.hNet[i] = (i % 3 == 1) ? 60 : 20 + (i * 7) % 40;
    v.hBat[i] = 88;
  }
  v.cores = 14; v.pCount = 10; v.eCount = 4;
  const uint8_t P[10] = {82, 59, 91, 41, 68, 50, 32, 59, 18, 41}, E[4] = {18, 32, 9, 18};
  memcpy(v.pLoad, P, 10); memcpy(v.eLoad, E, 4);
  v.curveLen = UI_HIST;
  for (int i = 0; i < UI_HIST; i++) v.curve[i] = 30 + (int)(35 * (i / 60.0)) + (int)(14 * sin(i * 0.45));
  v.memPressure = 34;
  strcpy(v.memUsed, "21.4"); strcpy(v.memTotal, "/32G"); strcpy(v.swap, "SWAP 0.8G");
  strcpy(v.readSpeed, "420MB/s"); strcpy(v.writeSpeed, "86MB/s"); v.diskUsedPct = 62;
  v.hasExt = true; strcpy(v.extName, "EXT FIELD SSD"); strcpy(v.extFree, "640G"); v.extUsedPct = 36;
  strcpy(v.down, "12.4"); strcpy(v.up, "0.8MB/s");
  v.netLen = UI_HIST;
  for (int i = 0; i < UI_HIST; i++) {
    v.downCurve[i] = 4 + 8 * fabs(sin(i * 0.33));
    v.upCurve[i] = 0.5f + 0.3f * fabs(sin(i * 0.5));
  }
  v.rssi = -58; strcpy(v.total, "38.2GB");
  strcpy(v.health, "92%"); strcpy(v.cycles, "318"); strcpy(v.temp, "31\xC2\xB0" "C");
  for (int i = 0; i < A_COUNT; i++) { v.actOn[i] = false; v.allowed[i] = true; }
  strcpy(v.trashSize, "4.2GB"); strcpy(v.drives, "1 DRIVE");
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  static UiView v;
  sample(v);
  v.screen = UI_OVERVIEW; v.page = 0; shot(v, "overview");
  v.memLevel = 1; v.memPct = 84; shot(v, "overview_mem_yellow");
  v.memLevel = 2; v.memPct = 97; shot(v, "overview_mem_red");
  v.memLevel = 0; v.memPct = 68;
  v.screen = UI_CPU; v.page = 1; shot(v, "cpu");
  v.screen = UI_CPU_TOP;
  const char *cn[3] = {"RENDERKIT", "CODEBENCH", "TUNEHALL"}, *cvv[3] = {"61%", "24%", "9%"};
  int cb[3] = {100, 39, 15};
  for (int i = 0; i < 3; i++) { strcpy(v.rows[i].name, cn[i]); strcpy(v.rows[i].value, cvv[i]); v.rows[i].bar = cb[i]; }
  v.rowCount = 3; shot(v, "cpu_detail");
  v.screen = UI_MEMORY; v.page = 2; shot(v, "memory");
  v.memLevel = 1; v.memPressure = 66; strcpy(v.memUsed, "27.9"); shot(v, "memory_yellow");
  v.memLevel = 2; v.memPressure = 93; strcpy(v.memUsed, "31.2"); shot(v, "memory_red");
  v.memLevel = 0; v.memPressure = 34; strcpy(v.memUsed, "21.4");
  v.screen = UI_MEM_TOP;
  const char *mn[3] = {"RENDERKIT", "WEBSPHERE", "CODEBENCH"}, *mv[3] = {"8.2G", "4.6G", "2.1G"};
  int mb[3] = {100, 56, 26};
  for (int i = 0; i < 3; i++) { strcpy(v.rows[i].name, mn[i]); strcpy(v.rows[i].value, mv[i]); v.rows[i].bar = mb[i]; }
  shot(v, "memory_detail");
  v.screen = UI_DISK; v.page = 3; shot(v, "disk");
  v.screen = UI_NETWORK; v.page = 4; shot(v, "network");
  v.screen = UI_BATTERY; v.page = 5; v.charging = true; v.onPower = true; strcpy(v.batTime, "0:48 TO FULL"); v.battery = 84;
  shot(v, "battery_charging");
  v.charging = false; v.onPower = false; v.battery = 41; strcpy(v.batTime, "3:12 LEFT"); shot(v, "battery_discharging");
  v.battery = 84;
  v.screen = UI_CONTROLS; v.page = 6;
  struct { int a; bool on; const char *name; } C[] = {
    {A_AWAKE, false, "controls_awake_off"}, {A_AWAKE, true, "controls_awake_on"}, {A_MIC, false, "controls_mic_off"},
    {A_MIC, true, "controls_mic_on"}, {A_FOCUS, false, "controls_focus_off"}, {A_FOCUS, true, "controls_focus_on"},
    {A_LOCK, false, "controls_lock_off"}, {A_SCREEN, false, "controls_screen_off"}, {A_SNAP, false, "controls_snap_off"},
    {A_THEME, false, "controls_theme_off"}, {A_THEME, true, "controls_theme_on"}, {A_EJECT, false, "controls_eject_off"},
    {A_TRASH, false, "controls_trash_off"}};
  for (auto &c : C) {
    v.action = c.a;
    for (int i = 0; i < A_COUNT; i++) v.actOn[i] = false;
    v.actOn[c.a] = c.on;
    v.muted = c.a == A_MIC && c.on;
    shot(v, c.name);
  }
  v.muted = false;
  v.screen = UI_CONFIRM; v.action = A_TRASH; strcpy(v.trashSize, "4.2 GB"); shot(v, "confirm_trash");
  struct { int k; const char *big, *sub, *name; } AL[] = {
    {AL_DISK, "DISK NEARLY FULL", "MACINTOSH HD \xC2\xB7 23 GB LEFT (7%)", "alert_disk"},
    {AL_MEM, "MEMORY CRITICAL", "PRESSURE RED \xC2\xB7 SWAP 6.4 GB", "alert_memory"},
    {AL_BAT, "BATTERY LOW", "15% \xC2\xB7 ABOUT 0:38 LEFT", "alert_battery"},
    {AL_CPU, "CPU AT 100%", "RENDERKIT \xC2\xB7 FOR 5 MIN", "alert_cpu"},
    {AL_BACKUP, "NO BACKUP 7D", "LAST TIME MACHINE: 9 DEC", "alert_backup"}};
  v.screen = UI_ALERT;
  for (auto &a : AL) { v.alertKind = a.k; strcpy(v.alertBig, a.big); strcpy(v.alertSub, a.sub); shot(v, a.name); }
  v.screen = UI_FIRST; shot(v, "first_use");
  v.screen = UI_PAIR; strcpy(v.code, "4719"); v.pairPressed = true; shot(v, "pairing");
  v.screen = UI_ASLEEP; v.haveTime = true; v.hh = 23; v.mm = 47; strcpy(v.weekday, "WED"); strcpy(v.date, "16 DEC");
  shot(v, "mac_asleep");
  static const char *ITEMS[] = {"BRIGHTNESS", "SOUND", "ALERTS", "PAIRING", "PHONE SETTINGS", "APPS"};
  v.screen = UI_MENU; v.items = ITEMS; v.itemCount = 6; v.sel = 1;
  const char *vals[] = {"70%", "ON", "ON", "PAIRED", ">", ">"};
  for (int i = 0; i < 6; i++) v.values[i] = vals[i];
  shot(v, "menu");
  v.sel = 0; shot(v, "menu_0");
  return 0;
}
