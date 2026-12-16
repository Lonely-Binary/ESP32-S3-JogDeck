// Check Sky.cpp on a computer.
//   c++ -std=c++17 -O2 -I. tools/sky_test.cpp Sky.cpp -o /tmp/sky_test && /tmp/sky_test <lat> <lon> <unix>
#include <stdio.h>
#include <stdlib.h>
#include "../Sky.h"

int main(int argc, char **argv) {
  if (argc < 4) return 1;
  double lat = atof(argv[1]), lon = atof(argv[2]), now = atof(argv[3]);
  for (int b = B_SUN; b <= B_SATURN; b++) {
    AltAz a = bodyAltAz((Body)b, now, lat, lon);
    printf("%-8s alt %7.2f az %7.2f\n", bodyName((Body)b), a.alt, a.az);
  }
  MoonPhase m = moonPhase(now);
  printf("moon lit %.3f waxing %d age %.2f\n", m.lit, m.waxing, m.age);
  Tonight n = tonight(now, lat, lon);
  printf("sunset %.0f dark %.0f dawn %.0f sunrise %.0f moonrise %.0f moonset %.0f up %d\n", n.sunset, n.dark, n.dawn,
         n.sunrise, n.moonRise, n.moonSet, n.moonUp);
  PlanetView p[5];
  int k = planetsTonight(now, lat, lon, p, 5);
  for (int i = 0; i < k; i++)
    printf("%s best %.0f az %.0f alt %.0f from %.0f to %.0f\n", bodyShort(p[i].body), p[i].best, p[i].az, p[i].alt,
           p[i].from, p[i].to);
  double ts[6] = {1797379200, 1803686400 - 300 * 86400 + 73 * 86400 * 0, 0, 0, 0, 0};
  (void)ts;
  // Horizons check points: 2026-12-16 + 73 days * i, 00:00 UTC
  for (int i = 0; i < 6; i++) {
    double t = 1797379200.0 + i * 73 * 86400.0;
    printf("t %.0f  V1 %.6f AU  V2 %.6f AU\n", t, voyagerKm(1, t) / 149597870.7, voyagerKm(2, t) / 149597870.7);
  }
  return 0;
}
