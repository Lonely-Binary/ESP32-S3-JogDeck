// The cities Memento offers on the settings page: where they are, and their
// time zone (a number in zones.h), for the clock and the sunrise. The setting keeps the city's number,
// so only ADD new cities at the end.
#pragma once
#include <math.h>
#include "zones.h"

struct City {
  const char *name;
  float lat, lon;              // degrees, south and west negative
  uint8_t zone;                // ZONES[]
};

static const City CITIES[] = {
  {"Sydney", -33.87f, 151.21f, 0},       {"Melbourne", -37.81f, 144.96f, 0},   {"Canberra", -35.28f, 149.13f, 0},
  {"Hobart", -42.88f, 147.33f, 0},       {"Brisbane", -27.47f, 153.03f, 1},    {"Adelaide", -34.93f, 138.60f, 2},
  {"Darwin", -12.46f, 130.84f, 3},       {"Perth", -31.95f, 115.86f, 4},       {"Auckland", -36.85f, 174.76f, 5},
  {"Wellington", -41.29f, 174.78f, 5},   {"Tokyo", 35.68f, 139.69f, 6},        {"Seoul", 37.57f, 126.98f, 6},
  {"Beijing", 39.90f, 116.40f, 7},       {"Shanghai", 31.23f, 121.47f, 7},     {"Hong Kong", 22.32f, 114.17f, 7},
  {"Taipei", 25.03f, 121.57f, 7},        {"Singapore", 1.35f, 103.82f, 7},     {"Bangkok", 13.76f, 100.50f, 8},
  {"Jakarta", -6.21f, 106.85f, 8},       {"Dhaka", 23.81f, 90.41f, 9},         {"Kathmandu", 27.72f, 85.32f, 10},
  {"Delhi", 28.61f, 77.21f, 11},         {"Mumbai", 19.08f, 72.88f, 11},       {"Karachi", 24.86f, 67.01f, 12},
  {"Dubai", 25.20f, 55.27f, 13},         {"Tehran", 35.69f, 51.39f, 14},       {"Moscow", 55.76f, 37.62f, 15},
  {"Istanbul", 41.01f, 28.98f, 15},      {"Athens", 37.98f, 23.73f, 16},       {"Helsinki", 60.17f, 24.94f, 16},
  {"Cairo", 30.04f, 31.24f, 17},         {"Johannesburg", -26.20f, 28.05f, 18}, {"Paris", 48.86f, 2.35f, 19},
  {"Berlin", 52.52f, 13.40f, 19},        {"Rome", 41.90f, 12.50f, 19},         {"Madrid", 40.42f, -3.70f, 19},
  {"Amsterdam", 52.37f, 4.90f, 19},      {"Stockholm", 59.33f, 18.07f, 19},    {"Oslo", 59.91f, 10.75f, 19},
  {"Lagos", 6.52f, 3.38f, 20},           {"London", 51.51f, -0.13f, 21},       {"Edinburgh", 55.95f, -3.19f, 21},
  {"Dublin", 53.35f, -6.26f, 21},        {"Lisbon", 38.72f, -9.14f, 21},       {"Reykjavik", 64.15f, -21.94f, 22},
  {"Sao Paulo", -23.55f, -46.63f, 23},   {"Buenos Aires", -34.60f, -58.38f, 23}, {"Halifax", 44.65f, -63.57f, 24},
  {"New York", 40.71f, -74.01f, 25},     {"Toronto", 43.65f, -79.38f, 25},     {"Miami", 25.76f, -80.19f, 25},
  {"Chicago", 41.88f, -87.63f, 26},      {"Houston", 29.76f, -95.37f, 26},     {"Mexico City", 19.43f, -99.13f, 27},
  {"Denver", 39.74f, -104.99f, 28},      {"Phoenix", 33.45f, -112.07f, 29},    {"Los Angeles", 34.05f, -118.24f, 30},
  {"San Francisco", 37.77f, -122.42f, 30}, {"Seattle", 47.61f, -122.33f, 30},  {"Vancouver", 49.28f, -123.12f, 30},
  {"Anchorage", 61.22f, -149.90f, 31},   {"Honolulu", 21.31f, -157.86f, 32},
};
#define CITY_COUNT (int)(sizeof(CITIES) / sizeof(CITIES[0]))

// The time zone of the nearest city (for a place typed in, with "Automatic")
static inline int nearestCityZone(double lat, double lon) {
  int best = 22;
  double bd = 1e9;
  for (int i = 0; i < CITY_COUNT; i++) {
    double dlat = lat - CITIES[i].lat, dlon = fabs(lon - CITIES[i].lon);
    if (dlon > 180) dlon = 360 - dlon;
    double d = dlat * dlat + dlon * dlon * cos(lat * 0.0174533) * cos(lat * 0.0174533);
    if (d < bd) { bd = d; best = CITIES[i].zone; }
  }
  return best;
}
