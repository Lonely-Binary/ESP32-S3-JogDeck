// Memento's screens: plain C++ drawing into the 284 x 76 RGB565 frame buffer,
// so tools/preview.cpp can draw the very same screens on a computer.
#pragma once
#include <stdint.h>

enum UiScreen {
  UI_LIFE, UI_WHOLE, UI_TODAY, UI_YEAR, UI_CARD, UI_WORDS, UI_MOOD,
  UI_MORNING, UI_EVENING, UI_SAVED, UI_MILESTONE, UI_WELCOME, UI_QR, UI_MENU, UI_NOTE
};

// mood of an evening, as kept in the map
enum { MOOD_NONE = 0, MOOD_GOOD = 1, MOOD_OKAY = 2, MOOD_LOW = 3 };

// Everything a screen shows.
struct MemView {
  int screen = UI_LIFE;
  bool gentle = false;
  bool blinkOn = true;          // the current week's cell

  // life
  long week = 1873, days = 13104;
  int age = 35;                 // whole years
  float life = 78;              // expected years
  float lifeFrac = 36.0f / 78;  // how much of the lifeline is lit (0..1)
  int wkInYear = 46;            // the week of this year of life, 1..52
  long lit = -1;                // UI_WHOLE: lit weeks (-1: week - 1)
  long counter = -1;            // UI_WHOLE: the big number (-1: week)
  const char *wholeCaption = "YOUR WHOLE LIFE";

  // today and this year
  char dateText[32] = "TODAY \xC2\xB7 WED 16 DEC";
  char hero[24] = "7 H 12 M";
  const char *heroCaption = "LEFT TODAY";
  int riseMin = 6 * 60 + 41, setMin = 17 * 60 + 2, nowMin = 16 * 60 + 48;   // minutes after midnight
  char riseText[12] = "06:41", setText[12] = "17:02";
  char yearText[12] = "2026";
  int yearPct = 96, monthPct = 52, weekPct = 39;
  char monthText[16] = "DECEMBER", weekText[24] = "WEEK 51 \xC2\xB7 WED";

  // a "how many more" card
  const char *kicker = "ABOUT";
  char number[24] = "42";
  const char *title = "MORE SUMMERS";
  const char *sub = "SPEND ONE OUTSIDE";
  int stripLit = 36, stripTotal = 78, stripPitch = 3, stripW = 2;   // stripTotal 0: no strip
  bool house = false;
  int cardIdx = 0, cardCount = 4;

  // today's words: up to 6 screen lines, already broken
  const char *lines[6] = {"BEGIN AT ONCE TO LIVE."};
  int lineCount = 1, layout = 0;  // 0: 26 px, 1: 18 px, 2: 14 px three to a page
  const char *who = "\xE2\x80\x94 SENECA";
  int page = 0, pages = 1;

  // morning and evening
  const char *question = "WHAT MATTERS MOST TODAY?";
  const char *answer = "GOOD. GO MAKE IT HAPPEN.";
  char streak[32] = "12 MORNINGS IN A ROW";
  bool answered = false;
  int bloom = -1;               // the sun's frame 0..5 while it lights up, -1: lit
  int sel = 0;                  // evening: 0 good, 1 okay, 2 low
  const char *message = "SAVED. REST WELL.";
  char detail[40] = "DAY 350 ADDED TO YOUR MAP";

  // the mood map
  char mapTitle[24] = "2026 \xC2\xB7 YOUR YEAR";
  const uint8_t *moods = nullptr;   // one per day of the year, MOOD_*
  int mapDays = 365, mapToday = 349; // mapToday: index of today, -1: a past year
  int jan1 = 3;                     // weekday of 1 January, Monday = 0
  int firstDay = 0;                 // days before this are shown as "not yet kept"

  // milestone
  char headline[48] = "HAPPY 10,000TH DAY";
  const char *wish = "MANY MORE GOOD DAYS TO COME";
  int frame = 7;                    // 0..7: the glow grows, then holds

  // first use and notes
  char wifiLine[48] = "OR JOIN WI-FI  JOGDECK-4F2A";
  const char *noteBig = "", *noteSmall = "";

  // menu
  const char *items[6] = {};
  const char *values[6] = {};
  int itemCount = 0, menuSel = 0;
};

void uiDraw(uint16_t *fb, const MemView &v);

// Break a line typed on the settings page for TODAY'S WORDS, as tools/make_content.py
// does: one line at 26 px, else two at 18 px, else lines of 14 px (at most 6).
// The text is copied into buf in capitals; lines[] point into it. Returns the count.
int uiWrap(const char *text, char *buf, int bufSize, const char *lines[6], int &layout);
// The width of a text in the design's fonts (size 12 regular .. 40 semibold), for checks
float uiTextWidth(int size, const char *s, double ls);
