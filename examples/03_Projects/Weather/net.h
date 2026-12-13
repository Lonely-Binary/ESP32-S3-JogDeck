// net.h - fetch the weather from Open-Meteo (free, no key) in the background.
//
// The screen keeps moving while a request is under way: requests run in a
// task of their own, and the sketch picks the answer up with netResult().
#pragma once
#include <Arduino.h>
#include "ui.h"

struct Place {
  char  query[48] = {0};   // what was typed on the settings page
  char  name[24] = {0};    // what the screen shows, upper case, ASCII
  float lat = 0, lon = 0;
  bool  known = false;     // lat / lon found
};

struct NetResult {
  int8_t  city = -1;
  bool    ok = false;
  bool    placeFound = false;   // the place was looked up in this request
  Place   place;
  Weather wx;
  char    error[32] = {0};      // e.g. "CITY NOT FOUND", for the screen
};

void netBegin();
// Ask for the weather of `place` (it is looked up first if not known yet).
// Returns false while another request is still running.
bool netRequest(int8_t city, const Place &place);
bool netBusy();
// The finished request, once. False while there is none.
bool netResult(NetResult &out);
// Debug: make the next request fail
void netFailNext();
