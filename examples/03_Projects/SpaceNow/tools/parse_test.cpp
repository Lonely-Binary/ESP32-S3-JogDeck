// Check Parse.cpp on a computer with saved answers:
//   c++ -std=c++17 -I. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp -o /tmp/pt && /tmp/pt <folder>
// The folder holds astro_list.json, expd.json, kp.json, planetary_k_index_1m.json,
// xray-flares-7-day.json and neo.json, saved from the services.
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "../Parse.h"

static std::string load(const std::string &p) {
  FILE *f = fopen(p.c_str(), "rb");
  if (!f) { perror(p.c_str()); exit(1); }
  std::string s;
  char b[4096];
  size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n);
  fclose(f);
  return s;
}

int main(int argc, char **argv) {
  std::string d = argc > 1 ? std::string(argv[1]) + "/" : "./";
  static Crew c;
  std::string s = load(d + "astro_list.json");
  printf("astronauts %d\n", parseAstronauts(s.data(), s.size(), c));
  s = load(d + "expd.json");
  printf("expeditions placed %d\n", parseExpeditions(s.data(), s.size(), c));
  for (int i = 0; i < c.n; i++)
    printf("  %-18s %s %s since %u\n", c.p[i].name, c.p[i].nat, c.p[i].station ? "CSS" : "ISS", c.p[i].since);
  static KpHistory k;
  s = load(d + "kp.json");
  printf("kp3 %d n=%d\n", parseKp3(s.data(), s.size(), k), k.n);
  for (int i = 0; i < k.n; i++) printf("  %u %.2f\n", k.t[i], k.kp[i]);
  s = load(d + "planetary_k_index_1m.json");
  printf("kp now %d %.2f at %u\n", parseKpNow(s.data(), s.size(), k), k.now, k.nowAt);
  static Flares f;
  s = load(d + "xray-flares-7-day.json");
  printf("flares %d n=%d\n", parseFlares(s.data(), s.size(), f), f.n);
  for (int i = 0; i < f.n; i++) printf("  %u %s %d\n", f.at[i], f.cls[i], flareRank(f.cls[i]));
  static Rocks r;
  s = load(d + "neo.json");
  printf("neo %d total %d kept %d day %s\n", parseNeo(s.data(), s.size(), r), r.total, r.n, r.day);
  for (int i = 0; i < r.n; i++)
    printf("  %-12s %7.2f LD %6.0f m %5.1f km/s pha %d at %u\n", r.r[i].name, r.r[i].lunar, r.r[i].sizeM, r.r[i].kms,
           r.r[i].pha, r.r[i].at);
  return 0;
}
