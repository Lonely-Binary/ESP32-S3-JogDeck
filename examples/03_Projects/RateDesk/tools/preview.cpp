// Render every RateDesk screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp Ui.cpp -o /tmp/rate_preview && /tmp/rate_preview out/
//
// Writes one .ppm per screen (284 x 76), with the design's sample numbers:
// 1 AUD = 4.7312 CNY. Frames of the motion are written as <name>_NNN.ppm.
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
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t px[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}
// draw at t, after drawing the same view a while before (so the motion has settled)
static void shot(RateView &v, const char *name, uint32_t &t, uint32_t settle = 3000) {
  uiDraw(fb, v, t);
  t += settle;
  uiDraw(fb, v, t);
  save(name);
  t += 100;
}
static void fakeQr(int seed) {           // stands in for settings.drawQr() at (1, 1)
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
          for (int i = 0; i < 2; i++) fb[(8 + y * 2 + j) * UI_W + 8 + x * 2 + i] = 0x0841;
    }
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  uint32_t t = 1000;
  static RateView v;
  v.have = true;
  v.rate = 4.7312f;
  v.dec = 4;
  v.change = 0.0213f;
  v.changePct = 0.45f;
  v.haveChange = true;
  strcpy(v.date, "14 DEC");
  const float R[4][3] = {{4.52f, 4.79f, 78}, {4.38f, 4.95f, 61}, {4.31f, 5.12f, 52}, {4.05f, 5.38f, 46}};
  for (int i = 0; i < 4; i++) { v.ranges[i].lo = R[i][0]; v.ranges[i].hi = R[i][1]; v.ranges[i].pct = (int)R[i][2]; v.ranges[i].ok = true; }

  // boot
  v.screen = UI_BOOT;
  v.bootStep = 0; v.bootProgress = 0.33f;
  uiDraw(fb, v, t); t += 120; uiDraw(fb, v, t); save("08a_boot_flapping"); t += 3000;
  shot(v, "08a_boot_wifi", t);
  v.bootStep = 1; v.bootProgress = 0.85f; strcpy(v.bootStatus, "14 DEC");
  uiSync(t);
  uiDraw(fb, v, t);
  for (int i = 0; i * 100 <= 1800; i++) {
    uiDraw(fb, v, t + i * 100);
    char nm[32]; snprintf(nm, sizeof nm, "08b_sync_%03d", i); save(nm);
  }
  uiDraw(fb, v, t + 1100); save("08b_boot_rates");
  t += 4000;
  v.bootStep = 0; v.bootFailed = true; v.bootProgress = 1; v.bootStatus[0] = 0;
  strcpy(v.bootDetail, "Can't join Home"); strcpy(v.bootKeys, "PRESS retry  HOLD new Wi-Fi  DOWN offline");
  shot(v, "08c_boot_failed", t);
  strcpy(v.bootDetail, "Can't find Home Wi-Fi");
  shot(v, "08c_boot_failed_long", t);
  v.bootStep = 1; strcpy(v.bootDetail, "no answer (-1)"); strcpy(v.bootKeys, "PRESS retry  DOWN offline");
  shot(v, "08c_boot_failed_rates", t);
  v.bootStep = 0;
  v.bootFailed = false; v.bootDetail[0] = v.bootKeys[0] = 0;

  // rate, the four ranges
  v.screen = UI_RATE;
  const char *names[] = {"02_rate_1Y", "02_rate_3Y", "02_rate_5Y", "02_rate_10Y"};
  for (int i = 0; i < 4; i++) { v.range = i; shot(v, names[i], t); }
  v.range = 0;
  // several currencies: the marker on the rule, sliding
  v.pairCount = 4; v.pairIdx = 0; shot(v, "02m_pair_1of4", t);
  v.pairIdx = 1;
  for (int i = 0; i * 60 <= 240; i++) { uiDraw(fb, v, t + i * 60); char nm[32]; snprintf(nm, sizeof nm, "m_pair_%03d", i); save(nm); }
  t += 1000;
  v.pairIdx = 3; shot(v, "02m_pair_4of4", t);
  v.pairCount = 8; v.pairIdx = 5; shot(v, "02m_pair_6of8", t);
  v.pairCount = 4; v.pairIdx = 0;
  v.range = 0;
  shot(v, "01_rate_home", t);
  // range switch motion 1Y -> 3Y
  v.range = 1;
  for (int i = 0; i * 40 <= 480; i++) { uiDraw(fb, v, t + i * 40); char nm[32]; snprintf(nm, sizeof nm, "m_range_%03d", i); save(nm); }
  t += 2000; v.range = 0; shot(v, "01_rate_home", t);
  // flap: 4.7312 -> 4.7385
  v.rate = 4.7385f;
  uint32_t t0 = t;
  for (int i = 0; i * 20 <= 500; i++) { uiDraw(fb, v, t0 + i * 20); char nm[32]; snprintf(nm, sizeof nm, "m_flap_%03d", i); save(nm); }
  t += 3000; v.rate = 4.7312f; shot(v, "01_rate_home", t, 600);
  // colours: down day, green up
  v.rate = 4.6874f; v.change = -0.0225f; v.changePct = -0.48f;
  shot(v, "12_cn_down", t);
  v.redUp = false; shot(v, "12_west_down", t);
  v.rate = 4.7312f; v.change = 0.0213f; v.changePct = 0.45f;
  shot(v, "12_west_up", t);
  v.redUp = true;
  // offline
  v.offline = true; strcpy(v.date, "11 DEC");
  shot(v, "10_offline", t);
  v.offline = false; strcpy(v.date, "14 DEC");
  // celebrate
  v.screen = UI_CELEBRATE;
  v.rate = 4.8126f; v.change = 0.0814f; v.changePct = 1.72f; v.ranges[0].hi = 4.8126f;
  v.celebHigh = true; v.celebYears = 1;
  uiDraw(fb, v, t); uiDraw(fb, v, t + 300); save("03_new_high"); t += 4000;
  v.screen = UI_RATE; uiDraw(fb, v, t); t += 100;
  v.screen = UI_CELEBRATE;
  v.rate = 4.4603f; v.change = -0.0907f; v.changePct = -1.95f; v.ranges[0].hi = 4.79f; v.ranges[0].lo = 4.4603f;
  v.celebHigh = false;
  uiDraw(fb, v, t); uiDraw(fb, v, t + 300); save("03_new_low"); t += 4000;
  v.rate = 4.7312f; v.change = 0.0213f; v.changePct = 0.45f; v.ranges[0].lo = 4.52f;
  // convert
  v.screen = UI_CONVERT;
  v.amount = 1000; v.result = 1000 * 4.7312; strcpy(v.step, "1K");
  shot(v, "04_convert", t);
  v.amount = 50000; v.result = 50000 * 4.7312; strcpy(v.step, "10K");
  shot(v, "04_convert_long", t);
  strcpy(v.convFrom, "CNY"); strcpy(v.convTo, "AUD");
  v.amount = 5312; v.result = 5312 / 4.7312; strcpy(v.step, "1K");
  shot(v, "04_convert_rev", t);
  strcpy(v.convFrom, "AUD"); strcpy(v.convTo, "CNY");
  // trend
  static float series[2600];
  uint32_t a = 7;
  float x = 0;
  for (int i = 0; i < 2600; i++) {
    a = a * 1664525 + 1013904223;
    x += ((a >> 8) / 16777216.0f - 0.5f) * 0.02f + sinf(i / 2600.0f * 6.3f) * 0.001f;
    series[i] = x;
  }
  v.screen = UI_TREND;
  for (int r = 0; r < 4; r += 3) {
    int n = r == 0 ? 255 : 2560;
    float *s = series + 2600 - n;
    float mn = 1e9, mx = -1e9;
    for (int i = 0; i < n; i++) { if (s[i] < mn) mn = s[i]; if (s[i] > mx) mx = s[i]; }
    static float sc[2600];
    for (int i = 0; i < n; i++) sc[i] = R[r][0] + (s[i] - mn) / (mx - mn) * (R[r][1] - R[r][0]);
    sc[n - 1] = 4.7312f;
    v.range = r; v.trend = sc; v.trendN = n;
    v.ranges[r].lo = R[r][0]; v.ranges[r].hi = R[r][1];
    char nm[32]; snprintf(nm, sizeof nm, "05_trend_%dY", r == 0 ? 1 : 10);
    shot(v, nm, t);
    if (r == 3) { v.pairCount = 1; shot(v, "05_trend_10Y_single", t); v.pairCount = 4; }
    if (r == 0) for (int i = 0; i * 100 <= 700; i++) { v.range = 1; uiDraw(fb, v, t); v.range = 0; uiDraw(fb, v, t + 1 + i * 100); snprintf(nm, sizeof nm, "m_trend_%03d", i); save(nm); t += 2; }
  }
  v.range = 0;
  // alert
  v.screen = UI_ALERT;
  v.rate = 4.8126f;
  strcpy(v.target, "TARGET ≥ 4.8000");
  uiDraw(fb, v, t); uiDraw(fb, v, t + 150); save("06_alert"); t += 3000;
  v.rate = 4.7312f;
  // menu
  static const char *items[] = {"SWAP", "ALERT", "SOUND", "BRIGHTNESS", "UP COLOR", "UPDATE NOW", "PHONE SETTINGS", "APPS"};
  static const char *values[] = {"AUD → CNY", "AUD ≥ 4.8000", "MID", "80%", "RED UP", "ECB 14 DEC", "", ""};
  v.screen = UI_MENU; v.items = items; v.values = values; v.itemCount = 8; v.sel = 0;
  shot(v, "07_menu", t);
  v.sel = 1;
  for (int i = 0; i * 40 <= 200; i++) { uiDraw(fb, v, t + i * 40); char nm[32]; snprintf(nm, sizeof nm, "m_menu_%03d", i); save(nm); }
  t += 1000;
  v.sel = 3; shot(v, "07_menu_bright", t);
  v.sel = 1; shot(v, "07_menu_alert", t);
  v.sel = 6; shot(v, "07_menu_phone", t);
  // edit
  v.screen = UI_EDIT;
  strcpy(v.editText, "005,312.00"); v.editPos = 2; v.editDir = true; strcpy(v.editCode, "AUD"); strcpy(v.editTo, "CNY");
  shot(v, "07_exact", t);
  v.editPos = -1; shot(v, "07_exact_way", t);
  strcpy(v.editCode, "CNY"); strcpy(v.editTo, "AUD"); shot(v, "07_exact_way_cny", t);
  v.editDir = false; strcpy(v.editCode, "AUD");
  // options
  static const char *sound[] = {"OFF", "LOW", "MID", "HIGH"};
  v.screen = UI_OPTIONS; v.opts = sound; v.optCount = 4; v.optSel = 2; strcpy(v.optTitle, "SOUND"); v.optIcon = 0;
  shot(v, "07_sound", t);
  static const char *bright[] = {"10%", "25%", "50%", "75%", "100%"};
  v.opts = bright; v.optCount = 5; v.optSel = 3; strcpy(v.optTitle, "BRIGHT"); v.optIcon = 1;
  shot(v, "07_brightness", t);
  static const char *col[] = {"RED UP", "GREEN UP"};
  v.screen = UI_MENU; uiDraw(fb, v, t); t += 10; v.screen = UI_OPTIONS;
  v.opts = col; v.optCount = 2; v.optSel = 0; strcpy(v.optTitle, "UP COLOR"); v.optIcon = 3;
  shot(v, "07_upcolor", t);
  static const char *per[] = {"1Y", "3Y", "5Y", "10Y"};
  v.screen = UI_MENU; uiDraw(fb, v, t); t += 10; v.screen = UI_OPTIONS;
  v.opts = per; v.optCount = 4; v.optSel = 0; strcpy(v.optTitle, "PERIOD"); v.optIcon = 4;
  shot(v, "07_period", t);
  // setup and phone settings
  v.screen = UI_SETUP;
  strcpy(v.title, "JOIN WI-FI"); strcpy(v.sub, "JOGDECK-3F2A  ·  SCAN OR OPEN"); strcpy(v.addr, "192.168.4.1"); v.hint[0] = 0;
  uiDraw(fb, v, t); fakeQr(11); uiScanLine(fb, t + 700); save("09_setup"); t += 100;
  v.screen = UI_PHONE;
  strcpy(v.title, "PHONE SETTINGS"); strcpy(v.sub, "SCAN OR OPEN IN A BROWSER"); strcpy(v.addr, "192.168.1.42"); strcpy(v.hint, "HOLD = BACK");
  uiDraw(fb, v, t); fakeQr(29); uiScanLine(fb, t + 1400); save("09_phone"); t += 100;
  // small rates: 1K KRW
  v.screen = UI_RATE; strcpy(v.top, "KRW"); strcpy(v.bottom, "USD"); strcpy(v.unit, "1K");
  v.rate = 0.6812f; v.change = -0.0031f; v.changePct = -0.45f;
  for (int i = 0; i < 4; i++) { v.ranges[i].lo = 0.6512f; v.ranges[i].hi = 0.7801f; }
  shot(v, "13_rate_krw", t);
  strcpy(v.top, "EUR"); strcpy(v.bottom, "JPY"); strcpy(v.unit, "1");
  v.rate = 163.42f; v.dec = 2; v.change = 0.88f; v.changePct = 0.54f;
  for (int i = 0; i < 4; i++) { v.ranges[i].lo = 155.3f; v.ranges[i].hi = 175.9f; }
  shot(v, "13_rate_jpy", t);
  return 0;
}
