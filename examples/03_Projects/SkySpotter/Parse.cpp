// Parse.cpp - see Parse.h
#include "Parse.h"

#include <ArduinoJson.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <esp_heap_caps.h>
// The JSON tree goes to PSRAM: a busy sky is a big answer
struct PsramAllocator : ArduinoJson::Allocator {
  void *allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
  void deallocate(void *p) override { heap_caps_free(p); }
  void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
static PsramAllocator alloc;
#define DOC(name) JsonDocument name(&alloc)
#else
#define DOC(name) JsonDocument name
#endif

static void copyTrim(char *out, size_t n, const char *s) {
  size_t k = 0;
  if (s)
    for (; *s && k + 1 < n; s++)
      if (*s != ' ') out[k++] = (char)toupper((uint8_t)*s);
  out[k] = 0;
}

bool parsePlanes(const char *json, size_t len, PlaneList &out) {
  JsonDocument filter;
  JsonObject f = filter["ac"].add<JsonObject>();
  for (const char *k : {"hex", "flight", "r", "t", "category", "alt_baro", "gs", "track", "true_heading", "baro_rate",
                        "geom_rate", "squawk", "emergency", "lat", "lon", "dst", "seen_pos", "dbFlags", "type"})
    f[k] = true;
  DOC(doc);
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) return false;
  JsonArray ac = doc["ac"];
  if (ac.isNull()) return false;
  out.n = 0;
  out.total = ac.size();
  static float dst[MAX_PLANES];
  for (JsonObject a : ac) {
    if (!a["lat"].is<float>() || !a["lon"].is<float>()) continue;
    const char *cat = a["category"] | "";
    const char *t = a["t"] | "";
    if (cat[0] == 'C') continue;                                   // ground vehicles, towers, obstacles
    if (!strcmp(t, "TWR") || !strcmp(t, "SERV") || !strcmp(t, "GND")) continue;
    Plane p;
    const char *hex = a["hex"] | "";
    if (*hex == '~') continue;                                     // not an ICAO address (TIS-B)
    p.hex = strtoul(hex, nullptr, 16);
    copyTrim(p.cs, sizeof p.cs, a["flight"] | "");
    copyTrim(p.reg, sizeof p.reg, a["r"] | "");
    copyTrim(p.type, sizeof p.type, t);
    copyTrim(p.cat, sizeof p.cat, cat);
    if (a["alt_baro"].is<const char *>()) p.ground = true;          // "ground"
    else p.alt = a["alt_baro"] | 0;
    p.gs = a["gs"] | 0.0f;
    if (a["track"].is<float>()) { p.track = a["track"]; p.hasTrack = true; }
    else if (a["true_heading"].is<float>()) { p.track = a["true_heading"]; p.hasTrack = true; }
    p.vrate = a["baro_rate"].is<int>() ? (int16_t)(a["baro_rate"] | 0) : (int16_t)(a["geom_rate"] | 0);
    copyTrim(p.sqk, sizeof p.sqk, a["squawk"] | "");
    p.lat = a["lat"];
    p.lon = a["lon"];
    p.seen = a["seen_pos"] | 0.0f;
    int db = a["dbFlags"] | 0;
    if (db & 1) p.flags |= PF_MILITARY;
    if (db & 12) p.flags |= PF_PRIVATE;
    const char *em = a["emergency"] | "none";
    if ((strcmp(em, "none") && strcmp(em, "")) || !strcmp(p.sqk, "7500") || !strcmp(p.sqk, "7600") ||
        !strcmp(p.sqk, "7700"))
      p.flags |= PF_EMERGENCY;
    float d = a["dst"] | 9999.0f;
    if (p.flags & PF_PRIVATE) p.reg[0] = 0;
    // keep the nearest MAX_PLANES
    int at = out.n;
    if (out.n == MAX_PLANES) {
      int far = 0;
      for (int i = 1; i < out.n; i++)
        if (dst[i] > dst[far]) far = i;
      if (d >= dst[far]) continue;
      at = far;
    } else {
      out.n++;
    }
    out.p[at] = p;
    dst[at] = d;
  }
  return true;
}

static void city(char *out, size_t n, const char *s) {
  snprintf(out, n, "%s", s ? s : "");
}

bool parseRoute(const char *json, size_t len, Route &out) {
  DOC(doc);
  if (deserializeJson(doc, json, len)) return false;
  JsonVariant r = doc["response"];
  if (r.is<const char *>()) {                       // "unknown callsign", "invalid callsign: X"
    out.known = false;
    return true;
  }
  JsonObject fr = r["flightroute"];
  if (fr.isNull()) return false;
  out.known = true;
  snprintf(out.airline, sizeof out.airline, "%s", (const char *)(fr["airline"]["name"] | ""));
  JsonObject o = fr["origin"], d = fr["destination"];
  const char *fi = o["iata_code"] | "", *ti = d["iata_code"] | "";
  snprintf(out.from, sizeof out.from, "%s", fi[0] ? fi : (const char *)(o["icao_code"] | ""));
  snprintf(out.to, sizeof out.to, "%s", ti[0] ? ti : (const char *)(d["icao_code"] | ""));
  city(out.fromCity, sizeof out.fromCity, o["municipality"] | "");
  city(out.toCity, sizeof out.toCity, d["municipality"] | "");
  out.fromLat = o["latitude"] | 0.0f;
  out.fromLon = o["longitude"] | 0.0f;
  out.toLat = d["latitude"] | 0.0f;
  out.toLon = d["longitude"] | 0.0f;
  if (!out.from[0] || !out.to[0]) out.known = false;
  return true;
}

bool parseGeo(const char *json, size_t len, double &lat, double &lon, char *name, size_t nameLen) {
  DOC(doc);
  if (deserializeJson(doc, json, len)) return false;
  JsonObject r = doc["results"][0];
  if (r.isNull() || !r["latitude"].is<float>()) return false;
  lat = r["latitude"];
  lon = r["longitude"];
  snprintf(name, nameLen, "%s, %s", (const char *)(r["name"] | ""), (const char *)(r["country_code"] | ""));
  return true;
}

bool parseLatLon(const char *s, double &lat, double &lon) {
  char *end;
  lat = strtod(s, &end);
  if (end == s) return false;
  while (*end == ' ' || *end == ',' || *end == ';') end++;
  const char *b = end;
  lon = strtod(b, &end);
  if (end == b) return false;
  while (*end == ' ') end++;
  if (*end) return false;
  return lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180;
}
