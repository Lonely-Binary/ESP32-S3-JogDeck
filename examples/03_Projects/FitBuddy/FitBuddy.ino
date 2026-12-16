// FitBuddy - a fitness buddy on your desk: weigh-ins, interval training, stand-up and water reminders.
/*
  Six pages; push UP or DOWN to go from one to the next:
    TODAY     weight, minutes moved, times stood up, cups of water
    WEIGHT    today's weight, the change since the last weigh-in and since
              7 days ago, how far to the goal, the days in a row
    TREND     the last 30 days: each weigh-in, the 7-day average, the goal
    TRAIN     today's workout minutes against the move goal
    STAND     times stood up today, and when the next reminder comes
    WATER     cups today; a press adds one
  Press on TODAY, WEIGHT or TREND: weigh in. UP / DOWN change it by 0.1
  (hold for faster: 0.2, then 0.5), press saves. Press on TRAIN: choose
  TABATA, HIIT, PLANK or CUSTOM, press to start; in a workout a press pauses,
  holding stops. Press on STAND: stand up now (I'M UP, or DOWN for a 1-minute
  stretch).
  Hold the wheel anywhere else: the menu - PHONE SETUP, UNITS, SOUND, APPS.

  Every 45 minutes (phone page) between 09:00 and 17:30 on weekdays: STAND UP.
  Behind on water: the WATER page comes up with a soft beep.

  The days are kept in flash (power can go off). The phone page shows them as
  a table to copy into a spreadsheet, and a weight fixed there is taken back.

  A buddy, not a doctor: it shows numbers and trends, no advice, no labels.

  Settings on a phone: menu PHONE SETUP, or hold the wheel in while JogDeck
  starts. Board: ESP32-S3 DevKitC N16R8. Tools: Flash Size 16MB, PSRAM OPI
  PSRAM, Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".
  Design: JogDeck Fit Buddy, "Direction A - Track". Fonts: Big Shoulders
  Display and Inter (SIL Open Font License 1.1), in Fonts.h.

  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <Preferences.h>
#include <time.h>

#include "Ui.h"

// (declared here, before the functions, for the Arduino IDE)
enum Mode { MD_WELCOME, MD_HOME, MD_INPUT, MD_CELEB, MD_SELECT, MD_RUN, MD_DONE, MD_ALERT, MD_STRETCH, MD_MENU };
// one day: kept in flash
struct DayRec {
  uint16_t day;          // days since 1970-01-01
  uint16_t w;            // weight in 1/100 kg, 0: no weigh-in
  uint8_t move, stands, water, pad;
};
struct Preset { const char *name; int work, rest, rounds; };

JogDeckSettings settings("FitBuddy", APP_VERSION);
static Preferences prefs;
static uint16_t *fb;
static FitView v;
static Mode mode = MD_HOME;
static int page = UI_WEIGHT;
static uint32_t modeAt = 0, lastInput = 0;
static bool drawNow = true;

static void setMode(Mode m) {
  mode = m;
  modeAt = millis();
  drawNow = true;
}

// ── Settings ────────────────────────────────────────────────────────────────
static const char *const ZONES[][2] = {
  {"Sydney, Melbourne, Canberra", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
  {"Brisbane", "AEST-10"},
  {"Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
  {"Darwin", "ACST-9:30"},
  {"Perth", "AWST-8"},
  {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
  {"Tokyo, Seoul", "JST-9"},
  {"Beijing, Hong Kong, Singapore", "CST-8"},
  {"Bangkok, Jakarta", "<+07>-7"},
  {"India", "IST-5:30"},
  {"Dubai", "<+04>-4"},
  {"Moscow", "MSK-3"},
  {"Berlin, Paris, Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"London, Dublin, Lisbon", "GMT0BST,M3.5.0/1,M10.5.0"},
  {"UTC", "UTC0"},
  {"Sao Paulo", "<-03>3"},
  {"New York, Toronto", "EST5EDT,M3.2.0,M11.1.0"},
  {"Chicago, Mexico City", "CST6CDT,M3.2.0,M11.1.0"},
  {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
  {"Phoenix", "MST7"},
  {"Los Angeles, Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
  {"Honolulu", "HST10"},
};
#define ZONE_COUNT (int)(sizeof(ZONES) / sizeof(ZONES[0]))
static const uint16_t SLEEP_MIN[3] = {0, 5, 15};

struct Config {
  bool lb = false;
  int goal = UI_NONE, start = UI_NONE;   // tenths of the unit
  int moveGoal = 30, waterGoal = 8;
  int remind = 0;                        // 0 stand + water, 1 stand only, 2 off
  int sitMin = 45;
  int fromMin = 9 * 60, toMin = 17 * 60 + 30;
  bool weekends = false;
  int cWork = 30, cRest = 15, cRounds = 6;
  bool sound = true;
  int zone = 0, sleepMin = 0;
} cfg;

static String zoneOptions() {
  String s;
  for (int i = 0; i < ZONE_COUNT; i++) {
    if (i) s += "|";
    s += ZONES[i][0];
  }
  return s;
}

static void declareSettings() {
  static String zones = zoneOptions();          // must outlive the page
  settings.group("Weight");
  settings.choice("unit", "Unit", "kg|lb", 0, "Also in the menu on JogDeck (hold the wheel): UNITS.");
  settings.text("goal", "Goal weight", "", "In the unit above, e.g. 70.0. Empty: no goal.");
  settings.text("start", "Start weight", "",
                "Where you started, for the milestones and the goal bar. Empty: your first weigh-in.");
  settings.group("Training");
  settings.number("move", "Move goal (minutes a day)", 30, 5, 180);
  settings.text("custom", "Custom workout", "30/15/6",
                "Seconds of work / seconds of rest / rounds, e.g. 45/15/8. CUSTOM on JogDeck.");
  settings.group("Reminders");
  settings.choice("remind", "Reminders", "Stand up and water|Stand up only|Off", 0);
  settings.number("sit", "Stand up every (minutes)", 45, 15, 120);
  settings.number("water", "Water goal (cups a day)", 8, 4, 12);
  settings.time("from", "From", "09:00", "No reminders before this time.");
  settings.time("to", "Until", "17:30", "Nor after this one.");
  settings.toggle("weekends", "At weekends too", false);
  settings.group("JogDeck");
  settings.choice("zone", "Time zone", zones.c_str(), 0, "For the date of each weigh-in, and the reminder hours.");
  settings.toggle("sound", "Sound", true, "Beeps for the workout, the reminders and saving.");
  settings.choice("sleep", "Sleep when not used",
                  "Never|After 5 minutes|After 15 minutes", 0,
                  "For a battery. JogDeck wakes for the next stand-up reminder, or press the wheel.");
  settings.group("Your data");
  settings.list("log", "Weight log (CSV)", "",
                "One line a day: date, weight, minutes moved, stand-ups, cups. Copy it into a spreadsheet. "
                "Change a weight here and save: JogDeck takes it. The last 120 days.");
}

static int parseTenths(const String &s) {   // "72.4" -> 724, "" -> none
  String t = s;
  t.trim();
  t.replace(",", ".");
  if (!t.length()) return UI_NONE;
  float f = t.toFloat();
  if (f < 20 || f > 650) return UI_NONE;
  return (int)lroundf(f * 10);
}

static int parseTime(const String &s, int def) {   // "09:30" -> 570
  int c = s.indexOf(':');
  if (c < 1) return def;
  int m = s.substring(0, c).toInt() * 60 + s.substring(c + 1).toInt();
  return m >= 0 && m < 24 * 60 ? m : def;
}

static void readSettings() {
  cfg.lb = settings.getInt("unit") == 1;
  cfg.goal = parseTenths(settings.get("goal"));
  cfg.start = parseTenths(settings.get("start"));
  cfg.moveGoal = constrain((int)settings.getInt("move"), 5, 180);
  int w = 30, r = 15, n = 6;
  if (sscanf(settings.get("custom").c_str(), "%d/%d/%d", &w, &r, &n) == 3) {
    cfg.cWork = constrain(w, 5, 600);
    cfg.cRest = constrain(r, 0, 600);
    cfg.cRounds = constrain(n, 1, 50);
  }
  cfg.remind = constrain((int)settings.getInt("remind"), 0, 2);
  cfg.sitMin = constrain((int)settings.getInt("sit"), 15, 120);
  cfg.waterGoal = constrain((int)settings.getInt("water"), 4, 12);
  cfg.fromMin = parseTime(settings.get("from"), 9 * 60);
  cfg.toMin = parseTime(settings.get("to"), 17 * 60 + 30);
  cfg.weekends = settings.getBool("weekends");
  cfg.zone = constrain((int)settings.getInt("zone"), 0, ZONE_COUNT - 1);
  cfg.sound = settings.getBool("sound");
  cfg.sleepMin = SLEEP_MIN[constrain((int)settings.getInt("sleep"), 0, 2)];
  setenv("TZ", ZONES[cfg.zone][1], 1);
  tzset();
  JogDeck.speaker.volume(cfg.sound ? 30 : 0);
}

// ── Sound and light ─────────────────────────────────────────────────────────
static void beep(int hz, int ms) {
  if (cfg.sound) JogDeck.speaker.tone(hz, ms);
}

// ── Time ────────────────────────────────────────────────────────────────────
// Before the clock is set from the internet, the date goes on from the last
// time it was known (kept in flash), counted by JogDeck's own clock.
static bool ntpStarted = false;
static long knownEpoch = 0;                 // the last real time seen (seconds)
static bool clockValid() { return time(nullptr) > 1700000000; }
static time_t nowEpoch() { return clockValid() ? time(nullptr) : (time_t)knownEpoch + time(nullptr); }

static long daysFromCivil(int y, unsigned m, unsigned d) {   // 1970-01-01 = 0
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}
static void civilFromDays(long z, int &y, int &m, int &d) {
  z += 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = (int)(yoe + era * 400) + (m <= 2);
}
static void localNow(struct tm &t) {
  time_t e = nowEpoch();
  localtime_r(&e, &t);
}
static int today() {
  struct tm t;
  localNow(t);
  return (int)daysFromCivil(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

// ── The days, kept in flash ─────────────────────────────────────────────────
static const int MAX_DAYS = 400;
static DayRec days[MAX_DAYS];
static int dayCount = 0;
static uint32_t saveAt = 0;                // write the days to flash at this time (0: nothing to write)

static void loadDays() {
  size_t n = prefs.getBytes("days", days, sizeof days);
  dayCount = n / sizeof(DayRec);
}
static void saveDays() {
  prefs.putBytes("days", days, dayCount * sizeof(DayRec));
  saveAt = 0;
}

static DayRec *findDay(int day) {
  for (int i = dayCount - 1; i >= 0; i--) {
    if (days[i].day == day) return &days[i];
    if (days[i].day < day) break;
  }
  return nullptr;
}
static DayRec &dayRec(int day) {           // the record of a day, made if needed (kept in order)
  DayRec *r = findDay(day);
  if (r) return *r;
  if (dayCount == MAX_DAYS) {
    memmove(days, days + 1, (MAX_DAYS - 1) * sizeof(DayRec));
    dayCount--;
  }
  int i = dayCount;
  while (i > 0 && days[i - 1].day > day) i--;
  memmove(days + i + 1, days + i, (dayCount - i) * sizeof(DayRec));
  days[i] = DayRec{(uint16_t)day, 0, 0, 0, 0, 0};
  dayCount++;
  return days[i];
}
static DayRec &todayRec() { return dayRec(today()); }
static DayRec todayView() {                // today's numbers, without making a record
  DayRec *r = findDay(today());
  return r ? *r : DayRec{0, 0, 0, 0, 0, 0};
}

// weights: 1/100 kg in the days, tenths of the chosen unit on the screen
static int toUnit(int centiKg) {
  if (!centiKg) return UI_NONE;
  return cfg.lb ? (int)lround(centiKg * 2.20462262 / 10.0) : (int)lround(centiKg / 10.0);
}
static int fromUnit(int tenths) { return cfg.lb ? (int)lround(tenths * 4.5359237) : tenths * 10; }

static const DayRec *latestWeight(int before = 1 << 30) {   // the last weigh-in before that day
  for (int i = dayCount - 1; i >= 0; i--)
    if (days[i].w && days[i].day < before) return &days[i];
  return nullptr;
}

// ── The weight log on the phone page ────────────────────────────────────────
static String logText;                     // what was last written there

static void writeLog() {
  String s;
  s.reserve(3200);
  s = cfg.lb ? "date,lb,move_min,stands,cups\n" : "date,kg,move_min,stands,cups\n";
  int from = today() - 119;
  for (int i = 0; i < dayCount; i++) {
    const DayRec &r = days[i];
    if (r.day < from) continue;
    int y, m, d;
    civilFromDays(r.day, y, m, d);
    char line[56], w[16] = "";
    int t = toUnit(r.w);
    if (t != UI_NONE) snprintf(w, sizeof w, "%d.%d", t / 10, t % 10);
    snprintf(line, sizeof line, "%04d-%02d-%02d,%s,%d,%d,%d\n", y, m, d, w, r.move, r.stands, r.water);
    s += line;
  }
  logText = s;
  settings.set("log", s);
}

// a weight fixed on the page: take the weights back (activity stays JogDeck's own)
static void readLog() {
  String s = settings.get("log");
  if (s == logText) return;
  bool lbLog = s.startsWith("date,lb");
  int from = today() - 119;
  bool seen[120] = {};
  int start = 0, lines = 0;
  while (start < (int)s.length()) {
    int end = s.indexOf('\n', start);
    if (end < 0) end = s.length();
    String line = s.substring(start, end);
    start = end + 1;
    line.trim();
    int y, m, d;
    char w[16] = "";
    if (sscanf(line.c_str(), "%d-%d-%d,%15[^,]", &y, &m, &d, w) < 3) continue;
    int day = (int)daysFromCivil(y, m, d);
    if (day < from || day > today()) continue;
    seen[day - from] = true;
    lines++;
    float f = atof(w);
    int c = 0;
    if (f > 20 && f < 1400) c = lbLog ? (int)lroundf(f * 45.359237f) : (int)lroundf(f * 100);
    DayRec *r = findDay(day);
    if (c && !r) r = &dayRec(day);
    if (r) r->w = c ? c : 0;
  }
  if (!lines) { writeLog(); return; }      // emptied or unreadable: keep every day, show them again
  for (int i = 0; i < dayCount; i++)        // a line taken out: no weigh-in that day
    if (days[i].day >= from && days[i].day <= today() && !seen[days[i].day - from]) days[i].w = 0;
  saveDays();
  writeLog();
}

// ── Weight numbers ──────────────────────────────────────────────────────────
static int startWeight() {                 // tenths of the unit
  if (cfg.start != UI_NONE) return cfg.start;
  for (int i = 0; i < dayCount; i++)
    if (days[i].w) return toUnit(days[i].w);
  return UI_NONE;
}
static int lossDir() {                     // -1: the goal is lower, +1: higher
  int s = startWeight();
  return cfg.goal != UI_NONE && s != UI_NONE && cfg.goal > s ? 1 : -1;
}
static int streak() {
  int d = today(), n = 0;
  if (!findDay(d) || !findDay(d)->w) d--;  // not weighed today yet: the streak so far still counts
  for (;; d--) {
    DayRec *r = findDay(d);
    if (!r || !r->w) break;
    n++;
  }
  return n;
}

static void weightView() {
  const DayRec *last = latestWeight();
  v.cur = last ? toUnit(last->w) : UI_NONE;
  const DayRec *prev = last ? latestWeight(last->day) : nullptr;
  v.day1 = prev ? v.cur - toUnit(prev->w) : UI_NONE;
  const DayRec *wk = last ? latestWeight(last->day - 6) : nullptr;   // on or before 7 days ago
  v.day7 = wk && last->day - wk->day <= 9 ? v.cur - toUnit(wk->w) : UI_NONE;
  v.goal = cfg.goal;
  v.toGoal = cfg.goal != UI_NONE && v.cur != UI_NONE ? abs(v.cur - cfg.goal) : UI_NONE;
  int s = startWeight();
  v.goalProgress = 0;
  if (cfg.goal != UI_NONE && s != UI_NONE && v.cur != UI_NONE && s != cfg.goal)
    v.goalProgress = (float)(s - v.cur) / (s - cfg.goal);
  v.streak = streak();
  int t = today(), sum = 0, n = 0;
  for (int i = 0; i < 30; i++) {
    DayRec *r = findDay(t - 29 + i);
    v.trend[i] = r && r->w ? toUnit(r->w) : UI_NONE;
    if (i >= 23 && v.trend[i] != UI_NONE) { sum += v.trend[i]; n++; }
  }
  v.avgNow = n ? (int)lround((double)sum / n) : UI_NONE;
}

// ── Milestones ──────────────────────────────────────────────────────────────
// Every 5 kg (10 lb) towards the goal from the start, and the goal itself.
static bool checkMilestone(int cur) {
  int s = startWeight();
  if (s == UI_NONE || cur == UI_NONE) return false;
  int dir = lossDir(), moved = (cur - s) * dir;   // tenths, towards the goal
  int step = cfg.lb ? 100 : 50;
  const char *u = cfg.lb ? "LB" : "KG";
  bool reached = cfg.goal != UI_NONE && (cur - cfg.goal) * dir >= 0 && s != cfg.goal;
  if (reached && !prefs.getBool("goalHit", false)) {
    prefs.putBool("goalHit", true);
    strcpy(v.celebBig, "GOAL");
    strcpy(v.celebLine, "REACHED");
    snprintf(v.celebSub, sizeof v.celebSub, "%d.%d %s", cfg.goal / 10, cfg.goal % 10, u);
    return true;
  }
  if (!reached && prefs.getBool("goalHit", false)) prefs.putBool("goalHit", false);
  int mile = moved / step, kept = prefs.getInt(cfg.lb ? "mileLb" : "mileKg", 0);
  if (mile > kept) {
    prefs.putInt(cfg.lb ? "mileLb" : "mileKg", mile);
    snprintf(v.celebBig, sizeof v.celebBig, "%d %s", mile * step / 10, u);
    strcpy(v.celebLine, dir < 0 ? "DOWN" : "UP");
    strcpy(v.celebSub, "SINCE DAY 1");
    return true;
  }
  return false;
}

// ── Weigh-in ────────────────────────────────────────────────────────────────
static int draft = 0;
static uint32_t holdFrom = 0;              // when UP / DOWN started being held

static void openInput() {
  const DayRec *last = latestWeight();
  int s = startWeight();
  draft = last ? toUnit(last->w) : s != UI_NONE ? s : (cfg.lb ? 1600 : 700);
  const DayRec *before = latestWeight(today());
  v.last = before ? toUnit(before->w) : UI_NONE;
  holdFrom = 0;
  setMode(MD_INPUT);
}

static void saveWeight() {
  DayRec &r = todayRec();
  r.w = fromUnit(draft);
  saveDays();
  writeLog();
  weightView();
  beep(1320, 60);
  page = UI_WEIGHT;
  if (checkMilestone(v.cur)) {
    v.spark = 0;
    beep(1320, 90); beep(1760, 90); beep(2093, 200);
    setMode(MD_CELEB);
  } else setMode(MD_HOME);
}

// ── Workouts ────────────────────────────────────────────────────────────────
static Preset presets[4] = {{"TABATA", 20, 10, 8}, {"HIIT", 40, 20, 10}, {"PLANK", 0, 0, 0}, {"CUSTOM", 30, 15, 6}};
static const char *const MOVES[10] = {"JUMP JACKS", "SQUATS", "PUSH-UPS", "LUNGES", "HIGH KNEES",
                                      "BURPEES", "CRUNCHES", "SKATERS", "MTN CLIMB", "PLANK JACKS"};
static int presetSel = 0;
struct Run {
  Preset p;
  bool work = true, paused = false;
  int round = 1;
  uint32_t phaseStart = 0, pausedAt = 0, activeMs = 0, lastTick = 0;
  int lastCount = 0;
} run;

static void presetView() {
  presets[3] = {"CUSTOM", cfg.cWork, cfg.cRest, cfg.cRounds};
  const Preset &p = presets[presetSel];
  v.preset = presetSel;
  v.presetName = p.name;
  if (p.rounds) {
    if (p.rest) snprintf(v.presetDetail, sizeof v.presetDetail, "%ds WORK \xC2\xB7 %ds REST \xC2\xB7 %d", p.work, p.rest, p.rounds);
    else snprintf(v.presetDetail, sizeof v.presetDetail, "%ds WORK \xC2\xB7 NO REST \xC2\xB7 %d", p.work, p.rounds);
    unsigned t = (unsigned)(p.work + p.rest) * p.rounds % 60000;   // at most 999:59
    snprintf(v.presetTotal, sizeof v.presetTotal, "%u:%02u", t / 60, t % 60);
  } else {
    strcpy(v.presetDetail, "HOLD \xC2\xB7 STOPWATCH");
    v.presetTotal[0] = 0;
  }
}

static int shownBright = -1;
static void backlight(int percent) {
  if (percent != shownBright) { JogDeck.brightness(percent); shownBright = percent; }
}

static void light(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t last = 0xFFFFFFFF;
  uint32_t c = (r << 16) | (g << 8) | b;
  if (c != last) { JogDeck.rgb(r, g, b); last = c; }
}

static void startRun() {
  presetView();
  run = Run();
  run.p = presets[presetSel];
  run.phaseStart = run.lastTick = millis();
  beep(1320, 120);
  setMode(MD_RUN);
}

static void finishRun() {
  int sec = run.activeMs / 1000;
  light(0, 0, 0);
  if (sec < 10) { setMode(MD_SELECT); return; }   // stopped straight away: nothing to count
  DayRec &r = todayRec();
  r.move = min(255, r.move + max(1, (int)lround(sec / 60.0)));
  saveDays();
  writeLog();
  if (!run.p.rounds && sec > prefs.getInt("plank", 0)) prefs.putInt("plank", sec);
  v.doneSec = sec;
  beep(1760, 250);
  setMode(MD_DONE);
}

static void runLoop(JogEvent e, uint32_t now) {
  if (e == JOG_CENTER) {
    run.paused = !run.paused;
    if (run.paused) run.pausedAt = now;
    else run.phaseStart += now - run.pausedAt;
    beep(run.paused ? 660 : 990, 60);
  }
  if (e == JOG_HOLD) { finishRun(); return; }
  if (!run.paused) run.activeMs += now - run.lastTick;
  run.lastTick = now;
  JogDeck.stayAwake();
  if (run.paused) return;
  if (!run.p.rounds) return;                // the plank: a stopwatch
  int dur = (run.work ? run.p.work : run.p.rest) * 1000;
  int left = dur - (int)(now - run.phaseStart);
  int count = (left + 999) / 1000;
  if (count != run.lastCount && count >= 1 && count <= 3) beep(880, 90);
  run.lastCount = count;
  if (left > 0) return;
  if (run.work && run.p.rest) { run.work = false; }
  else if (run.round < run.p.rounds) { run.round++; run.work = true; }
  else { finishRun(); return; }
  run.phaseStart += dur;
  run.lastCount = 0;
  beep(1320, 150);
}

static void runView(uint32_t now) {
  const Preset &p = run.p;
  v.plank = !p.rounds;
  v.work = run.work;
  v.paused = run.paused;
  v.round = run.round;
  v.rounds = p.rounds;
  uint32_t t = run.paused ? run.pausedAt : now;
  int el = (int)(t - run.phaseStart);
  if (v.plank) {
    v.timerSec = el / 1000;
    v.last3 = false;
    v.progress = el / 90000.0f;
    int best = prefs.getInt("plank", 0);
    if (best) snprintf(v.best, sizeof v.best, "%d:%02d", best / 60, best % 60);
    else v.best[0] = 0;
    light(12, 30, 0);
    return;
  }
  int dur = (run.work ? p.work : p.rest) * 1000, left = dur - el;
  if (left < 0) left = 0;
  v.timerSec = (left + 999) / 1000;
  v.last3 = !run.paused && left > 0 && left <= 3000;
  v.last3Digit = v.timerSec;
  int into = 1000 - (left % 1000 ? left % 1000 : 1000);   // ms into this second
  v.pulse = into < 250 ? into / 50 : -1;
  v.progress = dur ? 1 - (float)left / dur : 1;
  snprintf(v.next, sizeof v.next, "%s", run.work && p.rest ? "REST" : MOVES[run.round % 10]);
  if (run.work) light(12, 30, 0);
  else light(0, 6, 40);
}

// ── Stand-ups and water ─────────────────────────────────────────────────────
static time_t standAt = 0;                 // last stood up (or the reminder was let go)
static time_t waterAt = 0;                 // the last water nudge
static bool waterNudge = false;            // the light shows a nudge until the wheel moves
static int stretchStart = 0;
static uint32_t stretchMs = 0;
static Mode alertFrom = MD_HOME;

// minutes after midnight, or -1 outside the reminder hours
static int remindMinute() {
  if (!clockValid()) return 12 * 60;       // no clock yet: always
  struct tm t;
  localNow(t);
  if (!cfg.weekends && (t.tm_wday == 0 || t.tm_wday == 6)) return -1;
  int m = t.tm_hour * 60 + t.tm_min;
  return m >= cfg.fromMin && m < cfg.toMin ? m : -1;
}

static void stoodUp() {
  DayRec &r = todayRec();
  r.stands = min(255, r.stands + 1);
  saveDays();
  writeLog();
  standAt = nowEpoch();
  beep(1320, 60);
}

static void standView() {
  v.sitMin = cfg.sitMin;
  if (cfg.remind == 2) {
    strcpy(v.standLabel, "REMINDERS");
    strcpy(v.standValue, "OFF");
  } else if (remindMinute() < 0) {
    strcpy(v.standLabel, "RESUMES");
    snprintf(v.standValue, sizeof v.standValue, "%d:%02d", cfg.fromMin / 60, cfg.fromMin % 60);
  } else {
    long left = (long)cfg.sitMin * 60 - (long)(nowEpoch() - standAt);
    strcpy(v.standLabel, "NEXT IN");
    snprintf(v.standValue, sizeof v.standValue, "%ld MIN", left > 0 ? (left + 59) / 60 : 0L);
  }
}

static void openAlert() {
  alertFrom = mode == MD_ALERT ? alertFrom : mode;
  beep(1320, 100); beep(0, 80); beep(1320, 100);
  setMode(MD_ALERT);
}

static void reminders(uint32_t now) {
  if (cfg.remind == 2) return;
  if (remindMinute() < 0) { standAt = nowEpoch(); return; }   // the sitting counts from the start of the hours
  bool calm = mode == MD_HOME || mode == MD_DONE;            // never in the middle of something
  if (calm && nowEpoch() - standAt >= (time_t)cfg.sitMin * 60) { openAlert(); return; }
  // water: behind for this time of day, at most every 90 minutes
  if (cfg.remind == 0 && calm && nowEpoch() - waterAt >= 90 * 60) {
    int m = remindMinute(), span = max(60, cfg.toMin - cfg.fromMin);
    int due = cfg.waterGoal * (m - cfg.fromMin) / span;
    if (clockValid() && todayView().water < due) {
      waterAt = nowEpoch();
      waterNudge = true;
      page = UI_WATER;
      setMode(MD_HOME);
      beep(1320, 60);
    }
  }
  (void)now;
}

// ── The menu ────────────────────────────────────────────────────────────────
static const char *const ITEMS[4] = {"PHONE SETUP", "UNITS", "SOUND", "APPS"};
static int menuSel = 0;
static char appsValue[20];

static void redrawAll() {                  // after a screen of the library's own
  uint32_t now = millis();
  lastInput = now;
  shownBright = -1;                        // the library's screen may have set it
  backlight(100);
  light(0, 0, 0);
  setMode(MD_HOME);
}

static void openApps() {
  JogDeck.speaker.stop();
  JogDeckApps.open();                      // installing restarts JogDeck; otherwise it comes back here
  redrawAll();
}

static void wheelMenu(JogEvent e) {
  if (e == JOG_UP) menuSel = (menuSel + 3) % 4;
  else if (e == JOG_DOWN) menuSel = (menuSel + 1) % 4;
  else if (e == JOG_HOLD) setMode(MD_HOME);
  else if (e == JOG_CENTER) {
    switch (menuSel) {
      case 0: settings.showAddress(); redrawAll(); break;
      case 1:
        settings.set("unit", cfg.lb ? 0L : 1L);
        readSettings();
        writeLog();
        weightView();
        break;
      case 2:
        settings.set("sound", cfg.sound ? 0L : 1L);
        readSettings();
        beep(1320, 60);
        break;
      case 3: openApps(); break;
    }
  }
  drawNow = true;
}

// ── First start ─────────────────────────────────────────────────────────────
static bool wifiSaved() { return settings.wifiName()[0] != 0; }

static void welcomeView() {
  if (!wifiSaved()) {
    strcpy(v.wifiLabel, "JOIN WI-FI");
    String ap = settings.apName();
    ap.toUpperCase();
    snprintf(v.wifiName, sizeof v.wifiName, "%s", ap.c_str());
  } else if (settings.online()) {
    strcpy(v.wifiLabel, "PHONE PAGE");
    String a = settings.address();
    a.replace("http://", "");
    snprintf(v.wifiName, sizeof v.wifiName, "%s", a.c_str());
  } else {
    strcpy(v.wifiLabel, "JOINING");
    String w = settings.wifiName();
    w.toUpperCase();
    snprintf(v.wifiName, sizeof v.wifiName, "%.20s", w.c_str());
  }
}

// ── The wheel on the six pages ──────────────────────────────────────────────
static void wheelHome(JogEvent e) {
  if (e == JOG_UP) page = (page + UI_PAGES - 1) % UI_PAGES;
  else if (e == JOG_DOWN) page = (page + 1) % UI_PAGES;
  else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
  else if (e == JOG_CENTER) {
    switch (page) {
      case UI_TODAY: case UI_WEIGHT: case UI_TREND: openInput(); break;
      case UI_TRAIN: presetView(); setMode(MD_SELECT); break;
      case UI_STAND: openAlert(); break;
      case UI_WATER: {
        DayRec &r = todayRec();
        if (r.water < 20) r.water++;
        saveAt = millis() + 3000;          // a few presses in a row: one write
        beep(r.water == cfg.waterGoal ? 1760 : 1320, 50);
        break;
      }
    }
  }
  drawNow = true;
}

// ── Serial: to try it out without waiting for a day to pass ─────────────────
//   u d c h   UP, DOWN, press, hold      demo   30 days of sample weights
//   stand     the stand-up reminder      water  the water nudge
//   clear     forget every day           info   what is kept
static JogEvent serialEvent = JOG_NONE;
static void serialDebug() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { line += c; continue; }
    line.trim();
    if (line == "u") serialEvent = JOG_UP;
    else if (line == "d") serialEvent = JOG_DOWN;
    else if (line == "c") serialEvent = JOG_CENTER;
    else if (line == "h") serialEvent = JOG_HOLD;
    else if (line == "demo") {
      int t = today();
      for (int i = 1; i <= 30; i++) {
        double w = 75.4 - ((i - 1) / 29.0) * 2.7 + sin((i - 1) * 1.7) * 0.35 + sin((i - 1) * 0.6 + 1) * 0.25;
        dayRec(t - 30 + i).w = (uint16_t)lround(w * 10) * 10;
      }
      dayRec(t).w = 0;
      saveDays();
      writeLog();
      weightView();
      Serial.println("demo: 29 days of weights, none today");
    } else if (line == "stand") standAt = nowEpoch() - cfg.sitMin * 60;
    else if (line == "water") waterAt = 0;
    else if (line == "clear") {
      dayCount = 0;
      saveDays();
      prefs.remove("mileKg");
      prefs.remove("mileLb");
      prefs.remove("goalHit");
      prefs.remove("plank");
      writeLog();
      weightView();
      Serial.println("cleared");
    } else if (line == "info") {
      struct tm t;
      localNow(t);
      Serial.printf("FitBuddy %s  %04d-%02d-%02d %02d:%02d %s  days %d  online %d  %s  heap %u psram %u\n", APP_VERSION,
                    t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, clockValid() ? "(clock set)" : "(clock guessed)",
                    dayCount, settings.online(), settings.address().c_str(), (unsigned)ESP.getFreeHeap(),
                    (unsigned)ESP.getFreePsram());
    }
    line = "";
  }
}

// ── Setup and loop ──────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("FitBuddy needs the screen buffer (PSRAM: OPI PSRAM).");
    while (true) delay(1000);
  }
  declareSettings();
  settings.load();
  readSettings();
  prefs.begin("fitbuddy", false);
  knownEpoch = prefs.getLong("epoch", 0);
  loadDays();
  logText = settings.get("log");
  if (logText.length() == 0 && dayCount) writeLog();
  weightView();

  bool heldIn = JogDeck.wokeBy() == WOKE_NOT && JogDeck.held(JOG_CENTER);
  bool hello = prefs.getBool("hello", false);
  settings.begin(0);                       // join the saved Wi-Fi, don't wait
  if (settings.setupOpen() && wifiSaved()) settings.closeSetup();
  if (heldIn) settings.openSetup();

  standAt = nowEpoch();
  waterAt = nowEpoch();
  if (!hello) setMode(MD_WELCOME);
  else if (JogDeck.wokeBy() == WOKE_TIMER && cfg.remind != 2 && remindMinute() >= 0) {
    standAt = 0;                           // woke for the reminder
    setMode(MD_HOME);
  } else setMode(MD_HOME);
  lastInput = millis();
  Serial.println("FitBuddy " APP_VERSION " ready. Serial: u d c h, demo, stand, water, clear, info");
}

void loop() {
  uint32_t now = millis();
  serialDebug();
  settings.loop();
  if (settings.changed()) {
    readSettings();
    readLog();
    writeLog();                            // the unit may have changed
    weightView();
    drawNow = true;
  }
  if (!wifiSaved() && settings.setupOpen() && mode != MD_WELCOME && prefs.getBool("hello", false) && now - modeAt > 600000)
    settings.closeSetup();                 // nobody came: the setup network off again (menu PHONE SETUP opens it)

  // the clock from the internet, once online
  if (settings.online() && !ntpStarted) {
    configTzTime(ZONES[cfg.zone][1], "pool.ntp.org", "time.google.com");
    ntpStarted = true;
  }
  static bool wasValid = false;
  if (clockValid()) {
    if (!wasValid) {                       // just set: the guesses so far start again from now
      wasValid = true;
      standAt = waterAt = time(nullptr);
      weightView();
      drawNow = true;
    }
    static uint32_t keptAt = 0;
    if (!keptAt || now - keptAt > 600000) {
      keptAt = now;
      knownEpoch = time(nullptr);
      prefs.putLong("epoch", knownEpoch);
    }
  }

  // a new day: the pages count from zero again
  static int lastDay = -1;
  int d = today();
  if (d != lastDay) {
    if (lastDay >= 0) { weightView(); drawNow = true; }
    lastDay = d;
  }
  if (saveAt && (int32_t)(now - saveAt) >= 0) { saveDays(); writeLog(); }

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE && serialEvent != JOG_NONE) { e = serialEvent; serialEvent = JOG_NONE; }
  if (e != JOG_NONE) {
    lastInput = now;
    backlight(100);
    if (waterNudge) { waterNudge = false; light(0, 0, 0); }
  }

  reminders(now);

  switch (mode) {
    case MD_WELCOME:
      if (e == JOG_CENTER) {
        prefs.putBool("hello", true);
        settings.showAddress();
        page = UI_WEIGHT;
        redrawAll();
      }
      break;
    case MD_HOME:
      if (e != JOG_NONE) wheelHome(e);
      break;
    case MD_INPUT: {
      bool up = JogDeck.held(JOG_UP), dn = JogDeck.held(JOG_DOWN);
      if ((up || dn) && !holdFrom) holdFrom = now;
      if (!up && !dn) holdFrom = 0;
      uint32_t held = holdFrom ? now - holdFrom : 0;
      int step = held > 2400 ? 5 : held > 1200 ? 2 : 1;
      if (e == JOG_UP) draft = min(draft + step, 6500);
      else if (e == JOG_DOWN) draft = max(draft - step, 200);
      else if (e == JOG_CENTER) saveWeight();
      else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
      if (e != JOG_NONE) drawNow = true;
      break;
    }
    case MD_CELEB:
      if (e == JOG_CENTER || e == JOG_HOLD || now - modeAt > 15000) setMode(MD_HOME);
      break;
    case MD_SELECT:
      if (e == JOG_UP) presetSel = (presetSel + 3) % 4;
      else if (e == JOG_DOWN) presetSel = (presetSel + 1) % 4;
      else if (e == JOG_CENTER) { startRun(); break; }
      else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
      if (e != JOG_NONE) { presetView(); drawNow = true; }
      break;
    case MD_RUN: runLoop(e, now); break;
    case MD_DONE:
      if (e == JOG_CENTER) { page = UI_TRAIN; setMode(MD_HOME); }
      else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
      break;
    case MD_ALERT: {
      // the light breathes lime; let go after 5 minutes (no fuss: it starts counting again)
      float b = 0.5f - 0.5f * cosf((now - modeAt) % 1500 / 1500.0f * 6.2832f);
      light((uint8_t)(20 * b), (uint8_t)(45 * b), 0);
      JogDeck.stayAwake();
      if (e == JOG_CENTER) { stoodUp(); light(0, 0, 0); page = UI_STAND; setMode(MD_HOME); }
      else if (e == JOG_DOWN) { stretchMs = now; stretchStart = 0; light(0, 0, 0); setMode(MD_STRETCH); }
      else if (e == JOG_HOLD || now - modeAt > 300000) {
        standAt = nowEpoch();
        light(0, 0, 0);
        mode = alertFrom == MD_ALERT ? MD_HOME : alertFrom;
        drawNow = true;
      }
      break;
    }
    case MD_STRETCH: {
      JogDeck.stayAwake();
      uint32_t el = now - stretchMs;
      if (e == JOG_CENTER) {                 // skip to the next move
        uint32_t next = (el / 15000 + 1) * 15000;
        stretchMs -= next - el;
        el = next;
      } else if (e == JOG_HOLD) { page = UI_STAND; setMode(MD_HOME); break; }
      int step = el / 15000;
      if (step != stretchStart && step < 4) { stretchStart = step; beep(990, 60); }
      if (el >= 60000) { stoodUp(); beep(1760, 120); page = UI_STAND; setMode(MD_HOME); }
      break;
    }
    case MD_MENU:
      if (e != JOG_NONE) wheelMenu(e);
      else if (now - lastInput > 30000) setMode(MD_HOME);
      break;
  }

  // not used for a while: dim, then (if set) sleep until the next reminder
  bool busy = mode == MD_RUN || mode == MD_ALERT || mode == MD_STRETCH;
  if (!busy && now - lastInput > 120000) backlight(25);
  if (!busy && cfg.sleepMin && now - lastInput > cfg.sleepMin * 60000UL) {
    if (saveAt) saveDays();
    uint32_t wake = 0;
    if (cfg.remind != 2 && remindMinute() >= 0) {   // outside the hours: only the wheel wakes it
      long left = (long)cfg.sitMin * 60 - (long)(nowEpoch() - standAt);
      wake = left > 60 ? left : 60;
    }
    light(0, 0, 0);
    JogDeck.sleep(wake);
  }

  // ── what the screen shows ──
  DayRec td = todayView();
  v.unit = cfg.lb ? "LB" : "KG";
  v.moveMin = td.move;
  v.moveGoal = cfg.moveGoal;
  v.stands = td.stands;
  v.water = td.water;
  v.waterGoal = cfg.waterGoal;
  v.fast = nullptr;
  switch (mode) {
    case MD_WELCOME: v.screen = UI_WELCOME; welcomeView(); break;
    case MD_HOME:
      v.screen = page;
      if (page == UI_STAND) standView();
      break;
    case MD_INPUT: {
      v.screen = UI_INPUT;
      v.draft = draft;
      uint32_t held = holdFrom ? now - holdFrom : 0;
      v.fast = held > 2400 ? "FAST \xC3\x97" "5" : held > 1200 ? "\xC3\x97" "2" : nullptr;
      break;
    }
    case MD_CELEB: {
      v.screen = UI_CELEB;
      uint32_t t = (now - modeAt) % (7 * 70 + 600);   // 8 frames, 70 ms each, the last held 600 ms
      v.spark = t >= 7 * 70 ? 7 : t / 70;
      break;
    }
    case MD_SELECT: v.screen = UI_SELECT; break;
    case MD_RUN: v.screen = UI_RUN; runView(now); break;
    case MD_DONE: v.screen = UI_DONE; break;
    case MD_ALERT: v.screen = UI_ALERT; v.sitMin = cfg.sitMin; break;
    case MD_STRETCH: {
      v.screen = UI_STRETCH;
      uint32_t el = now - stretchMs;
      v.stretchStep = min(3, (int)(el / 15000));
      v.stretchLeft = max(0, (int)((60000 - el + 999) / 1000));
      v.stretchProgress = (el % 15000) / 15000.0f;
      break;
    }
    case MD_MENU:
      v.screen = UI_MENU;
      v.items = ITEMS;
      v.itemCount = 4;
      v.sel = menuSel;
      v.values[0] = nullptr;
      v.values[1] = cfg.lb ? "LB" : "KG";
      v.values[2] = cfg.sound ? "ON" : "OFF";
      if (JogDeckApps.updateAvailable()) {
        snprintf(appsValue, sizeof appsValue, "NEW %s", JogDeckApps.latest());
        v.values[3] = appsValue;
      } else v.values[3] = nullptr;
      break;
  }
  if (waterNudge) light(0, 10, 30);

  // ── draw: 30 frames a second while something moves, else 4 ──
  static uint32_t lastFrame = 0;
  bool moving = mode == MD_RUN || mode == MD_CELEB || mode == MD_STRETCH;
  uint32_t gap = moving ? 33 : 250;
  if (now - lastFrame < gap && !drawNow) { delay(1); return; }
  drawNow = false;
  lastFrame = now;
  uiDraw(fb, v);
  JogDeck.display.flush();
}
