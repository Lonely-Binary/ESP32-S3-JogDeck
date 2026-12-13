// FlipClock drawing: the split-flap cards and the info row.
// Plain C++ (no Arduino), so tools/preview.cpp can run it on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define UI_W 284
#define UI_H 76
#define BLANK 10                     // a card with no digit

struct FlipTiming {
  uint16_t flipMs = 420;             // one flip, landing bounce included
  uint16_t staggerMs = 70;           // between cards that change together
  uint16_t riffleMs = 150;           // each step while riffling to a far digit
  float    fallPart = 0.80f;         // share of flipMs until the flap lands
  float    fallPower = 1.2f;         // 1 = steady speed, 2 = like a dropped flap
  float    bounceDeg = 11.0f;        // how far the flap jumps back after landing
  float    eye = 8.0f;               // viewer distance in half-card heights (perspective)
};

class FlipUi {
 public:
  // alloc: where the cards go (PSRAM on the board). Returns false if out of memory.
  bool begin(void *(*alloc)(size_t));

  // Six cards (HH MM SS) or four (HH MM). Changing it redraws without flipping.
  void setSeconds(bool on);
  bool seconds() const { return _six; }

  // The digits to show (BLANK for none), left to right. Cards that differ
  // flip, right-most first. riffle: step through every digit in between
  // (on a time-zone change), wrap = the highest digit + 1 of each card.
  void show(const uint8_t *digits, uint32_t now, bool riffle = false, const uint8_t *wrap = nullptr);
  // Jump there at once, no animation
  void set(const uint8_t *digits);

  // The info row: left and right text. A change rolls the new text in.
  // accent: how many characters at the start of the left text are coloured.
  void info(const char *left, const char *right, uint32_t now, uint8_t accentLeft = 0, uint8_t dimRightFrom = 255);
  // Pager dots in the middle of the info row (count 0 = none)
  void dots(uint8_t count, uint8_t current) { _dotCount = count; _dotCur = current; }

  // Draw a whole frame. Returns true while something still moves.
  bool render(uint16_t *fb, uint32_t now);
  bool busy(uint32_t now) const;
  // How many flaps have landed since the last call
  uint8_t landed() { uint8_t n = _landed; _landed = 0; return n; }

  FlipTiming timing;
  // Freeze the animation clock (serial debug: pick an exact moment)
  bool freeze = false;
  uint32_t frozenAt = 0;

 private:
  struct Card {
    uint8_t cur = BLANK, to = BLANK, target = BLANK, wrap = 10;
    bool    flipping = false, riffle = false, last = true;
    uint32_t start = 0;
    uint16_t dur = 0;
    float   fallPart = 0.8f;
  };
  struct Size { int w, h, hinge; uint16_t *face[11]; uint8_t *mask; };

  bool  buildSize(Size &s, int w, int h, const uint8_t *digits, void *(*alloc)(size_t));
  void  startFlip(int i, uint32_t at);
  float angle(const Card &c, uint32_t now, bool &done) const;
  void  drawCard(uint16_t *fb, int i, uint32_t now);
  void  blit(uint16_t *fb, const Size &s, const uint16_t *face, int x, int y, int r0, int r1, float shade,
              float shadowY = -1, float shadow = 0) const;
  void  drawFlap(uint16_t *fb, const Size &s, const uint16_t *face, bool top, float deg, int x, int y) const;
  void  drawInfo(uint16_t *fb, uint32_t now);

  Size    _small{}, _large{};
  Card    _card[6];
  bool    _six = true;
  uint8_t _landed = 0;

  char     _left[48] = "", _right[48] = "", _oldLeft[48] = "", _oldRight[48] = "";
  uint8_t  _accent = 0, _oldAccent = 0, _dimFrom = 255, _oldDimFrom = 255;
  uint32_t _leftAt = 0, _rightAt = 0;
  uint8_t  _dotCount = 0, _dotCur = 0;
};

// Text helpers for the info row font
int  uiTextWidth(const char *s);
void uiText(uint16_t *fb, int x, int y, const char *s, uint16_t color, int clipTop = 0, int clipBottom = UI_H,
            uint8_t alpha = 255, int accentChars = 0, uint16_t accent = 0, int dimFrom = 255, uint16_t dim = 0);

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
