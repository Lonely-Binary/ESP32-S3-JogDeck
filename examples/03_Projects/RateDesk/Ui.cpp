// RateDesk drawing. Positions, colours and timings are the design's
// ("Departure Board", 284 x 76): see the README's design notes.
#include "Ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Assets.h"

// ── Colours ─────────────────────────────────────────────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
static const uint16_t BG = C(0x0A0A0B), TILE_T = C(0x202024), TILE_B = C(0x19191C), SEAM = C(0x050505);
static const uint16_t CREAM = C(0xF3E9CF), AMBER = C(0xF5A623), GRAY = C(0x8E8A80), DIM1 = C(0x77736A);
static const uint16_t DIM2 = C(0x4E4A44), RULE = C(0x222225), LABEL = C(0xD8D3C4);
static const uint16_t RED = C(0xFF5A4F), GREEN = C(0x2FD27A);
static const uint16_t BAR_BG = C(0x2E2E33), BAR_FILL = C(0x7A5A1E), BAR_TICK = C(0x4A4A50);
static const uint16_t WHITE = C(0xFFFFFF), BLACK = 0;

static uint16_t mix(uint16_t a, uint16_t b, int alpha) {    // b over a, alpha 0..256
  if (alpha <= 0) return a;
  if (alpha >= 256) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (((br - ar) * alpha) >> 8), g = ag + (((bg - ag) * alpha) >> 8), bl = ab + (((bb - ab) * alpha) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// ── Pixels, with a clip rectangle ───────────────────────────────────────────
static uint16_t *F;
static int clipX0 = 0, clipY0 = 0, clipX1 = UI_W, clipY1 = UI_H;
static void clip(int x0, int y0, int x1, int y1) { clipX0 = x0; clipY0 = y0; clipX1 = x1; clipY1 = y1; }
static void noClip() { clip(0, 0, UI_W, UI_H); }

static inline void px(int x, int y, uint16_t c) {
  if (x >= clipX0 && x < clipX1 && y >= clipY0 && y < clipY1) F[y * UI_W + x] = c;
}
static inline void pxa(int x, int y, uint16_t c, int alpha) {
  if (x >= clipX0 && x < clipX1 && y >= clipY0 && y < clipY1) F[y * UI_W + x] = mix(F[y * UI_W + x], c, alpha);
}
static void rect(int x, int y, int w, int h, uint16_t c, int alpha = 256) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) pxa(i, j, c, alpha);
}
// A rectangle with corners rounded by 1 or 2 pixels
static void rrect(int x, int y, int w, int h, uint16_t c, int r = 2, int alpha = 256) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int cx = i < r ? r - 1 - i : (i >= w - r ? i - (w - r) : -1);
      int cy = j < r ? r - 1 - j : (j >= h - r ? j - (h - r) : -1);
      int a = alpha;
      if (cx >= 0 && cy >= 0) {
        if (r == 1) a = alpha * 160 / 256;
        else a = (cx == 1 && cy == 1) ? alpha * 50 / 256 : (cx == 1 || cy == 1) ? alpha * 200 / 256 : alpha;
      }
      pxa(x + i, y + j, c, a);
    }
}
// A soft glow around a rectangle (CSS box-shadow 0 0 <radius>px)
static void glow(int x, int y, int w, int h, uint16_t c, int radius, int alpha) {
  for (int j = y - radius; j < y + h + radius; j++)
    for (int i = x - radius; i < x + w + radius; i++) {
      int dx = i < x ? x - i : (i >= x + w ? i - (x + w - 1) : 0);
      int dy = j < y ? y - j : (j >= y + h ? j - (y + h - 1) : 0);
      if (!dx && !dy) continue;
      float d = sqrtf((float)(dx * dx + dy * dy));
      if (d > radius) continue;
      float k = 1.0f - d / (radius + 0.5f);
      pxa(i, j, c, (int)(alpha * k * k));
    }
}
static void vrule(int x, int y, int h) { rect(x, y, 1, h, RULE); }

// An anti-aliased line, 1 pixel wide (Xiaolin Wu)
static void line(float x0, float y0, float x1, float y1, uint16_t c, int alpha = 256) {
  bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
  if (steep) { float t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
  if (x0 > x1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  float dx = x1 - x0, dy = y1 - y0, g = dx == 0 ? 1 : dy / dx;
  for (int x = (int)roundf(x0); x <= (int)roundf(x1); x++) {
    float y = y0 + g * (x - x0);
    int yi = (int)floorf(y);
    float f = y - yi;
    int a1 = (int)(alpha * (1 - f)), a2 = (int)(alpha * f);
    if (steep) { pxa(yi, x, c, a1); pxa(yi + 1, x, c, a2); }
    else { pxa(x, yi, c, a1); pxa(x, yi + 1, c, a2); }
  }
}
static void thick(float x0, float y0, float x1, float y1, uint16_t c, int alpha = 256) {   // about 2 px
  line(x0, y0, x1, y1, c, alpha);
  if (fabsf(y1 - y0) > fabsf(x1 - x0)) line(x0 + 1, y0, x1 + 1, y1, c, alpha);
  else line(x0, y0 + 1, x1, y1 + 1, c, alpha);
}
// A filled disc, anti-aliased at its edge
static void disc(float cx, float cy, float r, uint16_t c, int alpha = 256) {
  for (int j = (int)(cy - r - 1); j <= (int)(cy + r + 1); j++)
    for (int i = (int)(cx - r - 1); i <= (int)(cx + r + 1); i++) {
      float d = sqrtf((i + 0.5f - cx) * (i + 0.5f - cx) + (j + 0.5f - cy) * (j + 0.5f - cy));
      float k = r + 0.5f - d;
      if (k <= 0) continue;
      pxa(i, j, c, (int)(alpha * (k > 1 ? 1 : k)));
    }
}
static void ring(float cx, float cy, float r, float w, uint16_t c) {
  for (int j = (int)(cy - r - w); j <= (int)(cy + r + w); j++)
    for (int i = (int)(cx - r - w); i <= (int)(cx + r + w); i++) {
      float d = fabsf(sqrtf((i + 0.5f - cx) * (i + 0.5f - cx) + (j + 0.5f - cy) * (j + 0.5f - cy)) - r);
      float k = w / 2 + 0.5f - d;
      if (k > 0) pxa(i, j, c, (int)(256 * (k > 1 ? 1 : k)));
    }
}
// Triangles of the arrows: up (point at the top) or down, w x h
static void triangle(int x, int y, int w, int h, bool up, uint16_t c, int alpha = 256) {
  for (int j = 0; j < h; j++) {
    float rows = up ? (j + 0.5f) : (h - j - 0.5f);
    float half = rows * w / (2.0f * h);
    float cx = x + w / 2.0f;
    for (int i = 0; i < w; i++) {
      float d = half - fabsf(x + i + 0.5f - cx) + 0.5f;
      if (d <= 0) continue;
      pxa(x + i, y + j, c, (int)(alpha * (d > 1 ? 1 : d)));
    }
  }
}
static void chevron(int x, int y, bool up, uint16_t c) {   // 12 x 7, a 2 px stroke
  if (up) { thick(x + 1, y + 5.5f, x + 6, y + 0.5f, c); thick(x + 6, y + 0.5f, x + 11, y + 5.5f, c); }
  else { thick(x + 1, y + 0.5f, x + 6, y + 5.5f, c); thick(x + 6, y + 5.5f, x + 11, y + 0.5f, c); }
}

// ── Easing ──────────────────────────────────────────────────────────────────
static float clamp01(float t) { return t < 0 ? 0 : (t > 1 ? 1 : t); }
static float easeOut(float t) { t = clamp01(t); return 1 - (1 - t) * (1 - t) * (1 - t); }
static float easeInOut(float t) { t = clamp01(t); return t < 0.5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2; }
// CSS cubic-bezier(x1, y1, x2, y2) at time t
static float bezier(float x1, float y1, float x2, float y2, float t) {
  t = clamp01(t);
  float u = t;
  for (int i = 0; i < 8; i++) {          // find u where x(u) = t
    float x = 3 * (1 - u) * (1 - u) * u * x1 + 3 * (1 - u) * u * u * x2 + u * u * u - t;
    float dx = 3 * (1 - u) * (1 - u) * x1 + 6 * (1 - u) * u * (x2 - x1) + 3 * u * u * (1 - x2);
    if (fabsf(dx) < 1e-5f) break;
    u -= x / dx;
    u = clamp01(u);
  }
  return 3 * (1 - u) * (1 - u) * u * y1 + 3 * (1 - u) * u * u * y2 + u * u * u;
}
// opacity of the design's "breathe": 1, then down to low at `at` of the cycle, then 1
static float breathe(uint32_t ms, uint32_t period, float low) {
  float p = (float)(ms % period) / period;
  float k = 0.5f - 0.5f * cosf(p * 2 * (float)M_PI);   // 0 -> 1 -> 0
  return 1 - (1 - low) * k;
}

// ── Text ────────────────────────────────────────────────────────────────────
static uint16_t nextCode(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { uint16_t r = (c & 31) << 6; r |= (*s++ & 63); return r; }
  if ((c & 0xF0) == 0xE0) { uint16_t r = (c & 15) << 12; r |= (*s++ & 63) << 6; r |= (*s++ & 63); return r; }
  return '?';
}
static const RGlyph *glyphOf(const RFont &f, uint16_t code) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return nullptr;
}
// Width in pixels; sp16: extra space after each letter in 1/16 px (CSS letter-spacing)
static int textW(const RFont &f, const char *s, int sp16 = 0) {
  int pen = 0;
  while (*s) {
    const RGlyph *g = glyphOf(f, nextCode(s));
    if (g) pen += g->adv16 + sp16;
  }
  return (pen + 8) / 16;
}
// Draw s with its line box's top-left at (x, top). Returns the width.
static int text(const RFont &f, int x, int top, int lineH, const char *s, uint16_t col, int sp16 = 0, int alpha = 256) {
  int base = top + (int)lroundf((lineH - (f.asc + f.desc)) / 2.0f + f.asc);
  int pen = x * 16;
  while (*s) {
    const RGlyph *g = glyphOf(f, nextCode(s));
    if (!g) continue;
    int gx = (pen + 8) / 16 + g->x, gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        int a = b[j * g->w + i];
        if (a) pxa(gx + i, gy + j, col, (a + (a >> 7)) * alpha >> 8);
      }
    pen += g->adv16 + sp16;
  }
  return (pen + 8) / 16 - x;
}
// The small text: Barlow Condensed 600 12/12, letter-spacing .4 px
static int small(int x, int y, const char *s, uint16_t c, int alpha = 256) { return text(F_S12, x, y, 12, s, c, 6, alpha); }
static int smallW(const char *s) { return textW(F_S12, s, 6); }
// Titles: 700, letter-spacing 1.5 px
static int title(int x, int y, const char *s, uint16_t c, int sp16 = 24) { return text(F_B12, x, y, 12, s, c, sp16); }
static void smallRight(int right, int y, const char *s, uint16_t c) { small(right - smallW(s), y, s, c); }
static void smallCenter(int x, int w, int y, const char *s, uint16_t c) { small(x + (w - smallW(s)) / 2, y, s, c); }

// ── Flags ───────────────────────────────────────────────────────────────────
static void flag(int x, int y, const char *code, int alpha = 256, int shine = -1) {
  int k = -1;
  for (int i = 0; i < FLAG_COUNT; i++)
    if (!strncmp(FLAG_CODES + i * 3, code, 3)) { k = i; break; }
  if (k < 0) {                                   // no flag: a plain card with the code
    rect(x, y, 24, 16, TILE_T, alpha);
    text(F_B12, x + 12 - textW(F_B12, code) / 2, y + 2, 12, code, LABEL);
    return;
  }
  const uint16_t *p = flag_rgb + k * 24 * 16;
  for (int j = 0; j < 16; j++)
    for (int i = 0; i < 24; i++) {
      uint16_t c = p[j * 24 + i];
      if (i == shine || i == shine - 1) c = mix(c, WHITE, i == shine ? 90 : 40);   // the idle highlight
      pxa(x + i, y + j, c, alpha);
    }
}

// ── Cards (the split-flap tiles) ────────────────────────────────────────────
struct TileStyle {
  uint16_t top, bot, fg;
  uint16_t glowC;              // text glow (CSS text-shadow), 0 = none
  int glowA;
};
static const TileStyle TS_NORMAL = {TILE_T, TILE_B, CREAM, 0, 0};
static const TileStyle TS_OFFLINE = {C(0x1A1A1D), C(0x161618), C(0xA39C8D), 0, 0};
static const TileStyle TS_HIGH = {C(0x33270C), C(0x2A2009), C(0xFFD36B), C(0xFFBE3C), 140};
static const TileStyle TS_LOW = {C(0x18232C), C(0x131C23), C(0xD6E9F7), C(0x8CC8FF), 128};
static const TileStyle TS_ALERT = {C(0x33270C), C(0x2A2009), C(0xFFC857), 0, 0};

#define TILE_MAXW 24
#define TILE_MAXH 38
// Draw one card into buf (w x h): the two halves, the seam and the character
static void tileBuf(uint16_t *buf, int w, int h, uint16_t ch, const TileStyle &st, const RFont &f, uint16_t fg) {
  int half = h / 2, seam = h == 38 ? 18 : (h * 18) / 38;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) buf[j * w + i] = j < half ? st.top : st.bot;
  const RGlyph *g = ch ? glyphOf(f, ch) : nullptr;
  if (g && g->w) {
    int base = (int)lroundf((h - (f.asc + f.desc)) / 2.0f + f.asc);
    int gx = (int)lroundf((w - g->adv16 / 16.0f) / 2) + g->x;
    int gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    if (st.glowC) {                         // a soft glow: the glyph blurred, under it
      static uint8_t cov[TILE_MAXW * TILE_MAXH];
      static uint16_t acc[TILE_MAXW * TILE_MAXH];
      memset(cov, 0, sizeof cov);
      for (int j = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++) {
          int x = gx + i, y = gy + j;
          if (x >= 0 && x < w && y >= 0 && y < h) cov[y * w + x] = b[j * g->w + i];
        }
      for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < h; y++)
          for (int x = 0; x < w; x++) {
            int s = 0;
            for (int k = -2; k <= 2; k++) { int xx = x + k; if (xx >= 0 && xx < w) s += cov[y * w + xx]; }
            acc[y * w + x] = s / 5;
          }
        for (int y = 0; y < h; y++)
          for (int x = 0; x < w; x++) {
            int s = 0;
            for (int k = -2; k <= 2; k++) { int yy = y + k; if (yy >= 0 && yy < h) s += acc[yy * w + x]; }
            cov[y * w + x] = s / 5;
          }
      }
      for (int i = 0; i < w * h; i++) {
        int a = cov[i] * st.glowA / 160;
        if (a > 0) buf[i] = mix(buf[i], st.glowC, a > 256 ? 256 : a);
      }
    }
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        int x = gx + i, y = gy + j, a = b[j * g->w + i];
        if (a && x >= 0 && x < w && y >= 0 && y < h) buf[y * w + x] = mix(buf[y * w + x], fg, a + (a >> 7));
      }
  }
  for (int i = 0; i < w; i++) buf[seam * w + i] = SEAM;
}
// Copy a card to the screen with corners rounded by 2 px
static void blitTile(int x, int y, int w, int h, const uint16_t *buf) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int cx = i < 2 ? 1 - i : (i >= w - 2 ? i - (w - 2) : -1);
      int cy = j < 2 ? 1 - j : (j >= h - 2 ? j - (h - 2) : -1);
      int a = 256;
      if (cx >= 0 && cy >= 0) a = (cx == 1 && cy == 1) ? 50 : (cx == 1 || cy == 1) ? 200 : 256;
      pxa(x + i, y + j, buf[j * w + i], a);
    }
}
// One card flipping from `from` to `to`, t ms after it started (240 ms in all):
// the old top half falls to the seam (120 ms, ease-in), then the new bottom
// half unfolds from it (120 ms, ease-out).
static void flapTile(int x, int y, int w, int h, const uint16_t *from, const uint16_t *to, int t) {
  if (t <= 0) { blitTile(x, y, w, h, from); return; }
  if (t >= 240) { blitTile(x, y, w, h, to); return; }
  static uint16_t out[TILE_MAXW * TILE_MAXH];
  int half = h / 2;
  for (int j = 0; j < h; j++)                // behind the flap: the new top, the old bottom
    memcpy(out + j * w, (j < half ? to : from) + j * w, w * 2);
  if (t < 120) {
    float e = t / 120.0f;
    e = e * e;
    float k = cosf(e * (float)M_PI / 2);
    int shade = (int)(e * 110);
    for (int j = half - 1; j >= 0; j--) {
      float d = (half - j) / (k > 0.02f ? k : 0.02f);
      if (d > half) break;
      int src = half - (int)ceilf(d);
      if (src < 0) src = 0;
      for (int i = 0; i < w; i++) out[j * w + i] = mix(mix(from[src * w + i], C(0x26262B), from[src * w + i] == TILE_T ? 256 : 0), BLACK, shade);
    }
  } else {
    float e = 1 - (1 - (t - 120) / 120.0f) * (1 - (t - 120) / 120.0f);
    float k = sinf(e * (float)M_PI / 2);
    int shade = (int)((1 - e) * 120);
    for (int j = half; j < h; j++) {
      float d = (j - half + 1) / (k > 0.02f ? k : 0.02f);
      if (d > h - half) break;
      int src = half + (int)d - 1;
      if (src >= h) src = h - 1;
      for (int i = 0; i < w; i++) out[j * w + i] = mix(to[src * w + i], BLACK, shade);
    }
  }
  blitTile(x, y, w, h, out);
}

// A row of cards: digits and separators. Cards that change flip, left to
// right, `stagger` ms apart.
struct FlapRow {
  char cur[20] = "", prev[20] = "";
  uint32_t at[20] = {0};
  bool set = false;
};
static int flapsLanded = 0;

static void flapSet(FlapRow &r, const char *s, uint32_t now, int stagger = 40, bool animate = true) {
  if (!r.set || !animate) {
    strncpy(r.cur, s, 19);
    r.cur[19] = 0;
    strcpy(r.prev, r.cur);
    memset(r.at, 0, sizeof r.at);
    r.set = true;
    return;
  }
  if (!strcmp(r.cur, s)) return;
  int n = strlen(s), old = strlen(r.cur), k = 0;
  char next[20];
  strncpy(next, s, 19);
  next[19] = 0;
  for (int i = 0; i < n && i < 19; i++) {
    char was = i < old ? r.cur[i] : ' ';
    if (was == next[i]) continue;
    // a card still flipping: start from what it shows now (its new character)
    r.prev[i] = was;
    r.at[i] = now + k++ * stagger;
  }
  for (int i = n; i < 19; i++) r.prev[i] = 0;
  strcpy(r.cur, next);
}
static bool isDigitCard(char c) { return c >= '0' && c <= '9'; }
// Widths: digit cards dw, separators sw, 2 px apart. Returns the total width.
static int rowWidth(const char *s, int dw, int sw) {
  int w = 0, n = strlen(s);
  for (int i = 0; i < n; i++) w += (isDigitCard(s[i]) || s[i] == ' ' ? dw : sw) + (i ? 2 : 0);
  return w;
}
static bool drawRow(FlapRow &r, int x, int y, int dw, int sw, int h, const TileStyle &st, uint32_t now,
                    const uint16_t *fgs = nullptr) {
  static uint16_t a[TILE_MAXW * TILE_MAXH], b[TILE_MAXW * TILE_MAXH];
  bool moving = false;
  int n = strlen(r.cur);
  for (int i = 0; i < n; i++) {
    char c = r.cur[i];
    int w = isDigitCard(c) || c == ' ' ? dw : sw;
    uint16_t fg = fgs ? fgs[i] : st.fg;
    const RFont &f = h == 38 ? F_TILE : F_D20;
    tileBuf(b, w, h, c == ' ' ? 0 : c, st, f, fg);
    int t = (int)(now - r.at[i]);
    if (r.at[i] && t < 240) {
      char p = r.prev[i];
      tileBuf(a, w, h, p == ' ' || !p ? 0 : p, st, f, fg);
      flapTile(x, y, w, h, a, b, t);
      moving = true;
    } else {
      if (r.at[i]) { r.at[i] = 0; flapsLanded++; }
      blitTile(x, y, w, h, b);
    }
    x += w + 2;
  }
  return moving;
}

// A small text that rolls up to its new value (200 ms) when it changes
struct TextRoll {
  char cur[24] = "", prev[24] = "";
  uint32_t at = 0;
};
static bool rollText(TextRoll &r, const char *s, int x, int y, uint16_t c, uint32_t now, bool right = false) {
  if (strcmp(r.cur, s)) {
    strcpy(r.prev, r.cur[0] ? r.cur : s);
    strncpy(r.cur, s, 23);
    r.cur[23] = 0;
    r.at = now;
  }
  float p = (now - r.at) / 200.0f;
  if (p >= 1 || !strcmp(r.prev, r.cur)) {
    if (right) smallRight(x, y, r.cur, c); else small(x, y, r.cur, c);
    return false;
  }
  int o = (int)(easeOut(p) * 12);
  int sx0 = clipX0, sy0 = clipY0, sx1 = clipX1, sy1 = clipY1;
  clip(0, y, UI_W, y + 12);
  if (right) { smallRight(x, y - o, r.prev, c); smallRight(x, y + 12 - o, r.cur, c); }
  else { small(x, y - o, r.prev, c); small(x, y + 12 - o, r.cur, c); }
  clip(sx0, sy0, sx1, sy1);
  return true;
}

// ── Numbers ─────────────────────────────────────────────────────────────────
static void fmtFixed(char *out, size_t n, double v, int dec) { snprintf(out, n, "%.*f", dec, v); }
// 1234567.891 -> "1,234,567.89" (dec decimals)
static void fmtGrouped(char *out, size_t n, double v, int dec) {
  char raw[24];
  snprintf(raw, sizeof raw, "%.*f", dec, v < 0 ? -v : v);
  char *dot = strchr(raw, '.');
  int intLen = dot ? (int)(dot - raw) : (int)strlen(raw);
  char res[40];
  int k = 0;
  if (v < 0) res[k++] = '-';
  for (int i = 0; i < intLen; i++) {
    res[k++] = raw[i];
    int left = intLen - 1 - i;
    if (left && left % 3 == 0) res[k++] = ',';
  }
  if (dot) { strcpy(res + k, dot); k += strlen(dot); }
  res[k] = 0;
  strncpy(out, res, n - 1);
  out[n - 1] = 0;
}
// The range's low / high, with two decimals fewer than the rate (but different)
static int rangeDec(const RateView &v, const UiRange &r) {
  int d = v.dec - 2;
  if (d < 0) d = 0;
  char a[16], b[16];
  for (; d < 6; d++) {
    fmtFixed(a, sizeof a, r.lo, d);
    fmtFixed(b, sizeof b, r.hi, d);
    if (strcmp(a, b)) break;
  }
  return d;
}

// ── State kept between frames ───────────────────────────────────────────────
static UiScreen lastScreen = (UiScreen)255;
static uint32_t enterAt = 0, arrowAt = 0, trendAt = 0, celebAt = 0, alertAt = 0;
static uint32_t syncAt = 0;
static bool syncOn = false, syncReported = true;
static FlapRow rateRow, convRow, editRow, wordRow;
static int lastRange = -1, lastTrendRange = -1;
static float markFrom = 0, markTo = 0;
static uint32_t markAt = 0;
static TextRoll loRoll, hiRoll, pctRoll;
static int menuLastSel = -1, optLastSel = -1;
static float menuFrom = 0, optFrom = 0;
static uint32_t menuAt = 0, optAt = 0;
static char lastRateText[20] = "";

void uiEnter(uint32_t now) { enterAt = now; arrowAt = now; trendAt = now; }
int uiFlapsLanded() { int n = flapsLanded; flapsLanded = 0; return n; }

#define SYNC_ROLL_MS 1000
#define SYNC_STEP_MS 120
void uiSync(uint32_t now) { syncAt = now; syncOn = true; syncReported = false; }
static uint32_t syncEnd() { return syncAt + SYNC_ROLL_MS + (strlen(rateRow.cur) - 1) * SYNC_STEP_MS; }
bool uiSyncLocked(uint32_t now) {
  if (syncOn && (int32_t)(now - syncEnd()) >= 0) syncOn = false;
  if (!syncOn && !syncReported) { syncReported = true; return true; }
  return false;
}

// The rate as cards: "4.7312"
static void rateText(const RateView &v, char *out, size_t n) {
  if (!v.have) { snprintf(out, n, "-.----"); return; }
  fmtFixed(out, n, v.rate, v.dec);
}

// The big rate cards at (x, y): flipping, or rolling while it syncs
static bool rateCards(const RateView &v, int x, int y, const TileStyle &st, uint32_t now, bool waiting = false) {
  char s[20];
  rateText(v, s, sizeof s);
  if (strcmp(s, lastRateText)) {
    // a new day's rate while syncing: no flip (the roll shows it)
    flapSet(rateRow, s, now, 40, !syncOn && lastRateText[0] && v.have);
    strcpy(lastRateText, s);
    arrowAt = now;
  }
  if (syncOn && (int32_t)(now - syncEnd()) >= 0) syncOn = false;   // all locked (uiSyncLocked reports it)
  if (!syncOn && !waiting) return drawRow(rateRow, x, y, 22, 10, 38, st, now);
  // roll: each digit steps 9 times (SYNC_ROLL_MS), and locks left to right
  static uint16_t buf[TILE_MAXW * TILE_MAXH];
  const uint16_t ROLLING = C(0x6B5326);
  int n = strlen(rateRow.cur);
  for (int i = 0; i < n; i++) {
    char c = rateRow.cur[i];
    int w = isDigitCard(c) ? 22 : 10;
    uint16_t fg = st.fg;
    char show = c;
    if (isDigitCard(c) || (waiting && c == '-')) {
      int d = isDigitCard(c) ? c - '0' : 0;
      int32_t e = waiting ? -1 : (int32_t)(now - syncAt) - i * SYNC_STEP_MS;
      if (waiting || e < SYNC_ROLL_MS) {
        int step;
        if (e < 0) step = (int)(((now / 70) + i * 3) % 10);              // scrambling
        else step = 1 + (int)(9 * e / SYNC_ROLL_MS);
        show = '0' + (d + step) % 10;
        fg = ROLLING;
      }
    } else if (waiting) show = '.';
    tileBuf(buf, w, 38, show, st, F_TILE, fg);
    blitTile(x, y, w, 38, buf);
    x += w + 2;
  }
  return true;
}

// The range block on the right (RATE, offline and celebrate)
struct RangeStyle {
  uint16_t titleC, bg, fill, marker, markerGlow, loC, hiC;
  bool glowOn;
};
static bool rangeBlock(const RateView &v, int idx, const RangeStyle &rs, uint32_t now, bool spark) {
  static const char *NAMES[] = {"1Y", "3Y", "5Y", "10Y"};
  char t[16];
  snprintf(t, sizeof t, "%s RANGE", NAMES[idx & 3]);
  title(194, 6, t, rs.titleC);
  const UiRange &r = v.ranges[idx & 3];
  rect(194, 30, 86, 2, rs.bg);
  bool moving = false;
  float f = 0;
  if (r.ok && r.hi > r.lo) f = clamp01((v.rate - r.lo) / (r.hi - r.lo));
  if (idx != lastRange || fabsf(f - markTo) > 0.001f) {
    float p = clamp01((now - markAt) / 420.0f);
    float curr = markFrom + (markTo - markFrom) * bezier(.34f, 1.56f, .64f, 1, p);
    markFrom = lastRange < 0 ? f : curr;
    markTo = f;
    markAt = now;
    lastRange = idx;
  }
  float p = clamp01((now - markAt) / 420.0f);
  float a = markFrom + (markTo - markFrom) * bezier(.34f, 1.56f, .64f, 1, p);
  moving = p < 1;
  int fw = (int)lroundf(a * 86);
  if (fw < 0) fw = 0;
  if (fw > 86) fw = 86;
  rect(194, 30, fw, 2, rs.fill);
  if (!spark) {
    rect(194, 27, 1, 8, BAR_TICK);
    rect(279, 27, 1, 8, BAR_TICK);
  }
  int mx = 194 + (int)lroundf(a * 86) - 2;
  if (mx < 194) mx = 194;
  if (mx > 276) mx = 276;
  if (r.ok) {
    if (rs.glowOn) glow(mx, 23, 4, 16, rs.markerGlow, 5, 170);
    rrect(mx, 23, 4, 16, rs.marker, 1);
  }
  char lo[16] = "--", hi[16] = "--";
  if (r.ok) {
    int d = rangeDec(v, r);
    fmtFixed(lo, sizeof lo, r.lo, d);
    fmtFixed(hi, sizeof hi, r.hi, d);
  }
  moving |= rollText(loRoll, lo, 194, 43, rs.loC, now);
  moving |= rollText(hiRoll, hi, 280, 43, rs.hiC, now, true);
  return moving;
}

// The change: an 8 x 7 arrow and "+0.0213  +0.45%"
static bool changeLine(const RateView &v, int ax, int ay, int tx, int ty, uint32_t now, bool breathing, uint16_t forceC = 0) {
  if (!v.haveChange) { small(tx - 12, ty, "NO CHANGE YET", DIM1); return false; }
  bool up = v.change > 0, flat = v.change == 0;
  uint16_t c = forceC ? forceC : flat ? GRAY : ((up == v.redUp) ? RED : GREEN);
  float alpha = 1;
  bool moving = false;
  if (breathing && !flat) {
    uint32_t e = now - arrowAt;
    if (e < 3 * 1600) {
      float ph = (float)(e % 1600) / 1600;
      if (ph > 0.6f && ph < 0.8f) alpha = 1 - 0.7f * easeInOut((ph - 0.6f) / 0.2f);
      else if (ph >= 0.8f) alpha = 0.3f + 0.7f * easeInOut((ph - 0.8f) / 0.2f);
      moving = true;
    }
  }
  if (flat) rect(ax, ay + 3, 8, 2, c);
  else triangle(ax, ay, 8, 7, up, c, (int)(alpha * 256));
  char a[20], b[16];
  fmtFixed(a, sizeof a, fabs(v.change), v.dec);
  char s[40];
  snprintf(s, sizeof s, "%c%s", v.change < 0 ? '-' : '+', a);
  snprintf(b, sizeof b, "%c%.2f%%", v.changePct < 0 ? '-' : '+', fabs(v.changePct));
  int w = small(tx, ty, s, c);
  small(tx + w + 8, ty, b, c);
  return moving;
}

// ── Screens ─────────────────────────────────────────────────────────────────
static int idleShine(const RateView &v, uint32_t now) {   // a 1 px highlight over the flags every 8 s
  if (!v.idle) return -1;
  uint32_t ph = now % 8000;
  if (ph > 900) return -1;
  return (int)(ph * 28 / 900) - 2;
}

// Which of the watched currencies: an amber piece of the rule, sliding to its place
static float markerFrom = 0, markerTo = 0;
static uint32_t markerAt = 0;
static int markerIdx = -1, markerCount = 0;
static void pairMarker(const RateView &v, uint32_t now, int x, int y, int h) {
  if (v.pairCount < 2) return;
  float seg = (float)h / v.pairCount;
  if (v.pairIdx != markerIdx || v.pairCount != markerCount) {
    float at = markerIdx < 0 || v.pairCount != markerCount ? v.pairIdx * seg : markerFrom + (markerTo - markerFrom) * easeOut((now - markerAt) / 220.0f);
    markerFrom = at;
    markerTo = v.pairIdx * seg;
    markerAt = now;
    markerIdx = v.pairIdx;
    markerCount = v.pairCount;
  }
  float p = easeOut((now - markerAt) / 220.0f);
  float top = markerFrom + (markerTo - markerFrom) * p;
  int y0 = y + (int)lroundf(top) + 1, len = (int)seg - 2;
  if (len < 2) len = 2;
  glow(x - 1, y0, 3, len, AMBER, 3, 90);
  rect(x - 1, y0, 3, len, AMBER);
}

static void pairColumn(const RateView &v, uint32_t now, int alpha, uint16_t labelC) {
  int sh = idleShine(v, now);
  char top[16];
  snprintf(top, sizeof top, "%s %s", v.unit, v.top);
  flag(4, 6, v.top, alpha, sh);
  small(4, 24, top, labelC);
  flag(4, 40, v.bottom, alpha, sh);
  small(4, 58, v.bottom, labelC);
  vrule(44, 6, 64);
  pairMarker(v, now, 44, 6, 64);
}

static bool drawRate(const RateView &v, uint32_t now) {
  bool moving = false;
  bool off = v.offline;
  pairColumn(v, now, off ? 192 : 256, off ? GRAY : LABEL);
  moving |= rateCards(v, 50, 6, off ? TS_OFFLINE : TS_NORMAL, now);
  if (off) {
    if (v.haveChange) {
      char a[20], s[48];
      fmtFixed(a, sizeof a, fabs(v.change), v.dec);
      snprintf(s, sizeof s, "%c%s", v.change < 0 ? '-' : '+', a);
      int w = small(50, 48, s, C(0x6A665E));
      snprintf(s, sizeof s, "%c%.2f%%", v.changePct < 0 ? '-' : '+', fabs(v.changePct));
      small(50 + w + 8, 48, s, C(0x6A665E));
    }
    // the offline mark blinks once every 6 s
    float ph = (float)(now % 6000) / 6000;
    float a = ph < 0.85f ? 1 : (ph < 0.92f ? 1 - 0.7f * (ph - 0.85f) / 0.07f : 0.3f + 0.7f * (ph - 0.92f) / 0.08f);
    int al = (int)(a * 256);
    // wifi arcs with a slash, 12 x 11 at (50, 60): the design's paths
    auto quad = [&](float x0, float y0, float cx, float cy, float x1, float y1) {
      float lx = x0, ly = y0;
      for (int i = 1; i <= 8; i++) {
        float t = i / 8.0f, u = 1 - t;
        float x = u * u * x0 + 2 * u * t * cx + t * t * x1, y = u * u * y0 + 2 * u * t * cy + t * t * y1;
        line(50 + lx, 60 + ly, 50 + x, 60 + y, AMBER, al);
        lx = x; ly = y;
      }
    };
    quad(1, 4, 6, -1, 11, 4);
    quad(3, 6.5f, 6, 3.5f, 9, 6.5f);
    disc(56, 69, 1.2f, AMBER, al);
    thick(50.5f, 70, 60.5f, 60, BG);
    line(51, 70, 61, 60, AMBER, al);
    char s[40];
    snprintf(s, sizeof s, "OFFLINE · ECB %s", v.date);
    text(F_B12, 65, 61, 12, s, AMBER, 6);
    moving = true;
  } else {
    moving |= changeLine(v, 50, 50, 62, 48, now, true);
    char s[40];
    snprintf(s, sizeof s, "ECB · %s", v.date[0] ? v.date : "--");
    int w = small(50, 61, s, DIM1);
    if (v.syncing) { disc(50 + w + 5, 67, 1.2f, AMBER, (int)(256 * breathe(now, 900, 0.2f))); moving = true; }
  }
  vrule(188, 6, 64);
  RangeStyle rs = off ? RangeStyle{C(0x8A6A2C), C(0x232327), C(0x4A3A1C), C(0xA07A30), 0, C(0x6A665E), C(0x6A665E), false}
                      : RangeStyle{AMBER, BAR_BG, BAR_FILL, AMBER, AMBER, GRAY, GRAY, true};
  moving |= rangeBlock(v, v.range, rs, now, false);
  const UiRange &r = v.ranges[v.range & 3];
  char p[24];
  if (r.ok) snprintf(p, sizeof p, "ABOVE %d%%", r.pct); else snprintf(p, sizeof p, "NO DATA");
  moving |= rollText(pctRoll, p, 194, 61, off ? GRAY : CREAM, now);
  if (v.idle) moving = true;
  return moving;
}

static bool drawCelebrate(const RateView &v, uint32_t now) {
  bool hi = v.celebHigh;
  uint32_t e = now - celebAt;
  pairColumn(v, now, 256, LABEL);
  // the cards, gold or ice, with a band of light sweeping over them 3 times
  rateCards(v, 50, 6, hi ? TS_HIGH : TS_LOW, now);
  for (int k = 0; k < 3; k++) {
    int32_t t = (int32_t)e - k * 650;
    if (t < 0 || t > 600) continue;
    float p = easeOut(t / 600.0f);
    float bx = -24 + p * 174;                    // the band's left edge, in the 132 px box
    clip(50, 6, 182, 44);
    for (int y = 2; y < 50; y++) {
      float sk = (25 - y) * 0.364f;              // skewX(-20deg)
      for (int i = 0; i < 14; i++) {
        float a = 1 - fabsf(i - 6.5f) / 7;
        pxa(50 + (int)(bx + sk) + i, y, C(0xFFFAEB), (int)(a * 0.6f * 256));
      }
    }
    noClip();
  }
  uint16_t hc = hi ? C(0xFFC857) : C(0x9FCBEB);
  char s[32];
  snprintf(s, sizeof s, "NEW %d-YEAR %s", v.celebYears, hi ? "HIGH" : "LOW");
  title(50, 48, s, hc);
  changeLine(v, 50, 63, 62, 61, now, false);
  vrule(188, 6, 64);
  int idx = v.celebYears >= 10 ? 3 : v.celebYears >= 5 ? 2 : v.celebYears >= 3 ? 1 : 0;
  RangeStyle rs = {hc, BAR_BG, hi ? C(0xA27824) : C(0x2E4A5E), hi ? C(0xFFE7A8) : C(0xE4F2FF), hc,
                   hi ? GRAY : C(0xD6E9F7), hi ? C(0xFFD36B) : GRAY, true};
  rangeBlock(v, idx, rs, now, true);
  // sparks at the end of the bar
  static const int16_t HX[5][2] = {{270, 19}, {266, 26}, {272, 41}, {278, 16}, {263, 35}};
  static const int16_t LX[5][2] = {{200, 19}, {204, 26}, {198, 41}, {208, 35}, {202, 15}};
  for (int i = 0; i < 5; i++) {
    int x = hi ? HX[i][0] : LX[i][0], y = hi ? HX[i][1] : LX[i][1];
    float ph = (float)((e + 1100 - i * 160) % 1100) / 1100;
    float a = ph < 0.25f ? ph / 0.25f : 1 - (ph - 0.25f) / 0.75f;
    float sc = ph < 0.25f ? 0.5f + 2 * ph : 1 - 0.5f * (ph - 0.25f) / 0.75f;
    uint16_t c = i % 2 ? hc : (hi ? C(0xFFE7A8) : C(0xE4F2FF));
    int sz = sc > 0.75f ? 2 : 1;
    rect(x, y, sz, sz, c, (int)(a * 256));
  }
  snprintf(s, sizeof s, "ECB · %s", v.date);
  small(194, 61, s, DIM1);
  return true;
}

static bool drawConvert(const RateView &v, uint32_t now) {
  int sh = idleShine(v, now);
  flag(4, 5, v.convFrom, 256, sh);
  char amt[24], s[32];
  double a = v.amount;
  fmtGrouped(amt, sizeof amt, a, fabs(a - floor(a)) > 0.004 ? 2 : 0);
  // the amount (800 24/24) and "AUD  =" on the same baseline
  int w = text(F_D24, 34, 1, 24, amt, AMBER);
  int baseBig = 1 + (int)lroundf((24 - (F_D24.asc + F_D24.desc)) / 2.0f + F_D24.asc);
  int baseSmall = (int)lroundf((12 - (F_S12.asc + F_S12.desc)) / 2.0f + F_S12.asc);
  snprintf(s, sizeof s, "%s  =", v.convFrom);
  small(34 + w + 5, baseBig - baseSmall, s, GRAY);
  flag(4, 36, v.convTo, 256, sh);
  small(4, 58, v.convTo, LABEL);
  // the result as cards, 18 / 8 wide; fewer decimals when it would not fit
  char res[24];
  fmtGrouped(res, sizeof res, v.result, 2);
  if (rowWidth(res, 18, 8) > 204) fmtGrouped(res, sizeof res, v.result, 0);
  if (!v.have) snprintf(res, sizeof res, "-");
  flapSet(convRow, res, now);
  bool moving = drawRow(convRow, 34, 32, 18, 8, 38, TS_NORMAL, now);
  vrule(240, 6, 64);
  chevron(255, 8, true, GRAY);
  rrect(246, 26, 30, 22, C(0x1D1A12), 2);
  rect(246, 26, 30, 1, C(0x5A4317)); rect(246, 47, 30, 1, C(0x5A4317));
  rect(246, 26, 1, 22, C(0x5A4317)); rect(275, 26, 1, 22, C(0x5A4317));
  int sw = textW(F_D18, v.step);
  text(F_D18, 246 + (30 - sw) / 2, 26, 22, v.step, AMBER);
  smallCenter(246, 30, 50, "STEP", DIM1);
  chevron(255, 64, false, GRAY);
  return moving || v.idle;
}

static bool drawTrend(const RateView &v, uint32_t now) {
  static const char *NAMES[] = {"1Y", "3Y", "5Y", "10Y"};
  static char lastTrendPair[4] = "";
  if (v.range != lastTrendRange || strcmp(v.watched, lastTrendPair)) {
    lastTrendRange = v.range;
    strcpy(lastTrendPair, v.watched);
    trendAt = now;
  }
  char s[32];
  snprintf(s, sizeof s, "%s TREND", v.pairCount > 1 ? v.watched : NAMES[v.range & 3]);
  title(4, 5, s, AMBER);
  const UiRange &r = v.ranges[v.range & 3];
  if (!v.trend || v.trendN < 2 || !r.ok || r.hi <= r.lo) {
    small(70, 5, "NO HISTORY YET", GRAY);
  } else {
    int d = rangeDec(v, r);
    char a[16], nowT[24];
    fmtFixed(a, sizeof a, r.hi, d);
    snprintf(s, sizeof s, "H %s", a);
    int x = 70;
    x += small(x, 5, s, CREAM) + 8;
    if (x < 106) x = 106;
    fmtFixed(a, sizeof a, r.lo, d);
    snprintf(s, sizeof s, "L %s", a);
    x += small(x, 5, s, GRAY) + 8;
    if (x < 160) x = 160;
    fmtFixed(a, sizeof a, v.rate, v.dec);
    snprintf(nowT, sizeof nowT, "NOW %s", a);
    small(x, 5, nowT, AMBER);
    // one value per column, x 4..230
    const int COLS = 227;
    static float ys[COLS];
    int hiI = 0, loI = 0;
    float hiV = -1e30f, loV = 1e30f;
    for (int c = 0; c < COLS; c++) {
      float pos = (float)c * (v.trendN - 1) / (COLS - 1);
      int i0 = (int)pos;
      float val;
      int span = v.trendN / COLS;
      if (span >= 2) {                               // many days a column: their mean
        int a0 = (int)((float)c * v.trendN / COLS), a1 = (int)((float)(c + 1) * v.trendN / COLS);
        if (a1 > v.trendN) a1 = v.trendN;
        double sum = 0;
        for (int k = a0; k < a1; k++) sum += v.trend[k];
        val = (float)(sum / (a1 - a0));
      } else {
        float f = pos - i0;
        val = i0 + 1 < v.trendN ? v.trend[i0] * (1 - f) + v.trend[i0 + 1] * f : v.trend[i0];
      }
      if (c == COLS - 1) val = v.trend[v.trendN - 1];
      if (val > hiV) { hiV = val; hiI = c; }
      if (val < loV) { loV = val; loI = c; }
      ys[c] = 68 - (val - r.lo) / (r.hi - r.lo) * 44;
    }
    float hy = 68 - (hiV - r.lo) / (r.hi - r.lo) * 44, ly = 68 - (loV - r.lo) / (r.hi - r.lo) * 44;
    for (int x2 = 4; x2 < 230; x2 += 4) {
      rect(x2, (int)lroundf(hy), 2, 1, C(0x26262A));
      rect(x2, (int)lroundf(ly), 2, 1, C(0x26262A));
    }
    float p = easeOut((now - trendAt) / 700.0f);
    int last = (int)(p * (COLS - 1));
    for (int c = 0; c <= last; c++) {
      int top = (int)ceilf(ys[c]);
      rect(4 + c, top, 1, 70 - top, C(0x16130D));
    }
    for (int c = 1; c <= last; c++) line(3 + c, ys[c - 1], 4 + c, ys[c], CREAM);
    if (last >= hiI) triangle(4 + hiI - 3, (int)lroundf(ys[hiI]) - 6, 6, 4, false, CREAM);
    if (last >= loI) triangle(4 + loI - 3, (int)lroundf(ys[loI]) + 3, 6, 4, true, GRAY);
    if (p >= 1) {
      float ny = ys[COLS - 1];
      float k = 0.15f + 0.35f * (0.5f - 0.5f * cosf((now % 2400) / 2400.0f * 2 * (float)M_PI));
      disc(230, ny, 5, AMBER, (int)(k * 256));
      disc(230, ny, 2, AMBER);
    }
  }
  vrule(238, 6, 64);
  for (int i = 0; i < 4; i++) {
    bool on = i == v.range;
    int y = 6 + i * 16;
    if (on) rrect(244, y, 36, 14, C(0x2A2009), 2);
    int w = textW(F_B12, NAMES[i], 16);
    text(F_B12, 244 + (36 - w) / 2 + 1, y, 14, NAMES[i], on ? AMBER : C(0x5E5A52), 16);
  }
  return true;
}

// The bell, 18 x 18 (the design's pixel bell), swinging around (9, 1)
static void bell(int ox, int oy, float deg, uint16_t c) {
  static const uint8_t R[][4] = {{8, 0, 2, 2}, {6, 2, 6, 2}, {4, 4, 10, 8}, {2, 12, 14, 2}, {7, 15, 4, 2}};
  float a = -deg * (float)M_PI / 180, ca = cosf(a), sa = sinf(a);
  for (int y = -4; y < 22; y++)
    for (int x = -4; x < 22; x++) {
      float dx = x + 0.5f - 9, dy = y + 0.5f - 1;
      float sx = 9 + dx * ca - dy * sa, sy = 1 + dx * sa + dy * ca;
      bool in = false;
      for (auto &r : R)
        if (sx >= r[0] && sx < r[0] + r[2] && sy >= r[1] && sy < r[1] + r[3]) in = true;
      if (in) px(ox + x, oy + y, c);
    }
}
static float keyframes(float p, const float *at, const float *val, int n) {
  if (p <= at[0]) return val[0];
  for (int i = 1; i < n; i++)
    if (p <= at[i]) return val[i - 1] + (val[i] - val[i - 1]) * easeInOut((p - at[i - 1]) / (at[i] - at[i - 1]));
  return val[n - 1];
}

static bool drawAlert(const RateView &v, uint32_t now) {
  uint32_t e = now - alertAt;
  // the amber edge, breathing 1.2 s
  float k = breathe(e, 1200, 0.2f);
  int al = (int)(k * 256);
  for (int d = 0; d < 12; d++) {
    int a = d < 2 ? al : (int)(al * 0.35f * (1 - (d - 2) / 10.0f) * (1 - (d - 2) / 10.0f));
    if (a <= 0) continue;
    rect(d, d, UI_W - 2 * d, 1, AMBER, a);
    rect(d, UI_H - 1 - d, UI_W - 2 * d, 1, AMBER, a);
    rect(d, d + 1, 1, UI_H - 2 * d - 2, AMBER, a);
    rect(UI_W - 1 - d, d + 1, 1, UI_H - 2 * d - 2, AMBER, a);
  }
  static const float RA[] = {0, .1f, .2f, .3f, .4f, 1}, RV[] = {0, 14, -12, 8, 0, 0};
  bell(12, 28, keyframes((e % 1200) / 1200.0f, RA, RV, 6), AMBER);
  static const float WA[] = {0, .2f, .6f, 1}, WV[] = {0, 1, 0, 0};
  int wa = (int)(keyframes((e % 1200) / 1200.0f, WA, WV, 4) * 256);
  for (int i = 0; i <= 24; i++) {                   // two arcs: M5 3 Q1 11 5 19 and its mirror
    float t = i / 24.0f, u = 1 - t;
    float x = u * u * 5 + 2 * u * t * 1 + t * t * 5, y = u * u * 3 + 2 * u * t * 11 + t * t * 19;
    pxa(4 + (int)x, 26 + (int)y, AMBER, wa);
    pxa(4 + 34 - 1 - (int)x, 26 + (int)y, AMBER, wa);
  }
  title(44, 6, v.target, AMBER);
  rateCards(v, 44, 21, TS_ALERT, now);
  char s[48];
  snprintf(s, sizeof s, "%s → %s · ECB %s", v.top, v.bottom, v.date);
  small(44, 62, s, GRAY);
  vrule(186, 8, 60);
  int w = textW(F_D20, "PRESS", 16);
  text(F_D20, 192 + (70 - w) / 2, 8, 20, "PRESS", CREAM, 16);
  ring(227, 41, 8, 1.5f, CREAM);
  disc(227, 41, 3, AMBER);
  smallCenter(192, 70, 58, "TO STOP", GRAY);
  float n = 0.5f - 0.5f * cosf((e % 900) / 900.0f * 2 * (float)M_PI);
  int nx = 266 + (int)lroundf(3 * n), na = (int)((0.4f + 0.6f * n) * 256);
  thick(nx + 2, 36, nx + 7, 41, AMBER, na);
  thick(nx + 7, 41, nx + 2, 46, AMBER, na);
  return true;
}

static bool drawMenu(const RateView &v, uint32_t now) {
  title(6, 6, "MENU", AMBER);
  small(6, 46, "HOLD", DIM1);
  small(6, 60, "= BACK", DIM1);
  vrule(52, 6, 64);
  int n = v.itemCount;
  if (!n) return false;
  if (v.sel != menuLastSel) {
    float p = clamp01((now - menuAt) / 160.0f);
    float cur = menuFrom + (menuLastSel - menuFrom) * easeOut(p);
    menuFrom = menuLastSel < 0 ? v.sel : cur;
    // wrapping round: roll the short way
    if (menuLastSel >= 0 && fabsf(v.sel - menuFrom) > n / 2.0f) menuFrom += v.sel > menuFrom ? n : -n;
    menuLastSel = v.sel;
    menuAt = now;
  }
  float p = clamp01((now - menuAt) / 160.0f);
  float pos = menuFrom + (v.sel - menuFrom) * easeOut(p);
  float off = pos - v.sel;                         // -1..1: how far the drum still has to roll
  int dy = (int)lroundf(-off * 30);
  // the slot
  rrect(58, 20, 204, 36, TILE_T, 2);
  rect(58, 38, 204, 18, TILE_B);
  rect(58, 37, 204, 1, SEAM);
  for (int k = -2; k <= 2; k++) {
    int i = ((v.sel + k) % n + n) % n;
    // in the slot: big
    int by = (int)lroundf(-off * 40) + k * 40;
    clip(58, 20, 262, 56);
    // the label: as big as fits next to its value
    const char *val = v.values && v.values[i] ? v.values[i] : "";
    int room = 256 - 68 - (val[0] ? smallW(val) + 10 : 0);
    if (textW(F_D30, v.items[i], 16) <= room) text(F_D30, 68, 22 + by, 32, v.items[i], CREAM, 16);
    else if (textW(F_D24, v.items[i], 16) <= room) text(F_D24, 68, 25 + by, 26, v.items[i], CREAM, 16);
    else text(F_D20, 68, 27 + by, 22, v.items[i], CREAM, 8);
    if (val[0]) smallRight(256, 32 + by, val, GRAY);
    // above and below the slot: small and dim
    int sy = k == 0 ? -100 : (k < 0 ? 5 + (k + 1) * 30 : 61 + (k - 1) * 30) + dy;
    clip(54, 4, 268, 19);
    small(64, sy, v.items[i], DIM2);
    clip(54, 57, 268, 72);
    small(64, sy, v.items[i], DIM2);
  }
  noClip();
  rect(58, 20, 3, 36, AMBER);
  rect(272, 6, 2, 64, RULE);
  int th = 64 / n;
  if (th < 6) th = 6;
  int ty = 6 + (int)lroundf((pos < 0 ? pos + n : pos >= n ? pos - n : pos) * (64 - th) / (n > 1 ? n - 1 : 1));
  rrect(271, ty, 4, th, AMBER, 1);
  return p < 1;
}

static void optIcon(int kind, int x, int y, uint16_t c) {
  switch (kind) {
    case 0:   // speaker with two waves
      for (int j = 0; j < 12; j++) {
        int w = j < 4 ? 4 + j : j < 8 ? 8 : 4 + (11 - j);
        if (j >= 4 && j < 8) rect(x, y + j, 8, 1, c);
        else rect(x + 8 - (w - 4) - 0, y + j, w - 4, 1, c);
      }
      rect(x, y + 4, 4, 4, c);
      for (int i = 0; i <= 10; i++) {
        float a = -0.9f + 1.8f * i / 10;
        pxa(x + 9 + (int)(2.5f * cosf(a)), y + 6 + (int)lroundf(2.5f * sinf(a)), c, 220);
        pxa(x + 9 + (int)(5 * cosf(a)), y + 6 + (int)lroundf(5 * sinf(a)), c, 220);
      }
      break;
    case 1:   // sun
      disc(x + 6, y + 6, 3, c);
      for (int i = 0; i < 8; i++) {
        float a = i * (float)M_PI / 4;
        line(x + 6 + 4.5f * cosf(a), y + 6 + 4.5f * sinf(a), x + 6 + 6 * cosf(a), y + 6 + 6 * sinf(a), c);
      }
      break;
    case 2: bell(x - 2, y - 2, 0, c); break;
    case 4: {  // a little line going up and down
      static const int8_t Y[] = {9, 6, 8, 3, 5, 1};
      for (int i = 0; i < 5; i++) line(x + i * 2.6f, y + Y[i], x + (i + 1) * 2.6f, y + Y[i + 1], c);
      rect(x, y + 12, 14, 1, c);
      break;
    }
    default:  // up / down arrows
      triangle(x, y, 7, 5, true, RED);
      triangle(x + 8, y + 6, 7, 5, false, GREEN);
  }
}

static bool drawOptions(const RateView &v, uint32_t now) {
  title(6, 6, "MENU", AMBER);
  // the biggest font that fits next to the rule at x 80
  const RFont *f = &F_D30;
  int lh = 32;
  if (textW(F_D30, v.optTitle, 16) > 70) { f = &F_D24; lh = 26; }
  if (textW(*f, v.optTitle, 16) > 70) { f = &F_D20; lh = 24; }
  if (textW(*f, v.optTitle, 16) > 70) { f = &F_D18; lh = 24; }
  text(*f, 6, 22 + (32 - lh) / 2, lh, v.optTitle, CREAM, 16);
  optIcon(v.optIcon, 6, 58, GRAY);
  vrule(80, 6, 64);
  int n = v.optCount;
  if (!n) return false;
  int gap = 4, bw = (172 - gap * (n - 1)) / n;
  if (v.optSel != optLastSel) {
    float p = clamp01((now - optAt) / 200.0f);
    optFrom = optLastSel < 0 ? v.optSel : optFrom + (optLastSel - optFrom) * easeOut(p);
    optLastSel = v.optSel;
    optAt = now;
  }
  float p = clamp01((now - optAt) / 200.0f);
  float pos = optFrom + (v.optSel - optFrom) * easeOut(p);
  for (int i = 0; i < n; i++) rrect(88 + i * (bw + gap), 22, bw, 26, C(0x151517), 2);
  int hx = 88 + (int)lroundf(pos * (bw + gap));
  rrect(hx, 22, bw, 26, C(0x2A2009), 2);
  rect(hx, 22, bw, 1, AMBER); rect(hx, 47, bw, 1, AMBER); rect(hx, 22, 1, 26, AMBER); rect(hx + bw - 1, 22, 1, 26, AMBER);
  for (int i = 0; i < n; i++) {
    int w = textW(F_B14, v.opts[i], 16);
    text(F_B14, 88 + i * (bw + gap) + (bw - w) / 2 + 1, 22, 26, v.opts[i], i == v.optSel ? AMBER : DIM1, 16);
  }
  small(88, 58, "PRESS = SAVE   ·   HOLD = BACK", DIM1);
  chevron(266, 14, true, GRAY);
  chevron(266, 56, false, GRAY);
  return p < 1;
}

static bool drawEdit(const RateView &v, uint32_t now) {
  bool dirOn = v.editDir && v.editPos < 0;
  if (v.editDir) {
    // the way round: from (flag, code) -> to, a place of its own
    if (dirOn) {
      rrect(1, 3, 30, 66, C(0x1D1A12), 2);
      rect(1, 3, 30, 1, AMBER); rect(1, 68, 30, 1, AMBER); rect(1, 3, 1, 66, AMBER); rect(30, 3, 1, 66, AMBER);
    }
    flag(4, 8, v.editCode);
    small(4, 26, v.editCode, dirOn ? AMBER : LABEL);
    triangle(12, 42, 7, 5, false, dirOn ? AMBER : GRAY);
    small(4, 53, v.editTo, dirOn ? AMBER : LABEL);
  } else {
    flag(4, 22, v.editCode);
    small(4, 42, v.editCode, LABEL);
  }
  flapSet(editRow, v.editText, now, 0);
  // colours: the digit being changed amber, leading zeros dim
  uint16_t fgs[20];
  int n = strlen(v.editText);
  bool lead = true;
  int dotAt = -1;
  for (int i = 0; i < n; i++) if (v.editText[i] == '.') dotAt = i;
  for (int i = 0; i < n; i++) {
    char c = v.editText[i];
    if (lead && c != '0' && c != ',') lead = false;
    if (dotAt >= 0 && i >= dotAt - 1) lead = false;
    fgs[i] = i == v.editPos ? AMBER : (lead ? DIM2 : CREAM);
  }
  bool moving = drawRow(editRow, 34, 19, 18, 8, 38, TS_NORMAL, now, fgs);
  int x = 34, cx = dirOn ? 11 : 34;
  for (int i = 0; i < n; i++) {
    int w = isDigitCard(v.editText[i]) ? 18 : 8;
    if (i == v.editPos) {
      cx = x + w / 2 - 5;
      rect(x, 19, w, 1, AMBER); rect(x, 56, w, 1, AMBER); rect(x, 19, 1, 38, AMBER); rect(x + w - 1, 19, 1, 38, AMBER);
    }
    x += w + 2;
  }
  float b = 0.5f - 0.5f * cosf((now % 1000) / 1000.0f * 2 * (float)M_PI);
  int bob = (int)lroundf(b);
  if (!dirOn) {
    triangle(cx, 9 - bob, 10, 6, true, AMBER);
    triangle(cx, 61 + bob, 10, 6, false, AMBER);
  }
  vrule(218, 6, 64);
  title(224, 6, v.editTitle1, AMBER, 16);
  title(224, 19, v.editTitle2, AMBER, 16);
  small(224, 44, "PRESS  NEXT", GRAY);
  small(224, 58, "HOLD   DONE", GRAY);
  return true || moving;
}

static bool drawBoot(const RateView &v, uint32_t now) {
  bool moving = false;
  bool detail = v.bootDetail[0] != 0;
  bool tiles = v.bootStep >= 1 && !detail;
  int chainY = 44, chainX = 75;
  if (tiles) {
    // the rate cards, scrambling until the rate is here, then locking
    moving |= rateCards(v, 77, 6, TS_NORMAL, now, !v.have);
    chainY = 50;
    chainX = 77;
  } else {
    // the word mark flaps in, 40 ms apart
    flapSet(wordRow, "RATE DESK", now, 40, true);
    static const TileStyle WS = TS_NORMAL;
    static uint16_t a[14 * 24], b[14 * 24];
    int x = 75;
    for (int i = 0; i < 9; i++) {
      char c = wordRow.cur[i];
      if (c == ' ') { x += 6 + 2; continue; }
      tileBuf(b, 14, 24, c, WS, F_D20, CREAM);
      int t = (int)(now - wordRow.at[i]);
      if (wordRow.at[i] && t < 240) {
        tileBuf(a, 14, 24, 0, WS, F_D20, CREAM);
        flapTile(x, 10, 14, 24, a, b, t);
        moving = true;
      } else blitTile(x, 10, 14, 24, b);
      x += 16;
    }
    if (detail) chainY = 38;
  }
  // WI-FI  ›  RATES  ›  HOME
  static const char *STEP[] = {"WI-FI", "RATES", "HOME"};
  int x = chainX;
  for (int pass = 0; pass < 2; pass++) {      // measure, then draw: a long reason moves the line left
  int x0 = x;
  for (int i = 0; i < 3; i++) {
    char s[96];
    uint16_t c = i < v.bootStep ? LABEL : i == v.bootStep ? (v.bootFailed ? C(0xFF5A4F) : AMBER) : DIM1;
    bool why = i == v.bootStep && v.bootFailed && detail;      // the reason, on the step itself
    if (i < v.bootStep) snprintf(s, sizeof s, "%s ✓", STEP[i]);
    else if (why) snprintf(s, sizeof s, "%s  %s", STEP[i], v.bootDetail);
    else if (i == v.bootStep && v.bootStatus[0]) snprintf(s, sizeof s, "%s %s", STEP[i], v.bootStatus);
    else snprintf(s, sizeof s, "%s", STEP[i]);
    x += pass ? small(x, chainY, s, c) : smallW(s);
    if (i == v.bootStep && !v.bootStatus[0] && !v.bootFailed) {
      x += pass ? small(x, chainY, "…", AMBER, (int)(256 * breathe(now, 1000, 0.2f))) : smallW("…");
      moving = true;
    }
    if (why) break;
    if (i < 2) x += pass ? small(x, chainY, "  ›  ", DIM1) : smallW("  ›  ");
  }
  if (!pass) { int over = x - (UI_W - 4); x = x0 - (over > 0 ? over : 0); if (x < 4) x = 4; }
  }
  if (detail && v.bootKeys[0]) small(4, 52, v.bootKeys, GRAY);
  rect(4, 66, 276, 2, C(0x1E1E22));
  if (v.bootProgress >= 0) {
    int w = (int)(276 * clamp01(v.bootProgress));
    if (w > 0) {
      glow(4, 66, w, 2, AMBER, 4, 150);
      rect(4, 66, w, 2, v.bootFailed ? C(0xFF5A4F) : AMBER);
    }
  }
  return true || moving;
}

static bool drawSetup(const RateView &v, uint32_t now) {
  // the code itself is drawn by the sketch at (1, 1), 74 x 74
  rrect(1, 1, 74, 74, WHITE, 2);
  text(F_D24, 86, 4, 26, v.title, CREAM, 8);
  small(86, 34, v.sub, GRAY);
  text(F_D20, 86, 50, 22, v.addr, AMBER, 8);
  if (v.hint[0]) smallRight(280, 61, v.hint, DIM2);
  return true;
}

void uiScanLine(uint16_t *fb, uint32_t now) {
  F = fb;
  noClip();
  float p = (now % 2800) / 2800.0f;
  float e = easeInOut(p);
  int y = 4 + (int)lroundf(e * 66);
  float a = p < 0.1f ? p / 0.1f * 0.8f : p > 0.9f ? (1 - p) / 0.1f * 0.8f : 0.8f;
  glow(4, y, 68, 2, AMBER, 4, (int)(a * 160));
  rect(4, y, 68, 2, AMBER, (int)(a * 256));
}

bool uiDraw(uint16_t *fb, const RateView &v, uint32_t now) {
  F = fb;
  noClip();
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = BG;
  if (v.screen != lastScreen) {
    if (v.screen == UI_CELEBRATE) celebAt = now;
    if (v.screen == UI_ALERT) alertAt = now;
    if (v.screen == UI_TREND) trendAt = now;
    if (v.screen == UI_RATE) arrowAt = now;
    if (v.screen == UI_MENU) menuLastSel = -1;
    if (v.screen == UI_OPTIONS) optLastSel = -1;
    if (v.screen == UI_EDIT) editRow.set = false;
    if (v.screen == UI_CONVERT) convRow.set = false;
    if (v.screen == UI_BOOT && lastScreen == (UiScreen)255) wordRow.set = true, memset(wordRow.cur, 0, sizeof wordRow.cur);
    lastScreen = v.screen;
    enterAt = now;
  }
  switch (v.screen) {
    case UI_BOOT: return drawBoot(v, now);
    case UI_SETUP:
    case UI_PHONE: return drawSetup(v, now);
    case UI_RATE: return drawRate(v, now);
    case UI_CONVERT: return drawConvert(v, now);
    case UI_TREND: return drawTrend(v, now);
    case UI_CELEBRATE: return drawCelebrate(v, now);
    case UI_ALERT: return drawAlert(v, now);
    case UI_MENU: return drawMenu(v, now);
    case UI_OPTIONS: return drawOptions(v, now);
    case UI_EDIT: return drawEdit(v, now);
  }
  return false;
}
