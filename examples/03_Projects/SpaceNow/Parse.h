// Parse.h - reads the answers of the web services SpaceNow asks, into small
// structs (kept in flash between starts). Plain C++ with ArduinoJson 7, so
// tools/parse_test.cpp can check it on a computer with saved answers.
#pragma once
#include <stddef.h>
#include <stdint.h>

// UTC Unix time of "2026-12-16T02:48:00Z" (the Z and seconds are optional). 0 if not a time.
uint32_t parseIso(const char *s);

// ── People in space (Launch Library 2, The Space Devs) ───────────────────────
enum Station : uint8_t { ST_ISS, ST_CSS };
#define MAX_PEOPLE 16
struct Person {
  int32_t  id;
  char     name[24];           // "J. WATKINS", Chinese names family name first: "ZHU Y."
  char     nat[4];             // "USA"
  uint8_t  station;            // ST_ISS / ST_CSS
  uint32_t since;              // the launch that took them up (UTC Unix)
};
struct Crew {
  uint8_t n = 0;
  Person  p[MAX_PEOPLE];
};
// astronauts/?in_space=true: the people (animals and mannequins are left out).
// The station is guessed from the agency until parseExpeditions() knows better.
bool parseAstronauts(const char *s, size_t len, Crew &c);
// expeditions/?is_active=true&mode=detailed: who is on which station. Returns
// how many people it placed (-1: not an answer).
int parseExpeditions(const char *s, size_t len, Crew &c);

// ── Space weather (NOAA SWPC) ────────────────────────────────────────────────
#define KP_N 16
struct KpHistory {
  uint8_t  n = 0;
  uint32_t t[KP_N];            // start of each three-hour block, oldest first
  float    kp[KP_N];
  float    now = -1;           // the estimate of the last minute (-1: none)
  uint32_t nowAt = 0;
};
// products/noaa-planetary-k-index.json: the three-hour Kp values (keeps the last 16)
bool parseKp3(const char *s, size_t len, KpHistory &k);
// json/planetary_k_index_1m.json: the latest estimated Kp
bool parseKpNow(const char *s, size_t len, KpHistory &k);

#define FLARE_N 24
struct Flares {
  uint8_t  n = 0;
  uint32_t at[FLARE_N];        // time of the peak
  char     cls[FLARE_N][6];    // "M2.1"
};
// json/goes/primary/xray-flares-7-day.json: the last 24 flares
bool parseFlares(const char *s, size_t len, Flares &f);
// A flare class as a number to compare: "M2.1" -> 3021 (A 0, B 1, C 2, M 3, X 4)
int flareRank(const char *cls);

// ── Asteroids (NASA NeoWs) ───────────────────────────────────────────────────
#define MAX_ROCKS 20
struct Rock {
  char     name[16];           // "2026 XK3" (without the brackets)
  float    lunar;              // miss distance in Earth-Moon distances
  float    sizeM;              // estimated diameter, metres (the middle of the range)
  float    kms;                // speed, km/s
  bool     pha;                // "potentially hazardous": a class, not a warning
  uint32_t at;                 // closest approach (UTC Unix)
};
struct Rocks {
  uint16_t total = 0;          // how many today
  uint8_t  n = 0;              // how many kept (closest first)
  char     day[12] = "";       // the day they are for, "2026-12-16"
  Rock     r[MAX_ROCKS];
};
// neo/rest/v1/feed/today: today's close approaches, sorted closest first
bool parseNeo(const char *s, size_t len, Rocks &r);
