// Types.h - what SkySpotter knows about each aircraft type, by its ICAO type
// code ("A333", "B738", "DH8D"). Written by hand: the full name, the class
// (which shape and which stats bar), typical seats, range, the year of the
// first flight and one line about it. Unknown codes get a class from the
// ADS-B category ("A5" heavy, "A7" helicopter...) and the code as their name.
#pragma once
#include <stdint.h>

#include "Ui.h"

struct TypeInfo {
  const char *code;      // ICAO type code
  const char *shortName; // for the list and stats: "A330-300", "737-800", "DASH 8"
  const char *name;      // "AIRBUS A330-300"
  uint8_t     cls;       // UiClass
  uint16_t    seats;     // typical seats (0 = not given)
  uint16_t    rangeKm;   // typical range
  uint16_t    first;     // year of the first flight
  const char *fun;       // one line, about 30 letters at most
  bool        rare;      // a "RARE SPOT" alert
};

// The entry for a code, or nullptr
const TypeInfo *typeFind(const char *code);
// The class of a plane: from its type, its ADS-B category ("A3", "A7", ...) and
// whether its operator flies cargo
uint8_t typeClass(const char *code, const char *category, const char *callsign);
// A cargo airline's callsign ("FDX123", "GTI8")
bool cargoOperator(const char *callsign);
// A rescue or air ambulance callsign ("RSCU22", "HEMS2", "CARE1")
bool rescueCallsign(const char *callsign);
