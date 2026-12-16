// AgentLight drawing: every screen of the design ("A - ON AIR lightbox"),
// pixel by pixel, and its motion. Plain C++ (no Arduino), so
// tools/preview.cpp can run it on a computer.
//
// The sketch fills a UiView and calls uiDraw() for each frame. Times are
// millis(); one-off motions (the tick drawing in, the X blinking) count from
// UiSession::since, the moment the session entered its state.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum AgState : uint8_t {   // also the order of the list, most urgent first
  AG_WAITING,              // NEEDS YOU: it asks for permission
  AG_ERROR,                // the turn stopped with an error
  AG_WORKING,              // using a tool: EDIT src/main.cpp, RUN npm test
  AG_THINKING,             // working out what to do
  AG_DONE,                 // the turn finished (a few seconds, then idle)
  AG_IDLE,                 // waiting for the next prompt
};

enum UiScreen : uint8_t {
  UI_SESSION,    // one session, big: NEEDS YOU / THINKING / EDIT / DONE / ERROR / IDLE
  UI_IDLE,       // every agent idle: the clock, the last sessions, today's numbers
  UI_LIST,       // up to 4 sessions, one per row, waiting ones first
  UI_SETUP,      // SET UP: the phone code and the computer command
  UI_OFFLINE,    // nothing from the computer for a while
  UI_MENU,       // the long-press menu
  UI_WAIT_V2,    // version 2 (not used yet): NEEDS YOU with PRESS ALLOW / DOWN DENY
};

struct UiSession {
  AgState  state = AG_IDLE;
  bool     dismissed = false;  // the alert was pressed away (outline, no breathing)
  bool     codex = false;      // CODEX, otherwise CLAUDE
  char     project[40] = "";   // the project folder's name
  char     verb[8] = "";       // WORKING: EDIT, RUN, READ, FIND, WEB, TASK ...
  char     target[96] = "";    // WORKING: the file or command
  char     text[96] = "";      // THINKING: the task; WAITING: what it wants to do; ERROR: the summary
  uint32_t elapsed = 0;        // seconds this turn has taken
  int      files = -1;         // DONE: files changed (-1: not known)
  int      ctx = -1;           // context used, 0..100 (-1: not known)
  uint32_t since = 0;          // millis() when this state began
};

struct UiView {
  UiScreen screen = UI_SESSION;
  // ── UI_SESSION / UI_WAIT_V2 ──
  const UiSession *s = nullptr;
  // ── UI_LIST: the sessions in list order ──
  const UiSession *rows[4] = {};
  int   rowCount = 0, cursor = 0;
  // ── UI_IDLE ──
  bool  haveTime = false;
  int   hh = 0, mm = 0;
  char  date[16] = "";         // "TUE 16 DEC"
  struct Recent {              // the sessions heard from last, newest first
    char     project[40];
    AgState  result;           // DONE or ERROR (how the last turn ended), else IDLE
    uint32_t ageSec;           // since that
  } recent[3] = {};
  int   recentCount = 0;
  int   doneToday = 0;
  uint32_t agentSecToday = 0;  // time the agents worked today
  uint32_t longestSecToday = 0;
  bool  quiet = false;         // quiet hours now: the moon
  // ── UI_SETUP ──
  char  title[16] = "SET UP";
  char  line1[40] = "1  Scan with your phone";
  char  line2[40] = "2  On your computer run:";
  char  command[40] = "";      // amber, in the code font
  // (the sketch draws the QR code itself, in the white square at 208, 0)
  // ── UI_OFFLINE ──
  char  headline[16] = "OFFLINE";
  char  message[40] = "Waiting for your computer";
  char  lastSeen[24] = "";     // "last seen 14:02"
  char  wifi[24] = "WI-FI OK";
  // ── UI_MENU ──
  const char *const *items = nullptr;
  const char *const *values = nullptr;   // "" for none
  int   itemCount = 0, sel = 0;
};

// Draw the whole screen into fb (284 x 76 RGB565).
void uiDraw(uint16_t *fb, const UiView &v, uint32_t now);

// "04:12" (minutes:seconds), or "1h45" after 100 minutes
void uiClock(char *out, size_t n, uint32_t seconds);
