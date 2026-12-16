// Events.h - the sky calendar: eclipses, meteor showers, full and new Moons,
// oppositions and close pairs of planets, all worked out on JogDeck for the
// place. Plain C++ (no Arduino); times are Unix seconds, shown in the local
// time zone (TZ).
#pragma once
#include <stdint.h>

#include "Ui.h"

struct Event {
  double    t = 0;          // the moment that matters (peak, greatest, full)
  double    best = 0;       // the best time to look from here (0: as t)
  EventKind kind = EV_FULL;
  int16_t   idx = 0;        // eclipse or shower number
  int8_t    a = 0, b = 0;   // planets (BodyId)
  bool      visible = false;
  float     amount = 0;     // meteors an hour here; eclipse: fraction of the Sun covered / Moon in shadow
  float     sep = 0;        // conjunction: degrees apart
  double    from = 0, to = 0;   // seen from here: start and end
  float     alt = 0, az = 0;    // where to look at the best time
  bool      dawn = false;       // meteors: the good hours end at dawn
};

// Up to max coming events after now, soonest first. Takes about half a second on JogDeck.
int buildEvents(double now, double lat, double lon, Event *out, int max);
// Texts for the list (UI_EVENTS) and the details (UI_EVENT, page 0..pages-1)
void eventListView(const Event &e, double now, UiView &v);
int  eventDetailView(const Event &e, double now, int page, UiView &v);   // returns the number of pages
// The reminder screen: "IN 1 HOUR" / "TOMORROW"
void eventReminderView(const Event &e, double now, UiView &v);
// When to remind: the event's "best" time
double eventTime(const Event &e);
// A short name for the serial log
const char *eventName(const Event &e);
