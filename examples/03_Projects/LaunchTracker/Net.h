// Net.h - asks Launch Library 2 (The Space Devs) in a background task, so the
// screen keeps counting down while an answer comes in.
//
// The free tier allows 15 requests an hour per address: the sketch decides
// when to ask (see "Updates" in LaunchTracker.ino); this file only asks.
#pragma once
#include <Arduino.h>
#include "Parse.h"

enum NetJob : uint8_t {
  JOB_UPCOMING,   // the next launches (1 request)
  JOB_PAST,       // the last launches (1 request)
  JOB_YEAR,       // this year's launches, counted (1 or 2 requests)
  JOB_SSCOUNT,    // Starship flights ever (1 request)
  JOB_DETAIL,     // one launch in full (1 request)
};

struct NetAnswer {
  uint8_t    job = JOB_UPCOMING;
  uint8_t    filter = 0;       // 0 all, 1 Starship, 2 Falcon (lists)
  bool       ok = false;
  int        code = 0;         // HTTP status, or < 0: no connection
  uint32_t   retryIn = 0;      // 429: seconds until the server takes requests again
  uint8_t    requests = 0;     // how many requests it took
  LaunchList list;
  YearStats  year;
  uint32_t   count = 0;
  Detail     detail;
};

void netBegin();
// Start a job. False while one is still running.
bool netAsk(uint8_t job, uint8_t filter, int year = 0, const char *id = nullptr);
bool netBusy();
uint8_t netCurrentJob();
// The finished job, once (copied into out). False while there is none.
bool netTake(NetAnswer &out);
