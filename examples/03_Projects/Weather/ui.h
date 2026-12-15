// ui.h - every screen of Weather, drawn into a 284 x 76 RGB565 buffer.
//
// Design: direction B "Pixel Instrument" - black, amber, cyan only for water.
// Plain C++ with no Arduino in it, so tools/preview.cpp can build the same
// screens on a computer and save them as pictures.
#pragma once
#include <stdint.h>

#define UI_W 284
#define UI_H 76

// ── Fonts (fonts.h is made by tools/make_fonts.py) ──────────────────────────
struct UiGlyph { uint16_t cp; uint32_t at; uint8_t w, h; int8_t x, y; uint16_t adv16; };
struct UiFont  { uint8_t count, size; const UiGlyph *g; const uint8_t *bits; };

// ── Weather ──────────────────────────────────────────────────────────────────
enum Cond : uint8_t { C_CLEAR, C_PARTLY, C_OVERCAST, C_FOG, C_DRIZZLE, C_RAIN, C_THUNDER, C_SNOW, C_SLEET, COND_COUNT };

struct DayFc {
  uint8_t wday;            // 0 = Sunday
  float   hi, lo;          // deg C
  uint8_t cond, pop;       // pop = chance of rain, %
};

struct Weather {
  bool     valid = false;
  float    temp = 0, feels = 0;         // deg C
  uint8_t  code = 0;                    // WMO weather code
  uint8_t  cond = C_CLEAR;
  bool     day = true;                  // the sun is up
  uint8_t  humidity = 0;
  float    wind = 0;                    // km/h
  uint16_t windDir = 0;                 // degrees, where it comes from
  float    uv = 0;                      // today's highest
  int16_t  sunrise = -1, sunset = -1;   // minutes after local midnight
  float    hT[24];                      // next 24 hours, from this hour
  uint8_t  hP[24];                      // chance of rain, %
  uint8_t  startHour = 0;               // local hour of hT[0]
  DayFc    days[7];
  int32_t  utcOffset = 0;               // seconds, the place's time zone
  uint32_t fetchedAt = 0;               // unix time of the data
  int16_t  updated = -1;                // local minutes of fetchedAt
};

// ── What is on screen ───────────────────────────────────────────────────────
enum Screen : uint8_t {
  S_PAGES,      // now / 24 h / 7 days / details
  S_MENU,       // cities, units, settings, apps (hold the wheel)
  S_SETUP,      // no Wi-Fi yet: code + two lines
  S_SETTINGS,   // the settings page on the home Wi-Fi: code + address
  S_BOOT,       // no data yet: connecting, finding the city, loading
  S_NODATA,     // no data and the last try failed
};
enum Page : uint8_t { P_NOW, P_HOURLY, P_DAILY, P_DETAILS, PAGE_COUNT };
enum Status : uint8_t { ST_OK, ST_UPDATING, ST_FAILED };

#define UI_MAX_CITIES 3

struct UiState {
  Screen   screen = S_BOOT;
  uint8_t  page = P_NOW;
  // page change: the old page slides out while the new one slides in
  uint8_t  fromPage = P_NOW;
  int8_t   slideDir = 0;          // +1 new page comes up from below, -1 from above
  uint32_t slideAt = 0;
  uint32_t menuAt = 0;            // when the menu was opened (for the dim step)
  uint32_t menuClosedAt = 0;      // and when it was closed

  const Weather *wx = nullptr;
  char     city[UI_MAX_CITIES][24] = {{0}};   // display names, upper case
  uint8_t  cities = 0, cityIdx = 0;
  bool     fahrenheit = false;
  bool     clock12 = true;
  Status   status = ST_OK;
  uint32_t statusAt = 0;
  int16_t  nowMinutes = -1;       // local time at the place, for the hour labels

  uint8_t  menuIdx = 0;           // cities, then UNITS, SETTINGS, APPS

  // S_SETUP / S_SETTINGS / S_BOOT / S_NODATA
  char     line1[40] = {0}, line2[48] = {0}, line3[48] = {0};
  bool     qrDrawnByCaller = true;   // the firmware draws the real code on top

  int8_t   forceCond = -1;        // debug: show this weather on the now page
  int8_t   forceNight = -1;
};

// Draw the whole screen for time `ms`.
void uiRender(uint16_t *fb, const UiState &s, uint32_t ms);
// True while something on screen moves (icon frames, slide, dots).
bool uiAnimating(const UiState &s, uint32_t ms);
// Menu: how many items. The cities, then UNITS (s.cities), SETTINGS (s.cities + 1), APPS (s.cities + 2)
inline uint8_t uiMenuCount(const UiState &s) { return s.cities + 3; }

// Helpers the firmware uses too
uint8_t     uiCondOf(uint8_t wmo);
const char *uiCondName(uint8_t wmo, uint8_t cond, bool night);
void        uiColorOfWeather(const Weather &w, uint32_t ms, uint8_t *r, uint8_t *g, uint8_t *b);
