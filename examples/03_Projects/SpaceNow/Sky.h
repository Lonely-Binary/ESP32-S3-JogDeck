// Sky.h - the Moon, the planets, sunset and dark, and the two Voyagers, all
// worked out on JogDeck (no data from the internet). Low precision on purpose:
// a few tenths of a degree, a minute or two for rise and set, which is plenty
// for "where do I look tonight". Plain C++, checked by tools/sky_test.cpp.
#pragma once
#include <stdint.h>

enum Body : uint8_t { B_SUN, B_MOON, B_MERCURY, B_VENUS, B_MARS, B_JUPITER, B_SATURN };

struct AltAz {
  double alt, az;   // degrees: above the horizon, from north
};
AltAz bodyAltAz(Body b, double unix, double lat, double lon);

// The Moon: lit fraction 0..1, waxing or not, age in days (0 new .. 29.5)
struct MoonPhase {
  double lit;
  bool   waxing;
  double age;
};
MoonPhase moonPhase(double unix);

// The next time after `from` (within `hours`) that a body's altitude crosses `alt`
// going up (rising = true) or down. 0 if it does not.
double nextCrossing(Body b, double from, double hours, double lat, double lon, double alt, bool rising);
// The usual horizons: Sun -0.833 (sunrise/sunset), Moon +0.125 (its centre, with parallax)
double horizonOf(Body b);

// Tonight: the evening (or the night now) and the next morning
struct Tonight {
  double sunset = 0;        // 0: none (polar day/night)
  double dark = 0;          // Sun 12 degrees below the horizon (nautical dusk)
  double dawn = 0;          // Sun back at -12 in the morning
  double sunrise = 0;
  double moonRise = 0, moonSet = 0;   // the next ones from now (0: none in 24 h)
  bool   moonUp = false;    // the Moon is above the horizon now
};
Tonight tonight(double now, double lat, double lon);

// A planet worth looking for tonight
struct PlanetView {
  Body   body;
  double best;              // when it is highest in the dark (Sun below -6)
  double az, alt;           // where, at that time
  double from, to;          // above 8 degrees in the dark, from .. to
};
// Fills up to max planets visible tonight, brightest first. Returns how many.
int planetsTonight(double now, double lat, double lon, PlanetView *out, int max);
const char *bodyName(Body b);    // "VENUS"
const char *bodyShort(Body b);   // "VEN"

// Voyager 1 (which = 1) or 2: distance from Earth, km
double voyagerKm(int which, double unix);
// Its launch (Unix time)
double voyagerLaunch(int which);
