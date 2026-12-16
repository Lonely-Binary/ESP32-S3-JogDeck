// FitBuddy's screens: plain C++ drawing into the 284 x 76 RGB565 frame buffer,
// so tools/preview.cpp can draw the same screens on a computer.
#pragma once
#include <stdint.h>

enum UiScreen {
  UI_TODAY, UI_WEIGHT, UI_TREND, UI_TRAIN, UI_STAND, UI_WATER,   // the six pages, in order
  UI_WELCOME, UI_INPUT, UI_CELEB, UI_SELECT, UI_RUN, UI_DONE, UI_ALERT, UI_STRETCH, UI_MENU, UI_MESSAGE
};
#define UI_PAGES 6
#define UI_NONE (-32768)          // "no value" in the tenths below

// Everything a screen shows. Weights are in tenths of the chosen unit (724 = 72.4).
struct FitView {
  int screen = UI_WEIGHT;
  const char *unit = "KG";

  // weight
  int cur = UI_NONE;              // the latest weight
  int day1 = UI_NONE, day7 = UI_NONE;   // change since the weigh-in before, and since 7 days ago
  int toGoal = UI_NONE;           // how far from the goal (always 0 or more)
  float goalProgress = 0;         // 0..1 from the start weight to the goal
  int streak = 0;                 // days in a row with a weigh-in
  int draft = 0, last = UI_NONE;  // weigh-in: the number being set, and the one before
  const char *fast = nullptr;     // "x2", "FAST x5" while UP / DOWN is held

  // trend: 30 days, the oldest first, today last (UI_NONE: no weigh-in that day)
  int trend[30];
  int goal = UI_NONE;
  int avgNow = UI_NONE;           // the 7-day average today

  // milestone
  char celebBig[16] = "5 KG", celebLine[12] = "DOWN", celebSub[24] = "SINCE DAY 1";
  int spark = 0;                  // the sparkle's frame, 0..7

  // training
  int moveMin = 0, moveGoal = 30;
  int preset = 0, presetCount = 4;
  const char *presetName = "TABATA";
  char presetDetail[40] = "";
  char presetTotal[12] = "";       // "" for the plank (no set length)
  bool work = true, plank = false, paused = false, last3 = false;
  int round = 1, rounds = 8;
  char next[16] = "REST";
  int timerSec = 0;               // what the big timer shows (seconds)
  int last3Digit = 3, pulse = -1; // last 3 seconds: the digit, and its pulse frame (-1: none)
  float progress = 0;             // the phase bar, 0..1
  char best[16] = "";             // the plank's best
  int doneSec = 0;

  // stand and water
  int stands = 0, sitMin = 45;
  char standLabel[16] = "NEXT IN", standValue[16] = "45 MIN";
  int stretchStep = 0, stretchLeft = 60;
  float stretchProgress = 0;
  int water = 0, waterGoal = 8;

  // the menu
  const char *const *items = nullptr;
  const char *values[6] = {};
  int itemCount = 0, sel = 0;

  // first start
  char wifiLabel[24] = "JOIN WI-FI", wifiName[32] = "JOGDECK";
  char msgTitle[16] = "", msgLine[40] = "";
};

void uiDraw(uint16_t *fb, const FitView &v);
