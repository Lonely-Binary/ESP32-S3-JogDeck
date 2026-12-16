// Net.h - the requests, in a background task, so the screen keeps moving
// while an answer comes in. The sketch decides when to ask (see "Updates" in
// SkySpotter.ino); this file only asks and reads.
#pragma once
#include <Arduino.h>

#include "Parse.h"

enum NetJob : uint8_t {
  JOB_PLANES,   // adsb.lol: every plane within the radius
  JOB_ROUTE,    // adsbdb: one callsign's route
  JOB_PLACE,    // Open-Meteo geocoding: a city's coordinates
};

struct NetAnswer {
  uint8_t  job = JOB_PLANES;
  bool     ok = false;
  int      code = 0;           // HTTP status, or < 0: no connection
  // adsb.lol's budget, from the answer's headers (-1 = not sent)
  long     remaining = -1;     // x-ratelimit-remaining: requests left in this day's window
  long     resetIn = -1;       // x-ratelimit-reset: seconds until the window starts again
  long     retryAfter = -1;    // Retry-After on a 429
  PlaneList planes;
  Route    route;
  double   lat = 0, lon = 0;
  char     place[48] = "";
};

void netBegin();
// Start a job. False while one is still running.
//   JOB_PLANES: lat, lon (already rounded), radius in nautical miles, key (may be empty)
//   JOB_ROUTE:  text = the callsign
//   JOB_PLACE:  text = the city name
bool netAsk(uint8_t job, const char *text = nullptr, double lat = 0, double lon = 0, int radiusNm = 0,
            const char *key = nullptr);
bool netBusy();
uint8_t netCurrentJob();
// The finished job, once (copied into out). False while there is none.
bool netTake(NetAnswer &out);
