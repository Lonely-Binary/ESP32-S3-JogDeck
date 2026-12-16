// Parse.h - Launch Library 2 answers, cut down to what the screens show.
//
// Plain C++ with ArduinoJson (no Arduino), so tools/parse_test.cpp can check
// it on a computer against saved answers.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define MAX_LAUNCHES 10

enum Precision : uint8_t {    // how well the launch time is known (net_precision)
  PREC_EXACT,     // second or minute: a real countdown
  PREC_HOUR,
  PREC_DAY,
  PREC_MONTH,
  PREC_QUARTER,   // quarter number in Launch::quarter
  PREC_HALF,      // half of the year, in Launch::quarter (1 or 2)
  PREC_YEAR,
};

struct Launch {
  char     id[37] = "";
  char     mission[40] = "";   // "STARLINK 15-21", "FLIGHT 16"
  uint8_t  rocket = 0;         // UiRocket
  uint8_t  status = 0;         // UiStatus
  uint8_t  prec = PREC_EXACT;
  uint8_t  quarter = 0;
  uint32_t net = 0;            // UTC Unix time of T-0 ("no earlier than")
  char     site[20] = "";      // "CAPE CANAVERAL"
  char     pad[12] = "";       // "SLC-40"
  char     type[24] = "";      // "COMMUNICATIONS"
  char     orbit[28] = "";     // "LOW EARTH ORBIT"
  bool     webcast = false;    // webcast_live
};

struct LaunchList {
  Launch   l[MAX_LAUNCHES];
  uint8_t  n = 0;
  uint32_t total = 0;          // "count": how many there are in all
  uint32_t allTime = 0;        // SpaceX launches so far (from the first upcoming one), 0 if unknown
};

struct Detail {
  char id[37] = "";
  char vehicle[32] = "";       // "B1093 \xC2\xB7 FLIGHT 18"
  char landing[32] = "";       // "DRONE SHIP LANDING"
  char kind[48] = "";          // "COMMUNICATIONS \xC2\xB7 LOW EARTH ORBIT"
  char pad[40] = "";           // "SLC-40 \xC2\xB7 CAPE CANAVERAL"
  char about[420] = "";        // the start of the description
  char url[100] = "";          // the webcast
  bool live = false;
};

struct YearStats {             // one page of this year's launches, counted
  int total = 0;               // "count": launches this year
  int f9 = 0, fh = 0, ss = 0;
  int success = 0, failure = 0, partial = 0;
  int perMonth[12] = {0};
  int seen = 0;                // results on this page
};

// Each returns false when the JSON cannot be read. filter: 0 all, 1 Starship, 2 Falcon
bool parseLaunches(const char *json, size_t len, LaunchList &out, int filter, bool listMode);
bool parseDetail(const char *json, size_t len, Detail &out);
bool parseYear(const char *json, size_t len, YearStats &add);   // adds this page's counts
bool parseCount(const char *json, size_t len, uint32_t &count);
// "Request was throttled. Expected available in 1234 seconds." -> 1234 (0 if none)
uint32_t parseThrottle(const char *json, size_t len);

// Helpers, also used by the sketch
uint32_t parseIso(const char *s);                 // "2026-12-17T02:21:00Z" -> Unix time, 0 if bad
void     cleanMission(const char *in, uint8_t rocket, char *out, size_t n);
uint8_t  rocketOf(const char *configName);       // "Falcon 9", "Starship" ... -> UiRocket
void     kindText(const char *type, const char *orbit, char *out, size_t n);   // "TYPE . ORBIT" (a middle dot)
void     padText(const char *pad, const char *site, char *out, size_t n);      // "SLC-40 . SITE"
