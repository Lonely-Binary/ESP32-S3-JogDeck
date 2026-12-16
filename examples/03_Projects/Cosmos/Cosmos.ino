// Cosmos - a solar-system clock, the stars above you, planet cards and a quiz, eclipses and meteor showers, all offline
/*
  Cosmos - a small planetarium for JogDeck.

  Four modes (hold the wheel IN for the menu):
    Clock    the solar system in 3D, the planets running round the Sun from
             where they really are today, and the time, the date, Unix time
             and the seconds since the Big Bang. UP / DOWN: faster / slower.
             Press: stop at today's real places, press again: run.
    Sky      the sky above your city now, as a panorama along the horizon.
             Hold UP / DOWN: turn. Press: stars only, + constellations,
             + bright star names. The bottom line tells what is in the middle.
    Planets  a card for the Sun, the planets, Pluto and the Moon; the facts turn
             by themselves. UP / DOWN: the next card. Press: a quiz.
    Events   what is coming: eclipses, meteor showers, full Moons, planets at
             their best and close together, with a countdown. UP / DOWN: the
             list. Press: the details (press again: the next page).
  The menu also has your birthday's solar system, the phone page, the sound and
  the Apps screen.

  Everything is worked out on JogDeck from the time and your place: the planets
  (JPL's orbital elements), the Moon and the Sun (Meeus), 1,630 stars (the Yale
  Bright Star Catalogue), the eclipses from 2026 to 2046 (made from JPL's DE421)
  and the meteor showers. Wi-Fi is only used to set the clock; without Wi-Fi
  the clock can be set from the phone page. Your place stays on JogDeck.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck

  Design: "Planetarium" - font Space Grotesk (SIL OFL 1.1). All art is original.
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>
#include <sys/time.h>
#include <time.h>
#include "Ui.h"
#include "Astro.h"
#include "Facts.h"
#include "Events.h"
#include "Sounds.h"
#include "zones.h"
#include "cities.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

enum Mode : uint8_t { M_ORRERY, M_SKY, M_PLANETS, M_EVENTS, M_MENU, M_PHONE, M_WELCOME, M_REMIND, M_NOCLOCK };

JogDeckSettings settings("Cosmos", APP_VERSION);
static Preferences prefs;
static UiView v;

// ── Settings ────────────────────────────────────────────────────────────────
static bool   placeOk = false;
static double placeLat = 0, placeLon = 0;
static char   placeName[20] = "";
static int    remindMode = 3, volumeLevel = 2, bright = 80, sleepMin = 0;
static bool   lightOn = true;
static double birthday = 0;                    // Unix time, local noon (0: not set)
static int    birthY = 0, birthM = 0, birthD = 0;
static char   cityOptions[1400], zoneOptions[2700];
static const int VOLUME[4] = {0, 15, 30, 50};
static const char *VOLUME_NAMES[4] = {"OFF", "LOW", "MID", "HIGH"};
static bool   eventsDirty = true;

static void applyBirthday() {
  int y, m, d;
  birthday = 0;
  String b = settings.get("birthday");
  if (sscanf(b.c_str(), "%d-%d-%d", &y, &m, &d) == 3 && y >= 1000 && y <= 2999 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
    birthY = y; birthM = m; birthD = d;
    birthday = 1;   // worked out when shown (it needs the time zone)
  }
}

static void applySettings() {
  int c = (int)settings.getInt("city");
  placeOk = false;
  if (c >= 2 && c - 2 < CITY_COUNT) {
    const City &ci = CITIES[c - 2];
    placeLat = ci.lat;
    placeLon = ci.lon;
    snprintf(placeName, sizeof placeName, "%s", ci.name);
    placeOk = true;
  } else if (c == 1) {
    float la, lo;
    String w = settings.get("where");
    w.replace(",", " ");
    if (sscanf(w.c_str(), "%f %f", &la, &lo) == 2 && fabsf(la) <= 90 && fabsf(lo) <= 180) {
      placeLat = la;
      placeLon = lo;
      String n = settings.get("place");
      snprintf(placeName, sizeof placeName, "%s", n.length() ? n.c_str() : "MY PLACE");
      placeOk = true;
    }
  }
  for (char *p = placeName; *p; p++) *p = (char)toupper((uint8_t)*p);
  int tz = (int)settings.getInt("tz");
  int zone = tz >= 1 && tz - 1 < ZONE_COUNT ? tz - 1 : placeOk ? nearestCityZone(placeLat, placeLon) : 21;
  if (tz == 0 && c >= 2 && c - 2 < CITY_COUNT) zone = CITIES[c - 2].zone;
  setenv("TZ", ZONES[zone].tz, 1);
  tzset();
  remindMode = constrain((int)settings.getInt("remind"), 0, 3);
  volumeLevel = constrain((int)settings.getInt("sound"), 0, 3);
  lightOn = settings.getBool("light");
  bright = settings.getInt("bright");
  sleepMin = settings.getInt("sleep");
  applyBirthday();
  JogDeck.brightness(bright);
  JogDeck.speaker.volume(VOLUME[volumeLevel]);
  eventsDirty = true;
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }
static double nowPrecise() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return tv.tv_sec + tv.tv_usec / 1e6;
}
static void setClock(double t) {
  struct timeval tv = {(time_t)t, 0};
  settimeofday(&tv, nullptr);
  eventsDirty = true;
}
// The page's "set the clock" field: UTC seconds, used once
static void applyTypedTime() {
  long t = settings.get("clock").toInt();
  if (!t) return;
  settings.set("clock", "");
  if (t < 1700000000) return;
  setClock(t);
  prefs.putLong64("t", t);
  Serial.printf("clock set from the page: %ld\n", t);
}
// Keep the time now and then, so a power cut without Wi-Fi only loses a little
static void keepTime() {
  static uint32_t last = 0;
  if (!clockSet() || (last && millis() - last < 600000)) return;
  last = millis();
  prefs.putLong64("t", (int64_t)time(nullptr));
}

// Local noon of any date (a birthday): the zone's offset of today, and the
// calendar worked out here
static long tzOffsetNow() {
  time_t t = time(nullptr);
  struct tm lt, gt;
  localtime_r(&t, &lt);
  gmtime_r(&t, &gt);
  long d = (lt.tm_hour - gt.tm_hour) * 3600L + (lt.tm_min - gt.tm_min) * 60L;
  int dd = lt.tm_yday - gt.tm_yday;
  if (dd > 1) dd = -1;
  if (dd < -1) dd = 1;
  return d + dd * 86400L;
}
static double fromCivil(int y, int m, int d, int hour) {   // local time -> Unix
  y -= m <= 2;
  long long era = (y >= 0 ? y : y - 399) / 400;
  long long yoe = y - era * 400;
  long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long long days = era * 146097 + doe - 719468;
  return days * 86400.0 + hour * 3600.0 - tzOffsetNow();
}
static const char *MON[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

// ── Modes ───────────────────────────────────────────────────────────────────
static Mode mode = M_ORRERY, lastMode = M_ORRERY;   // lastMode: the mode the menu and reminders go back to
static uint32_t lastInput = 0;
// Milliseconds since the wheel was last used (millis() now: lastInput may be newer than a loop's start time)
static uint32_t sinceInput() { return millis() - lastInput; }
static bool welcomeSkipped = false;
static bool flushNext = true;

// ── Lights and sound ────────────────────────────────────────────────────────
static uint8_t *wavs[SND_COUNT];
static size_t   wavLen[SND_COUNT];
static void makeSounds() {
  for (int i = 0; i < SND_COUNT; i++) {
    wavLen[i] = soundBytes(i);
    wavs[i] = (uint8_t *)ps_malloc(wavLen[i]);
    if (wavs[i]) makeSound(i, wavs[i]);
  }
}
static void play(int id) {
  if (!volumeLevel || !wavs[id]) return;
  JogDeck.speaker.stop();
  JogDeck.speaker.playWav(wavs[id], wavLen[id]);
}
static bool glowOn = false;
static uint32_t glowAt = 0;
static void lights(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last < 40) return;
  last = ms;
  if (!lightOn || !glowOn) { JogDeck.rgb(0, 0, 0); return; }
  float t = (int32_t)(ms - glowAt) / 1000.0f;   // (glowAt may be a moment newer than ms)
  if (t < 0) t = 0;
  if (t > 120) { glowOn = false; return; }
  float rise = t < 4 ? t / 4 : 1;                   // a soft blue breath, like starlight
  float a = rise * (0.55f + 0.45f * sinf(t * 1.8f));
  JogDeck.rgb((uint8_t)(10 * a), (uint8_t)(22 * a), (uint8_t)(48 * a));
}

// ── Clock ───────────────────────────────────────────────────────────────────
static OrreryMode orb = ORB_TODAY;
static double orbT = 0;                 // the birthday shown
static int spin = 2, spinGo = 2;        // how fast the planets run: 0 still (today's real places) .. 4
static uint32_t spinShownAt = 0;        // when the speed was changed (shown for a moment)
static int simHeld = 0;                 // serial "U" / "D": hold up / down (0 none, 1 up, -1 down)
static const char *DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

static void clockView(uint32_t ms) {
  v.screen = UI_ORRERY;
  v.orb = orb;
  v.line3[0] = v.line4[0] = 0;
  if (orb == ORB_BIRTHDAY) {
    v.speed = 0;
    v.now = orbT;
    snprintf(v.date1, sizeof v.date1, "%s %02d", MON[birthM - 1], birthD);
    snprintf(v.date2, sizeof v.date2, "%d", birthY);
    strcpy(v.line3, "YOUR BIRTHDAY");
    long days = (long)floor((nowPrecise() - orbT) / 86400 + 0.5);
    char n[16];
    snprintf(n, sizeof n, "%ld", labs(days));
    char g[20] = "";                    // with thousands commas
    int len = strlen(n), k = 0;
    for (int i = 0; i < len; i++) {
      if (i && (len - i) % 3 == 0) g[k++] = ',';
      g[k++] = n[i];
    }
    g[k] = 0;
    snprintf(v.line4, sizeof v.line4, days >= 0 ? "%s DAYS AGO" : "IN %s DAYS", g);
    return;
  }
  v.speed = spin;
  v.now = nowPrecise();
  time_t t = (time_t)v.now;
  struct tm lt;
  localtime_r(&t, &lt);
  snprintf(v.date1, sizeof v.date1, "%02d:%02d:%02d", lt.tm_hour, lt.tm_min, lt.tm_sec);
  snprintf(v.date2, sizeof v.date2, "%s %d %s %d", DAYS[lt.tm_wday], lt.tm_mday, MON[lt.tm_mon], lt.tm_year + 1900);
  if (spinShownAt && (int32_t)(ms - spinShownAt) < 2000) {
    if (spin) snprintf(v.line3, sizeof v.line3, "SPEED %d / 4", spin);
    else strcpy(v.line3, "TODAY'S REAL PLACES");
  }
}
static void setSpin(int s) {
  spin = constrain(s, 0, 4);
  spinShownAt = millis();
  prefs.putUChar("spin", spin);
  play(SND_TICK);
}
static void openBirthday() {
  mode = M_ORRERY;
  lastMode = M_ORRERY;
  if (!birthday) { orb = ORB_TODAY; return; }
  orbT = fromCivil(birthY, birthM, birthD, 12);
  orb = ORB_BIRTHDAY;
  play(SND_SPARKLE);
}

// ── Sky ─────────────────────────────────────────────────────────────────────
static float heading = 180;
static int skyLayer = 1;
static uint32_t panStart = 0, panLast = 0;
static void skyPan(uint32_t ms) {
  bool up = JogDeck.held(JOG_UP) || simHeld == 1, dn = JogDeck.held(JOG_DOWN) || simHeld == -1;
  if (up == dn) { panStart = 0; v.panning = false; return; }
  if (!panStart) panStart = panLast = ms;
  float held = (ms - panStart) / 1000.0f;
  float rate = held < 0.8f ? 30 : held < 2.0f ? 60 : 110;   // degrees a second
  heading += (up ? 1 : -1) * rate * (ms - panLast) / 1000.0f;
  panLast = ms;
  heading = fmodf(heading + 360, 360);
  v.panning = true;
  lastInput = ms;
}
static void skyView() {
  v.screen = UI_SKY;
  v.now = nowPrecise();
  v.lat = placeLat;
  v.lon = placeLon;
  v.heading = heading;
  v.layer = skyLayer;
}

// ── Planets and quiz ────────────────────────────────────────────────────────
static int card = 3, cardPage = 0;
static uint32_t cardAt = 0;
static bool quizOn = false, quizShown = false;
static int quizOrder[64], quizN = 0, quizI = 0, quizChoice = 0, streak = 0;
static uint32_t resultAt = 0;
static void newQuiz() {
  quizN = quizCount();
  if (quizN > 64) quizN = 64;
  for (int i = 0; i < quizN; i++) quizOrder[i] = i;
  for (int i = quizN - 1; i > 0; i--) {
    int j = esp_random() % (i + 1);
    int t = quizOrder[i]; quizOrder[i] = quizOrder[j]; quizOrder[j] = t;
  }
  quizI = 0;
}
static void planetsView(uint32_t ms) {
  if (!quizOn) {
    uint32_t wait = cardPage == 0 ? 5000 : 3500;      // the facts turn by themselves
    if ((int32_t)(ms - cardAt) > (int32_t)wait) { cardAt = ms; cardPage = (cardPage + 1) % CARD_PAGES; }
    v.screen = UI_CARD;
    fillCard(v, card, cardPage, clockSet() ? nowPrecise() : 1798000000);
    return;
  }
  const Question &q = quizQuestion(quizOrder[quizI]);
  if (!quizShown) {
    v.screen = UI_QUIZ;
    snprintf(v.question, sizeof v.question, "%s", q.q);
    snprintf(v.answer, sizeof v.answer, "%s", q.choice[quizChoice]);
    v.answerBody = q.body[quizChoice];
    snprintf(v.answerIndex, sizeof v.answerIndex, "%d / 4", quizChoice + 1);
    v.streak = streak;
  } else {
    v.screen = UI_QUIZ_RESULT;
    v.correct = quizChoice == q.answer;
    snprintf(v.resultLine, sizeof v.resultLine, "%s", q.why);
    v.answerBody = q.body[q.answer];
    v.streak = streak;
    v.resultAt = resultAt;
  }
}

// ── Events ──────────────────────────────────────────────────────────────────
#define MAX_EVENTS 48
static Event evs[MAX_EVENTS];
static int evN = 0, evSel = 0, evPage = 0;
static bool evDetail = false;
static double evBuiltAt = 0;
static double lastRemind = 0;          // the last reminder moment that went off
static Event remEv;
static double remAt = 0;

// The list takes a few seconds to work out, so a task on the other core does it
// while the screen keeps moving; the loop takes the answer when it is ready.
static Event evNew[MAX_EVENTS];
static volatile int evNewN = -1;           // -1: nothing new
static volatile bool evBusy = false;
static double evAskT = 0, evAskLat = 0, evAskLon = 0;
static TaskHandle_t evTask = nullptr;
static void eventTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    uint32_t t0 = millis();
    double now = evAskT;
    int n = buildEvents(now - 3 * 3600, evAskLat, evAskLon, evNew, MAX_EVENTS);
    int k = 0;                              // drop the ones that are over
    for (int i = 0; i < n; i++)
      if (eventTime(evNew[i]) > now - 2 * 3600) evNew[k++] = evNew[i];
    Serial.printf("events: %d in %u ms\n", k, (unsigned)(millis() - t0));
    evNewN = k;
    evBusy = false;
  }
}
static void buildList() {
  eventsDirty = false;
  if (!clockSet() || !placeOk) { evN = 0; return; }
  if (evBusy) { eventsDirty = true; return; }   // again when this one is done
  evAskT = nowPrecise();
  evAskLat = placeLat;
  evAskLon = placeLon;
  evBuiltAt = evAskT;
  evBusy = true;
  if (!evTask) xTaskCreatePinnedToCore(eventTask, "events", 16384, nullptr, 0, &evTask, 0);   // idle priority: Wi-Fi first
  xTaskNotifyGive(evTask);
}
static void takeList() {
  if (evNewN < 0) return;
  double keep = evN && evSel < evN ? evs[evSel].t : 0;
  memcpy(evs, evNew, sizeof(Event) * evNewN);
  evN = evNewN;
  evNewN = -1;
  evSel = 0;
  for (int i = 0; i < evN; i++) if (evs[i].t == keep) evSel = i;
  if (evDetail && !evN) evDetail = false;
}
static void eventsView() {
  double now = nowPrecise();
  if (!evN) {
    v.screen = UI_MESSAGE;
    strcpy(v.big, evBusy ? "Working it out" : "No events yet");
    strcpy(v.line1, evBusy ? "A FEW SECONDS..." : placeOk ? "WAITING FOR THE CLOCK" : "SET YOUR CITY ON THE PHONE PAGE");
    strcpy(v.line2, "HOLD: MENU");
    v.corner[0] = 0;
    v.qrSpace = false;
    return;
  }
  v.evIndex = evSel;
  v.evCount = evN;
  if (!evDetail) {
    v.screen = UI_EVENTS;
    eventListView(evs[evSel], now, v);
  } else {
    v.screen = UI_EVENT;
    int pages = eventDetailView(evs[evSel], now, evPage, v);
    v.dPage = evPage;
    v.dPages = pages;
  }
}
// Worth a reminder: what can be seen from here and does not happen every two weeks
static bool remindable(const Event &e) {
  if (!e.visible) return false;
  switch (e.kind) {
    case EV_SOLAR: case EV_LUNAR: case EV_METEOR: case EV_CONJUNCTION: return true;
    case EV_OPPOSITION: return e.a == MARS || e.a == JUPITER || e.a == SATURN;
    case EV_FULL: return e.amount < 361000;   // supermoons only
    default: return false;
  }
}
// The next reminder moment after t (0: none)
static double nextReminder(double t, int *which = nullptr) {
  double best = 0;
  for (int i = 0; i < evN; i++) {
    if (!remindable(evs[i])) continue;
    double et = eventTime(evs[i]);
    const double LEAD[2] = {86400, 3600};
    for (int k = 0; k < 2; k++) {
      if (!(remindMode & (k ? 2 : 1))) continue;
      double at = et - LEAD[k];
      if (at > t && (!best || at < best)) { best = at; if (which) *which = i; }
    }
  }
  return best;
}
static void watchReminders(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last < 5000 || !remindMode || !evN || mode == M_REMIND) return;
  last = ms;
  double now = nowPrecise();
  int i = -1;
  double at = nextReminder(lastRemind > now - 1800 ? lastRemind : now - 1800, &i);
  if (!at || at > now || i < 0) return;
  lastRemind = at;
  prefs.putDouble("rem", lastRemind);
  remEv = evs[i];
  remAt = at;
  if (mode != M_MENU && mode != M_PHONE) lastMode = mode;
  mode = M_REMIND;
  glowOn = true;
  glowAt = ms;
  play(SND_REMIND);
  JogDeck.stayAwake();
  Serial.printf("reminder: %s\n", eventName(remEv));
}

// ── Menu ────────────────────────────────────────────────────────────────────
enum { I_ORRERY, I_SKY, I_PLANETS, I_EVENTS, I_BIRTHDAY, I_PHONE, I_SOUND, I_APPS, I_COUNT };
static const char *MENU_NAMES[I_COUNT] = {"Clock", "Sky", "Planets", "Events", "Birthday", "Phone", "Sound", "Apps"};
static int menuSel = 0;
static void menuView() {
  v.screen = UI_MENU;
  v.item = menuSel;
  v.itemCount = I_COUNT;
  v.itemName = MENU_NAMES[menuSel];
  switch (menuSel) {
    case I_ORRERY: strcpy(v.itemSub, "THE SOLAR SYSTEM CLOCK"); break;
    case I_SKY: strcpy(v.itemSub, placeOk ? "THE STARS ABOVE YOU" : "SET YOUR CITY FIRST"); break;
    case I_PLANETS: strcpy(v.itemSub, "CARDS AND A QUIZ"); break;
    case I_EVENTS: strcpy(v.itemSub, "WHAT'S COMING UP"); break;
    case I_BIRTHDAY:
      if (birthday) snprintf(v.itemSub, sizeof v.itemSub, "%s %d, %d", MON[birthM - 1], birthD, birthY);
      else strcpy(v.itemSub, "SET IT ON THE PHONE PAGE");
      break;
    case I_PHONE: strcpy(v.itemSub, "SETTINGS \xC2\xB7 CLOCK"); break;
    case I_SOUND: snprintf(v.itemSub, sizeof v.itemSub, "SOUND \xC2\xB7 %s", VOLUME_NAMES[volumeLevel]); break;
    case I_APPS:
      if (JogDeckApps.updateAvailable()) snprintf(v.itemSub, sizeof v.itemSub, "NEW %s", JogDeckApps.latest());
      else strcpy(v.itemSub, "UPDATE \xC2\xB7 MORE PROGRAMS");
      break;
  }
}
static void phoneView() {
  v.screen = UI_MESSAGE;
  v.qrSpace = true;
  strcpy(v.corner, "PHONE SETTINGS");
  strcpy(v.big, "Scan me");
  if (settings.online()) {
    String a = settings.address();
    if (a.startsWith("http://")) a = a.substring(7);
    snprintf(v.line1, sizeof v.line1, "%s", a.c_str());
    strcpy(v.line2, "CITY \xC2\xB7 BIRTHDAY \xC2\xB7 REMINDERS");
  } else {
    snprintf(v.line1, sizeof v.line1, "WI-FI %s", settings.apName());
    strcpy(v.line2, "THEN SET THE CITY AND CLOCK");
  }
}
static void welcomeView() {
  v.screen = UI_WELCOME;
}
static void noClockView() {
  v.screen = UI_MESSAGE;
  v.qrSpace = false;
  strcpy(v.corner, "COSMOS");
  strcpy(v.big, "No clock yet");
  strcpy(v.line1, settings.online() ? "ASKING THE INTERNET..." : "WI-FI, OR SET IT ON THE PHONE PAGE");
  strcpy(v.line2, "HOLD: MENU");
}
static void reminderView() {
  v.screen = UI_REMINDER;
  eventReminderView(remEv, nowPrecise(), v);
}

static void buildView(uint32_t ms) {
  v.qrSpace = false;
  switch (mode) {
    case M_MENU: menuView(); return;
    case M_PHONE: phoneView(); return;
    case M_WELCOME: welcomeView(); return;
    case M_REMIND: reminderView(); return;
    case M_NOCLOCK: noClockView(); return;
    default: break;
  }
  if (!clockSet() && mode != M_PLANETS) { noClockView(); return; }
  switch (mode) {
    case M_ORRERY: clockView(ms); break;
    case M_SKY:
      if (placeOk) skyView();
      else {
        v.screen = UI_MESSAGE;
        strcpy(v.corner, "SKY");
        strcpy(v.big, "Where are you?");
        strcpy(v.line1, "SET YOUR CITY ON THE PHONE PAGE");
        strcpy(v.line2, "HOLD: MENU \xC2\xB7 PHONE");
      }
      break;
    case M_PLANETS: planetsView(ms); break;
    case M_EVENTS: eventsView(); break;
    default: break;
  }
}

// ── The wheel ───────────────────────────────────────────────────────────────
static void openMode(Mode m) {
  mode = m;
  lastMode = m;
  flushNext = true;
  switch (m) {
    case M_ORRERY: orb = ORB_TODAY; break;
    case M_PLANETS: quizOn = false; cardPage = 0; cardAt = millis(); break;
    case M_EVENTS: evDetail = false; evPage = 0; if (!evN && !evBusy) buildList(); break;
    default: break;
  }
}
static void openApps() {
  JogDeckApps.open();               // its own screen; back here when it closes
  mode = lastMode;
  flushNext = true;
}
static void menuPress() {
  switch (menuSel) {
    case I_ORRERY: openMode(M_ORRERY); break;
    case I_SKY: openMode(M_SKY); break;
    case I_PLANETS: openMode(M_PLANETS); break;
    case I_EVENTS: openMode(M_EVENTS); break;
    case I_BIRTHDAY:
      if (birthday) { lastMode = M_ORRERY; openBirthday(); }
      else mode = M_PHONE;
      break;
    case I_PHONE:
      if (!settings.online() && !settings.setupOpen()) settings.openSetup();
      mode = M_PHONE;
      break;
    case I_SOUND:
      volumeLevel = (volumeLevel + 1) % 4;
      settings.set("sound", (long)volumeLevel);
      JogDeck.speaker.volume(VOLUME[volumeLevel]);
      play(SND_BLIP);
      break;
    case I_APPS: openApps(); break;
  }
}

static void onWheel(JogEvent e) {
  uint32_t ms = millis();
  lastInput = ms;
  if (mode == M_REMIND) {               // any touch: the reminder is seen
    glowOn = false;
    mode = lastMode;
    if (e == JOG_CENTER) { openMode(M_EVENTS); for (int i = 0; i < evN; i++) if (evs[i].t == remEv.t) evSel = i; }
    return;
  }
  if (mode == M_WELCOME) { welcomeSkipped = true; mode = M_ORRERY; return; }
  if (mode == M_PHONE) { mode = lastMode == M_PHONE ? M_ORRERY : lastMode; return; }
  if (e == JOG_HOLD) {
    if (mode == M_MENU) { mode = lastMode; return; }
    lastMode = mode == M_NOCLOCK ? M_ORRERY : mode;
    static const int ITEM_OF[4] = {I_ORRERY, I_SKY, I_PLANETS, I_EVENTS};
    menuSel = lastMode <= M_EVENTS ? ITEM_OF[lastMode] : 0;
    if (mode == M_ORRERY && orb == ORB_BIRTHDAY) menuSel = I_BIRTHDAY;
    mode = M_MENU;
    play(SND_TICK);
    return;
  }
  switch (mode) {
    case M_MENU:
      if (e == JOG_UP) { menuSel = (menuSel + I_COUNT - 1) % I_COUNT; play(SND_TICK); }
      if (e == JOG_DOWN) { menuSel = (menuSel + 1) % I_COUNT; play(SND_TICK); }
      if (e == JOG_CENTER) menuPress();
      break;
    case M_ORRERY:
      if (orb == ORB_BIRTHDAY) { if (e == JOG_CENTER) orb = ORB_TODAY; break; }
      if (e == JOG_UP) setSpin(spin + 1);
      if (e == JOG_DOWN) setSpin(spin - 1);
      if (e == JOG_CENTER) {            // still (today's real places) <-> running
        if (spin) { spinGo = spin; setSpin(0); }
        else setSpin(spinGo);
      }
      break;
    case M_SKY:
      if (e == JOG_CENTER) { skyLayer = (skyLayer + 1) % 3; play(SND_TICK); }
      break;
    case M_PLANETS:
      if (!quizOn) {
        if (e == JOG_UP) { card = (card + CARD_COUNT - 1) % CARD_COUNT; cardPage = 0; cardAt = ms; }
        if (e == JOG_DOWN) { card = (card + 1) % CARD_COUNT; cardPage = 0; cardAt = ms; }
        if (e == JOG_CENTER) { quizOn = true; quizShown = false; quizChoice = 0; if (!quizN) newQuiz(); }
      } else if (!quizShown) {
        if (e == JOG_UP) quizChoice = (quizChoice + 3) % 4;
        if (e == JOG_DOWN) quizChoice = (quizChoice + 1) % 4;
        if (e == JOG_CENTER) {
          const Question &q = quizQuestion(quizOrder[quizI]);
          bool right = quizChoice == q.answer;
          streak = right ? streak + 1 : 0;
          quizShown = true;
          resultAt = ms;
          play(right ? SND_RIGHT : SND_WRONG);
          if (right && streak > (int)prefs.getInt("best", 0)) prefs.putInt("best", streak);
        }
      } else if (e == JOG_CENTER) {
        quizShown = false;
        quizChoice = 0;
        if (++quizI >= quizN) newQuiz();
      }
      break;
    case M_EVENTS:
      if (!evN) break;
      if (!evDetail) {
        if (e == JOG_UP && evSel > 0) { evSel--; play(SND_TICK); }
        if (e == JOG_DOWN && evSel < evN - 1) { evSel++; play(SND_TICK); }
        if (e == JOG_CENTER) { evDetail = true; evPage = 0; }
      } else {
        if (e == JOG_CENTER) {
          UiView tmp;
          int pages = eventDetailView(evs[evSel], nowPrecise(), 0, tmp);
          if (++evPage >= pages) { evDetail = false; evPage = 0; }
        }
        if (e == JOG_UP || e == JOG_DOWN) {   // the next / previous event, still in details
          if (e == JOG_UP && evSel > 0) evSel--;
          if (e == JOG_DOWN && evSel < evN - 1) evSel++;
          evPage = 0;
        }
      }
      break;
    default:
      break;
  }
}

// ── Serial debug: the wheel, screenshots, test states ────────────────────────
//   u d c h       up, down, press, hold
//   U / D         start / stop holding up / down (turning the sky)
//   shot          the frame buffer, raw RGB565
//   i             memory, clock, place, the next events and reminder
//   time N        set the clock to Unix time N
//   r             show a reminder for the next event now
//   place N       choose city N of the settings page's list (2 = the first city)
static String cmd;
static uint32_t frames = 0, drawUs = 0;   // frames sent, and the time the last one took to draw
static uint32_t gapMax = 0, drawMax = 0, flushMax = 0, gapSlow = 0;   // the worst since the last "i"; frames over 45 ms
extern uint32_t uiProf[6];
static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}
static void info() {
  time_t t = time(nullptr);
  char s[32];
  strftime(s, sizeof s, "%Y-%m-%d %H:%M:%S", localtime(&t));
  Serial.printf("heap %u, psram %u, wifi %s %s, clock %s (%s), mode %d, place %s\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getFreePsram(), settings.online() ? "on" : "off", WiFi.localIP().toString().c_str(),
                clockSet() ? "set" : "not set", s, mode, placeOk ? "set" : "not set");
  static uint32_t lastFrames = 0, lastAt = 0;
  Serial.printf("%.1f frames a second, drawing %u us\n", (frames - lastFrames) * 1000.0f / (millis() - lastAt + 1), (unsigned)drawUs);
  lastFrames = frames;
  lastAt = millis();
  Serial.printf("slow frames (over 45 ms): %u\n", (unsigned)gapSlow);
  gapSlow = 0;
  Serial.printf("worst: gap %u ms, draw %u us, flush %u us; parts bg %u belt %u trails %u planets %u\n", (unsigned)gapMax,
                (unsigned)drawMax, (unsigned)flushMax, (unsigned)uiProf[0], (unsigned)uiProf[1], (unsigned)uiProf[2], (unsigned)uiProf[3]);
  gapMax = drawMax = flushMax = 0;
  memset(uiProf, 0, sizeof uiProf);
  for (int i = 0; i < evN && i < 8; i++) {
    time_t et = (time_t)eventTime(evs[i]);
    strftime(s, sizeof s, "%Y-%m-%d %H:%M", localtime(&et));
    Serial.printf("  %s %s%s\n", s, eventName(evs[i]), evs[i].visible ? "" : " (not here)");
  }
  double r = nextReminder(nowPrecise());
  if (r) { time_t rt = (time_t)r; strftime(s, sizeof s, "%Y-%m-%d %H:%M", localtime(&rt)); Serial.printf("next reminder %s\n", s); }
}
static void testReminder() {
  int i = -1;
  nextReminder(nowPrecise(), &i);
  if (i < 0) { Serial.println("no reminder coming"); return; }
  remEv = evs[i];
  if (mode != M_MENU && mode != M_PHONE && mode != M_REMIND) lastMode = mode;
  mode = M_REMIND;
  glowOn = true;
  glowAt = millis();
  play(SND_REMIND);
}
static JogEvent fromSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchirUD", c)) {
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'i': info(); break;
        case 'r': testReminder(); break;
        case 'U': simHeld = simHeld == 1 ? 0 : 1; break;
        case 'D': simHeld = simHeld == -1 ? 0 : -1; break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      else if (cmd.startsWith("time ")) { setClock(atof(cmd.substring(5).c_str())); Serial.println("clock set"); }
      else if (cmd.startsWith("place ")) { settings.set("city", cmd.substring(6).toInt()); applySettings(); Serial.printf("city %s\n", placeName); }
      cmd = "";
    } else if (cmd.length() < 24) {
      cmd += c;
    }
  }
  return JOG_NONE;
}

// ── Setup and loop ──────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project

  int n = snprintf(cityOptions, sizeof cityOptions, "Not set yet|Other place (type it below)");
  for (int i = 0; i < CITY_COUNT; i++) n += snprintf(cityOptions + n, sizeof cityOptions - n, "|%s", CITIES[i].name);
  n = snprintf(zoneOptions, sizeof zoneOptions, "Automatic (from the city)");
  for (int z = 0; z < ZONE_COUNT; z++) {
    char off[12];
    zoneOffset(z, off, sizeof off);
    n += snprintf(zoneOptions + n, sizeof zoneOptions - n, "|%s %s", off, ZONES[z].places);
  }
  settings.group("Your place");
  settings.choice("city", "City", cityOptions, 0,
                  "For the sky, the times and the events seen from your place. It stays on JogDeck: it is never sent anywhere.");
  settings.text("place", "Other place: name", "", "A short name, e.g. Home");
  settings.text("where", "Other place: latitude, longitude", "",
                "In degrees, south and west negative, e.g. -33.87, 151.21 (a map app shows them)");
  settings.choice("tz", "Time zone", zoneOptions, 0, "Times on the screen are in this zone (summer time included).");
  settings.group("Clock");
  settings.dateTime("clock", "Set the clock",
                    "Only needed without Wi-Fi: with Wi-Fi the clock sets itself. Tap \"Use this phone's time\".");
  settings.group("You");
  settings.text("birthday", "Your birthday", "", "As YYYY-MM-DD, e.g. 1990-07-21: the menu's Birthday shows the planets on that day.");
  settings.group("Reminders");
  settings.choice("remind", "Remind me", "Never|The day before|An hour before|The day before and an hour before", 3,
                  "For eclipses, meteor showers and planets seen from your place.");
  settings.toggle("light", "Light on the back at reminders", true);
  settings.group("Sound and screen");
  settings.choice("sound", "Sound", "Off|Low|Mid|High", 2);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.number("sleep", "Sleep when left alone (minutes, 0 = never)", 0, 0, 60,
                  "For a battery. JogDeck wakes by itself for the next reminder; press the wheel to wake it.");
  settings.load();
  prefs.begin("cosmos", false);
  applySettings();
  lastRemind = prefs.getDouble("rem", 0);
  streak = 0;
  if (!clockSet()) {                    // after a power cut: the last time we knew (Wi-Fi or the page sets it right)
    int64_t t = prefs.getLong64("t", 0);
    if (t > 1700000000) setClock((double)t);
  }
  makeSounds();
  spin = constrain((int)prefs.getUChar("spin", 2), 0, 4);
  if (spin) spinGo = spin;

  if (clockSet()) { clockView(millis()); uiDraw(JogDeck.display.framebuffer(), v, millis()); JogDeck.display.flush(); }
  settings.begin(JogDeck.wokeBy() == WOKE_TIMER ? 6000 : 10000);
  if (settings.online()) configTzTime(getenv("TZ") ? getenv("TZ") : "UTC0", "pool.ntp.org", "time.google.com");
  mode = M_ORRERY;
  lastInput = millis();
  if (clockSet()) buildList();
}

void loop() {
  uint32_t ms = millis();
  settings.loop();

  static bool wasOnline = false;
  bool online = settings.online();
  if (online != wasOnline) {
    wasOnline = online;
    if (online) configTzTime(getenv("TZ") ? getenv("TZ") : "UTC0", "pool.ntp.org", "time.google.com");
  }
  if (settings.changed()) { applySettings(); applyTypedTime(); }
  // first use: the welcome screen while the setup network is open, or until a city is set
  bool needsSetup = (settings.setupOpen() && !online) || (online && !placeOk);
  if (needsSetup && !welcomeSkipped && mode != M_PHONE && mode != M_MENU && mode != M_REMIND) mode = M_WELCOME;
  if (mode == M_WELCOME && (!needsSetup || welcomeSkipped)) mode = M_ORRERY;
  keepTime();

  // the events: again when the place or the clock changed, and every 6 hours
  static bool hadClock = clockSet();
  if (clockSet() && !hadClock) eventsDirty = true;
  hadClock = clockSet();
  if (eventsDirty || (evBuiltAt && nowPrecise() - evBuiltAt > 6 * 3600)) buildList();
  takeList();

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);
  if (mode == M_SKY) skyPan(ms);
  watchReminders(ms);
  if (mode == M_REMIND && sinceInput() > 120000 && (int32_t)(ms - glowAt) > 120000) { mode = lastMode; glowOn = false; }
  // left alone: out of the menu after 2 minutes
  if ((mode == M_MENU || mode == M_PHONE) && sinceInput() > 120000) mode = lastMode == M_PHONE ? M_ORRERY : lastMode;
  lights(ms);

  // asleep when left alone (if set), waking for the next reminder
  if (sleepMin && mode != M_REMIND && mode != M_WELCOME && JogDeck.idle() > (uint32_t)sleepMin * 60000) {
    double now = nowPrecise();
    if (clockSet()) prefs.putLong64("t", (int64_t)now);
    double r = clockSet() && remindMode ? nextReminder(now) : 0;
    JogDeck.sleep(r > now ? (uint32_t)(r - now + 5) : 0);
  }

  // draw about 30 times a second; send it only when the picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  // the clock moves all the time: a new frame as soon as the last one is out (even steps);
  // other screens about 30 times a second
  if (ms - lastFrame >= (mode == M_ORRERY ? 16u : 33u)) {
    lastFrame = ms;
    uint16_t *fb = JogDeck.display.framebuffer();
    uint32_t t0 = micros();
    buildView(ms);
    uiDraw(fb, v, ms);
    drawUs = micros() - t0;
    if (drawUs > drawMax) drawMax = drawUs;
    static uint32_t lastShown = 0;
    if (v.screen == UI_WELCOME || (v.screen == UI_MESSAGE && v.qrSpace)) {
      settings.screenChanged();            // brings the code up to date
      settings.drawQr(209, 1, 74, LB_BLACK, LB_WHITE);
    }
    uint32_t h = lastHash + 1;            // the clock changes every frame: no need to compare
    if (v.screen != UI_ORRERY) {
      h = 2166136261u;
      const uint32_t *p = (const uint32_t *)fb;
      for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    }
    if (h != lastHash || flushNext) {
      lastHash = h; flushNext = false;
      uint32_t f0 = micros();
      JogDeck.display.flush();
      if (micros() - f0 > flushMax) flushMax = micros() - f0;
      if (lastShown && ms - lastShown > gapMax) gapMax = ms - lastShown;
      if (lastShown && ms - lastShown > 45) gapSlow++;
      lastShown = ms;
      frames++;
    }
  }
  delay(1);
}
