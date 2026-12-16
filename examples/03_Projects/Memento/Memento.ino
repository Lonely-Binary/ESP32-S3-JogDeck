// Memento - a life clock: your life in weeks, today's words, and a gentle nudge to call home.
/*
  A warm reminder on your desk. It shows your life as weeks (the ones lived glow,
  this week blinks), how much of today and this year is left, "about 42 more
  summers", and each day a few lines: about home and family, looking after
  yourself, hard days, the journey, kindness and courage, or a public-domain
  quotation (Seneca, Marcus Aurelius, Confucius...). The lines follow the
  moment: late at night they say go to bed, at the weekend and before Mother's
  Day they talk about home, after a low evening they are gentler.

  Pages; push UP or DOWN to go from one to the next:
    LIFE       your life in weeks: this decade, and the line from 0 to the
               expected years (press: the whole life, one column a year)
    TODAY      what is left of today, with the sun's arc (press: this year,
               this month, this week)
    MORE       about how many more summers, weekends, new years, visits home
               (press: the next card)
    WORDS      today's words (press: another line)
    MOOD       a year of evenings, one dot a day (press: the year before)
  In the morning (time on the phone page) it asks WHAT MATTERS MOST TODAY?;
  press when you have thought of one thing. In the evening WAS TODAY WORTH IT?:
  UP / DOWN choose a face, press saves it to the mood map.
  Birthdays, new year, every 1,000th day and 500th week: a soft glow, a bell,
  and the light on the back glows warm.
  Hold the wheel: the menu - GENTLE MODE, SOUND, PHONE SETTINGS, APPS.

  GENTLE MODE shows only the time you have lived: no future weeks, no "left",
  no "more summers" (the cards say YOU HAVE SEEN instead).

  Settings on a phone: birthday, country and sex (for the expected years, from
  the World Bank, CC BY 4.0; you can type your own number), visits home
  a year, the morning and evening times, the city (time zone and sunrise), your
  own lines. Board: ESP32-S3 DevKitC N16R8. Tools: Flash Size 16MB, PSRAM OPI
  PSRAM, Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".
  The lines: content/lines.txt and content/quotes.txt (see CONTENT.md).
  Design: JogDeck Memento. Font: Oswald (SIL Open Font License 1.1), in Fonts.h.

  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <Preferences.h>
#include <time.h>

#include "Ui.h"
#include "Lines.h"
#include "Sounds.h"
#include "Content.h"
#include "Life.h"
#include "cities.h"

// (declared here, before the functions, for the Arduino IDE)
enum Mode { MD_WELCOME, MD_SETUP, MD_LIGHTUP, MD_PAGES, MD_MORNING, MD_EVENING, MD_SAVED, MD_MILESTONE, MD_MENU };
enum Page { PG_LIFE, PG_TODAY, PG_MORE, PG_WORDS, PG_MOOD, PG_COUNT };

JogDeckSettings settings("Memento", APP_VERSION);
static Preferences prefs;
static uint16_t *fb;
static MemView v;
static Mode mode = MD_PAGES;
static int page = PG_LIFE;
static uint32_t modeAt = 0, lastInput = 0;
static bool drawNow = true;

static void setMode(Mode m) {
  mode = m;
  modeAt = millis();
  drawNow = true;
}

// ── Settings ────────────────────────────────────────────────────────────────
struct Config {
  int by = 0, bm = 0, bd = 0;          // birthday; by 0: not set yet
  int country = 0, sex = 2;            // LIFE[] row; 0 woman, 1 man, 2 the average
  float years = 0;                     // the expected years of life (worked out in lifeNow())
  float tableYears = 0, ownYears = 0;  // life expectancy at birth from the table; typed (0: none)
  int visits = 0, parentAge = 0;
  bool gentle = false;
  int ask = 0;                         // 0 morning and evening, 1 morning, 2 evening, 3 never
  int morningMin = 7 * 60 + 30, eveningMin = 21 * 60;
  int city = 0;
  int turnSec = 120;                   // 0: the pages stay
  bool sound = true, help = true, dimNight = true;
  int sleepMin = 0;
} cfg;

static const uint16_t TURN_SEC[4] = {0, 30, 120, 600};
static const uint16_t SLEEP_MIN[3] = {0, 5, 15};
static char countryOptions[LIFE_COUNT * 24 + 8], cityOptions[CITY_COUNT * 18 + 8];
static String ownText;                 // the person's own lines, one per line
static int ownCount = 0;

static void declareSettings() {
  int n = 0;
  for (int i = 0; i < LIFE_COUNT; i++)
    n += snprintf(countryOptions + n, sizeof countryOptions - n, "%s%s", i ? "|" : "", LIFE[i].name);
  n = 0;
  for (int i = 0; i < CITY_COUNT; i++)
    n += snprintf(cityOptions + n, sizeof cityOptions - n, "%s%s", i ? "|" : "", CITIES[i].name);

  settings.group("About you");
  settings.text("birthday", "Birthday", "",
                "Year-month-day, e.g. 1990-04-23. It stays on this JogDeck: nothing is sent anywhere.");
  settings.choice("country", "Country", countryOptions, LIFE_WORLD,
                  "For the expected years: life expectancy at birth, " LIFE_SOURCE ". An average, not a forecast.");
  settings.choice("sex", "For the average", "Women|Men|Everyone", 2);
  settings.number("years", "Or your own number of years", 0, 0, 120,
                  "0: from the table. Gentle mode (below) shows no years ahead at all.");
  settings.group("Family");
  settings.number("visits", "Visits home a year", 0, 0, 365,
                  "How often you see your parents. 0: the VISITS HOME card stays hidden.");
  settings.number("parent", "Your parent's age", 0, 0, 115,
                  "The older one, for VISITS HOME. 0: a guess (your age + 28).");
  settings.group("Gentle mode");
  settings.toggle("gentle", "Gentle mode", false,
                  "Only the time you have lived: no future weeks, nothing \"left\", YOU HAVE SEEN instead of MORE. "
                  "Also in the menu on JogDeck (hold the wheel).");
  settings.group("Your days");
  settings.choice("ask", "Ask me", "Morning and evening|Morning only|Evening only|Never", 0);
  settings.time("morning", "Morning question", "07:30", "WHAT MATTERS MOST TODAY? comes up at this time.");
  settings.time("evening", "Evening question", "21:00", "WAS TODAY WORTH IT? Your answer goes on the mood map.");
  settings.choice("city", "City", cityOptions, 0, "For the time zone and today's sunrise and sunset.");
  settings.choice("turn", "Turn the pages by itself", "No|Every 30 seconds|Every 2 minutes|Every 10 minutes", 2,
                  "After a few minutes without the wheel: LIFE, WORDS, MORE, TODAY in turn.");
  settings.toggle("dim", "Dim at night", true, "22:00 to 06:00, when the wheel has not moved for a while.");
  settings.toggle("sound", "Sound", true, "Soft bells for milestones and the morning and evening questions.");
  settings.choice("sleep", "Sleep when not used", "Never|After 5 minutes|After 15 minutes", 0,
                  "For a battery. Press or push UP to wake it.");
  settings.group("Your own words");
  settings.list("mine", "Your own lines", "",
                "One per line, e.g. \"Call Grandma on Sunday.\" They are mixed in with Memento's own on "
                "TODAY'S WORDS. Short is best: about 130 letters at most.");
  settings.group("If you're struggling");
  settings.toggle("help", "Now and then, a line about talking to someone", true,
                  "If life feels too heavy, you don't have to carry it alone. Free, confidential helplines "
                  "in many countries: https://befrienders.org/find-support-now/ - "
                  "in danger right now, call your local emergency number.");
}

static bool parseBirthday(const String &s, int &y, int &m, int &d) {
  int a = 0, b = 0, c = 0;
  if (sscanf(s.c_str(), "%d%*[-/. ]%d%*[-/. ]%d", &a, &b, &c) != 3) return false;
  if (a < 1900 || a > 2100 || b < 1 || b > 12 || c < 1 || c > 31) return false;
  y = a; m = b; d = c;
  return true;
}

static int parseTime(const String &s, int def) {
  int c = s.indexOf(':');
  if (c < 1) return def;
  int m = s.substring(0, c).toInt() * 60 + s.substring(c + 1).toInt();
  return m >= 0 && m < 24 * 60 ? m : def;
}

// Years still ahead at a given age. Life expectancy at birth minus your age is too
// little for an adult (everyone who died young is in that average), so the table's
// number is fitted with a Gompertz curve (death rate doubling about every 8 years,
// a commonly used shape for adult mortality), and the curve says what is still ahead
// at your age. Roughly: at 35 of 80, about 46 more; at 80, about 9.
static float survivalYears(float A, float from) {   // expected years ahead at age `from`
  const float B = 0.085f;
  float s = 1, sum = 0;
  for (float x = from; x < 125 && s > 1e-4f; x += 0.5f) {
    float h = A * expf(B * (x + 0.25f));
    float s2 = s * expf(-h * 0.5f);
    sum += (s + s2) * 0.25f;
    s = s2;
  }
  return sum;
}
static float yearsAhead(float atBirth, float age) {
  float lo = 1e-7f, hi = 1e-2f;          // find A so that the years ahead at birth match the table
  for (int i = 0; i < 40; i++) {
    float mid = sqrtf(lo * hi);
    if (survivalYears(mid, 0) > atBirth) lo = mid; else hi = mid;
  }
  return survivalYears(sqrtf(lo * hi), age);
}

static void readSettings() {
  if (!parseBirthday(settings.get("birthday"), cfg.by, cfg.bm, cfg.bd)) cfg.by = 0;
  cfg.country = constrain((int)settings.getInt("country"), 0, LIFE_COUNT - 1);
  cfg.sex = constrain((int)settings.getInt("sex"), 0, 2);
  const LifeRow &r = LIFE[cfg.country];
  float table = cfg.sex == 0 ? r.female : cfg.sex == 1 ? r.male : (r.female + r.male) / 2;
  long own = settings.getInt("years");
  cfg.tableYears = table;
  cfg.ownYears = own >= 20 ? own : 0;
  cfg.visits = constrain((int)settings.getInt("visits"), 0, 365);
  cfg.parentAge = constrain((int)settings.getInt("parent"), 0, 115);
  cfg.gentle = settings.getBool("gentle");
  cfg.ask = constrain((int)settings.getInt("ask"), 0, 3);
  cfg.morningMin = parseTime(settings.get("morning"), 7 * 60 + 30);
  cfg.eveningMin = parseTime(settings.get("evening"), 21 * 60);
  cfg.city = constrain((int)settings.getInt("city"), 0, CITY_COUNT - 1);
  cfg.turnSec = TURN_SEC[constrain((int)settings.getInt("turn"), 0, 3)];
  cfg.dimNight = settings.getBool("dim");
  cfg.sound = settings.getBool("sound");
  cfg.help = settings.getBool("help");
  cfg.sleepMin = SLEEP_MIN[constrain((int)settings.getInt("sleep"), 0, 2)];
  ownText = "";
  ownCount = 0;
  for (int i = 0; i < settings.lines("mine") && ownCount < 40; i++) {
    String l = settings.line("mine", i);
    l.trim();
    if (!l.length()) continue;
    ownText += l.substring(0, 180) + "\n";
    ownCount++;
  }
  setenv("TZ", ZONES[CITIES[cfg.city].zone].tz, 1);
  tzset();
  JogDeck.speaker.volume(cfg.sound ? 25 : 0);
}

static String ownLine(int n) {
  int start = 0;
  for (int i = 0; i < n; i++) start = ownText.indexOf('\n', start) + 1;
  int end = ownText.indexOf('\n', start);
  return ownText.substring(start, end < 0 ? ownText.length() : end);
}

// ── Sound and light ─────────────────────────────────────────────────────────
static uint8_t *snd[SND_COUNT];
static void makeSounds() {
  for (int i = 0; i < SND_COUNT; i++) {
    snd[i] = (uint8_t *)ps_malloc(soundBytes(i));
    if (snd[i]) makeSound(i, snd[i]);
  }
}
static void play(int id) {
  if (!cfg.sound || !snd[id]) return;
  JogDeck.speaker.stop();
  JogDeck.speaker.playWav(snd[id], soundBytes(id));
}

static void light(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t last = 0xFFFFFFFF;
  uint32_t c = (r << 16) | (g << 8) | b;
  if (c != last) { JogDeck.rgb(r, g, b); last = c; }
}

static int shownBright = -1;
static void backlight(int percent) {
  if (percent != shownBright) { JogDeck.brightness(percent); shownBright = percent; }
}

// ── Time ────────────────────────────────────────────────────────────────────
// Before the internet sets the clock, the date goes on from the last time it was
// known (kept in flash), counted by JogDeck's own clock.
static bool ntpStarted = false;
static long knownEpoch = 0;
static long testOffset = 0;                // serial "time ...": pretend it is another day (testing)
static bool clockValid() { return time(nullptr) > 1700000000; }
static bool clockKnown() { return clockValid() || knownEpoch > 1700000000; }
static time_t nowEpoch() { return (clockValid() ? time(nullptr) : (time_t)knownEpoch + time(nullptr)) + testOffset; }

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
static int weekday(long day) { return (int)((day % 7 + 7 + 3) % 7); }   // Monday 0 (1970-01-01 was a Thursday)
static bool leap(int y) { return (y % 4 == 0 && y % 100) || y % 400 == 0; }
static int monthDays(int y, int m) {
  static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && leap(y) ? 29 : D[m - 1];
}

static struct tm nowTm;                    // local time, refreshed every loop
static long todayDay = 0;                  // days since 1970 (local date)
static int nowMin = 0;                     // minutes after midnight
static void refreshTime() {
  time_t e = nowEpoch();
  localtime_r(&e, &nowTm);
  todayDay = daysFromCivil(nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday);
  nowMin = nowTm.tm_hour * 60 + nowTm.tm_min;
}
// the "day" for the questions and lines starts at 05:00
static long logicalDay() { return nowMin < 5 * 60 ? todayDay - 1 : todayDay; }

// ── Your life in numbers ────────────────────────────────────────────────────
struct LifeNow {
  bool ok = false;
  long days = 0, week = 1;                 // days lived (whole), the week of life (1 = the first)
  int age = 0, wkInYear = 1;
  float years = 0, left = 0;               // years lived, years ahead (expected)
  long lastBirthday = 0, nextBirthday = 0;
} L;

static long birthdayIn(int y) {            // 29 February: 28 February in other years
  int d = cfg.bd;
  if (cfg.bm == 2 && d == 29 && !leap(y)) d = 28;
  return daysFromCivil(y, cfg.bm, d);
}

static void lifeNow() {
  L.ok = cfg.by && clockKnown();
  if (!L.ok) return;
  long born = daysFromCivil(cfg.by, cfg.bm, cfg.bd);
  L.days = todayDay - born;
  if (L.days < 0) { L.ok = false; return; }
  int y = nowTm.tm_year + 1900;
  L.lastBirthday = birthdayIn(y);
  if (L.lastBirthday > todayDay) L.lastBirthday = birthdayIn(y - 1);
  L.nextBirthday = birthdayIn(y + 1);
  if (birthdayIn(y) > todayDay) L.nextBirthday = birthdayIn(y);
  int ly, lm, ld;
  civilFromDays(L.lastBirthday, ly, lm, ld);
  L.age = ly - cfg.by;
  L.wkInYear = (int)((todayDay - L.lastBirthday) / 7) + 1;
  if (L.wkInYear > 52) L.wkInYear = 52;
  L.week = L.days / 7 + 1;
  L.years = L.days / 365.2425f;
  if (cfg.ownYears) L.left = cfg.ownYears - L.years;
  else {
    static float cachedFor = -1, cachedAge = -1, cached = 0;   // the curve takes a few ms: once a day is plenty
    if (cachedFor != cfg.tableYears || fabsf(cachedAge - L.years) > 0.01f) {
      cached = yearsAhead(cfg.tableYears, L.years);
      cachedFor = cfg.tableYears;
      cachedAge = L.years;
    }
    L.left = cached;
  }
  if (L.left < 1) L.left = 1;
  cfg.years = L.years + L.left;
}

// ── Special days ────────────────────────────────────────────────────────────
static long nthWeekday(int y, int m, int n, int wd) {   // n-th (1..5, -1 last) weekday (Mon 0) of a month
  if (n > 0) {
    long d1 = daysFromCivil(y, m, 1);
    return d1 + (wd - weekday(d1) + 7) % 7 + (n - 1) * 7;
  }
  long dl = daysFromCivil(y, m, monthDays(y, m));
  return dl - (weekday(dl) - wd + 7) % 7;
}
static long easter(int y) {                // Western Easter Sunday (anonymous Gregorian algorithm)
  int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  int m = (a + 11 * h + 22 * l) / 451, month = (h + l - 7 * m + 114) / 31, day = (h + l - 7 * m + 114) % 31 + 1;
  return daysFromCivil(y, month, day);
}
static long dayOfRule(const DayRule &r, int y) {
  switch (r.kind) {
    case DR_NTH: return nthWeekday(y, r.month, r.n, r.wd);
    case DR_FIXED: return daysFromCivil(y, r.month, r.n);
    case DR_EASTER: return easter(y) + r.n;
    case DR_FRANCE: {
      long d = nthWeekday(y, 5, -1, 6);
      return d == easter(y) + 49 ? d + 7 : d;
    }
    default: return -1;
  }
}
// true when day lies from `before` days before the occasion up to the day itself
static bool near(long day, long occasion, int before) { return occasion >= 0 && day >= occasion - before && day <= occasion; }
static bool nearRule(const DayRule &r, int before) {
  int y = nowTm.tm_year + 1900;
  return near(todayDay, dayOfRule(r, y), before) || near(todayDay, dayOfRule(r, y + 1), before);
}
static bool nearLunar(int before, int after) {
  for (int i = 0; i < LUNAR_COUNT; i++) {
    long d = daysFromCivil(LUNAR[i].y, LUNAR[i].m, LUNAR[i].d);
    if (todayDay >= d - before && todayDay <= d + after) return true;
  }
  return false;
}

// ── The mood map: two bits a day, one year per key ──────────────────────────
static uint8_t moodYear[92];               // the year shown / kept
static int moodYearNo = 0;
static void loadMoods(int year) {
  char key[8];
  snprintf(key, sizeof key, "m%d", year);
  memset(moodYear, 0, sizeof moodYear);
  prefs.getBytes(key, moodYear, sizeof moodYear);
  moodYearNo = year;
}
static int moodOf(int doy) { return (moodYear[doy >> 2] >> ((doy & 3) * 2)) & 3; }
static int moodOn(long day) {              // the mood of any day (reads flash for another year)
  int y, m, d;
  civilFromDays(day, y, m, d);
  int doy = (int)(day - daysFromCivil(y, 1, 1));
  if (y == moodYearNo) return moodOf(doy);
  uint8_t tmp[92] = {};
  char key[8];
  snprintf(key, sizeof key, "m%d", y);
  prefs.getBytes(key, tmp, sizeof tmp);
  return (tmp[doy >> 2] >> ((doy & 3) * 2)) & 3;
}
static void saveMood(long day, int mood) {
  int y, m, d;
  civilFromDays(day, y, m, d);
  if (y != moodYearNo) loadMoods(y);
  int doy = (int)(day - daysFromCivil(y, 1, 1));
  moodYear[doy >> 2] = (moodYear[doy >> 2] & ~(3 << ((doy & 3) * 2))) | (mood << ((doy & 3) * 2));
  char key[8];
  snprintf(key, sizeof key, "m%d", y);
  prefs.putBytes(key, moodYear, sizeof moodYear);
}

// ── Today's words ───────────────────────────────────────────────────────────
static int lineNow = -1;                   // index (or OWN_LINE + n)
static long lineSlot = -1;                 // the part of the day it was chosen for
static int linePage = 0;
static char ownBuf[220];
static bool deskHours[24];                 // hours today in which the wheel was used
static int deskHourCount = 0;

// 0 day (05-18), 1 evening (18-22), 2 night (22-05), counted per logical day
static long slotNow() {
  int s = nowMin >= 22 * 60 || nowMin < 5 * 60 ? 2 : nowMin >= 18 * 60 ? 1 : 0;
  return logicalDay() * 3 + s;
}

static LineMoment moment() {
  LineMoment m;
  int y = nowTm.tm_year + 1900, mon = nowTm.tm_mon + 1, wd = weekday(todayDay);
  int h = nowTm.tm_hour;
  bool weekend = wd >= 5, workday = !weekend;
  const LifeRow &c = LIFE[cfg.country];
  uint32_t t = 0;
  if (h >= 22 || h < 5) t |= T_NIGHT;
  if (workday && h >= 19 && h < 22) t |= T_LATE;
  if (h >= 5 && h < 11) t |= T_MORNING;
  if (weekend) t |= T_WEEKEND;
  if (wd == 0 && h < 18) t |= T_MONDAY;
  if (wd == 4 && h >= 12) t |= T_FRIDAY;
  if (deskHourCount >= 4 && h >= 11 && h < 21) t |= T_DESK;
  bool low1 = moodOn(logicalDay() - 1) == MOOD_LOW;
  int lows = low1 + (moodOn(logicalDay() - 2) == MOOD_LOW) + (moodOn(logicalDay() - 3) == MOOD_LOW);
  if (low1 || lows >= 2) t |= T_AFTERLOW;
  if (cfg.visits > 0) t |= T_VISITS;
  if (!cfg.gentle) t |= T_LEFT;
  if (cfg.help) t |= T_HELP;
  if (c.christmas && ((mon == 12 && nowTm.tm_mday >= 15 && nowTm.tm_mday <= 26))) t |= T_CHRISTMAS;
  if ((mon == 12 && nowTm.tm_mday >= 27) || (mon == 1 && nowTm.tm_mday <= 3)) t |= T_NEWYEAR;
  if (c.lunar && nearLunar(10, 3)) t |= T_LUNAR;
  if (nearRule(c.mothers, 7)) t |= T_MOTHERS;
  if (nearRule(c.fathers, 7)) t |= T_FATHERS;
  if (cfg.by && L.ok && (near(todayDay, L.nextBirthday, 3) || todayDay == L.lastBirthday)) t |= T_BIRTHDAY;
  bool north = CITIES[cfg.city].lat >= 0;
  int season = (mon % 12) / 3;             // 0 Dec-Feb, 1 Mar-May, 2 Jun-Aug, 3 Sep-Nov
  if (!north) season = (season + 2) % 4;
  if (fabsf(CITIES[cfg.city].lat) > 15) t |= season == 0 ? T_WINTER : season == 1 ? T_SPRING : season == 2 ? T_SUMMER : T_AUTUMN;
  (void)y;
  m.tags = t;
  m.night = t & T_NIGHT;
  m.evening = h >= 18 && h < 22;
  m.family = weekend || (t & (T_CHRISTMAS | T_LUNAR | T_MOTHERS | T_FATHERS | T_NEWYEAR));
  m.lowMood = t & T_AFTERLOW;
  m.tired = t & (T_LATE | T_DESK);
  m.ownLines = ownCount;
  return m;
}

static void saveLine() {
  prefs.putInt("line", lineNow);
  prefs.putLong("slot", lineSlot);
  prefs.putBytes("seen", seenMarks(), seenBytes());
}
static void newLine() {
  lineNow = pickLine(moment(), esp_random());
  lineSlot = slotNow();
  linePage = 0;
  saveLine();
}

static void wordsView() {
  if (lineNow < 0 || lineSlot != slotNow()) newLine();
  if (lineNow >= OWN_LINE && lineNow - OWN_LINE >= ownCount) newLine();
  static char buf[240];
  if (lineNow >= OWN_LINE) {
    String s = ownLine(lineNow - OWN_LINE);
    v.lineCount = uiWrap(s.c_str(), ownBuf, sizeof ownBuf, v.lines, v.layout);
  } else {
    snprintf(buf, sizeof buf, "%s", lineText(lineNow));
    v.layout = lineLayout(lineNow);
    v.lineCount = 0;
    char *p = buf;
    while (p && v.lineCount < 6) {
      v.lines[v.lineCount++] = p;
      p = strchr(p, '\n');
      if (p) *p++ = 0;
    }
  }
  v.who = lineLabel(lineNow);
  v.pages = v.layout == 2 ? (v.lineCount + 2) / 3 : 1;
  if (linePage >= v.pages) linePage = 0;
  v.page = linePage;
}

// ── The cards ───────────────────────────────────────────────────────────────
static int card = 0;
static int cardCount() { return cfg.gentle ? 3 : (cfg.visits > 0 ? 4 : 3); }

static float parentYearsLeft() {
  int p = cfg.parentAge ? cfg.parentAge : L.age + 28;
  const LifeRow &r = LIFE[cfg.country];
  static int cachedFor = -1, cachedCountry = -1;
  static float cached = 0;
  if (cachedFor != p || cachedCountry != cfg.country) {
    cached = yearsAhead((r.female + r.male) / 2, p);
    cachedFor = p;
    cachedCountry = cfg.country;
  }
  return cached;
}

static void cardView() {
  char num[24];
  int n = cardCount();
  if (card >= n) card = 0;
  v.cardIdx = card;
  v.cardCount = n;
  v.house = false;
  int lifeMarks = (int)ceilf(cfg.years);
  if (lifeMarks > 90) lifeMarks = 90;
  int weekOfYear = (int)((todayDay - daysFromCivil(nowTm.tm_year + 1900, 1, 1)) / 7);
  auto big = [&](long x) {
    char t[16];
    snprintf(t, sizeof t, "%ld", x);
    int len = strlen(t), o = 0;
    for (int i = 0; i < len; i++) {
      num[o++] = t[i];
      if ((len - i - 1) % 3 == 0 && i < len - 1) num[o++] = ',';
    }
    num[o] = 0;
  };
  long dl = logicalDay();
  if (cfg.gentle) {
    v.kicker = "YOU HAVE SEEN";
    int ny = L.age + (nowTm.tm_mon * 100 + nowTm.tm_mday >= cfg.bm * 100 + cfg.bd ? 0 : 0);
    if (card == 0) {
      big(L.age); v.title = "SUMMERS"; v.sub = shortLine(G_SEEN_SUMMERS, dl);
      v.stripLit = v.stripTotal = L.age > 90 ? 90 : L.age; v.stripPitch = 3; v.stripW = 2;
    } else if (card == 1) {
      big(L.days / 7); v.title = "WEEKENDS"; v.sub = shortLine(G_SEEN_WEEKENDS, dl);
      v.stripLit = weekOfYear; v.stripTotal = 52; v.stripPitch = 5; v.stripW = 3;
    } else {
      // new years seen: every 1 January since the day after birth
      int seen = nowTm.tm_year + 1900 - cfg.by - (cfg.bm == 1 && cfg.bd == 1 ? 0 : 0);
      (void)ny;
      big(seen); v.title = "NEW YEARS"; v.sub = shortLine(G_SEEN_NEWYEARS, dl);
      v.stripLit = v.stripTotal = seen > 90 ? 90 : seen; v.stripPitch = 3; v.stripW = 2;
    }
  } else {
    v.kicker = "ABOUT";
    long years = (long)floorf(L.left);
    if (card == 0) {
      big(years); v.title = "MORE SUMMERS"; v.sub = shortLine(G_CARD_SUMMERS, dl);
      v.stripLit = L.age; v.stripTotal = lifeMarks; v.stripPitch = 3; v.stripW = 2;
    } else if (card == 1) {
      big(lroundf(L.left * 52.18f)); v.title = "MORE WEEKENDS"; v.sub = shortLine(G_CARD_WEEKENDS, dl);
      v.stripLit = weekOfYear; v.stripTotal = 52; v.stripPitch = 5; v.stripW = 3;
    } else if (card == 2) {
      big(years); v.title = "MORE NEW YEARS"; v.sub = shortLine(G_CARD_NEWYEARS, dl);
      v.stripLit = L.age; v.stripTotal = lifeMarks; v.stripPitch = 3; v.stripW = 2;
    } else {
      big(lroundf(cfg.visits * parentYearsLeft())); v.title = "MORE VISITS HOME"; v.sub = shortLine(G_CARD_VISITS, dl);
      v.stripTotal = 0; v.house = true;
    }
    if (v.stripLit > v.stripTotal) v.stripLit = v.stripTotal;
  }
  snprintf(v.number, sizeof v.number, "%s", num);
}

// ── Today and this year ─────────────────────────────────────────────────────
static const char *const WD[7] = {"MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"};
static const char *const MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
static const char *const MONTH[12] = {"JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST",
                                      "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"};

// sunrise and sunset (NOAA's simple formula), as minutes after local midnight; false: none today
static bool sunTimes(int &rise, int &set) {
  const City &c = CITIES[cfg.city];
  int doy = (int)(todayDay - daysFromCivil(nowTm.tm_year + 1900, 1, 1));
  double g = 2 * M_PI / 365 * doy;
  double eq = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
  double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g) -
                0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
  double lat = c.lat * M_PI / 180;
  double ch = cos(90.833 * M_PI / 180) / (cos(lat) * cos(decl)) - tan(lat) * tan(decl);
  if (ch < -1 || ch > 1) return false;
  double ha = acos(ch) * 180 / M_PI;
  double riseUtc = 720 - 4 * (c.lon + ha) - eq, setUtc = 720 - 4 * (c.lon - ha) - eq;   // minutes after 00:00 UTC
  time_t midnightUtc = (time_t)todayDay * 86400;
  struct tm t;
  time_t r = midnightUtc + (time_t)(riseUtc * 60), s = midnightUtc + (time_t)(setUtc * 60);
  localtime_r(&r, &t); rise = t.tm_hour * 60 + t.tm_min;
  localtime_r(&s, &t); set = t.tm_hour * 60 + t.tm_min;
  return set > rise;
}

static void hhmm(char *out, int m) {     // "06:41"
  m = ((m % 1440) + 1440) % 1440;
  out[0] = '0' + m / 600; out[1] = '0' + m / 60 % 10; out[2] = ':';
  out[3] = '0' + m % 60 / 10; out[4] = '0' + m % 10; out[5] = 0;
}

static void todayView() {
  snprintf(v.dateText, sizeof v.dateText, "TODAY \xC2\xB7 %s %d %s", WD[weekday(todayDay)], nowTm.tm_mday, MON[nowTm.tm_mon]);
  int left = 24 * 60 - nowMin;
  if (cfg.gentle) {
    snprintf(v.hero, sizeof v.hero, "%02d:%02d", nowTm.tm_hour, nowTm.tm_min);
    v.heroCaption = "MAKE THE MOST OF IT";
  } else {
    snprintf(v.hero, sizeof v.hero, "%d H %d M", left / 60, left % 60);
    v.heroCaption = "LEFT TODAY";
  }
  int rise, set;
  if (sunTimes(rise, set)) {
    v.riseMin = rise; v.setMin = set;
    hhmm(v.riseText, rise);
    hhmm(v.setText, set);
  } else {                                 // polar day or night: the arc is the whole day
    v.riseMin = 0; v.setMin = 24 * 60;
    strcpy(v.riseText, "--:--"); strcpy(v.setText, "--:--");
  }
  v.nowMin = nowMin;
}

static void yearView() {
  int y = nowTm.tm_year + 1900, m = nowTm.tm_mon + 1;
  int ydays = leap(y) ? 366 : 365;
  float doy = todayDay - daysFromCivil(y, 1, 1) + nowMin / 1440.0f;
  snprintf(v.yearText, sizeof v.yearText, "%d", y);
  v.yearPct = (int)(doy * 100 / ydays);
  v.monthPct = (int)((nowTm.tm_mday - 1 + nowMin / 1440.0f) * 100 / monthDays(y, m));
  int wd = weekday(todayDay);
  v.weekPct = (int)((wd * 1440 + nowMin) * 100L / (7 * 1440));
  snprintf(v.monthText, sizeof v.monthText, "%s", MONTH[m - 1]);
  // ISO week number
  long thursday = todayDay - wd + 3;
  int ty, tm_, td;
  civilFromDays(thursday, ty, tm_, td);
  int isoWeek = (int)((thursday - daysFromCivil(ty, 1, 1)) / 7) + 1;
  snprintf(v.weekText, sizeof v.weekText, "WEEK %d \xC2\xB7 %s", isoWeek, WD[wd]);
}

// ── Morning and evening ─────────────────────────────────────────────────────
static long morningDone = -1, eveningDone = -1;   // the logical day answered (or let go)
static int streakN = 0;
static long streakDay = -1;
static int eveningSel = 0;
static uint32_t bloomAt = 0;

static bool askMorning() { return cfg.ask == 0 || cfg.ask == 1; }
static bool askEvening() { return cfg.ask == 0 || cfg.ask == 2; }
static bool morningDue() {
  return askMorning() && L.ok && morningDone != logicalDay() && nowMin >= cfg.morningMin && nowMin < 12 * 60 &&
         nowMin >= 5 * 60;
}
static bool eveningDue() {
  if (!askEvening() || !L.ok || eveningDone == logicalDay()) return false;
  int m = nowMin < 5 * 60 ? nowMin + 24 * 60 : nowMin;   // until 05:00
  return m >= cfg.eveningMin;
}

static void answerMorning() {
  long d = logicalDay();
  morningDone = d;
  streakN = streakDay == d - 1 ? streakN + 1 : 1;
  streakDay = d;
  prefs.putLong("mDone", d);
  prefs.putLong("stDay", d);
  prefs.putInt("streak", streakN);
  bloomAt = millis();
  play(SND_MORNING);
}

static void saveEvening() {
  long d = logicalDay();
  eveningDone = d;
  prefs.putLong("eDone", d);
  saveMood(d, eveningSel + 1);
  play(SND_EVENING);
  int y, m, dd;
  civilFromDays(d, y, m, dd);
  snprintf(v.detail, sizeof v.detail, "DAY %ld ADDED TO YOUR MAP", d - daysFromCivil(y, 1, 1) + 1);
  static const int G[3] = {G_EVENING_GOOD, G_EVENING_OKAY, G_EVENING_LOW};
  v.message = shortLine(G[eveningSel], d);
  v.sel = eveningSel;
}

// ── Milestones ──────────────────────────────────────────────────────────────
static long milestoneShown = -1;
static uint32_t glowFrom = 0;              // the light on the back glows warm from here
static bool glowing = false;

static const char *ordinal(long n, char *out, int len) {
  char g[20];
  snprintf(g, sizeof g, "%ld", n);
  int l = strlen(g), o = 0;
  char t[24];
  for (int i = 0; i < l; i++) {
    t[o++] = g[i];
    if ((l - i - 1) % 3 == 0 && i < l - 1) t[o++] = ',';
  }
  t[o] = 0;
  const char *sfx = (n % 100 >= 11 && n % 100 <= 13) ? "TH" : n % 10 == 1 ? "ST" : n % 10 == 2 ? "ND" : n % 10 == 3 ? "RD" : "TH";
  snprintf(out, len, "%s%s", t, sfx);
  return out;
}

// today's milestone, if any: fills headline and wish
static bool milestoneToday() {
  if (!L.ok) return false;
  char o[32];
  long d = logicalDay();
  if (todayDay == L.lastBirthday && L.age > 0) {
    snprintf(v.headline, sizeof v.headline, "HAPPY %s BIRTHDAY", ordinal(L.age, o, sizeof o));
    v.wish = shortLine(G_WISH_BIRTHDAY, d);
    return true;
  }
  if (nowTm.tm_mon == 0 && nowTm.tm_mday == 1) {
    snprintf(v.headline, sizeof v.headline, "HAPPY NEW YEAR %d", nowTm.tm_year + 1900);
    if (uiTextWidth(26, v.headline, 0.5) > 270) strcpy(v.headline, "HAPPY NEW YEAR");
    v.wish = shortLine(G_WISH_NEWYEAR, d);
    return true;
  }
  long dayNo = L.days + 1;                 // today is the (days + 1)th day of your life
  if (dayNo % 1000 == 0) {
    snprintf(v.headline, sizeof v.headline, "HAPPY %s DAY", ordinal(dayNo, o, sizeof o));
    v.wish = shortLine(G_WISH_DAY, d);
    return true;
  }
  if (L.days % 7 == 0 && L.week % 500 == 0) {
    snprintf(v.headline, sizeof v.headline, "HAPPY %s WEEK", ordinal(L.week, o, sizeof o));
    v.wish = shortLine(G_WISH_WEEK, d);
    return true;
  }
  return false;
}

static void startMilestone() {
  milestoneShown = todayDay;
  prefs.putLong("msDay", todayDay);
  v.frame = 0;
  glowFrom = millis();
  glowing = true;
  play(SND_MILESTONE);
  setMode(MD_MILESTONE);
}

// ── The menu ────────────────────────────────────────────────────────────────
static const char *const ITEMS[4] = {"GENTLE MODE", "SOUND", "PHONE SETTINGS", "APPS"};
static int menuSel = 0;
static char appsValue[20];

static void redrawAll() {                  // after a screen of the library's own
  lastInput = millis();
  shownBright = -1;
  backlight(100);
  setMode(MD_PAGES);
}

static void wheelMenu(JogEvent e) {
  if (e == JOG_UP) menuSel = (menuSel + 3) % 4;
  else if (e == JOG_DOWN) menuSel = (menuSel + 1) % 4;
  else if (e == JOG_HOLD) setMode(MD_PAGES);
  else if (e == JOG_CENTER) {
    switch (menuSel) {
      case 0: settings.set("gentle", cfg.gentle ? 0L : 1L); readSettings(); lineNow = -1; break;
      case 1: settings.set("sound", cfg.sound ? 0L : 1L); readSettings(); play(SND_BLIP); break;
      case 2: settings.showAddress(); redrawAll(); break;
      case 3:
        JogDeck.speaker.stop();
        light(0, 0, 0);
        JogDeckApps.open();                // installing restarts JogDeck; otherwise it comes back here
        redrawAll();
        break;
    }
  }
  drawNow = true;
}

// ── First use ───────────────────────────────────────────────────────────────
static bool wifiSaved() { return settings.wifiName()[0] != 0; }
static uint32_t lightupAt = 0;

static void setupView() {
  if (settings.online()) {
    String a = settings.address();
    a.replace("http://", "");
    a.toUpperCase();
    snprintf(v.wifiLine, sizeof v.wifiLine, "OR OPEN  %s", a.c_str());
  } else if (settings.setupOpen()) {
    String ap = settings.apName();
    ap.toUpperCase();
    snprintf(v.wifiLine, sizeof v.wifiLine, "OR JOIN WI-FI  %s", ap.c_str());
  } else {
    String w = settings.wifiName();
    w.toUpperCase();
    snprintf(v.wifiLine, sizeof v.wifiLine, "JOINING  %.24s", w.c_str());
  }
}

// ── The wheel on the pages ──────────────────────────────────────────────────
static bool whole = false, yearToo = false;
static int mapYear = 0;
static uint32_t turnedAt = 0;

static void enterPage(int p) {
  page = (p + PG_COUNT) % PG_COUNT;
  whole = yearToo = false;
  mapYear = 0;
  linePage = 0;
  drawNow = true;
}

static void wheelPages(JogEvent e) {
  if (e == JOG_UP) enterPage(page - 1);
  else if (e == JOG_DOWN) enterPage(page + 1);
  else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
  else if (e == JOG_CENTER) {
    switch (page) {
      case PG_LIFE: whole = !whole; break;
      case PG_TODAY: yearToo = !yearToo; break;
      case PG_MORE: card = (card + 1) % cardCount(); break;
      case PG_WORDS:
        if (linePage + 1 < v.pages) linePage++;
        else newLine();
        break;
      case PG_MOOD: mapYear = mapYear ? 0 : 1; break;
    }
  }
  drawNow = true;
}

// pages turning by themselves after a while without the wheel
static void autoTurn(uint32_t now) {
  if (!cfg.turnSec || mode != MD_PAGES || now - lastInput < 120000UL) return;
  if (now - turnedAt < cfg.turnSec * 1000UL) return;
  turnedAt = now;
  static const int ORDER[4] = {PG_LIFE, PG_WORDS, PG_MORE, PG_TODAY};
  static int k = 0;
  k = (k + 1) % 4;
  int p = ORDER[k];
  enterPage(p);
  if (p == PG_MORE) card = (card + 1) % cardCount();
}

// ── Serial: to try it out without waiting for the days to pass ──────────────
//   u d c h            UP, DOWN, press, hold
//   time 2026-12-25 08:00   pretend it is that local time (time off: the real clock)
//   birthday 1990-04-23     set a birthday (test data only)
//   ms                 show today's milestone (or a sample one)   lightup   the first-use animation
//   morning / evening  the questions now                          line     another line
//   demo               a sample mood map for this year           clear    forget moods and lines
//   info               what is kept, the date, the line now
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
    else if (line.startsWith("time ")) {
      int y, mo, d, hh = 12, mm = 0;
      if (line == "time off") testOffset = 0;
      else if (sscanf(line.c_str() + 5, "%d-%d-%d %d:%d", &y, &mo, &d, &hh, &mm) >= 3) {
        struct tm t = {};
        t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = hh; t.tm_min = mm; t.tm_isdst = -1;
        testOffset = 0;
        testOffset = (long)(mktime(&t) - nowEpoch());
      }
      refreshTime();
      lifeNow();
      Serial.printf("now %04d-%02d-%02d %02d:%02d\n", nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday,
                    nowTm.tm_hour, nowTm.tm_min);
    } else if (line.startsWith("birthday ")) {
      settings.set("birthday", line.substring(9));
      readSettings();
      lifeNow();
    } else if (line == "ms") {
      if (!milestoneToday()) { strcpy(v.headline, "HAPPY 10,000TH DAY"); v.wish = shortLine(G_WISH_DAY, 0); }
      startMilestone();
    } else if (line == "lightup") { lightupAt = millis(); setMode(MD_LIGHTUP); }
    else if (line == "morning") { morningDone = -1; v.answered = false; setMode(MD_MORNING); }
    else if (line == "evening") { eveningDone = -1; eveningSel = 0; setMode(MD_EVENING); }
    else if (line == "line") { newLine(); page = PG_WORDS; setMode(MD_PAGES); }
    else if (line == "demo") {
      for (long d = logicalDay() - 300; d < logicalDay(); d++) {
        uint32_t r = esp_random() % 100;
        saveMood(d, r < 8 ? MOOD_NONE : r < 58 ? MOOD_GOOD : r < 88 ? MOOD_OKAY : MOOD_LOW);
      }
      loadMoods(nowTm.tm_year + 1900);
      Serial.println("demo: 300 evenings");
    } else if (line == "clear") {
      for (int y = 2020; y <= 2100; y++) { char k[8]; snprintf(k, sizeof k, "m%d", y); prefs.remove(k); }
      prefs.remove("seen"); prefs.remove("line"); prefs.remove("slot"); prefs.remove("mDone"); prefs.remove("eDone");
      prefs.remove("streak"); prefs.remove("msDay");
      memset(seenMarks(), 0, seenBytes());
      loadMoods(nowTm.tm_year + 1900);
      lineNow = -1;
      Serial.println("cleared");
    } else if (line == "info") {
      LineMoment m = moment();
      Serial.printf("Memento %s  %04d-%02d-%02d %02d:%02d %s  lived %ld days, week %ld, age %d, expected %.1f, left %.1f\n",
                    APP_VERSION, nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday, nowTm.tm_hour, nowTm.tm_min,
                    clockValid() ? "(clock set)" : "(clock guessed)", L.days, L.week, L.age, cfg.years, L.left);
      Serial.printf("tags %08lx  line %d (%s)  own %d  online %d %s  heap %u psram %u\n", (unsigned long)m.tags, lineNow,
                    lineNow >= 0 && lineNow < OWN_LINE ? lineText(lineNow) : "-", ownCount, settings.online(),
                    settings.address().c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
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
    Serial.println("Memento needs the screen buffer (PSRAM: OPI PSRAM).");
    while (true) delay(1000);
  }
  declareSettings();
  settings.load();
  readSettings();
  makeSounds();
  prefs.begin("memento", false);
  knownEpoch = prefs.getLong("epoch", 0);
  prefs.getBytes("seen", seenMarks(), seenBytes());
  lineNow = prefs.getInt("line", -1);
  lineSlot = prefs.getLong("slot", -1);
  morningDone = prefs.getLong("mDone", -1);
  eveningDone = prefs.getLong("eDone", -1);
  streakN = prefs.getInt("streak", 0);
  streakDay = prefs.getLong("stDay", -1);
  milestoneShown = prefs.getLong("msDay", -1);
  refreshTime();
  loadMoods(nowTm.tm_year + 1900);
  lifeNow();

  bool heldIn = JogDeck.wokeBy() == WOKE_NOT && JogDeck.held(JOG_CENTER);
  if (cfg.by) {                            // a note while the saved Wi-Fi joins (up to 10 s)
    v.screen = UI_NOTE;
    v.noteBig = "HELLO AGAIN";
    v.noteSmall = "JOINING WI-FI FOR THE DATE";
    uiDraw(fb, v);
    JogDeck.display.flush();
  }
  settings.begin(JogDeck.wokeBy() == WOKE_TIMER ? 6000 : 10000);
  if (heldIn) settings.openSetup();
  setMode(cfg.by ? MD_PAGES : MD_WELCOME);
  lastInput = turnedAt = millis();
  Serial.println("Memento " APP_VERSION " ready. Serial: u d c h, time, birthday, ms, lightup, morning, evening, line, demo, clear, info");
}

void loop() {
  uint32_t now = millis();
  serialDebug();
  settings.loop();
  if (settings.changed()) {
    bool hadBirthday = cfg.by != 0;
    readSettings();
    lifeNow();
    if (!hadBirthday && cfg.by && (mode == MD_SETUP || mode == MD_WELCOME)) {
      lightupAt = now;
      setMode(MD_LIGHTUP);               // the birthday is in: light up the life
    }
    if (lineNow >= OWN_LINE) lineNow = -1;
    drawNow = true;
  }

  // the clock from the internet, once online
  if (settings.online() && !ntpStarted) {
    configTzTime(ZONES[CITIES[cfg.city].zone].tz, "pool.ntp.org", "time.google.com");
    ntpStarted = true;
  }
  if (clockValid()) {
    static uint32_t keptAt = 0;
    if (!keptAt || now - keptAt > 600000) {
      keptAt = now;
      knownEpoch = time(nullptr);
      prefs.putLong("epoch", knownEpoch);
    }
  }

  // a new minute: the numbers again; a new day: the milestone
  static int lastMin = -1;
  static long lastDay = -1;
  refreshTime();
  if (nowMin != lastMin) {
    lastMin = nowMin;
    lifeNow();
    drawNow = true;
    if (todayDay != lastDay) {
      if (lastDay >= 0) { memset(deskHours, 0, sizeof deskHours); deskHourCount = 0; }
      lastDay = todayDay;
      if (nowTm.tm_year + 1900 != moodYearNo) loadMoods(nowTm.tm_year + 1900);
    }
  }

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE && serialEvent != JOG_NONE) { e = serialEvent; serialEvent = JOG_NONE; }
  if (e != JOG_NONE) {
    lastInput = turnedAt = now;
    backlight(100);
    if (!deskHours[nowTm.tm_hour]) { deskHours[nowTm.tm_hour] = true; deskHourCount++; }
  }

  // what comes up by itself: a milestone (once a day, from the morning on), the questions
  bool calm = mode == MD_PAGES && now - lastInput > 3000;
  if (calm && L.ok && milestoneShown != todayDay && nowMin >= min(cfg.morningMin, 9 * 60) && milestoneToday())
    startMilestone();
  else if (calm && morningDue() && !(mode == MD_MORNING)) {
    static long offered = -1;
    if (offered != logicalDay()) { offered = logicalDay(); v.answered = false; play(SND_SOFT); setMode(MD_MORNING); }
  } else if (calm && eveningDue()) {
    static long offered = -1;
    if (offered != logicalDay()) { offered = logicalDay(); eveningSel = 0; play(SND_SOFT); setMode(MD_EVENING); }
  }

  switch (mode) {
    case MD_WELCOME:
      if (e == JOG_CENTER) {
        if (!settings.online() && !settings.setupOpen()) settings.openSetup();
        setMode(MD_SETUP);
      }
      break;
    case MD_SETUP:
      if (e == JOG_HOLD) { settings.showAddress(); redrawAll(); setMode(cfg.by ? MD_PAGES : MD_SETUP); }
      else if (cfg.by && e == JOG_CENTER) { lightupAt = now; setMode(MD_LIGHTUP); }
      break;
    case MD_LIGHTUP:
      if (now - lightupAt > 6000 || (now - lightupAt > 2600 && e != JOG_NONE)) { enterPage(PG_LIFE); setMode(MD_PAGES); }
      break;
    case MD_PAGES:
      if (e != JOG_NONE) wheelPages(e);
      break;
    case MD_MORNING:
      if (!v.answered) {
        if (e == JOG_CENTER) { v.answered = true; v.answer = shortLine(G_MORNING_A, logicalDay()); answerMorning(); }
        else if (e == JOG_UP || e == JOG_DOWN) { setMode(MD_PAGES); wheelPages(e); }
        else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
        else if (now - modeAt > 30UL * 60000) setMode(MD_PAGES);   // left for later (it stays due until noon)
      } else if (e != JOG_NONE || now - bloomAt > 8000) setMode(MD_PAGES);
      if (!v.answered && !morningDue()) setMode(MD_PAGES);
      break;
    case MD_EVENING:
      if (e == JOG_UP) { if (eveningSel == 0) { setMode(MD_PAGES); wheelPages(e); } else eveningSel--; }
      else if (e == JOG_DOWN) { if (eveningSel == 2) { setMode(MD_PAGES); wheelPages(e); } else eveningSel++; }
      else if (e == JOG_CENTER) { saveEvening(); setMode(MD_SAVED); }
      else if (e == JOG_HOLD) { menuSel = 0; setMode(MD_MENU); }
      else if (!eveningDue() || now - modeAt > 60UL * 60000) setMode(MD_PAGES);
      drawNow |= e != JOG_NONE;
      break;
    case MD_SAVED:
      if (e != JOG_NONE || now - modeAt > 10000) { enterPage(PG_MOOD); setMode(MD_PAGES); }
      break;
    case MD_MILESTONE:
      if ((e != JOG_NONE && now - modeAt > 1000) || now - modeAt > 30UL * 60000) { glowing = false; light(0, 0, 0); setMode(MD_PAGES); }
      break;
    case MD_MENU:
      if (e != JOG_NONE) wheelMenu(e);
      else if (now - lastInput > 30000) setMode(MD_PAGES);
      break;
  }
  autoTurn(now);

  // the light on the back: a warm glow for a milestone, breathing slowly
  if (glowing) {
    float in = (now - glowFrom) / 2000.0f;
    float k = in < 1 ? in : 0.75f + 0.25f * cosf((now - glowFrom - 2000) / 3000.0f * 6.2832f);
    light((uint8_t)(48 * k), (uint8_t)(20 * k), (uint8_t)(4 * k));
    JogDeck.stayAwake();
  }

  // not used for a while: dim (at night more), then (if set) sleep
  bool nightTime = nowMin >= 22 * 60 || nowMin < 6 * 60;
  if (now - lastInput > 300000UL) backlight(cfg.dimNight && nightTime ? 12 : 60);
  else if (now - lastInput > 60000UL && cfg.dimNight && nightTime) backlight(30);
  if (cfg.sleepMin && !glowing && now - lastInput > cfg.sleepMin * 60000UL && mode != MD_LIGHTUP) {
    light(0, 0, 0);
    JogDeck.sleep();
  }

  // ── what the screen shows ──
  v.gentle = cfg.gentle;
  if (L.ok) {
    v.week = L.week; v.days = L.days; v.age = L.age; v.life = cfg.years < 1 ? 1 : cfg.years;
    v.lifeFrac = L.years / v.life;
    v.wkInYear = L.wkInYear;
  }
  bool moving = false;
  switch (mode) {
    case MD_WELCOME: v.screen = UI_WELCOME; break;
    case MD_SETUP: v.screen = UI_QR; setupView(); break;
    case MD_LIGHTUP: {
      v.screen = UI_WHOLE;
      float t = (now - lightupAt) / 2400.0f;
      if (t > 1) t = 1;
      float s = t * t * (3 - 2 * t);       // ease in and out
      long all = (long)L.age * 52 + L.wkInYear - 1;
      v.lit = (long)(all * s);
      v.counter = t < 1 ? v.lit + 1 : -1;
      v.wholeCaption = t < 1 ? "LIGHTING UP YOUR LIFE" : "THIS IS YOUR LIFE SO FAR";
      moving = t < 1;
      break;
    }
    case MD_PAGES:
      v.lit = v.counter = -1;
      if (!L.ok) {
        v.screen = UI_NOTE;
        v.noteBig = cfg.by ? "SETTING THE CLOCK" : "SET YOUR BIRTHDAY";
        v.noteSmall = cfg.by ? "JOIN WI-FI ON THE SETTINGS PAGE (HOLD THE WHEEL)" : "ON THE SETTINGS PAGE (HOLD THE WHEEL)";
        break;
      }
      switch (page) {
        case PG_LIFE:
          v.screen = whole ? UI_WHOLE : UI_LIFE;
          v.wholeCaption = "YOUR WHOLE LIFE";
          v.blinkOn = (now / 500) % 2 == 0;
          break;
        case PG_TODAY:
          if (yearToo) { v.screen = UI_YEAR; yearView(); }
          else { v.screen = UI_TODAY; todayView(); }
          break;
        case PG_MORE: v.screen = UI_CARD; cardView(); break;
        case PG_WORDS: v.screen = UI_WORDS; wordsView(); break;
        case PG_MOOD: {
          v.screen = UI_MOOD;
          int y = nowTm.tm_year + 1900 - mapYear;
          if (moodYearNo != y) loadMoods(y);
          v.moods = nullptr;
          static uint8_t days[366];
          v.mapDays = leap(y) ? 366 : 365;
          for (int d = 0; d < v.mapDays; d++) days[d] = moodOf(d);
          v.moods = days;
          v.jan1 = weekday(daysFromCivil(y, 1, 1));
          v.mapToday = mapYear ? -1 : (int)(logicalDay() - daysFromCivil(y, 1, 1));
          snprintf(v.mapTitle, sizeof v.mapTitle, "%d \xC2\xB7 YOUR YEAR", y);
          break;
        }
      }
      break;
    case MD_MORNING: {
      v.screen = UI_MORNING;
      v.question = shortLine(G_MORNING_Q, logicalDay());
      if (streakN <= 1) strcpy(v.streak, "A GOOD WAY TO START");
      else snprintf(v.streak, sizeof v.streak, "%d MORNINGS IN A ROW", streakN);
      uint32_t t = now - bloomAt;
      v.bloom = v.answered && t < 6 * 70 ? t / 70 : -1;
      moving = v.answered && t < 6 * 70;
      break;
    }
    case MD_EVENING:
      v.screen = UI_EVENING;
      v.question = shortLine(G_EVENING_Q, logicalDay());
      v.sel = eveningSel;
      break;
    case MD_SAVED: v.screen = UI_SAVED; break;
    case MD_MILESTONE: {
      v.screen = UI_MILESTONE;
      uint32_t t = now - modeAt;
      v.frame = t >= 7 * 80 ? 7 : t / 80;
      moving = t < 7 * 80 + 100;
      break;
    }
    case MD_MENU:
      v.screen = UI_MENU;
      v.itemCount = 4;
      v.menuSel = menuSel;
      for (int i = 0; i < 4; i++) v.items[i] = ITEMS[i];
      v.values[0] = cfg.gentle ? "ON" : "OFF";
      v.values[1] = cfg.sound ? "ON" : "OFF";
      v.values[2] = nullptr;
      if (JogDeckApps.updateAvailable()) {
        snprintf(appsValue, sizeof appsValue, "NEW %s", JogDeckApps.latest());
        v.values[3] = appsValue;
      } else v.values[3] = nullptr;
      break;
  }

  // ── draw: 30 frames a second while something moves, the blink twice a second, else on change ──
  static uint32_t lastFrame = 0;
  static bool lastBlink = false;
  bool blinkChanged = v.screen == UI_LIFE && v.blinkOn != lastBlink;
  if (!drawNow && !blinkChanged && !(moving && now - lastFrame >= 33)) { delay(2); return; }
  lastBlink = v.blinkOn;
  drawNow = false;
  lastFrame = now;
  uiDraw(fb, v);
  if (v.screen == UI_QR) settings.drawQr(208, 0, 76, LB_RGB(0x0E, 0x14, 0x20), LB_RGB(0xF4, 0xF1, 0xEA));
  JogDeck.display.flush();
}
