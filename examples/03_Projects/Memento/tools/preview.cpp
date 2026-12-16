// Draw every Memento screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 tools/preview.cpp Ui.cpp -o /tmp/memento_preview && /tmp/memento_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens, with the
// design's sample numbers (week 1,873, 13,104 days, age 35 of 78). tools/compare.py
// turns them into PNGs and compares them with the design.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "../Ui.h"

static uint16_t fb[284 * 76];
static std::string dir;

static void save(const MemView &v, const char *name) {
  uiDraw(fb, v);
  std::string path = dir + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); exit(1); }
  fprintf(f, "P6\n284 76\n255\n");
  for (int i = 0; i < 284 * 76; i++) {
    uint16_t c = fb[i];
    int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    uint8_t px[3] = {(uint8_t)((r * 255 + 15) / 31), (uint8_t)((g * 255 + 31) / 63), (uint8_t)((b * 255 + 15) / 31)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

static void cardView(MemView &v, const char *kicker, const char *num, const char *title, const char *sub, int lit,
                     int total, int pitch, int w, int idx, int n, bool house) {
  v.screen = UI_CARD;
  v.kicker = kicker;
  snprintf(v.number, sizeof v.number, "%s", num);
  v.title = title;
  v.sub = sub;
  v.stripLit = lit; v.stripTotal = total; v.stripPitch = pitch; v.stripW = w;
  v.house = house;
  v.cardIdx = idx;
  v.cardCount = n;
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "out/";
  if (dir.back() != '/') dir += '/';
  MemView v;

  // 1 life in weeks
  save(v, "life_normal");
  v.blinkOn = false; save(v, "life_normal_off");
  v.gentle = true; save(v, "life_gentle_off");
  v.blinkOn = true; save(v, "life_gentle");
  v.gentle = false;
  v.screen = UI_WHOLE; save(v, "life_whole");
  v.gentle = true; save(v, "life_whole_gentle");
  v.gentle = false;
  const long lits[4] = {0, 618, 1236, 1872}, counters[4] = {1, 619, 1237, -1};
  for (int k = 0; k < 4; k++) {
    v.lit = lits[k];
    v.counter = counters[k];
    v.wholeCaption = k < 3 ? "LIGHTING UP YOUR LIFE" : "THIS IS YOUR LIFE SO FAR";
    char n[16];
    snprintf(n, sizeof n, "lightup_%d", k + 1);
    save(v, n);
  }
  v.lit = v.counter = -1;

  // 4 time
  v.screen = UI_TODAY; save(v, "time_today");
  v.screen = UI_YEAR; save(v, "time_year");

  // 5 how many more
  cardView(v, "ABOUT", "42", "MORE SUMMERS", "SPEND ONE OUTSIDE", 36, 78, 3, 2, 0, 4, false); save(v, "more_summers");
  cardView(v, "ABOUT", "2,180", "MORE WEEKENDS", "PLAN A GOOD ONE", 49, 52, 5, 3, 1, 4, false); save(v, "more_weekends");
  cardView(v, "ABOUT", "42", "MORE NEW YEARS", "MAKE THIS ONE BRIGHT", 36, 78, 3, 2, 2, 4, false); save(v, "more_newyears");
  cardView(v, "ABOUT", "80", "MORE VISITS HOME", "CALL THEM TODAY", 0, 0, 3, 2, 3, 4, true); save(v, "more_visits");
  cardView(v, "YOU HAVE SEEN", "35", "SUMMERS", "EACH ONE WORTH KEEPING", 35, 35, 3, 2, 0, 2, false); save(v, "seen_summers");
  cardView(v, "YOU HAVE SEEN", "35", "NEW YEARS", "HERE IS TO THE NEXT", 35, 35, 3, 2, 1, 2, false); save(v, "seen_newyears");

  // 6 today's words
  v.screen = UI_WORDS;
  save(v, "words_short");
  v.lines[0] = "VERY LITTLE IS NEEDED"; v.lines[1] = "TO MAKE A HAPPY LIFE.";
  v.lineCount = 2; v.layout = 1; v.who = "\xE2\x80\x94 MARCUS AURELIUS";
  save(v, "words_two");
  const char *lng[5] = {"IT IS NOT THAT WE HAVE A SHORT TIME TO", "LIVE, BUT THAT WE WASTE A LOT OF IT. LIFE IS",
                        "LONG ENOUGH, AND GIVEN GENEROUSLY, IF", "THE WHOLE OF IT IS WELL SPENT. SO BEGIN", "TODAY."};
  for (int i = 0; i < 5; i++) v.lines[i] = lng[i];
  v.lineCount = 5; v.layout = 2; v.who = "\xE2\x80\x94 SENECA"; v.pages = 2;
  v.page = 0; save(v, "words_long");
  v.page = 1; save(v, "words_long_p2");

  // 7 / 8 morning and evening
  v.screen = UI_MORNING; save(v, "morning_ask");
  v.answered = true; save(v, "morning_done");
  const char *ev[3] = {"evening_ask", "evening_ask_1", "evening_ask_2"};
  const char *sv[3] = {"evening_saved", "evening_saved_1", "evening_saved_2"};
  v.question = "WAS TODAY WORTH IT?";
  for (int i = 0; i < 3; i++) {
    v.sel = i;
    v.screen = UI_EVENING; save(v, ev[i]);
    v.screen = UI_SAVED; save(v, sv[i]);
  }

  // 9 mood map: the design's random sample, from tools/compare.py (mood_sample.bin)
  static uint8_t moods[366];
  FILE *mf = fopen((dir + "mood_sample.bin").c_str(), "rb");
  if (mf) { fread(moods, 1, 365, mf); fclose(mf); }
  v.screen = UI_MOOD; v.moods = moods; v.mapDays = 365; v.mapToday = 349; v.jan1 = 3;
  save(v, "mood_map");

  // 10 milestones
  for (int f = 0; f < 8; f++) {
    char n[40];
    v.screen = UI_MILESTONE; v.frame = f;
    strcpy(v.headline, "HAPPY 10,000TH DAY"); v.wish = "MANY MORE GOOD DAYS TO COME";
    if (f == 7) strcpy(n, "milestone_10000"); else snprintf(n, sizeof n, "milestone_10000_f%d", f);
    save(v, n);
    strcpy(v.headline, "HAPPY 36TH BIRTHDAY"); v.wish = "A WHOLE NEW YEAR TO FILL";
    if (f == 7) strcpy(n, "milestone_birthday"); else snprintf(n, sizeof n, "milestone_birthday_f%d", f);
    save(v, n);
  }

  // 11 first use
  v.screen = UI_WELCOME; save(v, "first_welcome");
  v.screen = UI_QR; save(v, "first_qr");

  // 12 menu
  const char *items[4] = {"GENTLE MODE", "SOUND", "PHONE SETTINGS", "APPS"};
  v.screen = UI_MENU; v.itemCount = 4;
  for (int i = 0; i < 4; i++) v.items[i] = items[i];
  for (int sel = 0; sel < 4; sel++)
    for (int g = 0; g < 2; g++)
      for (int snd = 0; snd < 2; snd++) {
        v.menuSel = sel;
        v.values[0] = g ? "ON" : "OFF";
        v.values[1] = snd ? "ON" : "OFF";
        v.values[2] = v.values[3] = nullptr;
        char n[24];
        if (sel == 0 && !g && snd) strcpy(n, "menu");
        else snprintf(n, sizeof n, "menu_%d_%d_%d", sel, g, snd);
        save(v, n);
      }
  printf("screens written to %s\n", dir.c_str());
  return 0;
}
