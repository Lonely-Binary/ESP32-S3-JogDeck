// Save every screen of Weather as a picture, on a computer, without the board.
//
//   c++ -std=c++17 -I.. tools/preview.cpp ui.cpp -o /tmp/wx_preview && /tmp/wx_preview out/
//
// Writes one .ppm per screen (284 x 76), filled with the design's sample data.
#include <stdio.h>
#include <string.h>
#include <string>
#include "../ui.h"

static uint16_t fb[UI_W * UI_H];

static void save(const std::string &path) {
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

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "./";
  static Weather w;
  const float hT[24] = {18, 19, 19, 17, 16, 15, 14, 14, 13, 13, 12, 12, 11, 11, 11, 10, 10, 11, 12, 13, 15, 16, 17, 18};
  const uint8_t hP[24] = {10, 20, 45, 70, 65, 40, 25, 10, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 10, 10, 15};
  memcpy(w.hT, hT, sizeof hT); memcpy(w.hP, hP, sizeof hP);
  w.valid = true; w.temp = 23; w.feels = 25; w.code = 2; w.cond = C_PARTLY; w.day = true;
  w.humidity = 64; w.wind = 18; w.windDir = 225; w.uv = 7; w.sunrise = 5 * 60 + 38; w.sunset = 20 * 60 + 21;
  w.startHour = 12; w.updated = 11 * 60 + 40;
  const DayFc days[7] = {{0, 19, 11, C_PARTLY, 70}, {1, 22, 12, C_CLEAR, 5}, {2, 24, 14, C_CLEAR, 0}, {3, 17, 10, C_RAIN, 85},
                         {4, 15, 9, C_THUNDER, 60}, {5, 16, 8, C_PARTLY, 20}, {6, 20, 11, C_CLEAR, 0}};
  memcpy(w.days, days, sizeof days);

  UiState s;
  s.wx = &w; s.cities = 3;
  strcpy(s.city[0], "MELBOURNE"); strcpy(s.city[1], "TOKYO"); strcpy(s.city[2], "SAN FRANCISCO CA");
  s.screen = S_PAGES; s.qrDrawnByCaller = false;
  const uint32_t T = 100000;      // well after every transition
  auto shot = [&](const char *name, uint32_t t = T) { uiRender(fb, s, t); save(dir + name + ".ppm"); };

  const char *cn[] = {"clear", "partly", "overcast", "fog", "drizzle", "rain", "thunder", "snow", "sleet"};
  for (int c = 0; c < COND_COUNT; c++) {
    for (int n = 0; n < 2; n++) {
      s.forceCond = c; s.forceNight = n;
      char nm[64]; snprintf(nm, sizeof nm, "now_%s_%s", cn[c], n ? "night" : "day");
      shot(nm, T + (c == C_THUNDER ? 250 : 0));
    }
  }
  s.forceCond = -1; s.forceNight = -1;
  for (int p = 0; p < PAGE_COUNT; p++) { s.page = p; const char *pn[] = {"now", "hourly", "daily", "details"}; shot(pn[p]); }
  s.page = P_NOW;
  s.status = ST_UPDATING; s.statusAt = T - 750; shot("updating");
  s.status = ST_FAILED; shot("failed");
  s.status = ST_OK;
  s.clock12 = false; s.page = P_HOURLY; shot("hourly_24h"); s.page = P_DETAILS; shot("details_24h");
  s.page = P_NOW; shot("now_24h"); s.clock12 = true;
  s.fahrenheit = true; shot("now_fahrenheit"); s.page = P_DAILY; shot("daily_fahrenheit"); s.fahrenheit = false;
  s.page = P_NOW;
  s.cityIdx = 2; shot("now_long_city"); s.cityIdx = 0;
  // page change, frame by frame
  s.fromPage = P_NOW; s.page = P_HOURLY; s.slideDir = 1; s.slideAt = T;
  for (int k = 0; k < 4; k++) { char nm[32]; snprintf(nm, sizeof nm, "slide_%d", k); shot(nm, T + k * 50 + 10); }
  s.slideDir = 0; s.page = P_NOW;
  // menu
  s.screen = S_MENU; s.menuAt = T - 1000;
  s.menuIdx = 1; shot("menu_city");
  s.menuIdx = 0; shot("menu_city_on");
  s.menuIdx = 3; shot("menu_units");
  s.menuIdx = 4; shot("menu_settings");
  s.menuIdx = 5; shot("menu_apps");
  s.menuAt = T - 50; shot("menu_dim");
  // code screens
  s.screen = S_SETUP; strcpy(s.line1, "SET UP WI-FI"); strcpy(s.line2, "SCAN, OR JOIN \"JOGDECK-4F2A\""); shot("setup", T + 900);
  s.screen = S_SETTINGS; strcpy(s.line1, "SETTINGS"); strcpy(s.line2, "OPEN 192.168.1.247"); strcpy(s.line3, "OR JOGDECK.LOCAL"); shot("settings"); s.line3[0] = 0;
  s.screen = S_BOOT; strcpy(s.line1, "WEATHER"); strcpy(s.line2, "FINDING MELBOURNE"); shot("boot", T + 600);
  s.screen = S_NODATA; strcpy(s.line1, "NO WEATHER YET"); strcpy(s.line2, "CAN'T REACH THE SERVER"); shot("nodata");
  return 0;
}
