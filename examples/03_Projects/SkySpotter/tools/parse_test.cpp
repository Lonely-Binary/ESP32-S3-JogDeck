// Read saved answers on a computer:
//   c++ -std=c++17 -I. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp Types.cpp Ui.cpp -o /tmp/pt
//   /tmp/pt planes.json route.json geo.json
// planes.json: https://api.adsb.lol/v2/point/<lat>/<lon>/<nm>, route.json:
// https://api.adsbdb.com/v0/callsign/<callsign>, geo.json:
// https://geocoding-api.open-meteo.com/v1/search?name=<city>&count=1
#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "../Parse.h"
#include "../Types.h"

static std::string slurp(const char *p) {
  FILE *f = fopen(p, "rb");
  if (!f) { perror(p); exit(1); }
  std::string s;
  char b[4096];
  size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
  fclose(f);
  return s;
}

int main(int argc, char **argv) {
  if (argc > 1) {
    static PlaneList l;
    std::string s = slurp(argv[1]);
    bool ok = parsePlanes(s.data(), s.size(), l);
    printf("planes: %s, %d kept of %d\n", ok ? "ok" : "FAILED", l.n, l.total);
    for (int i = 0; i < l.n; i++) {
      const Plane &p = l.p[i];
      const TypeInfo *t = typeFind(p.type);
      printf("  %06x %-8s %-8s %-4s %-2s %6d%s %5.0fkt %5.1f %+5d sq%-4s flags%d  %-9s %s\n", p.hex, p.cs, p.reg, p.type,
             p.cat, p.alt, p.ground ? "G" : " ", p.gs, p.track, p.vrate, p.sqk, p.flags,
             uiClassName(typeClass(p.type, p.cat, p.cs)), t ? t->name : "(not in the table)");
    }
  }
  if (argc > 2) {
    Route r;
    std::string s = slurp(argv[2]);
    bool ok = parseRoute(s.data(), s.size(), r);
    printf("route: %s known %d '%s' %s (%s) -> %s (%s)\n", ok ? "ok" : "FAILED", r.known, r.airline, r.from, r.fromCity,
           r.to, r.toCity);
  }
  if (argc > 3) {
    double lat, lon;
    char name[48];
    std::string s = slurp(argv[3]);
    bool ok = parseGeo(s.data(), s.size(), lat, lon, name, sizeof name);
    printf("geo: %s %s %.2f %.2f\n", ok ? "ok" : "FAILED", name, lat, lon);
  }
  double a, b;
  printf("latlon '-33.95, 151.18': %d; 'Sydney': %d\n", parseLatLon("-33.95, 151.18", a, b), parseLatLon("Sydney", a, b));
  return 0;
}
