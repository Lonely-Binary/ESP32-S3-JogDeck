// Cosmos drawing. Positions, colours and timings are the design's
// (direction B "Planetarium", 284 x 76): see Ui.h.
#include "Ui.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "Assets.h"
#include "Astro.h"
#include "Stars.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif
#pragma GCC diagnostic ignored "-Wformat-truncation"

// ── Colours ─────────────────────────────────────────────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
static const uint16_t WHITE = C(0xFFFFFF), PALE = C(0xEEEEFF), DESC = C(0xD6D7EF), CYAN = C(0x6BD4FF);
static const uint16_t LAV = C(0x9094C2), GREY = C(0xC6C3C6), AMBER = C(0xFFB242), GREEN = C(0x4AE5AA);
static const uint16_t RED = C(0xFF6A5C), CONLINE = C(0x3F86A8), CONNAME = C(0x5AABD4), STARNAME = C(0xD4D6EC);
static const uint16_t TICK = C(0x3E92C4), RING = C(0xD8D8E4), DIVIDER = C(0x1C3848);
static const uint16_t DOTDIM = C(0x3C4068);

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
static int holeX = 0, holeY = 0, holeR2 = -1;   // a disc nothing is drawn into (the Sun, for what is behind it)
static inline void pxa(int x, int y, uint16_t c, int alpha) {
  if (x >= clipX0 && x < clipX1 && y >= clipY0 && y < clipY1 &&
      (holeR2 < 0 || (x - holeX) * (x - holeX) + (y - holeY) * (y - holeY) > holeR2))
    F[y * UI_W + x] = mix(F[y * UI_W + x], c, alpha);
}
static void rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) px(i, j, c);
}
static void recta(int x, int y, int w, int h, uint16_t c, int alpha) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) pxa(i, j, c, alpha);
}

// 4x4 ordered dither: a 24-bit colour to RGB565 at (x, y), as the design was made
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static uint16_t dither(int x, int y, float r, float g, float b) {
  float d = (BAYER[y & 3][x & 3] + 0.5f) / 16.0f;
  int R = (int)(r / 8.0f + d), G = (int)(g / 4.0f + d), B = (int)(b / 8.0f + d);
  R = R < 0 ? 0 : R > 31 ? 31 : R;
  G = G < 0 ? 0 : G > 63 ? 63 : G;
  B = B < 0 ? 0 : B > 31 ? 31 : B;
  return (uint16_t)((R << 11) | (G << 5) | B);
}

// A picture with alpha (or opaque); a = overall alpha 0..256
static void image(const LImage &im, int x, int y, int a = 256) {
  for (int j = 0; j < im.h; j++) {
    int yy = y + j;
    if (yy < clipY0 || yy >= clipY1) continue;
    for (int i = 0; i < im.w; i++) {
      int xx = x + i;
      if (xx < clipX0 || xx >= clipX1) continue;
      int k = j * im.w + i;
      int al = im.alpha ? im.alpha[k] : 255;
      if (!al) continue;
      pxa(xx, yy, im.px[k], (al + (al >> 7)) * a >> 8);
    }
  }
}
// Centred at (cx, cy)
static void imageC(const LImage &im, int cx, int cy, int a = 256) { image(im, cx - im.w / 2, cy - im.h / 2, a); }
// The same, but only the alpha, in one colour (tinted stars)
static void imageTint(const LImage &im, int x, int y, uint16_t c, int a = 256) {
  for (int j = 0; j < im.h; j++)
    for (int i = 0; i < im.w; i++) {
      int al = im.alpha[j * im.w + i];
      if (!al) continue;
      // keep the picture's own light: white centre, tinted glow
      uint16_t p = im.px[j * im.w + i];
      int lum = ((p >> 11) * 8 + ((p >> 5) & 63) * 4 + (p & 31) * 8) / 3;
      uint16_t col = lum > 235 ? mix(c, WHITE, 140) : c;
      pxa(x + i, y + j, col, (al + (al >> 7)) * a >> 8);
    }
}
// Scaled pictures are kept: the same picture at the same size is only worked out once
struct Scaled {
  const LImage *im;
  float s;
  int w, h;
  uint16_t *px;
  uint8_t *al;
  uint32_t used;
};
static Scaled cache[40];
static uint32_t cacheTick = 0;
static void *bigAlloc(size_t n) {
#ifdef ARDUINO
  return heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
#else
  return malloc(n);
#endif
}
static void scaleInto(const LImage &im, float s, int w, int h, uint16_t *out, uint8_t *outA);
static const Scaled *scaled(const LImage &im, float s) {
  int w = (int)(im.w * s + 0.5f), h = (int)(im.h * s + 0.5f);
  Scaled *slot = &cache[0];
  for (Scaled &c : cache) {
    if (c.im == &im && c.s == s) { c.used = ++cacheTick; return &c; }
    if (c.used < slot->used) slot = &c;
  }
  if (slot->im && (slot->w * slot->h < w * h)) { free(slot->px); free(slot->al); slot->px = nullptr; slot->al = nullptr; }
  if (!slot->px) {
    slot->px = (uint16_t *)bigAlloc(w * h * 2);
    slot->al = (uint8_t *)bigAlloc(w * h);
    if (!slot->px || !slot->al) { free(slot->px); free(slot->al); slot->px = nullptr; slot->al = nullptr; slot->im = nullptr; return nullptr; }
  }
  slot->im = &im;
  slot->s = s;
  slot->w = w;
  slot->h = h;
  slot->used = ++cacheTick;
  scaleInto(im, s, w, h, slot->px, slot->al);
  return slot;
}
// Scaled (bilinear, with alpha), centred at (cx, cy)
static void imageScaled(const LImage &im, float cx, float cy, float s, int a = 256) {
  if (s <= 0.02f) return;
  const Scaled *c = scaled(im, s);
  if (!c) return;
  int x0 = (int)floorf(cx - c->w / 2.0f), y0 = (int)floorf(cy - c->h / 2.0f);
  for (int j = 0; j < c->h; j++)
    for (int i = 0; i < c->w; i++) {
      int al = c->al[j * c->w + i];
      if (al) pxa(x0 + i, y0 + j, c->px[j * c->w + i], (al + (al >> 7)) * a >> 8);
    }
}
static void scaleInto(const LImage &im, float s, int w, int h, uint16_t *out, uint8_t *outA) {
  float sx = (float)im.w / w, sy = (float)im.h / h;        // source pixels per screen pixel
  int n = s < 1 ? 4 : 1;                                   // shrinking: average 4 x 4 samples
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      outA[j * w + i] = 0;
      out[j * w + i] = 0;
      float acc[4] = {0, 0, 0, 0};
      for (int sj = 0; sj < n; sj++)
        for (int si = 0; si < n; si++) {
          float u = (i + (si + 0.5f) / n) * sx - 0.5f, v = (j + (sj + 0.5f) / n) * sy - 0.5f;
          int iu = (int)floorf(u), iv = (int)floorf(v);
          float fu = u - iu, fv = v - iv;
          for (int q = 0; q < 4; q++) {
            int uu = iu + (q & 1), vv = iv + (q >> 1);
            if (uu < 0 || vv < 0 || uu >= im.w || vv >= im.h) continue;
            float wgt = ((q & 1) ? fu : 1 - fu) * ((q >> 1) ? fv : 1 - fv) / (n * n);
            int k = vv * im.w + uu;
            float al = (im.alpha ? im.alpha[k] : 255) / 255.0f * wgt;
            uint16_t p = im.px[k];
            acc[0] += ((p >> 11) & 31) * al;
            acc[1] += ((p >> 5) & 63) * al;
            acc[2] += (p & 31) * al;
            acc[3] += al;
          }
        }
      if (acc[3] < 0.004f) continue;
      out[j * w + i] = (uint16_t)(((int)(acc[0] / acc[3] + 0.5f) << 11) | ((int)(acc[1] / acc[3] + 0.5f) << 5) |
                                  (int)(acc[2] / acc[3] + 0.5f));
      int al = (int)(acc[3] * 255 + 0.5f);
      outA[j * w + i] = (uint8_t)(al > 255 ? 255 : al);
    }
}

// An anti-aliased line (Wu), alpha 0..256
static void lineAA(float x0, float y0, float x1, float y1, uint16_t c, int a) {
  float dx = x1 - x0, dy = y1 - y0;
  if (fabsf(dx) >= fabsf(dy)) {
    if (x1 < x0) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    float g = dx == 0 ? 0 : (y1 - y0) / (x1 - x0);
    for (int x = (int)roundf(x0); x <= (int)roundf(x1); x++) {
      float y = y0 + g * (x - x0);
      int yi = (int)floorf(y);
      float f = y - yi;
      pxa(x, yi, c, (int)(a * (1 - f)));
      pxa(x, yi + 1, c, (int)(a * f));
    }
  } else {
    if (y1 < y0) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    float g = (x1 - x0) / (y1 - y0);
    for (int y = (int)roundf(y0); y <= (int)roundf(y1); y++) {
      float x = x0 + g * (y - y0);
      int xi = (int)floorf(x);
      float f = x - xi;
      pxa(xi, y, c, (int)(a * (1 - f)));
      pxa(xi + 1, y, c, (int)(a * f));
    }
  }
}
// A 1-pixel ring, anti-aliased
static void ring(float cx, float cy, float r, uint16_t c, int a = 256) {
  int R = (int)ceilf(r + 1);
  for (int y = -R; y <= R; y++)
    for (int x = -R; x <= R; x++) {
      float d = fabsf(sqrtf((float)(x * x + y * y)) - r);
      if (d < 1) pxa((int)roundf(cx) + x, (int)roundf(cy) + y, c, (int)(a * (1 - d)));
    }
}
// A soft round glow (light falling off from the middle)
static void glow(float cx, float cy, float r, uint16_t c, int a) {
  int R = (int)ceilf(r);
  for (int y = -R; y <= R; y++)
    for (int x = -R; x <= R; x++) {
      float d = sqrtf((float)(x * x + y * y)) / r;
      if (d < 1) pxa((int)roundf(cx) + x, (int)roundf(cy) + y, c, (int)(a * (1 - d) * (1 - d)));
    }
}
static void disc(float cx, float cy, float r, uint16_t c, int a = 256) {
  int R = (int)ceilf(r + 1);
  for (int y = -R; y <= R; y++)
    for (int x = -R; x <= R; x++) {
      float d = sqrtf((float)(x * x + y * y)) - r;
      if (d < 0.5f) pxa((int)roundf(cx) + x, (int)roundf(cy) + y, c, d < -0.5f ? a : (int)(a * (0.5f - d)));
    }
}
static void triUp(int x, int y, uint16_t c) {      // 7 x 4, tip at the top (x is the middle)
  for (int j = 0; j < 4; j++) rect(x - j, y + j, 2 * j + 1, 1, c);
}
static void triDown(int x, int y, uint16_t c) {
  for (int j = 0; j < 4; j++) rect(x - 3 + j, y + j, 7 - 2 * j, 1, c);
}
// ── Text ────────────────────────────────────────────────────────────────────
static uint16_t nextCode(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint16_t r = (c & 31) << 6; r |= (*s++ & 63); return r; }
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) { uint16_t r = (c & 15) << 12; r |= (*s++ & 63) << 6; r |= (*s++ & 63); return r; }
  return '?';
}
static const LGlyph *glyphOf(const LFont &f, uint16_t code) {
  if (f.count >= 95 && code >= 32 && code < 127) return &f.glyphs[code - 32];   // full ASCII first, in order
  for (int i = f.count >= 95 ? 95 : 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return nullptr;
}
// Letter spacing (1/16 px) of each style: capitals in the small fonts are spaced out, as in the design
static int trackOf(const LFont &) { return 0; }
static int textW(const LFont &f, const char *s, int track) {
  int pen = 0;
  bool any = false;
  while (*s) {
    const LGlyph *g = glyphOf(f, nextCode(s));
    if (g) { pen += g->adv16 + track; any = true; }
  }
  if (any) pen -= track;
  return (pen + 8) / 16;
}
static int textW(const LFont &f, const char *s) { return textW(f, s, trackOf(f)); }
int uiTextW12(const char *s) { return textW(F12B, s); }
// Draw from x (the pen) on the baseline y. Returns the x after the text.
static int text(const LFont &f, int x, int y, const char *s, uint16_t col, int alpha = 256, int track = -1) {
  if (track < 0) track = trackOf(f);
  int pen = x * 16;
  while (*s) {
    const LGlyph *g = glyphOf(f, nextCode(s));
    if (!g) continue;
    int gx = (pen + 8) / 16 + g->x, gy = y + 1 + g->y;   // the design's text sits a pixel lower
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        int a = b[j * g->w + i];
        if (a) pxa(gx + i, gy + j, col, (a + (a >> 7)) * alpha >> 8);
      }
    pen += g->adv16 + track;
  }
  return (pen + 8) / 16;
}
static int textR(const LFont &f, int right, int y, const char *s, uint16_t col, int alpha = 256) {
  return text(f, right - textW(f, s), y, s, col, alpha);
}
// Words wrapped into lines of at most maxW; returns the number of lines drawn
static int textWrap(const LFont &f, int x, int y, int maxW, int lineH, const char *s, uint16_t col, int maxLines) {
  char line[96];
  int lines = 0;
  while (*s && lines < maxLines) {
    while (*s == ' ') s++;
    int n = 0, lastSpace = -1;
    const char *p = s;
    while (*p) {
      if (*p == ' ') {
        memcpy(line, s, p - s);
        line[p - s] = 0;
        if (textW(f, line) > maxW) break;
        lastSpace = (int)(p - s);
      }
      p++;
    }
    if (!*p) {
      snprintf(line, sizeof line, "%s", s);
      if (textW(f, line) <= maxW || lastSpace < 0) { text(f, x, y + lines * lineH, line, col); return lines + 1; }
    }
    n = lastSpace > 0 ? lastSpace : (int)strlen(s);
    if (n > (int)sizeof line - 1) n = sizeof line - 1;
    memcpy(line, s, n);
    line[n] = 0;
    text(f, x, y + lines * lineH, line, col);
    lines++;
    s += n;
  }
  return lines;
}
// A line that scrolls when it is wider than w (a slow marquee with pauses)
static void textScroll(const LFont &f, int x, int y, int w, const char *s, uint16_t col, uint32_t ms) {
  int tw = textW(f, s);
  if (tw <= w) { text(f, x, y, s, col); return; }
  int travel = tw - w + 4;
  uint32_t period = 2600 + travel * 45 + 2000;   // wait, roll, wait at the end
  uint32_t t = ms % period;
  int off = t < 2600 ? 0 : t < 2600 + (uint32_t)travel * 45 ? (int)((t - 2600) / 45) : travel;
  int ox0 = clipX0, ox1 = clipX1;
  clip(x > clipX0 ? x : clipX0, clipY0, x + w < clipX1 ? x + w : clipX1, clipY1);
  text(f, x - off, y, s, col);
  clip(ox0, clipY0, ox1, clipY1);
}

// ── Backgrounds ─────────────────────────────────────────────────────────────
static void background(const LImage &bg) { memcpy(F, bg.px, UI_W * UI_H * 2); }

// ── Fast scaled pictures for things that grow and shrink every frame ────────
// Each picture gets ready-made halves (1/2, 1/4, 1/8, built once); a frame then
// reads the level just bigger than needed with integer bilinear sampling, so a
// planet costs about the same at any size and nothing stalls.
struct Mip { uint16_t w, h; uint16_t *px; uint8_t *al; };
struct MipChain { const LImage *im; Mip lv[4]; int n; };
static MipChain mips[24];
static const MipChain *mipOf(const LImage &im) {
  for (MipChain &m : mips) if (m.im == &im) return &m;
  for (MipChain &m : mips) {
    if (m.im) continue;
    m.im = &im;
    m.n = 1;
    m.lv[0].w = im.w; m.lv[0].h = im.h; m.lv[0].px = (uint16_t *)im.px; m.lv[0].al = (uint8_t *)im.alpha;
    for (int k = 1; k < 4; k++) {
      const Mip &a = m.lv[k - 1];
      if (a.w < 4 || a.h < 4) break;
      Mip &b = m.lv[k];
      b.w = a.w / 2; b.h = a.h / 2;
      b.px = (uint16_t *)bigAlloc(b.w * b.h * 2);
      b.al = (uint8_t *)bigAlloc(b.w * b.h);
      if (!b.px || !b.al) break;
      for (int y = 0; y < b.h; y++)
        for (int x = 0; x < b.w; x++) {
          int r = 0, g = 0, bl = 0, at = 0;
          for (int q = 0; q < 4; q++) {
            int k2 = (2 * y + (q >> 1)) * a.w + 2 * x + (q & 1);
            int al = a.al ? a.al[k2] : 255;
            uint16_t c = a.px[k2];
            r += ((c >> 11) & 31) * al; g += ((c >> 5) & 63) * al; bl += (c & 31) * al; at += al;
          }
          b.al[y * b.w + x] = (uint8_t)(at / 4);
          b.px[y * b.w + x] = at ? (uint16_t)(((r + at / 2) / at) << 11 | ((g + at / 2) / at) << 5 | ((bl + at / 2) / at)) : 0;
        }
      m.n = k + 1;
    }
    return &m;
  }
  return nullptr;
}
static void imageFast(const LImage &im, float cx, float cy, float s, int a = 256) {
  const MipChain *m = mipOf(im);
  if (!m || s <= 0.01f) return;
  int k = 0;
  while (k + 1 < m->n && s * (1 << (k + 1)) <= 1.0f) k++;       // the smallest level still >= the size
  const Mip &L = m->lv[k];
  float sl = s * (1 << k);                                     // screen pixels per level pixel
  int w = (int)(im.w * s + 0.5f), h = (int)(im.h * s + 0.5f);
  if (w < 1 || h < 1) return;
  int x0 = (int)floorf(cx - w / 2.0f), y0 = (int)floorf(cy - h / 2.0f);
  int step = (int)(65536 / sl);                                // level pixels per screen pixel, 16.16
  for (int j = 0; j < h; j++) {
    int yy = y0 + j;
    if (yy < clipY0 || yy >= clipY1) continue;
    int v = (int)(((j + 0.5f) / sl - 0.5f) * 65536);
    int iv = v >> 16, fv = (v >> 8) & 255;
    if (v < 0) { iv = 0; fv = 0; }
    int iv1 = iv + 1 < L.h ? iv + 1 : iv;
    if (iv >= L.h) continue;
    int u = (int)((0.5f / sl - 0.5f) * 65536);
    for (int i = 0; i < w; i++, u += step) {
      int xx = x0 + i;
      if (xx < clipX0 || xx >= clipX1) continue;
      int iu = u >> 16, fu = (u >> 8) & 255;
      if (u < 0) { iu = 0; fu = 0; }
      if (iu >= L.w) continue;
      int iu1 = iu + 1 < L.w ? iu + 1 : iu;
      int k00 = iv * L.w + iu, k01 = iv * L.w + iu1, k10 = iv1 * L.w + iu, k11 = iv1 * L.w + iu1;
      int w00 = (256 - fu) * (256 - fv), w01 = fu * (256 - fv), w10 = (256 - fu) * fv, w11 = fu * fv;
      int a00 = L.al ? L.al[k00] : 255, a01 = L.al ? L.al[k01] : 255, a10 = L.al ? L.al[k10] : 255, a11 = L.al ? L.al[k11] : 255;
      int at = (a00 * w00 + a01 * w01 + a10 * w10 + a11 * w11) >> 16;   // 0..255
      if (at < 2) continue;
      int q00 = a00 * w00 >> 8, q01 = a01 * w01 >> 8, q10 = a10 * w10 >> 8, q11 = a11 * w11 >> 8;
      int sum = q00 + q01 + q10 + q11;
      if (!sum) continue;
      uint16_t c0 = L.px[k00], c1 = L.px[k01], c2 = L.px[k10], c3 = L.px[k11];
      int r = (((c0 >> 11) & 31) * q00 + ((c1 >> 11) & 31) * q01 + ((c2 >> 11) & 31) * q10 + ((c3 >> 11) & 31) * q11) / sum;
      int g = (((c0 >> 5) & 63) * q00 + ((c1 >> 5) & 63) * q01 + ((c2 >> 5) & 63) * q10 + ((c3 >> 5) & 63) * q11) / sum;
      int b = ((c0 & 31) * q00 + (c1 & 31) * q01 + (c2 & 31) * q10 + (c3 & 31) * q11) / sum;
      pxa(xx, yy, (uint16_t)(r << 11 | g << 5 | b), (at + (at >> 7)) * a >> 8);
    }
  }
}

// ── The clock: the solar system in 3D, the time on the right ───────────────
// A camera just above the planets' plane, looking past the Sun (half of it on
// the left edge) out along the orbits: the far side of each orbit is small and
// dim, the near side sweeps past the eye, so a planet coming round grows big.
// The planets start where they really are today and then run, the inner ones
// faster (each one's speed is 1 / sqrt(its year), so Neptune still moves).
// World units: the orbits' radii below; the Sun at (0, 0, 0), the plane y = 0.
static const float ORBIT_R[9] = {0, 1.15f, 1.6f, 2.1f, 2.65f, 3.9f, 5.0f, 6.0f, 6.9f};
static const float YEARS[9] = {0, 0.2408f, 0.6152f, 1.0f, 1.8809f, 11.862f, 29.457f, 84.011f, 164.79f};
static const float BODY_R[9] = {0, 0.09f, 0.14f, 0.15f, 0.12f, 0.40f, 0.34f, 0.25f, 0.25f};   // not to scale
static const uint32_t HALO[9] = {0, 0x9A9AA0, 0xF0D8A0, 0x4A9AF7, 0xE0603A, 0xE0B890, 0xE8D09A, 0x8EE0F0, 0x4A70F0};
// Turns of the Earth per second at each speed (0: still, today's real places)
static const float SPIN[5] = {0, 0.025f, 0.07f, 0.18f, 0.45f};
// The camera
static const float CAM[3] = {0.0f, 0.9f, -8.0f}, AIM[3] = {4.0f, -0.25f, 0.0f};
static const float FOCAL = 240, SUN_X = 4, SUN_Y = 34, NEAR_Z = 0.35f;
static float SCR_X = 0, SCR_Y = 0;     // set so the Sun lands at (SUN_X, SUN_Y)
static float sunZ = 0;                 // the Sun's distance from the eye
#define SUN_R2 (31 * 31)               // its disc on the screen (radius squared): what is behind stays out
static inline void behindSun(float z) { holeR2 = z > sunZ ? SUN_R2 : -1; holeX = SUN_X; holeY = SUN_Y; }
static float camF[3], camR[3], camU[3];

// A point in the plane (x, z) to the screen; returns its distance from the eye (0: behind)
static float project(float x, float y, float z, float &sx, float &sy) {
  float d[3] = {x - CAM[0], y - CAM[1], z - CAM[2]};
  float zc = d[0] * camF[0] + d[1] * camF[1] + d[2] * camF[2];
  if (zc < NEAR_Z) return 0;
  float xc = d[0] * camR[0] + d[1] * camR[1] + d[2] * camR[2];
  float yc = d[0] * camU[0] + d[1] * camU[1] + d[2] * camU[2];
  sx = SCR_X + FOCAL * xc / zc;
  sy = SCR_Y - FOCAL * yc / zc;
  return zc;
}

static void camSetup() {
  float f[3] = {AIM[0] - CAM[0], AIM[1] - CAM[1], AIM[2] - CAM[2]};
  float n = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
  for (int i = 0; i < 3; i++) camF[i] = f[i] / n;
  // right = up(0,1,0) x forward, up = forward x right
  camR[0] = camF[2]; camR[1] = 0; camR[2] = -camF[0];
  n = sqrtf(camR[0] * camR[0] + camR[2] * camR[2]);
  camR[0] /= n; camR[2] /= n;
  camU[0] = camF[1] * camR[2] - camF[2] * camR[1];
  camU[1] = camF[2] * camR[0] - camF[0] * camR[2];
  camU[2] = camF[0] * camR[1] - camF[1] * camR[0];
  float sx, sy;
  SCR_X = SCR_Y = 0;
  sunZ = project(0, 0, 0, sx, sy);
  SCR_X = SUN_X - sx;
  SCR_Y = SUN_Y - sy;
}
// A point with its brightness shared over the four pixels round it (smooth motion)
static void splat(float x, float y, uint16_t c, int a) {
  if (x < -1 || y < -1 || x >= UI_W || y >= UI_H) return;
  int xi = (int)floorf(x), yi = (int)floorf(y);
  float fx = x - xi, fy = y - yi;
  pxa(xi, yi, c, (int)(a * (1 - fx) * (1 - fy)));
  pxa(xi + 1, yi, c, (int)(a * fx * (1 - fy)));
  pxa(xi, yi + 1, c, (int)(a * (1 - fx) * fy));
  pxa(xi + 1, yi + 1, c, (int)(a * fx * fy));
}
static double spinTurns = 0;            // how far the planets have run, in Earth years
static uint32_t spinMs = 0;
static double lonAt = -1;
static float lon0[9];                   // today's real places (worked out once a minute)
struct Belt { float r, a; uint8_t b; };
static Belt belt[220];
// Orbit lines are sampled more finely where they come near the eye
static void orbitLine(float r, uint16_t c, int a0, bool far) {   // far: only the part behind the Sun
  int n = 900;
  for (int i = 0; i < n; i++) {
    float t = i * 6.2831853f / n, sx, sy;
    float z = project(r * cosf(t), 0, r * sinf(t), sx, sy);
    if (!z || (z > sunZ) != far) continue;
    float near = 6.0f / z;                       // nearer: brighter
    int a = (int)(a0 * (near > 2.2f ? 2.2f : near));
    if ((sx - SUN_X) * (sx - SUN_X) + (sy - SUN_Y) * (sy - SUN_Y) < SUN_R2) a /= 5;   // only a hint across the Sun
    splat(sx, sy, c, a > 255 ? 255 : a);
  }
}

#ifdef ARDUINO
#include <esp_timer.h>
static inline uint32_t usNow() { return (uint32_t)esp_timer_get_time(); }
#else
static inline uint32_t usNow() { return 0; }
#endif
uint32_t uiProf[6];                     // the slowest of each part since the last read (us): bg, belt, trails, planets, text
static void prof(int i, uint32_t &t) { uint32_t n = usNow(); if (n - t > uiProf[i]) uiProf[i] = n - t; t = n; }
static void solarSystem(const UiView &v, uint32_t ms) {
  uint32_t pt = usNow();
  float dt = spinMs ? (ms - spinMs) / 1000.0f : 0;
  spinMs = ms;
  if (dt > 0.2f) dt = 0.2f;
  bool still = v.orb == ORB_BIRTHDAY || v.speed <= 0;
  if (still) spinTurns = 0;             // back to the real places
  else spinTurns += SPIN[v.speed > 4 ? 4 : v.speed] * dt;
  if (fabs(v.now - lonAt) > 60) {
    lonAt = v.now;
    for (int b = MERCURY; b <= NEPTUNE; b++) lon0[b] = (float)(helioLon((BodyId)b, v.now) * 0.017453292519943295);
  }
  if (!camF[2]) camSetup();
  if (!belt[0].r) {                     // the asteroid belt: the same dots every time
    uint32_t r = 12345;
    for (Belt &d : belt) {
      r = r * 1103515245 + 12345; d.r = 3.0f + (r >> 16) % 1000 / 1000.0f * 0.55f;
      r = r * 1103515245 + 12345; d.a = (r >> 16) % 6283 / 1000.0f;
      r = r * 1103515245 + 12345; d.b = 50 + (r >> 16) % 90;
    }
  }
  // the space, the Sun's light and the orbits never change: drawn once
  static uint16_t *still0 = nullptr;
  if (still0) memcpy(F, still0, UI_W * UI_H * 2);
  else {
    background(IMG_BG_SPACE);
    glow(SUN_X, SUN_Y, 90, C(0xFF7A20), 60);
    glow(SUN_X, SUN_Y, 52, C(0xFFB040), 170);   // the Sun's own glow
    for (int b = MERCURY; b <= NEPTUNE; b++) orbitLine(ORBIT_R[b], C(0x3A78A0), 34, true);
    imageScaled(IMG_SUN_L, SUN_X + 0.5f, SUN_Y + 0.5f, 0.98f);
    for (int b = MERCURY; b <= NEPTUNE; b++) orbitLine(ORBIT_R[b], C(0x3A78A0), 34, false);
    still0 = (uint16_t *)bigAlloc(UI_W * UI_H * 2);
    if (still0) memcpy(still0, F, UI_W * UI_H * 2);
  }
  prof(0, pt);
  // the asteroid belt, turning a little slower than Mars
  float beltTurn = (float)(spinTurns * 6.2831853 / sqrt(4.6));
  for (const Belt &d : belt) {
    float t = d.a + beltTurn, sx, sy;
    float z = project(d.r * cosf(t), 0, d.r * sinf(t), sx, sy);
    if (!z) continue;
    behindSun(z);
    float near = 5.0f / z;
    int a = (int)(d.b * (near > 1.8f ? 1.8f : near));
    splat(sx, sy, C(0xB8AC98), a > 255 ? 255 : a);
  }
  prof(1, pt);
  // where the planets are, and how far from the eye
  float ang[9], px[9], py[9], pz[9];
  for (int b = MERCURY; b <= NEPTUNE; b++) {
    ang[b] = lon0[b] + (float)(spinTurns * 6.2831853 / sqrt(YEARS[b]));
    pz[b] = project(ORBIT_R[b] * cosf(ang[b]), 0, ORBIT_R[b] * sinf(ang[b]), px[b], py[b]);
  }
  // trails: the path just behind each planet, in its colour, fading
  if (!still) {
    float sp = SPIN[v.speed > 4 ? 4 : v.speed];
    for (int b = MERCURY; b <= NEPTUNE; b++) {
      float len = sp * 6.2831853f / sqrtf(YEARS[b]) * 1.2f;   // where it was 1.2 s ago
      if (len > 2.0f) len = 2.0f;
      if (len < 0.15f) len = 0.15f;
      int n = 70;
      for (int i = 1; i <= n; i++) {
        float t = ang[b] - len * i / n, sx, sy;
        float z = project(ORBIT_R[b] * cosf(t), 0, ORBIT_R[b] * sinf(t), sx, sy);
        if (!z) continue;
        behindSun(z);
        float f = 1 - (float)i / n;
        float w = 4.0f / z;                    // nearer: a wider, brighter trail
        int a = (int)(200 * f * f * (w > 1.5f ? 1.5f : w));
        splat(sx, sy, C(HALO[b]), a > 255 ? 255 : a);
        if (w > 1.2f) splat(sx, sy + 1, C(HALO[b]), a / 2);
      }
    }
  }
  holeR2 = -1;
  prof(2, pt);
  // far to near; the Sun (always the farthest-left thing, half off the screen) among them
  int order[9], n = 0;
  for (int b = MERCURY; b <= NEPTUNE; b++) if (pz[b]) order[n++] = b;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && pz[order[j]] > pz[order[j - 1]]; j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
  for (int k = 0; k < n; k++) {
    int b = order[k];
    behindSun(pz[b]);
    float d = 2 * BODY_R[b] * FOCAL / pz[b];         // its size on the screen
    if (px[b] < -d || px[b] > UI_W + d || py[b] < -d || py[b] > UI_H + d) continue;
    int a = (int)(256 * fminf(1.0f, 0.55f + 2.2f / pz[b]));
    glow(px[b], py[b], fminf(d * 0.9f + 3, 16), C(HALO[b]), a * 70 / 256);
    // big ones from the large pictures, small ones from the small
    float dd = fmaxf(2, d);
    bool large = dd > 13;
    const LImage &im = large ? *BODY_L[b] : *BODY_S[b];
    float discW = large ? 64.0f : 14.0f;             // the planet's width in the picture
    if (b == SATURN) discW = large ? 42.0f : 9.0f;    // (Saturn's pictures are mostly ring)
    imageFast(im, px[b] + 0.5f, py[b] + 0.5f, dd / discW, a);
    if (b == EARTH) {                                  // the Moon round the Earth
      float m = (float)(spinTurns * 6.2831853 * 3) + 1, mx, my;
      float mz = project(ORBIT_R[b] * cosf(ang[b]) + 0.28f * cosf(m), 0, ORBIT_R[b] * sinf(ang[b]) + 0.28f * sinf(m), mx, my);
      if (mz) {
        float md = fmaxf(1.2f, 0.035f * 2 * FOCAL / mz);
        disc(mx, my, md / 2, C(0xC8C8D0), mz < pz[b] ? 255 : 150);
      }
    }
  }
  holeR2 = -1;
  prof(3, pt);
}

// Text with a dark edge round it, so it reads over the planets flying behind.
// Each letter's coverage and its edge are worked out once and kept, so a frame
// draws every pixel of it in one pass.
struct EdgeGlyph { const LFont *f; uint16_t code; int8_t x, y; uint8_t w, h; uint8_t *cov, *edge; };
static EdgeGlyph edgeGlyphs[64];
static const EdgeGlyph *edgeOf(const LFont &f, uint16_t code) {
  for (EdgeGlyph &e : edgeGlyphs) if (e.f == &f && e.code == code) return &e;
  const LGlyph *g = glyphOf(f, code);
  if (!g) return nullptr;
  for (EdgeGlyph &e : edgeGlyphs) {
    if (e.f) continue;
    int w = g->w + 2, h = g->h + 2;
    e.cov = (uint8_t *)bigAlloc(w * h);
    e.edge = (uint8_t *)bigAlloc(w * h);
    if (!e.cov || !e.edge) return nullptr;
    memset(e.cov, 0, w * h);
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) e.cov[(j + 1) * w + i + 1] = b[j * g->w + i];
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) {
        int m = 0;
        for (int dj = -1; dj <= 1; dj++)
          for (int di = -1; di <= 1; di++) {
            int ii = i + di, jj = j + dj;
            if ((!di && !dj) || ii < 0 || jj < 0 || ii >= w || jj >= h) continue;
            int c = e.cov[jj * w + ii] * (di && dj ? 140 : 230) / 255;
            if (c > m) m = c;
          }
        e.edge[j * w + i] = (uint8_t)m;
      }
    e.f = &f; e.code = code; e.x = g->x - 1; e.y = g->y - 1; e.w = w; e.h = h;
    return &e;
  }
  return nullptr;
}
static void textEdge(const LFont &f, int x, int y, const char *s, uint16_t col) {
  const uint16_t EDGE = C(0x01030A);
  int pen = x * 16;
  while (*s) {
    uint16_t code = nextCode(s);
    const LGlyph *g = glyphOf(f, code);
    const EdgeGlyph *e = edgeOf(f, code);
    if (!g) continue;
    if (e) {
      int gx = (pen + 8) / 16 + e->x, gy = y + 1 + e->y;
      for (int j = 0; j < e->h; j++) {
        int yy = gy + j;
        if (yy < clipY0 || yy >= clipY1) continue;
        uint16_t *row = F + yy * UI_W;
        for (int i = 0; i < e->w; i++) {
          int xx = gx + i;
          int ea = e->edge[j * e->w + i], ca = e->cov[j * e->w + i];
          if ((!ea && !ca) || xx < clipX0 || xx >= clipX1) continue;
          uint16_t c = mix(row[xx], EDGE, ea + (ea >> 7));
          row[xx] = mix(c, col, ca + (ca >> 7));
        }
      }
    }
    pen += g->adv16 + trackOf(f);
  }
}
// The same in fixed digit cells (the time does not shake); returns the left edge
static int monoEdge(const LFont &f, int right, int y, const char *s, uint16_t col, int cell) {
  int w = 0;
  for (const char *p = s; *p; p++) {
    char one[2] = {*p, 0};
    w += (*p >= '0' && *p <= '9') ? cell : textW(f, one);
  }
  int x = right - w;
  for (const char *p = s; *p; p++) {
    char one[2] = {*p, 0};
    int cw = (*p >= '0' && *p <= '9') ? cell : textW(f, one);
    textEdge(f, x + (cw - textW(f, one)) / 2, y, one, col);
    x += cw;
  }
  return right - w;
}

static void clockScreen(const UiView &v, uint32_t ms) {
  solarSystem(v, ms);                   // the background too
  // the right side a little darker, so the text stands out from the planets
  for (int y = 0; y < UI_H; y++) {
    for (int x = 70; x < 100; x++) pxa(x, y, C(0x02040A), (x - 70) * 64 / 30);
    uint16_t *row = F + y * UI_W;
    for (int x = 100; x < UI_W; x++) { uint16_t c = row[x]; row[x] = ((c >> 1) & 0x7BEF) + ((c >> 2) & 0x39E7); }
  }
  // a few stars that twinkle
  static const uint16_t TW[6][2] = {{148, 8}, {201, 44}, {262, 4}, {121, 63}, {238, 47}, {96, 6}};
  for (int i = 0; i < 6; i++) {
    float t = sinf(ms / (700.0f + i * 130) + i * 1.7f);
    if (t > 0.3f) pxa(TW[i][0], TW[i][1], PALE, (int)(t * 160));
  }
  const int R = 280;
  if (v.orb == ORB_BIRTHDAY) {
    textEdge(F24B, R - textW(F24B, v.date1), 25, v.date1, WHITE);
    textEdge(F12B, R - textW(F12B, v.date2), 41, v.date2, GREY);
    textEdge(F12B, R - textW(F12B, v.line3), 56, v.line3, AMBER);
    textEdge(F12B, R - textW(F12B, v.line4), 72, v.line4, LAV);
    return;
  }
  // the time, big, and the hundredths of a second after it
  int cs = (int)(fmod(v.now, 1.0) * 100);
  if (cs < 0) cs = 0;
  if (cs > 99) cs = 99;
  char hs[4];
  snprintf(hs, sizeof hs, ".%02d", cs);
  int hx = monoEdge(F24B, R, 36, hs, CYAN, 16);
  int x0 = monoEdge(F36B, hx - 2, 36, v.date1, WHITE, 22);
  // the seconds running under it
  float sec = (float)fmod(v.now, 60.0) / 60.0f;
  int w = R - x0;
  recta(x0, 43, w, 1, DIVIDER, 220);
  int sw = (int)(w * sec);
  for (int i = 0; i < sw; i++) pxa(x0 + i, 43, CYAN, 70 + 150 * i / (sw ? sw : 1));
  pxa(x0 + sw, 43, WHITE, 255);
  pxa(x0 + sw, 42, CYAN, 90);
  pxa(x0 + sw, 44, CYAN, 90);
  // the date, big (or for a moment the speed just set)
  const char *d = v.line3[0] ? v.line3 : v.date2;
  textEdge(F24B, R - textW(F24B, d), 69, d, v.line3[0] ? CYAN : C(0x9FDDF5));
}

// ── The sky ─────────────────────────────────────────────────────────────────
#define SKY_CX 142        // the middle of the view
#define SKY_H0 62.0f      // the horizon's row
#define SKY_PX 2.73f      // pixels per degree across
#define SKY_PY 0.95f      // pixels per degree up
static const float DEGf = 0.017453292f;

const char *uiCompass(float h) {
  static const char *N[16] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  int i = (int)floorf(fmodf(h + 360.0f + 11.25f, 360.0f) / 22.5f) % 16;
  return N[i];
}
static const char *compass8(int i) {
  static const char *N[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return N[((i % 8) + 8) % 8];
}

// az/alt -> screen; false when far off the screen
static bool skyXY(float az, float alt, float heading, float &x, float &y) {
  float d = fmodf(az - heading + 540.0f, 360.0f) - 180.0f;
  x = SKY_CX + d * SKY_PX;
  y = SKY_H0 - alt * SKY_PY;
  return x > -40 && x < UI_W + 40;
}
static float groundAt(float az) {     // the hills' top row at an azimuth (they turn with the view)
  float a = az * DEGf;
  return 63.2f + 1.6f * sinf(a * 3 + 0.7f) + 1.1f * sinf(a * 7 + 2.1f) + 0.5f * sinf(a * 13);
}

struct SkyItem { float x, y; int kind, id; };   // kind 0 constellation label, 1 named star, 2 planet/Moon
static SkyItem aimItem;
static bool aimFound;

static float horizonFromVec(const Vec3 &h, float &az) {
  az = atan2f((float)h.y, (float)h.x) / DEGf;
  if (az < 0) az += 360;
  return asinf((float)(h.z > 1 ? 1 : h.z < -1 ? -1 : h.z)) / DEGf;
}

static void sky(const UiView &v, uint32_t ms) {
  float heading = v.heading;
  AltAz sunAA = bodyAltAz(SUN, v.now, v.lat, v.lon);
  bool day = sunAA.alt > -4;
  float dusk = sunAA.alt > 6 ? 1 : sunAA.alt < -10 ? 0 : (sunAA.alt + 10) / 16.0f;   // 0 night .. 1 day
  // the sky: a dithered gradient, night or day
  for (int y = 0; y < UI_H; y++) {
    float t = y / 60.0f;
    if (t > 1) t = 1;
    float nr = 3 + 5 * t, ng = 5 + 17 * t, nb = 14 + 44 * t;
    float dr = 16 + 25 * t, dg = 56 + 49 * t, db = 128 + 74 * t;
    float r = nr + (dr - nr) * dusk, g = ng + (dg - ng) * dusk, b = nb + (db - nb) * dusk;
    for (int x = 0; x < UI_W; x++) F[y * UI_W + x] = dither(x, y, r, g, b);
  }
  int starA = day ? (int)(256 * (1 - dusk * 0.55f)) : 256;
  Mat3 M = horizonMatrix(v.now, v.lat, v.lon);
  // the Milky Way: faint dots
  // unit vectors of every star and Milky Way dot, worked out once (in PSRAM on JogDeck)
  static float *vec = nullptr;
  if (!vec) {
    vec = (float *)malloc(sizeof(float) * 3 * (STAR_COUNT + GLOW_COUNT));
    if (!vec) return;
    for (int i = 0; i < STAR_COUNT + GLOW_COUNT; i++) {
      float ra, de;
      if (i < STAR_COUNT) { ra = STARS[i].ra * (360.0f / 65536.0f); de = STARS[i].dec * (90.0f / 32767.0f); }
      else { ra = GLOW[i - STAR_COUNT].ra * (360.0f / 65536.0f); de = GLOW[i - STAR_COUNT].dec * (90.0f / 32767.0f); }
      ra *= DEGf;
      de *= DEGf;
      vec[i * 3] = cosf(de) * cosf(ra);
      vec[i * 3 + 1] = cosf(de) * sinf(ra);
      vec[i * 3 + 2] = sinf(de);
    }
  }
  for (int i = 0; i < GLOW_COUNT; i++) {
    const GlowDot &g = GLOW[i];
    const float *u = vec + (STAR_COUNT + i) * 3;
    Vec3 h = apply(M, {u[0], u[1], u[2]});
    if (h.z < -0.02) continue;
    float az, alt = horizonFromVec(h, az), x, y;
    if (!skyXY(az, alt, heading, x, y)) continue;
    pxa((int)x, (int)y, C(0x7484B8), (int)(g.glow * 0.30f) * starA >> 8);
  }
  // project every star once
  static int16_t sx[STAR_COUNT], sy[STAR_COUNT];
  for (int i = 0; i < STAR_COUNT; i++) {
    const float *u = vec + i * 3;
    Vec3 h = apply(M, {u[0], u[1], u[2]});
    if (h.z < -0.02) { sx[i] = -999; continue; }
    float az, alt = horizonFromVec(h, az), x, y;
    if (alt < -1 || !skyXY(az, alt, heading, x, y)) { sx[i] = -999; continue; }
    sx[i] = (int16_t)lroundf(x);
    sy[i] = (int16_t)lroundf(y);
  }
  aimFound = false;
  float aimBest = 1e9f;
  // which constellations get their figure and name: the most striking ones in view, not crowding
  // each other, and the one in the middle (its name goes in the caption, its stars get rings)
  static float fame[CON_COUNT];
  static bool fameDone = false;
  if (!fameDone) {
    for (int e = 0; e < EDGE_COUNT; e++)
      for (int k = 0; k < 2; k++) {
        int i = EDGES[e][k];
        for (int c = 0; c < CON_COUNT; c++)
          if (e >= CONS[c].firstEdge && e < CONS[c].firstEdge + CONS[c].edges) fame[c] += powf(10, -0.4f * STARS[i].mag10 / 10.0f);
      }
    fameDone = true;
  }
  struct Lab { int c; float x, y; int tx, ty, w; };
  Lab labs[6];
  int nLab = 0, aimCon = -1;
  float aimConD = 1e9f;
  if (v.layer >= 1) {
    Lab cand[CON_COUNT];
    int nc = 0;
    for (int c = 0; c < CON_COUNT; c++) {
      const ConRec &k = CONS[c];
      if (!k.edges) continue;
      float ra = k.ra * (360.0f / 65536.0f) * DEGf, de = k.dec * (90.0f / 32767.0f) * DEGf;
      Vec3 h = apply(M, {cosf(de) * cosf(ra), cosf(de) * sinf(ra), sinf(de)});
      float az, alt = horizonFromVec(h, az), x, y;
      if (alt < 3 || alt > 64 || !skyXY(az, alt, heading, x, y)) continue;
      int w = textW(F12, k.name);
      int tx = (int)x - w / 2, ty = (int)y - 4;
      if (ty < 10) ty = 10;
      if (ty > 52) ty = 52;
      if (v.layer == 1) {
        float d = fabsf(x - SKY_CX) + fabsf(y - 34) * 0.4f;
        if (d < 30 && d < aimConD) { aimConD = d; aimCon = c; aimItem = {x, y, 0, c}; aimFound = true; aimBest = d; }
      }
      if (tx < 2 || tx + w > UI_W - 2) continue;
      cand[nc++] = {c, x, y, tx, ty, w};
    }
    // most striking first
    for (int i = 1; i < nc; i++)
      for (int j = i; j > 0 && fame[cand[j].c] > fame[cand[j - 1].c]; j--) { Lab t = cand[j]; cand[j] = cand[j - 1]; cand[j - 1] = t; }
    int maxLab = v.layer == 1 ? 2 : 3;
    for (int i = 0; i < nc && nLab < maxLab; i++) {
      const Lab &L = cand[i];
      if (L.c == aimCon) continue;
      if (L.tx + L.w > 214 && L.ty < 20) continue;          // the heading's corner
      bool clash = false;
      for (int j = 0; j < nLab; j++)
        if (L.tx < labs[j].tx + labs[j].w + 8 && labs[j].tx < L.tx + L.w + 8 && abs(L.ty - labs[j].ty) < 14) clash = true;
      if (!clash) labs[nLab++] = L;
    }
    for (int j = 0; j < nLab; j++) {
      const ConRec &k = CONS[labs[j].c];
      for (int e = k.firstEdge; e < k.firstEdge + k.edges; e++) {
        int a = EDGES[e][0], b = EDGES[e][1];
        if (sx[a] == -999 || sx[b] == -999) continue;
        float x0 = sx[a], y0 = sy[a], x1 = sx[b], y1 = sy[b];
        float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
        if (len < 7 || len > 150) continue;
        float g0 = (STARS[a].mag10 < 15 ? 4.5f : 3.0f) / len, g1 = (STARS[b].mag10 < 15 ? 4.5f : 3.0f) / len;
        lineAA(x0 + dx * g0, y0 + dy * g0, x1 - dx * g1, y1 - dy * g1, CONLINE, 170 * starA >> 8);
      }
    }
  }
  // the stars, faintest first
  for (int i = STAR_COUNT - 1; i >= 0; i--) {
    if (sx[i] == -999) continue;
    const StarRec &s = STARS[i];
    float mag = s.mag10 / 10.0f;
    if (day && mag > 2.5f) continue;
    int x = sx[i], y = sy[i];
    bool red = s.bv50 > 60;          // B-V above 1.2: orange and red stars
    uint16_t tint = red ? C(0xFF9B55) : s.bv50 < 0 ? C(0xCFE0FF) : WHITE;
    if (mag < 0.6f) {
      if (red) imageTint(IMG_STAR0, x - 6, y - 6, tint, starA); else imageC(IMG_STAR0, x, y, starA);
    } else if (mag < 1.6f) {
      if (red) imageTint(IMG_STAR1, x - 6, y - 6, tint, starA); else imageC(IMG_STAR1, x, y, starA);
    } else if (mag < 2.6f) {
      recta(x, y, 2, 2, tint, starA * 235 >> 8);
    } else if (mag < 3.6f) {
      pxa(x, y, tint, starA * 235 >> 8);
    } else {
      int a = (int)(200 - (mag - 3.6f) * 95);
      pxa(x, y, tint, a * starA >> 8);
    }
  }
  // the planets and the Moon
  for (int b = MERCURY; b <= MOON; b++) {
    if (b == EARTH || b == PLUTO) continue;
    AltAz p = bodyAltAz((BodyId)b, v.now, v.lat, v.lon);
    float x, y;
    if (p.alt < -2 || !skyXY((float)p.az, (float)p.alt, heading, x, y)) continue;
    if (b == MOON) {
      MoonPhase ph = moonPhase(v.now);
      int k = (int)lround(ph.age / 29.530589 * 8) % 8;
      glow(x, y, 9, C(0xB0B8D0), 60);
      imageScaled(*PHASE[k], x, y, 0.6f);
    } else {
      glow(x, y, 6, C(0xC0C8E0), 50);
      imageC(*BODY_S[b], (int)x, (int)y);
    }
    float d = fabsf(x - SKY_CX) + fabsf(y - 34) * 0.3f;
    if (v.layer >= 1 && d < 26 && d < aimBest) { aimBest = d; aimItem = {x, y, 2, b}; aimFound = true; }
  }
  // the Sun (by day, or just under the horizon at dusk)
  {
    float x, y;
    if (sunAA.alt > -8 && skyXY((float)sunAA.az, (float)sunAA.alt, heading, x, y)) {
      glow(x, y, 20, C(0xFFF2C0), 120);
      glow(x, y, 10, C(0xFFF4D0), 140);
      disc(x, y, 4.6f, C(0xFFE9A8));
    }
  }
  // names
  for (int j = 0; j < nLab; j++) text(F12, labs[j].tx, labs[j].ty, CONS[labs[j].c].name, CONNAME, starA);
  if (aimCon >= 0) {          // the one in the middle: small rings round its stars
    const ConRec &k = CONS[aimCon];
    for (int e = k.firstEdge; e < k.firstEdge + k.edges; e++)
      for (int q = 0; q < 2; q++) {
        int i = EDGES[e][q];
        if (sx[i] != -999 && sy[i] < 60) ring(sx[i] + 0.5f, sy[i] + 0.5f, 2.6f, RING, 150 * starA >> 8);
      }
  }
  if (v.layer >= 2) {
    for (int n = 0; n < NAMED_COUNT; n++) {
      int i = NAMED[n].star;
      if (sx[i] == -999 || sy[i] > 60 || STARS[i].mag10 > 15) continue;
      float d = (float)abs(sx[i] - SKY_CX) + (float)abs(sy[i] - 34) * 0.3f;
      if (d < 40 && d < aimBest) { aimBest = d; aimItem = {(float)sx[i], (float)sy[i], 1, n}; aimFound = true; }
    }
    // the bright stars' names (not the one in the caption), not crowding the others
    int shown = 0;
    for (int n = 0; n < NAMED_COUNT && shown < 2; n++) {
      int i = NAMED[n].star;
      if (sx[i] == -999 || sy[i] > 60 || STARS[i].mag10 > 15) continue;
      if (aimFound && aimItem.kind == 1 && aimItem.id == n) continue;
      int w = textW(F12, NAMED[n].name), tx = sx[i] - w / 2, ty = sy[i] - 6;
      if (ty < 10 || tx < 2 || tx + w > UI_W - 2 || (tx + w > 214 && ty < 20)) continue;
      bool clash = false;
      for (int j = 0; j < nLab; j++)
        if (tx < labs[j].tx + labs[j].w + 6 && labs[j].tx < tx + w + 6 && abs(ty - labs[j].ty) < 14) clash = true;
      if (clash || nLab >= 6) continue;
      labs[nLab++] = {-1, (float)sx[i], (float)sy[i], tx, ty, w};
      text(F12, tx, ty, NAMED[n].name, STARNAME, starA);
      shown++;
    }
  }
  if (aimFound && aimItem.kind != 0) ring(aimItem.x + 0.5f, aimItem.y + 0.5f, 6, RING, 220);

  // the ground: dark hills that turn with the view
  uint16_t ground = day ? C(0x081431) : C(0x000008), rim = day ? C(0x1B3F80) : C(0x060C22);
  for (int x = 0; x < UI_W; x++) {
    float az = heading + (x - SKY_CX) / SKY_PX;
    int top = (int)lroundf(groundAt(az));
    px(x, top - 1, rim);
    for (int y = top; y < UI_H; y++) px(x, y, ground);
  }
  // ticks every 45 degrees, and the aim tick in the middle
  for (int k = 0; k < 8; k++) {
    float x, y;
    if (!skyXY(k * 45.0f, 0, heading, x, y) || x < 2 || x > UI_W - 3) continue;
    rect((int)roundf(x), 61, 1, 3, TICK);
  }
  rect(SKY_CX, 64, 1, 3, PALE);
  // the heading, top right
  char hd[16];
  int hdeg = ((int)lroundf(heading) % 360 + 360) % 360;
  snprintf(hd, sizeof hd, "%s %d\xC2\xB0", compass8((int)lroundf(hdeg / 45.0f)), hdeg);
  textR(F12B, 279, 13, hd, PALE);

  // the bottom line: compass names, or what is in the middle
  char cap[128] = "";
  if (day) {
    snprintf(cap, sizeof cap, "DAYTIME \xC2\xB7 THIS IS WHERE THE STARS ARE RIGHT NOW");
  } else if (v.layer >= 1 && aimFound) {
    if (aimItem.kind == 0) {
      const ConRec &k = CONS[aimItem.id];
      snprintf(cap, sizeof cap, "%s \xC2\xB7 %s \xC2\xB7 %s", k.name, k.meaning, k.note);
    } else if (aimItem.kind == 1) {
      const NamedStar &n = NAMED[aimItem.id];
      if (n.ly > 0) {
        char ly[16];
        if (n.ly < 100) snprintf(ly, sizeof ly, "%g", n.ly);
        else snprintf(ly, sizeof ly, "%d", (int)n.ly);
        snprintf(cap, sizeof cap, "%s \xC2\xB7 %s \xC2\xB7 %s LY", n.name, n.note, ly);
      } else {
        snprintf(cap, sizeof cap, "%s \xC2\xB7 %s", n.name, n.note);
      }
    } else {
      int b = aimItem.id;
      RaDec p = geocentric((BodyId)b, v.now);
      static const char *PN[11] = {"SUN", "MERCURY", "VENUS", "EARTH", "MARS", "JUPITER", "SATURN", "URANUS", "NEPTUNE", "PLUTO", "MOON"};
      if (b == MOON)
        snprintf(cap, sizeof cap, "THE MOON \xC2\xB7 %d%% LIT \xC2\xB7 %d KM AWAY", (int)lround(moonPhase(v.now).lit * 100),
                 (int)(p.distKm / 1000) * 1000);
      else
        snprintf(cap, sizeof cap, "%s \xC2\xB7 A PLANET \xC2\xB7 %d MILLION KM AWAY", PN[b], (int)lround(p.distKm / 1e6));
    }
    for (char *q = cap; *q; q++) if (*q >= 'a' && *q <= 'z') *q -= 32;
  }
  if (cap[0]) {
    textScroll(F12B, 8, 73, 272, cap, PALE, ms);
  } else {
    for (int k = 0; k < 8; k++) {
      float x, y;
      if (!skyXY(k * 45.0f, 0, heading, x, y) || x < -6 || x > UI_W + 6) continue;
      const char *n = compass8(k);
      int w = textW(F12B, n);
      int tx = (int)roundf(x) - w / 2;
      if (tx < 4) tx = 4;
      if (tx + w > 280) tx = 280 - w;
      bool mid = fabsf(x - SKY_CX) < 12;
      text(F12B, tx, 73, n, mid ? PALE : CYAN);
    }
  }
}

// ── Planet cards ────────────────────────────────────────────────────────────
static void bodyBig(int body, int cx, int cy, uint32_t ms) {
  if (body == JUPITER) image(*IMG_JUPITER_SPIN[(ms / 83) % 12], cx - 32, cy - 32);
  else if (body == EARTH) image(*IMG_EARTH_SPIN[(ms / 100) % 12], cx - 32, cy - 32);
  else {   // the same 56 px as the spinning ones; the small worlds a little smaller
    static const float S[11] = {0.86f, 0.69f, 0.8f, 0.8f, 0.74f, 0.8f, 0.89f, 0.8f, 0.8f, 0.69f, 0.69f};
    imageScaled(*BODY_L[body], cx, cy, S[body]);
  }
}
static void pageDots(int page, int pages) {     // bottom right: a small dot a page, the page shown lit
  for (int i = 0; i < pages; i++) {
    int x = 278 - (int)lroundf((pages - 1 - i) * 4.6f);
    if (i == page) rect(x - 1, 70, 3, 3, CYAN);
    else rect(x, 71, 2, 2, DOTDIM);
  }
}
static void card(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  bodyBig(v.body, 37, 38, ms);
  textR(F12B, 279, 14, v.cardIndex, LAV);
  if (v.page == 0) {
    char name[16];
    static const char *PN[11] = {"SUN", "MERCURY", "VENUS", "EARTH", "MARS", "JUPITER", "SATURN", "URANUS", "NEPTUNE", "PLUTO", "MOON"};
    snprintf(name, sizeof name, "%s", PN[v.body]);
    text(F24B, 86, 29, name, WHITE);
    textWrap(F12B, 86, 47, 194, 14, v.blurb, DESC, 2);
  } else {
    text(F12B, 86, 19, v.factLabel, CYAN);
    text(F24B, 86, 44, v.factBig, WHITE);
    text(F12B, 86, 63, v.factSub, LAV);
    if (v.earthDot > 0) disc(270, 20, v.earthDot, C(0x4A9AF7));
  }
  pageDots(v.page, v.pages);
}

// ── Quiz ────────────────────────────────────────────────────────────────────
static void tinted(uint16_t tint, int strength) {   // the result screens: the colour fading to the right
  background(IMG_BG_SPACE);
  for (int y = 0; y < UI_H; y++)
    for (int x = 0; x < UI_W; x++) {
      int a = strength * (UI_W + 60 - x) / (UI_W + 60) * (UI_H + 40 - y) / (UI_H + 40);
      int d = BAYER[y & 3][x & 3] - 8;
      pxa(x, y, tint, a + d);
    }
}
static void quizPicture(int body, int cx, int cy) {
  if (body < 0) return;
  const LImage &im = *BODY_L[body];
  imageScaled(im, cx, cy, body == SATURN ? 0.56f : 0.62f);
}
static void quiz(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  text(F12B, 8, 14, "QUIZ", CYAN);
  textScroll(F12B, 42, 14, 238, v.question, PALE, ms);
  text(F24B, 8, 46, v.answer, WHITE);
  text(F12B, 8, 67, v.answerIndex, LAV);
  if (v.streak > 0) {
    char s[16];
    snprintf(s, sizeof s, "STREAK %d", v.streak);
    text(F12B, 52, 67, s, AMBER);
  }
  quizPicture(v.answerBody, 242, 39);
  triUp(276, 21, CYAN);
  triDown(276, 56, CYAN);
}
static void quizResult(const UiView &v, uint32_t ms) {
  tinted(v.correct ? C(0x1E8C64) : C(0x8C2828), 110);
  text(F24B, 8, 34, v.correct ? "CORRECT!" : "NOT QUITE", v.correct ? GREEN : RED);
  text(F12B, 8, 51, v.resultLine, PALE);
  if (v.correct) {
    char s[16];
    snprintf(s, sizeof s, "STREAK %d", v.streak);
    text(F12B, 8, 67, s, AMBER);
  } else {
    text(F12B, 8, 67, "STREAK RESET", LAV);
  }
  textR(F12B, 279, 67, "PRESS \xC2\xB7 NEXT", LAV);
  quizPicture(v.answerBody, 244, 31);
  if (v.correct) {
    uint32_t t = (int32_t)(ms - v.resultAt) < 0 ? 0 : ms - v.resultAt;   // (resultAt may be a moment newer)
    if (t < 600) image(*IMG_CONFETTI[t / 60], 212, 0);
  }
}

// ── Events ──────────────────────────────────────────────────────────────────
static const LImage &eventIcon(const UiView &v) {
  switch (v.evKind) {
    case EV_SOLAR: return v.evName[0] == 'A' || v.evName[0] == 'R' ? IMG_EV_ANNULAR : IMG_EV_TOTAL;
    case EV_LUNAR: return IMG_EV_FULL;
    case EV_METEOR: return IMG_EV_METEOR;
    case EV_FULL: return IMG_EV_FULL;
    case EV_NEW: return IMG_EV_NEW;
    default: return IMG_EV_OPPOSITION;
  }
}
static void eventPicture(const UiView &v, int cx, int cy) {
  if (v.evKind == EV_OPPOSITION || v.evKind == EV_CONJUNCTION) {
    glow(cx, cy, 16, C(0x8090B0), 50);
    imageScaled(*BODY_L[v.evPlanet], cx, cy, v.evPlanet == SATURN ? 0.42f : 0.46f);
  } else if (v.evKind == EV_FULL || v.evKind == EV_NEW) {
    imageC(*PHASE[v.evMoonPhase], cx, cy);
  } else {
    imageC(eventIcon(v), cx, cy);
  }
}
static void listDots(int i, int n, int x) {     // where we are in a list, on the right edge
  if (n <= 1) return;
  int h = n * 4;
  if (h > 64) h = 64;
  int y0 = 38 - h / 2;
  for (int k = 0; k < n && k < 16; k++) {
    int y = y0 + k * h / (n < 16 ? n : 16);
    if (k == (n <= 16 ? i : i * 16 / n)) rect(x, y, 2, 4, CYAN);
    else rect(x, y + 1, 1, 1, DOTDIM);
  }
}
static uint16_t toneColour(int t) { return t == 0 ? GREEN : t == 2 ? AMBER : LAV; }
static void eventsList(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  eventPicture(v, 30, 38);
  text(F12B, 58, 20, v.evTop, LAV);
  int w = textW(F24B, v.evName);
  if (w > 158) {
    clip(0, 0, 220, UI_H);
    textScroll(F24B, 58, 45, 158, v.evName, WHITE, ms);
    noClip();
  } else {
    text(F24B, 58, 45, v.evName, WHITE);
  }
  textScroll(F12B, 58, 63, 158, v.evLine, toneColour(v.evTone), ms);
  rect(222, 8, 1, 61, DIVIDER);
  textR(F12B, 270, 24, v.evIn, LAV);
  textR(F24B, 270, 47, v.evNum, CYAN);
  textR(F12B, 270, 62, v.evUnit, LAV);
  listDots(v.evIndex, v.evCount, 281);
}
// A streak that brightens towards its head (x1, y1)
static void streak(float x0, float y0, float x1, float y1, uint16_t c, int a) {
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int)(sqrtf(dx * dx + dy * dy) * 2) + 1;
  for (int i = 0; i <= n; i++) {
    float f = (float)i / n, x = x0 + dx * f, y = y0 + dy * f;
    int al = (int)(a * (0.25f + 0.75f * f) * 0.5f);
    int ix = (int)floorf(x), iy = (int)roundf(y);
    float fx = x - ix;
    pxa(ix, iy, c, (int)(al * (1 - fx)));
    pxa(ix + 1, iy, c, (int)(al * fx));
  }
}
static void meteorPicture(const UiView &v, uint32_t ms) {
  // the radiant: streaks running away from one point above the horizon
  rect(0, 62, 96, 1, C(0x2A5E78));
  text(F12B, 46, 73, "RADIANT", LAV);
  rect(70, 21, 2, 2, C(0xFFB242));
  static const int8_t SEG[7][4] = {{58, 31, 49, 61}, {63, 29, 62, 37}, {61, 47, 57, 61}, {69, 32, 69, 52},
                                   {72, 46, 77, 62}, {77, 40, 85, 62}, {80, 30, 93, 56}};
  for (int i = 0; i < 7; i++) streak(SEG[i][0], SEG[i][1], SEG[i][2], SEG[i][3], C(0xCFE8F5), 256);
  (void)v;
  // now and then one streak flares, as a meteor
  uint32_t t = ms % 2600;
  if (t < 450) {
    const int8_t *q = SEG[(ms / 2600) % 7];
    float f = t / 450.0f;
    streak(q[0], q[1], q[0] + (q[2] - q[0]) * f, q[1] + (q[3] - q[1]) * f, WHITE, (int)(256 * (1 - f * 0.5f)));
  }
}
static void eventDetail(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  if (v.evKind == EV_METEOR) meteorPicture(v, ms);
  else eventPicture(v, 44, 38);
  text(F12B, 104, 13, v.dLabel, CYAN);
  clip(0, 0, 278, UI_H);
  text(F24B, 104, 37, v.evName, WHITE);
  noClip();
  int x = 104;
  uint16_t c1 = v.dTone1 == 1 ? AMBER : v.dTone1 == 2 ? GREEN : PALE;
  if (v.dKey1[0]) x = text(F12B, 104, 55, v.dKey1, v.dTone1 == 1 ? AMBER : WHITE) + 8;
  textScroll(F12B, x, 55, 278 - x, v.dText1, c1, ms);
  textScroll(F12B, 104, 70, 172, v.dText2, LAV, ms);
  if (v.dPages > 1) {
    for (int i = 0; i < v.dPages; i++) {
      if (i == v.dPage) rect(281, 22 + i * 8, 2, 5, CYAN);
      else rect(281, 24 + i * 8, 2, 2, DOTDIM);
    }
  }
}
static void reminder(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  imageTint(*IMG_PULSE[(ms / 100) % 8], -8, 0, C(0x3C8CB0));      // rings spreading from the picture
  if (v.evKind == EV_METEOR) {
    streak(21, 27, 54, 51, C(0xBFE4F4), 256);
    imageC(IMG_STAR1, 36, 42);
  } else {
    eventPicture(v, 30, 38);
  }
  text(F12B, 66, 17, v.dLabel, CYAN);
  text(F24B, 66, 42, v.evName, WHITE);
  textScroll(F12B, 66, 61, 212, v.dText1, PALE, ms);
}

// ── The menu: a carousel of icons ───────────────────────────────────────────
static float menuPos = -1;
static uint32_t menuMs = 0;
static void menu(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  // slide to the chosen item
  float dt = menuMs ? (ms - menuMs) / 1000.0f : 1;
  menuMs = ms;
  if (menuPos < 0 || fabsf(menuPos - v.item) > 2.5f) menuPos = (float)v.item;
  menuPos += (v.item - menuPos) * (1 - expf(-dt * 14));
  if (fabsf(menuPos - v.item) < 0.01f) menuPos = (float)v.item;
  glow(56, 38, 26, C(0x2A5A80), 70);
  for (int k = -2; k <= 3; k++) {
    int i = (int)floorf(menuPos) + k;
    float d = i - menuPos;                      // 0 in the middle, + to the right
    if (d < -1.4f || d > 2.6f) continue;
    int idx = ((i % v.itemCount) + v.itemCount) % v.itemCount;
    float x, s, a;
    if (d <= 0) { x = 56 + d * 42; s = 1 + d * 0.38f; a = 1 + d * 0.55f; }
    else if (d <= 1) { x = 56 + d * 43; s = 1 - d * 0.38f; a = 1 - d * 0.25f; }
    else { x = 99 + (d - 1) * 37; s = 0.62f - (d - 1) * 0.17f; a = 0.75f - (d - 1) * 0.35f; }
    if (a <= 0.02f) continue;
    imageScaled(*MENU_ICON[idx], x, 38, s, (int)(a * 256));
  }
  char n[12];
  snprintf(n, sizeof n, "%d / %d", v.item + 1, v.itemCount);
  textR(F12B, 279, 12, n, LAV);
  textR(F24B, 279, 40, v.itemName, WHITE);
  textR(F12B, 279, 58, v.itemSub, CYAN);
}

// ── First use and messages ──────────────────────────────────────────────────
static void welcome(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  glow(19, 50, 20, C(0x1A4C80), 90);
  ring(19.5f, 50.5f, 13, C(0x2E5E7E), 200);
  imageScaled(*IMG_EARTH_SPIN[(ms / 100) % 12], 19.5f, 50.5f, 0.34f);
  (void)v;
  text(F12B, 8, 16, "WELCOME TO COSMOS", CYAN);
  text(F24B, 40, 45, "Scan to begin", WHITE);
  text(F12B, 40, 63, "SET YOUR CITY & TIME ZONE", PALE);
  rect(208, 0, 76, 76, WHITE);
}
static void message(const UiView &v, uint32_t ms) {
  background(IMG_BG_SPACE);
  int right = v.qrSpace ? 200 : 279;
  if (v.corner[0]) text(F12B, 8, 16, v.corner, CYAN);
  text(F24B, 8, 44, v.big, WHITE);
  textScroll(F12B, 8, 60, right - 8, v.line1, PALE, ms);
  textScroll(F12B, 8, 73, right - 8, v.line2, LAV, ms);
  if (v.qrSpace) rect(208, 0, 76, 76, WHITE);
}

bool uiDraw(uint16_t *fb, const UiView &v, uint32_t ms) {
  F = fb;
  noClip();
  switch (v.screen) {
    case UI_ORRERY: clockScreen(v, ms); return true;
    case UI_SKY: sky(v, ms); return true;
    case UI_CARD: card(v, ms); return v.body == JUPITER || v.body == EARTH;
    case UI_QUIZ: quiz(v, ms); return textW(F12B, v.question) > 238;
    case UI_QUIZ_RESULT: quizResult(v, ms); return (int32_t)(ms - v.resultAt) < 700;
    case UI_EVENTS: eventsList(v, ms); return textW(F24B, v.evName) > 158 || textW(F12B, v.evLine) > 158;
    case UI_EVENT: eventDetail(v, ms); return true;
    case UI_REMINDER: reminder(v, ms); return true;
    case UI_MENU: menu(v, ms); return fabsf(menuPos - v.item) > 0.01f;
    case UI_WELCOME: welcome(v, ms); return true;
    case UI_MESSAGE: message(v, ms); return true;
  }
  return false;
}
