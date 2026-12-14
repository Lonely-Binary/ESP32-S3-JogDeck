// Time zones FlipClock offers: one entry per zone, with its POSIX rule (summer
// time included). A city is stored as "Name | zone number", so only ADD new
// zones at the end: the numbers of the ones above must never change.
#pragma once
#include <stdio.h>
#include <string.h>

struct Zone {
  const char *name;      // the name a new city gets (it can be renamed)
  const char *places;    // what the zone covers, for the list
  const char *tz;        // POSIX rule
};

static const Zone ZONES[] = {
  {"Sydney",       "Sydney, Melbourne, Canberra, Hobart",               "AEST-10AEDT,M10.1.0,M4.1.0/3"},  // 0
  {"Brisbane",     "Brisbane",                                          "AEST-10"},                       // 1
  {"Adelaide",     "Adelaide",                                          "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},// 2
  {"Darwin",       "Darwin",                                            "ACST-9:30"},                     // 3
  {"Perth",        "Perth",                                             "AWST-8"},                        // 4
  {"Auckland",     "Auckland, Wellington",                              "NZST-12NZDT,M9.5.0,M4.1.0/3"},   // 5
  {"Tokyo",        "Tokyo, Seoul",                                      "JST-9"},                         // 6
  {"Beijing",      "Beijing, Shanghai, Hong Kong, Taipei, Singapore",   "CST-8"},                         // 7
  {"Bangkok",      "Bangkok, Jakarta, Ho Chi Minh",                     "<+07>-7"},                       // 8
  {"Dhaka",        "Dhaka",                                             "<+06>-6"},                       // 9
  {"Kathmandu",    "Kathmandu",                                         "<+0545>-5:45"},                  // 10
  {"Delhi",        "Delhi, Mumbai, Colombo",                            "IST-5:30"},                      // 11
  {"Karachi",      "Karachi, Tashkent",                                 "PKT-5"},                         // 12
  {"Dubai",        "Dubai, Abu Dhabi",                                  "<+04>-4"},                       // 13
  {"Tehran",       "Tehran",                                            "<+0330>-3:30"},                  // 14
  {"Moscow",       "Moscow, Istanbul, Riyadh",                          "<+03>-3"},                       // 15
  {"Athens",       "Athens, Helsinki, Kyiv",                            "EET-2EEST,M3.5.0/3,M10.5.0/4"},  // 16
  {"Cairo",        "Cairo",                                             "EET-2EEST,M4.5.5/0,M10.5.4/24"}, // 17
  {"Johannesburg", "Johannesburg",                                      "SAST-2"},                        // 18
  {"Paris",        "Paris, Berlin, Rome, Madrid, Amsterdam, Stockholm", "CET-1CEST,M3.5.0,M10.5.0/3"},    // 19
  {"Lagos",        "Lagos",                                             "WAT-1"},                         // 20
  {"London",       "London, Dublin, Lisbon",                            "GMT0BST,M3.5.0/1,M10.5.0"},      // 21
  {"UTC",          "UTC, Reykjavik",                                    "UTC0"},                          // 22
  {"Sao Paulo",    "Sao Paulo, Buenos Aires",                           "<-03>3"},                        // 23
  {"Halifax",      "Halifax",                                           "AST4ADT,M3.2.0,M11.1.0"},        // 24
  {"New York",     "New York, Toronto, Miami",                          "EST5EDT,M3.2.0,M11.1.0"},        // 25
  {"Chicago",      "Chicago, Dallas",                                   "CST6CDT,M3.2.0,M11.1.0"},        // 26
  {"Mexico City",  "Mexico City",                                       "CST6"},                          // 27
  {"Denver",       "Denver",                                            "MST7MDT,M3.2.0,M11.1.0"},        // 28
  {"Phoenix",      "Phoenix",                                           "MST7"},                          // 29
  {"Los Angeles",  "Los Angeles, San Francisco, Vancouver",             "PST8PDT,M3.2.0,M11.1.0"},        // 30
  {"Anchorage",    "Anchorage",                                         "AKST9AKDT,M3.2.0,M11.1.0"},      // 31
  {"Honolulu",     "Honolulu",                                          "HST10"},                         // 32
};
#define ZONE_COUNT (int)(sizeof(ZONES) / sizeof(ZONES[0]))

// The zone's standard UTC offset as text, from its rule: "UTC+10", "UTC+5:45", "UTC-3"
static inline void zoneOffset(int z, char *out, int n) {
  const char *p = ZONES[z].tz;
  if (*p == '<') { while (*p && *p != '>') p++; if (*p) p++; }
  else while (*p && ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) p++;
  int sign = 1;
  if (*p == '-') { sign = -1; p++; } else if (*p == '+') p++;
  int h = 0, m = 0;
  while (*p >= '0' && *p <= '9') h = h * 10 + (*p++ - '0');
  if (*p == ':') { p++; while (*p >= '0' && *p <= '9') m = m * 10 + (*p++ - '0'); }
  // POSIX counts west as positive: flip the sign
  char s = (h == 0 && m == 0) ? '+' : (sign > 0 ? '-' : '+');
  if (m) snprintf(out, n, "UTC%c%d:%02d", s, h, m);
  else snprintf(out, n, "UTC%c%d", s, h);
}

// Does the zone have summer time?
static inline bool zoneSummer(int z) { return strchr(ZONES[z].tz, ',') != nullptr; }
