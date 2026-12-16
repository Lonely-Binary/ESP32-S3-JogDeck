// Sky.cpp - see Sky.h.
// Sun: the Astronomical Almanac's low-precision formulas. Moon: the same book's
// short series (about 0.3 degree). Planets: JPL's approximate Keplerian elements
// (E. M. Standish, valid 1800-2050). Voyagers: straight lines fitted to JPL
// Horizons positions for 2026-2028 (their speed hardly changes any more).
#include "Sky.h"

#include <math.h>

static const double DEG = 0.017453292519943295, AU = 149597870.7;

static double jcent(double unix) { return (unix / 86400.0 + 2440587.5 - 2451545.0) / 36525.0; }
static double rev(double d) { return d - 360.0 * floor(d / 360.0); }

// Greenwich mean sidereal time, degrees
static double gmstDeg(double unix) {
  double d = unix / 86400.0 + 2440587.5 - 2451545.0;
  return rev(280.46061837 + 360.98564736629 * d);
}

// Ecliptic of date -> RA/Dec of date (degrees). r is passed through.
static void eclToEq(double lam, double bet, double T, double &ra, double &dec) {
  double eps = (23.439291 - 0.0130042 * T) * DEG;
  double l = lam * DEG, b = bet * DEG;
  double x = cos(b) * cos(l), y = cos(b) * sin(l), z = sin(b);
  double ye = y * cos(eps) - z * sin(eps), ze = y * sin(eps) + z * cos(eps);
  ra = rev(atan2(ye, x) / DEG);
  dec = asin(ze) / DEG;
}

// The Sun's ecliptic longitude (of date) and distance (AU)
static void sunEcl(double T, double &lam, double &r) {
  double n = T * 36525.0;
  double L = 280.460 + 0.9856474 * n, g = rev(357.528 + 0.9856003 * n) * DEG;
  lam = rev(L + 1.915 * sin(g) + 0.020 * sin(2 * g));
  r = 1.00014 - 0.01671 * cos(g) - 0.00014 * cos(2 * g);
}

// The Moon's ecliptic longitude and latitude (of date)
static void moonEcl(double T, double &lam, double &bet) {
  lam = 218.32 + 481267.881 * T + 6.29 * sin((135.0 + 477198.87 * T) * DEG) -
        1.27 * sin((259.3 - 413335.36 * T) * DEG) + 0.66 * sin((235.7 + 890534.22 * T) * DEG) +
        0.21 * sin((269.9 + 954397.74 * T) * DEG) - 0.19 * sin((357.5 + 35999.05 * T) * DEG) -
        0.11 * sin((186.5 + 966404.03 * T) * DEG);
  lam = rev(lam);
  bet = 5.13 * sin((93.3 + 483202.02 * T) * DEG) + 0.28 * sin((228.2 + 960400.89 * T) * DEG) -
        0.28 * sin((318.3 + 6003.15 * T) * DEG) - 0.17 * sin((217.6 - 407332.21 * T) * DEG);
}

// ── Planets: J2000 ecliptic elements and their rates per century ────────────
struct Elements {
  double a, e, I, L, peri, node;
  double da, de, dI, dL, dperi, dnode;
};
static const Elements EL[6] = {
    // Mercury
    {0.38709927, 0.20563593, 7.00497902, 252.25032350, 77.45779628, 48.33076593, 0.00000037, 0.00001906, -0.00594749,
     149472.67411175, 0.16047689, -0.12534081},
    // Venus
    {0.72333566, 0.00677672, 3.39467605, 181.97909950, 131.60246718, 76.67984255, 0.00000390, -0.00004107, -0.00078890,
     58517.81538729, 0.00268329, -0.27769418},
    // Earth-Moon barycentre
    {1.00000261, 0.01671123, -0.00001531, 100.46457166, 102.93768193, 0.0, 0.00000562, -0.00004392, -0.01294668,
     35999.37244981, 0.32327364, 0.0},
    // Mars
    {1.52371034, 0.09339410, 1.84969142, -4.55343205, -23.94362959, 49.55953891, 0.00001847, 0.00007882, -0.00813131,
     19140.30268499, 0.44441088, -0.29257343},
    // Jupiter
    {5.20288700, 0.04838624, 1.30439695, 34.39644051, 14.72847983, 100.47390909, -0.00011607, -0.00013253, -0.00183714,
     3034.74612775, 0.21252668, 0.20469106},
    // Saturn
    {9.53667594, 0.05386179, 2.48599187, 49.95424423, 92.59887831, 113.66242448, -0.00125060, -0.00050991, 0.00193609,
     1222.49362201, -0.41897216, -0.28867794},
};

// Heliocentric ecliptic J2000 position (AU)
static void helio(const Elements &k, double T, double p[3]) {
  double a = k.a + k.da * T, e = k.e + k.de * T, I = (k.I + k.dI * T) * DEG;
  double L = k.L + k.dL * T, peri = k.peri + k.dperi * T, node = k.node + k.dnode * T;
  double M = rev(L - peri);
  if (M > 180) M -= 360;
  M *= DEG;
  double w = (peri - node) * DEG, O = node * DEG;
  double E = M + e * sin(M);
  for (int i = 0; i < 8; i++) E -= (E - e * sin(E) - M) / (1 - e * cos(E));
  double xp = a * (cos(E) - e), yp = a * sqrt(1 - e * e) * sin(E);
  double cw = cos(w), sw = sin(w), cO = cos(O), sO = sin(O), cI = cos(I), sI = sin(I);
  p[0] = (cw * cO - sw * sO * cI) * xp + (-sw * cO - cw * sO * cI) * yp;
  p[1] = (cw * sO + sw * cO * cI) * xp + (-sw * sO + cw * cO * cI) * yp;
  p[2] = (sw * sI) * xp + (cw * sI) * yp;
}

// RA/Dec of date (degrees) of any body seen from the Earth's centre
static void raDec(Body b, double unix, double &ra, double &dec) {
  double T = jcent(unix);
  if (b == B_SUN) {
    double lam, r;
    sunEcl(T, lam, r);
    eclToEq(lam, 0, T, ra, dec);
  } else if (b == B_MOON) {
    double lam, bet;
    moonEcl(T, lam, bet);
    eclToEq(lam, bet, T, ra, dec);
  } else {
    static const int IDX[7] = {-1, -1, 0, 1, 3, 4, 5};
    double p[3], e[3];
    helio(EL[IDX[b]], T, p);
    helio(EL[2], T, e);
    double x = p[0] - e[0], y = p[1] - e[1], z = p[2] - e[2];
    double lam = atan2(y, x) / DEG + 1.396971 * T;   // J2000 -> of date (precession)
    double bet = atan2(z, sqrt(x * x + y * y)) / DEG;
    eclToEq(lam, bet, T, ra, dec);
  }
}

AltAz bodyAltAz(Body b, double unix, double lat, double lon) {
  double ra, dec;
  raDec(b, unix, ra, dec);
  double H = (gmstDeg(unix) + lon - ra) * DEG, la = lat * DEG, d = dec * DEG;
  double s = sin(la) * sin(d) + cos(la) * cos(d) * cos(H);
  AltAz r;
  r.alt = asin(s > 1 ? 1 : s < -1 ? -1 : s) / DEG;
  r.az = rev(atan2(sin(H), cos(H) * sin(la) - tan(d) * cos(la)) / DEG + 180.0);
  return r;
}

MoonPhase moonPhase(double unix) {
  double T = jcent(unix), ls, r, lm, bm;
  sunEcl(T, ls, r);
  moonEcl(T, lm, bm);
  double D = rev(lm - ls);
  double c = cos(bm * DEG) * cos(D * DEG);   // cosine of the Sun-Moon angle
  MoonPhase p;
  p.lit = (1 - c) / 2;
  p.waxing = D < 180;
  p.age = D / 360.0 * 29.530589;
  return p;
}

double horizonOf(Body b) { return b == B_SUN ? -0.833 : b == B_MOON ? 0.125 : 0.0; }

double nextCrossing(Body b, double from, double hours, double lat, double lon, double alt, bool rising) {
  const double step = 600;
  double t0 = from, a0 = bodyAltAz(b, t0, lat, lon).alt - alt;
  for (double t1 = from + step; t1 <= from + hours * 3600 + 1; t1 += step) {
    double a1 = bodyAltAz(b, t1, lat, lon).alt - alt;
    if (rising ? (a0 < 0 && a1 >= 0) : (a0 >= 0 && a1 < 0)) {
      double lo = t0, hi = t1;
      for (int i = 0; i < 10; i++) {   // to under a second
        double m = (lo + hi) / 2, am = bodyAltAz(b, m, lat, lon).alt - alt;
        if ((am >= 0) == rising) hi = m; else lo = m;
      }
      return (lo + hi) / 2;
    }
    t0 = t1;
    a0 = a1;
  }
  return 0;
}

Tonight tonight(double now, double lat, double lon) {
  Tonight n;
  bool sunUp = bodyAltAz(B_SUN, now, lat, lon).alt > -0.833;
  double start = sunUp ? now : now - 12 * 3600.0;
  n.sunset = nextCrossing(B_SUN, start, 24, lat, lon, -0.833, false);
  double base = n.sunset ? n.sunset : now;
  n.dark = nextCrossing(B_SUN, base, 8, lat, lon, -12, false);
  n.dawn = nextCrossing(B_SUN, n.dark ? n.dark : base, 16, lat, lon, -12, true);
  n.sunrise = nextCrossing(B_SUN, base, 20, lat, lon, -0.833, true);
  n.moonUp = bodyAltAz(B_MOON, now, lat, lon).alt > 0.125;
  n.moonRise = nextCrossing(B_MOON, now, 30, lat, lon, 0.125, true);
  n.moonSet = nextCrossing(B_MOON, now, 30, lat, lon, 0.125, false);
  return n;
}

const char *bodyName(Body b) {
  static const char *N[7] = {"SUN", "MOON", "MERCURY", "VENUS", "MARS", "JUPITER", "SATURN"};
  return N[b];
}
const char *bodyShort(Body b) {
  static const char *N[7] = {"SUN", "MOON", "MER", "VEN", "MAR", "JUP", "SAT"};
  return N[b];
}

int planetsTonight(double now, double lat, double lon, PlanetView *out, int max) {
  // The dark part of tonight (Sun below -6): from dusk, or now if it is already dark
  bool sunUp = bodyAltAz(B_SUN, now, lat, lon).alt > -6;
  double start = sunUp ? nextCrossing(B_SUN, now, 24, lat, lon, -6, false) : now;
  if (!start) return 0;
  double end = nextCrossing(B_SUN, start, 24, lat, lon, -6, true);
  if (!end) end = start + 12 * 3600.0;
  static const Body ORDER[5] = {B_VENUS, B_JUPITER, B_MARS, B_MERCURY, B_SATURN};   // brightest first
  int n = 0;
  for (Body b : ORDER) {
    if (n >= max) break;
    PlanetView v{b, 0, 0, -90, 0, 0};
    for (double t = start; t <= end; t += 600) {
      AltAz a = bodyAltAz(b, t, lat, lon);
      if (a.alt < 8) continue;
      if (!v.from) v.from = t;
      v.to = t;
      if (a.alt > v.alt) {
        v.alt = a.alt;
        v.az = a.az;
        v.best = t;
      }
    }
    if (v.from && v.to - v.from >= 1200) out[n++] = v;
  }
  return n;
}

// ── Voyagers ────────────────────────────────────────────────────────────────
// Heliocentric, equatorial J2000 (km) on 2027-01-01 00:00, and km/s, from JPL Horizons
static const double V_T0 = 1798761600.0;
static const double V_P[2][3] = {{-4.827969062385646e9, -2.480085926688639e10, 5.474122704073141e9},
                                 {6.000912050637518e9, -9.169733007797085e9, -1.869996696288111e10}};
// (position 2028-01-01 - position 2026-01-01) / 730 days
static const double V_V[2][3] = {{-2.0683155, -16.3984209, 3.6056783}, {4.2040808, -4.0679317, -14.0968253}};

double voyagerKm(int which, double unix) {
  int i = which == 2 ? 1 : 0;
  double dt = unix - V_T0;
  double v[3] = {V_P[i][0] + V_V[i][0] * dt, V_P[i][1] + V_V[i][1] * dt, V_P[i][2] + V_V[i][2] * dt};
  // The Earth, from the Sun: opposite the Sun's direction (J2000)
  double T = jcent(unix), lam, r;
  sunEcl(T, lam, r);
  double l = (lam - 1.396971 * T + 180.0) * DEG, eps = 23.4392911 * DEG;
  double e[3] = {r * AU * cos(l), r * AU * sin(l) * cos(eps), r * AU * sin(l) * sin(eps)};
  double x = v[0] - e[0], y = v[1] - e[1], z = v[2] - e[2];
  return sqrt(x * x + y * y + z * z);
}

double voyagerLaunch(int which) {
  return which == 2 ? 240935340.0     // 1977-08-20 14:29 UTC
                    : 242312160.0;    // 1977-09-05 12:56 UTC
}
