// Check Parse.cpp on a computer against saved Launch Library 2 answers.
//   c++ -std=c++17 -I.. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp -o /tmp/pt
//   /tmp/pt upcoming.json previous.json year.json detail.json
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "../Parse.h"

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
static const char *P[] = {"EXACT", "HOUR", "DAY", "MONTH", "QUARTER", "HALF", "YEAR"};
int main(int argc, char **argv) {
  if (argc < 5) return 1;
  for (int k = 1; k <= 2; k++) {
    std::string s = slurp(argv[k]);
    for (int filter = 0; filter < 3; filter++) {
      static LaunchList l;
      bool ok = parseLaunches(s.data(), s.size(), l, filter, false);
      printf("== %s filter %d ok %d n %d total %u allTime %u\n", argv[k], filter, ok, l.n, l.total, l.allTime);
      if (filter) continue;
      for (int i = 0; i < l.n; i++) {
        const Launch &a = l.l[i];
        printf("  r%d s%d %-7s q%d %u %-30s %-15s %-7s %-16s %s\n", a.rocket, a.status, P[a.prec], a.quarter, a.net,
               a.mission, a.site, a.pad, a.type, a.orbit);
      }
    }
  }
  std::string y = slurp(argv[3]);
  YearStats ys;
  printf("year ok %d ", parseYear(y.data(), y.size(), ys));
  printf("total %d seen %d f9 %d fh %d ss %d ok %d fail %d part %d months", ys.total, ys.seen, ys.f9, ys.fh, ys.ss,
         ys.success, ys.failure, ys.partial);
  for (int i = 0; i < 12; i++) printf(" %d", ys.perMonth[i]);
  uint32_t c = 0;
  printf("\ncount ok %d %u\n", parseCount(y.data(), y.size(), c), c);
  std::string d = slurp(argv[4]);
  static Detail dt;
  printf("detail ok %d\n", parseDetail(d.data(), d.size(), dt));
  printf("  vehicle [%s] landing [%s] live %d url [%s]\n  about [%s]\n", dt.vehicle, dt.landing, dt.live, dt.url, dt.about);
  const char *th = "{\"detail\":\"Request was throttled. Expected available in 1234 seconds.\"}";
  printf("throttle %u\n", parseThrottle(th, strlen(th)));
  printf("iso %u (expect 1797474060)\n", parseIso("2026-12-17T02:21:00Z"));
  return 0;
}
