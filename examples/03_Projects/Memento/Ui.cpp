// Memento's screens, drawn as the design draws them (its render.py): every x, y,
// size and colour below is the design's own. Colours are blended in 8 bits and
// rounded to RGB565 like the design, gradients use its 4x4 Bayer dither.
#include "Ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Assets.h"
#include "Fonts.h"

// ── Colours (24-bit, as in the design; snapped to RGB565 when drawn) ────────
static const uint32_t C_BG = 0x0E1420, C_BG2 = 0x18223A, C_FUT = 0x26324A, C_DOTOFF = 0x2A3650,
                      C_CREAM = 0xF4F1EA, C_MUTED = 0x9FB3C8, C_DIM = 0x6F8399, C_TEAL = 0x3FC1C6,
                      C_GOLD = 0xFFC861, C_GTOP = 0xFFD27A, C_GBOT = 0xFFA866, C_PEACH = 0xFF8A5B,
                      C_WHITE = 0xFFFFFF, C_LILAC = 0x9C8FE0, C_HALO = 0xFFE2A8, C_EMBER = 0xFF9A63,
                      C_INK = 0x1A1208, C_INK2 = 0x3A2410;
static const uint32_t MOOD_C[4] = {C_BG2, C_GOLD, C_TEAL, C_LILAC};

static const int SW = 284, SH = 76;
static uint16_t *fb;

// ── Pixels ──────────────────────────────────────────────────────────────────
static inline int q5(int v) { return (v * 31 + 127) / 255; }
static inline int q6(int v) { return (v * 63 + 127) / 255; }
static inline uint16_t pack(int r, int g, int b) {
  r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
  return (q5(r) << 11) | (q6(g) << 5) | q5(b);
}
static inline uint16_t c565(uint32_t c) { return pack((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static inline void unpack(uint16_t p, int &r, int &g, int &b) {
  r = ((p >> 11) * 255 + 15) / 31;
  g = (((p >> 5) & 63) * 255 + 31) / 63;
  b = ((p & 31) * 255 + 15) / 31;
}
static inline bool in(int x, int y) { return x >= 0 && y >= 0 && x < SW && y < SH; }

static void rect(int x, int y, int w, int h, uint32_t c) {
  uint16_t p = c565(c);
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++)
      if (in(xx, yy)) fb[yy * SW + xx] = p;
}
static void frame1(int x0, int y0, int x1, int y1, uint32_t c) {   // a 1 px outline, corners included
  rect(x0, y0, x1 - x0 + 1, 1, c); rect(x0, y1, x1 - x0 + 1, 1, c);
  rect(x0, y0, 1, y1 - y0 + 1, c); rect(x1, y0, 1, y1 - y0 + 1, c);
}

// Pillow's blend of one channel: in under ink at coverage a
static inline int mix(int in, int ink, int a) {
  int t = in * (255 - a) + ink * a + 128;
  return (t + (t >> 8)) >> 8;
}

// colour c over the pixel, coverage a (0..255)
static void blend(int x, int y, uint32_t c, int a) {
  if (a <= 0 || !in(x, y)) return;
  uint16_t *p = &fb[y * SW + x];
  if (a >= 255) { *p = c565(c); return; }
  int r, g, b;
  unpack(*p, r, g, b);
  int fr = (c >> 16) & 255, fg = (c >> 8) & 255, fbb = c & 255;
  *p = pack(mix(r, fr, a), mix(g, fg, a), mix(b, fbb, a));
}

static void mask(const AMask &m, int x, int y, uint32_t c) {
  for (int j = 0; j < m.h; j++)
    for (int i = 0; i < m.w; i++) blend(x + i, y + j, c, m.bits[j * m.w + i]);
}

static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// the design's dither565(): a colour (0..255 floats) to RGB565 with the Bayer threshold
static uint16_t dither(int x, int y, float r, float g, float b) {
  float t = (BAYER[y & 3][x & 3] + 0.5) / 16;
  int n5 = (int)floorf(r / 255 * 31 + t), n6 = (int)floorf(g / 255 * 63 + t), m5 = (int)floorf(b / 255 * 31 + t);
  n5 = n5 < 0 ? 0 : n5 > 31 ? 31 : n5; n6 = n6 < 0 ? 0 : n6 > 63 ? 63 : n6; m5 = m5 < 0 ? 0 : m5 > 31 ? 31 : m5;
  return (n5 << 11) | (n6 << 5) | m5;
}
// the design snaps its colours to RGB565 first (hx), then mixes
static void snapped(uint32_t c, float &r, float &g, float &b) {
  int ri, gi, bi;
  unpack(c565(c), ri, gi, bi);
  r = ri; g = gi; b = bi;
}
static uint16_t gradAt(int x, int y, uint32_t c1, uint32_t c2, float t) {
  float r1, g1, b1, r2, g2, b2;
  snapped(c1, r1, g1, b1);
  snapped(c2, r2, g2, b2);
  return dither(x, y, r1 + (r2 - r1) * t, g1 + (g2 - g1) * t, b1 + (b2 - b1) * t);
}
static void hgrad(int x, int y, int w, int h, uint32_t c1, uint32_t c2) {
  for (int i = 0; i < w; i++) {
    float t = (float)i / (w - 1 > 1 ? w - 1 : 1);
    for (int j = 0; j < h; j++)
      if (in(x + i, y + j)) fb[(y + j) * SW + x + i] = gradAt(x + i, y + j, c1, c2, t);
  }
}

// a block of square cells; grad: a vertical gradient from y gy, gh rows tall
static void cells(int x, int y, int cols, int rows, int pitch, int cell, uint32_t c, bool grad = false,
                  int gy = 0, int gh = 1) {
  uint16_t p = c565(c);
  for (int r = 0; r < rows; r++)
    for (int k = 0; k < cols; k++)
      for (int j = 0; j < cell; j++)
        for (int i = 0; i < cell; i++) {
          int X = x + k * pitch + i, Y = y + r * pitch + j;
          if (!in(X, Y)) continue;
          fb[Y * SW + X] = grad ? gradAt(X, Y, C_GTOP, C_GBOT, (float)(Y - gy) / (gh - 1 > 1 ? gh - 1 : 1)) : p;
        }
}

// the design's glow_dot(): a soft halo, then the cell
static void glowDot(int x, int y, int w, int h, uint32_t color, uint32_t glow, int alpha = 110) {
  float gr, gg, gb;
  snapped(glow, gr, gg, gb);
  for (int j = -2; j < h + 2; j++)
    for (int i = -2; i < w + 2; i++) {
      int X = x + i, Y = y + j;
      if (!in(X, Y) || (i >= 0 && i < w && j >= 0 && j < h)) continue;
      int dx = i >= 0 && i < w ? 0 : (i < 0 ? i : i - w + 1);
      int dy = j >= 0 && j < h ? 0 : (j < 0 ? j : j - h + 1);
      float a = 1 - sqrtf((float)(dx * dx + dy * dy)) / 2.6f;
      if (a < 0) a = 0;
      a = a * alpha / 255;
      int r, g, b;
      unpack(fb[Y * SW + X], r, g, b);
      fb[Y * SW + X] = pack((int)(r + (gr - r) * a), (int)(g + (gg - g) * a), (int)(b + (gb - b) * a));
    }
  rect(x, y, w, h, color);
}

// the design's sun(): a glow, the disc, and 8 rays
static void sun(int x, int y, int r, bool rays) {
  for (int j = -r - 4; j <= r + 4; j++)
    for (int i = -r - 4; i <= r + 4; i++) {
      float d = sqrtf((float)(i * i + j * j));
      int X = x + i, Y = y + j;
      if (d > r && d < r + 4 && in(X, Y)) {
        float a = (1 - (d - r) / 4) * 0.45f;
        int rr, gg, bb;
        unpack(fb[Y * SW + X], rr, gg, bb);
        fb[Y * SW + X] = pack((int)(rr + (255 - rr) * a), (int)(gg + (200 - gg) * a), (int)(bb + (97 - bb) * a));
      }
    }
  const AMask *disc = r <= 1 ? &A_DISC_1 : r <= 2 ? &A_DISC_2 : r <= 4 ? &A_DISC_4 : r <= 6 ? &A_DISC_6 : &A_DISC_7;
  mask(*disc, x - r, y - r, C_GTOP);
  if (rays)
    for (int k = 0; k < 8; k++) {
      float a = k * 45 * 0.017453293f;
      for (int dd = r + 3; dd <= r + 4; dd++) {
        int X = (int)rint(x + dd * cosf(a)), Y = (int)rint(y + dd * sinf(a));
        if (in(X, Y)) fb[Y * SW + X] = c565(C_GOLD);
      }
    }
}

// ── Text ────────────────────────────────────────────────────────────────────
static uint32_t nextChar(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 31) << 6) | (*s++ & 63);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    uint32_t u = ((c & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63);
    s += 2;
    return u;
  }
  return '?';
}

static const FGlyph *glyph(const FFont &f, uint32_t code) {
  if (code >= 'a' && code <= 'z') code -= 32;   // the fonts have capitals only
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    const FGlyph *g = &f.glyphs[m];
    if (g->code == code) return g;
    if (g->code < code) lo = m + 1;
    else hi = m - 1;
  }
  return code == '?' ? nullptr : glyph(f, '?');
}

static int kern(const FFont &f, uint32_t a, uint32_t b) {
  int lo = 0, hi = f.kernCount - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    const FKern &k = f.kerns[m];
    if (k.a == a && k.b == b) return k.k64;
    if (k.a < a || (k.a == a && k.b < b)) lo = m + 1;
    else hi = m - 1;
  }
  return 0;
}

// the design's tw(): with letter-spacing, the letters' own widths and the spacing between
// them; without, the width of the whole line (kerning included)
static double textW(const FFont &f, const char *s, double ls = 0) {
  double w = 0;
  uint32_t prev = 0;
  int n = 0;
  while (*s) {
    uint32_t c = nextChar(s);
    const FGlyph *g = glyph(f, c);
    if (prev && !ls) w += kern(f, prev, c) / 64.0;
    w += g ? g->adv64 / 64.0 : 0;
    prev = c;
    n++;
  }
  return w + (n > 1 ? ls * (n - 1) : 0);
}

enum { AL_L, AL_R, AL_C };

// The design's text(): y is the top of the capitals; align R: x is the right edge, C: the centre.
// Returns the width.
static float text(const FFont &f, double x, int y, const char *s, uint32_t c, double ls = 0, int align = AL_L) {
  double w = textW(f, s, ls);
  double pen = rint(align == AL_R ? x - w : align == AL_C ? x - w / 2 : x);
  uint32_t prev = 0;
  while (*s) {
    uint32_t ch = nextChar(s);
    if (prev && !ls) pen += kern(f, prev, ch) / 64.0;
    prev = ch;
    const FGlyph *g = glyph(f, ch);
    if (!g) continue;
    // Pillow keeps the fraction in 1/64 px and moves a letter one pixel right from 32/64 on
    double whole = floor(pen);
    int gx = (int)whole + (floor((pen - whole) * 64 + 0.5) >= 32 ? 1 : 0) + g->x, gy = y + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) blend(gx + i, gy + j, c, b[j * g->w + i]);
    pen += g->adv64 / 64.0 + ls;
  }
  return (float)w;
}

// ── 1 Life in weeks ─────────────────────────────────────────────────────────
static void life(const MemView &v) {
  const int X0 = 4, Y0 = 6, P = 3, C = 2;
  int row = v.age % 10, wk = v.wkInYear < 1 ? 1 : v.wkInYear > 52 ? 52 : v.wkInYear;
  cells(X0, Y0, 52, row, P, C, 0, true, Y0, 30);
  cells(X0, Y0 + row * P, wk - 1, 1, P, C, 0, true, Y0, 30);
  int cx = X0 + (wk - 1) * P, cy = Y0 + row * P;
  if (!v.gentle) {
    cells(cx + P, cy, 52 - wk, 1, P, C, C_FUT);
    cells(X0, cy + P, 52, 10 - row - 1, P, C, C_FUT);
  }
  if (v.blinkOn) glowDot(cx, cy, 2, 2, C_WHITE, C_HALO);
  else rect(cx, cy, 2, 2, C_EMBER);

  // the lifeline: age 0 to the expected years
  const int BW = 156;
  float lf = v.lifeFrac < 0 ? 0 : v.lifeFrac > 1 ? 1 : v.lifeFrac;
  int pw = (int)rintf(BW * lf);
  if (!v.gentle) rect(4, 42, BW, 2, C_FUT);
  hgrad(4, 42, pw, 2, C_GTOP, C_PEACH);
  if (v.gentle && pw > 0) glowDot(4 + pw - 1, 42, 1, 2, C_HALO, C_PEACH, 140);
  int dec = v.age / 10 * 10;
  int bx = 4 + (int)rintf(BW * dec / v.life), bw = (int)rintf(BW * 10 / v.life);
  if (bx + bw > 4 + BW) bw = 4 + BW - bx;
  rect(bx, 46, bw, 1, C_TEAL);
  text(F12R, 4, 58, "AGE 0", C_DIM);
  char s[24];
  snprintf(s, sizeof s, "%d", v.age);
  int ax = 4 + pw - 8;
  if (ax < 38) ax = 38;                                   // clear of "AGE 0"
  text(F12R, ax, 58, s, C_GOLD);
  if (!v.gentle) {
    snprintf(s, sizeof s, "%d", (int)rintf(v.life));
    text(F12R, 4 + BW, 58, s, C_DIM, 0, AL_R);
  }
}

static void groupDigits(char *out, int n, long v) {   // 13104 -> "13,104"
  char t[24];
  snprintf(t, sizeof t, "%ld", v < 0 ? -v : v);
  int len = strlen(t), o = 0;
  if (v < 0 && o < n - 1) out[o++] = '-';
  for (int i = 0; i < len && o < n - 1; i++) {
    out[o++] = t[i];
    if ((len - i - 1) % 3 == 0 && i < len - 1 && o < n - 1) out[o++] = ',';
  }
  out[o] = 0;
}

static void rightColumn(const MemView &v, long week, long days) {
  char s[48], d[24];
  text(F12M, 280, 4, "WEEK OF YOUR LIFE", C_TEAL, 1, AL_R);
  groupDigits(s, sizeof s, week);
  text(F34S, 280, 18, s, C_CREAM, 0, AL_R);
  groupDigits(d, sizeof d, days);
  snprintf(s, sizeof s, "%s DAYS LIVED", d);
  text(F12R, 280, 58, s, C_MUTED, 0.5, AL_R);
}

// the whole life: one column per year (2 px apart), one pixel per week
static void whole(const MemView &v) {
  int yrs = (int)ceilf(v.life - 0.001f);
  if (yrs < 1) yrs = 1;
  long lit = v.lit < 0 ? v.week - 1 : v.lit;
  for (int yr = 0; yr < yrs; yr++) {
    int X = yrs <= 84 ? 4 + yr * 2 : 4 + yr * 168 / yrs;
    for (int wk = 0; wk < 52; wk++) {
      long n = (long)yr * 52 + wk;
      int Y = 4 + wk;
      if (n < lit) fb[Y * SW + X] = gradAt(X, Y, C_GTOP, C_PEACH, wk / 51.0f);
      else if (!v.gentle) fb[Y * SW + X] = c565(C_FUT);
    }
  }
  if (lit && lit < (long)yrs * 52) {
    int yr = lit / 52, wk = lit % 52;
    glowDot(yrs <= 84 ? 4 + yr * 2 : 4 + yr * 168 / yrs, 4 + wk, 1, 1, C_WHITE, C_HALO, 150);
  }
  text(F12M, 4, 61, v.wholeCaption, C_TEAL, 1);
  long counter = v.counter < 0 ? v.week : v.counter;
  rightColumn(v, counter, v.counter < 0 ? v.days : counter * 7);
}

// ── 4 Today and this year ───────────────────────────────────────────────────
static void today(const MemView &v) {
  text(F12M, 4, 6, v.dateText, C_MUTED, 1);
  text(F34S, 4, 22, v.hero, C_CREAM);
  text(F12M, 4, 61, v.heroCaption, C_TEAL, 1);
  const int cx = 226, cy = 60, R = 44;
  rect(cx - R - 6, cy, 2 * R + 13, 1, C_TEAL);
  float span = v.setMin - v.riseMin;
  float tnow = span > 0 ? (v.nowMin - v.riseMin) / span : 0;
  for (int k = 0; k <= 180; k += 6) {
    float a = (180 - k) * 0.017453293f;
    int X = (int)rint(cx + R * cos(a)), Y = (int)rint(cy - R * sin(a));
    rect(X - 1, Y - 1, 2, 2, k / 180.0f <= tnow ? C_GOLD : C_FUT);
  }
  float t = tnow < 0 ? 0 : tnow > 1 ? 1 : tnow;
  float a = (180 - 180 * t) * 0.017453293f;
  sun((int)rint(cx + R * cos(a)), (int)rint(cy - R * sin(a)), 4, false);
  text(F12R, cx - R - 6, 64, v.riseText, C_DIM);
  text(F12R, cx + R + 6, 64, v.setText, C_DIM, 0, AL_R);
}

static void year(const MemView &v) {
  char s[16];
  text(F12M, 4, 6, v.yearText, C_TEAL, 1);
  snprintf(s, sizeof s, "%d%%", v.yearPct);
  text(F40S, 4, 22, s, C_GOLD);
  text(F12R, 4, 61, "OF THE YEAR LIVED", C_MUTED, 0.5);
  const char *lab[3] = {"YEAR", v.monthText, v.weekText};
  int pct[3] = {v.yearPct, v.monthPct, v.weekPct};
  const int X1 = 112, X2 = 280;
  for (int i = 0; i < 3; i++) {
    int y = 6 + i * 24;
    text(F12M, X1, y, lab[i], i == 0 ? C_CREAM : C_MUTED, 0.5);
    snprintf(s, sizeof s, "%d%%", pct[i]);
    text(F12M, X2, y, s, C_GOLD, 0, AL_R);
    rect(X1, y + 14, X2 - X1, 2, C_FUT);
    hgrad(X1, y + 14, (int)rintf((X2 - X1) * pct[i] / 100.0f), 2, C_GTOP, C_PEACH);
  }
}

// ── 5 How many more ─────────────────────────────────────────────────────────
static void card(const MemView &v) {
  text(F12R, 4, 4, v.kicker, C_MUTED, 1);
  float nw = text(F40S, 3, 16, v.number, C_GOLD);
  int lx = (int)rintf(3 + nw + 12);
  text(F20S, lx, 18, v.title, C_CREAM, 0.5);
  text(F12M, lx, 42, v.sub, C_TEAL, 1);
  for (int k = 0; k < v.stripTotal; k++)
    rect(4 + k * v.stripPitch, 64, v.stripW, 4, k < v.stripLit ? C_GOLD : C_FUT);
  if (v.house) mask(A_HOUSE_15, 250, 52, C_GOLD);
  for (int k = 0; k < v.cardCount; k++) rect(274, 12 + k * 8, 3, 3, k == v.cardIdx ? C_GOLD : C_DOTOFF);
}

// ── 6 Today's words ─────────────────────────────────────────────────────────
static void words(const MemView &v) {
  const FFont &f = v.layout == 0 ? F26M : v.layout == 1 ? F18M : F14M;
  int lh = v.layout == 0 ? 30 : v.layout == 1 ? 22 : 17;
  int from = v.layout == 2 ? v.page * 3 : 0;
  int n = v.layout == 2 ? (v.lineCount - from < 3 ? v.lineCount - from : 3) : v.lineCount;
  int block = (n - 1) * lh + f.cap;
  int y0 = (int)rint((56 - block) / 2.0);
  for (int i = 0; i < n; i++) text(f, 4, y0 + i * lh, v.lines[from + i], C_CREAM, 0.3);
  text(F12M, 4, 61, v.who, C_TEAL, 1);
  if (v.pages > 1) {
    for (int k = 0; k < v.pages; k++) rect(274, 30 + k * 8, 3, 3, k == v.page ? C_GOLD : C_DOTOFF);
    char s[32];
    snprintf(s, sizeof s, "PAGE %d/%d", v.page + 1, v.pages);
    text(F12R, 280, 61, s, C_DIM, 0, AL_R);
  } else text(F12R, 280, 61, "PRESS FOR ANOTHER", C_DIM, 0, AL_R);
}

// ── 7 / 8 Morning and evening ───────────────────────────────────────────────
static void face(int x, int y, int kind, int size, bool on) {   // kind: 0 good, 1 okay, 2 low
  static const AMask *F22[3] = {&A_FACE_GOOD_22, &A_FACE_OKAY_22, &A_FACE_LOW_22};
  static const AMask *F36[3] = {&A_FACE_GOOD_36, &A_FACE_OKAY_36, &A_FACE_LOW_36};
  mask(size == 36 ? *F36[kind] : *F22[kind], x, y, on ? MOOD_C[kind + 1] : C_DIM);
}

static void morning(const MemView &v) {
  text(F12M, 4, 6, "GOOD MORNING", C_TEAL, 1);
  if (!v.answered) {
    text(F20S, 4, 24, v.question, C_CREAM, 0.3);
    text(F12R, 4, 61, "THINK OF ONE THING, THEN PRESS", C_DIM, 0.5);
    mask(A_RING_13, 256, 28, C_DIM);
  } else {
    text(F20S, 4, 24, v.answer, C_CREAM, 0.3);
    text(F12M, 4, 61, v.streak, C_GOLD, 1);
    static const int R[6] = {1, 2, 4, 6, 7, 6};
    int k = v.bloom < 0 || v.bloom > 5 ? 5 : v.bloom;
    sun(262, 34, R[k], k >= 3);
  }
}

static void evening(const MemView &v) {
  text(F22S, 4, 6, v.question, C_CREAM, 0.3);
  text(F12R, 4, 61, "MOVE TO CHOOSE \xC2\xB7 PRESS TO SAVE", C_DIM, 0.5);
  for (int i = 0; i < 3; i++) {
    int x = 176 + i * 34, y = 32;
    if (i == v.sel) frame1(x - 4, y - 4, x + 25, y + 25, C_GOLD);
    face(x, y, i, 22, i == v.sel);
  }
}

static void saved(const MemView &v) {
  text(F12M, 4, 6, "GOOD NIGHT", C_TEAL, 1);
  text(F22S, 4, 24, v.message, C_CREAM, 0.3);
  text(F12M, 4, 61, v.detail, C_GOLD, 1);
  face(238, 18, v.sel, 36, true);
}

// ── 9 The mood map ──────────────────────────────────────────────────────────
static void moodMap(const MemView &v) {
  text(F12M, 4, 4, v.mapTitle, C_TEAL, 1);
  float lx = 280;
  const char *lab[3] = {"LOW", "OKAY", "GOOD"};
  const int kind[3] = {MOOD_LOW, MOOD_OKAY, MOOD_GOOD};
  for (int i = 0; i < 3; i++) {
    float w = text(F12R, lx, 4, lab[i], C_MUTED, 0, AL_R);
    rect((int)rintf(lx - w - 7), 6, 4, 4, MOOD_C[kind[i]]);
    lx = rintf(lx - w - 14);
  }
  const int X0 = 4, Y0 = 20, P = 5, C = 4;
  for (int d = 0; d < v.mapDays; d++) {
    int col = (d + v.jan1) / 7, row = (d + v.jan1) % 7;
    uint32_t c;
    if (v.mapToday >= 0 && d > v.mapToday) c = C_FUT;
    else {
      int m = v.moods ? v.moods[d] & 3 : 0;
      c = MOOD_C[m];
    }
    rect(X0 + col * P, Y0 + row * P, C, C, c);
  }
  if (v.mapToday >= 0) {
    int col = (v.mapToday + v.jan1) / 7, row = (v.mapToday + v.jan1) % 7;
    int tx = X0 + col * P - 1, ty = Y0 + row * P - 1;
    frame1(tx, ty, tx + 5, ty + 5, C_WHITE);
  }
  static const char M[] = "JFMAMJJASOND";
  static const int D0[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  for (int m = 0; m < 12; m++) {
    int d0 = D0[m] + (m >= 2 && v.mapDays == 366 ? 1 : 0);
    char s[2] = {M[m], 0};
    text(F12R, X0 + (d0 + v.jan1) / 7 * P, 61, s, C_DIM);
  }
}

// ── 10 Milestones ───────────────────────────────────────────────────────────
static void glowLayer(int k) {   // the design's glow_layer(k), composited on the background
  float t = k / 7.0f;
  float R = 30 + 130 * (1 - (1 - t) * (1 - t) * (1 - t));
  float peak = t < 0.6f ? 1.0f : 1.0f - (t - 0.6f) * 0.3f;
  float pr, pg, pb, tr, tg, tb;
  snapped(C_PEACH, pr, pg, pb);
  snapped(C_GTOP, tr, tg, tb);
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < SW; x++) {
      float dx = (x - 142) * 0.5f, dy = (y - 38) * 1.6f;
      float d = sqrtf(dx * dx + dy * dy) / R;
      if (d >= 1) continue;
      float a = powf(1 - d, 1.6f) * peak;
      if (a <= 0) continue;
      float m = a * 1.3f > 1 ? 1 : a * 1.3f;
      uint16_t col = pack((int)(pr + (tr - pr) * m), (int)(pg + (tg - pg) * m), (int)(pb + (tb - pb) * m));
      float th = (BAYER[y & 3][x & 3] + 0.5) / 16;
      int A = (int)(a * 255 + (th - 0.5) * 16);
      if (A > 255) A = 255;
      if (A <= 0) continue;
      int sr, sg, sb, r, g, b;
      unpack(col, sr, sg, sb);
      unpack(fb[y * SW + x], r, g, b);
      fb[y * SW + x] = pack((sr * A + r * (255 - A) + 127) / 255, (sg * A + g * (255 - A) + 127) / 255,
                            (sb * A + b * (255 - A) + 127) / 255);
    }
}

static void milestone(const MemView &v) {
  static const int SPARK[8][2] = {{12, 10}, {30, 68}, {96, 6}, {150, 70}, {222, 6}, {268, 66}, {8, 40}, {276, 30}};
  glowLayer(v.frame);
  for (int i = 0; i < 8; i++)
    if ((i + v.frame) % 3 != 0 || v.frame == 7) rect(SPARK[i][0], SPARK[i][1], 2, 2, i % 2 ? C_CREAM : C_GOLD);
  if (v.frame >= 4) {
    text(F26S, 142, 20, v.headline, C_INK, 0.5f, AL_C);
    text(F12M, 142, 54, v.wish, C_INK2, 1, AL_C);
  }
}

// ── 11 First use, notes ─────────────────────────────────────────────────────
static void welcome(const MemView &v) {
  text(F34S, 4, 6, "HELLO.", C_CREAM);
  text(F12M, 4, 47, "A CLOCK FOR MAKING TIME COUNT", C_TEAL, 1);
  text(F12R, 4, 61, "PRESS TO BEGIN", C_DIM, 1);
  cells(214, 6, 13, 4, 5, 3, 0, true, 6, 18);
  cells(214, 26, 13, 3, 5, 3, C_FUT);
  glowDot(244, 21, 3, 3, C_WHITE, C_HALO);
}

static void qr(const MemView &v) {   // the code itself is drawn by JogDeckSettings::drawQr
  text(F12M, 4, 6, "SET UP ON YOUR PHONE", C_TEAL, 1);
  text(F24S, 4, 22, "SCAN THE CODE", C_CREAM, 0.3);
  text(F12R, 4, 52, v.wifiLine, C_MUTED, 0.5);
  rect(208, 0, 76, 76, C_CREAM);
}

static void note(const MemView &v) {   // a short message in the design's type
  text(F24S, 4, 22, v.noteBig, C_CREAM, 0.3);
  text(F12R, 4, 61, v.noteSmall, C_DIM, 0.5);
}

// ── 12 Menu ─────────────────────────────────────────────────────────────────
static void menu(const MemView &v) {
  int n = v.itemCount;
  int top = v.menuSel - 1 < n - 3 ? v.menuSel - 1 : n - 3;
  if (top < 0) top = 0;
  for (int vi = 0; vi < 3 && top + vi < n; vi++) {
    int i = top + vi, y = 2 + vi * 25;
    bool on = i == v.menuSel;
    if (on) {
      rect(0, y, SW, 24, C_BG2);
      rect(278, y + 4, 2, 16, C_GOLD);
    }
    text(on ? F16S : F13M, 8, y + (on ? 6 : 7), v.items[i], on ? C_CREAM : C_DIM, 0.5);
    const char *val = v.values[i] ? v.values[i] : "\xE2\x80\xBA";
    uint32_t vc = on ? (!strcmp(val, "ON") ? C_GOLD : C_TEAL) : C_DIM;
    text(F13M, 268, y + (on ? 7 : 8), val, vc, 0.5, AL_R);
  }
}

// ── Breaking a typed line ───────────────────────────────────────────────────
static int wrapAt(const FFont &f, const char *src, char *buf, int bufSize, const char *lines[6], int maxLines) {
  // greedy, word by word, like the design's wrap(): a line grows while it fits 262 px
  char cur[240];
  int n = 0, o = 0;
  cur[0] = 0;
  const char *p = src;
  while (*p) {
    while (*p == ' ') p++;
    if (!*p) break;
    const char *e = p;
    while (*e && *e != ' ') e++;
    char word[80];
    int wl = e - p < 79 ? e - p : 79;
    memcpy(word, p, wl);
    word[wl] = 0;
    p = e;
    char tryLine[240];
    int cl = strlen(cur);
    bool room = cl + 1 + wl < (int)sizeof tryLine;
    if (room) {
      memcpy(tryLine, cur, cl);
      int k = cl;
      if (cl) tryLine[k++] = ' ';
      memcpy(tryLine + k, word, wl + 1);
    }
    if (room && (!cur[0] || textW(f, tryLine, 0.3) <= 262)) {
      memcpy(cur, tryLine, strlen(tryLine) + 1);
      continue;
    }
    if (n == maxLines) return n + 1;               // too long
    int len = strlen(cur);
    if (o + len + 1 > bufSize) return n;
    memcpy(buf + o, cur, len + 1);
    lines[n++] = buf + o;
    o += len + 1;
    snprintf(cur, sizeof cur, "%s", word);
  }
  if (cur[0]) {
    if (n == maxLines) return n + 1;
    int len = strlen(cur);
    if (o + len + 1 <= bufSize) { memcpy(buf + o, cur, len + 1); lines[n++] = buf + o; }
  }
  return n;
}

int uiWrap(const char *text, char *buf, int bufSize, const char *lines[6], int &layout) {
  char up[200];
  int k = 0;
  for (const char *p = text; *p && k < (int)sizeof up - 1; p++) {
    char c = *p;
    if (c == '\n' || c == '\t') c = ' ';
    up[k++] = (c >= 'a' && c <= 'z') ? c - 32 : c;
  }
  up[k] = 0;
  if (textW(F26M, up, 0.3) <= 262) {
    snprintf(buf, bufSize, "%s", up);
    lines[0] = buf;
    layout = 0;
    return 1;
  }
  int n = wrapAt(F18M, up, buf, bufSize, lines, 2);
  if (n <= 2) { layout = 1; return n; }
  layout = 2;
  n = wrapAt(F14M, up, buf, bufSize, lines, 6);
  return n > 6 ? 6 : n;
}

float uiTextWidth(int size, const char *s, double ls) {
  const FFont *f = size <= 12 ? &F12M : size <= 14 ? &F14M : size <= 18 ? &F18M : size <= 20 ? &F20S
                 : size <= 22 ? &F22S : size <= 26 ? &F26S : size <= 34 ? &F34S : &F40S;
  return (float)textW(*f, s, ls);
}

void uiDraw(uint16_t *buf, const MemView &v) {
  fb = buf;
  uint16_t bg = c565(C_BG);
  for (int i = 0; i < SW * SH; i++) fb[i] = bg;
  switch (v.screen) {
    case UI_LIFE: life(v); rightColumn(v, v.week, v.days); break;
    case UI_WHOLE: whole(v); break;
    case UI_TODAY: today(v); break;
    case UI_YEAR: year(v); break;
    case UI_CARD: card(v); break;
    case UI_WORDS: words(v); break;
    case UI_MOOD: moodMap(v); break;
    case UI_MORNING: morning(v); break;
    case UI_EVENING: evening(v); break;
    case UI_SAVED: saved(v); break;
    case UI_MILESTONE: milestone(v); break;
    case UI_WELCOME: welcome(v); break;
    case UI_QR: qr(v); break;
    case UI_MENU: menu(v); break;
    case UI_NOTE: note(v); break;
  }
}
