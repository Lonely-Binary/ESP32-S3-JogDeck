// Types.cpp - the type table. Seats and range are typical figures for the
// common layout (airlines differ); add a line to TYPES to teach it a new type.
#include "Types.h"

#include <ctype.h>
#include <string.h>

// code, short, name, class, seats, range km, first flight, one line, rare
static const TypeInfo TYPES[] = {
  // ── Airbus narrowbodies ──
  {"A318", "A318", "AIRBUS A318", CL_NARROW, 107, 5750, 2002, "Smallest of the A320 family", false},
  {"A319", "A319", "AIRBUS A319", CL_NARROW, 140, 6900, 1995, "A shortened A320", false},
  {"A320", "A320", "AIRBUS A320", CL_NARROW, 170, 6100, 1987, "First fly-by-wire airliner", false},
  {"A321", "A321", "AIRBUS A321", CL_NARROW, 200, 5900, 1993, "The stretched A320", false},
  {"A19N", "A319NEO", "AIRBUS A319NEO", CL_NARROW, 140, 6850, 2017, "New engines on a short A320", false},
  {"A20N", "A320NEO", "AIRBUS A320NEO", CL_NARROW, 180, 6300, 2014, "Big new fans that save fuel", false},
  {"A21N", "A321NEO", "AIRBUS A321NEO", CL_NARROW, 200, 7400, 2016, "Long legs for a single aisle", false},
  {"BCS1", "A220-100", "AIRBUS A220-100", CL_NARROW, 120, 6390, 2013, "Born as the Bombardier CS100", false},
  {"BCS3", "A220-300", "AIRBUS A220-300", CL_NARROW, 145, 6300, 2015, "Born as the Bombardier CS300", false},
  // ── Boeing narrowbodies ──
  {"B712", "717", "BOEING 717", CL_NARROW, 110, 3800, 1998, "The last of the DC-9 line", false},
  {"B733", "737-300", "BOEING 737-300", CL_NARROW, 140, 4200, 1984, "The first 737 Classic", false},
  {"B734", "737-400", "BOEING 737-400", CL_NARROW, 160, 4000, 1988, "A stretched 737 Classic", false},
  {"B737", "737-700", "BOEING 737-700", CL_NARROW, 140, 6300, 1997, "A Next Generation 737", false},
  {"B738", "737-800", "BOEING 737-800", CL_NARROW, 180, 5400, 1997, "The best-selling 737 NG", false},
  {"B739", "737-900", "BOEING 737-900", CL_NARROW, 190, 5000, 2000, "The longest 737 NG", false},
  {"B38M", "737 MAX 8", "BOEING 737 MAX 8", CL_NARROW, 180, 6500, 2016, "Split-tip winglets", false},
  {"B39M", "737 MAX 9", "BOEING 737 MAX 9", CL_NARROW, 190, 6100, 2017, "A stretched 737 MAX", false},
  {"B752", "757-200", "BOEING 757-200", CL_NARROW, 200, 7200, 1982, "A long, slender single aisle", false},
  // ── Regional jets ──
  {"E170", "E170", "EMBRAER E170", CL_NARROW, 72, 3900, 2002, "Four seats in every row", false},
  {"E75L", "E175", "EMBRAER E175", CL_NARROW, 76, 4000, 2003, "Four seats in every row", false},
  {"E190", "E190", "EMBRAER E190", CL_NARROW, 100, 4500, 2004, "No middle seats at all", false},
  {"E195", "E195", "EMBRAER E195", CL_NARROW, 120, 4200, 2004, "No middle seats at all", false},
  {"E290", "E190-E2", "EMBRAER E190-E2", CL_NARROW, 104, 5300, 2016, "Quiet geared-fan engines", false},
  {"CRJ9", "CRJ900", "BOMBARDIER CRJ900", CL_NARROW, 90, 2900, 2001, "A stretched business-jet design", false},
  {"F100", "FOKKER 100", "FOKKER 100", CL_NARROW, 100, 3100, 1986, "A Dutch jet from the 1980s", false},
  {"F70", "FOKKER 70", "FOKKER 70", CL_NARROW, 80, 3400, 1993, "A shortened Fokker 100", false},
  // ── Widebodies ──
  {"A332", "A330-200", "AIRBUS A330-200", CL_WIDE, 250, 13400, 1997, "Crosses oceans on two engines", false},
  {"A333", "A330-300", "AIRBUS A330-300", CL_WIDE, 277, 11750, 1992, "Crosses oceans on two engines", false},
  {"A339", "A330-900", "AIRBUS A330-900", CL_WIDE, 290, 13300, 2017, "The A330neo", false},
  {"A343", "A340-300", "AIRBUS A340-300", CL_WIDE, 290, 13500, 1991, "Four engines for long hauls", false},
  {"A346", "A340-600", "AIRBUS A340-600", CL_WIDE, 340, 14450, 2001, "Once the longest airliner", false},
  {"A359", "A350-900", "AIRBUS A350-900", CL_WIDE, 315, 15000, 2013, "Built mostly of carbon fibre", false},
  {"A35K", "A350-1000", "AIRBUS A350-1000", CL_WIDE, 360, 16100, 2016, "The longest Airbus twin", false},
  {"B763", "767-300", "BOEING 767-300", CL_WIDE, 250, 11000, 1986, "Opened twin-engine ocean flying", false},
  {"B772", "777-200", "BOEING 777-200", CL_WIDE, 310, 9700, 1994, "First airliner designed on screen", false},
  {"B77L", "777-200LR", "BOEING 777-200LR", CL_WIDE, 300, 15800, 2005, "Once the longest-range airliner", false},
  {"B77W", "777-300ER", "BOEING 777-300ER", CL_WIDE, 370, 13650, 2003, "The most powerful jet engines", false},
  {"B788", "787-8", "BOEING 787-8", CL_WIDE, 240, 13500, 2009, "Half its body is carbon fibre", false},
  {"B789", "787-9", "BOEING 787-9", CL_WIDE, 290, 14000, 2013, "Flies Perth to London nonstop", false},
  {"B78X", "787-10", "BOEING 787-10", CL_WIDE, 330, 11900, 2017, "The longest 787", false},
  // ── The biggest ──
  {"A388", "A380", "AIRBUS A380", CL_SUPER, 500, 15000, 2005, "Largest airliner flying", true},
  {"B744", "747-400", "BOEING 747-400", CL_SUPER, 410, 13450, 1988, "The Queen of the Skies", true},
  {"B748", "747-8", "BOEING 747-8", CL_SUPER, 410, 14300, 2010, "The longest airliner flying", true},
  // ── Cargo specials ──
  {"A124", "AN-124", "ANTONOV AN-124", CL_CARGO, 0, 4800, 1982, "Carries trains and turbines", true},
  {"A3ST", "BELUGA", "AIRBUS BELUGA", CL_CARGO, 0, 2700, 1994, "Carries wings inside its belly", true},
  {"A337", "BELUGA XL", "AIRBUS BELUGA XL", CL_CARGO, 0, 4000, 2018, "A whale-faced wing carrier", true},
  {"BLCF", "DREAMLIFTER", "BOEING DREAMLIFTER", CL_CARGO, 0, 7800, 2006, "Flies 787 parts across oceans", true},
  // ── Military ──
  {"C130", "C-130", "LOCKHEED C-130 HERCULES", CL_PROP, 92, 3800, 1954, "Built since the 1950s", true},
  {"C30J", "C-130J", "LOCKHEED C-130J HERCULES", CL_PROP, 92, 3300, 1996, "The modern Hercules", true},
  {"C17", "C-17", "BOEING C-17 GLOBEMASTER", CL_CARGO, 0, 4500, 1991, "Lands on short dirt strips", true},
  {"A400", "A400M", "AIRBUS A400M ATLAS", CL_PROP, 116, 3300, 2009, "Propellers that turn both ways", true},
  {"P8", "P-8", "BOEING P-8 POSEIDON", CL_NARROW, 0, 2200, 2009, "A 737 that hunts submarines", true},
  {"E737", "WEDGETAIL", "BOEING E-7 WEDGETAIL", CL_NARROW, 0, 6500, 2004, "A 737 with a radar on its back", true},
  {"K35R", "KC-135", "BOEING KC-135", CL_WIDE, 0, 2400, 1956, "A flying fuel station", true},
  // ── Turboprops ──
  {"AT43", "ATR 42", "ATR 42-300", CL_PROP, 48, 1300, 1984, "A small regional turboprop", false},
  {"AT45", "ATR 42-500", "ATR 42-500", CL_PROP, 48, 1300, 1994, "A small regional turboprop", false},
  {"AT72", "ATR 72", "ATR 72", CL_PROP, 70, 1500, 1988, "Turboprop that sips fuel", false},
  {"AT75", "ATR 72-500", "ATR 72-500", CL_PROP, 70, 1500, 1996, "Turboprop that sips fuel", false},
  {"AT76", "ATR 72-600", "ATR 72-600", CL_PROP, 72, 1500, 2009, "Turboprop that sips fuel", false},
  {"DH8A", "DASH 8", "DASH 8-100", CL_PROP, 37, 1900, 1983, "Built for short runways", false},
  {"DH8B", "DASH 8", "DASH 8-200", CL_PROP, 37, 1800, 1994, "Built for short runways", false},
  {"DH8C", "DASH 8", "DASH 8-300", CL_PROP, 50, 1700, 1987, "A stretched Dash 8", false},
  {"DH8D", "DASH 8", "DASH 8-400", CL_PROP, 78, 2000, 1998, "One of the fastest turboprops", false},
  {"SF34", "SAAB 340", "SAAB 340", CL_PROP, 34, 1700, 1983, "A regional workhorse", false},
  {"SB20", "SAAB 2000", "SAAB 2000", CL_PROP, 50, 2800, 1992, "Nearly as fast as a jet", false},
  {"E120", "BRASILIA", "EMBRAER EMB 120", CL_PROP, 30, 1500, 1983, "A Brazilian commuter classic", false},
  {"JS32", "JETSTREAM", "BAE JETSTREAM 32", CL_PROP, 19, 1200, 1980, "A small commuter airliner", false},
  {"B190", "BEECH 1900", "BEECHCRAFT 1900", CL_PROP, 19, 1300, 1982, "Every seat is a window seat", false},
  {"SW4", "METRO", "FAIRCHILD METRO", CL_PROP, 19, 2100, 1969, "A long, thin commuter", false},
  {"B350", "KING AIR", "BEECHCRAFT KING AIR 350", CL_PROP, 9, 3300, 1988, "Flown by flying doctors", false},
  {"BE20", "KING AIR", "BEECHCRAFT KING AIR 200", CL_PROP, 8, 3000, 1972, "Flown by flying doctors", false},
  {"PC12", "PC-12", "PILATUS PC-12", CL_PROP, 9, 3400, 1991, "One engine, flies anywhere", false},
  {"C208", "CARAVAN", "CESSNA 208 CARAVAN", CL_PROP, 12, 1700, 1982, "A flying utility van", false},
  {"DHC6", "TWIN OTTER", "DHC-6 TWIN OTTER", CL_PROP, 19, 1400, 1965, "Flies on wheels, skis or floats", false},
  // ── Business jets ──
  {"GLF6", "G650", "GULFSTREAM G650", CL_BIZ, 14, 13000, 2009, "Close to the speed of sound", false},
  {"GLF5", "G550", "GULFSTREAM G550", CL_BIZ, 14, 12500, 2002, "A long-range business jet", false},
  {"GLEX", "GLOBAL", "BOMBARDIER GLOBAL EXPRESS", CL_BIZ, 14, 11000, 1996, "Crosses oceans with 14 seats", false},
  {"CL35", "CL350", "BOMBARDIER CHALLENGER 350", CL_BIZ, 9, 5900, 2013, "A busy charter jet", false},
  {"CL60", "CL604", "BOMBARDIER CHALLENGER 604", CL_BIZ, 10, 7500, 1995, "A wide-cabin business jet", false},
  {"C56X", "CITATION", "CESSNA CITATION EXCEL", CL_BIZ, 8, 3400, 1996, "A popular mid-size jet", false},
  {"C68A", "LATITUDE", "CESSNA CITATION LATITUDE", CL_BIZ, 9, 5300, 2014, "A flat floor you can stand on", false},
  {"C525", "CITATIONJET", "CESSNA CITATIONJET", CL_BIZ, 6, 2400, 1991, "A small personal jet", false},
  {"E55P", "PHENOM 300", "EMBRAER PHENOM 300", CL_BIZ, 8, 3600, 2008, "Best-selling light jet", false},
  {"PC24", "PC-24", "PILATUS PC-24", CL_BIZ, 8, 3600, 2015, "A jet that lands on gravel", false},
  {"LJ45", "LEARJET 45", "LEARJET 45", CL_BIZ, 8, 3700, 1995, "A classic name in business jets", false},
  {"FA7X", "FALCON 7X", "DASSAULT FALCON 7X", CL_BIZ, 14, 11000, 2005, "Three engines, long range", false},
  // ── Light aircraft ──
  {"C152", "CESSNA 152", "CESSNA 152", CL_LIGHT, 2, 700, 1977, "A classic first trainer", false},
  {"C172", "CESSNA 172", "CESSNA 172 SKYHAWK", CL_LIGHT, 4, 1200, 1955, "The most-built aircraft ever", false},
  {"C182", "CESSNA 182", "CESSNA 182 SKYLANE", CL_LIGHT, 4, 1700, 1956, "A 172 with more power", false},
  {"C206", "CESSNA 206", "CESSNA 206", CL_LIGHT, 6, 1300, 1962, "A bush plane with six seats", false},
  {"C210", "CESSNA 210", "CESSNA 210 CENTURION", CL_LIGHT, 6, 1500, 1957, "Its wheels fold away", false},
  {"P28A", "CHEROKEE", "PIPER PA-28 CHEROKEE", CL_LIGHT, 4, 1000, 1960, "A flying-school favourite", false},
  {"P28R", "ARROW", "PIPER PA-28R ARROW", CL_LIGHT, 4, 1500, 1967, "A Cherokee with folding wheels", false},
  {"PA44", "SEMINOLE", "PIPER PA-44 SEMINOLE", CL_LIGHT, 4, 1300, 1976, "A twin for training pilots", false},
  {"SR22", "CIRRUS SR22", "CIRRUS SR22", CL_LIGHT, 4, 1900, 2000, "Carries its own parachute", false},
  {"SR20", "CIRRUS SR20", "CIRRUS SR20", CL_LIGHT, 4, 1300, 1995, "Carries its own parachute", false},
  {"DA40", "DA40", "DIAMOND DA40", CL_LIGHT, 4, 1300, 1997, "Made of composites", false},
  {"DA42", "DA42", "DIAMOND DA42", CL_LIGHT, 4, 1700, 2002, "A twin that burns diesel", false},
  {"BE36", "BONANZA", "BEECHCRAFT BONANZA", CL_LIGHT, 6, 1500, 1945, "Built since the 1940s", false},
  {"TAMP", "TAMPICO", "SOCATA TAMPICO", CL_LIGHT, 4, 800, 1979, "A French club trainer", false},
  {"J3", "CUB", "PIPER J-3 CUB", CL_LIGHT, 2, 350, 1938, "A yellow classic from 1938", false},
  // ── Helicopters ──
  {"R22", "R22", "ROBINSON R22", CL_HELI, 2, 380, 1975, "A tiny two-seat trainer", false},
  {"R44", "R44", "ROBINSON R44", CL_HELI, 4, 560, 1990, "A best-selling light helicopter", false},
  {"R66", "R66", "ROBINSON R66", CL_HELI, 5, 650, 2007, "Robinson's turbine helicopter", false},
  {"B06", "JETRANGER", "BELL 206 JETRANGER", CL_HELI, 4, 690, 1966, "A news and tour classic", false},
  {"B407", "BELL 407", "BELL 407", CL_HELI, 6, 610, 1995, "A four-blade JetRanger cousin", false},
  {"B412", "BELL 412", "BELL 412", CL_HELI, 13, 750, 1979, "A rescue and utility workhorse", false},
  {"AS50", "H125", "AIRBUS H125", CL_HELI, 6, 630, 1974, "Has landed on Mount Everest", false},
  {"EC20", "H120", "AIRBUS H120", CL_HELI, 4, 700, 1995, "A light training helicopter", false},
  {"EC30", "H130", "AIRBUS H130", CL_HELI, 7, 610, 1999, "Big windows for sightseeing", false},
  {"EC35", "H135", "AIRBUS H135", CL_HELI, 7, 630, 1994, "Often an air ambulance", false},
  {"EC45", "H145", "AIRBUS H145", CL_HELI, 9, 680, 1999, "Rescue and police favourite", false},
  {"A139", "AW139", "AGUSTAWESTLAND AW139", CL_HELI, 15, 1060, 2001, "Workhorse of rescue crews", false},
  {"A169", "AW169", "LEONARDO AW169", CL_HELI, 10, 820, 2012, "A modern rescue helicopter", false},
  {"S76", "S-76", "SIKORSKY S-76", CL_HELI, 12, 830, 1977, "Flies crews to oil rigs", false},
  {"S92", "S-92", "SIKORSKY S-92", CL_HELI, 19, 1000, 1998, "A heavy search and rescue type", false},
  {"H60", "BLACK HAWK", "SIKORSKY BLACK HAWK", CL_HELI, 11, 590, 1974, "A military utility helicopter", true},
};
static const int TYPE_COUNT = sizeof(TYPES) / sizeof(TYPES[0]);

const TypeInfo *typeFind(const char *code) {
  if (!code || !code[0]) return nullptr;
  for (int i = 0; i < TYPE_COUNT; i++)
    if (!strcmp(TYPES[i].code, code)) return &TYPES[i];
  return nullptr;
}

static bool starts(const char *s, const char *p) { return !strncmp(s, p, strlen(p)); }

bool cargoOperator(const char *cs) {
  static const char *ops[] = {"FDX", "UPS", "GTI", "CLX", "CKS", "ABW", "BCS", "DHK", "DHX", "BOX", "ABR",
                              "NCA", "CKK", "CAO", "TAY", "AHK", "QFA7", "SQC"};
  if (!cs) return false;
  for (const char *o : ops)
    if (starts(cs, o) && isdigit((uint8_t)cs[strlen(o)])) return true;
  return false;
}

bool rescueCallsign(const char *cs) {
  static const char *p[] = {"RSCU", "HEMS", "CARE", "LIFE", "AMBL", "RESQ", "MEDV", "HELIMED"};
  if (!cs) return false;
  for (const char *o : p)
    if (starts(cs, o)) return true;
  return false;
}

uint8_t typeClass(const char *code, const char *category, const char *cs) {
  const TypeInfo *t = typeFind(code);
  uint8_t c;
  if (t) c = t->cls;
  else if (category && category[0] == 'A' && category[1] == '7') c = CL_HELI;
  else if (category && category[0] == 'A' && category[1] == '5') c = CL_WIDE;
  else if (category && category[0] == 'A' && category[1] == '1') c = CL_LIGHT;
  else if (category && category[0] == 'B') c = CL_LIGHT;              // gliders, balloons, ultralights
  else if (category && category[0] == 'A' && category[1] == '2') {
    // small: business jets or turboprops, by the code
    static const char *jets[] = {"C5", "C6", "C7", "GL", "CL", "LJ", "FA", "E5", "HA4", "PRM", "H25"};
    c = CL_PROP;
    for (const char *j : jets)
      if (code && starts(code, j)) c = CL_BIZ;
  } else if (code && (starts(code, "B74") || starts(code, "A38"))) c = CL_SUPER;
  else if (code && (starts(code, "B77") || starts(code, "B78") || starts(code, "B76") || starts(code, "A33") ||
                    starts(code, "A34") || starts(code, "A35") || starts(code, "MD11")))
    c = CL_WIDE;
  else c = CL_NARROW;
  if (cargoOperator(cs) && (c == CL_NARROW || c == CL_WIDE || c == CL_SUPER)) c = CL_CARGO;
  return c;
}
