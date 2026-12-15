// ui.cpp - the "Tide" screens. See ui.h.
#include "ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "assets.h"

// ── Layout (from the design's spec table) ───────────────────────────────────
#define BW       216    // the block at full time
#define COL_X    222    // right column, labels right-aligned to COL_R
#define COL_R    280
#define PAD      4
#define DIG_TOP  6
#define DIG_H    64
#define BASE     (DIG_TOP + BIG_ASCENT)     // baseline of the big digits
#define LBL1     6
#define LBL2     20
#define CTA1     46
#define CTA2     60
#define PIP_X    264
#define PIP_W    14
#define EDGE     2

// ── Colours ─────────────────────────────────────────────────────────────────
uint16_t rgb565(uint32_t h) {
  return (uint16_t)(((h >> 8) & 0xF800) | ((h >> 5) & 0x07E0) | ((h >> 3) & 0x001F));
}
#define C(h) rgb565(0x##h)

struct Pal { uint16_t blk, edge, ink, bg, dim; };
static Pal pal(Phase p) {
  switch (p) {
    case PH_BREAK: return {C(7BE0AD), C(C8F8DE), C(082418), C(081410), C(1E3A2C)};
    case PH_LONG:  return {C(9CB6FF), C(D8E4FF), C(081434), C(080C18), C(202C48)};
    default:       return {C(E8452C), C(FF8A66), C(180808), C(100C0C), C(4A2420)};
  }
}
#define BG     C(100C0C)
#define GRAY   C(8C8884)
#define WHITE  C(F4F0EC)
#define AMBER  C(FFB060)
#define SLEEPW C(3A3430)
#define BLACK  0

static uint16_t *fb;

// ── Pixels ──────────────────────────────────────────────────────────────────
// a * level/15 + b * (15 - level)/15, in RGB565
static inline uint16_t mix(uint16_t a, uint16_t b, uint8_t level) {
  uint32_t al = (level * 32 + 7) / 15;
  uint32_t A = (a | ((uint32_t)a << 16)) & 0x07E0F81F;
  uint32_t B = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((A * al + B * (32 - al)) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

static void rect(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SW) w = SW - x;
  if (y + h > SH) h = SH - y;
  for (int j = 0; j < h; j++) {
    uint16_t *p = fb + (y + j) * SW + x;
    for (int i = 0; i < w; i++) p[i] = c;
  }
}
static inline void pset(int x, int y, uint16_t c) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = c;
}

// A 16-level mask; pixels left of clipX get colIn, the rest colOut
static void mask(const uint8_t *bits, uint32_t off, int w, int h, int x, int y,
                 uint16_t colIn, uint16_t colOut, int clipX = -1) {
  uint32_t n = off * 2;                                // in nibbles
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    for (int i = 0; i < w; i++, n++) {
      uint8_t b = bits[n >> 1];
      uint8_t level = (n & 1) ? (b & 15) : (b >> 4);
      int xx = x + i;
      if (!level || (unsigned)xx >= SW || (unsigned)yy >= SH) continue;
      uint16_t c = xx < clipX ? colIn : colOut;
      uint16_t *p = fb + yy * SW + xx;
      *p = level == 15 ? c : mix(c, *p, level);
    }
  }
}

// ── Small text: Space Grotesk Bold 12 px, cap top at y ──────────────────────
static const FocusGlyph *smallGlyph(char ch) {
  uint8_t c = (uint8_t)ch;
  if (c >= 'a' && c <= 'z' && !SMALL_GLYPHS[c - 32].adv16) c -= 32;
  if (c < 32 || c > 127) c = '?';
  return &SMALL_GLYPHS[c - 32];
}

int smallWidth(const char *s) {
  int w16 = 0;
  for (; *s; s++) w16 += smallGlyph(*s)->adv16;
  return (w16 + 15) / 16;
}

static const FocusLabel *findLabel(const char *s) {
  for (const FocusLabel &l : LABELS)
    if (!strcmp(l.text, s)) return &l;
  return nullptr;
}

void drawSmall(uint16_t *buf, const char *s, int x, int y, uint16_t col, bool right) {
  fb = buf;
  // The design's own label images first: they are what the design shows
  if (const FocusLabel *l = findLabel(s)) {
    int lx = right ? x + l->rx : x;          // where the design puts it
    mask(LABEL_BITS, l->off, l->w, l->h, lx, y - 1, col, col);
    return;
  }
  int pen16 = x * 16;
  if (right) {                                         // the ink ends on x - 1
    int ink = 0;
    for (const char *p = s; *p; p++) {
      const FocusGlyph *g = smallGlyph(*p);
      if (g->w) ink = ((pen16 - x * 16 + 8) >> 4) + g->xo + g->w;
      pen16 += g->adv16;
    }
    pen16 = (x - ink) * 16;
  }
  int base = y + 9;                                    // cap height 9
  for (; *s; s++) {
    const FocusGlyph *g = smallGlyph(*s);
    if (g->w) mask(SMALL_BITS, g->off, g->w, g->h, ((pen16 + 8) >> 4) + g->xo, base + g->yo, col, col);
    pen16 += g->adv16;
  }
}
static void lbl(const char *s, int y, uint16_t col) { drawSmall(fb, s, COL_R, y, col, true); }

// ── Big text: Big Shoulders Display ExtraBold, digits 64 px tall ────────────
static const FocusGlyph *bigGlyph(char ch) {
  uint8_t c = (uint8_t)ch;
  if (c < 32 || c > 127) c = ' ';
  return &BIG_GLYPHS[c - 32];
}

static int cellW(char ch) {
  if (ch == ':') return BIG_COLON;
  if (ch >= '0' && ch <= '9') return BIG_DIGIT_W[ch - '0'];
  return (bigGlyph(ch)->adv16 + 15) / 16;
}
static int timeWidth(const char *s) {
  int w = 0;
  for (; *s; s++) w += cellW(*s);
  return w;
}

// Digits in cells, each centred in its own width, as the design lays out the
// time. Left of clipX in colIn (knocked out of the block), the rest colOut.
static void drawTime(const char *s, int x, int clipX, uint16_t colIn, uint16_t colOut, bool colon = true) {
  for (; *s; s++) {
    int cw = cellW(*s);
    const FocusGlyph *g = bigGlyph(*s);
    if (g->w && (*s != ':' || colon)) {
      int pen16 = x * 16 + cw * 8 - g->adv16 / 2;
      mask(BIG_BITS, g->off, g->w, g->h, ((pen16 + 8) >> 4) + g->xo, BASE + g->yo, colIn, colOut, clipX);
    }
    x += cw;
  }
}

static int bigWidth(const char *s) {
  int w16 = 0;
  for (; *s; s++) w16 += bigGlyph(*s)->adv16;
  return (w16 + 15) / 16;
}
// A word set as text (proportional), left at x
static void bigWord(const char *s, int x, uint16_t colIn, uint16_t colOut = 0, int clipX = SW) {
  if (clipX == SW) colOut = colIn;
  int pen16 = x * 16;
  for (; *s; s++) {
    const FocusGlyph *g = bigGlyph(*s);
    if (g->w) mask(BIG_BITS, g->off, g->w, g->h, ((pen16 + 8) >> 4) + g->xo, BASE + g->yo, colIn, colOut, clipX);
    pen16 += g->adv16;
  }
}

// ── Pieces ──────────────────────────────────────────────────────────────────
// 4 px dithered spray after the edge, 4 frames
static void fringe(int x, uint16_t col, int frame) {
  for (int y = 0; y < SH; y++)
    for (int i = 0; i < 4; i++) {
      int k = i < 2 ? 2 : 4;
      if ((x + i + y + frame) % k == 0) pset(x + i, y, col);
    }
}

static void block(int w, const Pal &p, int frame, uint16_t edge) {
  rect(0, 0, SW, SH, p.bg);
  if (w <= 0) return;
  rect(0, 0, w, SH, p.blk);
  rect(w, 0, EDGE, SH, edge);
  fringe(w + EDGE, edge, frame);
}

// One bar per round in this cycle, bottom-aligned like the design's four
static void pips(int done, int cur, int rounds, const Pal &p, uint32_t t) {
  int pitch = 7, h = 4;
  if (rounds > 4) { pitch = 30 / rounds; h = pitch >= 6 ? 4 : 3; }
  int y0 = 71 - ((rounds - 1) * pitch + h);
  for (int i = 0; i < rounds; i++) {
    int y = y0 + i * pitch;
    if (i < done) rect(PIP_X, y, PIP_W, h, p.blk);
    else if (i == cur) {
      rect(PIP_X, y, PIP_W, h, p.dim);
      if ((t / 500) % 2 == 0) rect(PIP_X, y, PIP_W / 2, h, p.blk);
    } else rect(PIP_X, y, PIP_W, h, p.dim);
  }
}

static void chevron(int x, int y, bool up, uint16_t col) {
  for (int r = 0; r < 4; r++) rect(x + 3 - r, up ? y + r : y + 3 - r, 1 + 2 * r, 1, col);
}

static void batteryIcon(int x, int y, int pct, uint16_t col, uint16_t frameCol) {
  rect(x, y, 16, 1, frameCol); rect(x, y + 7, 16, 1, frameCol);
  rect(x, y, 1, 8, frameCol);  rect(x + 15, y, 1, 8, frameCol);
  rect(x + 16, y + 2, 2, 4, frameCol);
  int n = (int)lroundf(pct / 100.0f * 12);
  if (n < 1) n = 1;
  if (n > 12) n = 12;
  rect(x + 2, y + 2, n, 4, col);
}

static void bolt(int x, int y, uint16_t col) {
  static const int8_t r[7][3] = {{3, 0, 2}, {2, 1, 2}, {1, 2, 2}, {0, 3, 5}, {2, 4, 2}, {1, 5, 2}, {0, 6, 2}};
  for (auto &a : r) rect(x + a[0], y + a[1], a[2], 1, col);
}

// Feedback right under the thumb: a tap lights the edge, a long press fills it
static void pressBar(const View &v) {
  if (v.hold > 0) {
    int h = (SH * (v.hold > 1000 ? 1000 : v.hold) + 500) / 1000;
    rect(SW - 2, SH - h, 2, h, WHITE);
  } else if (v.tapLeft > 0) rect(SW - 2, 0, 2, SH, WHITE);
}

static void mmss(char *out, int32_t ms) {
  int s = ms <= 0 ? 0 : (int)((ms + 999) / 1000);
  snprintf(out, 8, "%02d:%02d", (s / 60) % 100, s % 60);
}

static inline bool blink(uint32_t t, uint32_t half) { return (t / half) % 2 == 0; }

// ── Screens ─────────────────────────────────────────────────────────────────
static void ready(const View &v) {
  rect(0, 0, SW, SH, BG);
  char s[8];
  snprintf(s, sizeof s, "%02d:00", v.mins);
  uint16_t red = pal(PH_FOCUS).blk;
  drawTime(s, PAD, 0, red, red);
  chevron(COL_R - 7, LBL1, true, v.upLeft ? WHITE : GRAY);
  lbl("SET", LBL1 + 12, GRAY);
  chevron(COL_R - 7, LBL1 + 28, false, v.downLeft ? WHITE : GRAY);
  lbl("PRESS TO", CTA1, WHITE);
  lbl("START", CTA2, WHITE);
}

static void run(const View &v) {
  Pal p = pal(v.phase);
  bool last = v.phase == PH_FOCUS && v.remainMs <= 60000 && !v.paused;
  uint16_t edge = p.edge;
  if (last) {
    float k = (1 - cosf(v.t / 2000.0f * 2 * (float)M_PI)) / 2;
    if (k > 0.5f) edge = AMBER;
  }
  int32_t total = v.totalMs > 0 ? v.totalMs : 1;
  int w = (int)lroundf((float)BW * (float)(v.remainMs < 0 ? 0 : v.remainMs) / (float)total);
  int frame = (v.t / 250) % 4;
  if (v.paused) {
    rect(0, 0, SW, SH, p.bg);
    for (int y = 0; y < SH; y++)
      for (int x = 0; x < w; x++)
        if (((x + y) & 1) == 0) fb[y * SW + x] = p.blk;
    rect(w, 0, EDGE, SH, p.dim);
  } else block(w, p, frame, edge);

  char s[8];
  mmss(s, v.remainMs);
  drawTime(s, PAD, w, v.paused ? WHITE : p.ink, p.blk, v.paused || blink(v.t, 500));

  char today[16];
  snprintf(today, sizeof today, "TODAY %d", v.today);
  if (v.paused) {
    if (blink(v.t, 700)) lbl("PAUSED", LBL1, WHITE);
  } else if (v.phase == PH_LONG) {
    lbl("LONG", LBL1, p.blk);
    lbl("BREAK", LBL2, p.blk);
  } else if (last) lbl("LAST MIN", LBL1, AMBER);
  else lbl(v.phase == PH_FOCUS ? "FOCUS" : "BREAK", LBL1, p.blk);
  lbl(today, v.phase == PH_LONG ? 32 : LBL2, GRAY);

  if (v.phase == PH_FOCUS) pips(v.round - 1, v.round - 1, v.rounds, p, v.t);
  else pips(v.round, -1, v.rounds, p, v.t);
}

static void done(const View &v) {
  Pal p = pal(PH_FOCUS);
  rect(0, 0, SW, SH, p.bg);
  float sweep = v.since < 1200 ? v.since / 1200.0f : 1.0f;     // 1.2 s wipe in
  float e = 1 - powf(1 - sweep, 3);                            // ease-out cubic
  int w = (int)lroundf(BW * e);
  rect(0, 0, w, SH, p.blk);
  if (sweep < 1) {
    rect(w, 0, EDGE, SH, p.edge);
    fringe(w + EDGE, p.edge, (v.t / 50) % 4);
  }
  char s[12];
  snprintf(s, sizeof s, "No.%d", v.today);
  bigWord(s, PAD, p.ink, p.blk, w);
  lbl("DONE", LBL1, p.blk);
  lbl("TODAY", LBL2, GRAY);
  if (blink(v.t, 600) || v.since < 1200) {
    lbl("PRESS", CTA1, WHITE);
    lbl(v.nextLong ? "\x7f LONG" : "\x7f BREAK", CTA2, WHITE);
  }
}

static void breakDone(const View &v) {
  Pal p = pal(v.phase == PH_LONG ? PH_LONG : PH_BREAK);
  rect(0, 0, SW, SH, p.bg);
  char s[8];
  snprintf(s, sizeof s, "%02d:00", v.mins);
  uint16_t red = pal(PH_FOCUS).blk;
  drawTime(s, PAD, 0, red, red);
  lbl("BREAK", LBL1, p.blk);
  lbl("OVER", LBL2, p.blk);
  if (blink(v.t, 600)) {
    lbl("PRESS", CTA1, WHITE);
    lbl("\x7f FOCUS", CTA2, WHITE);
  }
}

static void today(const View &v) {
  rect(0, 0, SW, SH, BG);
  Pal p = pal(PH_FOCUS);
  char s[8];
  snprintf(s, sizeof s, "%d", v.today);
  drawTime(s, PAD, 0, p.blk, p.blk);
  // tally: 6 x 24 bars, 8 px pitch, 6 px more between groups of four
  int x = PAD + timeWidth(s) + 12;
  int slots = v.today < 8 ? 8 : ((v.today + 3) / 4) * 4;
  for (int i = 0; i < slots && i < 24; i++) {
    if (x + 6 > COL_X - 6) break;
    rect(x, DIG_TOP + DIG_H - 24, 6, 24, i < v.today ? p.blk : p.dim);
    x += 8;
    if (i % 4 == 3) x += 6;
  }
  lbl("TODAY", LBL1, p.blk);
  // every 3 s the bottom lines tell how to reach the settings
  if ((v.t / 3000) % 2 == 0) {
    lbl(v.line1, CTA1, GRAY);
    lbl(v.line2, CTA2, GRAY);
  } else {
    lbl("HOLD FOR", CTA1, WHITE);
    lbl("SETTINGS", CTA2, WHITE);
  }
}

static void sleepScreen(const View &v) {
  rect(0, 0, SW, SH, BLACK);
  bigWord("SLEEP", PAD, SLEEPW);
  char s[12];
  snprintf(s, sizeof s, "IN %ds", v.sleepLeft < 0 ? 0 : v.sleepLeft);
  lbl(s, LBL1, WHITE);
  lbl("PRESS", CTA1, GRAY);
  lbl("TO STAY", CTA2, GRAY);
}

static void battery(const View &v) {
  rect(0, 0, SW, SH, BG);
  uint16_t col = v.charging ? pal(PH_BREAK).blk : pal(PH_FOCUS).blk;
  char s[8];
  snprintf(s, sizeof s, "%d%%", v.battery);
  bigWord(s, PAD, col);
  int tx = PAD + bigWidth(s) + 10;
  batteryIcon(tx, DIG_TOP + DIG_H - 8, v.battery, col, GRAY);
  if (v.charging) {
    bolt(tx + 22, DIG_TOP + DIG_H - 9, col);
    lbl("CHARGING", LBL1, col);
    lbl("FOCUS ON", CTA1, GRAY);
    lbl("USB-C", CTA2, GRAY);
  } else {
    if (blink(v.t, 700)) lbl("LOW", LBL1, col);
    lbl("BATTERY", LBL2, GRAY);
    lbl("PLUG IN", CTA2, WHITE);
  }
}

// Settings: the QR code (drawn by the sketch at QR_X, QR_Y) and two lines
static void setupScreen(const View &v) {
  rect(0, 0, SW, SH, BG);
  int x = QR_X + QR_SIZE + 12;
  drawSmall(fb, "SETTINGS", x, LBL1, pal(PH_FOCUS).blk);
  if (v.saved) lbl("SAVED", LBL1, pal(PH_BREAK).blk);
  drawSmall(fb, v.msg1, x, 26, WHITE);
  drawSmall(fb, v.msg2, x, 42, GRAY);
  // every 3 s the bottom line tells how to reach APPS
  lbl((v.t / 3000) % 2 == 0 ? "PRESS \x7f BACK" : "HOLD \x7f APPS", CTA2, WHITE);
}

// APPS (hold on the settings screen): update Focus, or install another project, over Wi-Fi
static void appsScreen(const View &v) {
  rect(0, 0, SW, SH, BG);
  bigWord("APPS", PAD, pal(PH_FOCUS).blk);
  lbl("UPDATE", LBL1, GRAY);
  lbl("OR INSTALL", LBL2, GRAY);
  if ((v.t / 3000) % 2 == 0) {
    lbl("PRESS TO", CTA1, WHITE);
    lbl("OPEN", CTA2, WHITE);
  } else {
    lbl("HOLD TO", CTA1, WHITE);
    lbl("GO BACK", CTA2, WHITE);
  }
}

// Joining Wi-Fi to set the clock, or to open the settings page
static void wifi(const View &v) {
  rect(0, 0, SW, SH, BLACK);
  bigWord("WI-FI", PAD, SLEEPW);
  int dots = (v.t / 400) % 4;
  char s[8] = "";
  for (int i = 0; i < dots; i++) strcat(s, ".");
  lbl(v.msg1, LBL1, WHITE);
  lbl(v.msg2, LBL2, GRAY);
  lbl(s, CTA2, WHITE);
}

void drawView(uint16_t *buf, const View &v) {
  fb = buf;
  switch (v.screen) {
    case SCR_READY:   ready(v); break;
    case SCR_RUN:     run(v); break;
    case SCR_DONE:    done(v); break;
    case SCR_BRKDONE: breakDone(v); break;
    case SCR_TODAY:   today(v); break;
    case SCR_SLEEP:   sleepScreen(v); break;
    case SCR_BATTERY: battery(v); break;
    case SCR_SETUP:   setupScreen(v); break;
    case SCR_WIFI:    wifi(v); break;
    case SCR_APPS:    appsScreen(v); break;
    default:          rect(0, 0, SW, SH, BLACK); break;
  }
  pressBar(v);
}
