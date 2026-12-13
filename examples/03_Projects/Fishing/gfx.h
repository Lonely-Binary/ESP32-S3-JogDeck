// gfx.h - drawing straight into the JogDeck framebuffer
//
// The game draws every frame from scratch into the 284 x 76 RGB565 buffer that
// JogDeck.display keeps, then calls flush(). These helpers are small and
// fast: sprites with a transparent colour, see-through sprites for fish under
// the water, lines, a 5 x 7 pixel font at any size, and the scenery.
#pragma once

#include <LonelyBinaryJogDeck.h>
#include "assets.h"

#define SW 284
#define SH 76

static uint16_t *fb = nullptr;                 // the screen buffer
static uint16_t bgPixels[SW * SH];             // the still scenery, ready to copy
static uint16_t pal[SLOT_COUNT];               // scenery colours in use

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
#define C(hex) rgb((hex) >> 16, ((hex) >> 8) & 0xFF, (hex) & 0xFF)

// a * alpha/32 + b * (32 - alpha)/32
static inline uint16_t blend(uint16_t a, uint16_t b, uint8_t alpha) {
  uint32_t A = (a | ((uint32_t)a << 16)) & 0x07E0F81F;
  uint32_t B = (b | ((uint32_t)b << 16)) & 0x07E0F81F;
  uint32_t r = ((A * alpha + B * (32 - alpha)) >> 5) & 0x07E0F81F;
  return (uint16_t)(r | (r >> 16));
}

static inline void pset(int x, int y, uint16_t c) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = c;
}
static inline void pblend(int x, int y, uint16_t c, uint8_t a) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = blend(c, fb[y * SW + x], a);
}
static inline uint16_t pget(int x, int y) {
  if ((unsigned)x < SW && (unsigned)y < SH) return fb[y * SW + x];
  return 0;
}

static void fillRect(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SW) w = SW - x;
  if (y + h > SH) h = SH - y;
  for (int j = 0; j < h; j++) {
    uint16_t *p = fb + (y + j) * SW + x;
    for (int i = 0; i < w; i++) p[i] = c;
  }
}

static void blendRect(int x, int y, int w, int h, uint16_t c, uint8_t a) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) pblend(x + i, y + j, c, a);
}

static void fillCircle(int cx, int cy, int r, uint16_t c) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++)
      if (x * x + y * y <= r * r + r) pset(cx + x, cy + y, c);
}

// ── Time-of-day tint for sprites ────────────────────────────────────────────
static uint16_t tintR = 256, tintG = 256, tintB = 256;
static inline uint16_t tint(uint16_t c) {
  if (tintR == 256 && tintG == 256 && tintB == 256) return c;
  uint32_t r = ((c >> 11) * tintR) >> 8, g = (((c >> 5) & 63) * tintG) >> 8, b = ((c & 31) * tintB) >> 8;
  if (r > 31) r = 31;
  if (g > 63) g = 63;
  if (b > 31) b = 31;
  return (r << 11) | (g << 5) | b;
}

// ── Sprites ─────────────────────────────────────────────────────────────────
enum { SPR_PLAIN = 0, SPR_FLIP = 1, SPR_TINT = 2 };

// Draw a sprite with its top-left corner at x, y.
// alpha 32 = solid; lower lets the background show through (fish under water).
// clipY: rows at or below this screen row are skipped (a fish half out of water).
static void sprite(const Sprite &s, int x, int y, uint8_t flags = 0, uint8_t alpha = 32,
                   int clipY = SH, uint16_t wash = 0, uint8_t washA = 0) {
  for (int j = 0; j < s.h; j++) {
    int yy = y + j;
    if (yy < 0) continue;
    if (yy >= SH || yy >= clipY) break;
    const uint16_t *row = s.px + j * s.w;
    for (int i = 0; i < s.w; i++) {
      uint16_t c = row[(flags & SPR_FLIP) ? s.w - 1 - i : i];
      if (c == SPRITE_KEY) continue;
      int xx = x + i;
      if ((unsigned)xx >= SW) continue;
      if (flags & SPR_TINT) c = tint(c);
      if (washA) c = blend(wash, c, washA);
      uint16_t &d = fb[yy * SW + xx];
      d = alpha >= 32 ? c : blend(c, d, alpha);
    }
  }
}

// One colour wherever the sprite has a pixel: shadows and silhouettes.
static void spriteShape(const Sprite &s, int x, int y, uint16_t c, uint8_t alpha, uint8_t flags = 0) {
  for (int j = 0; j < s.h; j++)
    for (int i = 0; i < s.w; i++)
      if (s.px[j * s.w + ((flags & SPR_FLIP) ? s.w - 1 - i : i)] != SPRITE_KEY)
        pblend(x + i, y + j, c, alpha);
}

// ── Lines ───────────────────────────────────────────────────────────────────
static void line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    pset(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// A line that sags: a curve from (x0,y0) to (x1,y1) through a middle point
// pushed down by `sag` pixels. Drawn as short straight pieces.
static void curve(float x0, float y0, float x1, float y1, float sag, uint16_t c, bool thick = false) {
  float mx = (x0 + x1) / 2, my = (y0 + y1) / 2 + sag;
  int px = (int)x0, py = (int)y0;
  const int N = 14;
  for (int i = 1; i <= N; i++) {
    float t = (float)i / N, u = 1 - t;
    float x = u * u * x0 + 2 * u * t * mx + t * t * x1;
    float y = u * u * y0 + 2 * u * t * my + t * t * y1;
    line(px, py, (int)x, (int)y, c);
    if (thick) line(px, py + 1, (int)x, (int)y + 1, c);
    px = (int)x;
    py = (int)y;
  }
}

// ── Text ────────────────────────────────────────────────────────────────────
static const uint8_t *glyph(char ch) {
  if (ch >= 'a' && ch <= 'z') ch -= 32;
  const char *p = strchr(FONT_CHARS, ch);
  if (!p || !ch) p = strchr(FONT_CHARS, ' ');
  return FONT_ROWS + (p - FONT_CHARS) * 7;
}

// first and last column a glyph uses (narrow punctuation), else 0..4
static void glyphCols(char ch, int &c0, int &c1) {
  c0 = 0;
  c1 = 4;
  if (strchr(".!:'", ch)) {
    const uint8_t *g = glyph(ch);
    uint8_t all = 0;
    for (int r = 0; r < 7; r++) all |= g[r];
    c0 = 4;
    c1 = 0;
    for (int c = 0; c < 5; c++)
      if (all & (1 << (4 - c))) {
        if (c < c0) c0 = c;
        if (c > c1) c1 = c;
      }
  }
}

static int textWidth(const char *s, int sx, int gap) {
  int w = 0;
  for (; *s; s++) {
    int c0, c1;
    glyphCols(*s, c0, c1);
    w += (c1 - c0 + 1) * sx + gap;
  }
  return w > 0 ? w - gap : 0;
}

static void glyphFill(char ch, int x, int y, int sx, int sy, uint16_t c, int grow) {
  const uint8_t *g = glyph(ch);
  int c0, c1;
  glyphCols(ch, c0, c1);
  for (int r = 0; r < 7; r++)
    for (int col = c0; col <= c1; col++)
      if (g[r] & (1 << (4 - col)))
        fillRect(x + (col - c0) * sx - grow, y + r * sy - grow, sx + 2 * grow, sy + 2 * grow, c);
}

// Draw text. sx, sy: the size of one font dot. gap: pixels between letters.
// edge: outline colour (or 0xFFFF... use hasEdge), depth: shadow offset.
struct TextStyle {
  int sx, sy, gap;
  uint16_t color, edge;
  bool hasEdge;
  int depth;           // 0, 1 or 2 pixels of shadow below-right
};

static int text(const char *s, int x, int y, const TextStyle &st) {
  int w = textWidth(s, st.sx, st.gap);
  if (st.hasEdge) {
    for (int d = st.depth; d >= 0; d--) {
      int xx = x;
      for (const char *p = s; *p; p++) {
        glyphFill(*p, xx + d, y + d, st.sx, st.sy, st.edge, 1);
        int c0, c1;
        glyphCols(*p, c0, c1);
        xx += (c1 - c0 + 1) * st.sx + st.gap;
      }
    }
  }
  int xx = x;
  for (const char *p = s; *p; p++) {
    glyphFill(*p, xx, y, st.sx, st.sy, st.color, 0);
    int c0, c1;
    glyphCols(*p, c0, c1);
    xx += (c1 - c0 + 1) * st.sx + st.gap;
  }
  return w;
}

// The styles the design uses
static const uint16_t K_NAVY = C(0x10304A);
static const uint16_t K_YELLOW = C(0xFFD608);
static const uint16_t K_RED = C(0xFF3831);
static const uint16_t K_WHITE = 0xFFFF;
static const TextStyle HEADLINE = {3, 4, 3, K_YELLOW, K_NAVY, true, 2};   // BIG ONE!  28 px
static const TextStyle NAME = {2, 2, 1, K_WHITE, K_NAVY, true, 1};        // MOON CARP 14 px
static const TextStyle NUMBER = {4, 4, 4, K_YELLOW, K_NAVY, true, 1};     // 2.4       28 px
static const TextStyle LABEL = {2, 2, 2, K_YELLOW, K_NAVY, true, 1};      // KG        14 px
static const TextStyle THIN = {1, 2, 2, K_WHITE, K_NAVY, false, 0};       // NEW RECORD 14 px
static const TextStyle SMALL = {1, 2, 2, K_WHITE, K_NAVY, true, 1};      // the same, outlined, on the scenery

// ── Scenery ─────────────────────────────────────────────────────────────────
static uint8_t timeOfDay = 1;      // 0 dawn, 1 noon, 2 dusk, 3 night
static uint8_t sceneMode = 255;    // 0 normal, 1 bite (darker), 2 card (dim)

static void buildScenery(uint8_t tod, uint8_t mode) {
  if (tod == timeOfDay && mode == sceneMode) return;
  timeOfDay = tod;
  sceneMode = mode;
  const uint16_t *p = PALETTES + (tod * 3 + mode) * SLOT_COUNT;
  for (int i = 0; i < SLOT_COUNT; i++) pal[i] = p[i];
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < SW; x++)
      bgPixels[y * SW + x] = pal[y < HORIZON ? SKY_IDX[y * SW + x] : WATER_PAT[(y - HORIZON) * 4 + (x & 3)]];
  static const uint16_t tints[4][3] = {{250, 214, 226}, {256, 256, 256}, {256, 204, 176}, {150, 166, 220}};
  tintR = tints[tod][0];
  tintG = tints[tod][1];
  tintB = tints[tod][2];
  if (mode == 1) {                 // the bite frame is a little darker everywhere
    tintR = tintR * 7 / 8;
    tintG = tintG * 7 / 8;
    tintB = tintB * 15 / 16;
  }
}

static inline bool isSky(int x, int y) {
  return y < HORIZON && SKY_IDX[y * SW + x] <= S_CLOUDSH;
}

// Glints on the water: short bright or dark dashes that come and go.
struct Glint { int16_t x; uint8_t y, len, slot; uint16_t phase, period; int8_t drift; };
static Glint glints[110];
static int glintCount = 0;

static void makeGlints() {
  randomSeed(7);
  glintCount = 0;
  for (int y = HORIZON + 1; y < SH && glintCount < 110; y++) {
    int n = 1 + (y > 44) + (y > 60) + (random(100) < 40);
    for (int k = 0; k < n && glintCount < 110; k++) {
      Glint &g = glints[glintCount++];
      g.x = random(SW);
      g.y = y;
      int base = 2 + (y - HORIZON) / 5;
      g.len = base + random(0, base / 2 + 1);
      int r = random(100);
      g.slot = y < 44 ? (r < 60 ? S_GLINT : (r < 85 ? S_GLINT2 : S_DARK)) : (r < 35 ? S_GLINT : (r < 60 ? S_GLINT2 : S_DARK));
      g.phase = random(4000);
      g.period = 2200 + random(2600);
      g.drift = random(3) - 1;
    }
  }
  randomSeed(esp_random());
}

static void drawGlints(uint32_t t, int boostX = -1) {
  for (int i = 0; i < glintCount; i++) {
    Glint &g = glints[i];
    uint32_t ph = (t + g.phase) % g.period;
    // visible for most of the cycle, gone for a moment, back a little moved
    if (ph > g.period * 78 / 100) continue;
    int shift = ((t + g.phase) / g.period) % 5 * g.drift;
    int x = g.x + shift * 2;
    int len = g.len;
    if (ph < 120 || ph > g.period * 78 / 100 - 120) len = (len + 1) / 2;   // fade in and out by length
    uint16_t c = pal[g.slot];
    uint16_t *row = fb + g.y * SW;
    for (int i2 = 0; i2 < len; i2++) {
      int xx = (x + i2) % SW;
      if (xx < 0) xx += SW;
      row[xx] = c;
    }
  }
  // the sun's or moon's path on the water
  if (boostX >= 0) {
    for (int y = HORIZON + 1; y < SH; y += 2) {
      int w = 3 + (y - HORIZON) / 3;
      uint32_t s = (t / 180 + y * 7) % 9;
      if (s < 5) {
        int x = boostX - w / 2 + (int)(s) - 2 + ((y * 13) % 5) - 2;
        uint16_t c = ((y + t / 300) % 3) ? pal[S_GLINT] : pal[S_GLINT2];
        for (int i = 0; i < w - (int)s; i++) pset(x + i, y, c);
      }
    }
  }
}

// Sun at dawn and dusk, moon and stars at night. Behind the hills.
static int celestialX() {
  switch (timeOfDay) {
    case 0: return 214;
    case 2: return 70;
    case 3: return 120;
  }
  return -1;
}

static void drawSky(uint32_t t) {
  if (timeOfDay == 3) {
    // stars
    static const uint16_t stars[][2] = {{12, 4}, {33, 15}, {58, 7}, {77, 18}, {96, 3}, {140, 10}, {161, 4},
                                       {178, 16}, {199, 6}, {222, 12}, {238, 3}, {251, 17}, {268, 8}, {20, 21},
                                       {110, 20}, {205, 21}, {150, 19}, {275, 20}, {45, 11}, {188, 9}};
    for (int i = 0; i < 20; i++) {
      int x = stars[i][0], y = stars[i][1];
      if (!isSky(x, y)) continue;
      uint32_t tw = (t / 90 + i * 37) % 40;
      uint16_t c = tw < 3 ? K_WHITE : (i % 3 ? C(0x8BA4D5) : C(0xC5D5FF));
      pset(x, y, c);
      if (tw < 2) {
        pset(x - 1, y, C(0x8BA4D5));
        pset(x + 1, y, C(0x8BA4D5));
        pset(x, y - 1, C(0x8BA4D5));
        pset(x, y + 1, C(0x8BA4D5));
      }
    }
    // moon with a soft halo
    int mx = celestialX(), my = 9;
    for (int y = -9; y <= 9; y++)
      for (int x = -9; x <= 9; x++) {
        int d = x * x + y * y;
        int X = mx + x, Y = my + y;
        if (Y < 0 || !isSky(X, Y)) continue;
        if (d <= 20) pset(X, Y, d <= 4 && x < 0 ? C(0xFFFFFF) : C(0xEEF2D5));
        else if (d <= 34 && ((X + Y) & 1)) pset(X, Y, C(0x41527B));
        else if (d <= 60 && ((X + Y) % 4 == 0)) pset(X, Y, C(0x293C62));
      }
    pset(mx + 1, my - 1, C(0xC5C5A4));
    pset(mx - 2, my + 2, C(0xC5C5A4));
    pset(mx + 2, my + 1, C(0xC5C5A4));
  } else if (timeOfDay == 0 || timeOfDay == 2) {
    int sx = celestialX(), sy = timeOfDay == 0 ? 21 : 19;
    uint16_t core = timeOfDay == 0 ? C(0xFFF2D5) : C(0xFFE68B);
    uint16_t ring = timeOfDay == 0 ? C(0xFFC5A4) : C(0xFFA441);
    for (int y = -10; y <= 10; y++)
      for (int x = -10; x <= 10; x++) {
        int d = x * x + y * y, X = sx + x, Y = sy + y;
        if (Y < 0 || !isSky(X, Y)) continue;
        if (d <= 30) pset(X, Y, core);
        else if (d <= 42) pset(X, Y, ring);
        else if (d <= 90 && ((X + Y) & 1)) pset(X, Y, ring);
      }
    (void)t;
  }
}

static void drawScenery(uint32_t t, bool glintsOn = true) {
  memcpy(fb, bgPixels, sizeof(bgPixels));
  drawSky(t);
  if (glintsOn) drawGlints(t, sceneMode == 2 ? -1 : celestialX());
}

// The red glow round the edge when the line is about to break (design frame 2)
static void redEdge(uint8_t level /*0..4*/, uint32_t t) {
  if (!level) return;
  static const uint8_t th[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  uint16_t red = C(0xFF3831);
  int depth = 3 + level * 2;
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < SW; x++) {
      int d = min(min(x, SW - 1 - x), min(y * 2, (SH - 1 - y) * 2));
      if (d >= depth) {
        if (x > depth && x < SW - depth) x = SW - depth - 1;
        continue;
      }
      int strength = (depth - d) * 16 / depth;            // 16 at the edge
      if (strength > th[y & 3][x & 3]) pblend(x, y, red, 22 + (level > 3 ? (t / 60) % 2 * 6 : 0));
    }
}
