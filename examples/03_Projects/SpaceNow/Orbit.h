// Orbit.h - where a space station is, worked out on JogDeck itself.
//
// A two-line element set (TLE, from CelesTrak) describes the orbit at one
// moment; SGP4, the model those elements are made for, moves it forward to any
// time. This is a small port of the near-Earth part of SGP4 (Vallado, Crawford,
// Hujsak, Kelso: "Revisiting Spacetrack Report #3", 2006), enough for the ISS
// and Tiangong (orbits under 225 minutes). Plain C++, so tools/orbit_test.cpp
// can check it on a computer.
//
// Times are UTC Unix seconds (double). Angles in degrees unless named *Rad.
#pragma once
#include <stdint.h>

struct Tle {
  char   name[25] = "";
  bool   ok = false;
  double epoch = 0;            // Unix time of the elements
  // SGP4's own values, set by tleParse()
  double bstar, inclo, nodeo, ecco, argpo, mo, noKozai;
  double noUnkozai, ao, con41, con42, x1mth2, x7thm1, cc1, cc4, cc5, d2, d3, d4, delmo, eta, argpdot,
      omgcof, sinmao, t2cof, t3cof, t4cof, t5cof, xlcof, aycof, mdot, nodedot, nodecf, xmcof;
  bool   isimp;
};

// Read the two element lines (the name line is optional). False if they are not valid.
bool tleParse(Tle &t, const char *name, const char *line1, const char *line2);
// Read CelesTrak's FORMAT=TLE answer: 3 lines (name, line 1, line 2).
bool tleParseText(Tle &t, const char *text);

struct Observer {
  double lat = 0, lon = 0, altKm = 0.05;   // degrees, east positive
};

struct SatState {
  double lat, lon, altKm;      // under the station
  double speedKmh;             // orbital speed
  double x, y, z;              // position, km, Earth-fixed
  double eci[3];               // position, km, inertial (TEME)
};

// Position at a time. False if the elements cannot be propagated that far.
bool satAt(const Tle &t, double unix, SatState &s);

struct Look {
  double az, el, rangeKm;      // from the observer: azimuth from north, elevation above the horizon
};
Look lookAt(const Observer &o, const SatState &s);

// The Sun: the point it is overhead, and the direction (unit vector, inertial)
void sunSubPoint(double unix, double &lat, double &lon);
void sunVectorEci(double unix, double v[3]);
// Sun elevation (degrees) seen from a place
double sunElevation(double unix, double lat, double lon);
// Is the station in sunlight? (Earth's shadow as a cylinder, a little enlarged)
bool satSunlit(const SatState &s, double unix);
// Great-circle distance between two places, km (surface)
double groundKm(double lat1, double lon1, double lat2, double lon2);
// Straight-line distance from the observer to the station, km
double rangeKm(const Observer &o, const SatState &s);

struct Pass {
  double start = 0, end = 0;   // visible part: Unix times
  double maxEl = 0;            // highest elevation while visible
  double maxAt = 0;
  float  startAz = 0, endAz = 0, maxAz = 0;
  bool   visible = false;      // false: above the horizon but not visible (daylight / shadow)
};

// Find the visible passes (station sunlit, observer's sky dark: Sun below -6 degrees,
// elevation above minEl) between from and to. Returns how many were found (up to max).
// Slow on the board (a few seconds for 3 days): run it in the background.
// yield() is called now and then (may be null).
int findPasses(const Tle &t, const Observer &o, double from, double to, Pass *out, int max,
               double minEl = 10, void (*yield)() = nullptr);

// "NW", "SSE": 16 compass points
const char *compass16(double az);
// 8 points: "N", "NE" ...
const char *compass8(double az);
// Julian date of a Unix time
double julian(double unix);
