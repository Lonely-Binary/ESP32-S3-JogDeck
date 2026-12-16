// Cosmos drawing: every screen of the design (direction B "Planetarium",
// 284 x 76), pixel by pixel. Plain C++ (no Arduino), so tools/preview.cpp can
// run it on a computer.
//
// The sketch fills a UiView and calls uiDraw() every frame. The orrery and the
// sky are worked out here from the time and the place (Astro.cpp, Stars.h);
// everything else comes in as ready-made text.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen : uint8_t {
  UI_ORRERY,      // 1 the clock: the solar system in 3D, the time, Unix time, the age of the universe
  UI_SKY,         // 2 the sky panorama for the place and time
  UI_CARD,        // 3 a planet card: the cover or one of its facts
  UI_QUIZ,        //   a question, the answer being chosen
  UI_QUIZ_RESULT, //   CORRECT! / NOT QUITE
  UI_EVENTS,      // 4 the list of coming events, one at a time
  UI_EVENT,       //   one event's details
  UI_REMINDER,    //   an event in 1 hour / tomorrow
  UI_MENU,        // the long-press menu (a carousel of icons)
  UI_WELCOME,     // first use: scan to set the city (the sketch draws the code)
  UI_MESSAGE,     // a plain message (no clock yet, settings address ...)
};

enum OrreryMode : uint8_t { ORB_TODAY, ORB_BIRTHDAY };

// The kinds of event (and their pictures)
enum EventKind : uint8_t { EV_SOLAR, EV_LUNAR, EV_METEOR, EV_FULL, EV_NEW, EV_OPPOSITION, EV_CONJUNCTION };

struct UiView {
  UiScreen screen = UI_MESSAGE;
  double   now = 0;             // Unix time shown (the orrery's date, the sky's time)
  // ── clock (and the planets on a birthday) ──
  OrreryMode orb = ORB_TODAY;
  int      speed = 2;           // how fast the planets run: 0 still (today's real places) .. 4
  char     date1[16] = "";      // "14:56:22"; birthday: "JUL 21"
  char     date2[24] = "";      // "WED 16 DEC 2026"; birthday: "1990"
  char     line3[24] = "";      // empty: Unix time; else shown instead ("SPEED 3 / 4", "YOUR BIRTHDAY")
  char     line4[24] = "";      // birthday: "13,297 DAYS AGO"
  // ── sky ──
  double   lat = 0, lon = 0;
  float    heading = 180;       // degrees, the middle of the screen
  int      layer = 1;           // 0 stars only, 1 + constellation lines and names, 2 + bright star names
  bool     panning = false;     // the wheel is turning the view: no caption scroll restart
  // ── card / quiz ──
  int      body = 7;            // BodyId shown
  int      page = 0;            // 0 the cover, 1.. the facts
  int      pages = 10;
  char     cardIndex[8] = "";   // "7/11"
  char     factLabel[24] = "";  // "DIAMETER"
  char     factBig[24] = "";    // "139,820 KM"
  char     factSub[40] = "";    // "11 \xC3\x97 EARTH"
  float    earthDot = 0;        // the size picture: Earth's radius in pixels (0: none)
  const char *blurb = "";       // the cover's sentence
  char     question[64] = "";   // quiz
  char     answer[24] = "";     // the choice shown
  int      answerBody = -1;     // its picture (BodyId), -1 none
  char     answerIndex[8] = ""; // "2 / 4"
  int      streak = 0;
  bool     correct = false;     // quiz result
  char     resultLine[40] = ""; // "IT'S SATURN \xC2\xB7 274 MOONS"
  uint32_t resultAt = 0;        // millis() when the result came (the confetti)
  // ── events ──
  EventKind evKind = EV_METEOR;
  int      evPlanet = 0;        // for oppositions: its picture (BodyId)
  int      evMoonPhase = 0;     // for full/new moon: 0..7
  char     evTop[32] = "";      // "JAN 4 \xC2\xB7 BEFORE DAWN"
  char     evName[24] = "";     // "Quadrantids"
  char     evLine[40] = "";     // "VISIBLE \xC2\xB7 ~25 / HR"
  uint8_t  evTone = 0;          // evLine: 0 green (visible), 1 lavender (not from here), 2 amber
  char     evIn[8] = "IN";      // the countdown on the right
  char     evNum[8] = "";       // "18"
  char     evUnit[8] = "";      // "DAYS"
  int      evIndex = 0, evCount = 0;
  // details: a heading, the name, and two lines (label + text); pages
  char     dLabel[32] = "";     // "METEOR SHOWER"
  char     dKey1[12] = "", dText1[40] = "";   // "WHEN", "JAN 4 \xC2\xB7 02:00\xE2\x80\x93" "DAWN"
  uint8_t  dTone1 = 0;          // 0 white, 1 amber
  char     dText2[40] = "";     // "SHORT, SHARP PEAK"
  float    radiantAz = 45, radiantAlt = 40;   // the meteor picture
  int      dPage = 0, dPages = 1;
  // ── menu ──
  int      item = 0, itemCount = 8;
  const char *itemName = "";    // "Orrery"
  char     itemSub[32] = "";    // "PLANETS IN MOTION", "SOUND \xC2\xB7 MID"
  // ── messages ──
  char     big[32] = "";
  char     line1[48] = "", line2[48] = "";
  char     corner[24] = "";     // the sky's "S 180\xC2\xB0" is worked out here; this is for messages
  bool     qrSpace = false;     // leave the right 76 x 76 for the code
};

// Draw the whole screen. Returns true while something moves (keep drawing often).
bool uiDraw(uint16_t *fb, const UiView &v, uint32_t ms);

// Sky helpers for the sketch: the compass name for a heading ("SE"), and what is
// in the middle of the view (for the serial debug)
const char *uiCompass(float heading);
// Width of a text in the small bold font (for cutting lines to fit)
int uiTextW12(const char *s);
