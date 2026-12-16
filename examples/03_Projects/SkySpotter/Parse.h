// Parse.h - reading the answers: planes from adsb.lol, a flight's route from
// adsbdb, a place from Open-Meteo's geocoding. Plain C++ with ArduinoJson,
// so tools/parse_test.cpp can check saved answers on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define MAX_PLANES 80

enum PlaneFlag : uint8_t {
  PF_MILITARY = 1,   // adsb.lol dbFlags bit 1
  PF_PRIVATE = 2,    // the owner asked for it not to be shown by name (LADD / PIA): no registration
  PF_EMERGENCY = 4,  // squawk 7500/7600/7700 or an emergency status
};

struct Plane {
  uint32_t hex = 0;        // ICAO 24-bit address
  char     cs[9] = "";     // callsign, no spaces ("QFA81"); may be empty
  char     reg[10] = "";   // registration ("VH-QPK"); may be empty
  char     type[5] = "";   // ICAO type code ("A333"); may be empty
  char     cat[3] = "";    // ADS-B emitter category ("A5")
  int32_t  alt = 0;        // barometric altitude, feet
  bool     ground = false;
  float    gs = 0;         // ground speed, knots
  float    track = 0;      // degrees true
  bool     hasTrack = false;
  int16_t  vrate = 0;      // feet per minute
  char     sqk[5] = "";
  double   lat = 0, lon = 0;
  float    seen = 0;       // seconds since the position was received
  uint8_t  flags = 0;
};

// One plane as it is now, seen from home (the sketch fills these)
struct Seen {
  int   i;                               // in PlaneList.p
  float east, north, dist, bearing;      // km, from home
  uint8_t cls;
};

struct PlaneList {
  int   n = 0;
  int   total = 0;         // how many the answer had (before dropping ground vehicles and the far ones)
  Plane p[MAX_PLANES];
};

struct Route {
  char  cs[9] = "";
  bool  known = false;     // false: adsbdb has no route for this callsign
  char  airline[28] = "";  // "Qantas"
  char  from[5] = "", to[5] = "";             // IATA ("SYD"), or ICAO when there is no IATA
  char  fromCity[20] = "", toCity[20] = "";   // "Sydney"
  float fromLat = 0, fromLon = 0, toLat = 0, toLon = 0;
};

// adsb.lol /v2/point answer. Keeps the MAX_PLANES nearest (by "dst").
bool parsePlanes(const char *json, size_t len, PlaneList &out);
// adsbdb /v0/callsign answer (200 with a route, or 404 "unknown callsign")
bool parseRoute(const char *json, size_t len, Route &out);
// Open-Meteo geocoding: the first result
bool parseGeo(const char *json, size_t len, double &lat, double &lon, char *name, size_t nameLen);
// "-33.95, 151.18" -> true and the two numbers
bool parseLatLon(const char *s, double &lat, double &lon);
