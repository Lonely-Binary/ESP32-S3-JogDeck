// SpaceNow - the ISS over the map and its next pass over you, people in space, tonight's sky, space weather, asteroids, Voyager
/*
  SpaceNow - a live window on space for JogDeck.

  Six pages:
    1 the ISS (or Tiangong) over the world map, its track, day and night, how
      far it is from you, and when it next passes over you where you can see it
    2 the people in space now, by station
    3 tonight's sky: the Moon as it really looks, the bright planets, dark
    4 space weather: the Kp index, the last 24 hours, the chance of an aurora,
      flares on the Sun
    5 today's asteroids: the closest, in Earth-Moon distances
    6 Voyager 1 and 2: the distance, ticking up 17 km every second

    Wheel up / down    the pages (in a list: move)
    Press              the page's list (press again: back). On the station page:
                       its passes, then the other station. On Voyager: 1 <-> 2
    Hold               menu: phone setup, alert, sound, auto pages, update now,
                       apps, version

  Before a visible pass (10 minutes, as set) the light on the back glows, a
  soft chime plays and the screen says where to look; during the pass an arrow
  and the height follow the station across the sky.

  Data: orbits from CelesTrak (a few times a day); people from Launch Library 2
  by The Space Devs (twice a day); Kp and flares from NOAA SWPC (every 30
  minutes); asteroids from NASA NeoWs (once a day). The station's position, the
  passes, the Moon, the planets, sunset and Voyager are worked out on JogDeck.
  Your place stays on JogDeck: it is never sent anywhere.

  Wi-Fi, your city and time zone are set on a web page: the first time, JogDeck
  opens its own Wi-Fi (scan the code on the screen); after that, at
  http://jogdeck.local.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck, ArduinoJson 7

  Design: "Mission Control" - font JetBrains Mono (SIL OFL 1.1).
  Map: Natural Earth (public domain). No agency logos or photos are used.
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <WiFi.h>
#include <sys/time.h>
#include <time.h>
#include "Ui.h"
#include "Orbit.h"
#include "Sky.h"
#include "Parse.h"
#include "Net.h"
#include "zones.h"
#include "cities.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

JogDeckSettings settings("SpaceNow", APP_VERSION);
static Preferences prefs;
static UiView v;

// ── What we know (kept in flash) ────────────────────────────────────────────
static char      tleText[2][200];
static Tle       tle[2];               // 0 ISS, 1 Tiangong
static uint32_t  tleAt = 0;            // when the elements came (UTC)
static Crew      crew;
static uint32_t  crewAt = 0;
static KpHistory kp;
static Flares    flares;
static uint32_t  wxAt = 0;
static Rocks     rocks;
static uint32_t  rocksAt = 0;
// worked out here
static NetAnswer ans;                  // the last job's answer
static Pass      passes[2][MAX_PASSES];
static int       passN[2] = {0, 0};
static uint32_t  passAt = 0;           // when they were worked out (0: not yet)
static bool      passDirty = true;     // work them out again (new elements or a new place)

// ── Settings ────────────────────────────────────────────────────────────────
static bool     homeOk = false;
static Observer home;
static char     homeName[20] = "";
static int      alertMin = 10, volumeLevel = 2, bright = 80;
static bool     alertBoth = false, kpAlertOn = true, lightOn = true, autoPages = false;
static char     nasaKey[48] = "";
static char     cityOptions[1400], zoneOptions[2700];
static const int VOLUME[4] = {0, 15, 30, 50};
static const char *VOLUME_NAMES[4] = {"OFF", "LOW", "MID", "HIGH"};

static void applySettings() {
  int c = (int)settings.getInt("city");
  homeOk = false;
  if (c >= 2 && c - 2 < CITY_COUNT) {
    const City &ci = CITIES[c - 2];
    home.lat = ci.lat;
    home.lon = ci.lon;
    snprintf(homeName, sizeof homeName, "%s", ci.name);
    homeOk = true;
  } else if (c == 1) {
    float la, lo;
    String w = settings.get("where");
    w.replace(",", " ");
    if (sscanf(w.c_str(), "%f %f", &la, &lo) == 2 && fabsf(la) <= 90 && fabsf(lo) <= 180) {
      home.lat = la;
      home.lon = lo;
      String n = settings.get("place");
      snprintf(homeName, sizeof homeName, "%s", n.length() ? n.c_str() : "MY PLACE");
      homeOk = true;
    }
  }
  for (char *p = homeName; *p; p++) *p = (char)toupper((uint8_t)*p);
  home.altKm = 0.05;
  int tz = (int)settings.getInt("tz");
  int zone = tz >= 1 && tz - 1 < ZONE_COUNT ? tz - 1 : homeOk ? nearestCityZone(home.lat, home.lon) : 22;
  if (tz == 0 && c >= 2 && c - 2 < CITY_COUNT) zone = CITIES[c - 2].zone;
  setenv("TZ", ZONES[zone].tz, 1);
  tzset();
  alertMin = settings.getInt("alertmin");
  alertBoth = settings.getInt("alerts") == 1;
  kpAlertOn = settings.getBool("kpalert");
  volumeLevel = constrain((int)settings.getInt("sound"), 0, 3);
  lightOn = settings.getBool("light");
  autoPages = settings.getBool("auto");
  bright = settings.getInt("bright");
  snprintf(nasaKey, sizeof nasaKey, "%s", settings.get("nasakey").c_str());
  JogDeck.brightness(bright);
  JogDeck.speaker.volume(VOLUME[volumeLevel]);
  passDirty = true;
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }
static uint32_t utcNow() { return (uint32_t)time(nullptr); }
static double nowPrecise() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return tv.tv_sec + tv.tv_usec / 1e6;
}
static void upper(char *s) { for (; *s; s++) *s = (char)toupper((uint8_t)*s); }
static void fmt(char *out, size_t n, const char *f, uint32_t t) {   // local time, in capitals
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  strftime(out, n, f, &tm);
  upper(out);
}
static int localDay(uint32_t t) {
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  return tm.tm_year * 400 + tm.tm_yday;
}
static int localHour(uint32_t t) {
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  return tm.tm_hour;
}
// 25412803125 -> "25,412,803,125"
static void commas(char *out, size_t n, uint64_t x) {
  char t[24];
  snprintf(t, sizeof t, "%llu", (unsigned long long)x);
  int len = strlen(t), j = 0;
  for (int i = 0; i < len && j + 2 < (int)n; i++) {
    if (i && (len - i) % 3 == 0) out[j++] = ',';
    out[j++] = t[i];
  }
  out[j] = 0;
}

// ── Saving ──────────────────────────────────────────────────────────────────
static void loadTle() {
  for (int k = 0; k < 2; k++) {
    tle[k] = Tle();
    if (tleText[k][0]) tleParseText(tle[k], tleText[k]);
  }
}
#define keep(key, x) prefs.putBytes(key, &(x), sizeof(x))
static void fetchSaved(const char *key, void *x, size_t n) {
  if (prefs.getBytesLength(key) == n) prefs.getBytes(key, x, n);
}
static void loadAll() {
  fetchSaved("tle", &tleText, sizeof tleText);
  tleAt = prefs.getUInt("tleAt", 0);
  fetchSaved("crew", &crew, sizeof crew);
  crewAt = prefs.getUInt("crewAt", 0);
  fetchSaved("kp", &kp, sizeof kp);
  fetchSaved("flares", &flares, sizeof flares);
  wxAt = prefs.getUInt("wxAt", 0);
  fetchSaved("rocks", &rocks, sizeof rocks);
  rocksAt = prefs.getUInt("rocksAt", 0);
  loadTle();
}

// ── Updates ─────────────────────────────────────────────────────────────────
// Each source has its own pace; a failed request waits a while before trying again.
enum { SRC_ORBIT, SRC_CREW, SRC_WX, SRC_ROCKS, SRC_COUNT };
static const uint32_t EVERY[SRC_COUNT] = {6 * 3600, 12 * 3600, 30 * 60, 24 * 3600};   // seconds
static const uint32_t RETRY[SRC_COUNT] = {30 * 60, 60 * 60, 10 * 60, 60 * 60};
static uint32_t retryAt[SRC_COUNT];        // millis(); 0 = no wait
static bool     force[SRC_COUNT];          // UPDATE NOW
static int      lastCode = 0;

static uint32_t *ageOf(int s) {
  static uint32_t *A[SRC_COUNT] = {&tleAt, &crewAt, &wxAt, &rocksAt};
  return A[s];
}
static bool due(int s) {
  if (retryAt[s] && (int32_t)(millis() - retryAt[s]) < 0 && !force[s]) return false;
  uint32_t at = *ageOf(s), now = utcNow();
  if (force[s] || !at || now - at >= EVERY[s]) return true;
  // asteroids: also when the (UTC) day changes
  return s == SRC_ROCKS && at / 86400 != now / 86400;
}
static bool firstLoad() {   // something has never come yet
  for (int s = 0; s < SRC_COUNT; s++)
    if (!*ageOf(s) && !retryAt[s]) return true;
  return false;
}
static bool anyForced() {
  for (int s = 0; s < SRC_COUNT; s++)
    if (force[s]) return true;
  return false;
}

static void schedule() {
  if (!clockSet() || netBusy()) return;
  // the passes first: they need no Wi-Fi
  bool passOld = passAt && utcNow() - passAt > 3 * 3600;
  if ((passDirty || passOld || !passAt) && homeOk && (tle[0].ok || tle[1].ok)) {
    if (netAskPasses(tle[0], tle[1], home, nowPrecise())) passDirty = false;
    return;
  }
  if (!settings.online()) return;
  static const uint8_t JOB[SRC_COUNT] = {JOB_ORBIT, JOB_CREW, JOB_WEATHER, JOB_ROCKS};
  for (int s = 0; s < SRC_COUNT; s++)
    if (due(s)) {
      netAsk(JOB[s], s == SRC_ROCKS ? nasaKey : nullptr);
      return;
    }
}

static void takeAnswer() {
  if (!netTake(ans)) return;
  uint32_t now = utcNow();
  int src = -1;
  switch (ans.job) {
    case JOB_ORBIT:
      src = SRC_ORBIT;
      if (ans.ok) {
        for (int k = 0; k < 2; k++)
          if (ans.tle[k][0]) memcpy(tleText[k], ans.tle[k], sizeof tleText[k]);
        loadTle();
        tleAt = now;
        keep("tle", tleText);
        prefs.putUInt("tleAt", tleAt);
        passDirty = true;
      }
      break;
    case JOB_CREW:
      src = SRC_CREW;
      if (ans.ok) {
        crew = ans.crew;
        crewAt = now;
        keep("crew", crew);
        prefs.putUInt("crewAt", crewAt);
      }
      break;
    case JOB_WEATHER:
      src = SRC_WX;
      if (ans.kpOk) { kp = ans.kp; keep("kp", kp); }
      if (ans.flaresOk) { flares = ans.flares; keep("flares", flares); }
      if (ans.ok) { wxAt = now; prefs.putUInt("wxAt", wxAt); }
      break;
    case JOB_ROCKS:
      src = SRC_ROCKS;
      if (ans.ok) {
        rocks = ans.rocks;
        rocksAt = now;
        keep("rocks", rocks);
        prefs.putUInt("rocksAt", rocksAt);
      }
      break;
    case JOB_PASSES:
      for (int k = 0; k < 2; k++) {
        passN[k] = ans.passN[k];
        memcpy(passes[k], ans.pass[k], sizeof passes[k]);
      }
      passAt = now;
      return;
  }
  lastCode = ans.code;
  force[src] = false;
  retryAt[src] = ans.ok ? 0 : (millis() + RETRY[src] * 1000) | 1;
}

// ── Modes ───────────────────────────────────────────────────────────────────
enum Mode : uint8_t { M_PAGE, M_MENU, M_SETUP, M_FIRST, M_PHONE, M_UPDATING, M_OFFLINE, M_ALERT, M_PASS };
static Mode mode = M_PAGE, backMode = M_PAGE;
static int page = 0;                   // 0..5
static bool detail = false;            // the page's list
static int listSel = 0;
static int station = 0;                // 0 ISS, 1 Tiangong
static int voyager = 1;
static uint32_t lastInput = 0, autoAt = 0, offlineUntil = 0;
static bool firstDone = false;         // the first-load screen has been left
static bool flushNext = true;

// ── Lights and sound ────────────────────────────────────────────────────────
enum Glow : uint8_t { GLOW_OFF, GLOW_ALERT, GLOW_PASS, GLOW_KP };
static Glow glow = GLOW_OFF;
static uint32_t glowAt = 0;
static void setGlow(uint8_t g) { glow = (Glow)g; glowAt = millis(); }
static void lights(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last < 40) return;
  last = ms;
  if (!lightOn || glow == GLOW_OFF) { JogDeck.rgb(0, 0, 0); return; }
  float t = (ms - glowAt) / 1000.0f;
  float rise = t < 8 ? t / 8 : 1;                   // slowly brighter over 8 s
  float breathe = 0.55f + 0.45f * sinf(t * 2.1f);   // then a slow breath
  float a = rise * breathe;
  if (glow == GLOW_KP) {
    if (t > 60) { setGlow(GLOW_OFF); return; }
    JogDeck.rgb((uint8_t)(50 * a), (uint8_t)(6 * a), (uint8_t)(10 * a));
  } else {
    JogDeck.rgb((uint8_t)(48 * a), (uint8_t)(26 * a), 0);   // amber, like the screen
  }
}
static void chime() {
  if (!volumeLevel) return;
  JogDeck.speaker.tone(880, 140);
  JogDeck.speaker.tone(0, 60);
  JogDeck.speaker.tone(1175, 160);
  JogDeck.speaker.tone(0, 60);
  JogDeck.speaker.tone(1568, 260);
}
static void click() {
  if (volumeLevel) JogDeck.speaker.tone(1320, 12);
}

// ── Passes and alerts ───────────────────────────────────────────────────────
static const Pass *nextPass(int k, uint32_t now) {
  for (int i = 0; i < passN[k]; i++)
    if (passes[k][i].end > now) return &passes[k][i];
  return nullptr;
}
static int alertK = 0;
static Pass alertPass;
static double firedAt[2] = {0, 0};      // the pass each station last alerted
static uint32_t kpAlertAt = 0;

// The geomagnetic latitude of a place (a tilted dipole: pole at 80.8 N, 72.8 W)
static double magLat(double lat, double lon) {
  const double D = 0.01745329252, PL = 80.8 * D, PO = -72.8 * D;
  double s = sin(lat * D) * sin(PL) + cos(lat * D) * cos(PL) * cos(lon * D - PO);
  return asin(s) / D;
}
// The Kp that brings an aurora to a magnetic latitude (rough, as the usual charts)
static int kpNeeded(double mlat) {
  double m = fabs(mlat);
  return m >= 66 ? 3 : m >= 62 ? 4 : m >= 58 ? 5 : m >= 54 ? 6 : m >= 50 ? 7 : m >= 46 ? 8 : 9;
}
static float kpNow() {
  uint32_t now = utcNow();
  if (kp.now >= 0 && now - kp.nowAt < 3600) return kp.now;
  return kp.n ? kp.kp[kp.n - 1] : 0;
}

static void watch() {
  if (!clockSet()) return;
  uint32_t now = utcNow();
  bool interrupt = mode == M_PAGE || mode == M_OFFLINE || mode == M_UPDATING;
  // a visible pass: the alert before it, then where to look
  for (int k = 0; k < (alertBoth ? 2 : 1); k++) {
    const Pass *p = nextPass(k, now);
    if (!p || !alertMin) continue;
    if (now < p->start && now + alertMin * 60 >= p->start && firedAt[k] != p->start) {
      firedAt[k] = p->start;
      if (!interrupt) continue;
      alertK = k;
      alertPass = *p;
      backMode = mode;
      mode = M_ALERT;
      setGlow(GLOW_ALERT);
      chime();
    }
  }
  if (mode == M_ALERT && now >= alertPass.start) {
    mode = M_PASS;
    setGlow(GLOW_PASS);
    if (volumeLevel) JogDeck.speaker.tone(1568, 120);
  }
  if (mode == M_PASS && now >= alertPass.end) {
    mode = M_PAGE;
    page = 0;
    detail = false;
    station = alertK;
    setGlow(GLOW_OFF);
  }
  // a geomagnetic storm strong enough for an aurora here
  if (kpAlertOn && homeOk && kp.n && now - kpAlertAt > 6 * 3600) {
    float k = kpNow();
    if (k >= kpNeeded(magLat(home.lat, home.lon)) && interrupt) {
      kpAlertAt = now;
      mode = M_PAGE;
      page = 3;
      detail = false;
      setGlow(GLOW_KP);
      chime();
    }
  }
}

// ── Building the screens ────────────────────────────────────────────────────
static UiRow rows[24];
static int rowN = 0;
static void row(const char *a, const char *b, const char *c, const char *d, const char *e, uint8_t ta, uint8_t tb,
                uint8_t tc, uint8_t td, uint8_t te = T_GREEN) {
  if (rowN >= 24) return;
  UiRow &r = rows[rowN++];
  snprintf(r.c[0], 24, "%s", a);
  snprintf(r.c[1], 24, "%s", b);
  snprintf(r.c[2], 24, "%s", c);
  snprintf(r.c[3], 24, "%s", d);
  snprintf(r.c[4], 24, "%s", e);
  r.tone[0] = ta; r.tone[1] = tb; r.tone[2] = tc; r.tone[3] = td; r.tone[4] = te;
}
static void cols(int a, int b, int c, int d, int e) {
  v.cols[0] = a; v.cols[1] = b; v.cols[2] = c; v.cols[3] = d; v.cols[4] = e;
}
// three rows around the chosen one
static void showRows() {
  if (listSel >= rowN) listSel = rowN ? rowN - 1 : 0;
  if (listSel < 0) listSel = 0;
  int top = listSel - 1;
  if (top > rowN - 3) top = rowN - 3;
  if (top < 0) top = 0;
  v.rowCount = rowN - top < 3 ? rowN - top : 3;
  for (int i = 0; i < v.rowCount; i++) v.rows[i] = rows[top + i];
  v.sel = listSel - top;
  v.moreAbove = top > 0;
  v.moreBelow = top + 3 < rowN;
}

static void dirs(char *out, size_t n, const Pass &p, bool fine) {
  snprintf(out, n, "%s\xE2\x86\x92%s", fine ? compass16(p.startAz) : compass8(p.startAz),
           fine ? compass16(p.endAz) : compass8(p.endAz));
}
static const char *dayWord(uint32_t t, uint32_t now) {
  static char w[8];
  if (localDay(t) == localDay(now)) return localHour(t) >= 17 ? "TONIGHT" : "TODAY";
  fmt(w, sizeof w, "%a", t);
  return w;
}

// The ground track: 48 minutes behind and ahead, worked out again every 20 s
static float trackLat[2][2][48], trackLon[2][2][48];
static uint32_t trackAt[2] = {0, 0};
static void fillTrack(int k, double now) {
  if (trackAt[k] && (uint32_t)now - trackAt[k] < 20 && (uint32_t)now >= trackAt[k]) return;
  trackAt[k] = (uint32_t)now;
  SatState s;
  for (int d = 0; d < 2; d++)
    for (int i = 0; i < 48; i++) {
      satAt(tle[k], d ? now + i * 60 : now - i * 60, s);
      trackLat[k][d][i] = s.lat;
      trackLon[k][d][i] = s.lon;
    }
}

static void waitScreen(const char *big, const char *l1, const char *l2) {
  v.screen = UI_WAIT;
  snprintf(v.big, sizeof v.big, "%s", big);
  snprintf(v.line1, sizeof v.line1, "%s", l1);
  snprintf(v.line2, sizeof v.line2, "%s", l2);
}

static void issView(uint32_t ms) {
  int k = station;
  const char *nm = k ? "TIANGONG" : "ISS";
  if (!tle[k].ok) {
    char t[24];
    snprintf(t, sizeof t, "%s", nm);
    waitScreen(t, "NO ORBIT DATA YET", settings.online() ? "ASKING CELESTRAK" : "NEEDS WI-FI ONCE");
    return;
  }
  double now = nowPrecise();
  uint32_t un = (uint32_t)now;
  SatState s;
  satAt(tle[k], now, s);
  v.screen = UI_ISS;
  v.tiangong = k == 1;
  v.satLat = s.lat;
  v.satLon = s.lon;
  snprintf(v.over, sizeof v.over, "%s", uiPlaceName(s.lat, s.lon));
  fillTrack(k, now);
  for (int d = 0; d < 2; d++) {
    for (int i = 0; i < 48; i++) {
      v.track[d][i][0] = trackLat[k][d][i];
      v.track[d][i][1] = trackLon[k][d][i];
    }
    v.trackN[d] = 48;
  }
  double sla, slo;
  sunSubPoint(now, sla, slo);
  v.sunLat = sla;
  v.sunLon = slo;
  v.home = homeOk;
  v.homeLat = home.lat;
  v.homeLon = home.lon;
  // the bottom line: distance, height, speed in turn (3 s each)
  char n[16];
  int which = (ms / 3000) % (homeOk ? 3 : 2) + (homeOk ? 0 : 1);
  if (which == 0) {
    commas(n, sizeof n, (uint64_t)lround(rangeKm(home, s)));
    snprintf(v.bottom, sizeof v.bottom, "%s KM AWAY", n);
  } else if (which == 1) {
    snprintf(n, sizeof n, "%ld", lround(s.altKm));
    snprintf(v.bottom, sizeof v.bottom, "%s KM HIGH", n);
  } else {
    commas(n, sizeof n, (uint64_t)lround(s.speedKmh));
    snprintf(v.bottom, sizeof v.bottom, "%s KM/H", n);
  }
  v.bottomSplit = strlen(n);
  double age = now - tle[k].epoch;
  if (age > 3 * 86400.0) snprintf(v.stale, sizeof v.stale, "ORBIT DATA %d DAYS OLD", (int)(age / 86400));
  else v.stale[0] = 0;
  // the next visible pass
  v.passSoon = false;
  if (!homeOk) {
    strcpy(v.passLabel, "NEXT PASS");
    strcpy(v.passBig, "--:--");
    strcpy(v.passLine1, "SET A CITY");
    strcpy(v.passLine2, "HOLD: MENU");
    return;
  }
  const Pass *p = nextPass(k, un);
  if (!passAt) {
    strcpy(v.passLabel, "NEXT PASS");
    strcpy(v.passBig, "--:--");
    strcpy(v.passLine1, "WORKING");
    strcpy(v.passLine2, "IT OUT");
  } else if (!p) {
    strcpy(v.passLabel, "NEXT PASS");
    strcpy(v.passBig, "NONE");
    strcpy(v.passLine1, "NOT VISIBLE");
    strcpy(v.passLine2, "IN 5 DAYS");
  } else if (un >= p->start) {
    Look l = lookAt(home, s);
    strcpy(v.passLabel, "PASS NOW");
    snprintf(v.passBig, sizeof v.passBig, "%s", compass8(l.az));
    snprintf(v.passLine1, sizeof v.passLine1, "%d\xC2\xB0 UP", (int)lround(fmax(0, l.el)));
    uint32_t left = (uint32_t)p->end - un;
    snprintf(v.passLine2, sizeof v.passLine2, "%u:%02u LEFT", (unsigned)(left / 60), (unsigned)(left % 60));
    v.passSoon = true;
  } else {
    uint32_t dt = (uint32_t)p->start - un;
    if (dt < 3600) {
      strcpy(v.passLabel, "PASS IN MIN");
      snprintf(v.passBig, sizeof v.passBig, "%02u:%02u", (unsigned)(dt / 60), (unsigned)(dt % 60));
    } else if (dt < 86400) {
      strcpy(v.passLabel, "PASS IN");
      snprintf(v.passBig, sizeof v.passBig, "%02u:%02u", (unsigned)(dt / 3600), (unsigned)(dt % 3600 / 60));
    } else {
      strcpy(v.passLabel, "NEXT PASS");
      fmt(v.passBig, sizeof v.passBig, "%a", (uint32_t)p->start);
    }
    char t[8], d[12];
    fmt(t, sizeof t, "%H:%M", (uint32_t)p->start);
    dirs(d, sizeof d, *p, false);
    snprintf(v.passLine1, sizeof v.passLine1, "%s %s", t, d);
    snprintf(v.passLine2, sizeof v.passLine2, "%d\xC2\xB0 \xC2\xB7 %d MIN", (int)lround(p->maxEl),
             (int)lround((p->end - p->start) / 60));
    v.passSoon = dt < 6 * 3600;
  }
}

static void passListView() {
  int k = station;
  uint32_t now = utcNow();
  v.screen = UI_ISS_LIST;
  strcpy(v.title, k ? "TIANGONG \xC2\xB7 PASSES" : "ISS \xC2\xB7 VISIBLE PASSES");
  snprintf(v.titleRight, sizeof v.titleRight, "%s", homeName);
  cols(6, 72, 118, 186, 227);
  rowN = 0;
  if (!homeOk) row("SET YOUR CITY ON THE PHONE PAGE", "", "", "", "", T_AMBER, T_DIM, T_DIM, T_DIM);
  else if (!passAt) row("WORKING OUT THE PASSES", "", "", "", "", T_GREEN, T_DIM, T_DIM, T_DIM);
  for (int i = 0; i < passN[k]; i++) {
    const Pass &p = passes[k][i];
    if (p.end <= now) continue;
    char t[8], d[16], e[8], m[8];
    fmt(t, sizeof t, "%H:%M", (uint32_t)p.start);
    dirs(d, sizeof d, p, true);
    snprintf(e, sizeof e, "%d\xC2\xB0", (int)lround(p.maxEl));
    snprintf(m, sizeof m, "%dM", (int)lround((p.end - p.start) / 60));
    row(dayWord((uint32_t)p.start, now), t, d, e, m, T_AMBER, T_AMBER, T_GREEN, T_GREEN);
  }
  if (homeOk && passAt && !rowN) row("NONE IN THE NEXT 5 DAYS", "", "", "", "", T_GREEN, T_DIM, T_DIM, T_DIM);
  showRows();
}

static void alertView(bool now) {
  uint32_t un = utcNow();
  const char *nm = alertK ? "TIANGONG" : "ISS";
  if (!now) {
    v.screen = UI_ALERT;
    snprintf(v.title, sizeof v.title, "%s PASS \xC2\xB7 GET OUTSIDE", nm);
    uint32_t dt = (uint32_t)alertPass.start > un ? (uint32_t)alertPass.start - un : 0;
    snprintf(v.alertBig, sizeof v.alertBig, "%02u:%02u", (unsigned)(dt / 60), (unsigned)(dt % 60));
    char t[8];
    fmt(t, sizeof t, "%H:%M", (uint32_t)alertPass.start);
    snprintf(v.alertLine, sizeof v.alertLine, "RISES %s \xC2\xB7 MAX %d\xC2\xB0", t, (int)lround(alertPass.maxEl));
    snprintf(v.lookDir, sizeof v.lookDir, "%s", compass8(alertPass.startAz));
    v.lookAz = alertPass.startAz;
    return;
  }
  v.screen = UI_PASS;
  v.tiangong = alertK == 1;
  SatState s;
  satAt(tle[alertK], nowPrecise(), s);
  Look l = lookAt(home, s);
  v.lookAz = l.az;
  v.lookEl = fmax(0, l.el);
  snprintf(v.lookDir, sizeof v.lookDir, "%s", compass8(l.az));
  uint32_t left = (uint32_t)alertPass.end > un ? (uint32_t)alertPass.end - un : 0;
  snprintf(v.leftText, sizeof v.leftText, "%u:%02u LEFT", (unsigned)(left / 60), (unsigned)(left % 60));
}

// "J. WATKINS USA · L. DELANEY USA" (no countries when all are the same)
static void stationLine(int st, char *names, size_t n, char *right, size_t rn) {
  names[0] = 0;
  int count = 0;
  const char *nat = nullptr;
  bool same = true;
  for (int i = 0; i < crew.n; i++) {
    if (crew.p[i].station != st) continue;
    if (!nat) nat = crew.p[i].nat;
    else if (strcmp(nat, crew.p[i].nat)) same = false;
    count++;
  }
  size_t len = 0;
  for (int i = 0; i < crew.n; i++) {
    const Person &p = crew.p[i];
    if (p.station != st) continue;
    len += snprintf(names + len, len < n ? n - len : 0, "%s%s%s%s", len ? " \xC2\xB7 " : "", p.name, same ? "" : " ",
                    same ? "" : p.nat);
    if (len >= n) break;
  }
  if (!count) snprintf(names, n, "%s", crewAt ? "NOBODY NOW" : "LOADING");
  if (count && same && nat && nat[0]) snprintf(right, rn, "%s \xC2\xB7 %d", nat, count);
  else snprintf(right, rn, "%d", count);
}
static void peopleView() {
  v.screen = UI_PEOPLE;
  v.peopleTotal = crew.n;
  strcpy(v.st1, "ISS");
  strcpy(v.st2, "TIANGONG");
  stationLine(ST_ISS, v.names1, sizeof v.names1, v.st1Right, sizeof v.st1Right);
  stationLine(ST_CSS, v.names2, sizeof v.names2, v.st2Right, sizeof v.st2Right);
}
static void peopleListView() {
  v.screen = UI_PEOPLE_LIST;
  strcpy(v.title, "DAYS IN SPACE");
  snprintf(v.titleRight, sizeof v.titleRight, "%d PEOPLE", crew.n);
  cols(6, 112, 153, -265, 0);
  rowN = 0;
  // the longest first
  int order[MAX_PEOPLE];
  for (int i = 0; i < crew.n; i++) order[i] = i;
  for (int i = 0; i < crew.n; i++)
    for (int j = i + 1; j < crew.n; j++)
      if (crew.p[order[j]].since < crew.p[order[i]].since) { int t = order[i]; order[i] = order[j]; order[j] = t; }
  uint32_t now = utcNow();
  for (int i = 0; i < crew.n; i++) {
    const Person &p = crew.p[order[i]];
    char d[12];
    if (p.since && p.since < now) snprintf(d, sizeof d, "%lu D", (unsigned long)((now - p.since) / 86400));
    else strcpy(d, "-");
    row(p.name, p.nat, p.station ? "TIANGONG" : "ISS", d, "", T_GREEN, T_DIM, T_DIM, T_AMBER);
  }
  if (!rowN) row(crewAt ? "NOBODY IN SPACE" : "NOT LOADED YET", "", "", "", "", T_GREEN, T_DIM, T_DIM, T_DIM);
  showRows();
}

// Tonight: worked out again every 10 minutes (or for a new place)
static Tonight tn;
static PlanetView pv[5];
static int pvN = 0;
static MoonPhase mp;
static uint32_t skyAt = 0;
static float skyLat = 999, skyLon = 999;
static void skyUpdate() {
  uint32_t now = utcNow();
  if (skyAt && now - skyAt < 600 && skyLat == (float)home.lat && skyLon == (float)home.lon) return;
  skyAt = now;
  skyLat = home.lat;
  skyLon = home.lon;
  mp = moonPhase(now);
  if (homeOk) {
    tn = tonight(now, home.lat, home.lon);
    pvN = planetsTonight(now, home.lat, home.lon, pv, 5);
  }
}
static void skyTime(char *out, size_t n, double t) {
  if (t <= 0) snprintf(out, n, "--:--");
  else fmt(out, n, "%H:%M", (uint32_t)t);
}
static void skyView() {
  skyUpdate();
  v.screen = UI_SKY;
  v.moonLit = mp.lit;
  v.moonWaxing = mp.waxing;
  v.south = homeOk && home.lat < 0;
  snprintf(v.moonPct, sizeof v.moonPct, "%d%%", (int)lround(mp.lit * 100));
  if (!homeOk) {
    strcpy(v.moonLine, "SET CITY");
    strcpy(v.darkLine, "--:--");
    v.planetCount = 0;
    return;
  }
  char t[8];
  uint32_t now = utcNow();
  if (tn.moonUp) { skyTime(t, sizeof t, tn.moonSet); snprintf(v.moonLine, sizeof v.moonLine, "\xE2\x86\x93%s", t); }
  else { skyTime(t, sizeof t, tn.moonRise); snprintf(v.moonLine, sizeof v.moonLine, "\xE2\x86\x91%s", t); }
  if (!tn.dark) strcpy(v.darkLine, "NONE");
  else if (now >= tn.dark && (!tn.dawn || now < tn.dawn)) strcpy(v.darkLine, "NOW");
  else skyTime(v.darkLine, sizeof v.darkLine, tn.dark);
  v.planetCount = pvN < 3 ? pvN : 3;
  for (int i = 0; i < v.planetCount; i++) {
    v.planet[i] = pv[i].body - 1;     // 1 Mercury .. 5 Saturn
    snprintf(v.planetName[i], sizeof v.planetName[i], "%s", bodyShort(pv[i].body));
    snprintf(v.planetDir[i], sizeof v.planetDir[i], "%s", compass8(pv[i].az));
    skyTime(v.planetTime[i], sizeof v.planetTime[i], pv[i].best);
  }
}
static void skyListView() {
  skyUpdate();
  v.screen = UI_SKY_LIST;
  snprintf(v.title, sizeof v.title, "TONIGHT \xC2\xB7 %s", homeOk ? homeName : "NO CITY");
  v.titleRight[0] = 0;
  cols(6, 113, -250, 0, 0);
  rowN = 0;
  if (!homeOk) {
    row("SET YOUR CITY ON THE PHONE PAGE", "", "", "", "", T_AMBER, T_DIM, T_DIM, T_DIM);
    showRows();
    return;
  }
  char t[8];
  skyTime(t, sizeof t, tn.sunset);
  row("SUNSET", "", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM);
  skyTime(t, sizeof t, tn.dark);
  row("DARK", "", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM);
  if (tn.moonUp) { skyTime(t, sizeof t, tn.moonSet); row("MOON", "SETS", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM); }
  else { skyTime(t, sizeof t, tn.moonRise); row("MOON", "RISES", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM); }
  for (int i = 0; i < pvN; i++) {
    skyTime(t, sizeof t, pv[i].best);
    row(bodyName(pv[i].body), compass8(pv[i].az), t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM);
  }
  skyTime(t, sizeof t, tn.dawn);
  row("DAWN", "", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM);
  skyTime(t, sizeof t, tn.sunrise);
  row("SUNRISE", "", t, "", "", T_GREEN, T_DIM, T_AMBER, T_DIM);
  showRows();
}

static void weatherView() {
  v.screen = UI_WEATHER;
  uint32_t now = utcNow();
  float k = kpNow();
  v.kp = (int)lroundf(k);
  for (int i = 0; i < 24; i++) {
    uint32_t h = now - (23 - i) * 3600;
    float b = 0;
    for (int j = 0; j < kp.n; j++)
      if (h >= kp.t[j] && h < kp.t[j] + 3 * 3600) b = kp.kp[j];
    v.kpBars[i] = b;
  }
  v.kpBars[23] = k;
  const char *a1 = "AURORA", *a2 = "UNLIKELY";
  if (!kp.n) a2 = "NO DATA";
  else if (v.kp >= 7) { a1 = "STORM"; a2 = "LOOK UP"; }
  else if (v.kp >= 6) a2 = "POSSIBLE";
  else if (v.kp >= 4) a2 = "HIGH LAT";
  strcpy(v.aurora1, a1);
  strcpy(v.aurora2, a2);
  // the strongest flare of the last 24 hours
  int best = -1;
  for (int i = 0; i < flares.n; i++)
    if (now - flares.at[i] < 86400 && flareRank(flares.cls[i]) > best) best = flareRank(flares.cls[i]);
  int cls = best / 1000;
  if (!flares.n && !wxAt) { strcpy(v.sunText, "NO DATA"); v.sunTone = T_DIM; }
  else if (cls <= 1) { strcpy(v.sunText, "QUIET"); v.sunTone = T_GREEN; }
  else if (cls == 2) { strcpy(v.sunText, "C-FLARE"); v.sunTone = T_GREEN; }
  else if (cls == 3) { strcpy(v.sunText, "M-FLARE"); v.sunTone = T_AMBER; }
  else { strcpy(v.sunText, "X-FLARE"); v.sunTone = T_RED; }
}
static void weatherListView() {
  v.screen = UI_WEATHER_LIST;
  strcpy(v.title, "AURORA \xC2\xB7 WHAT KP MEANS");
  v.titleRight[0] = 0;
  cols(6, 82, -258, 0, 0);
  rowN = 0;
  row("KP 0-3", "UNLIKELY", "66\xC2\xB0+", "", "", T_GREEN, T_AMBER, T_DIM, T_DIM);
  row("KP 4-5", "HIGH LAT", "58\xC2\xB0+", "", "", T_GREEN, T_AMBER, T_DIM, T_DIM);
  row("KP 6", "POSSIBLE", "54\xC2\xB0+", "", "", T_GREEN, T_AMBER, T_DIM, T_DIM);
  row("KP 7-9", "STORM", "46\xC2\xB0+", "", "", T_GREEN, T_AMBER, T_DIM, T_DIM);
  if (homeOk) {
    double m = magLat(home.lat, home.lon);
    char a[16], b[12];
    snprintf(a, sizeof a, "NEED KP %d", kpNeeded(m));
    snprintf(b, sizeof b, "%d\xC2\xB0", (int)lround(fabs(m)));
    row("HERE", a, b, "", "", T_GREEN, T_AMBER, T_DIM, T_DIM);
  }
  showRows();
}

static const char *sizeWord(float m) {
  return m < 6 ? "CAR" : m < 15 ? "BUS" : m < 30 ? "HOUSE" : m < 70 ? "PLANE" : m < 250 ? "STADIUM"
       : m < 600 ? "TOWER" : "MOUNTAIN";
}
static void timesMoon(char *out, size_t n, float lunar, bool word) {
  if (lunar < 10) snprintf(out, n, "%.1f\xC3\x97%s", lunar, word ? " MOON" : "");
  else snprintf(out, n, "%.0f\xC3\x97%s", lunar, word ? " MOON" : "");
}
static void rocksView() {
  v.screen = UI_ROCKS;
  v.rockCount = rocks.total;
  v.rockPha = false;
  if (!rocks.n) {
    strcpy(v.rockName, rocksAt ? "NONE CLOSE TODAY" : "NO DATA YET");
    strcpy(v.rockLine, rocksAt ? "" : settings.online() ? "ASKING NASA" : "NEEDS WI-FI");
    return;
  }
  const Rock &r = rocks.r[0];
  snprintf(v.rockName, sizeof v.rockName, "%s", r.name);
  timesMoon(v.rockDist, sizeof v.rockDist, r.lunar, true);
  snprintf(v.rockLine, sizeof v.rockLine, "%s-SIZE \xC2\xB7 %.0f KM/S", sizeWord(r.sizeM), r.kms);
  v.rockPha = r.pha;
}
static void rocksListView() {
  v.screen = UI_ROCKS_LIST;
  strcpy(v.title, "FLYBYS TODAY \xC2\xB7 \xC3\x97 MOON");
  v.titleRight[0] = 0;
  cols(6, 91, 140, 238, 0);
  rowN = 0;
  for (int i = 0; i < rocks.n; i++) {
    const Rock &r = rocks.r[i];
    char d[12];
    timesMoon(d, sizeof d, r.lunar, false);
    row(r.name, d, sizeWord(r.sizeM), r.pha ? "PHA" : "", "", T_GREEN, T_AMBER, T_DIM, T_AMBER);
  }
  if (!rowN) row(rocksAt ? "NONE CLOSE TODAY" : "NOT LOADED YET", "", "", "", "", T_GREEN, T_DIM, T_DIM, T_DIM);
  showRows();
}

static void voyagerView() {
  v.screen = UI_VOYAGER;
  v.voyager = voyager;
  double now = nowPrecise();
  double km = voyagerKm(voyager, now);
  commas(v.voyKm, sizeof v.voyKm, (uint64_t)km);
  uint32_t s = (uint32_t)(km / 299792.458);
  snprintf(v.voySignal, sizeof v.voySignal, "%u H %u MIN", (unsigned)(s / 3600), (unsigned)(s % 3600 / 60));
  snprintf(v.voyYears, sizeof v.voyYears, "%d YRS OUT", (int)((now - voyagerLaunch(voyager)) / 31557600.0));
}

// ── The menu ────────────────────────────────────────────────────────────────
enum { I_PHONE, I_ALERT, I_SOUND, I_AUTO, I_UPDATE, I_APPS, I_VERSION, I_COUNT };
static const char *menuItems[I_COUNT] = {"PHONE SETUP", "ALERT", "SOUND", "AUTO PAGES", "UPDATE NOW", "APPS", "VERSION"};
static char menuText[I_COUNT][16];
static int menuSel = 0;
static const int ALERT_STEPS[] = {0, 5, 10, 15, 20, 30};

static void menuView() {
  v.screen = UI_MENU;
  strcpy(menuText[I_PHONE], "");
  if (alertMin) snprintf(menuText[I_ALERT], 16, "%d MIN", alertMin);
  else strcpy(menuText[I_ALERT], "OFF");
  strcpy(menuText[I_SOUND], VOLUME_NAMES[volumeLevel]);
  strcpy(menuText[I_AUTO], autoPages ? "ON" : "OFF");
  strcpy(menuText[I_UPDATE], "");
  if (JogDeckApps.updateAvailable()) snprintf(menuText[I_APPS], 16, "NEW %s", JogDeckApps.latest());
  else strcpy(menuText[I_APPS], "");
  snprintf(menuText[I_VERSION], 16, "%s", APP_VERSION);
  for (int i = 0; i < I_COUNT; i++) {
    v.items[i] = menuItems[i];
    v.values[i] = menuText[i];
  }
  v.itemCount = I_COUNT;
  v.item = menuSel;
}

static void codeView() {
  v.screen = UI_SETUP;
  v.qrLight = true;
  strcpy(v.big, "SCAN ME");
  String a = settings.address();
  if (a.startsWith("http://")) a = a.substring(7);
  if (mode == M_SETUP) {
    strcpy(v.line1, "SET CITY & TIME ZONE");
    snprintf(v.line2, sizeof v.line2, "WI-FI %s", settings.apName());
    strcpy(v.corner, "1/2");
  } else if (mode == M_FIRST) {
    strcpy(v.line1, "SET YOUR CITY");
    snprintf(v.line2, sizeof v.line2, "%s", a.c_str());
    strcpy(v.corner, "2/2");
  } else {
    strcpy(v.line1, "PHONE SETTINGS");
    snprintf(v.line2, sizeof v.line2, "%s", a.c_str());
    v.corner[0] = 0;
  }
  upper(v.line2);
}

static void updatingView(uint32_t ms) {
  v.screen = UI_UPDATING;
  v.big[0] = 0;
  v.steps = SRC_COUNT;
  v.stepsDone = 0;
  for (int s = 0; s < SRC_COUNT; s++)
    if ((*ageOf(s) || retryAt[s]) && !force[s]) v.stepsDone++;
  static const char *WHAT[] = {"ORBIT DATA", "PEOPLE IN SPACE", "SPACE WEATHER", "ASTEROIDS", "PASSES"};
  int job = netBusy() ? netCurrentJob() : -1;
  if (!clockSet()) strcpy(v.line1, "SETTING THE CLOCK");
  else if (job >= 0) snprintf(v.line1, sizeof v.line1, "%s", WHAT[job]);
  else strcpy(v.line1, "ORBIT \xC2\xB7 CREW \xC2\xB7 SPACE WX");
  snprintf(v.corner, sizeof v.corner, "%d/%d", v.stepsDone < SRC_COUNT ? v.stepsDone + 1 : SRC_COUNT, SRC_COUNT);
  v.spinner = true;
  (void)ms;
}

static void offlineView() {
  v.screen = UI_OFFLINE;
  v.big[0] = 0;
  if (!clockSet()) strcpy(v.line1, "WAITING FOR THE TIME");
  else if (tle[0].ok) strcpy(v.line1, "ISS POSITION STILL LIVE");
  else strcpy(v.line1, "NEEDS WI-FI ONCE");
  const char *w = settings.wifiName();
  if (w && w[0]) snprintf(v.line2, sizeof v.line2, "JOINING %s", w);
  else strcpy(v.line2, "HOLD: MENU \xC2\xB7 PHONE SETUP");
  upper(v.line2);
}

static void buildView(uint32_t ms) {
  switch (mode) {
    case M_SETUP: case M_FIRST: case M_PHONE: codeView(); return;
    case M_MENU: menuView(); return;
    case M_UPDATING: updatingView(ms); return;
    case M_OFFLINE: offlineView(); return;
    case M_ALERT: alertView(false); return;
    case M_PASS: alertView(true); return;
    case M_PAGE: break;
  }
  v.page = page;
  if (!clockSet() && page != 1 && page != 4) {
    waitScreen("NO CLOCK YET", "THE TIME COMES FROM THE INTERNET", settings.online() ? "ASKING..." : "NEEDS WI-FI");
    return;
  }
  switch (page) {
    case 0: if (detail) passListView(); else issView(ms); break;
    case 1: if (detail) peopleListView(); else peopleView(); break;
    case 2: if (detail) skyListView(); else skyView(); break;
    case 3: if (detail) weatherListView(); else weatherView(); break;
    case 4: if (detail) rocksListView(); else rocksView(); break;
    case 5: voyagerView(); break;
  }
}

// ── The wheel ───────────────────────────────────────────────────────────────
static void openApps() {
  JogDeckApps.open();
  lastInput = millis();
  mode = M_PAGE;
  detail = false;
  flushNext = true;
}
static void updateNow() {
  for (int s = 0; s < SRC_COUNT; s++) { force[s] = true; retryAt[s] = 0; }
  passDirty = true;
  if (settings.online()) mode = M_UPDATING;
  else { mode = M_OFFLINE; offlineUntil = millis() + 8000; }
}
static void menuPress() {
  switch (menuSel) {
    case I_PHONE: mode = M_PHONE; break;
    case I_ALERT: {
      int i = 0;
      while (i < 6 && ALERT_STEPS[i] != alertMin) i++;
      alertMin = ALERT_STEPS[(i + 1) % 6];
      settings.set("alertmin", (long)alertMin);
      break;
    }
    case I_SOUND:
      volumeLevel = (volumeLevel + 1) % 4;
      settings.set("sound", (long)volumeLevel);
      JogDeck.speaker.volume(VOLUME[volumeLevel]);
      if (volumeLevel) JogDeck.speaker.tone(1320, 80);
      break;
    case I_AUTO:
      autoPages = !autoPages;
      settings.set("auto", autoPages ? 1L : 0L);
      break;
    case I_UPDATE: updateNow(); break;
    case I_APPS: openApps(); break;
    case I_VERSION: break;
  }
}

static void onWheel(JogEvent e) {
  lastInput = millis();
  autoAt = millis();
  if (glow == GLOW_KP) setGlow(GLOW_OFF);
  switch (mode) {
    case M_SETUP:
      return;                                  // until the Wi-Fi is set
    case M_FIRST: case M_PHONE: case M_OFFLINE: case M_UPDATING:
      firstDone = true;
      offlineUntil = 0;
      if (e == JOG_HOLD) { mode = M_MENU; menuSel = 0; }
      else mode = M_PAGE;
      return;
    case M_ALERT: case M_PASS:
      setGlow(GLOW_OFF);
      mode = M_PAGE;
      page = 0;
      detail = false;
      station = alertK;
      return;
    case M_MENU:
      if (e == JOG_UP && menuSel > 0) { menuSel--; click(); }
      else if (e == JOG_DOWN && menuSel < I_COUNT - 1) { menuSel++; click(); }
      else if (e == JOG_CENTER) menuPress();
      else if (e == JOG_HOLD) mode = M_PAGE;
      return;
    case M_PAGE: break;
  }
  if (e == JOG_HOLD) { mode = M_MENU; menuSel = 0; return; }
  if (detail) {
    if (e == JOG_UP) { if (listSel > 0) { listSel--; click(); } }
    else if (e == JOG_DOWN) { if (listSel < rowN - 1) { listSel++; click(); } }
    else if (e == JOG_CENTER) {
      detail = false;
      if (page == 0) { station ^= 1; trackAt[station] = 0; }   // the passes, then the other station
    }
    return;
  }
  if (e == JOG_UP) { page = (page + UI_PAGES - 1) % UI_PAGES; click(); }
  else if (e == JOG_DOWN) { page = (page + 1) % UI_PAGES; click(); }
  else if (e == JOG_CENTER) {
    if (page == 5) voyager = voyager == 1 ? 2 : 1;
    else {
      detail = true;
      listSel = 0;
      if (page == 3) listSel = kpNow() < 3.5f ? 0 : kpNow() < 5.5f ? 1 : kpNow() < 6.5f ? 2 : 3;
    }
  }
}

// ── Serial debug: the wheel, screenshots, test states ────────────────────────
//   u d c h       up, down, press, hold
//   shot          the frame buffer, raw RGB565
//   i             memory, Wi-Fi, data ages, the next passes
//   t N           a test pass of the ISS N seconds from now (the alert comes at once
//                 if N is under the alert time), 3 minutes long
//   k N           a test Kp of N (k off: the real one)
//   r             update now
static String cmd;
static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}
static void info() {
  uint32_t now = utcNow();
  Serial.printf("heap %u, psram %u, wifi %s %s, clock %s, mode %d page %d, place %s\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getFreePsram(), settings.online() ? "on" : "off", WiFi.localIP().toString().c_str(),
                clockSet() ? "set" : "not set", mode, page, homeOk ? "set" : "not set");
  Serial.printf("ages (s): orbit %ld, crew %ld, weather %ld, rocks %ld; last http %d\n", tleAt ? (long)(now - tleAt) : -1L,
                crewAt ? (long)(now - crewAt) : -1L, wxAt ? (long)(now - wxAt) : -1L,
                rocksAt ? (long)(now - rocksAt) : -1L, lastCode);
  for (int k = 0; k < 2; k++) {
    if (tle[k].ok) {
      SatState s;
      satAt(tle[k], nowPrecise(), s);
      Serial.printf("%s epoch age %.1f h, now lat %.3f lon %.3f alt %.1f km, %.0f km/h, over %s\n", k ? "CSS" : "ISS",
                    (now - tle[k].epoch) / 3600, s.lat, s.lon, s.altKm, s.speedKmh, uiPlaceName(s.lat, s.lon));
    }
    for (int i = 0; i < passN[k]; i++) {
      const Pass &p = passes[k][i];
      char t[24];
      fmt(t, sizeof t, "%a %H:%M:%S", (uint32_t)p.start);
      Serial.printf("  pass %s %3.0fs max %2.0f az %3.0f->%3.0f\n", t, p.end - p.start, p.maxEl, p.startAz, p.endAz);
    }
  }
  Serial.printf("crew %d, kp %.2f (%d blocks), flares %d, rocks %d of %d\n", crew.n, kpNow(), kp.n, flares.n, rocks.n,
                rocks.total);
}
static void testPass(long secs) {
  if (!tle[0].ok || !homeOk) { Serial.println("needs the ISS elements and a place"); return; }
  Pass p;
  p.start = utcNow() + secs;
  p.end = p.start + 180;
  p.maxEl = 64;
  p.maxAt = p.start + 90;
  p.startAz = 300;
  p.endAz = 120;
  p.maxAz = 30;
  p.visible = true;
  memmove(&passes[0][1], &passes[0][0], sizeof(Pass) * (MAX_PASSES - 1));
  passes[0][0] = p;
  if (passN[0] < MAX_PASSES) passN[0]++;
  firedAt[0] = 0;
  Serial.printf("test pass in %ld s (the arrow follows the real ISS)\n", secs);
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
        case 'r': updateNow(); break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      else if (cmd.startsWith("t ")) testPass(cmd.substring(2).toInt());
      else if (cmd == "k off") { kp.now = -1; Serial.println("real Kp"); }
      else if (cmd.startsWith("k ")) {
        kp.now = cmd.substring(2).toFloat();
        kp.nowAt = utcNow();
        kpAlertAt = 0;
        Serial.printf("test Kp %.1f\n", kp.now);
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
                  "For the passes over you, tonight's sky and the aurora. It stays on JogDeck: it is never sent anywhere.");
  settings.text("place", "Other place: name", "", "A short name for the screen, e.g. Home");
  settings.text("where", "Other place: latitude, longitude", "",
                "In degrees, south and west negative, e.g. -33.87, 151.21 (a map app shows them)");
  settings.choice("tz", "Time zone", zoneOptions, 0, "Times on the screen are in this zone (summer time included).");
  settings.group("Alerts");
  settings.number("alertmin", "Alert before a visible pass (minutes, 0 = off)", 10, 0, 60);
  settings.choice("alerts", "Alerts for", "The ISS|The ISS and Tiangong", 0);
  settings.toggle("kpalert", "Alert when an aurora may be seen from your place", true);
  settings.choice("sound", "Sound", "Off|Low|Mid|High", 2);
  settings.toggle("light", "Light on the back at alerts", true);
  settings.group("Screen");
  settings.toggle("auto", "Change the page every 20 seconds when left alone", false);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.group("Data");
  settings.secret("nasakey", "NASA API key (optional)",
                  "Asteroids come from NASA NeoWs with the shared DEMO_KEY. A free key of your own (api.nasa.gov) "
                  "is never short of requests.");
  settings.load();
  prefs.begin("spacenow", false);
  applySettings();
  loadAll();
  netBegin();

  v.screen = UI_UPDATING;
  updatingView(millis());
  uiDraw(JogDeck.display.framebuffer(), v, millis());
  JogDeck.display.flush();

  settings.begin();
  if (!settings.online() && !settings.setupOpen()) { mode = M_OFFLINE; offlineUntil = millis() + 10000; }
  else if (firstLoad()) mode = M_UPDATING;
  lastInput = autoAt = millis();
}

void loop() {
  uint32_t ms = millis();
  settings.loop();

  static bool wasOnline = false;
  bool online = settings.online();
  if (online != wasOnline) {
    wasOnline = online;
    if (online) {
      configTzTime(getenv("TZ") ? getenv("TZ") : "UTC0", "pool.ntp.org", "time.google.com");
      if (mode == M_SETUP || mode == M_OFFLINE) mode = firstLoad() && !firstDone ? M_UPDATING : M_PAGE;
    }
  }
  if (settings.setupOpen() && !online && mode != M_PHONE) mode = M_SETUP;
  if (mode == M_SETUP && !settings.setupOpen()) mode = online ? M_PAGE : M_OFFLINE;
  if (settings.changed()) applySettings();
  if (online && !homeOk && (mode == M_PAGE || mode == M_UPDATING) && !firstDone && !firstLoad()) mode = M_FIRST;
  if (mode == M_FIRST && homeOk) mode = M_PAGE;
  static uint32_t updatingSince = 0;
  if (mode != M_UPDATING) updatingSince = ms;
  bool updDone = !firstLoad() && !anyForced() && !netBusy();
  if (mode == M_UPDATING && (updDone || ms - updatingSince > 90000)) {   // or give up after 90 s: the pages work anyway
    mode = M_PAGE;
    firstDone = true;
    for (int s = 0; s < SRC_COUNT; s++) force[s] = false;
  }
  if (mode == M_OFFLINE && offlineUntil && (int32_t)(ms - offlineUntil) > 0) { mode = M_PAGE; offlineUntil = 0; }

  takeAnswer();
  schedule();

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);
  watch();

  // left alone: back from the lists and the menu after 2 minutes; the pages turn by themselves if asked
  if ((int32_t)(ms - lastInput) > 120000 && (detail || mode == M_MENU || mode == M_PHONE)) {
    detail = false;
    if (mode == M_MENU || mode == M_PHONE) mode = M_PAGE;
    lastInput = ms;
  }
  if (autoPages && mode == M_PAGE && !detail && JogDeck.idle() > 20000 && ms - autoAt > 20000) {
    autoAt = ms;
    page = (page + 1) % UI_PAGES;
  }
  lights(ms);

  // draw about 30 times a second; send it only when the picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  if (ms - lastFrame >= 33) {
    lastFrame = ms;
    uint16_t *fb = JogDeck.display.framebuffer();
    buildView(ms);
    uiDraw(fb, v, ms);
    if (v.screen == UI_SETUP) {
      settings.screenChanged();            // brings the code up to date
      settings.drawQr(1, 1, 74, LB_RGB(5, 10, 7), LB_RGB(0xE8, 0xFF, 0xF0));
    }
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)fb;
    for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    if (h != lastHash || flushNext) { lastHash = h; flushNext = false; JogDeck.display.flush(); }
  }
  delay(1);
}
