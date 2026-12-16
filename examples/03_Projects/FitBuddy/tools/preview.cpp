// Render every FitBuddy screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 tools/preview.cpp Ui.cpp -o /tmp/fit_preview && /tmp/fit_preview out/
//
// Writes one .ppm per screen (284 x 76), named like the design's screens, with
// the design page's sample numbers (start 77.4 kg, goal 70.0 kg, today 72.4).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "../Ui.h"

static uint16_t fb[284 * 76];
static std::string dir;

static void save(const FitView &v, const char *name) {
  uiDraw(fb, v);
  std::string path = dir + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n284 76\n255\n");
  for (int i = 0; i < 284 * 76; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t px[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

// the design page's 30 days of sample weights (its hist())
static int hist[30];
static void makeHist() {
  for (int i = 0; i < 30; i++) {
    double t = 75.4 - (i / 29.0) * 2.7;
    double n = sin(i * 1.7) * 0.35 + sin(i * 0.6 + 1) * 0.25;
    char s[16];
    snprintf(s, sizeof s, "%.1f", t + n);
    hist[i] = (int)lround(atof(s) * 10);
  }
  hist[29] = 727;
}

static FitView base() {
  FitView v;
  v.unit = "KG";
  v.goal = 700;
  v.water = 5;
  v.waterGoal = 8;
  v.stands = 5;
  v.moveMin = 19;
  return v;
}

// the home pages after today's weigh-in of 72.4
static void today(FitView &v) {
  for (int i = 0; i < 29; i++) v.trend[i] = hist[i + 1];
  v.trend[29] = 724;
  v.cur = 724;
  v.day1 = 724 - hist[29];
  v.day7 = 724 - hist[23];
  v.toGoal = 724 - 700;
  v.goalProgress = (77.4f - 72.4f) / (77.4f - 70.0f);
  v.streak = 12;
  int s = 0;
  for (int i = 23; i < 30; i++) s += v.trend[i];
  v.avgNow = (int)lround(s / 7.0);
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  if (dir.back() != '/') dir += '/';
  makeHist();
  static const char *ITEMS[4] = {"PHONE SETUP", "UNITS", "SOUND", "APPS"};

  FitView v = base();
  v.screen = UI_INPUT; v.draft = 724; v.last = hist[29];
  save(v, "01_weigh_in_input_main_daily_action");
  v.draft = 721; v.fast = "FAST \xC3\x97" "5";
  save(v, "01b_weigh_in_input_holding_fast_repeat");

  v = base(); today(v);
  v.screen = UI_WEIGHT; save(v, "02_weight_home");
  v.screen = UI_TREND; save(v, "03_30_day_trend_raw_7_day_avg_goal");
  v.screen = UI_TODAY; v.moveMin = 23; save(v, "09_today_overview");
  v.screen = UI_TRAIN; save(v, "train_home_page");

  v = base();
  v.screen = UI_CELEB; v.spark = 3; save(v, "04_milestone_celebration_frame_3_of_8");
  for (int f = 0; f < 8; f++) {
    char n[32];
    snprintf(n, sizeof n, "anim_sparkle_%d", f);
    v.spark = f;
    save(v, n);
  }

  v = base();
  v.screen = UI_RUN; v.work = true; v.round = 3; v.rounds = 8; strcpy(v.next, "REST");
  v.timerSec = 14; v.progress = 1 - 13.2f / 20;
  save(v, "05a_workout_work");
  v.work = false; strcpy(v.next, "LUNGES"); v.timerSec = 8; v.progress = 1 - 7.6f / 10;
  save(v, "05b_workout_rest");
  v.work = true; strcpy(v.next, "REST"); v.last3 = true; v.last3Digit = 3; v.progress = 1 - 2.4f / 20;
  save(v, "05c_workout_last_3_s");
  for (int k = 0; k < 5; k++) {
    char n[32];
    snprintf(n, sizeof n, "anim_pulse3_%d", k);
    v.pulse = k;
    save(v, n);
  }
  v.pulse = -1; v.last3 = false; v.paused = true; v.timerSec = 14; v.progress = 0.3f;
  save(v, "extra_workout_paused");
  v.paused = false; v.plank = true; v.timerSec = 47; strcpy(v.best, "1:24"); v.progress = 47 / 90.0f;
  save(v, "extra_plank");

  v = base();
  v.screen = UI_SELECT; v.preset = 0; v.presetName = "TABATA";
  strcpy(v.presetDetail, "20s WORK \xC2\xB7 10s REST \xC2\xB7 8"); strcpy(v.presetTotal, "4:00");
  save(v, "06a_workout_select");
  v.preset = 1; v.presetName = "HIIT";
  strcpy(v.presetDetail, "40s WORK \xC2\xB7 20s REST \xC2\xB7 10"); strcpy(v.presetTotal, "10:00");
  save(v, "extra_select_hiit");
  v.screen = UI_DONE; v.doneSec = 240; v.moveMin = 23;
  save(v, "06b_workout_complete");
  v.doneSec = 600; v.moveMin = 33;
  save(v, "extra_done_10min");

  v = base();
  v.screen = UI_ALERT; v.sitMin = 45; save(v, "07a_stand_reminder_full_lime");
  v.screen = UI_STRETCH; v.stretchStep = 0; v.stretchLeft = 57; v.stretchProgress = 3 / 15.0f;
  save(v, "07b_1_min_stretch_guide");
  v.stretchStep = 3; v.stretchLeft = 9; v.stretchProgress = 6 / 15.0f;
  save(v, "extra_stretch_step4");
  v.screen = UI_WATER; save(v, "08_water_log");
  v.water = 9; save(v, "extra_water_met");
  v.screen = UI_STAND; v.water = 5; strcpy(v.standValue, "31 MIN"); save(v, "stand_home_page");
  v.stands = 12; strcpy(v.standLabel, "RESUMES"); strcpy(v.standValue, "9:00");
  save(v, "extra_stand_quiet");

  v = base();
  v.screen = UI_WELCOME; save(v, "10_first_use_goal_unit_on_phone");
  strcpy(v.wifiLabel, "JOIN WI-FI"); strcpy(v.wifiName, "JOGDECK-4F2A"); save(v, "extra_welcome_ap");
  strcpy(v.wifiLabel, "PHONE PAGE"); strcpy(v.wifiName, "192.168.100.123"); save(v, "extra_welcome_ip");

  v = base();
  v.screen = UI_MENU; v.items = ITEMS; v.itemCount = 4; v.sel = 1;
  v.values[1] = "KG"; v.values[2] = "ON";
  save(v, "11_long_press_menu");
  v.sel = 3; v.values[3] = "NEW 1.1.0"; save(v, "extra_menu_apps");

  v = base(); today(v);
  v.screen = UI_CELEB; strcpy(v.celebBig, "GOAL"); strcpy(v.celebLine, "REACHED"); strcpy(v.celebSub, "70.0 KG");
  v.spark = 7; save(v, "extra_celebrate_goal");
  strcpy(v.celebBig, "10 KG"); strcpy(v.celebLine, "DOWN"); strcpy(v.celebSub, "SINCE DAY 1");
  save(v, "extra_celebrate_10");
  v.screen = UI_INPUT; v.unit = "LB"; v.draft = 1596; v.last = 1601; save(v, "extra_input_lb");
  v.screen = UI_TREND; for (int i = 0; i < 30; i++) v.trend[i] = UI_NONE;
  v.trend[29] = 724; v.avgNow = 724; save(v, "extra_trend_empty");
  return 0;
}
