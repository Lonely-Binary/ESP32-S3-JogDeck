// ui.h - every screen of Control, drawn into a 284 x 76 RGB565 buffer.
//
// Plain C++ with no Arduino in it, so the same code can also be built on a
// computer to save each screen as a picture.
#pragma once
#include <stdint.h>

#define UI_W 284
#define UI_H 76

// ── What the fonts and icons in assets.h are made of ────────────────────────
struct UiGlyph { uint16_t cp; uint8_t w, h; int8_t x, y; uint16_t adv4; uint32_t off; };
struct UiKern  { uint16_t a, b; int8_t k4; };
struct UiFont  { uint8_t lineH, baseline, count; const UiGlyph *g; const uint8_t *bits;
                 const UiKern *kern; uint16_t nKern; };
struct UiIcon  { uint8_t w, h; const uint8_t *bits; };

// ── The modes ────────────────────────────────────────────────────────────────
enum Mode : uint8_t { M_VOLUME, M_MEDIA, M_SCROLL, M_TIMELINE, M_SLIDES, MODE_COUNT };

// The picker's cards: the modes, then APPS (update this program, or install another, over Wi-Fi)
#define PICK_APPS  MODE_COUNT
#define PICK_COUNT (MODE_COUNT + 1)

// What the screen is showing
enum Screen : uint8_t {
  S_MODE,       // a mode, waiting for the wheel
  S_PICKER,     // choosing a mode
  S_LINKED,     // just connected (USB or Bluetooth)
  S_PAIRING,    // Bluetooth, waiting for a computer
  S_OFFLINE,    // nothing connected
  S_LOWBATT,    // the battery is nearly empty
  S_STANDBY,    // left alone: dark, a hint of colour
  S_SETUP,      // the settings page is open; the sketch draws the QR code at x 209
};

// The last thing the wheel did, for the animation
enum Act : uint8_t { A_NONE, A_UP, A_DOWN, A_PRESS, A_ENTER };

enum Link : uint8_t { L_NONE, L_USB, L_BLE };

struct UiState {
  Screen   screen = S_OFFLINE;
  uint8_t  mode = M_VOLUME;
  Link     link = L_NONE;
  bool     bleMode = false;        // using Bluetooth rather than USB
  bool     bonded = false;         // a computer paired before: it will reconnect by itself

  // the feedback animation
  Act      act = A_NONE;
  uint32_t actAt = 0;              // when it started
  uint16_t streak = 0;             // how many of the same, one after another
  float    actFrom = 208;          // where the colour block was when it started
  uint32_t lastActAt = 0;

  // the mode picker
  uint8_t  pick = 0;               // the card under the cursor: a mode, or PICK_APPS
  float    pickFrom = 0, pickTo = 0;
  uint32_t pickAt = 0;

  uint32_t screenAt = 0;           // when this screen came up

  const char *setup1 = "", *setup2 = "";   // what the settings page says to do

  int8_t   battery = -1;           // percent, -1 = not known
  bool     charging = false;
};

// Draw one frame. now is milliseconds. Returns true while something moves.
bool uiRender(uint16_t *fb, UiState &s, uint32_t now);

// Where things are now, so a new push can carry on from there
float uiSlabLeft(const UiState &s, uint32_t now);   // the colour block's left edge
float uiPickPos(const UiState &s, uint32_t now);    // the picker's row of cards
