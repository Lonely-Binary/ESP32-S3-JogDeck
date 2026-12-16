// Render every Cosmos screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -Wall -I. tools/preview.cpp Ui.cpp Astro.cpp Facts.cpp Events.cpp -o /tmp/cosmos_preview
//   /tmp/cosmos_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens
// (01_Orrery-today ... 13_Main-menu), so the two can be compared side by side
// (tools/compare.py). The sky is drawn for Cairo, a public city.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>

#include "../Astro.h"
#include "../Events.h"
#include "../Facts.h"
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
  for (int y = 0; y < 33; y++)
    for (int x = 0; x < 33; x++) {
      bool fin = (x < 7 && y < 7) || (x >= 26 && y < 7) || (x < 7 && y >= 26);
      bool on;
      if (fin) {
        int fx = x >= 26 ? x - 26 : x, fy = y >= 26 ? y - 26 : y;
        on = fx == 0 || fx == 6 || fy == 0 || fy == 6 || (fx >= 2 && fx <= 4 && fy >= 2 && fy <= 4);
      } else { a = a * 1664525 + 1013904223; on = (a >> 24) < 123; }
      if (on)
        for (int j = 0; j < 2; j++)
          for (int i = 0; i < 2; i++) fb[(5 + y * 2 + j) * UI_W + 213 + x * 2 + i] = 0;
    }
}
static double utc(int y, int mo, int d, int h, int mi) {
  struct tm t = {};
  t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi;
  return (double)timegm(&t);
}
static void set(char *dst, size_t n, const char *s) { snprintf(dst, n, "%s", s); }
#define SET(f, s) set(f, sizeof f, s)

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  setenv("TZ", "EET-2", 1);   // Cairo
  tzset();
  const double LAT = 30.04, LON = 31.24;
  static UiView v;
  double today = utc(2026, 12, 16, 10, 0);

  // ── 1 Clock: the solar system in 3D (frames of the animation), then the birthday ──
  v.screen = UI_ORRERY;
  v.now = today + 37; v.orb = ORB_TODAY; v.speed = 2;
  SET(v.date1, "12:00:37"); SET(v.date2, "WED 16 DEC 2026");   // the time: hundredths come from v.now
  for (int i = 0; i < 6; i++) {
    for (uint32_t t = 1000u + i * 1500u - 1500u; t < 1000u + i * 1500u; t += 33) uiDraw(fb, v, t);   // run up to it
    char name[40];
    snprintf(name, sizeof name, "01_Clock-%d", i);
    v.now = today + 37 + i * 1.5;
    shot(v, name, 1000 + i * 1500);
  }
  v.speed = 0;
  SET(v.line3, "TODAY'S REAL PLACES");   // shown for a moment after a press
  shot(v, "01_Clock-still", 1000);
  v.line3[0] = 0;
  v.now = utc(1990, 7, 21, 10, 0); v.orb = ORB_BIRTHDAY;
  SET(v.date1, "JUL 21"); SET(v.date2, "1990"); SET(v.line3, "YOUR BIRTHDAY"); SET(v.line4, "13,297 DAYS AGO");
  shot(v, "01_Clock-birthday");
  v.line3[0] = v.line4[0] = 0;

  // ── 2 Sky ──
  v.screen = UI_SKY;
  v.lat = LAT; v.lon = LON;
  double night = argc > 2 ? atof(argv[2]) : utc(2026, 12, 16, 21, 30);
  v.now = night; v.heading = 180; v.layer = 1;
  shot(v, "04_Sky-looking-south-lines-names", 0);
  v.layer = 0;
  shot(v, "05a_Sky-stars-only", 0);
  v.layer = 2; v.heading = 152;
  shot(v, "05b_Sky-bright-star-names-Sirius-in-aim", 0);
  v.layer = 1; v.heading = 180; v.now = utc(2026, 12, 16, 10, 0);
  shot(v, "05c_Sky-daytime", 0);

  // ── 3 Planets ──
  v.screen = UI_CARD;
  int jc = cardOf(JUPITER);
  fillCard(v, jc, 0, today); shot(v, "06a_Jupiter-cover", 0);
  fillCard(v, jc, 1, today); shot(v, "06b_Jupiter-size", 0);
  fillCard(v, jc, 7, today); shot(v, "06c_Jupiter-weight", 0);
  fillCard(v, cardOf(EARTH), 0, today); shot(v, "07a_Earth-cover", 0);
  fillCard(v, cardOf(SATURN), 0, today); shot(v, "07b_Saturn-cover", 0);
  fillCard(v, cardOf(PLUTO), 0, today); shot(v, "07c_Pluto-cover", 0);
  for (int p = 0; p < CARD_PAGES; p++)      // every page of every card, for a look
    for (int c = 0; c < CARD_COUNT; c++) {
      char n[32];
      snprintf(n, sizeof n, "card_%02d_%d", c, p);
      fillCard(v, c, p, today);
      shot(v, n, 0);
    }

  const Question &q = quizQuestion(0);
  v.screen = UI_QUIZ;
  SET(v.question, q.q); SET(v.answer, q.choice[1]); v.answerBody = q.body[1];
  SET(v.answerIndex, "2 / 4"); v.streak = 3;
  shot(v, "08a_Quiz-question");
  v.screen = UI_QUIZ_RESULT; v.correct = true; v.streak = 4; SET(v.resultLine, q.why); v.resultAt = 0;
  shot(v, "08b_Quiz-correct", 300);
  v.correct = false; v.streak = 0;
  shot(v, "08c_Quiz-wrong", 300);

  // ── 4 Events ──
  static Event ev[40];
  double from = utc(2026, 12, 16, 22, 0);
  int n = buildEvents(from, LAT, LON, ev, 40);
  printf("%d events\n", n);
  for (int i = 0; i < n; i++) {
    time_t t = (time_t)ev[i].t;
    char d[32];
    strftime(d, sizeof d, "%Y-%m-%d %H:%M", localtime(&t));
    printf("  %s %-28s vis %d amount %.2f\n", d, eventName(ev[i]), ev[i].visible, ev[i].amount);
  }
  int quad = -1, sol = -1;
  for (int i = 0; i < n; i++) {
    if (ev[i].kind == EV_METEOR && !strcmp(eventName(ev[i]), "Quadrantids")) quad = i;
    if (ev[i].kind == EV_SOLAR && ev[i].visible && sol < 0) sol = i;
  }
  if (quad >= 0) {
    v.screen = UI_EVENTS; v.evIndex = quad; v.evCount = n;
    eventListView(ev[quad], from, v);
    shot(v, "09_Events-list");
    v.screen = UI_EVENT;
    eventDetailView(ev[quad], from, 0, v);
    shot(v, "10a_Detail-meteor-shower");
    v.screen = UI_REMINDER;
    eventReminderView(ev[quad], ev[quad].best ? ev[quad].best - 3600 : ev[quad].t - 3600, v);
    shot(v, "11_Reminder-1-hour-before");
  }
  if (sol >= 0) {
    v.screen = UI_EVENT;
    eventDetailView(ev[sol], from, 0, v);
    shot(v, "10b_Detail-solar-eclipse");
  }
  for (int i = 0; i < n; i++) {           // every event's list line and pages
    char name[32];
    v.screen = UI_EVENTS; v.evIndex = i; v.evCount = n;
    eventListView(ev[i], from, v);
    snprintf(name, sizeof name, "ev_%02d", i);
    shot(v, name);
    v.screen = UI_EVENT;
    int pages = eventDetailView(ev[i], from, 0, v);
    for (int p = 0; p < pages; p++) {
      eventDetailView(ev[i], from, p, v);
      snprintf(name, sizeof name, "ev_%02d_%d", i, p);
      shot(v, name);
    }
  }

  // ── First use, menu ──
  v.screen = UI_WELCOME;
  uiDraw(fb, v, 0);
  fakeQr();
  save("12_First-use-scan-to-set-city");
  v.screen = UI_MENU; v.item = 0; v.itemCount = 8; v.itemName = "Orrery"; SET(v.itemSub, "PLANETS IN MOTION");
  shot(v, "13_Main-menu");
  return 0;
}
