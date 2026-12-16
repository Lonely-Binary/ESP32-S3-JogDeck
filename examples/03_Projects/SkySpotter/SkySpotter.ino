// SkySpotter - the planes over your home: the nearest one, a radar, a list and today's numbers
/*
  SkySpotter - a plane radar for JogDeck.

  Which planes are in the sky near you right now: the nearest one big (its
  shape turned to where it flies, callsign, route, altitude, distance), a
  half-arc radar, a list by distance, each plane's details (flight, flight
  data, the aircraft type with a few facts, a code to scan for its photos) and
  today's numbers (top types, classes, records, a 24-hour chart). A plane
  passing overhead, or a rare type, gets an alert with the light on the back.

    Wheel up / down    nearest -> radar -> list -> today (4 pages) -> nearest
    Press              the plane's details (4 pages: up / down turn them), press again: back
    Hold               menu: phone setup, show all / airliners, alert sound, apps, about

  Data: positions from adsb.lol (open data, ODbL 1.0), free without a key: 500
  requests a day per address, so SkySpotter spreads them over the day (about
  every 3 minutes) and asks more often while you use the wheel or a plane comes
  close. Between answers each plane moves on along its track. Routes from
  adsbdb.com, kept in memory only. Your location never leaves JogDeck except
  rounded to 0.01 degree (about 1 km) in the request to adsb.lol.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck, ArduinoJson 7

  Design: "Glass cockpit" - font Rajdhani (SIL OFL 1.1). Airlines and types
  are named as text only: no logos, liveries or photos on the device.
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>
#include "qrcode.h"            // part of the ESP32 board package
#include "Ui.h"
#include "Parse.h"
#include "Net.h"
#include "Types.h"
#include "zones.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

JogDeckSettings settings("SkySpotter", APP_VERSION);
static Preferences prefs;

// ── Settings ────────────────────────────────────────────────────────────────
static bool   haveHome = false;
static double homeLat = 0, homeLon = 0;      // never printed, never logged
static int    radiusKm = 25, distUnit = 0, altUnit = 0, facing = 0, showFilter = 0;
static bool   overheadOn = true, rareOn = true, lightOn = true;
static int    alertKm = 3, volumeLevel = 2, bright = 80, dimAfter = 0;
static char   apiKey[80] = "";
static char   whereText[64] = "";             // what was typed: a city or "lat, lon"
static char   placeWanted[64] = "";           // a city still to look up
static const int VOLUME[4] = {0, 15, 30, 50};
static const char *UNIT_NAME[3] = {"KM", "NM", "MI"};
static const float UNIT_PER_KM[3] = {1.0f, 0.539957f, 0.621371f};

static void upper(char *s) { for (; *s; s++) *s = (char)toupper((uint8_t)*s); }

static void setHome(double lat, double lon) {
  homeLat = lat;
  homeLon = lon;
  haveHome = true;
}

// The location: "lat, lon" is used as it is; a city is looked up once (Open-Meteo)
// and the answer kept, so it is not asked again at every start.
static void applyWhere() {
  String w = settings.get("where");
  w.trim();
  snprintf(whereText, sizeof whereText, "%s", w.c_str());
  placeWanted[0] = 0;
  double lat, lon;
  if (!whereText[0]) { haveHome = false; return; }
  if (parseLatLon(whereText, lat, lon)) { setHome(lat, lon); return; }
  if (prefs.getString("geoq", "") == whereText) {
    setHome(prefs.getDouble("glat", 0), prefs.getDouble("glon", 0));
    return;
  }
  haveHome = false;
  snprintf(placeWanted, sizeof placeWanted, "%s", whereText);
}

static void applySettings() {
  int z = constrain((int)settings.getInt("tz"), 0, ZONE_COUNT - 1);
  setenv("TZ", ZONES[z].tz, 1);
  tzset();
  radiusKm = constrain((int)settings.getInt("radius"), 10, 50);
  distUnit = constrain((int)settings.getInt("dunit"), 0, 2);
  altUnit = constrain((int)settings.getInt("aunit"), 0, 1);
  facing = constrain((int)settings.getInt("face"), 0, 7);
  showFilter = constrain((int)settings.getInt("show"), 0, 1);
  overheadOn = settings.getBool("over");
  alertKm = constrain((int)settings.getInt("overkm"), 1, 10);
  rareOn = settings.getBool("rare");
  volumeLevel = constrain((int)settings.getInt("sound"), 0, 3);
  lightOn = settings.getBool("light");
  bright = settings.getInt("bright");
  dimAfter = settings.getInt("dim");
  snprintf(apiKey, sizeof apiKey, "%s", settings.get("key").c_str());
  JogDeck.brightness(bright);
  JogDeck.speaker.volume(VOLUME[volumeLevel]);
  applyWhere();
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }
static bool localNow(struct tm &tm) {
  if (!clockSet()) return false;
  time_t t = time(nullptr);
  localtime_r(&t, &tm);
  return true;
}

// ── Geometry ────────────────────────────────────────────────────────────────
static const double DEG = M_PI / 180;
// East and north of home, km (flat-earth is fine within 50 km)
static void offsetKm(double lat, double lon, float &east, float &north) {
  east = (float)((lon - homeLon) * DEG * 6371.0 * cos(homeLat * DEG));
  north = (float)((lat - homeLat) * DEG * 6371.0);
}
static float greatKm(double la1, double lo1, double la2, double lo2) {
  double a = sin((la2 - la1) * DEG / 2), b = sin((lo2 - lo1) * DEG / 2);
  double h = a * a + cos(la1 * DEG) * cos(la2 * DEG) * b * b;
  return (float)(2 * 6371.0 * asin(sqrt(h)));
}
static const char *compass(float deg) {
  static const char *n[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int i = (int)floorf(fmodf(deg + 360 + 22.5f, 360) / 45);
  return n[i & 7];
}

// ── The sky: the last answer, moved on along each track ─────────────────────
static PlaneList *sky;                   // in PSRAM
static uint32_t   skyAt = 0;             // millis() when it came
static Seen seen[MAX_PLANES];
static int  seenCount = 0;

static bool isAirliner(const Plane &p, uint8_t cls) {
  if (cls == CL_NARROW || cls == CL_WIDE || cls == CL_SUPER || cls == CL_CARGO) return true;
  const TypeInfo *t = typeFind(p.type);
  return cls == CL_PROP && t && t->seats >= 19;
}
// Where a plane is now: its last position, moved on at its speed and track
// (for up to 4 minutes; an older position is left where it was)
static void now(const Plane &p, Seen &s) {
  double lat = p.lat, lon = p.lon;
  float age = p.seen + (millis() - skyAt) / 1000.0f;
  if (age > 240) age = 240;
  if (p.hasTrack && p.gs > 30 && !p.ground) {
    float km = p.gs * 1.852f * age / 3600;
    lat += km * cos(p.track * DEG) / 6371.0 / DEG;
    lon += km * sin(p.track * DEG) / (6371.0 * cos(lat * DEG)) / DEG;
  }
  offsetKm(lat, lon, s.east, s.north);
  s.dist = sqrtf(s.east * s.east + s.north * s.north);
  s.bearing = fmodf(atan2f(s.east, s.north) / DEG + 360, 360);
}
static void updateSeen() {
  seenCount = 0;
  if (!sky || !haveHome) return;
  for (int i = 0; i < sky->n; i++) {
    const Plane &p = sky->p[i];
    if (p.ground) continue;
    Seen s;
    s.i = i;
    s.cls = typeClass(p.type, p.cat, p.cs);
    if (showFilter == 1 && !isAirliner(p, s.cls)) continue;
    now(p, s);
    if (s.dist > radiusKm * 1.05f) continue;
    // by distance
    int at = seenCount++;
    while (at > 0 && seen[at - 1].dist > s.dist) { seen[at] = seen[at - 1]; at--; }
    seen[at] = s;
  }
}
static int findSeen(uint32_t hex) {
  for (int k = 0; k < seenCount; k++)
    if (sky->p[seen[k].i].hex == hex) return k;
  return -1;
}

// ── Routes (adsbdb), kept in memory only ────────────────────────────────────
#define ROUTES 40
static struct { Route r; uint32_t at; } routes[ROUTES];
static char routeWanted[3][9];           // callsigns to look up, most wanted first
static uint32_t routeTriedAt = 0;

// Only airline flights have routes: three letters and a number ("QFA81")
static bool flightNumber(const char *cs) {
  if (strlen(cs) < 4) return false;
  for (int i = 0; i < 3; i++) if (!isalpha((uint8_t)cs[i])) return false;
  return isdigit((uint8_t)cs[3]);
}
static const Route *routeOf(const char *cs) {
  for (auto &e : routes)
    if (e.at && !strcmp(e.r.cs, cs) && millis() - e.at < 6 * 3600000UL) return &e.r;
  return nullptr;
}
static void keepRoute(const Route &r) {
  int slot = 0;
  for (int i = 0; i < ROUTES; i++) {
    if (!strcmp(routes[i].r.cs, r.cs)) { slot = i; break; }
    if (routes[i].at < routes[slot].at) slot = i;
  }
  routes[slot].r = r;
  routes[slot].at = millis() ? millis() : 1;
}
static void wantRoute(int prio, const char *cs) {
  if (!flightNumber(cs) || routeOf(cs)) return;
  snprintf(routeWanted[prio], sizeof routeWanted[prio], "%s", cs);
}

// ── Today's numbers ─────────────────────────────────────────────────────────
#define TYPES_KEPT 64
#define SEEN_KEPT 1500
struct Today {
  uint32_t magic = 0x534B5931;           // "SKY1": the file's layout
  int32_t  day = 0;                      // yyyymmdd, local
  uint16_t total = 0;
  uint16_t hist[24] = {0};
  uint16_t cls[CL_COUNT] = {0};
  struct { char name[12]; uint16_t n; } types[TYPES_KEPT];
  uint8_t  nTypes = 0;
  int32_t  hiAlt = -1;                   // feet
  float    fast = -1;                    // knots
  float    close = -1;                   // km
  char     hiSub[24] = "", fastSub[24] = "", closeSub[24] = "";
  uint16_t nSeen = 0;
  uint32_t seenHex[SEEN_KEPT];
};
static Today *today;                     // in PSRAM
static bool   todayDirty = false;
static uint32_t todaySavedAt = 0;
static const char *TODAY_FILE = "/skyspotter/today.bin";

static void todaySave() {
  if (!today || !today->day) return;
  fs::FS &fs = settings.files();
  if (!fs.exists("/skyspotter")) fs.mkdir("/skyspotter");
  File f = fs.open(TODAY_FILE, "w");
  if (f) { f.write((const uint8_t *)today, sizeof(Today)); f.close(); }
  todayDirty = false;
  todaySavedAt = millis();
}
static void todayLoad() {
  fs::FS &fs = settings.files();
  File f = fs.open(TODAY_FILE, "r");
  if (!f) return;
  if (f.size() == sizeof(Today)) f.read((uint8_t *)today, sizeof(Today));
  f.close();
  if (today->magic != 0x534B5931) new (today) Today();
}
static int32_t dayNumber(const struct tm &tm) { return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday; }

static const char *shortOf(const Plane &p, uint8_t cls) {
  const TypeInfo *t = typeFind(p.type);
  if (t) return t->shortName;
  if (p.type[0]) return p.type;
  return uiClassName(cls);
}
static void subOf(char *out, size_t n, const Plane &p, uint8_t cls) {
  snprintf(out, n, "%s \xC2\xB7 %s", p.cs[0] ? p.cs : p.reg[0] ? p.reg : "?", shortOf(p, cls));
}
// Count the planes of a new answer: each one once a day
static void countPlanes() {
  struct tm tm;
  if (!today || !sky || !haveHome || !localNow(tm)) return;
  int32_t d = dayNumber(tm);
  if (today->day != d) {                 // a new day
    if (today->day) todaySave();
    new (today) Today();
    today->day = d;
    todayDirty = true;
  }
  for (int i = 0; i < sky->n; i++) {
    const Plane &p = sky->p[i];
    if (p.ground || !p.hex) continue;
    float e, nn;
    offsetKm(p.lat, p.lon, e, nn);
    float dist = sqrtf(e * e + nn * nn);
    if (dist > radiusKm) continue;
    uint8_t cls = typeClass(p.type, p.cat, p.cs);
    // records: from the positions as received
    char sub[24];
    if (p.alt > today->hiAlt) { today->hiAlt = p.alt; subOf(sub, sizeof sub, p, cls); strcpy(today->hiSub, sub); todayDirty = true; }
    if (p.gs > today->fast) { today->fast = p.gs; subOf(sub, sizeof sub, p, cls); strcpy(today->fastSub, sub); todayDirty = true; }
    if (today->close < 0 || dist < today->close) {
      today->close = dist;
      snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", p.cs[0] ? p.cs : p.reg[0] ? p.reg : "?",
               cls == CL_HELI ? "HELI" : shortOf(p, cls));
      strcpy(today->closeSub, sub);
      todayDirty = true;
    }
    bool known = false;
    for (int k = 0; k < today->nSeen && !known; k++) known = today->seenHex[k] == p.hex;
    if (known) continue;
    if (today->nSeen < SEEN_KEPT) today->seenHex[today->nSeen++] = p.hex;
    today->total++;
    today->hist[tm.tm_hour]++;
    today->cls[cls]++;
    const char *name = shortOf(p, cls);
    int t = 0;
    while (t < today->nTypes && strcmp(today->types[t].name, name)) t++;
    if (t == today->nTypes && t < TYPES_KEPT) {
      snprintf(today->types[t].name, sizeof today->types[t].name, "%s", name);
      today->types[t].n = 0;
      today->nTypes++;
    }
    if (t < today->nTypes) today->types[t].n++;
    todayDirty = true;
  }
}

// ── Updates: adsb.lol's daily budget ────────────────────────────────────────
// adsb.lol answers 500 requests a day per address without a key (more with a
// free key). Each answer says how many are left and when the day's window
// starts again, so the time between requests is the time left divided by the
// requests left (keeping a few spare): about 3 minutes without a key. While
// you use the wheel, or a plane comes close, it asks every 20 seconds and the
// rest of the day slows down to make up for it.
static long     limitLeft = -1;          // requests left in the window (-1: not known yet)
static uint32_t limitResetAt = 0;        // millis() when the window starts again
static uint32_t lastAsk = 0, lastOk = 0, nextAsk = 0;
static uint32_t blockedUntil = 0;
static int      fails = 0;
static bool     wantNow = false;         // ask as soon as possible (a setting changed)
static uint32_t lastInput = 0;
static char     lastError[32] = "";

static bool closeCall() {                // a plane heading in, within twice the alert distance + 5 km
  for (int k = 0; k < seenCount && k < 5; k++)
    if (seen[k].dist < alertKm * 2 + 5) return true;
  return false;
}
static uint32_t gapMs() {
  bool active = millis() - lastInput < 180000UL || closeCall();
  uint32_t least = active ? 20000 : 45000;
  if (limitLeft < 0) return 60000;
  int32_t windowMs = (int32_t)(limitResetAt - millis());
  if (windowMs < 0) return least;
  long spare = limitLeft - 15;
  if (spare <= 0) return (uint32_t)windowMs + 5000;
  uint32_t even = (uint32_t)(windowMs / spare);
  if (even > 900000UL) even = 900000UL;
  return even > least ? even : least;
}

static void schedule() {
  if (!settings.online() || netBusy()) return;
  uint32_t ms = millis();
  if (placeWanted[0]) {                  // a city to look up first
    static uint32_t placeTried = 0;
    if (!placeTried || ms - placeTried > 60000) {
      placeTried = ms;
      netAsk(JOB_PLACE, placeWanted);
    }
    return;
  }
  if (!haveHome) return;
  if ((int32_t)(blockedUntil - ms) > 0) return;
  bool due = !lastAsk || wantNow || (int32_t)(ms - nextAsk) >= 0;
  if (due) {
    double lat = round(homeLat * 100) / 100, lon = round(homeLon * 100) / 100;   // about 1 km
    int nm = (int)ceilf(radiusKm / 1.852f);
    if (netAsk(JOB_PLANES, nullptr, lat, lon, nm, apiKey)) {
      lastAsk = ms;
      wantNow = false;
    }
    return;
  }
  // a route, at most one every 3 seconds
  if (ms - routeTriedAt > 3000) {
    for (auto &w : routeWanted) {
      if (!w[0]) continue;
      if (routeOf(w)) { w[0] = 0; continue; }
      routeTriedAt = ms;
      netAsk(JOB_ROUTE, w);
      w[0] = 0;
      break;
    }
  }
}

static void takeAnswer() {
  static NetAnswer a;
  if (!netTake(a)) return;
  uint32_t ms = millis();
  switch (a.job) {
    case JOB_PLANES:
      if (a.remaining >= 0) limitLeft = a.remaining;
      if (a.resetIn >= 0) limitResetAt = ms + (uint32_t)a.resetIn * 1000UL;
      if (a.ok) {
        *sky = a.planes;
        skyAt = ms;
        lastOk = ms;
        fails = 0;
        lastError[0] = 0;
        updateSeen();
        countPlanes();
        nextAsk = ms + gapMs();
      } else if (a.code == 429) {
        uint32_t s = a.retryAfter > 0 ? a.retryAfter : 600;
        blockedUntil = ms + s * 1000UL;
        snprintf(lastError, sizeof lastError, "DAILY LIMIT \xC2\xB7 %lu MIN", (unsigned long)(s + 59) / 60);
      } else {
        fails++;
        nextAsk = ms + min(30000UL << min(fails, 4), 600000UL);
        snprintf(lastError, sizeof lastError, a.code < 0 ? "SERVER NOT REACHED" : "SERVER ANSWERED %d", a.code);
      }
      Serial.printf("[net] planes: HTTP %d, %d planes, %ld left, next in %lus\n", a.code, a.ok ? a.planes.n : -1,
                    limitLeft, (unsigned long)((nextAsk - ms) / 1000));
      break;
    case JOB_ROUTE:
      if (a.ok) keepRoute(a.route);
      break;
    case JOB_PLACE:
      if (a.ok) {
        prefs.putString("geoq", placeWanted);
        prefs.putDouble("glat", a.lat);
        prefs.putDouble("glon", a.lon);
        prefs.putString("gname", a.place);
        setHome(a.lat, a.lon);
        placeWanted[0] = 0;
        wantNow = true;
        Serial.printf("[net] place found: %s\n", a.place);   // the place's name, not the coordinates
      } else {
        snprintf(lastError, sizeof lastError, a.code == 200 ? "PLACE NOT FOUND" : "PLACE LOOKUP FAILED");
      }
      break;
  }
}

// ── Screens and the wheel ───────────────────────────────────────────────────
enum Mode : uint8_t { M_SETUP, M_NEAREST, M_RADAR, M_LIST, M_STATS, M_DETAIL, M_MENU, M_PHONE, M_ABOUT, M_ALERT };
static Mode     mode = M_NEAREST, backMode = M_NEAREST;
static int      listSel = 0, statsPage = 0, detailPage = 0, menuSel = 0;
static uint32_t listHex = 0, detailHex = 0;
static Plane    detailCopy;              // the plane the details are about (kept if it leaves)
static bool     flushNext = false, screenOff = false;
static UiView   v;

enum MenuItem { I_PHONE, I_SHOW, I_SOUND, I_APPS, I_ABOUT, I_COUNT };
static const char *menuItems[I_COUNT] = {"PHONE SETUP", "SHOW", "ALERT SOUND", "APPS", "ABOUT"};
static char menuValueText[I_COUNT][16];
static const char *menuValues[I_COUNT];

static void openDetail(const Plane &p) {
  detailCopy = p;
  detailHex = p.hex;
  detailPage = 0;
  backMode = mode == M_ALERT ? M_NEAREST : mode;
  mode = M_DETAIL;
}
static void openApps() {
  JogDeckApps.open();
  lastInput = millis();
  mode = M_NEAREST;
  flushNext = true;
}
static void menuPress() {
  switch (menuSel) {
    case I_PHONE: mode = M_PHONE; break;
    case I_SHOW:
      showFilter = 1 - showFilter;
      settings.set("show", (long)showFilter);
      updateSeen();
      break;
    case I_SOUND:
      volumeLevel = volumeLevel ? 0 : 2;
      settings.set("sound", (long)volumeLevel);
      JogDeck.speaker.volume(VOLUME[volumeLevel]);
      if (volumeLevel) JogDeck.speaker.tone(1320, 60);
      break;
    case I_APPS: openApps(); break;
    case I_ABOUT: mode = M_ABOUT; break;
  }
}

// ── Alerts ──────────────────────────────────────────────────────────────────
static uint8_t  alertKind = 0;           // UI_OVERHEAD or UI_RARE
static uint32_t alertAt = 0, alertHex = 0;
static struct { uint32_t hex, at; } alerted[24];
static const uint32_t ALERT_MS = 6000;

static bool alertedRecently(uint32_t hex, uint8_t kind, uint32_t within) {
  for (auto &a : alerted)
    if (a.hex == (hex ^ kind) && a.at && millis() - a.at < within) return true;
  return false;
}
static void noteAlert(uint32_t hex, uint8_t kind) {
  int slot = 0;
  for (int i = 1; i < 24; i++) if (alerted[i].at < alerted[slot].at) slot = i;
  alerted[slot].hex = hex ^ kind;
  alerted[slot].at = millis() ? millis() : 1;
}

// A soft "whoosh": filtered noise swelling and fading (made once, 0.9 s)
static uint8_t *whoosh = nullptr;
static size_t   whooshBytes = 0;
static void makeWhoosh() {
  const int rate = 16000, n = rate * 9 / 10;
  whooshBytes = 44 + n * 2;
  whoosh = (uint8_t *)ps_malloc(whooshBytes);
  if (!whoosh) return;
  auto put32 = [](uint8_t *p, uint32_t x) { p[0] = x; p[1] = x >> 8; p[2] = x >> 16; p[3] = x >> 24; };
  memcpy(whoosh, "RIFF\0\0\0\0WAVEfmt ", 16);
  put32(whoosh + 4, whooshBytes - 8);
  put32(whoosh + 16, 16);
  whoosh[20] = 1; whoosh[21] = 0; whoosh[22] = 1; whoosh[23] = 0;     // PCM, mono
  put32(whoosh + 24, rate);
  put32(whoosh + 28, rate * 2);
  whoosh[32] = 2; whoosh[33] = 0; whoosh[34] = 16; whoosh[35] = 0;
  memcpy(whoosh + 36, "data", 4);
  put32(whoosh + 40, n * 2);
  int16_t *s = (int16_t *)(whoosh + 44);
  float lp = 0, lp2 = 0;
  uint32_t r = 12345;
  for (int i = 0; i < n; i++) {
    float t = (float)i / n;
    r = r * 1664525 + 1013904223;
    float noise = ((r >> 16) & 0xFFFF) / 32768.0f - 1;
    float k = 0.04f + 0.25f * sinf(t * M_PI);            // brighter in the middle: passing by
    lp += k * (noise - lp);
    lp2 += k * (lp - lp2);
    float env = t < 0.4f ? t / 0.4f : (1 - t) / 0.6f;
    s[i] = (int16_t)(lp2 * env * env * 26000);
  }
}
static void alertSound(uint8_t kind) {
  if (!volumeLevel) return;
  if (kind == UI_OVERHEAD && whoosh) JogDeck.speaker.playWav(whoosh, whooshBytes);
  else {
    JogDeck.speaker.tone(988, 110);
    JogDeck.speaker.tone(0, 40);
    JogDeck.speaker.tone(1319, 220);
  }
}
static bool rareOf(const Plane &p, char *tag, size_t n) {
  const TypeInfo *t = typeFind(p.type);
  if (p.flags & PF_EMERGENCY) { snprintf(tag, n, "EMERGENCY"); return true; }
  if (t && t->rare) { snprintf(tag, n, "RARE SPOT"); return true; }
  if (p.flags & PF_MILITARY) { snprintf(tag, n, "MILITARY"); return true; }
  if (rescueCallsign(p.cs)) { snprintf(tag, n, "RESCUE"); return true; }
  return false;
}
static void startAlert(uint8_t kind, const Plane &p) {
  if (mode != M_ALERT) backMode = mode;
  mode = M_ALERT;
  alertKind = kind;
  alertAt = millis();
  alertHex = p.hex;
  noteAlert(p.hex, kind);
  alertSound(kind);
  if (screenOff) { screenOff = false; JogDeck.brightness(bright); }
  Serial.printf("[alert] %s %s\n", kind == UI_OVERHEAD ? "overhead" : "rare", p.cs);
}
static void watchSky() {
  if (mode == M_ALERT) {
    if (millis() - alertAt > ALERT_MS) mode = M_NEAREST;
    return;
  }
  if (mode == M_SETUP || mode == M_PHONE || mode == M_MENU || !lastOk) return;
  for (int k = 0; k < seenCount; k++) {
    const Plane &p = sky->p[seen[k].i];
    if (overheadOn && seen[k].dist <= alertKm && p.alt < 20000 && !alertedRecently(p.hex, UI_OVERHEAD, 1800000UL)) {
      startAlert(UI_OVERHEAD, p);
      return;
    }
    char tag[16];
    if (rareOn && rareOf(p, tag, sizeof tag) && !alertedRecently(p.hex, UI_RARE, 12 * 3600000UL)) {
      startAlert(UI_RARE, p);
      return;
    }
  }
}

// The light on the back: magenta pulses for a plane overhead, amber for a rare one
static void lights(uint32_t ms) {
  static uint32_t lastAt = 0, lastRgb = 0xFFFFFFFF;
  uint8_t r = 0, g = 0, b = 0;
  if (lightOn && mode == M_ALERT) {
    float k = 0.5f - 0.5f * cosf((ms - alertAt) / 700.0f * 2 * PI);
    if (alertKind == UI_OVERHEAD) { r = 8 + 52 * k; g = 2 + 10 * k; b = 6 + 40 * k; }
    else { r = 8 + 52 * k; g = 4 + 32 * k; }
  }
  uint32_t rgb = (r << 16) | (g << 8) | b;
  if (rgb != lastRgb && ms - lastAt >= 20) { JogDeck.rgb(r, g, b); lastRgb = rgb; lastAt = ms; }
}

static void onWheel(JogEvent e) {
  lastInput = millis();
  if (screenOff) { screenOff = false; JogDeck.brightness(bright); return; }   // the first touch wakes it
  switch (mode) {
    case M_NEAREST:
      if (e == JOG_DOWN) mode = M_RADAR;
      else if (e == JOG_UP) { mode = M_STATS; statsPage = 3; }
      else if (e == JOG_CENTER && seenCount) openDetail(sky->p[seen[0].i]);
      break;
    case M_RADAR:
      if (e == JOG_DOWN) { mode = M_LIST; listSel = 0; listHex = seenCount ? sky->p[seen[0].i].hex : 0; }
      else if (e == JOG_UP) mode = M_NEAREST;
      else if (e == JOG_CENTER && seenCount) openDetail(sky->p[seen[0].i]);
      break;
    case M_LIST:
      if (e == JOG_DOWN) { if (listSel + 1 < seenCount) listSel++; else { mode = M_STATS; statsPage = 0; } }
      else if (e == JOG_UP) { if (listSel > 0) listSel--; else mode = M_RADAR; }
      else if (e == JOG_CENTER && listSel < seenCount) openDetail(sky->p[seen[listSel].i]);
      if (listSel < seenCount) listHex = sky->p[seen[listSel].i].hex;
      break;
    case M_STATS:
      if (e == JOG_DOWN) { if (statsPage < 3) statsPage++; else mode = M_NEAREST; }
      else if (e == JOG_UP) {
        if (statsPage > 0) statsPage--;
        else {
          mode = M_LIST;
          listSel = seenCount ? seenCount - 1 : 0;
          listHex = seenCount ? sky->p[seen[listSel].i].hex : 0;
        }
      } else if (e == JOG_CENTER) mode = M_NEAREST;
      break;
    case M_DETAIL:
      if (e == JOG_DOWN) detailPage = (detailPage + 1) % 4;
      else if (e == JOG_UP) detailPage = (detailPage + 3) % 4;
      else mode = backMode;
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
    case M_ALERT: {
      int k = findSeen(alertHex);
      if (e == JOG_CENTER && k >= 0) openDetail(sky->p[seen[k].i]);
      else mode = M_NEAREST;
      return;
    }
    case M_SETUP:
      break;
  }
  if (e == JOG_HOLD) { backMode = mode == M_SETUP ? M_NEAREST : mode; mode = M_MENU; menuSel = 0; }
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
  snprintf(qrText, sizeof qrText, "%s", text);
  qrSize = 0;
  if (!text[0]) return;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = copyQr;
  cfg.max_qrcode_version = 6;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  esp_qrcode_generate(&cfg, text);
}

static int dataAgeMin() { return lastOk ? (int)((millis() - lastOk) / 60000) : 0; }
static void badgeOf(UiView &w) {
  w.badge = BADGE_NONE;
  w.dim = false;
  bool stale = lastOk && millis() - lastOk > max(3 * gapMs(), 600000UL);
  if (!settings.online() || stale) {
    w.badge = BADGE_OFFLINE;
    w.dim = true;
    snprintf(w.badgeText, sizeof w.badgeText, "OFFLINE \xC2\xB7 %d MIN", dataAgeMin());
  } else if (netBusy() && netCurrentJob() == JOB_PLANES) {
    w.badge = BADGE_SYNC;
  }
}
static void numText(char *out, size_t n, float km) {      // "2.1", "12" in the chosen unit
  float d = km * UNIT_PER_KM[distUnit];
  if (d < 9.95f) snprintf(out, n, "%.1f", d);
  else snprintf(out, n, "%d", (int)lroundf(d));
}
static void altText(char *out, size_t n, int32_t ft) {
  if (altUnit) snprintf(out, n, "%ld", (long)lroundf(ft * 0.3048f));
  else snprintf(out, n, "%ld", (long)ft);
}
static void listAlt(char *out, size_t n, int32_t ft) {
  if (!altUnit && ft >= 18000) snprintf(out, n, "FL%03ld", (long)((ft + 50) / 100));
  else altText(out, n, ft);
}
static int8_t climbOf(const Plane &p) { return p.vrate > 300 ? 1 : p.vrate < -300 ? -1 : 0; }
static bool lowFlyer(const Plane &p, uint8_t cls) { return cls == CL_HELI || cls == CL_LIGHT || p.alt < 3000; }

// One plane into the view: nearest, alerts, details
static void planeInto(UiView &w, const Plane &p, const Seen *s) {
  uint8_t cls = s ? s->cls : typeClass(p.type, p.cat, p.cs);
  w.cls = cls;
  w.track = p.track;
  w.climb = climbOf(p);
  w.low = lowFlyer(p, cls);
  snprintf(w.callsign, sizeof w.callsign, "%s", p.cs[0] ? p.cs : p.reg[0] ? p.reg : "NO CALLSIGN");
  altText(w.alt, sizeof w.alt, p.alt);
  if (s) {
    numText(w.distNum, sizeof w.distNum, s->dist);
    snprintf(w.dir, sizeof w.dir, "%s", s->dist < 0.5f ? "" : compass(s->bearing));
  } else {
    strcpy(w.distNum, "--");
    w.dir[0] = 0;
  }
  snprintf(w.distUnit, sizeof w.distUnit, "%s", UNIT_NAME[distUnit]);
  const Route *r = routeOf(p.cs);
  const char *ty = shortOf(p, cls);
  w.routeKnown = r && r->known;
  if (w.routeKnown) snprintf(w.route, sizeof w.route, "%s \xE2\x80\x94 %s", r->from, r->to);
  else if (w.low && !flightNumber(p.cs)) strcpy(w.route, "LOCAL FLIGHT");
  else if (!r && flightNumber(p.cs)) strcpy(w.route, "FINDING ROUTE");
  else strcpy(w.route, "ROUTE UNKNOWN");
  char who[28];
  if (r && r->known && r->airline[0]) snprintf(who, sizeof who, "%s", r->airline);
  else if (rescueCallsign(p.cs)) strcpy(who, "RESCUE");
  else if (p.flags & PF_MILITARY) strcpy(who, "MILITARY");
  else snprintf(who, sizeof who, "%s", p.reg[0] ? p.reg : "");
  if (who[0]) snprintf(w.line3, sizeof w.line3, "%s \xC2\xB7 %s", who, ty);
  else snprintf(w.line3, sizeof w.line3, "%s", ty);
  upper(w.line3);
  snprintf(w.airline, sizeof w.airline, "%s", who);
  upper(w.airline);
  upper(w.route);
}

static void planeRow(UiPlane &u, const Plane &p, const Seen &s) {
  u.cls = s.cls;
  u.track = p.track;
  float k = UNIT_PER_KM[distUnit];
  u.east = s.east * k;
  u.north = s.north * k;
  snprintf(u.callsign, sizeof u.callsign, "%s", p.cs[0] ? p.cs : p.reg[0] ? p.reg : "?");
  snprintf(u.type, sizeof u.type, "%s", shortOf(p, s.cls));
  listAlt(u.alt, sizeof u.alt, p.alt);
  numText(u.dist, sizeof u.dist, s.dist);
}

static void skyView(UiView &w) {            // nothing to show yet, or nothing in range
  char r[24];
  snprintf(r, sizeof r, "RANGE %d %s", (int)lroundf(radiusKm * UNIT_PER_KM[distUnit]), UNIT_NAME[distUnit]);
  snprintf(w.line, sizeof w.line, "%s", r);
  if (!settings.online()) {
    w.screen = UI_WAIT;
    strcpy(w.title, "NO WI-FI");
    snprintf(w.sub, sizeof w.sub, "JOINING %s", settings.wifiName());
    upper(w.sub);
    w.corner[0] = 0;
  } else if (placeWanted[0] || !lastOk) {
    w.screen = UI_WAIT;
    strcpy(w.title, placeWanted[0] ? "FINDING YOUR PLACE" : "SCANNING THE SKY");
    snprintf(w.sub, sizeof w.sub, "%s", lastError[0] ? lastError : placeWanted[0] ? "OPEN-METEO" : "ADSB.LOL");
    w.corner[0] = 0;
  } else {
    w.screen = UI_EMPTY;
    snprintf(w.sub, sizeof w.sub, "%s", showFilter ? "NO AIRLINERS NEARBY" : "NO PLANES NEARBY");
    if (netBusy()) strcpy(w.corner, "CHECKING");
    else {
      int32_t s = (int32_t)(nextAsk - millis()) / 1000;
      if ((int32_t)(blockedUntil - millis()) > 0) s = (int32_t)(blockedUntil - millis()) / 1000;
      if (s < 0) s = 0;
      snprintf(w.corner, sizeof w.corner, "NEXT CHECK %ld:%02ld", (long)(s / 60), (long)(s % 60));
    }
  }
}

static void nearestView(UiView &w) {
  if (!seenCount) { skyView(w); return; }
  w.screen = UI_NEAREST;
  const Plane &p = sky->p[seen[0].i];
  planeInto(w, p, &seen[0]);
  wantRoute(0, p.cs);
  badgeOf(w);
}

static void radarView(UiView &w) {
  w.screen = UI_RADAR;
  w.planeCount = 0;
  for (int k = 0; k < seenCount && w.planeCount < 24; k++) planeRow(w.planes[w.planeCount++], sky->p[seen[k].i], seen[k]);
  w.nearestIdx = seenCount ? 0 : -1;
  w.facing = facing * 45.0f;
  w.range = radiusKm * UNIT_PER_KM[distUnit];
  snprintf(w.rangeText, sizeof w.rangeText, "%d", (int)lroundf(w.range));
  snprintf(w.distUnit, sizeof w.distUnit, "%s", UNIT_NAME[distUnit]);
  snprintf(w.traffic, sizeof w.traffic, "%d TFC", seenCount);
  if (seenCount) {
    const Plane &p = sky->p[seen[0].i];
    snprintf(w.callsign, sizeof w.callsign, "%s", w.planes[0].callsign);
    numText(w.distNum, sizeof w.distNum, seen[0].dist);
    wantRoute(0, p.cs);
  }
}

static void listView(UiView &w) {
  if (!seenCount) { skyView(w); return; }
  w.screen = UI_LIST;
  int k = findSeen(listHex);                 // keep the same plane chosen as the order changes
  if (k >= 0) listSel = k;
  if (listSel >= seenCount) listSel = seenCount - 1;
  w.sel = listSel;
  w.count = seenCount;
  w.first = listSel < seenCount - 3 ? listSel : max(0, seenCount - 3);
  w.rowCount = 0;
  for (int i = w.first; i < seenCount && w.rowCount < 3; i++) planeRow(w.rows[w.rowCount++], sky->p[seen[i].i], seen[i]);
  snprintf(w.distUnit, sizeof w.distUnit, "%s", UNIT_NAME[distUnit]);
}

static void groupDigits(char *out, size_t n, long v) {   // 11750 -> "11,750"
  if (v >= 1000) snprintf(out, n, "%ld,%03ld", v / 1000, v % 1000);
  else snprintf(out, n, "%ld", v);
}

static void detailView(UiView &w) {
  int k = findSeen(detailHex);
  if (k >= 0) detailCopy = sky->p[seen[k].i];
  const Plane &p = detailCopy;
  Seen s;
  if (k >= 0) s = seen[k];
  w.screen = UI_DETAIL;
  w.page = detailPage;
  planeInto(w, p, k >= 0 ? &s : nullptr);
  wantRoute(0, p.cs);
  // 1 · flight
  const Route *r = routeOf(p.cs);
  w.from[0] = w.to[0] = 0;
  w.progress = -1;
  if (r && r->known) {
    snprintf(w.from, sizeof w.from, "%s", r->from);
    snprintf(w.to, sizeof w.to, "%s", r->to);
    snprintf(w.fromCity, sizeof w.fromCity, "%s", r->fromCity);
    snprintf(w.toCity, sizeof w.toCity, "%s", r->toCity);
    upper(w.fromCity);
    upper(w.toCity);
    if (r->fromLat || r->toLat) {
      float a = greatKm(r->fromLat, r->fromLon, p.lat, p.lon), b = greatKm(p.lat, p.lon, r->toLat, r->toLon);
      if (a + b > 1) w.progress = a / (a + b);
    }
  }
  if (p.flags & PF_EMERGENCY) strcpy(w.status, "EMERGENCY");
  else if (w.climb > 0) strcpy(w.status, "CLIMBING");
  else if (w.climb < 0) strcpy(w.status, "DESCENDING");
  else strcpy(w.status, p.alt > 15000 ? "CRUISING" : "LEVEL");
  // 2 · flight data
  snprintf(w.altLabel, sizeof w.altLabel, "ALTITUDE \xC2\xB7 %s", altUnit ? "M" : "FT");
  snprintf(w.speed, sizeof w.speed, "%d", (int)lroundf(p.gs));
  snprintf(w.hdg, sizeof w.hdg, p.hasTrack ? "%03d\xC2\xB0" : "---", (int)lroundf(p.track) % 360);
  if (altUnit) snprintf(w.vs, sizeof w.vs, "%+.1f M/S", p.vrate * 0.3048f / 60);
  else snprintf(w.vs, sizeof w.vs, "%+d FPM", (int)p.vrate);
  snprintf(w.sqk, sizeof w.sqk, "%s", p.sqk);
  // 3 · the type
  const TypeInfo *t = typeFind(p.type);
  w.seats[0] = 0;
  if (t) {
    snprintf(w.typeName, sizeof w.typeName, "%s", t->name);
    if (t->seats) snprintf(w.seats, sizeof w.seats, "%d", t->seats);
    else strcpy(w.seats, "--");
    groupDigits(w.rangeKm, sizeof w.rangeKm, lroundf(t->rangeKm * UNIT_PER_KM[distUnit]));
    snprintf(w.rangeUnit, sizeof w.rangeUnit, "%s", UNIT_NAME[distUnit]);
    snprintf(w.year, sizeof w.year, "%d", t->first);
    snprintf(w.fun, sizeof w.fun, "%s", t->fun);
  } else {
    if (p.type[0]) snprintf(w.typeName, sizeof w.typeName, "TYPE %s", p.type);
    else strcpy(w.typeName, "UNKNOWN TYPE");
    snprintf(w.line, sizeof w.line, "A %s AIRCRAFT", uiClassName(w.cls));
    static const char *about[CL_COUNT] = {"A single-aisle airliner", "A twin-aisle airliner", "One of the giants",
                                          "A propeller airliner", "A business jet", "A light aircraft",
                                          "A helicopter", "A cargo plane"};
    snprintf(w.fun, sizeof w.fun, "%s", about[w.cls]);
  }
  // 4 · registration and a code for its photos
  snprintf(w.reg, sizeof w.reg, "%s", p.reg);
  w.qr = nullptr;
  w.qrSize = 0;
  if (p.reg[0] && detailPage == 3) {
    char url[80];
    snprintf(url, sizeof url, "https://www.planespotters.net/search?q=%s", p.reg);
    makeQr(url);
    if (qrSize) { w.qr = qrBits; w.qrSize = qrSize; }
  }
}

static void statsView(UiView &w) {
  w.screen = UI_STATS;
  w.page = statsPage;
  Today &d = *today;
  w.total = d.total;
  // the five most seen types
  w.topN = 0;
  bool used[TYPES_KEPT] = {false};
  for (int r = 0; r < 5; r++) {
    int best = -1;
    for (int i = 0; i < d.nTypes; i++)
      if (!used[i] && (best < 0 || d.types[i].n > d.types[best].n)) best = i;
    if (best < 0) break;
    used[best] = true;
    snprintf(w.topName[r], sizeof w.topName[r], "%s", d.types[best].name);
    w.topCount[r] = d.types[best].n;
    w.topN++;
  }
  for (int c = 0; c < CL_COUNT; c++) w.classCount[c] = d.cls[c];
  for (int i = 0; i < 3; i++) w.recVal[i][0] = 0;
  if (d.hiAlt >= 0) {
    altText(w.recVal[0], sizeof w.recVal[0], d.hiAlt);
    strcpy(w.recUnit[0], altUnit ? "M" : "FT");
    snprintf(w.recSub[0], sizeof w.recSub[0], "%s", d.hiSub);
  }
  if (d.fast >= 0) {
    snprintf(w.recVal[1], sizeof w.recVal[1], "%d", (int)lroundf(d.fast));
    strcpy(w.recUnit[1], "KT");
    snprintf(w.recSub[1], sizeof w.recSub[1], "%s", d.fastSub);
  }
  if (d.close >= 0) {
    numText(w.recVal[2], sizeof w.recVal[2], d.close);
    snprintf(w.recUnit[2], sizeof w.recUnit[2], "%s", UNIT_NAME[distUnit]);
    snprintf(w.recSub[2], sizeof w.recSub[2], "%s", d.closeSub);
  }
  w.busiest = -1;
  int top = 0;
  for (int h = 0; h < 24; h++) {
    w.hist[h] = d.hist[h];
    if (d.hist[h] > top) { top = d.hist[h]; w.busiest = h; }
  }
}

static void alertView(UiView &w) {
  int k = findSeen(alertHex);
  if (k < 0) { mode = M_NEAREST; nearestView(w); return; }
  const Plane &p = sky->p[seen[k].i];
  planeInto(w, p, &seen[k]);
  w.alertAt = alertAt;
  if (alertKind == UI_OVERHEAD) {
    w.screen = UI_OVERHEAD;
    snprintf(w.line3, sizeof w.line3, "%s \xC2\xB7 %s", w.callsign, shortOf(p, seen[k].cls));
    char a[10];
    altText(a, sizeof a, p.alt);
    snprintf(w.alt, sizeof w.alt, "%s %s", a, altUnit ? "M" : "FT");
  } else {
    w.screen = UI_RARE;
    rareOf(p, w.title, sizeof w.title);
    const TypeInfo *t = typeFind(p.type);
    snprintf(w.typeName, sizeof w.typeName, "%s", t ? t->name : p.type[0] ? p.type : uiClassName(w.cls));
    snprintf(w.fun, sizeof w.fun, "%s", t ? t->fun : rescueCallsign(p.cs) ? "On a rescue flight" : "");
  }
}

static void menuView(UiView &w) {
  w.screen = UI_MENU;
  strcpy(menuValueText[I_PHONE], "QR");
  strcpy(menuValueText[I_SHOW], showFilter ? "AIRLINERS" : "ALL");
  strcpy(menuValueText[I_SOUND], volumeLevel ? "ON" : "OFF");
  if (JogDeckApps.updateAvailable()) snprintf(menuValueText[I_APPS], 16, "NEW %s", JogDeckApps.latest());
  else strcpy(menuValueText[I_APPS], "OPEN");
  strcpy(menuValueText[I_ABOUT], APP_VERSION);
  for (int i = 0; i < I_COUNT; i++) menuValues[i] = menuValueText[i];
  w.items = menuItems;
  w.values = menuValues;
  w.itemCount = I_COUNT;
  w.sel = menuSel;
}

// The first use (no location yet), the setup network, PHONE SETUP: the code to scan
static void codeView(UiView &w, bool phone) {
  w.screen = UI_SETUP;
  w.qr = nullptr;
  w.qrSize = 0;
  if (settings.setupOpen() && !settings.online()) {
    strcpy(w.title, phone ? "PHONE SETUP" : "SET YOUR SKY");
    strcpy(w.sub, "Scan to join, then set Wi-Fi & place");
    snprintf(w.line, sizeof w.line, "WI-FI \xC2\xB7 %s", settings.apName());
  } else {
    strcpy(w.title, phone ? "PHONE SETUP" : "SET YOUR SKY");
    strcpy(w.sub, phone ? "Scan to change place, range, alerts" : "Scan to set location & range");
    String a = settings.address();
    if (a.startsWith("http://")) a = a.substring(7);
    snprintf(w.line, sizeof w.line, "%s \xC2\xB7 JOGDECK.LOCAL", a.c_str());
  }
  upper(w.line);
}

static void buildView() {
  updateSeen();
  if (!haveHome && !placeWanted[0] && mode != M_MENU && mode != M_PHONE && mode != M_ABOUT) mode = M_SETUP;
  if (mode == M_SETUP && (haveHome || placeWanted[0]) && !(settings.setupOpen() && !settings.online())) mode = M_NEAREST;
  switch (mode) {
    case M_SETUP: codeView(v, false); break;
    case M_PHONE: codeView(v, true); break;
    case M_NEAREST: nearestView(v); break;
    case M_RADAR: radarView(v); break;
    case M_LIST: listView(v); break;
    case M_STATS: statsView(v); break;
    case M_DETAIL: detailView(v); break;
    case M_MENU: menuView(v); break;
    case M_ABOUT:
      v.screen = UI_ABOUT;
      strcpy(v.title, "SKYSPOTTER " APP_VERSION);
      strcpy(v.sub, "Planes: adsb.lol, ODbL \xC2\xB7 Routes: adsbdb.com");
      strcpy(v.line, "Places: Open-Meteo \xC2\xB7 Press: back");
      break;
    case M_ALERT: alertView(v); break;
  }
}

// ── Serial debug: the wheel, screenshots, test alerts ───────────────────────
//   u d c h       up, down, press, hold
//   i             memory, Wi-Fi, the budget, the planes (never the location)
//   f             ask adsb.lol now
//   o / r         a test alert with the nearest plane: overhead / rare
//   shot + Enter  the frame buffer, raw RGB565
static String cmd;
static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}
static void info() {
  Serial.printf("heap %u, psram %u, wifi %s, clock %s, mode %d, home %s\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getFreePsram(), settings.online() ? "on" : "off", clockSet() ? "set" : "not set", mode,
                haveHome ? "set" : placeWanted[0] ? "looking up" : "none");
  Serial.printf("adsb.lol: %ld left, window resets in %lds, next ask in %lds, last ok %lds ago, error '%s'\n", limitLeft,
                limitLeft < 0 ? -1L : (long)((int32_t)(limitResetAt - millis()) / 1000),
                (long)((int32_t)(nextAsk - millis()) / 1000), lastOk ? (long)((millis() - lastOk) / 1000) : -1L, lastError);
  Serial.printf("today %ld: %d planes, %d types\n", today ? (long)today->day : 0L, today ? today->total : 0,
                today ? today->nTypes : 0);
  for (int k = 0; k < seenCount; k++) {
    const Plane &p = sky->p[seen[k].i];
    Serial.printf("  %-8s %-8s %-4s %6ld ft %5.1f km %3s %s\n", p.cs, p.reg, p.type, (long)p.alt, seen[k].dist,
                  compass(seen[k].bearing), uiClassName(seen[k].cls));
  }
}
static JogEvent fromSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchifor", c)) {
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'i': info(); break;
        case 'f': wantNow = true; break;
        case 'o': if (seenCount) startAlert(UI_OVERHEAD, sky->p[seen[0].i]); break;
        case 'r': if (seenCount) startAlert(UI_RARE, sky->p[seen[0].i]); break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      cmd = "";
    } else if (cmd.length() < 24) {
      cmd += c;
    }
  }
  return JOG_NONE;
}

// ── Setup and loop ──────────────────────────────────────────────────────────
static char zoneOptions[2600];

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
  settings.text("where", "Your location", "",
                "A city (Sydney) or latitude, longitude (-33.95, 151.18). It is rounded to about 1 km before it is "
                "sent to adsb.lol, and kept only on this JogDeck.");
  settings.number("radius", "Range (km)", 25, 10, 50, "How far around you to look for planes.");
  settings.choice("dunit", "Distances in", "Kilometres|Nautical miles|Miles", 0);
  settings.choice("aunit", "Altitudes in", "Feet|Metres", 0);
  settings.choice("tz", "Time zone", zoneOptions, 0, "For today's numbers: a new day starts at midnight here.");
  settings.choice("face", "Top of the radar faces", "North|North-east|East|South-east|South|South-west|West|North-west",
                  0, "The radar shows the half of the sky in front: turn it to where your window looks.");
  settings.choice("show", "Show", "All aircraft|Airliners only", 0);
  settings.group("Alerts");
  settings.toggle("over", "A plane overhead", true, "Below 20,000 ft and within the distance below.");
  settings.number("overkm", "Overhead within (km)", 3, 1, 10);
  settings.toggle("rare", "Rare types, military, rescue and emergencies", true);
  settings.choice("sound", "Sound", "Off|Low|Mid|High", 2);
  settings.toggle("light", "Light on the back at alerts", true);
  settings.group("Screen and data");
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.number("dim", "Screen off after (minutes untouched, 0 = never)", 0, 0, 240,
                  "Alerts and the wheel switch it on again.");
  settings.secret("key", "adsb.lol API key (optional)",
                  "Without a key adsb.lol answers 500 requests a day; a free key (adsb.lol/mmb) gives more, so "
                  "SkySpotter updates more often. Plane data: adsb.lol, ODbL 1.0. Routes: adsbdb.com.");
  settings.load();
  prefs.begin("skyspotter", false);
  sky = (PlaneList *)ps_malloc(sizeof(PlaneList));
  new (sky) PlaneList();
  today = (Today *)ps_malloc(sizeof(Today));
  new (today) Today();
  todayLoad();
  makeWhoosh();
  applySettings();
  netBegin();

  buildView();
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
      wantNow = true;
    }
  }
  if (settings.changed()) {
    int oldRadius = radiusKm;
    char oldWhere[64];
    snprintf(oldWhere, sizeof oldWhere, "%s", whereText);
    applySettings();
    if (oldRadius != radiusKm || strcmp(oldWhere, whereText)) wantNow = true;
  }

  takeAnswer();
  schedule();

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);
  watchSky();

  // left alone for 2 minutes: back to the nearest plane
  if ((int32_t)(millis() - lastInput) > 120000 && mode != M_NEAREST && mode != M_SETUP && mode != M_ALERT &&
      mode != M_RADAR) {
    mode = M_NEAREST;
  }
  // the screen saver
  if (dimAfter && !screenOff && mode != M_ALERT && (int32_t)(millis() - lastInput) > dimAfter * 60000L) {
    screenOff = true;
    JogDeck.brightness(0);
  }
  lights(ms);
  // today's numbers to flash every 15 minutes (and at midnight)
  if (todayDirty && millis() - todaySavedAt > 900000UL) todaySave();

  // draw about 30 times a second; send it only when the picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  if (ms - lastFrame >= 33 && !screenOff) {
    lastFrame = ms;
    uint16_t *fb = JogDeck.display.framebuffer();
    buildView();
    uiDraw(fb, v, ms);
    if (v.screen == UI_SETUP) settings.drawQr(0, 0, 76, LB_RGB(0x08, 0x10, 0x24), LB_WHITE);
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)fb;
    for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    if (h != lastHash || flushNext) { lastHash = h; flushNext = false; JogDeck.display.flush(); }
  }
  delay(1);
}
