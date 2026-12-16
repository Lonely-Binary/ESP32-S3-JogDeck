// Astro.h - where the Sun, the Moon, the planets and the stars are, worked out
// on JogDeck (no internet). Plain C++ (no Arduino), so tools/astro_test.cpp can
// check it against a reference on a computer.
//
// Accuracy (checked against JPL DE421 with Skyfield, tools/validate.py):
// planets and the Sun about 0.01-0.05 degree, the Moon about 0.02 degree, far
// better than the 0.5 degree the screen needs. Time is Unix seconds (UTC).
#pragma once
#include <stdint.h>

// The bodies, in the order of the planet cards
enum BodyId : uint8_t {
  SUN, MERCURY, VENUS, EARTH, MARS, JUPITER, SATURN, URANUS, NEPTUNE, PLUTO, MOON, BODY_COUNT
};

struct Vec3 { double x, y, z; };
struct AltAz { double alt, az; };      // degrees: above the horizon, from north through east

double julianDay(double unix);
double centuries(double unix);         // since J2000 (TT), Julian centuries
double rev(double deg);                // 0..360

// Heliocentric position, ecliptic J2000, AU (Mercury..Pluto; EARTH = Earth-Moon barycentre).
// Good from 3000 BC to AD 3000 (JPL's approximate elements, E. M. Standish).
Vec3 helio(BodyId b, double unix);
// Its heliocentric ecliptic longitude, degrees (the orrery's angle)
double helioLon(BodyId b, double unix);
// Distance from the Sun, AU
double helioDist(BodyId b, double unix);

// Apparent place seen from the Earth's centre, equator and equinox of date, degrees.
// distKm: from the Earth's centre (for the Sun and planets, AU * 149597870.7)
struct RaDec { double ra, dec, distKm; };
RaDec geocentric(BodyId b, double unix);
// The Sun's and the Moon's ecliptic longitude of date (for phases and showers)
double sunLon(double unix);
double moonLon(double unix);

// Sidereal time at Greenwich, degrees
double gmst(double unix);
// RA/Dec of date -> altitude and azimuth for a place (no refraction)
AltAz toHorizon(double ra, double dec, double unix, double lat, double lon);
// A body's altitude/azimuth as seen from the place (the Moon with parallax)
AltAz bodyAltAz(BodyId b, double unix, double lat, double lon);
// Star (J2000 RA/Dec, degrees) -> RA/Dec of date (precession)
void precess(double ra2000, double dec2000, double unix, double &ra, double &dec);

// The 3x3 rotation J2000 equator -> local horizon (x north, y east, z up) for a time and place:
// for many stars at once. v_horizon = M * v_J2000.
struct Mat3 { double m[3][3]; };
Mat3 horizonMatrix(double unix, double lat, double lon);
inline Vec3 apply(const Mat3 &M, const Vec3 &v) {
  return {M.m[0][0] * v.x + M.m[0][1] * v.y + M.m[0][2] * v.z, M.m[1][0] * v.x + M.m[1][1] * v.y + M.m[1][2] * v.z,
          M.m[2][0] * v.x + M.m[2][1] * v.y + M.m[2][2] * v.z};
}

// The Moon: lit fraction 0..1, waxing, age in days (0 new .. 29.5)
struct MoonPhase { double lit; bool waxing; double age; };
MoonPhase moonPhase(double unix);
// The next time after `from` the Moon reaches phase q (0 new, 1 first quarter, 2 full, 3 last quarter)
double nextPhase(double from, int q);

// The next time after `from` (within hours) the body's altitude crosses alt going up or down; 0 if none
double nextCrossing(BodyId b, double from, double hours, double lat, double lon, double alt, bool rising);

// Angle between two RA/Dec directions, degrees
double separation(double ra1, double dec1, double ra2, double dec2);
// Elongation of a planet from the Sun, degrees, and its apparent magnitude (rough)
double elongation(BodyId b, double unix);

// When the Sun's apparent longitude next reaches lon (degrees), after from (for meteor showers)
double whenSunAt(double lon, double from);
