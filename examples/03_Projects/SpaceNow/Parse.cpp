// Parse.cpp - see Parse.h
#include "Parse.h"

#include <ArduinoJson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// Names too long for their field are cut on purpose.
#pragma GCC diagnostic ignored "-Wformat-truncation"

// ── Time ────────────────────────────────────────────────────────────────────
static int32_t daysFromCivil(int y, int m, int d) {   // days since 1970-01-01
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
uint32_t parseIso(const char *s) {
  if (!s) return 0;
  int y, mo, d, h = 0, mi = 0, se = 0;
  int n = sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se);
  if (n < 3 || y < 1970) return 0;
  return (uint32_t)daysFromCivil(y, mo, d) * 86400u + h * 3600 + mi * 60 + se;
}

static void copyUpper(char *out, size_t n, const char *s) {
  size_t i = 0;
  for (; s && *s && i + 1 < n; s++) out[i++] = (char)toupper((uint8_t)*s);
  out[i] = 0;
}

// ── People ──────────────────────────────────────────────────────────────────
// "Jessica Watkins" -> "J. WATKINS"; Chinese names keep the family name first: "Zhu Yangzhu" -> "ZHU Y."
static void shortName(char *out, size_t n, const char *full, bool familyFirst) {
  char w[6][24];
  int k = 0;
  const char *p = full;
  while (*p && k < 6) {
    while (*p == ' ') p++;
    if (!*p) break;
    size_t i = 0;
    while (*p && *p != ' ') {
      if (i + 1 < sizeof w[0]) w[k][i++] = *p;
      p++;
    }
    w[k][i] = 0;
    k++;
  }
  if (!k) { out[0] = 0; return; }
  char a[24], b[24];
  if (k == 1) { copyUpper(out, n, w[0]); return; }
  if (familyFirst) {
    copyUpper(a, sizeof a, w[0]);
    snprintf(out, n, "%s %c.", a, toupper((uint8_t)w[1][0]));
  } else {
    copyUpper(b, sizeof b, w[k - 1]);
    snprintf(out, n, "%c. %s", toupper((uint8_t)w[0][0]), b);
  }
}

bool parseAstronauts(const char *s, size_t len, Crew &c) {
  JsonDocument filter;
  JsonObject f = filter["results"][0].to<JsonObject>();
  f["id"] = true;
  f["name"] = true;
  f["type"]["id"] = true;
  f["type"]["name"] = true;
  f["in_space"] = true;
  f["last_flight"] = true;
  f["agency"]["abbrev"] = true;
  f["nationality"][0]["alpha_3_code"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return false;
  JsonArray list = doc["results"];
  if (list.isNull()) return false;
  Crew out;
  for (JsonObject a : list) {
    if (out.n >= MAX_PEOPLE) break;
    const char *type = a["type"]["name"] | "";
    if ((a["type"]["id"] | 0) == 6 || strstr(type, "Non-Human")) continue;   // Starman, Laika ...
    if (!(a["in_space"] | false)) continue;
    Person &p = out.p[out.n++];
    p.id = a["id"] | 0;
    const char *nat = a["nationality"][0]["alpha_3_code"] | "";
    copyUpper(p.nat, sizeof p.nat, nat);
    shortName(p.name, sizeof p.name, a["name"] | "", !strcmp(p.nat, "CHN"));
    const char *ag = a["agency"]["abbrev"] | "";
    p.station = (!strcmp(ag, "CNSA") || !strcmp(ag, "CMSA")) ? ST_CSS : ST_ISS;
    p.since = parseIso(a["last_flight"] | "");
  }
  c = out;
  return true;
}

int parseExpeditions(const char *s, size_t len, Crew &c) {
  JsonDocument filter;
  JsonObject f = filter["results"][0].to<JsonObject>();
  f["spacestation"]["name"] = true;
  f["crew"][0]["astronaut"]["id"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return -1;
  JsonArray list = doc["results"];
  if (list.isNull()) return -1;
  int placed = 0;
  for (JsonObject e : list) {
    const char *st = e["spacestation"]["name"] | "";
    int station = strstr(st, "Tiangong") ? ST_CSS : strstr(st, "International") ? ST_ISS : -1;
    if (station < 0) continue;
    JsonArray members = e["crew"];
    for (JsonObject m : members) {
      int32_t id = m["astronaut"]["id"] | 0;
      for (int i = 0; i < c.n; i++)
        if (c.p[i].id == id) { c.p[i].station = (uint8_t)station; placed++; }
    }
  }
  return placed;
}

// ── Space weather ───────────────────────────────────────────────────────────
bool parseKp3(const char *s, size_t len, KpHistory &k) {
  JsonDocument filter;
  filter[0]["time_tag"] = true;
  filter[0]["Kp"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return false;
  JsonArray a = doc.as<JsonArray>();
  if (a.isNull() || !a.size()) return false;
  int total = a.size(), from = total > KP_N ? total - KP_N : 0, i = 0;
  uint8_t n = 0;
  for (JsonObject o : a) {
    if (i++ < from) continue;
    uint32_t t = parseIso(o["time_tag"] | "");
    if (!t || o["Kp"].isNull()) continue;
    k.t[n] = t;
    k.kp[n] = o["Kp"] | 0.0f;
    n++;
  }
  k.n = n;
  return n > 0;
}

bool parseKpNow(const char *s, size_t len, KpHistory &k) {
  JsonDocument filter;
  filter[0]["time_tag"] = true;
  filter[0]["estimated_kp"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return false;
  JsonArray a = doc.as<JsonArray>();
  if (a.isNull() || !a.size()) return false;
  JsonObject last = a[a.size() - 1];
  if (last["estimated_kp"].isNull()) return false;
  k.now = last["estimated_kp"] | 0.0f;
  k.nowAt = parseIso(last["time_tag"] | "");
  return true;
}

int flareRank(const char *cls) {
  static const char L[] = "ABCMX";
  const char *p = cls ? strchr(L, toupper((uint8_t)cls[0])) : nullptr;
  if (!p || !cls[0]) return -1;
  return (int)(p - L) * 1000 + (int)(atof(cls + 1) * 10);
}

bool parseFlares(const char *s, size_t len, Flares &f) {
  JsonDocument filter;
  filter[0]["max_time"] = true;
  filter[0]["max_class"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return false;
  JsonArray a = doc.as<JsonArray>();
  if (a.isNull()) return false;
  Flares out;
  for (JsonObject o : a) {
    uint32_t t = parseIso(o["max_time"] | "");
    const char *c = o["max_class"] | "";
    if (!t || flareRank(c) < 0) continue;
    if (out.n == FLARE_N) {            // keep the newest
      memmove(out.at, out.at + 1, sizeof out.at[0] * (FLARE_N - 1));
      memmove(out.cls, out.cls + 1, sizeof out.cls[0] * (FLARE_N - 1));
      out.n--;
    }
    out.at[out.n] = t;
    snprintf(out.cls[out.n], sizeof out.cls[0], "%s", c);
    out.n++;
  }
  f = out;
  return true;
}

// ── Asteroids ───────────────────────────────────────────────────────────────
bool parseNeo(const char *s, size_t len, Rocks &r) {
  JsonDocument filter;
  filter["element_count"] = true;
  JsonObject o = filter["near_earth_objects"]["*"][0].to<JsonObject>();
  o["name"] = true;
  o["is_potentially_hazardous_asteroid"] = true;
  o["estimated_diameter"]["meters"] = true;
  JsonObject ca = o["close_approach_data"][0].to<JsonObject>();
  ca["close_approach_date"] = true;
  ca["epoch_date_close_approach"] = true;
  ca["miss_distance"]["lunar"] = true;
  ca["relative_velocity"]["kilometers_per_second"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, s, len, DeserializationOption::Filter(filter), DeserializationOption::NestingLimit(24))) return false;
  JsonObject days = doc["near_earth_objects"];
  if (days.isNull()) return false;
  Rocks out;
  out.total = 0;
  for (JsonPair d : days) {
    snprintf(out.day, sizeof out.day, "%s", d.key().c_str());
    for (JsonObject a : d.value().as<JsonArray>()) {
      out.total++;
      Rock k;
      const char *nm = a["name"] | "";
      while (*nm == '(' || *nm == ' ') nm++;
      snprintf(k.name, sizeof k.name, "%s", nm);
      char *e = strchr(k.name, ')');
      if (e) *e = 0;
      for (char *p = k.name; *p; p++) *p = (char)toupper((uint8_t)*p);
      JsonObject c = a["close_approach_data"][0];
      k.lunar = atof(c["miss_distance"]["lunar"] | "0");
      k.kms = atof(c["relative_velocity"]["kilometers_per_second"] | "0");
      k.at = (uint32_t)((c["epoch_date_close_approach"] | 0.0) / 1000.0);
      float lo = a["estimated_diameter"]["meters"]["estimated_diameter_min"] | 0.0f;
      float hi = a["estimated_diameter"]["meters"]["estimated_diameter_max"] | 0.0f;
      k.sizeM = (lo + hi) / 2;
      k.pha = a["is_potentially_hazardous_asteroid"] | false;
      // keep the closest MAX_ROCKS, sorted
      int pos = out.n;
      while (pos > 0 && out.r[pos - 1].lunar > k.lunar) pos--;
      if (pos >= MAX_ROCKS) continue;
      int last = out.n < MAX_ROCKS ? out.n : MAX_ROCKS - 1;
      for (int i = last; i > pos; i--) out.r[i] = out.r[i - 1];
      out.r[pos] = k;
      if (out.n < MAX_ROCKS) out.n++;
    }
  }
  int ec = doc["element_count"] | -1;
  if (ec >= 0) out.total = (uint16_t)ec;
  r = out;
  return true;
}
