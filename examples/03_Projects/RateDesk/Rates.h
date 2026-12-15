// RateDesk rates: ten years of daily ECB reference rates for up to 8 pairs,
// from Frankfurter (api.frankfurter.dev, free, no key), kept in flash.
//
// The fetching runs in its own task, so the screen keeps moving. The first
// time a pair gets about ten years (some 70 KB); after that only the days
// since the last one it has. Rates are kept as "1 BASE = rate QUOTE": the
// pairs share the quote (your own currency) and each has its own base.
#pragma once
#include <Arduino.h>

namespace Rates {

struct Day {
  uint16_t day;          // days since 1 Jan 1999 (the euro's first year)
  float rate;            // 1 base = rate quote
};

#define RATES_MAX 4000   // about 15 years of working days
#define RATES_KEEP_DAYS 3700

#define RATES_PAIRS 8

void begin();
// The pairs: n bases (up to RATES_PAIRS), one quote. Loads what flash has for
// each (a pair already loaded is kept). Call before update().
void configure(const char *quote, const char (*bases)[4], int n);
int pairs();
// Ask for the newest rates of every pair (on Wi-Fi), `first` before the others.
void update(int first = 0);
bool busy();             // asked for, or fetching now
int fetchedPairs();      // during an update: how many pairs are done
// Copy pair i's days out (oldest first). Returns how many. version changes with each new set.
int copy(int i, Day *out, int max, uint32_t *version);
uint32_t version(int i);
// The last update: 0 none yet, 1 worked (at least one pair), -1 failed (lastError says why)
int lastResult();
const char *lastError();
uint32_t lastAttemptMs();
// Add a made-up day to pair i (serial debug "fake"): the next day, at this rate
void fakeDay(int i, float rate);

// Dates
uint16_t dayOf(int y, int m, int d);                 // -> days since 1999-01-01
void dateOf(uint16_t day, int &y, int &m, int &d);
int weekday(uint16_t day);                           // 0 Sunday .. 6 Saturday

}  // namespace Rates
