// LaunchTracker - the next SpaceX launch counting down, past results and this year's numbers
/*
  LaunchTracker - a SpaceX launch board for JogDeck.

  The next launch (Falcon 9, Falcon Heavy or Starship) counting down to the
  second, the next ten, the last ten with their results, and this year's
  launches per rocket and per month. Alerts 1 hour and 10 minutes before,
  the last ten seconds full screen, and a liftoff.

    Wheel up / down    next launch -> upcoming -> past -> this year -> per month -> all time
    Press              the launch's details (mission, booster, about, webcast code)
                       in the details: up / down turn the pages, press goes back
    Hold               menu: phone settings, show all / Starship / Falcon, alert sound,
                       update now, about, apps

  Data: Launch Library 2 by The Space Devs (thespacedevs.com), free and without a
  key. The free tier answers 15 requests an hour per address, so the list is
  updated about every 10 minutes (every 5 near a launch), the year's numbers once
  a day, and a launch's details when you open them.

  Wi-Fi, time zone and alerts are set on a web page: the first time, JogDeck opens
  its own Wi-Fi (scan the code on the screen); after that, at http://jogdeck.local.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck, ArduinoJson 7

  Design: "Departure Board" - font Big Shoulders Display (SIL OFL 1.1).
  SpaceX, Falcon and Starship are named as text only; no logos are used.
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>
#include "qrcode.h"            // part of the ESP32 board package
#include "Ui.h"
#include "Parse.h"
#include "Net.h"
#include "zones.h"
#include "Sounds.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

JogDeckSettings settings("LaunchTracker", APP_VERSION);
static Preferences prefs;

// ── What we know ────────────────────────────────────────────────────────────
struct Saved {                 // a list and when it came (kept in flash)
  uint32_t   at = 0;           // UTC Unix time of the answer
  uint8_t    filter = 0;
  LaunchList list;
};
struct Stats {
  uint32_t  at = 0, ssAt = 0;  // when the year and the Starship count came
  int       year = 0;
  YearStats ys;
  uint32_t  ssAll = 0;         // Starship flights ever
  uint32_t  allTime = 0;       // SpaceX launches ever
};
static Saved up, past;
static Stats stats;

#define CACHE 6
static struct { Detail d; uint32_t at; } cache[CACHE];   // details opened before

// ── Settings ────────────────────────────────────────────────────────────────
static int  filter = 0;        // 0 all, 1 Starship, 2 Falcon
static int  alert1 = 60, alert2 = 10, volumeLevel = 2, bright = 80;
static bool finalOn = true, lightOn = true;
static char zoneOptions[2600];
static const int VOLUME[4] = {0, 15, 30, 50};
static const char *SHOW_NAMES[3] = {"ALL", "STARSHIP", "FALCON"};
static void play(int id);              // a sound from Sounds.cpp (below)

static void applySettings() {
  int z = constrain((int)settings.getInt("tz"), 0, ZONE_COUNT - 1);
  setenv("TZ", ZONES[z].tz, 1);
  tzset();
  int f = constrain((int)settings.getInt("show"), 0, 2);
  if (f != filter) { filter = f; up.at = past.at = 0; }   // other launches: ask again
  alert1 = settings.getInt("alert1");
  alert2 = settings.getInt("alert2");
  finalOn = settings.getBool("final");
  volumeLevel = constrain((int)settings.getInt("sound"), 0, 3);
  lightOn = settings.getBool("light");
  bright = settings.getInt("bright");
  JogDeck.brightness(bright);
  JogDeck.speaker.volume(VOLUME[volumeLevel]);
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }
static uint32_t utcNow() { return (uint32_t)time(nullptr); }
static int32_t secsTo(const Launch &l) { return (int32_t)(l.net - utcNow()); }

static void upper(char *s) { for (; *s; s++) *s = (char)toupper((uint8_t)*s); }
// strftime in the chosen zone (or UTC), in capitals: "SAT 20 DEC"
static void fmt(char *out, size_t n, const char *f, uint32_t t, bool utc = false) {
  time_t tt = t;
  struct tm tm;
  if (utc) gmtime_r(&tt, &tm); else localtime_r(&tt, &tm);
  strftime(out, n, f, &tm);
  upper(out);
}
static void zoneName(char *out, size_t n) { fmt(out, n, "%Z", utcNow()); }

// ── Which launches show ─────────────────────────────────────────────────────
static bool exact(const Launch &l) { return l.prec == PREC_EXACT; }
// Gone: the time was exact and passed more than 30 minutes ago
static bool gone(const Launch &l) { return exact(l) && clockSet() && secsTo(l) < -30 * 60; }
static int upIndex[MAX_LAUNCHES], upCount = 0;     // the upcoming ones still to come
static void listUpcoming() {
  upCount = 0;
  for (int i = 0; i < up.list.n; i++)
    if (!gone(up.list.l[i])) upIndex[upCount++] = i;
}
static const Launch *homeLaunch() { return upCount ? &up.list.l[upIndex[0]] : nullptr; }

// ── Saving ──────────────────────────────────────────────────────────────────
static void saveAll() {
  prefs.putBytes("up", &up, sizeof up);
  prefs.putBytes("past", &past, sizeof past);
  prefs.putBytes("stats", &stats, sizeof stats);
}
static void loadAll() {
  if (prefs.getBytesLength("up") == sizeof up) prefs.getBytes("up", &up, sizeof up);
  if (prefs.getBytesLength("past") == sizeof past) prefs.getBytes("past", &past, sizeof past);
  if (prefs.getBytesLength("stats") == sizeof stats) prefs.getBytes("stats", &stats, sizeof stats);
  if (up.filter != filter) up = Saved();
  if (past.filter != filter) past = Saved();
}

// ── Updates: the free tier's 15 requests an hour ────────────────────────────
// Every request is noted; the program keeps 11 an hour for itself and the rest
// for what you ask for (a launch's details, UPDATE NOW). A "429 too many"
// answer stops all asking until the time the server gives.
static uint32_t asked[16];             // millis() of the last requests
static uint32_t blockedUntil = 0;      // millis(); 0 = not blocked
static bool     blocked = false;
static uint32_t failAt[5];             // millis() of each job's last failure
static uint32_t lastOk = 0;            // millis() of the last answer that worked
static bool     wantUpdate = false;    // UPDATE NOW
static char     wantDetail[37] = "";   // details to fetch for the screen
static char     lastError[40] = "";

static int usedLastHour() {
  int n = 0;
  for (uint32_t t : asked) if (t && millis() - t < 3600000UL) n++;
  return n;
}
static void noteRequests(int n) {
  while (n-- > 0) {
    int oldest = 0;
    for (int i = 1; i < 16; i++) if (asked[i] < asked[oldest]) oldest = i;
    asked[oldest] = millis() ? millis() : 1;
  }
}
// Minutes until a request may go again (0 = now)
static int waitMinutes(bool user) {
  int limit = user ? 14 : 11;
  uint32_t ms = millis();
  uint32_t wait = 0;
  if (blocked && (int32_t)(blockedUntil - ms) > 0) wait = blockedUntil - ms;
  if (usedLastHour() >= limit) {          // the oldest that has to drop out of the hour
    uint32_t times[16];
    int n = 0;
    for (uint32_t t : asked) if (t && ms - t < 3600000UL) times[n++] = t;
    std::sort(times, times + n);
    uint32_t w = 3600000UL - (ms - times[n - limit]);
    if (w > wait) wait = w;
  }
  return wait ? (int)((wait + 59999) / 60000) : 0;
}
static bool mayAsk(bool user, int cost) {
  if (blocked && (int32_t)(blockedUntil - millis()) > 0) return false;
  blocked = false;
  return usedLastHour() + cost <= (user ? 14 : 11);
}

static Detail *cached(const char *id) {
  for (auto &c : cache) if (c.at && !strcmp(c.d.id, id)) return &c.d;
  return nullptr;
}
static uint32_t cachedAt(const char *id) {
  for (auto &c : cache) if (c.at && !strcmp(c.d.id, id)) return c.at;
  return 0;
}
static void keepDetail(const Detail &d) {
  int slot = 0;
  for (int i = 0; i < CACHE; i++) {
    if (!strcmp(cache[i].d.id, d.id)) { slot = i; break; }
    if (cache[i].at < cache[slot].at) slot = i;
  }
  cache[slot].d = d;
  cache[slot].at = utcNow();
}
// Details older than 6 hours (20 minutes for a launch in the next 2 hours) are asked again
static bool detailFresh(const char *id) {
  uint32_t at = cachedAt(id);
  if (!at) return false;
  uint32_t age = utcNow() - at;
  for (int i = 0; i < up.list.n; i++)
    if (!strcmp(up.list.l[i].id, id) && secsTo(up.list.l[i]) < 2 * 3600) return age < 20 * 60;
  return age < 6 * 3600;
}

static bool ask(uint8_t job, int cost, bool user, const char *id = nullptr) {
  if (!mayAsk(user, cost)) return false;
  time_t t = utcNow();
  struct tm tm;
  gmtime_r(&t, &tm);
  if (!netAsk(job, (uint8_t)filter, tm.tm_year + 1900, id)) return false;
  Serial.printf("[net] ask job %d (%d used this hour)\n", job, usedLastHour());
  return true;
}

// The list every 10 minutes; every 5 from 70 minutes before a launch to 15 after
static uint32_t upInterval() {
  const Launch *h = homeLaunch();
  if (h && exact(*h)) {
    int32_t s = secsTo(*h);
    if (s < 70 * 60 && s > -15 * 60) return 5 * 60;
  }
  return 10 * 60;
}
static bool failedRecently(uint8_t job) { return failAt[job] && millis() - failAt[job] < 120000UL; }

static void schedule() {
  if (!settings.online() || !clockSet() || netBusy()) return;
  uint32_t now = utcNow();
  if (wantDetail[0] && !detailFresh(wantDetail) && !failedRecently(JOB_DETAIL)) {
    if (ask(JOB_DETAIL, 1, true, wantDetail)) return;
  }
  bool upDue = !up.at || now - up.at >= upInterval() || wantUpdate;
  if (upDue && !failedRecently(JOB_UPCOMING)) {
    if (ask(JOB_UPCOMING, 1, wantUpdate)) { wantUpdate = false; return; }
  }
  // the past list: hourly, and soon after a launch time has passed
  bool launched = false;
  for (int i = 0; i < up.list.n; i++) {
    const Launch &l = up.list.l[i];
    if (exact(l) && l.net > past.at && l.net + 20 * 60 < now) launched = true;
  }
  if ((!past.at || now - past.at >= 3600 || launched) && !failedRecently(JOB_PAST)) {
    if (ask(JOB_PAST, 1, false)) return;
  }
  time_t t = now;
  struct tm tm;
  gmtime_r(&t, &tm);
  bool yearOld = !stats.at || stats.year != tm.tm_year + 1900 || now - stats.at >= 20 * 3600;
  if (yearOld && !failedRecently(JOB_YEAR)) {
    if (ask(JOB_YEAR, 2, false)) return;
  }
  if ((!stats.ssAt || now - stats.ssAt >= 20 * 3600) && !failedRecently(JOB_SSCOUNT)) ask(JOB_SSCOUNT, 1, false);
}

static void takeAnswer() {
  static NetAnswer a;
  if (!netTake(a)) return;
  noteRequests(a.requests);
  Serial.printf("[net] job %d: %s (HTTP %d, %d request%s)\n", a.job, a.ok ? "ok" : "failed", a.code, a.requests,
                a.requests == 1 ? "" : "s");
  if (!a.ok) {
    failAt[a.job] = millis();
    if (a.code == 429) {
      uint32_t s = a.retryIn ? a.retryIn + 30 : 15 * 60;
      blocked = true;
      blockedUntil = millis() + s * 1000UL;
      snprintf(lastError, sizeof lastError, "RATE LIMIT \xC2\xB7 RETRY IN %lu MIN", (unsigned long)(s + 59) / 60);
    } else {
      snprintf(lastError, sizeof lastError, a.code < 0 ? "SERVER NOT REACHED" : "SERVER ANSWERED %d", a.code);
    }
    return;
  }
  lastError[0] = 0;
  lastOk = millis();
  failAt[a.job] = 0;
  uint32_t now = utcNow();
  switch (a.job) {
    case JOB_UPCOMING:
      if (a.filter != filter) break;
      up.list = a.list; up.at = now; up.filter = a.filter;
      if (a.list.allTime) stats.allTime = a.list.allTime;
      break;
    case JOB_PAST:
      if (a.filter != filter) break;
      past.list = a.list; past.at = now; past.filter = a.filter;
      if (filter == 0 && a.list.total && a.list.total > stats.allTime) stats.allTime = a.list.total;
      break;
    case JOB_YEAR: {
      time_t t = now;
      struct tm tm;
      gmtime_r(&t, &tm);
      stats.ys = a.year; stats.at = now; stats.year = tm.tm_year + 1900;
      break;
    }
    case JOB_SSCOUNT: stats.ssAll = a.count; stats.ssAt = now; break;
    case JOB_DETAIL: keepDetail(a.detail); break;
  }
  if (a.job != JOB_DETAIL) saveAll();
}

// ── Screens and the wheel ───────────────────────────────────────────────────
enum Mode : uint8_t { M_SETUP, M_HOME, M_UP, M_PAST, M_STATS, M_DETAIL, M_MENU, M_PHONE, M_ABOUT, M_ALERT, M_FINAL, M_LIFTOFF };
static Mode     mode = M_HOME, backMode = M_HOME, alertBack = M_HOME;
static int      upSel = 0, pastSel = 0, statsPage = 0, detailPage = 0, menuSel = 0;
static Launch   detailLaunch;            // the launch the details are about
static bool     detailPast = false;
static uint32_t lastInput = 0, alertAt = 0, liftAt = 0;
static int32_t  debugSecs = INT32_MIN;   // serial "t N": the next launch N seconds away (a test)
static uint32_t debugAt = 0;
static bool     flushNext = false;
static UiView   v;

enum MenuItem { I_PHONE, I_SHOW, I_SOUND, I_APPS, I_UPDATE, I_ABOUT, I_COUNT };
static const char *menuItems[I_COUNT] = {"PHONE SETTINGS", "SHOW", "ALERT SOUND", "APPS", "UPDATE NOW", "ABOUT"};
static char menuValueText[I_COUNT][16];
static const char *menuValues[I_COUNT];

// The next launch, with the serial test applied
static Launch homeCopy;
static const Launch *home() {
  const Launch *h = homeLaunch();
  if (debugSecs == INT32_MIN) return h;
  homeCopy = h ? *h : Launch();
  if (!h) { strcpy(homeCopy.mission, "TEST FLIGHT"); strcpy(homeCopy.site, "STARBASE"); homeCopy.rocket = ROCKET_SS; strcpy(homeCopy.id, "test"); }
  homeCopy.prec = PREC_EXACT;
  homeCopy.status = LS_GO;
  homeCopy.net = utcNow() + debugSecs - (millis() - debugAt) / 1000;
  return &homeCopy;
}

static void openDetail(const Launch &l, bool isPast) {
  detailLaunch = l;
  detailPast = isPast;
  detailPage = 0;
  backMode = mode;
  mode = M_DETAIL;
  strcpy(wantDetail, l.id);
}

static void openApps() {
  JogDeckApps.open();
  lastInput = millis();
  mode = M_HOME;
  flushNext = true;
}

static void menuPress() {
  switch (menuSel) {
    case I_PHONE: mode = M_PHONE; break;
    case I_SHOW:
      filter = (filter + 1) % 3;
      settings.set("show", (long)filter);
      up = Saved(); past = Saved(); up.filter = past.filter = filter;
      upSel = pastSel = 0;
      wantUpdate = true;
      break;
    case I_SOUND:
      volumeLevel = volumeLevel ? 0 : 2;
      settings.set("sound", (long)volumeLevel);
      JogDeck.speaker.volume(VOLUME[volumeLevel]);
      play(SND_BLIP);
      break;
    case I_UPDATE: wantUpdate = true; mode = backMode; break;
    case I_ABOUT: mode = M_ABOUT; break;
    case I_APPS: openApps(); break;
  }
}

static void onWheel(JogEvent e) {
  lastInput = millis();
  switch (mode) {
    case M_HOME:
      if (e == JOG_DOWN && upCount) { mode = M_UP; upSel = 0; }
      else if (e == JOG_DOWN) mode = M_PAST;
      else if (e == JOG_CENTER && home()) openDetail(*home(), false);
      break;
    case M_UP:
      if (e == JOG_DOWN) { if (upSel + 1 < upCount) upSel++; else { mode = M_PAST; pastSel = 0; } }
      else if (e == JOG_UP) { if (upSel > 0) upSel--; else mode = M_HOME; }
      else if (e == JOG_CENTER && upSel < upCount) openDetail(up.list.l[upIndex[upSel]], false);
      break;
    case M_PAST:
      if (e == JOG_DOWN) { if (pastSel + 1 < past.list.n) pastSel++; else { mode = M_STATS; statsPage = 0; } }
      else if (e == JOG_UP) {
        if (pastSel > 0) pastSel--;
        else if (upCount) { mode = M_UP; upSel = upCount - 1; }
        else mode = M_HOME;
      } else if (e == JOG_CENTER && pastSel < past.list.n) openDetail(past.list.l[pastSel], true);
      break;
    case M_STATS:
      if (e == JOG_DOWN) { if (statsPage < 2) statsPage++; else mode = M_HOME; }
      else if (e == JOG_UP) { if (statsPage > 0) statsPage--; else { mode = M_PAST; pastSel = past.list.n ? past.list.n - 1 : 0; } }
      else if (e == JOG_CENTER) mode = M_HOME;
      break;
    case M_DETAIL:
      if (e == JOG_DOWN) detailPage = (detailPage + 1) % 4;
      else if (e == JOG_UP) detailPage = (detailPage + 3) % 4;
      else { mode = backMode; wantDetail[0] = 0; }
      return;
    case M_MENU:
      if (e == JOG_DOWN) menuSel = (menuSel + 1) % I_COUNT;
      else if (e == JOG_UP) menuSel = (menuSel + I_COUNT - 1) % I_COUNT;
      else if (e == JOG_CENTER) menuPress();
      else if (e == JOG_HOLD) mode = backMode;
      return;
    case M_PHONE: case M_ABOUT:
      mode = M_MENU;
      return;
    case M_ALERT:
      mode = e == JOG_CENTER ? M_HOME : alertBack;
      return;
    case M_FINAL: case M_LIFTOFF: case M_SETUP:
      return;
  }
  if (e == JOG_HOLD) { backMode = mode; mode = M_MENU; menuSel = 0; }
}

// ── Alerts, the last ten seconds, the liftoff ───────────────────────────────
static char firedKey[2][48];             // launch id + time of each alert already given
static char finalKey[48] = "";           // the countdown already shown (or skipped)
static char alertText[16];
static int  lastFinalSec = -1;

// The sounds are made once at start-up (Sounds.cpp) and kept in PSRAM
static uint8_t *snd[SND_COUNT];
static void makeSounds() {
  for (int i = 0; i < SND_COUNT; i++) {
    snd[i] = (uint8_t *)ps_malloc(soundBytes(i));
    if (snd[i]) makeSound(i, snd[i]);
  }
}
static void play(int id) {
  if (!volumeLevel || !snd[id]) return;
  JogDeck.speaker.playWav(snd[id], soundBytes(id));
}

static void watchLaunch() {
  const Launch *h = home();
  if (!h || !clockSet() || !exact(*h)) return;
  if (mode == M_SETUP || mode == M_PHONE) return;
  int32_t s = secsTo(*h);
  char key[48];
  snprintf(key, sizeof key, "%s@%lu", h->id, (unsigned long)h->net);
  bool go = h->status == LS_GO || h->status == LS_TBC;
  // alerts
  const int at[2] = {alert1, alert2};
  for (int k = 0; k < 2 && go; k++) {
    if (at[k] <= 0 || strcmp(firedKey[k], key) == 0) continue;
    if (s <= at[k] * 60 && s > at[k] * 60 - 120 && s > 15) {
      strcpy(firedKey[k], key);
      if (mode == M_FINAL || mode == M_LIFTOFF) continue;
      if (mode != M_ALERT) alertBack = mode;
      mode = M_ALERT;
      alertAt = millis();
      if (at[k] >= 60 && at[k] % 60 == 0) snprintf(alertText, sizeof alertText, at[k] == 60 ? "IN 1 HOUR" : "IN %d HOURS", at[k] / 60);
      else snprintf(alertText, sizeof alertText, "IN %d MIN", at[k]);
      play(at[k] >= 30 ? SND_ALERT_FAR : SND_ALERT_NEAR);
      Serial.printf("[alert] %s %s\n", h->mission, alertText);
    }
  }
  if (mode == M_ALERT && millis() - alertAt > 60000) mode = alertBack;
  // the last ten seconds, then the liftoff
  if (finalOn && go && s <= 10 && s > 0 && strcmp(finalKey, key) != 0 && mode != M_FINAL && mode != M_LIFTOFF) {
    strcpy(finalKey, key);
    mode = M_FINAL;
    lastFinalSec = -1;
  }
  if (mode == M_FINAL) {
    if (!go || s > 12) { mode = M_HOME; return; }        // held or moved: back to the board
    if (s != lastFinalSec) {
      lastFinalSec = s;
      if (s > 0) play(s <= 3 ? SND_TICK_LAST : SND_TICK);
    }
    if (s <= 0) { mode = M_LIFTOFF; liftAt = millis(); play(SND_LIFTOFF); }
  }
  if (mode == M_LIFTOFF && millis() - liftAt > UI_LIFTOFF_MS) mode = M_HOME;
}

// The light on the back: amber breathing at an alert, red each second of the
// countdown, a flicker at liftoff, off otherwise
static void lights(uint32_t ms) {
  static uint32_t lastAt = 0, lastRgb = 0xFFFFFFFF;
  uint8_t r = 0, g = 0, b = 0;
  if (lightOn) {
    if (mode == M_ALERT) {
      float k = 0.5f - 0.5f * cosf((ms - alertAt) / 1500.0f * 2 * PI);
      r = 10 + 50 * k; g = 4 + 22 * k;
    } else if (mode == M_FINAL) {
      float k = 1.0f - (ms % 1000) / 600.0f;
      if (k < 0) k = 0;
      r = 90 * k;
    } else if (mode == M_LIFTOFF) {
      uint32_t t = ms - liftAt;
      float fade = t < 1800 ? 1 : 1 - (t - 1800) / 1000.0f;
      if (fade < 0) fade = 0;
      float f = 0.6f + 0.4f * ((esp_random() & 255) / 255.0f);
      r = 120 * f * fade; g = 45 * f * fade; b = 4 * fade;
    }
  }
  uint32_t rgb = (r << 16) | (g << 8) | b;
  if (rgb != lastRgb && ms - lastAt >= 20) { JogDeck.rgb(r, g, b); lastRgb = rgb; lastAt = ms; }
}

// ── The view: everything the drawing shows, as text ─────────────────────────
static uint8_t qrBits[41 * 41];
static int     qrSize = 0;
static char    qrText[100] = "";
static void copyQr(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q);
  if (n > 41) { qrSize = 0; return; }
  qrSize = n;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) qrBits[y * n + x] = esp_qrcode_get_module(q, x, y);
}
static void makeQr(const char *text) {
  if (!strcmp(text, qrText)) return;
  strlcpy(qrText, text, sizeof qrText);
  qrSize = 0;
  if (!text[0]) return;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = copyQr;
  cfg.max_qrcode_version = 6;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  esp_qrcode_generate(&cfg, text);
}

// "IN 14H", "IN 2D 14H", "IN 12M", or "NET"
static void inText(const Launch &l, char *out, size_t n) {
  if (!exact(l)) { snprintf(out, n, "NET"); return; }
  int32_t s = secsTo(l);
  if (s <= 0) { snprintf(out, n, "LIFTOFF"); return; }
  int32_t m = s / 60, h = s / 3600, d = s / 86400;
  if (m < 60) snprintf(out, n, "IN %ldM", (long)(m < 1 ? 1 : m));
  else if (h < 24) snprintf(out, n, "IN %ldH", (long)h);
  else if (d < 10) snprintf(out, n, "IN %ldD %ldH", (long)d, (long)(h % 24));
  else snprintf(out, n, "IN %ldD", (long)d);
}
// "20 DEC 07:30" (local), "20 DEC" (only the day), "DEC 2026", "Q4 2026"
static void dateText(const Launch &l, char *out, size_t n) {
  char y[8];
  fmt(y, sizeof y, "%Y", l.net, true);
  switch (l.prec) {
    case PREC_EXACT: case PREC_HOUR: fmt(out, n, "%d %b %H:%M", l.net); break;
    case PREC_DAY: fmt(out, n, "%d %b", l.net, true); break;
    case PREC_MONTH: fmt(out, n, "%b %Y", l.net, true); break;
    case PREC_QUARTER: snprintf(out, n, "Q%d %s", l.quarter, y); break;
    case PREC_HALF: snprintf(out, n, "H%d %s", l.quarter, y); break;
    default: snprintf(out, n, "%s", y); break;
  }
}

static void badgeOf(UiView &w) {
  if (!settings.online()) { w.badge = BADGE_OFFLINE; return; }
  if (netBusy() && (netCurrentJob() == JOB_UPCOMING || !up.at)) { w.badge = BADGE_UPDATING; return; }
  if (!up.at || !clockSet()) { w.badge = BADGE_NONE; return; }
  uint32_t age = utcNow() - up.at;
  if (age >= 3600) {
    w.badge = BADGE_STALE;
    if (age >= 2 * 86400) snprintf(w.badgeText, sizeof w.badgeText, "DATA %luD OLD", (unsigned long)(age / 86400));
    else snprintf(w.badgeText, sizeof w.badgeText, "DATA %luH OLD", (unsigned long)(age / 3600));
  } else {
    w.badge = BADGE_AGE;
    snprintf(w.badgeText, sizeof w.badgeText, "UPD %luM", (unsigned long)(age / 60));
  }
}

static void launchInto(UiView &w, const Launch &l) {
  w.rocket = l.rocket;
  w.status = l.status;
  snprintf(w.mission, sizeof w.mission, "%s", l.mission);
  snprintf(w.site, sizeof w.site, "%s", l.site);
}

static void homeView(UiView &w, const Launch &l) {
  w.screen = UI_HOME;
  launchInto(w, l);
  badgeOf(w);
  char z[12], t[32];
  zoneName(z, sizeof z);
  int32_t s = secsTo(l);
  if (l.status == LS_HOLD) {
    w.homeMode = HOME_HOLD;
    w.secs = s > 0 ? s : 0;
    fmt(t, sizeof t, "%H:%M", l.net);
    snprintf(w.line, sizeof w.line, "WAS %s \xC2\xB7 NEW TIME TBD", t);
  } else if (exact(l) && s <= 0) {
    w.homeMode = HOME_PLUS;
    w.secs = -s;
    fmt(t, sizeof t, "%H:%M:%S %Z", l.net);
    snprintf(w.line, sizeof w.line, "LIFTOFF %s", t);
  } else if (exact(l) && s < 100 * 86400) {
    w.homeMode = HOME_COUNT;
    w.secs = s;
    fmt(w.line, sizeof w.line, "%a %d %b \xC2\xB7 %H:%M %Z", l.net);
  } else {
    w.homeMode = HOME_NET;
    char y[8];
    fmt(y, sizeof y, "%Y", l.net, true);
    switch (l.prec) {
      case PREC_EXACT:
      case PREC_HOUR:
        fmt(w.netText, sizeof w.netText, "%b %d", l.net);
        fmt(t, sizeof t, "%H:%M %Z", l.net);
        snprintf(w.line, sizeof w.line, l.prec == PREC_HOUR ? "AROUND %s" : "%s", t);
        break;
      case PREC_DAY:
        fmt(w.netText, sizeof w.netText, "%b %d", l.net, true);
        snprintf(w.line, sizeof w.line, "TIME TBD \xC2\xB7 %s", z);
        break;
      case PREC_MONTH:
        fmt(w.netText, sizeof w.netText, "%b", l.net, true);
        snprintf(w.line, sizeof w.line, "DAY TBD \xC2\xB7 %s", y);
        break;
      case PREC_QUARTER:
        snprintf(w.netText, sizeof w.netText, "Q%d", l.quarter);
        snprintf(w.line, sizeof w.line, "DATE TBD \xC2\xB7 %s", y);
        break;
      case PREC_HALF:
        snprintf(w.netText, sizeof w.netText, "H%d", l.quarter);
        snprintf(w.line, sizeof w.line, "DATE TBD \xC2\xB7 %s", y);
        break;
      default:
        snprintf(w.netText, sizeof w.netText, "%s", y);
        snprintf(w.line, sizeof w.line, "DATE TBD");
        break;
    }
  }
}

static void waitView(UiView &w) {
  w.screen = UI_WAIT;
  badgeOf(w);
  if (!settings.online()) { strcpy(w.big, "WI-FI"); snprintf(w.line, sizeof w.line, "JOINING %s", settings.wifiName()); }
  else if (!clockSet()) { strcpy(w.big, "CLOCK"); strcpy(w.line, "SETTING THE CLOCK"); }
  else if (lastError[0]) { strcpy(w.big, "WAIT"); snprintf(w.line, sizeof w.line, "%s", lastError); }
  else if (!up.at) { strcpy(w.big, "LOADING"); strcpy(w.line, "ASKING LAUNCH LIBRARY 2 FOR THE NEXT LAUNCHES"); }
  else { strcpy(w.big, "NONE"); snprintf(w.line, sizeof w.line, "NO %s LAUNCHES LISTED", filter == 1 ? "STARSHIP" : filter == 2 ? "FALCON" : "UPCOMING"); }
  upper(w.line);
}

static void listView(UiView &w, bool isPast) {
  w.screen = UI_LIST;
  w.past = isPast;
  int n = isPast ? past.list.n : upCount, sel = isPast ? pastSel : upSel;
  w.count = n;
  w.sel = sel;
  w.rowCount = 0;
  for (int i = sel; i < n && w.rowCount < 3; i++) {
    const Launch &l = isPast ? past.list.l[i] : up.list.l[upIndex[i]];
    UiRow &r = w.rows[w.rowCount++];
    r.rocket = l.rocket;
    r.status = l.status;
    snprintf(r.name, sizeof r.name, "%s", l.mission);
    if (isPast) { fmt(r.date, sizeof r.date, "%d %b %H:%M", l.net); r.when[0] = 0; }
    else { inText(l, r.when, sizeof r.when); dateText(l, r.date, sizeof r.date); }
  }
}

static void detailView(UiView &w) {
  const Launch &l = detailLaunch;
  w.screen = UI_DETAIL;
  w.page = detailPage;
  launchInto(w, l);
  const Detail *d = cached(l.id);
  w.detailLoading = !d && (netBusy() || settings.online());
  kindText(l.type, l.orbit, w.kind, sizeof w.kind);
  padText(l.pad, l.site, w.pad, sizeof w.pad);
  w.vehicle[0] = w.landing[0] = 0;
  w.about = "";
  w.web = 0;
  w.qr = nullptr;
  w.qrSize = 0;
  if (d) {
    if (d->kind[0]) snprintf(w.kind, sizeof w.kind, "%s", d->kind);
    if (d->pad[0]) snprintf(w.pad, sizeof w.pad, "%s", d->pad);
    snprintf(w.vehicle, sizeof w.vehicle, "%s", d->vehicle);
    snprintf(w.landing, sizeof w.landing, "%s", d->landing);
    w.about = d->about;
    if (d->url[0]) {
      makeQr(d->url);
      w.qr = qrSize ? qrBits : nullptr;
      w.qrSize = qrSize;
      w.web = d->live || l.webcast ? 2 : 1;
    }
  }
  if (detailPast) snprintf(w.webLine, sizeof w.webLine, w.web ? "THE WEBCAST, TO WATCH AGAIN" : "NO WEBCAST LINK LISTED");
  else if (w.web == 2) snprintf(w.webLine, sizeof w.webLine, "THE WEBCAST IS ON NOW");
  else if (w.web == 1) snprintf(w.webLine, sizeof w.webLine, "WEBCAST OPENS AT T-15 MIN");
  else snprintf(w.webLine, sizeof w.webLine, "THE LINK COMES NEARER LAUNCH");
}

static void statsView(UiView &w) {
  w.screen = UI_STATS;
  w.page = statsPage;
  const YearStats &y = stats.ys;
  w.statsValid = stats.at != 0;
  w.year = stats.year ? stats.year : 2026;
  w.yearTotal = y.total;
  w.f9 = y.f9; w.fh = y.fh; w.ss = y.ss;
  int done = y.success + y.failure + y.partial;
  if (done) snprintf(w.success, sizeof w.success, "%.1f%%", 100.0f * y.success / done);
  else strcpy(w.success, "--");
  time_t t = utcNow();
  struct tm tm;
  gmtime_r(&t, &tm);
  w.curMonth = stats.year == tm.tm_year + 1900 ? tm.tm_mon : 11;
  strftime(w.month, sizeof w.month, "%b", &tm);
  upper(w.month);
  for (int i = 0; i < 12; i++) w.perMonth[i] = y.perMonth[i];
  w.monthCount = y.perMonth[w.curMonth];
  w.allTime = stats.allTime;
  w.ssAll = stats.ssAll;
}

static void menuView(UiView &w) {
  w.screen = UI_MENU;
  strcpy(menuValueText[I_PHONE], settings.online() ? "OPEN" : "SET UP");
  strcpy(menuValueText[I_SHOW], SHOW_NAMES[filter]);
  strcpy(menuValueText[I_SOUND], volumeLevel ? "ON" : "OFF");
  int wait = waitMinutes(true);
  if (netBusy()) strcpy(menuValueText[I_UPDATE], "UPDATING");
  else if (wait) snprintf(menuValueText[I_UPDATE], 16, "WAIT %dM", wait);
  else if (up.at && clockSet()) snprintf(menuValueText[I_UPDATE], 16, "UPD %luM", (unsigned long)((utcNow() - up.at) / 60));
  else strcpy(menuValueText[I_UPDATE], "");
  strcpy(menuValueText[I_ABOUT], APP_VERSION);
  if (JogDeckApps.updateAvailable()) snprintf(menuValueText[I_APPS], 16, "NEW %s", JogDeckApps.latest());
  else strcpy(menuValueText[I_APPS], "OPEN");
  for (int i = 0; i < I_COUNT; i++) menuValues[i] = menuValueText[i];
  w.items = menuItems;
  w.values = menuValues;
  w.itemCount = I_COUNT;
  w.sel = menuSel;
}

static void codeView(UiView &w, bool setup) {
  w.screen = setup ? UI_SETUP : UI_PHONE;
  const char *m1 = settings.message(1), *m2 = settings.message(2);
  if (setup) {
    strcpy(w.title, "WELCOME TO LAUNCH TRACKER");
    if (!strncmp(m1, "Join ", 5)) {
      strcpy(w.big, "SET UP ON PHONE");
      snprintf(w.sub, sizeof w.sub, "SCAN \xC2\xB7 WI-FI & TIME ZONE");
    } else {
      snprintf(w.big, sizeof w.big, "%s", m1);
      snprintf(w.sub, sizeof w.sub, "%s", m2);
    }
  } else {
    strcpy(w.title, "PHONE SETTINGS");
    String a = settings.address();
    if (a.startsWith("http://")) a = a.substring(7);
    snprintf(w.big, sizeof w.big, "%s", a.c_str());
    strcpy(w.sub, settings.online() ? "OR JOGDECK.LOCAL \xC2\xB7 ANY KEY: BACK" : "SCAN TO SET UP WI-FI");
  }
  upper(w.big);
  upper(w.sub);
}

static void buildView(uint32_t ms) {
  listUpcoming();
  if (upSel >= upCount) upSel = upCount ? upCount - 1 : 0;
  if (pastSel >= past.list.n) pastSel = past.list.n ? past.list.n - 1 : 0;
  const Launch *h = home();
  switch (mode) {
    case M_SETUP: codeView(v, true); break;
    case M_PHONE: codeView(v, false); break;
    case M_HOME:
      if (h && clockSet()) homeView(v, *h); else waitView(v);
      break;
    case M_UP: listView(v, false); break;
    case M_PAST: listView(v, true); break;
    case M_STATS: statsView(v); break;
    case M_DETAIL: detailView(v); break;
    case M_MENU: menuView(v); break;
    case M_ABOUT: v.screen = UI_ABOUT; snprintf(v.sub, sizeof v.sub, "VERSION %s", APP_VERSION); break;
    case M_ALERT:
      if (!h) { mode = M_HOME; buildView(ms); return; }
      v.screen = UI_ALERT;
      launchInto(v, *h);
      v.secs = secsTo(*h);
      strcpy(v.alertIn, alertText);
      { char t[24]; fmt(t, sizeof t, "%H:%M %Z", h->net); snprintf(v.line, sizeof v.line, "%s \xC2\xB7 %s", h->site, t); }
      break;
    case M_FINAL:
      if (!h) { mode = M_HOME; buildView(ms); return; }
      v.screen = UI_FINAL;
      launchInto(v, *h);
      v.secs = secsTo(*h);
      break;
    case M_LIFTOFF:
      if (h) { launchInto(v, *h); fmt(v.liftTime, sizeof v.liftTime, "%H:%M:%S %Z", h->net); }
      v.screen = UI_LIFTOFF;
      v.liftAt = liftAt;
      break;
  }
}

// ── Serial debug: the wheel, screenshots, test states ────────────────────────
//   u d c h       up, down, press, hold
//   shot          the frame buffer, raw RGB565
//   i             memory, Wi-Fi, requests this hour, the lists
//   t N           the next launch N seconds from now (a test of alerts, the
//                 final ten and the liftoff); "t off" ends it
//   r             update now
static String cmd;
static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}
static void info() {
  Serial.printf("heap %u, psram %u, wifi %s %s, clock %s, mode %d, filter %d\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram(),
                settings.online() ? "on" : "off", WiFi.localIP().toString().c_str(), clockSet() ? "set" : "not set",
                mode, filter);
  Serial.printf("requests last hour %d, blocked %d (%ld s), error '%s'\n", usedLastHour(), blocked,
                blocked ? (long)((int32_t)(blockedUntil - millis()) / 1000) : 0L, lastError);
  uint32_t now = utcNow();
  Serial.printf("upcoming %d (age %lds), past %d, year %d total %d, all time %lu, ss %lu\n", up.list.n,
                up.at ? (long)(now - up.at) : -1L, past.list.n, stats.year, stats.ys.total,
                (unsigned long)stats.allTime, (unsigned long)stats.ssAll);
  for (int i = 0; i < up.list.n; i++) {
    const Launch &l = up.list.l[i];
    Serial.printf("  %d %-24s r%d s%d p%d net %lu (%+lds) %s %s\n", i, l.mission, l.rocket, l.status, l.prec,
                  (unsigned long)l.net, (long)secsTo(l), l.site, l.pad);
  }
}
static JogEvent fromSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchir", c)) {
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'i': info(); break;
        case 'r': wantUpdate = true; break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      else if (cmd == "t off") debugSecs = INT32_MIN;
      else if (cmd.startsWith("t ")) {
        debugSecs = cmd.substring(2).toInt();
        debugAt = millis();
        finalKey[0] = firedKey[0][0] = firedKey[1][0] = 0;
        Serial.printf("next launch in %ld s (test)\n", (long)debugSecs);
      }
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

  int n = 0;
  for (int z = 0; z < ZONE_COUNT; z++) {
    char off[12];
    zoneOffset(z, off, sizeof off);
    n += snprintf(zoneOptions + n, sizeof zoneOptions - n, "%s%s %s", z ? "|" : "", off, ZONES[z].places);
  }
  settings.choice("tz", "Time zone", zoneOptions, 0, "Launch times are shown in this zone (summer time included).");
  settings.choice("show", "Launches", "All SpaceX launches|Starship only|Falcon 9 and Falcon Heavy only", 0,
                  "Data: Launch Library 2 by The Space Devs (thespacedevs.com), free tier: 15 requests an hour.");
  settings.group("Alerts");
  settings.number("alert1", "First alert (minutes before, 0 = off)", 60, 0, 1440);
  settings.number("alert2", "Second alert (minutes before, 0 = off)", 10, 0, 120);
  settings.toggle("final", "Last 10 seconds and the liftoff on the full screen", true);
  settings.choice("sound", "Sound", "Off|Low|Mid|High", 2);
  settings.toggle("light", "Light on the back at alerts and liftoff", true);
  settings.group("Screen");
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.load();
  prefs.begin("launchtrk", false);
  filter = constrain((int)settings.getInt("show"), 0, 2);
  applySettings();
  loadAll();
  netBegin();
  makeSounds();

  buildView(millis());
  uiDraw(JogDeck.display.framebuffer(), v, millis());
  JogDeck.display.flush();

  settings.begin();
  lastInput = millis();
}

void loop() {
  uint32_t ms = millis();
  settings.loop();

  static bool wasOnline = false;
  bool online = settings.online();
  if (online != wasOnline) {
    wasOnline = online;
    if (online) {
      int z = constrain((int)settings.getInt("tz"), 0, ZONE_COUNT - 1);
      configTzTime(ZONES[z].tz, "pool.ntp.org", "time.google.com");
      if (mode == M_SETUP) mode = M_HOME;
    }
  }
  if (settings.setupOpen() && !online && mode != M_SETUP && mode != M_PHONE) mode = M_SETUP;
  if (settings.changed()) applySettings();

  takeAnswer();
  schedule();

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);
  watchLaunch();

  // left alone for 2 minutes: back to the next launch
  if ((int32_t)(millis() - lastInput) > 120000) {
    lastInput = millis();
    if (mode == M_UP || mode == M_PAST || mode == M_STATS || mode == M_DETAIL || mode == M_MENU || mode == M_ABOUT) {
      mode = M_HOME;
      wantDetail[0] = 0;
    }
  }
  lights(ms);

  // draw about 30 times a second (50 while cards flip or the rocket flies);
  // send it to the screen only when the picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  static bool moving = false;
  if (ms - lastFrame >= (moving ? 20u : 33u)) {
    lastFrame = ms;
    uint16_t *fb = JogDeck.display.framebuffer();
    buildView(ms);
    moving = uiDraw(fb, v, ms);
    if (mode == M_SETUP || mode == M_PHONE) {
      settings.screenChanged();            // brings the code up to date
      settings.drawQr(1, 1, 74, LB_RGB(10, 10, 11), LB_RGB(0xF4, 0xEF, 0xE6));
    }
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)fb;
    for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    if (h != lastHash || flushNext) { lastHash = h; flushNext = false; JogDeck.display.flush(); }
  }
  delay(1);
}
