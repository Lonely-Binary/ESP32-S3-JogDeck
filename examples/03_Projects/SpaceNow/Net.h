// Net.h - SpaceNow's background work: the web requests, and the search for
// the next visible passes (a few seconds of sums). One job at a time, in its
// own task, so the screen keeps moving while it runs.
#pragma once
#include <Arduino.h>
#include "Orbit.h"
#include "Parse.h"

enum NetJob : uint8_t {
  JOB_ORBIT,     // CelesTrak: the elements of the ISS and Tiangong (2 requests)
  JOB_CREW,      // Launch Library 2: who is in space, and on which station (2 requests)
  JOB_WEATHER,   // NOAA SWPC: Kp, the last minute's Kp, the flares (3 requests)
  JOB_ROCKS,     // NASA NeoWs: today's asteroids (1 request)
  JOB_PASSES,    // no request: the visible passes of both stations, 5 days ahead
};

#define MAX_PASSES 12
struct NetAnswer {
  uint8_t   job = JOB_ORBIT;
  bool      ok = false;
  int       code = 0;          // HTTP status of the last request (< 0: no connection)
  uint8_t   requests = 0;
  char      tle[2][200];       // JOB_ORBIT: the answers as text ("" if that one failed)
  Crew      crew;
  KpHistory kp;
  Flares    flares;
  bool      kpOk = false, flaresOk = false;
  Rocks     rocks;
  Pass      pass[2][MAX_PASSES];
  int       passN[2] = {0, 0};
  double    passFrom = 0;
};

void netBegin();
// Start a job. False while one is still running.
// JOB_ROCKS: key = the NASA API key ("" or null: DEMO_KEY).
// JOB_PASSES: the two stations' elements (ok = false: skip it) and the place.
bool netAsk(uint8_t job, const char *key = nullptr);
bool netAskPasses(const Tle &iss, const Tle &css, const Observer &o, double from);
bool netBusy();
uint8_t netCurrentJob();
// The finished job, once (copied into out). False while there is none.
bool netTake(NetAnswer &out);
