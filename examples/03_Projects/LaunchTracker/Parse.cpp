// Parse.cpp - Launch Library 2 (The Space Devs) answers -> the program's structs.
#include "Parse.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

#include <ArduinoJson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Ui.h"

// ── Text ────────────────────────────────────────────────────────────────────
// ASCII only (the fonts have nothing else): accents dropped, curly quotes
// straightened, everything else left out. Upper case if `up`.
static void ascii(const char *in, char *out, size_t n, bool up) {
  static const char *plain = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  size_t o = 0;
  if (!in) in = "";
  for (const uint8_t *s = (const uint8_t *)in; *s && o + 1 < n;) {
    uint32_t cp = *s++;
    if (cp >= 0xC0) {
      int more = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : 1;
      cp &= 0x3F >> more;
      while (more-- && (*s & 0xC0) == 0x80) cp = (cp << 6) | (*s++ & 0x3F);
    } else if (cp >= 0x80) {
      continue;
    }
    char c;
    if (cp == '\r') continue;
    if (cp == '\t') c = ' ';
    else if (cp < 0x80) c = (char)cp;
    else if (cp >= 0xC0 && cp <= 0xFF) c = plain[cp - 0xC0];
    else if (cp == 0x2018 || cp == 0x2019) c = '\'';
    else if (cp == 0x201C || cp == 0x201D) c = '"';
    else if (cp == 0x2013 || cp == 0x2014) c = '-';
    else continue;
    if (up && c >= 'a' && c <= 'z') c -= 32;
    out[o++] = c;
  }
  out[o] = 0;
}
static void squeeze(char *s) {    // one space between words, none at the ends
  char *w = s;
  bool sp = true;
  for (char *r = s; *r; r++) {
    if (*r == ' ') { if (!sp) *w++ = ' '; sp = true; }
    else { *w++ = *r; sp = false; }
  }
  if (w > s && w[-1] == ' ') w--;
  *w = 0;
}
static const char *findI(const char *hay, const char *needle) {   // case-insensitive strstr
  size_t n = strlen(needle);
  for (; *hay; hay++) {
    size_t i = 0;
    while (i < n && hay[i] && tolower((uint8_t)hay[i]) == tolower((uint8_t)needle[i])) i++;
    if (i == n) return hay;
  }
  return nullptr;
}

uint8_t rocketOf(const char *name) {
  if (!name) return ROCKET_OTHER;
  if (findI(name, "Starship")) return ROCKET_SS;
  if (findI(name, "Falcon Heavy")) return ROCKET_FH;
  if (findI(name, "Falcon 9")) return ROCKET_F9;
  return ROCKET_OTHER;
}

// "Starlink Group 15-21" -> "STARLINK 15-21"; "Starlink Group 31-3 (Starship
// Flight 16)" on Starship -> "FLIGHT 16"; "Globalstar 2-R Mission 2 (x 9)" ->
// "GLOBALSTAR 2-R MISSION 2"; "Amazon Leo (LF-04)" -> "AMAZON LEO LF-04"
void cleanMission(const char *in, uint8_t rocket, char *out, size_t n) {
  char a[96];
  ascii(in, a, sizeof a, false);
  if (rocket == ROCKET_SS) {
    const char *f = findI(a, "Flight ");
    if (f && isdigit((uint8_t)f[7])) {
      snprintf(out, n, "FLIGHT %d", atoi(f + 7));
      return;
    }
  }
  char b[96];
  size_t o = 0;
  for (const char *p = a; *p && o + 1 < sizeof b;) {
    if (*p == '(') {                         // short notes stay, long ones go
      const char *e = strchr(p, ')');
      size_t len = e ? (size_t)(e - p - 1) : strlen(p + 1);
      bool count = p[1] == 'x' && p[2] == ' ';
      if (len <= 8 && !count) {
        b[o++] = ' ';
        for (size_t i = 0; i < len && o + 1 < sizeof b; i++) b[o++] = p[1 + i];
      }
      p = e ? e + 1 : p + strlen(p);
      continue;
    }
    if (!strncmp(p, "Group ", 6) && o && b[o - 1] == ' ') { p += 6; continue; }
    b[o++] = *p++;
  }
  b[o] = 0;
  for (char *p = b; *p; p++) *p = (char)toupper((uint8_t)*p);
  squeeze(b);
  snprintf(out, n, "%s", b);
}

// "Space Launch Complex 40" -> "SLC-40", "Launch Complex 39A" -> "LC-39A"
static void padShort(const char *in, char *out, size_t n) {
  char a[64];
  ascii(in, a, sizeof a, true);
  const char *num = strrchr(a, ' ');
  num = num ? num + 1 : a;
  if (!strncmp(a, "SPACE LAUNCH COMPLEX", 20)) snprintf(out, n, "SLC-%s", num);
  else if (!strncmp(a, "LAUNCH COMPLEX", 14)) snprintf(out, n, "LC-%s", num);
  else if (!strncmp(a, "ORBITAL LAUNCH PAD", 18) || !strncmp(a, "ORBITAL LAUNCH MOUNT", 20)) snprintf(out, n, "PAD %s", num);
  else snprintf(out, n, "%s", a);
}
// "Cape Canaveral SFS, FL, USA" -> "CAPE CANAVERAL"
static void siteShort(const char *in, char *out, size_t n) {
  if (!in) in = "";
  if (findI(in, "Starbase")) snprintf(out, n, "STARBASE");
  else if (findI(in, "Vandenberg")) snprintf(out, n, "VANDENBERG");
  else if (findI(in, "Kennedy")) snprintf(out, n, "KENNEDY");
  else if (findI(in, "Cape Canaveral")) snprintf(out, n, "CAPE CANAVERAL");
  else {
    char a[64];
    ascii(in, a, sizeof a, true);
    char *c = strchr(a, ',');
    if (c) *c = 0;
    snprintf(out, n, "%s", a);
  }
}

void kindText(const char *type, const char *orbit, char *out, size_t n) {
  if (type[0] && orbit[0]) snprintf(out, n, "%s \xC2\xB7 %s", type, orbit);
  else snprintf(out, n, "%s", type[0] ? type : orbit);
}
void padText(const char *pad, const char *site, char *out, size_t n) {
  if (pad[0] && site[0]) snprintf(out, n, "%s \xC2\xB7 %s", pad, site);
  else snprintf(out, n, "%s", pad[0] ? pad : site);
}

static uint8_t statusOf(const char *abbrev) {
  if (!abbrev) return LS_UNKNOWN;
  if (!strcmp(abbrev, "Go")) return LS_GO;
  if (!strcmp(abbrev, "TBD")) return LS_TBD;
  if (!strcmp(abbrev, "TBC")) return LS_TBC;
  if (!strcmp(abbrev, "Hold")) return LS_HOLD;
  if (!strcmp(abbrev, "In Flight")) return LS_FLIGHT;
  if (!strcmp(abbrev, "Success")) return LS_SUCCESS;
  if (!strcmp(abbrev, "Failure")) return LS_FAILURE;
  if (!strcmp(abbrev, "Partial Failure")) return LS_PARTIAL;
  return LS_UNKNOWN;
}

// net_precision: name "Second", "Minute", "Hour", "Day", "Month", "Quarter 4", "Half 1", "Year" ...
static void precisionOf(const char *name, const char *abbrev, uint8_t &prec, uint8_t &q) {
  q = 0;
  if (!name || !*name || !strncmp(name, "Sec", 3) || !strncmp(name, "Min", 3)) { prec = PREC_EXACT; return; }
  if (!strncmp(name, "Hou", 3)) { prec = PREC_HOUR; return; }
  if (!strncmp(name, "Day", 3)) { prec = PREC_DAY; return; }
  if (!strncmp(name, "Mon", 3)) { prec = PREC_MONTH; return; }
  const char *d = abbrev ? abbrev : name;
  while (*d && !isdigit((uint8_t)*d)) d++;
  q = (uint8_t)atoi(d);
  if (!strncmp(name, "Qua", 3)) { prec = PREC_QUARTER; return; }
  if (!strncmp(name, "Hal", 3)) { prec = PREC_HALF; return; }
  prec = PREC_YEAR;
}

// ── Time ────────────────────────────────────────────────────────────────────
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {   // Howard Hinnant's algorithm
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
uint32_t parseIso(const char *s) {
  if (!s) return 0;
  int Y, M, D, h = 0, m = 0, sec = 0;
  if (sscanf(s, "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3) return 0;
  int64_t t = daysFromCivil(Y, M, D) * 86400 + h * 3600 + m * 60 + sec;
  return t > 0 ? (uint32_t)t : 0;
}

// ── Answers ─────────────────────────────────────────────────────────────────
template <typename T>
static bool load(JsonDocument &doc, const char *json, size_t len, const T &filter) {
  DeserializationError e = deserializeJson(doc, json, len, DeserializationOption::Filter(filter),
                                           DeserializationOption::NestingLimit(16));
  return !e;
}

bool parseLaunches(const char *json, size_t len, LaunchList &out, int filter, bool listMode) {
  JsonDocument f;
  f["count"] = true;
  JsonObject r = f["results"].add<JsonObject>();
  r["id"] = true;
  r["name"] = true;
  r["status"]["abbrev"] = true;
  r["net"] = true;
  r["net_precision"]["name"] = true;
  r["net_precision"]["abbrev"] = true;
  r["rocket"]["configuration"]["name"] = true;
  r["mission"]["name"] = true;
  r["mission"]["type"] = true;
  r["mission"]["orbit"]["name"] = true;
  r["pad"]["name"] = true;
  r["pad"]["location"]["name"] = true;
  r["webcast_live"] = true;
  r["agency_launch_attempt_count"] = true;
  JsonDocument doc;
  if (!load(doc, json, len, f)) return false;
  if (!doc["results"].is<JsonArray>()) return false;
  out.n = 0;
  out.total = doc["count"] | 0;
  out.allTime = 0;
  for (JsonObject o : doc["results"].as<JsonArray>()) {
    const char *name = o["name"] | "";
    const char *conf = o["rocket"]["configuration"]["name"] | (const char *)nullptr;
    uint8_t rk = rocketOf(conf ? conf : name);          // list mode: "Falcon 9 Block 5 | USSF-321"
    int c = o["agency_launch_attempt_count"] | 0;       // this launch is SpaceX's c-th
    if (!out.allTime && c > 0 && !listMode) out.allTime = c - 1;
    if (filter == 2 && rk == ROCKET_SS) continue;
    if (filter == 1 && rk != ROCKET_SS) continue;
    if (out.n >= MAX_LAUNCHES) continue;
    Launch &l = out.l[out.n];
    l = Launch();
    snprintf(l.id, sizeof l.id, "%s", (const char *)(o["id"] | ""));
    l.rocket = rk;
    const char *mn = o["mission"]["name"] | (const char *)nullptr;
    if (!mn) { const char *bar = strstr(name, " | "); mn = bar ? bar + 3 : name; }
    cleanMission(mn, rk, l.mission, sizeof l.mission);
    if (rk == ROCKET_SS && strncmp(l.mission, "FLIGHT", 6)) {   // a Starship flight not named "Flight N"
      const char *f2 = findI(name, "Flight ");
      if (f2 && isdigit((uint8_t)f2[7])) snprintf(l.mission, sizeof l.mission, "FLIGHT %d", atoi(f2 + 7));
    }
    l.status = statusOf(o["status"]["abbrev"] | (const char *)nullptr);
    l.net = parseIso(o["net"] | (const char *)nullptr);
    precisionOf(o["net_precision"]["name"] | (const char *)nullptr, o["net_precision"]["abbrev"] | (const char *)nullptr,
                l.prec, l.quarter);
    siteShort(o["pad"]["location"]["name"] | (const char *)nullptr, l.site, sizeof l.site);
    padShort(o["pad"]["name"] | "", l.pad, sizeof l.pad);
    char t[48];
    ascii(o["mission"]["type"] | "", t, sizeof t, true);
    char *slash = strchr(t, '/');
    if (slash) *slash = 0;
    snprintf(l.type, sizeof l.type, "%s", t);
    ascii(o["mission"]["orbit"]["name"] | "", l.orbit, sizeof l.orbit, true);
    l.webcast = o["webcast_live"] | false;
    if (l.net) out.n++;
  }
  return true;
}

// The start of a description: whole sentences, at most about n characters
static void firstSentences(const char *in, char *out, size_t n) {
  char a[1200];
  ascii(in, a, sizeof a, false);
  for (char *p = a; *p; p++) if (*p == '\n') *p = ' ';
  squeeze(a);
  size_t len = strlen(a);
  if (len < n) { snprintf(out, n, "%s", a); return; }
  size_t cut = 0;
  for (size_t i = 0; i + 1 < n && a[i]; i++)
    if (a[i] == '.' && (a[i + 1] == ' ' || a[i + 1] == 0)) cut = i + 1;
  if (!cut) {
    cut = n - 4;
    while (cut > 0 && a[cut] != ' ') cut--;
    snprintf(out, n, "%.*s...", (int)cut, a);
    return;
  }
  snprintf(out, n, "%.*s", (int)cut, a);
}

bool parseDetail(const char *json, size_t len, Detail &out) {
  JsonDocument f;
  f["id"] = true;
  f["webcast_live"] = true;
  f["mission"]["description"] = true;
  f["mission"]["type"] = true;
  f["mission"]["orbit"]["name"] = true;
  f["pad"]["name"] = true;
  f["pad"]["location"]["name"] = true;
  JsonObject st = f["rocket"]["launcher_stage"].add<JsonObject>();
  st["launcher_flight_number"] = true;
  st["launcher"]["serial_number"] = true;
  st["landing"]["attempt"] = true;
  st["landing"]["success"] = true;
  st["landing"]["type"]["abbrev"] = true;
  st["landing"]["landing_location"]["abbrev"] = true;
  JsonObject sp = f["rocket"]["spacecraft_stage"].add<JsonObject>();
  sp["spacecraft"]["serial_number"] = true;
  sp["spacecraft"]["name"] = true;
  f["rocket"]["configuration"]["name"] = true;
  JsonObject vid = f["vid_urls"].add<JsonObject>();
  vid["url"] = true;
  vid["priority"] = true;
  vid["live"] = true;
  JsonDocument doc;
  if (!load(doc, json, len, f)) return false;
  if (!doc["id"].is<const char *>()) return false;
  out = Detail();
  snprintf(out.id, sizeof out.id, "%s", (const char *)doc["id"]);
  uint8_t rk = rocketOf(doc["rocket"]["configuration"]["name"] | "");
  JsonVariant stage = doc["rocket"]["launcher_stage"][0];
  if (!stage.isNull()) {
    char serial[24];
    ascii(stage["launcher"]["serial_number"] | "", serial, sizeof serial, true);
    const char *sn = serial;
    char b[24];
    if (!strncmp(serial, "BOOSTER ", 8)) { snprintf(b, sizeof b, "B%s", serial + 8); sn = b; }
    int flight = stage["launcher_flight_number"] | 0;
    if (rk == ROCKET_SS) {
      char ship[24] = "";
      ascii(doc["rocket"]["spacecraft_stage"][0]["spacecraft"]["serial_number"] | "", ship, sizeof ship, true);
      if (ship[0]) snprintf(out.vehicle, sizeof out.vehicle, "%s \xC2\xB7 %s", sn, ship);
      else snprintf(out.vehicle, sizeof out.vehicle, "%s", sn);
    } else if (flight > 0 && sn[0]) {
      snprintf(out.vehicle, sizeof out.vehicle, "%s \xC2\xB7 FLIGHT %d", sn, flight);
    } else {
      snprintf(out.vehicle, sizeof out.vehicle, "%s", sn[0] ? sn : "BOOSTER TBD");
    }
    JsonVariant land = stage["landing"];
    const char *type = land["type"]["abbrev"] | "";
    bool attempt = land["attempt"] | false;
    const char *where = "";
    if (!attempt || land.isNull()) where = land.isNull() ? "" : "NO LANDING";
    else if (!strcmp(type, "ASDS")) where = "DRONE SHIP";
    else if (!strcmp(type, "RTLS")) where = rk == ROCKET_SS ? "TOWER CATCH" : "LANDING ZONE";
    else if (!strcmp(type, "Ocean")) where = "OCEAN";
    else where = "LANDING";
    if (land["success"].is<bool>() && attempt) {
      snprintf(out.landing, sizeof out.landing, "%s %s", land["success"].as<bool>() ? "LANDED:" : "LOST:", where);
    } else if (!strcmp(where, "DRONE SHIP") || !strcmp(where, "LANDING ZONE")) {
      snprintf(out.landing, sizeof out.landing, "%s LANDING", where);
    } else if (!strcmp(where, "NO LANDING")) {
      snprintf(out.landing, sizeof out.landing, "NOT RECOVERED");
    } else {
      snprintf(out.landing, sizeof out.landing, "%s", where);
    }
  } else {
    snprintf(out.vehicle, sizeof out.vehicle, "BOOSTER TBD");
  }
  firstSentences(doc["mission"]["description"] | "", out.about, sizeof out.about);
  char type[48], orbit[32], pad[16], site[24];
  ascii(doc["mission"]["type"] | "", type, sizeof type, true);
  char *slash = strchr(type, '/');
  if (slash) *slash = 0;
  ascii(doc["mission"]["orbit"]["name"] | "", orbit, sizeof orbit, true);
  kindText(type, orbit, out.kind, sizeof out.kind);
  padShort(doc["pad"]["name"] | "", pad, sizeof pad);
  siteShort(doc["pad"]["location"]["name"] | (const char *)nullptr, site, sizeof site);
  padText(pad, site, out.pad, sizeof out.pad);
  int best = 1 << 30;
  for (JsonObject v : doc["vid_urls"].as<JsonArray>()) {
    const char *u = v["url"] | "";
    int pr = v["priority"] | 100;
    if (!*u || strlen(u) >= sizeof out.url || pr >= best) continue;
    best = pr;
    snprintf(out.url, sizeof out.url, "%s", u);
    if (v["live"] | false) out.live = true;
  }
  if (doc["webcast_live"] | false) out.live = true;
  return true;
}

bool parseYear(const char *json, size_t len, YearStats &s) {
  JsonDocument f;
  f["count"] = true;
  JsonObject r = f["results"].add<JsonObject>();
  r["name"] = true;
  r["net"] = true;
  r["status"]["abbrev"] = true;
  JsonDocument doc;
  if (!load(doc, json, len, f)) return false;
  if (!doc["results"].is<JsonArray>()) return false;
  s.total = doc["count"] | 0;
  for (JsonObject o : doc["results"].as<JsonArray>()) {
    uint8_t rk = rocketOf(o["name"] | "");
    if (rk == ROCKET_F9) s.f9++;
    else if (rk == ROCKET_FH) s.fh++;
    else if (rk == ROCKET_SS) s.ss++;
    uint8_t st = statusOf(o["status"]["abbrev"] | (const char *)nullptr);
    if (st == LS_SUCCESS) s.success++;
    else if (st == LS_FAILURE) s.failure++;
    else if (st == LS_PARTIAL) s.partial++;
    const char *net = o["net"] | "";
    int m = strlen(net) >= 7 ? atoi(net + 5) : 0;
    if (m >= 1 && m <= 12) s.perMonth[m - 1]++;
    s.seen++;
  }
  return true;
}

bool parseCount(const char *json, size_t len, uint32_t &count) {
  JsonDocument f;
  f["count"] = true;
  JsonDocument doc;
  if (!load(doc, json, len, f)) return false;
  if (!doc["count"].is<int>()) return false;
  count = doc["count"];
  return true;
}

uint32_t parseThrottle(const char *json, size_t len) {
  const char *p = json, *end = json + len;
  for (; p + 12 < end; p++)
    if (!strncmp(p, "available in", 12)) return (uint32_t)atol(p + 12);
  return 0;
}
