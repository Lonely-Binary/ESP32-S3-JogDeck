// Facts.cpp - see Facts.h.
#include "Facts.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Astro.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

struct BodyFacts {
  int body;
  const char *blurb;
  double diameterKm;        // mean
  const char *distLabel;    // "FROM THE SUN" or "FROM EARTH"
  const char *dist;         // "778 MILLION KM"
  const char *distSub;      // "5.2 \xC3\x97 EARTH'S DISTANCE"
  const char *day, *daySub;
  const char *year, *yearSub;
  int moons;
  const char *moonSub;
  const char *temp, *tempSub;
  int weight;               // percent of your Earth weight
};

static const BodyFacts B[CARD_COUNT] = {
    {SUN, "Our star. A million Earths would fit inside it.", 1392700, "FROM EARTH", "150 MILLION KM",
     "THAT IS 1 AU", "25 DAYS", "ONE TURN AT ITS EQUATOR", "230 MILLION YRS", "ONCE ROUND THE GALAXY", 0,
     "8 PLANETS INSTEAD", "5,500 \xC2\xB0" "C", "AT ITS SURFACE", 2790},
    {MERCURY, "The smallest planet, and the fastest round the Sun.", 4879, "FROM THE SUN", "58 MILLION KM",
     "0.39 AU", "59 DAYS", "ONE TURN; SUNRISE TO SUNRISE 176", "88 DAYS", "THE SHORTEST YEAR", 0, "NONE",
     "-180 TO 430 \xC2\xB0" "C", "NIGHT AND DAY", 38},
    {VENUS, "The hottest planet, wrapped in thick clouds.", 12104, "FROM THE SUN", "108 MILLION KM", "0.72 AU",
     "243 DAYS", "LONGER THAN ITS YEAR, AND BACKWARDS", "225 DAYS", "7 MONTHS", 0, "NONE", "465 \xC2\xB0" "C",
     "HOT ENOUGH TO MELT LEAD", 91},
    {EARTH, "Home. The only place we know with life.", 12742, "FROM THE SUN", "150 MILLION KM", "1 AU",
     "24 HOURS", "23 H 56 MIN FOR ONE TURN", "365.25 DAYS", "HENCE LEAP YEARS", 1, "THE MOON", "15 \xC2\xB0" "C",
     "ON AVERAGE", 100},
    {MOON, "Our Moon always shows us the same face.", 3475, "FROM EARTH", "384,400 KM", "30 EARTHS AWAY",
     "29.5 DAYS", "NEW MOON TO NEW MOON", "27.3 DAYS", "ONCE ROUND THE EARTH", 0, "IT IS ONE", "-170 TO 120 \xC2\xB0" "C",
     "NIGHT AND DAY", 17},
    {MARS, "The red planet: rusty dust and the tallest volcano.", 6779, "FROM THE SUN", "228 MILLION KM",
     "1.52 AU", "24 H 37 MIN", "ALMOST LIKE EARTH", "687 DAYS", "1.9 EARTH YEARS", 2, "PHOBOS AND DEIMOS",
     "-65 \xC2\xB0" "C", "ON AVERAGE", 38},
    {JUPITER, "The giant. Its Great Red Spot is a storm bigger than Earth.", 139820, "FROM THE SUN",
     "778 MILLION KM", "5.2 AU", "9 H 56 MIN", "THE SHORTEST DAY", "11.9 YEARS", "", 95,
     "4 BIG ONES SEEN BY GALILEO", "-110 \xC2\xB0" "C", "AT THE CLOUD TOPS", 253},
    {SATURN, "Lord of the rings. Light enough to float on water.", 116460, "FROM THE SUN", "1.4 BILLION KM",
     "9.5 AU", "10 H 33 MIN", "", "29.4 YEARS", "", 274, "THE MOST OF ANY PLANET", "-140 \xC2\xB0" "C",
     "AT THE CLOUD TOPS", 106},
    {URANUS, "An ice giant that spins on its side.", 50724, "FROM THE SUN", "2.9 BILLION KM", "19.2 AU",
     "17 H 14 MIN", "LYING ON ITS SIDE", "84 YEARS", "", 29, "NAMED AFTER SHAKESPEARE", "-195 \xC2\xB0" "C",
     "AT THE CLOUD TOPS", 90},
    {NEPTUNE, "The windiest planet, dark, cold and blue.", 49244, "FROM THE SUN", "4.5 BILLION KM", "30.1 AU",
     "16 H 6 MIN", "", "165 YEARS", "ONE LAP SINCE 1846", 16, "TRITON GOES BACKWARDS", "-200 \xC2\xB0" "C",
     "AT THE CLOUD TOPS", 114},
    {PLUTO, "A dwarf planet with a giant ice heart.", 2377, "FROM THE SUN", "5.9 BILLION KM", "39.5 AU",
     "6.4 DAYS", "", "248 YEARS", "NOT ONE LAP SINCE 1930", 5, "CHARON IS HALF ITS SIZE", "-230 \xC2\xB0" "C",
     "ON AVERAGE", 6},
};

int cardBody(int card) { return B[card < 0 ? 0 : card >= CARD_COUNT ? CARD_COUNT - 1 : card].body; }
int cardOf(int body) {
  for (int i = 0; i < CARD_COUNT; i++)
    if (B[i].body == body) return i;
  return 0;
}

static void commas(char *out, size_t n, long long x) {
  char t[24];
  snprintf(t, sizeof t, "%lld", x);
  int len = strlen(t), j = 0;
  for (int i = 0; i < len && j + 2 < (int)n; i++) {
    if (i && (len - i) % 3 == 0) out[j++] = ',';
    out[j++] = t[i];
  }
  out[j] = 0;
}
// "171 YEARS", "160 DAYS"
static void duration(char *out, size_t n, double hours) {
  double days = hours / 24, years = days / 365.25;
  if (days < 2) snprintf(out, n, "%d HOURS", (int)lround(hours));
  else if (years < 1) snprintf(out, n, "%d DAYS", (int)lround(days));
  else if (years < 10) snprintf(out, n, "%.1f YEARS", years);
  else {
    char c[20];
    commas(c, sizeof c, llround(years));
    snprintf(out, n, "%s YEARS", c);
  }
}

void fillCard(UiView &v, int card, int page, double now) {
  const BodyFacts &f = B[card];
  v.body = f.body;
  v.page = page;
  v.pages = CARD_PAGES;
  snprintf(v.cardIndex, sizeof v.cardIndex, "%d/%d", card + 1, CARD_COUNT);
  v.blurb = f.blurb;
  v.earthDot = 0;
  v.factSub[0] = 0;
  switch (page) {
    case 1: {
      strcpy(v.factLabel, "DIAMETER");
      char c[20];
      commas(c, sizeof c, llround(f.diameterKm));
      snprintf(v.factBig, sizeof v.factBig, "%s KM", c);
      double x = f.diameterKm / 12742.0;
      if (f.body == EARTH) strcpy(v.factSub, "THE SIZE OF EARTH");
      else if (x >= 10) snprintf(v.factSub, sizeof v.factSub, "%d \xC3\x97 EARTH", (int)lround(x));
      else if (x >= 1.5) snprintf(v.factSub, sizeof v.factSub, "%.1f \xC3\x97 EARTH", x);
      else snprintf(v.factSub, sizeof v.factSub, "%d%% OF EARTH", (int)lround(x * 100));
      // Earth to the same scale as the picture (the planet is about 28 px across), when it is small enough to matter
      double r = 28.0 / x;
      if (f.body != EARTH && r >= 1.2 && r <= 30) v.earthDot = (float)(r > 6 ? 6 : r);
      break;
    }
    case 2:
      snprintf(v.factLabel, sizeof v.factLabel, "%s", f.distLabel);
      snprintf(v.factBig, sizeof v.factBig, "%s", f.dist);
      snprintf(v.factSub, sizeof v.factSub, "%s", f.distSub);
      break;
    case 3:
      strcpy(v.factLabel, f.body == SUN ? "A TURN" : "A DAY");
      snprintf(v.factBig, sizeof v.factBig, "%s", f.day);
      snprintf(v.factSub, sizeof v.factSub, "%s", f.daySub);
      break;
    case 4:
      strcpy(v.factLabel, f.body == MOON ? "ROUND THE EARTH" : "A YEAR");
      snprintf(v.factBig, sizeof v.factBig, "%s", f.year);
      snprintf(v.factSub, sizeof v.factSub, "%s", f.yearSub);
      break;
    case 5:
      strcpy(v.factLabel, "MOONS");
      snprintf(v.factBig, sizeof v.factBig, "%d", f.moons);
      snprintf(v.factSub, sizeof v.factSub, "%s", f.moonSub);
      break;
    case 6:
      strcpy(v.factLabel, "TEMPERATURE");
      snprintf(v.factBig, sizeof v.factBig, "%s", f.temp);
      snprintf(v.factSub, sizeof v.factSub, "%s", f.tempSub);
      break;
    case 7: {
      strcpy(v.factLabel, "YOU WEIGH");
      char c[16];
      commas(c, sizeof c, f.weight);
      snprintf(v.factBig, sizeof v.factBig, "%s%%", c);
      strcpy(v.factSub, f.body == SUN ? "IF YOU COULD STAND ON IT" : "OF YOUR EARTH WEIGHT");
      break;
    }
    case 8: {
      strcpy(v.factLabel, "BY CAR, AT 100 KM/H");
      double km = f.body == EARTH ? 40075 : geocentric((BodyId)f.body, now).distKm;
      duration(v.factBig, sizeof v.factBig, km / 100.0);
      if (f.body == EARTH) strcpy(v.factSub, "ONCE ROUND THE EQUATOR");
      else {
        char c[24];
        if (km < 1e6) { commas(c, sizeof c, llround(km / 100) * 100); snprintf(v.factSub, sizeof v.factSub, "%s KM AWAY TODAY", c); }
        else { commas(c, sizeof c, llround(km / 1e6)); snprintf(v.factSub, sizeof v.factSub, "%s MILLION KM AWAY TODAY", c); }
      }
      break;
    }
    case 9: {
      strcpy(v.factLabel, f.body == SUN ? "ITS LIGHT TAKES" : "SUNLIGHT TAKES");
      double km = f.body == SUN ? geocentric(SUN, now).distKm
                  : f.body == MOON ? geocentric(SUN, now).distKm
                                   : helioDist((BodyId)f.body, now) * 149597870.7;
      double s = km / 299792.458;
      if (s < 3600) snprintf(v.factBig, sizeof v.factBig, "%d MIN %02d S", (int)(s / 60), (int)fmod(s, 60));
      else snprintf(v.factBig, sizeof v.factBig, "%d H %02d MIN", (int)(s / 3600), (int)fmod(s / 60, 60));
      strcpy(v.factSub, f.body == SUN ? "TO REACH EARTH" : "TO GET THERE TODAY");
      break;
    }
    default:
      v.factLabel[0] = v.factBig[0] = 0;
  }
}

// ── Quiz ────────────────────────────────────────────────────────────────────
#define P(...) {__VA_ARGS__}
static const Question Q[] = {
    {"WHICH PLANET HAS THE MOST MOONS?", P("Jupiter", "Saturn", "Uranus", "Mars"), 1, "IT'S SATURN \xC2\xB7 274 MOONS",
     P(JUPITER, SATURN, URANUS, MARS)},
    {"WHICH IS THE HOTTEST PLANET?", P("Mercury", "Venus", "Mars", "Jupiter"), 1,
     "IT'S VENUS \xC2\xB7 465 \xC2\xB0" "C UNDER ITS CLOUDS", P(MERCURY, VENUS, MARS, JUPITER)},
    {"WHICH PLANET SPINS ON ITS SIDE?", P("Neptune", "Saturn", "Uranus", "Earth"), 2, "IT'S URANUS",
     P(NEPTUNE, SATURN, URANUS, EARTH)},
    {"WHICH IS THE BIGGEST PLANET?", P("Saturn", "Jupiter", "Neptune", "Earth"), 1,
     "IT'S JUPITER \xC2\xB7 11 \xC3\x97 EARTH ACROSS", P(SATURN, JUPITER, NEPTUNE, EARTH)},
    {"WHICH IS THE SMALLEST PLANET?", P("Mars", "Mercury", "Venus", "Pluto"), 1,
     "IT'S MERCURY \xC2\xB7 PLUTO IS A DWARF PLANET", P(MARS, MERCURY, VENUS, PLUTO)},
    {"HOW LONG DOES SUNLIGHT TAKE TO REACH US?", P("8 seconds", "8 minutes", "8 hours", "8 days"), 1,
     "ABOUT 8 MINUTES \xC2\xB7 150 MILLION KM", P(SUN, SUN, SUN, SUN)},
    {"WHICH PLANET IS CALLED THE RED PLANET?", P("Venus", "Jupiter", "Mars", "Mercury"), 2,
     "IT'S MARS \xC2\xB7 ITS DUST IS RUSTY", P(VENUS, JUPITER, MARS, MERCURY)},
    {"WHERE WOULD YOU WEIGH THE MOST?", P("Saturn", "Neptune", "Jupiter", "Earth"), 2,
     "JUPITER \xC2\xB7 253% OF YOUR WEIGHT", P(SATURN, NEPTUNE, JUPITER, EARTH)},
    {"WHICH PLANET HAS THE SHORTEST DAY?", P("Earth", "Jupiter", "Mars", "Uranus"), 1,
     "JUPITER \xC2\xB7 10 HOURS A DAY", P(EARTH, JUPITER, MARS, URANUS)},
    {"WHICH PLANET HAS THE LONGEST YEAR?", P("Saturn", "Uranus", "Neptune", "Jupiter"), 2,
     "NEPTUNE \xC2\xB7 165 EARTH YEARS", P(SATURN, URANUS, NEPTUNE, JUPITER)},
    {"WHICH PLANET COULD FLOAT ON WATER?", P("Saturn", "Earth", "Mars", "Venus"), 0,
     "SATURN \xC2\xB7 LIGHTER THAN WATER", P(SATURN, EARTH, MARS, VENUS)},
    {"HOW MANY EARTHS FIT IN THE SUN?", P("A hundred", "A thousand", "A million", "A billion"), 2,
     "ABOUT A MILLION", P(SUN, SUN, SUN, SUN)},
    {"WHICH IS CLOSEST TO THE SUN?", P("Venus", "Mercury", "Earth", "Mars"), 1, "MERCURY \xC2\xB7 58 MILLION KM",
     P(VENUS, MERCURY, EARTH, MARS)},
    {"A DAY ON VENUS IS LONGER THAN...", P("A week", "Its year", "A month", "An hour"), 1,
     "ITS YEAR \xC2\xB7 243 DAYS VS 225", P(VENUS, VENUS, VENUS, VENUS)},
    {"WHAT IS THE NEAREST STAR TO EARTH?", P("Sirius", "The Sun", "Polaris", "Vega"), 1,
     "THE SUN! THEN RIGIL KENTAURUS", P(-1, SUN, -1, -1)},
    {"WHICH PLANET HAS THE GREAT RED SPOT?", P("Mars", "Jupiter", "Saturn", "Neptune"), 1,
     "JUPITER \xC2\xB7 A STORM BIGGER THAN EARTH", P(MARS, JUPITER, SATURN, NEPTUNE)},
    {"HOW FAR AWAY IS THE MOON?", P("3,840 km", "38,400 km", "384,400 km", "3.8 million km"), 2,
     "384,400 KM \xC2\xB7 30 EARTHS IN A ROW", P(MOON, MOON, MOON, MOON)},
    {"WHICH DWARF PLANET HAS A HEART?", P("Ceres", "Pluto", "Eris", "Makemake"), 1,
     "PLUTO \xC2\xB7 A PLAIN OF ICE", P(-1, PLUTO, -1, -1)},
    {"WHICH STAR IS THE BRIGHTEST AT NIGHT?", P("Sirius", "Polaris", "Vega", "Betelgeuse"), 0,
     "SIRIUS \xC2\xB7 8.6 LIGHT YEARS AWAY", P(-1, -1, -1, -1)},
    {"WHICH PLANET IS THE WINDIEST?", P("Earth", "Neptune", "Mars", "Venus"), 1,
     "NEPTUNE \xC2\xB7 2,000 KM/H WINDS", P(EARTH, NEPTUNE, MARS, VENUS)},
    {"THE SMALLEST CONSTELLATION IS...", P("Orion", "Crux", "Lyra", "Leo"), 1,
     "CRUX \xC2\xB7 THE SOUTHERN CROSS", P(-1, -1, -1, -1)},
    {"WHICH PLANET HAS THE TALLEST VOLCANO?", P("Venus", "Earth", "Mars", "Mercury"), 2,
     "MARS \xC2\xB7 OLYMPUS MONS, 22 KM HIGH", P(VENUS, EARTH, MARS, MERCURY)},
};
#undef P

int quizCount() { return (int)(sizeof Q / sizeof Q[0]); }
const Question &quizQuestion(int i) { return Q[((i % quizCount()) + quizCount()) % quizCount()]; }
