// Print positions worked out by Astro.cpp, for tools/validate.py to compare with JPL DE421 (Skyfield).
//   c++ -std=c++17 -O2 -I. tools/astro_test.cpp Astro.cpp -o /tmp/astro_test && /tmp/astro_test > astro.txt
#include <math.h>
#include <stdio.h>
#include "../Astro.h"

int main() {
  const double lat = -33.87, lon = 151.21;           // Sydney (a public place)
  // every 37.3 days from 1960 to 2050
  for (double t = -315619200.0; t < 2524608000.0; t += 37.3 * 86400 + 4111) {
    for (int b = SUN; b < BODY_COUNT; b++) {
      if (b == EARTH) continue;
      RaDec p = geocentric((BodyId)b, t);
      AltAz a = bodyAltAz((BodyId)b, t, lat, lon);
      double hl = (b != SUN && b != MOON) ? helioLon((BodyId)b, t) : -1;
      printf("B %.0f %d %.5f %.5f %.1f %.5f %.5f %.5f\n", t, b, p.ra, p.dec, p.distKm, a.alt, a.az, hl);
    }
    printf("B %.0f 3 0 0 0 0 0 %.5f\n", t, helioLon(EARTH, t));
  }
  // far dates, heliocentric only (the orrery's time travel)
  for (double y = -1000; y <= 2900; y += 97) {
    double t = (y - 1970) * 365.25 * 86400;
    for (int b = MERCURY; b <= PLUTO; b++) printf("H %.0f %d %.5f\n", t, b, helioLon((BodyId)b, t));
  }
  // Moon phases from 2026-12-01
  double t = 1796083200;
  for (int i = 0; i < 40; i++) {
    double best = 1e18;
    int bq = 0;
    for (int q = 0; q < 4; q++) {
      double n = nextPhase(t, q);
      if (n < best) { best = n; bq = q; }
    }
    printf("P %.0f %d\n", best, bq);
    t = best + 3600;
  }
  // Stars: Sirius, Betelgeuse, Polaris, Acrux, Vega via the horizon matrix
  double S[5][2] = {{101.28716, -16.71612}, {88.79294, 7.40706}, {37.95456, 89.26411}, {186.64956, -63.09909},
                    {279.23474, 38.78369}};
  for (double tt = 1797000000; tt < 1797000000 + 86400 * 3; tt += 25000) {
    Mat3 M = horizonMatrix(tt, lat, lon);
    for (int s = 0; s < 5; s++) {
      double r = S[s][0] * M_PI / 180, d = S[s][1] * M_PI / 180;
      Vec3 h = apply(M, {cos(d) * cos(r), cos(d) * sin(r), sin(d)});
      double alt = asin(h.z) * 180 / M_PI, az = atan2(h.y, h.x) * 180 / M_PI;
      if (az < 0) az += 360;
      printf("S %.0f %d %.5f %.5f\n", tt, s, alt, az);
    }
  }
  // Sun at given longitudes (meteor showers): Perseids 140.0, Geminids 262.2 in 2027
  printf("L %.0f 140.0\n", whenSunAt(140.0, 1798761600));
  printf("L %.0f 262.2\n", whenSunAt(262.2, 1798761600));
}
