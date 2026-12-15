// ui.h - every screen of Focus, drawn into the 284 x 76 RGB565 buffer
//
// The look is the "Tide" design: a colour block that recedes like the tide,
// with giant digits knocked out of it. Red for focus, mint for a break,
// periwinkle for the long break. drawView() draws one whole frame from a View;
// it needs nothing from the board, so tools/preview.cpp can draw the same
// frames on a computer.
#pragma once
#include <stdint.h>

#define SW 284
#define SH 76

enum Screen : uint8_t {
  SCR_READY,      // set the length, PRESS TO START
  SCR_RUN,        // focus, break or long break, running or paused
  SCR_DONE,       // focus over: No.n
  SCR_BRKDONE,    // break over: next focus
  SCR_TODAY,      // today's tally
  SCR_SLEEP,      // going to sleep in n s
  SCR_OFF,        // black
  SCR_BATTERY,    // low battery, or charging
  SCR_SETUP,      // settings page: QR code and address
  SCR_WIFI,       // joining Wi-Fi / setting the clock
  SCR_APPS,       // APPS: press to update Focus or install another project
};

enum Phase : uint8_t { PH_FOCUS, PH_BREAK, PH_LONG };

struct View {
  Screen   screen = SCR_READY;
  Phase    phase = PH_FOCUS;
  uint32_t t = 0;               // ms, for blinking and the moving edge
  int      mins = 25;           // focus length (ready, break over)
  int      today = 0;           // pomodoros done today
  int      round = 1;           // this round, 1..rounds
  int      rounds = 4;          // rounds before the long break
  int32_t  remainMs = 0, totalMs = 1;
  bool     paused = false;
  uint32_t since = 0;           // ms since the done screen came up
  bool     nextLong = false;    // done screen: the long break comes next
  bool     ringing = false;
  int      battery = 100;
  bool     charging = false;
  int      sleepLeft = 10;      // s
  uint32_t tapLeft = 0;         // ms left of the "pressed" bar
  uint16_t hold = 0;            // long press, 0..1000
  uint32_t upLeft = 0, downLeft = 0;   // ms left of the lit chevron
  const char *line1 = "SINCE", *line2 = "POWER ON";   // today screen, bottom
  const char *msg1 = "", *msg2 = "";                  // setup / wifi screens
  bool     saved = false;       // setup: "SAVED" for a moment
};

void drawView(uint16_t *fb, const View &v);

// Pieces the sketch uses too
uint16_t rgb565(uint32_t hex);
int  smallWidth(const char *s);                       // px
void drawSmall(uint16_t *fb, const char *s, int x, int y, uint16_t col, bool right = false);

// Where the settings QR code goes on the setup screen
#define QR_X    4
#define QR_Y    4
#define QR_SIZE 68
