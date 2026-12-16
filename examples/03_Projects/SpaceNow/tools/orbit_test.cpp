// Check Orbit.cpp on a computer.
//   c++ -std=c++17 -O2 -I. tools/orbit_test.cpp Orbit.cpp -o /tmp/orbit_test
//   /tmp/orbit_test iss.tle pos <unix> [<unix> ...]       position (and TEME km) at those times
//   /tmp/orbit_test iss.tle passes <lat> <lon> <unix> <days>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../Orbit.h"

int main(int argc, char **argv) {
  if (argc < 3) return 1;
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 1;
  static char text[1024];
  size_t n = fread(text, 1, sizeof text - 1, f);
  text[n] = 0;
  fclose(f);
  Tle t;
  if (!tleParseText(t, text)) { printf("bad TLE\n"); return 1; }
  if (!strcmp(argv[2], "pos")) {
    for (int i = 3; i < argc; i++) {
      double u = atof(argv[i]);
      SatState s;
      if (!satAt(t, u, s)) { printf("fail\n"); continue; }
      printf("%.0f lat %.4f lon %.4f alt %.3f v %.1f teme %.4f %.4f %.4f sunlit %d\n", u, s.lat, s.lon, s.altKm,
             s.speedKmh, s.eci[0], s.eci[1], s.eci[2], satSunlit(s, u));
    }
  } else if (!strcmp(argv[2], "passes")) {
    Observer o;
    o.lat = atof(argv[3]);
    o.lon = atof(argv[4]);
    double from = atof(argv[5]), to = from + atof(argv[6]) * 86400;
    Pass p[40];
    clock_t c0 = clock();
    int k = findPasses(t, o, from, to, p, 40);
    double ms = (clock() - c0) * 1000.0 / CLOCKS_PER_SEC;
    for (int i = 0; i < k; i++)
      printf("%.0f..%.0f (%3.0fs) max %4.1f at %.0f  %s->%s\n", p[i].start, p[i].end, p[i].end - p[i].start,
             p[i].maxEl, p[i].maxAt, compass16(p[i].startAz), compass16(p[i].endAz));
    printf("%d passes, %.1f ms\n", k, ms);
  }
  return 0;
}
