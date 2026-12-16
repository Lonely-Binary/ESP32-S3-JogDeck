// Events.cpp - see Events.h.
//
// Eclipses: the table in Eclipses.h (worked out from JPL DE421, checked against
// NASA's catalogue); how much of the Sun is covered from here is worked out
// from the Sun's and the Moon's places kept there. Meteor showers: the
// International Meteor Organization's peak (as the Sun's longitude), rate and
// radiant. Moon phases, oppositions and pairs: Astro.cpp.
#include "Events.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "Astro.h"
#include "Eclipses.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

static const double DEG = 0.017453292519943295;

// ── Meteor showers (IMO working list) ───────────────────────────────────────
struct Shower { const char *name; float solLon; int zhr; float ra, dec; const char *where; const char *note; };
static const Shower SHOWERS[] = {
    {"Quadrantids", 283.15f, 80, 230, 49, "BOOTES", "SHORT, SHARP PEAK"},
    {"Lyrids", 32.32f, 18, 271, 34, "LYRA", "FAST, NOW AND THEN A FIREBALL"},
    {"Eta Aquariids", 45.5f, 50, 338, -1, "AQUARIUS", "DUST FROM HALLEY'S COMET"},
    {"Delta Aquariids", 127.0f, 25, 340, -16, "AQUARIUS", "BEST FROM THE SOUTH"},
    {"Perseids", 140.0f, 100, 48, 58, "PERSEUS", "BRIGHT AND FAST, IN SUMMER"},
    {"Draconids", 195.4f, 10, 262, 54, "DRACO", "SLOW, BEST IN THE EVENING"},
    {"Orionids", 208.0f, 20, 95, 16, "ORION", "ALSO FROM HALLEY'S COMET"},
    {"Leonids", 235.27f, 15, 152, 22, "LEO", "THE FASTEST METEORS"},
    {"Geminids", 262.2f, 150, 112, 33, "GEMINI", "THE BEST SHOWER OF THE YEAR"},
    {"Ursids", 270.7f, 10, 217, 76, "URSA MINOR", "A SMALL ONE NEAR CHRISTMAS"},
};
#define SHOWER_COUNT (int)(sizeof SHOWERS / sizeof SHOWERS[0])

static const char *const PLANET[11] = {"Sun", "Mercury", "Venus", "Earth", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune", "Pluto", "Moon"};

// ── Time texts (local time) ─────────────────────────────────────────────────
static struct tm local(double t) {
  time_t tt = (time_t)t;
  struct tm tm;
  localtime_r(&tt, &tm);
  return tm;
}
static void upper(char *s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32; }
static void fmt(char *out, size_t n, const char *f, double t) {
  struct tm tm = local(t);
  strftime(out, n, f, &tm);
  upper(out);
}
static void dayText(char *out, size_t n, double t) {    // "JAN 4"
  struct tm tm = local(t);
  static const char *M[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  snprintf(out, n, "%s %d", M[tm.tm_mon], tm.tm_mday);
}
static void hm(char *out, size_t n, double t) { fmt(out, n, "%H:%M", t); }
static const char *dir8(double az) {
  static const char *N[8] = {"NORTH", "NORTHEAST", "EAST", "SOUTHEAST", "SOUTH", "SOUTHWEST", "WEST", "NORTHWEST"};
  return N[(int)floor(fmod(az + 382.5, 360.0) / 45.0) % 8];
}
static const char *dir8s(double az) {
  static const char *N[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return N[(int)floor(fmod(az + 382.5, 360.0) / 45.0) % 8];
}

// ── Solar eclipses seen from here ───────────────────────────────────────────
static double poly(const float *c, double h) { return c[0] + h * (c[1] + h * (c[2] + h * c[3])); }
static void eqVec(double ra, double dec, double r, double v[3]) {
  v[0] = r * cos(dec * DEG) * cos(ra * DEG);
  v[1] = r * cos(dec * DEG) * sin(ra * DEG);
  v[2] = r * sin(dec * DEG);
}
// Fraction of the Sun's diameter covered (0 none), and the Sun's height, at time t
static double solarMag(const SolarEclipse &e, double t, double lat, double lon, double &sunAlt, double &sunAz) {
  double h = (t - e.t) / 3600.0;
  double s[3], m[3];
  eqVec(poly(e.c[0], h), poly(e.c[1], h), poly(e.c[2], h), s);
  eqVec(poly(e.c[3], h), poly(e.c[4], h), poly(e.c[5], h), m);
  // the place, in the same frame (equator of date): geocentric, on the ellipsoid
  double th = (gmst(t) + lon) * DEG, u = atan(0.99664719 * tan(lat * DEG));
  double rc = 6378.137 * cos(u), rs = 6378.137 * 0.99664719 * sin(u);
  double o[3] = {rc * cos(th), rc * sin(th), rs};
  for (int k = 0; k < 3; k++) { s[k] -= o[k]; m[k] -= o[k]; }
  double ds = sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]), dm = sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
  double c = (s[0] * m[0] + s[1] * m[1] + s[2] * m[2]) / ds / dm;
  double sep = acos(c > 1 ? 1 : c < -1 ? -1 : c);
  double rS = asin(696000.0 / ds), rM = asin(1737.4 / dm);
  double ra = atan2(s[1], s[0]) / DEG, dec = asin(s[2] / ds) / DEG;
  AltAz a = toHorizon(ra, dec, t, lat, lon);
  sunAlt = a.alt;
  sunAz = a.az;
  double mag = (rS + rM - sep) / (2 * rS);
  if (mag < 0) return 0;
  if (rM >= rS && sep <= rM - rS) return rM / rS;   // total
  return mag;
}
static void solarHere(Event &e, double lat, double lon) {
  const SolarEclipse &s = SOLAR[e.idx];
  double best = 0, bestT = s.t;
  e.from = e.to = 0;
  for (int m = -240; m <= 240; m++) {       // every minute, 4 hours either side
    double t = s.t + m * 60.0, alt, az;
    double g = solarMag(s, t, lat, lon, alt, az);
    bool seen = g > 0 && alt > -0.8;
    if (seen) {
      if (!e.from) e.from = t;
      e.to = t;
      if (g > best) { best = g; bestT = t; e.alt = (float)alt; e.az = (float)az; }
    }
  }
  e.amount = (float)best;
  e.visible = best > 0;
  e.best = e.visible ? bestT : s.t;
}

// ── Lunar eclipses seen from here ───────────────────────────────────────────
static void lunarHere(Event &e, double lat, double lon) {
  const LunarEclipse &l = LUNAR[e.idx];
  // the part worth seeing: in the umbra (or, for a penumbral one, the middle)
  double a = l.times[1] ? l.times[1] : l.t - 1800, b = l.times[4] ? l.times[4] : l.t + 1800;
  e.from = e.to = 0;
  float bestAlt = -90;
  for (double t = a; t <= b; t += 300) {
    AltAz m = bodyAltAz(MOON, t, lat, lon);
    if (m.alt > 0) {
      if (!e.from) e.from = t;
      e.to = t;
    }
    if (m.alt > bestAlt) { bestAlt = (float)m.alt; e.az = (float)m.az; e.best = t; }
  }
  e.alt = bestAlt;
  AltAz mid = bodyAltAz(MOON, l.t, lat, lon);
  if (mid.alt > 0) { e.best = l.t; e.alt = (float)mid.alt; e.az = (float)mid.az; }
  e.visible = e.from != 0;
  e.amount = l.umag;
}

// ── Meteor showers seen from here ───────────────────────────────────────────
static void showerHere(Event &e, double lat, double lon) {
  const Shower &s = SHOWERS[e.idx];
  double ra, dec;
  precess(s.ra, s.dec, e.t, ra, dec);
  // the dark hours nearest the peak: the radiant's best height when the Sun is 12 degrees down
  float bestAlt = -90;
  e.best = e.t;
  e.from = e.to = 0;
  for (double t = e.t - 14 * 3600; t <= e.t + 14 * 3600; t += 900) {
    if (bodyAltAz(SUN, t, lat, lon).alt > -12) continue;
    AltAz r = toHorizon(ra, dec, t, lat, lon);
    // nearer the peak counts more (the peak is a few hours wide)
    double w = exp(-fabs(t - e.t) / (3600.0 * 18));
    if (r.alt * w > bestAlt) { bestAlt = (float)(r.alt * w); e.best = t; e.alt = (float)r.alt; e.az = (float)r.az; }
  }
  e.visible = e.alt > 10;
  if (e.visible) {   // the dark hours round the best time with the radiant above 10 degrees (one night)
    auto good = [&](double t) {
      return bodyAltAz(SUN, t, lat, lon).alt <= -12 && toHorizon(ra, dec, t, lat, lon).alt > 10;
    };
    e.from = e.best;
    while (e.from > e.best - 14 * 3600 && good(e.from - 900)) e.from -= 900;
    e.to = e.best;
    while (e.to < e.best + 14 * 3600 && good(e.to + 900)) e.to += 900;
    e.to += 900;
  }
  e.dawn = e.to && bodyAltAz(SUN, e.to, lat, lon).alt > -12;
  e.amount = e.visible ? (float)(s.zhr * sin(e.alt * DEG)) : 0;
}

// Ecliptic longitude of an RA/Dec of date
static double eclLon(const RaDec &p) {
  double e = 23.4393 * DEG, ra = p.ra * DEG, dec = p.dec * DEG;
  return fmod(atan2(sin(ra) * cos(e) + tan(dec) * sin(e), cos(ra)) / DEG + 360, 360);
}

// ── Finding events ──────────────────────────────────────────────────────────
static int add(Event *out, int n, int max, const Event &e) {
  if (n < max) { out[n] = e; return n + 1; }
  // full: replace the latest one if this one is sooner
  int last = 0;
  for (int i = 1; i < n; i++) if (out[i].t > out[last].t) last = i;
  if (e.t < out[last].t) out[last] = e;
  return n;
}

int buildEvents(double now, double lat, double lon, Event *out, int max) {
  int n = 0;
  double horizon = now + 400 * 86400.0;
  // eclipses: the next two years
  for (int i = 0; i < SOLAR_COUNT; i++) {
    double t = SOLAR[i].t;
    if (t < now - 4 * 3600 || t > now + 730 * 86400.0) continue;
    Event e;
    e.kind = EV_SOLAR;
    e.idx = (int16_t)i;
    e.t = t;
    solarHere(e, lat, lon);
    if (eventTime(e) + 3 * 3600 < now) continue;
    n = add(out, n, max, e);
  }
  for (int i = 0; i < LUNAR_COUNT; i++) {
    double t = LUNAR[i].t;
    if (t < now - 3 * 3600 || t > now + 730 * 86400.0) continue;
    Event e;
    e.kind = EV_LUNAR;
    e.idx = (int16_t)i;
    e.t = t;
    lunarHere(e, lat, lon);
    n = add(out, n, max, e);
  }
  // meteor showers: the next peak of each
  for (int i = 0; i < SHOWER_COUNT; i++) {
    Event e;
    e.kind = EV_METEOR;
    e.idx = (int16_t)i;
    e.t = whenSunAt(SHOWERS[i].solLon, now - 86400.0);
    showerHere(e, lat, lon);
    if (e.best + 6 * 3600 < now) {                // this year's is over: next year's
      e.t = whenSunAt(SHOWERS[i].solLon, now + 30 * 86400.0);
      showerHere(e, lat, lon);
    }
    n = add(out, n, max, e);
  }
  // the next two full and two new Moons
  for (int q = 0; q <= 2; q += 2) {
    double t = now - 6 * 3600;
    for (int k = 0; k < 2; k++) {
      t = nextPhase(t, q);
      Event e;
      e.kind = q == 0 ? EV_NEW : EV_FULL;
      e.t = t;
      e.visible = true;
      e.amount = (float)geocentric(MOON, t).distKm;
      if (q == 2) {
        e.from = nextCrossing(MOON, t - 12 * 3600, 24, lat, lon, 0.125, true);
        e.to = nextCrossing(MOON, e.from ? e.from : t - 12 * 3600, 24, lat, lon, 0.125, false);
      }
      n = add(out, n, max, e);
      t += 86400;
    }
  }
  // oppositions (Mars .. Neptune) and close pairs of bright planets, a day at a time
  static const BodyId OUTER[5] = {MARS, JUPITER, SATURN, URANUS, NEPTUNE};
  static const BodyId BRIGHT[5] = {MERCURY, VENUS, MARS, JUPITER, SATURN};
  double prevDiff[5];
  double prevSep[10], prev2Sep[10];
  for (int k = 0; k < 10; k++) prevSep[k] = prev2Sep[k] = 999;
  for (int k = 0; k < 5; k++) prevDiff[k] = 999;
  for (double t = now; t < horizon; t += 86400) {
    double ls = sunLon(t);
    RaDec p[11];
    for (int k = 0; k < 5; k++) p[BRIGHT[k]] = geocentric(BRIGHT[k], t);
    p[URANUS] = geocentric(URANUS, t);
    p[NEPTUNE] = geocentric(NEPTUNE, t);
    // opposition: the planet's longitude 180 degrees from the Sun's (RA close enough)
    for (int k = 0; k < 5; k++) {
      double d = fmod(eclLon(p[OUTER[k]]) - (ls + 180) + 540, 360) - 180;
      if (prevDiff[k] != 999 && (prevDiff[k] > 0) != (d > 0) && fabs(d) < 20) {
        Event e;
        e.kind = EV_OPPOSITION;
        e.a = OUTER[k];
        e.t = t - 86400 * d / (d - prevDiff[k]);
        e.visible = true;
        n = add(out, n, max, e);
      }
      prevDiff[k] = d;
    }
    // pairs: the separation's smallest value, under 3 degrees, away from the Sun
    int pi = 0;
    for (int i = 0; i < 5; i++)
      for (int j = i + 1; j < 5; j++, pi++) {
        BodyId a = BRIGHT[i], b = BRIGHT[j];
        double s = separation(p[a].ra, p[a].dec, p[b].ra, p[b].dec);
        if (prevSep[pi] < 3 && prevSep[pi] <= s && prevSep[pi] < prev2Sep[pi]) {
          double den = prev2Sep[pi] - 2 * prevSep[pi] + s;   // the smallest point of a parabola through 3 days
          double off = (prev2Sep[pi] < 900 && den > 1e-9) ? 0.5 * (prev2Sep[pi] - s) / den : 0;
          if (off < -1) off = -1;
          if (off > 1) off = 1;
          double tc = t - 86400 + off * 86400;
          if (elongation(a, tc) > 15 && elongation(b, tc) > 15) {
            Event e;
            e.kind = EV_CONJUNCTION;
            e.a = a;
            e.b = b;
            e.t = tc;
            e.sep = (float)prevSep[pi];
            e.visible = true;
            n = add(out, n, max, e);
          }
        }
        prev2Sep[pi] = prevSep[pi];
        prevSep[pi] = s;
      }
  }
  // where to look for the planets, at dusk or dawn
  for (int i = 0; i < n; i++) {
    Event &e = out[i];
    if (e.kind != EV_OPPOSITION && e.kind != EV_CONJUNCTION) continue;
    double dusk = nextCrossing(SUN, e.t - 12 * 3600, 30, lat, lon, -8, false);
    double dawn = dusk ? nextCrossing(SUN, dusk, 30, lat, lon, -8, true) : 0;
    float bestAlt = -90;
    const double tries[3] = {dusk, dawn, dusk ? dusk + 3 * 3600.0 : 0};
    for (double t : tries) {
      if (!t) continue;
      AltAz a = bodyAltAz((BodyId)e.a, t, lat, lon);
      if (a.alt > bestAlt) { bestAlt = (float)a.alt; e.best = t; e.alt = (float)a.alt; e.az = (float)a.az; }
    }
    if (e.kind == EV_OPPOSITION) {        // up all night: best at local midnight-ish, high in the south/north
      double mid = (dusk && dawn && dawn > dusk) ? (dusk + dawn) / 2 : e.t;
      AltAz a = bodyAltAz((BodyId)e.a, mid, lat, lon);
      e.best = mid;
      e.alt = (float)a.alt;
      e.az = (float)a.az;
    }
    e.visible = e.alt > 5;
  }
  // soonest first
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && eventTime(out[j]) < eventTime(out[j - 1]); j--) {
      Event x = out[j];
      out[j] = out[j - 1];
      out[j - 1] = x;
    }
  return n;
}

double eventTime(const Event &e) { return e.best ? e.best : e.t; }

const char *eventName(const Event &e) {
  switch (e.kind) {
    case EV_SOLAR: return "solar eclipse";
    case EV_LUNAR: return "lunar eclipse";
    case EV_METEOR: return SHOWERS[e.idx].name;
    case EV_FULL: return "full moon";
    case EV_NEW: return "new moon";
    case EV_OPPOSITION: return "opposition";
    case EV_CONJUNCTION: return "conjunction";
  }
  return "?";
}

// ── Texts ───────────────────────────────────────────────────────────────────
static const char *solarKind(char k) {
  return k == 'T' ? "Total Eclipse" : k == 'A' ? "Annular Eclipse" : k == 'H' ? "Hybrid Eclipse" : "Partial Eclipse";
}
static const char *solarLabel(char k) {
  return k == 'T' ? "TOTAL SOLAR ECLIPSE" : k == 'A' ? "ANNULAR SOLAR ECLIPSE" : k == 'H' ? "HYBRID SOLAR ECLIPSE"
                                                                                            : "PARTIAL SOLAR ECLIPSE";
}
static const char *lunarName(char k) { return k == 'T' ? "Blood Moon" : k == 'P' ? "Partial Eclipse" : "Faint Eclipse"; }
static const char *lunarLabel(char k) {
  return k == 'T' ? "TOTAL LUNAR ECLIPSE" : k == 'P' ? "PARTIAL LUNAR ECLIPSE" : "PENUMBRAL LUNAR ECLIPSE";
}
static void place(char *out, size_t n, uint8_t i) {    // "SOUTH PACIFIC" -> as is; trims the grid's cut names
  if (i == 255) { out[0] = 0; return; }
  snprintf(out, n, "%s", ECL_PLACES[i]);
  if (!strcmp(out, "STRAITS OF FLORI")) snprintf(out, n, "FLORIDA");
}
static const char *period(double t) {      // when in the night
  int h = local(t).tm_hour;
  return h < 5 ? "BEFORE DAWN" : h < 12 ? "MORNING" : h < 17 ? "AFTERNOON" : h < 21 ? "EVENING" : "LATE EVENING";
}
static void countdown(double t, double now, UiView &v) {
  double s = t - now;
  strcpy(v.evIn, s < 0 ? "" : "IN");
  if (s < 0) { strcpy(v.evNum, "NOW"); v.evUnit[0] = 0; return; }
  double h = s / 3600;
  if (h < 1) { snprintf(v.evNum, sizeof v.evNum, "%d", (int)ceil(s / 60)); strcpy(v.evUnit, "MIN"); }
  else if (h < 48) { snprintf(v.evNum, sizeof v.evNum, "%d", (int)round(h)); strcpy(v.evUnit, (int)round(h) == 1 ? "HOUR" : "HOURS"); }
  else if (h < 24 * 999) { int d = (int)round(h / 24); snprintf(v.evNum, sizeof v.evNum, "%d", d); strcpy(v.evUnit, "DAYS"); }
  else { snprintf(v.evNum, sizeof v.evNum, "%.0f", h / 24 / 365.25); strcpy(v.evUnit, "YEARS"); }
}

void eventListView(const Event &e, double now, UiView &v) {
  v.evKind = e.kind;
  v.evPlanet = e.a;
  char d[16], t[8];
  double when = eventTime(e);
  dayText(d, sizeof d, when);
  hm(t, sizeof t, when);
  v.evTone = e.visible ? 0 : 1;
  switch (e.kind) {
    case EV_SOLAR: {
      const SolarEclipse &s = SOLAR[e.idx];
      snprintf(v.evName, sizeof v.evName, "%s", solarKind(s.kind));
      struct tm tm = local(when);
      if (e.visible) snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %s", d, t);
      else snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %d", d, tm.tm_year + 1900);
      if (!e.visible) strcpy(v.evLine, "NOT VISIBLE HERE");
      else if (e.amount >= 1) strcpy(v.evLine, "TOTAL FROM HERE!");
      else snprintf(v.evLine, sizeof v.evLine, "VISIBLE \xC2\xB7 %d%% COVERED", (int)lround(e.amount * 100));
      break;
    }
    case EV_LUNAR: {
      const LunarEclipse &l = LUNAR[e.idx];
      snprintf(v.evName, sizeof v.evName, "%s", lunarName(l.kind));
      snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %s", d, t);
      if (!e.visible) strcpy(v.evLine, "MOON DOWN HERE");
      else if (l.kind == 'T') {
        int m = (int)lround((l.times[3] - l.times[2]) / 60.0);
        snprintf(v.evLine, sizeof v.evLine, "VISIBLE \xC2\xB7 RED FOR %d MIN", m);
      } else if (l.kind == 'P') snprintf(v.evLine, sizeof v.evLine, "VISIBLE \xC2\xB7 %d%% IN SHADOW", (int)lround(l.umag * 100));
      else strcpy(v.evLine, "VISIBLE \xC2\xB7 HARD TO NOTICE");
      break;
    }
    case EV_METEOR: {
      const Shower &s = SHOWERS[e.idx];
      snprintf(v.evName, sizeof v.evName, "%s", s.name);
      if (e.visible && e.dawn) snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 BEFORE DAWN", d);
      else snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %s", d, period(e.visible && e.from ? (e.from + e.to) / 2 : when));
      MoonPhase mp = moonPhase(when);
      if (!e.visible) strcpy(v.evLine, "RADIANT TOO LOW HERE");
      else if (mp.lit > 0.6) { snprintf(v.evLine, sizeof v.evLine, "MOONLIT \xC2\xB7 ~%d / HR", (int)lround(e.amount * 0.5)); v.evTone = 2; }
      else snprintf(v.evLine, sizeof v.evLine, "VISIBLE \xC2\xB7 ~%d / HR", (int)lround(e.amount));
      break;
    }
    case EV_FULL: case EV_NEW: {
      bool full = e.kind == EV_FULL;
      bool super = full && e.amount < 361000;
      strcpy(v.evName, full ? (super ? "Supermoon" : "Full Moon") : "New Moon");
      snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %s", d, t);
      v.evMoonPhase = full ? 4 : 0;
      if (full && e.from) { char r[8]; hm(r, sizeof r, e.from); snprintf(v.evLine, sizeof v.evLine, "RISES %s IN THE EAST", r); }
      else if (full) strcpy(v.evLine, "UP ALL NIGHT");
      else strcpy(v.evLine, "DARK SKIES FOR STARS");
      v.evTone = 0;
      break;
    }
    case EV_OPPOSITION:
      snprintf(v.evName, sizeof v.evName, "%s", PLANET[e.a]);
      snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 OPPOSITION", d);
      strcpy(v.evLine, e.visible ? "UP ALL NIGHT \xC2\xB7 AT ITS BEST" : "LOW FROM HERE");
      break;
    case EV_CONJUNCTION:
      snprintf(v.evName, sizeof v.evName, "%s & %s", PLANET[e.a], PLANET[e.b]);
      snprintf(v.evTop, sizeof v.evTop, "%s \xC2\xB7 %.1f\xC2\xB0 APART", d, e.sep);
      if (!e.visible) strcpy(v.evLine, "TOO LOW FROM HERE");
      else snprintf(v.evLine, sizeof v.evLine, "LOOK %s %s", uiCompass(e.az),
                    local(e.best).tm_hour < 12 ? "BEFORE SUNRISE" : "AFTER SUNSET");
      break;
  }
  countdown(when, now, v);
}

int eventDetailView(const Event &e, double now, int page, UiView &v) {
  eventListView(e, now, v);
  double when = eventTime(e);
  char d[16], t[8], a[8], b[8];
  dayText(d, sizeof d, when);
  hm(t, sizeof t, when);
  v.dKey1[0] = v.dText1[0] = v.dText2[0] = 0;
  v.dTone1 = 0;
  int pages = 2;
  switch (e.kind) {
    case EV_SOLAR: {
      const SolarEclipse &s = SOLAR[e.idx];
      strcpy(v.dLabel, solarLabel(s.kind));
      pages = 3;
      if (page == 0) {
        strcpy(v.dKey1, s.kind == 'P' ? "BEST" : "WHERE");
        place(v.dText1, sizeof v.dText1, s.where);
        v.dTone1 = 1;
        char p[3][24];
        int k = 0;
        for (int i = 0; i < 3; i++) { place(p[i], sizeof p[i], s.also[i]); if (p[i][0]) k++; }
        if (k == 3) snprintf(v.dText2, sizeof v.dText2, "ALSO %s, %s, %s", p[0], p[1], p[2]);
        else if (k == 2) snprintf(v.dText2, sizeof v.dText2, "ALSO %s, %s", p[0], p[1]);
        else if (k == 1) snprintf(v.dText2, sizeof v.dText2, "ALSO %s", p[0]);
        else { char g[16]; dayText(g, sizeof g, s.t); struct tm tm = local(s.t); snprintf(v.dText2, sizeof v.dText2, "%s %d", g, tm.tm_year + 1900); }
      } else if (page == 1) {
        strcpy(v.dKey1, "HERE");
        if (!e.visible) { strcpy(v.dText1, "NOT VISIBLE"); strcpy(v.dText2, "THE MOON MISSES THE SUN FROM HERE"); }
        else {
          hm(a, sizeof a, e.from);
          hm(b, sizeof b, e.to);
          v.dTone1 = 2;
          if (e.amount >= 1) snprintf(v.dText1, sizeof v.dText1, "TOTAL! %s\xE2\x80\x93%s", a, b);
          else snprintf(v.dText1, sizeof v.dText1, "%d%% \xC2\xB7 %s\xE2\x80\x93%s", (int)lround(e.amount * 100), a, b);
          snprintf(v.dText2, sizeof v.dText2, "MOST AT %s \xC2\xB7 SUN %d\xC2\xB0 UP IN THE %s", t, (int)lround(e.alt), dir8s(e.az));
        }
      } else {
        strcpy(v.dKey1, "SAFETY");
        strcpy(v.dText1, "ECLIPSE GLASSES ONLY");
        strcpy(v.dText2, "NEVER LOOK AT THE SUN WITHOUT THEM");
      }
      break;
    }
    case EV_LUNAR: {
      const LunarEclipse &l = LUNAR[e.idx];
      strcpy(v.dLabel, lunarLabel(l.kind));
      if (page == 0) {
        strcpy(v.dKey1, "WHEN");
        snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 %s", d, t);
        if (l.kind == 'T') snprintf(v.dText2, sizeof v.dText2, "THE MOON TURNS RED FOR %d MIN", (int)lround((l.times[3] - l.times[2]) / 60.0));
        else if (l.kind == 'P') strcpy(v.dText2, "A BITE OUT OF THE FULL MOON");
        else strcpy(v.dText2, "THE MOON DIMS A LITTLE");
      } else {
        strcpy(v.dKey1, "HERE");
        if (!e.visible) { strcpy(v.dText1, "MOON BELOW THE HORIZON"); v.dTone1 = 0; }
        else { snprintf(v.dText1, sizeof v.dText1, "MOON %d\xC2\xB0 UP IN THE %s", (int)lround(e.alt), dir8s(e.az)); v.dTone1 = 2; }
        double s0 = l.times[1] ? l.times[1] : l.times[0], s1 = l.times[4] ? l.times[4] : l.times[5];
        hm(a, sizeof a, s0);
        hm(b, sizeof b, s1);
        snprintf(v.dText2, sizeof v.dText2, "STARTS %s \xC2\xB7 ENDS %s", a, b);
      }
      break;
    }
    case EV_METEOR: {
      const Shower &s = SHOWERS[e.idx];
      strcpy(v.dLabel, "METEOR SHOWER");
      pages = 3;
      v.radiantAz = e.az;
      v.radiantAlt = e.alt;
      if (page == 0) {
        strcpy(v.dKey1, "WHEN");
        if (e.from && e.to) {
          hm(a, sizeof a, e.from);
          if (e.dawn) snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 %s\xE2\x80\x93" "DAWN", d, a);
          else { hm(b, sizeof b, e.to); snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 %s\xE2\x80\x93%s", d, a, b); }
        } else snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 PEAK %s", d, t);
        snprintf(v.dText2, sizeof v.dText2, "%s", s.note);
      } else if (page == 1) {
        strcpy(v.dKey1, "LOOK");
        if (e.visible) snprintf(v.dText1, sizeof v.dText1, "%s, %d\xC2\xB0 UP", dir8(e.az), (int)lround(e.alt));
        else strcpy(v.dText1, "ITS RADIANT STAYS LOW");
        snprintf(v.dText2, sizeof v.dText2, "FROM %s \xC2\xB7 UP TO %d AN HOUR IN A DARK SKY", s.where, s.zhr);
      } else {
        MoonPhase mp = moonPhase(when);
        strcpy(v.dKey1, "MOON");
        snprintf(v.dText1, sizeof v.dText1, "%d%% LIT", (int)lround(mp.lit * 100));
        v.dTone1 = mp.lit > 0.6 ? 1 : 2;
        strcpy(v.dText2, mp.lit > 0.6 ? "ITS LIGHT HIDES THE FAINT ONES" : "A DARK SKY: GET AWAY FROM LIGHTS");
      }
      break;
    }
    case EV_FULL: case EV_NEW: {
      bool full = e.kind == EV_FULL;
      strcpy(v.dLabel, full ? "FULL MOON" : "NEW MOON");
      if (page == 0) {
        strcpy(v.dKey1, "WHEN");
        snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 %s", d, t);
        if (full && e.from && e.to) { hm(a, sizeof a, e.from); hm(b, sizeof b, e.to); snprintf(v.dText2, sizeof v.dText2, "RISES %s \xC2\xB7 SETS %s", a, b); }
        else strcpy(v.dText2, full ? "UP ALL NIGHT" : "THE BEST WEEK FOR FAINT STARS");
      } else {
        strcpy(v.dKey1, "DISTANCE");
        snprintf(v.dText1, sizeof v.dText1, "%d,%03d KM", (int)(e.amount / 1000), ((int)e.amount % 1000) / 100 * 100);
        if (full && e.amount < 361000) strcpy(v.dText2, "A SUPERMOON: BIGGER AND BRIGHTER");
        else if (e.amount > 400000) strcpy(v.dText2, "FAR AWAY: A LITTLE SMALLER THAN USUAL");
        else strcpy(v.dText2, "AN ORDINARY DISTANCE");
      }
      break;
    }
    case EV_OPPOSITION:
      strcpy(v.dLabel, "OPPOSITION");
      if (page == 0) {
        strcpy(v.dKey1, "WHEN");
        strcpy(v.dText1, d);
        snprintf(v.dText2, sizeof v.dText2, "%s IS OPPOSITE THE SUN: UP ALL NIGHT", PLANET[e.a]);
        upper(v.dText2);
      } else {
        strcpy(v.dKey1, "LOOK");
        if (e.visible) { hm(a, sizeof a, e.best); snprintf(v.dText1, sizeof v.dText1, "%s, %d\xC2\xB0 UP AT %s", dir8(e.az), (int)lround(e.alt), a); v.dTone1 = 2; }
        else strcpy(v.dText1, "LOW FROM HERE");
        strcpy(v.dText2, "CLOSEST AND BRIGHTEST FOR THE YEAR");
      }
      break;
    case EV_CONJUNCTION:
      strcpy(v.dLabel, "PLANETS CLOSE TOGETHER");
      if (page == 0) {
        strcpy(v.dKey1, "WHEN");
        strcpy(v.dText1, d);
        snprintf(v.dText2, sizeof v.dText2, "ONLY %.1f\xC2\xB0 APART \xC2\xB7 A FINGER'S WIDTH IS 1\xC2\xB0", e.sep);
      } else {
        strcpy(v.dKey1, "LOOK");
        if (e.visible) {
          hm(a, sizeof a, e.best);
          snprintf(v.dText1, sizeof v.dText1, "%s AT %s", dir8(e.az), a);
          v.dTone1 = 2;
          snprintf(v.dText2, sizeof v.dText2, "%d\xC2\xB0 UP, %s", (int)lround(e.alt),
                   local(e.best).tm_hour < 12 ? "BEFORE SUNRISE" : "AFTER SUNSET");
        } else {
          strcpy(v.dText1, "TOO LOW FROM HERE");
          strcpy(v.dText2, "TOO CLOSE TO THE SUN TO SEE WELL");
        }
      }
      break;
  }
  if (page >= pages) page = pages - 1;
  v.dPage = page;
  v.dPages = pages;
  return pages;
}

void eventReminderView(const Event &e, double now, UiView &v) {
  eventListView(e, now, v);
  double s = eventTime(e) - now;
  if (s < 2 * 3600) snprintf(v.dLabel, sizeof v.dLabel, "IN %d MIN", (int)(s / 60 + 0.5) >= 60 ? 60 : (int)(s / 60 + 0.5));
  if (s > 50 * 60 && s < 2 * 3600) strcpy(v.dLabel, "IN 1 HOUR");
  else if (s >= 2 * 3600) strcpy(v.dLabel, "TOMORROW");
  if (s <= 0) strcpy(v.dLabel, "NOW");
  char t[8];
  hm(t, sizeof t, eventTime(e));
  switch (e.kind) {
    case EV_METEOR: snprintf(v.dText1, sizeof v.dText1, "BEST %s \xC2\xB7 LOOK %s", t, dir8(e.az)); break;
    case EV_SOLAR: snprintf(v.dText1, sizeof v.dText1, "MOST AT %s \xC2\xB7 ECLIPSE GLASSES!", t); break;
    case EV_LUNAR: snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 MOON IN THE %s", t, dir8(e.az)); break;
    case EV_FULL: snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 RISES IN THE EAST", t); break;
    case EV_NEW: snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 DARK SKIES TONIGHT", t); break;
    default: snprintf(v.dText1, sizeof v.dText1, "%s \xC2\xB7 LOOK %s", t, dir8(e.az)); break;
  }
}
