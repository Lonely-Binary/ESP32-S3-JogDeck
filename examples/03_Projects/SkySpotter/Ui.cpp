// SkySpotter drawing. Positions, colours and sizes are the design's
// (direction C, "Glass cockpit", 284 x 76): see the README's design notes.
#include "Ui.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Assets.h"

// ── Colours ─────────────────────────────────────────────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
static const uint16_t BG = C(0x081024), WHITE = C(0xEEF3FF), CYAN = C(0x38D9FF), MAGENTA = C(0xFF5FD2);
static const uint16_t MUTED = C(0x7FB8CC), RING = C(0x1E5C78), GREEN = C(0x5BE37D), AMBER = C(0xFFC24D);
static const uint16_t PANEL = C(0x13234A), LIGHT = C(0xB9C4DC), DIM = C(0x8A97B4), DIMBOX = C(0x3A6A80);
static const uint16_t AMBER_BG = C(0x3A2A0A), PURPLE = C(0xB79CFF), ORANGE = C(0xFF8A5B), STAR = C(0x8090B0);
static const uint16_t RARE_DISC = C(0x2A2208);

static uint16_t mix(uint16_t a, uint16_t b, int alpha) {    // b over a, alpha 0..256
  if (alpha <= 0) return a;
  if (alpha >= 256) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (((br - ar) * alpha) >> 8), g = ag + (((bg - ag) * alpha) >> 8), bl = ab + (((bb - ab) * alpha) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

// ── Pixels ──────────────────────────────────────────────────────────────────
static uint16_t *F;
static int clipX1 = UI_W;     // text cut at this x (see textCut)
static uint8_t *maskBuf = nullptr;   // set: draw coverage into this 64 x 64 mask instead
static inline void pxa(int x, int y, uint16_t c, int alpha = 256) {
  if (maskBuf) {
    if (x >= 0 && x < 64 && y >= 0 && y < 64 && alpha > 0) {
      int a = alpha > 255 ? 255 : alpha;
      if (a > maskBuf[y * 64 + x]) maskBuf[y * 64 + x] = (uint8_t)a;
    }
    return;
  }
  if (x >= 0 && x < clipX1 && y >= 0 && y < UI_H && alpha > 0) F[y * UI_W + x] = mix(F[y * UI_W + x], c, alpha);
}
static void rect(int x, int y, int w, int h, uint16_t c, int alpha = 256) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) pxa(i, j, c, alpha);
}
// A filled rounded rectangle (anti-aliased corners)
static void rrect(int x, int y, int w, int h, float r, uint16_t c) {
  if (r > w / 2.0f) r = w / 2.0f;
  if (r > h / 2.0f) r = h / 2.0f;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      float px = i + 0.5f, py = j + 0.5f;
      float cx = px < r ? r : px > w - r ? w - r : px, cy = py < r ? r : py > h - r ? h - r : py;
      float d = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
      float a = r + 0.5f - d;
      if (a > 0) pxa(x + i, y + j, c, a >= 1 ? 256 : (int)(a * 256));
    }
}
// A rounded outline t pixels thick (CSS border with border-radius)
static void rbox(int x, int y, int w, int h, float r, int t, uint16_t c) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      float px = i + 0.5f, py = j + 0.5f;
      float cx = px < r ? r : px > w - r ? w - r : px, cy = py < r ? r : py > h - r ? h - r : py;
      float d = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
      float outer = r > 0 ? r + 0.5f - d : 1;       // inside the outer edge
      float ir = r - t > 0 ? r - t : 0;
      float icx = px < t + ir ? t + ir : px > w - t - ir ? w - t - ir : px;
      float icy = py < t + ir ? t + ir : py > h - t - ir ? h - t - ir : py;
      float di = sqrtf((px - icx) * (px - icx) + (py - icy) * (py - icy));
      bool insideInner = px > t && px < w - t && py > t && py < h - t;
      float inner = insideInner ? (ir > 0 ? di - ir + 0.5f : 0) : 1;   // outside the inner edge
      float a = fminf(fminf(outer, 1), fminf(inner, 1));
      if (a > 0) pxa(x + i, y + j, c, (int)(a * 256));
    }
}
// A ring: a circle's border from radius rIn to rOut around (cx, cy), 4 x 4
// samples a pixel. dashes > 0: that many dashes round the circle (dash = 58 %).
static void ring(float cx, float cy, float rIn, float rOut, uint16_t c, int dashes = 0, int alpha = 256) {
  int x0 = (int)floorf(cx - rOut - 1), x1 = (int)ceilf(cx + rOut + 1);
  int y0 = (int)floorf(cy - rOut - 1), y1 = (int)ceilf(cy + rOut + 1);
  if (y0 < 0) y0 = 0;
  if (y1 > UI_H) y1 = UI_H;
  if (x0 < 0) x0 = 0;
  if (x1 > UI_W) x1 = UI_W;
  for (int y = y0; y < y1; y++)
    for (int x = x0; x < x1; x++) {
      float dx0 = x + 0.5f - cx, dy0 = y + 0.5f - cy;
      float d0 = sqrtf(dx0 * dx0 + dy0 * dy0);
      if (d0 < rIn - 1 || d0 > rOut + 1) continue;
      int n = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          float dx = x + (sx + 0.5f) / 4 - cx, dy = y + (sy + 0.5f) / 4 - cy;
          float d = sqrtf(dx * dx + dy * dy);
          if (d < rIn || d > rOut) continue;
          if (dashes) {
            float a = atan2f(dx, -dy) / (2 * (float)M_PI) + 0.5f;   // 0..1 from the bottom, clockwise
            float f = a * dashes + 0.29f;
            if (f - floorf(f) > 0.58f) continue;
          }
          n++;
        }
      if (n) pxa(x, y, c, n * 16 * alpha / 256);
    }
}
static void disc(float cx, float cy, float r, uint16_t c) { ring(cx, cy, 0, r, c); }

// ── Polygons (aircraft, triangles), 4 x 4 samples a pixel ───────────────────
// Each polygon paints its samples fg (1) or bg (2); later ones paint over.
#define MAXP 28
struct Poly { int n; float x[MAXP], y[MAXP]; uint8_t bg; };
static uint8_t sampleRow[(UI_W + 2) * 4];
static void fillPolys(const Poly *ps, int count, uint16_t fg, uint16_t bgCol, int alpha = 256) {
  float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
  for (int k = 0; k < count; k++)
    for (int i = 0; i < ps[k].n; i++) {
      minX = fminf(minX, ps[k].x[i]); maxX = fmaxf(maxX, ps[k].x[i]);
      minY = fminf(minY, ps[k].y[i]); maxY = fmaxf(maxY, ps[k].y[i]);
    }
  int x0 = (int)floorf(minX), x1 = (int)ceilf(maxX), y0 = (int)floorf(minY), y1 = (int)ceilf(maxY);
  if (x0 < 0) x0 = 0;
  if (x1 > UI_W) x1 = UI_W;
  if (y0 < 0) y0 = 0;
  if (y1 > UI_H) y1 = UI_H;
  if (x1 <= x0 || y1 <= y0) return;
  int W = (x1 - x0) * 4;
  static uint8_t fgN[UI_W], bgN[UI_W];
  for (int y = y0; y < y1; y++) {
    memset(fgN, 0, x1 - x0);
    memset(bgN, 0, x1 - x0);
    for (int sy = 0; sy < 4; sy++) {
      float py = y + (sy + 0.5f) / 4;
      memset(sampleRow, 0, W);
      for (int k = 0; k < count; k++) {
        const Poly &p = ps[k];
        float xs[MAXP];
        int nx = 0;
        for (int i = 0, j = p.n - 1; i < p.n; j = i++) {
          float ya = p.y[j], yb = p.y[i];
          if ((ya <= py && yb > py) || (yb <= py && ya > py)) xs[nx++] = p.x[j] + (py - ya) / (yb - ya) * (p.x[i] - p.x[j]);
        }
        for (int a = 1; a < nx; a++)            // sort (few crossings)
          for (int b = a; b > 0 && xs[b - 1] > xs[b]; b--) { float t = xs[b]; xs[b] = xs[b - 1]; xs[b - 1] = t; }
        for (int a = 0; a + 1 < nx; a += 2) {
          int s0 = (int)ceilf((xs[a] - x0) * 4 - 0.5f), s1 = (int)floorf((xs[a + 1] - x0) * 4 - 0.5f);
          if (s0 < 0) s0 = 0;
          if (s1 >= W) s1 = W - 1;
          for (int s = s0; s <= s1; s++) sampleRow[s] = p.bg ? 2 : 1;
        }
      }
      for (int s = 0; s < W; s++) {
        if (sampleRow[s] == 1) fgN[s >> 2]++;
        else if (sampleRow[s] == 2) bgN[s >> 2]++;
      }
    }
    for (int i = 0; i < x1 - x0; i++) {
      if (fgN[i]) pxa(x0 + i, y, fg, fgN[i] * 16 * alpha / 256);
      if (bgN[i]) pxa(x0 + i, y, bgCol, bgN[i] * 16 * alpha / 256);
    }
  }
}

static const SShape &shapeOf(uint8_t cls) {
  switch (cls) {
    case CL_NARROW: return SH_NARROW;
    case CL_SUPER: return SH_SUPER;
    case CL_PROP: return SH_PROP;
    case CL_BIZ: return SH_BIZ;
    case CL_LIGHT: return SH_LIGHT;
    case CL_HELI: return SH_HELI;
    case CL_CARGO: return SH_CARGO;
    default: return SH_WIDE;
  }
}
// An aircraft drawn like the design's <svg width=size viewBox="0 0 24 24">
// at (left, top), turned deg degrees clockwise about its centre
static void aircraft(uint8_t cls, float left, float top, float size, float deg, uint16_t fg, uint16_t bgCol = BG,
                     int alpha = 256) {
  const SShape &s = shapeOf(cls);
  static Poly ps[6];
  float a = deg * (float)M_PI / 180, ca = cosf(a), sa = sinf(a), k = size / 24 / 16;
  float cx = left + size / 2, cy = top + size / 2;
  int n = s.count < 6 ? s.count : 6;
  for (int i = 0; i < n; i++) {
    const SPoly &sp = s.polys[i];
    ps[i].n = sp.n < MAXP ? sp.n : MAXP;
    ps[i].bg = sp.bg;
    for (int j = 0; j < ps[i].n; j++) {
      float x = (sp.pt[j * 2] - 192) * k, y = (sp.pt[j * 2 + 1] - 192) * k;
      ps[i].x[j] = cx + x * ca - y * sa;
      ps[i].y[j] = cy + x * sa + y * ca;
    }
  }
  fillPolys(ps, n, fg, bgCol, alpha);
}
static void triangle(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
  Poly p;
  p.n = 3; p.bg = 0;
  p.x[0] = x0; p.y[0] = y0; p.x[1] = x1; p.y[1] = y1; p.x[2] = x2; p.y[2] = y2;
  fillPolys(&p, 1, c, BG);
}

// ── Text ────────────────────────────────────────────────────────────────────
// \x01 ▲  \x02 ▼  \x03 ▴  \x04 ▾ (not in Rajdhani: drawn as triangles)
static uint16_t nextCode(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint16_t r = (c & 31) << 6; r |= (*s++ & 63); return r; }
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) { uint16_t r = (c & 15) << 12; r |= (*s++ & 63) << 6; r |= (*s++ & 63); return r; }
  return '?';
}
static const SGlyph *glyphOf(const SFont &f, uint16_t code) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return nullptr;
}
// A drawn triangle: 0.2 em either side of it (measured on the design's fallback glyphs)
static float triW(const SFont &f, uint16_t code) { return f.size * (code <= 2 ? 0.56f : 0.62f); }
static int triW16(const SFont &f, uint16_t code) { return (int)((triW(f, code) + f.size * 0.4f) * 16); }
static int advance16(const SFont &f, const char *s) {
  int pen = 0;
  while (*s) {
    uint16_t c = nextCode(s);
    if (c >= 1 && c <= 4) { pen += triW16(f, c); continue; }
    const SGlyph *g = glyphOf(f, c);
    if (g) pen += g->adv16;
  }
  return pen;
}
static int textW(const SFont &f, const char *s) { return (advance16(f, s) + 8) / 16; }
// The baseline of a CSS line box (top, line height) for the font. The browser
// that drew the design put sizes 12, 16 and 26 one pixel higher than the sum says.
static int baseOf(const SFont &f, int top, int lineH) {
  int drop = -(f.size == 12 || f.size == 16 || f.size == 26);
  return top + drop + (int)floorf((lineH * 16 - (f.asc16 + f.desc16)) / 32.0f + f.asc16 / 16.0f + 0.5f);
}
// Draw s with its pen starting at pen16 (1/16 px) on baseline base; returns the new pen
static int run(const SFont &f, int pen16, int base, const char *s, uint16_t col) {
  while (*s) {
    uint16_t c = nextCode(s);
    if (c >= 1 && c <= 4) {                       // a triangle on the baseline
      float w = triW(f, c), h = f.size * (c <= 2 ? 0.56f : 0.55f);
      float x = pen16 / 16.0f + f.size * 0.2f, b = base + 0.0f;
      if (c == 1 || c == 3) triangle(x, b, x + w, b, x + w / 2, b - h, col);
      else triangle(x, b - h, x + w, b - h, x + w / 2, b, col);
      pen16 += triW16(f, c);
      continue;
    }
    const SGlyph *g = glyphOf(f, c);
    if (!g) continue;
    int gx = (pen16 + 8) / 16 + g->x, gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        int a = b[j * g->w + i];
        if (a) pxa(gx + i, gy + j, col, a + (a >> 7));
      }
    pen16 += g->adv16;
  }
  return pen16;
}
static int text(const SFont &f, int x, int top, int lineH, const char *s, uint16_t col) {
  run(f, x * 16, baseOf(f, top, lineH), s, col);
  return textW(f, s);
}
static void textR(const SFont &f, int right, int top, int lineH, const char *s, uint16_t col) {
  text(f, right - textW(f, s), top, lineH, s, col);
}
static void textC(const SFont &f, int cx, int top, int lineH, const char *s, uint16_t col) {
  text(f, cx - textW(f, s) / 2, top, lineH, s, col);
}
// Text cut at x + maxW
static void textCut(const SFont &f, int x, int top, int lineH, const char *s, uint16_t col, int maxW) {
  clipX1 = x + maxW < UI_W ? x + maxW : UI_W;
  text(f, x, top, lineH, s, col);
  clipX1 = UI_W;
}
// The biggest of the fonts that fits maxW (the last one if none does)
static const SFont &fit(const char *s, int maxW, const SFont &a, const SFont &b, const SFont &c, const SFont &d) {
  if (textW(a, s) <= maxW) return a;
  if (textW(b, s) <= maxW) return b;
  if (textW(c, s) <= maxW) return c;
  return d;
}

// Mixed runs on one baseline: like <div>12<span style="font-size:12px"> KM</span></div>
struct Run { const SFont *f; const char *s; uint16_t c; };
static int runsW(const Run *r, int n) {
  int w = 0;
  for (int i = 0; i < n; i++) w += advance16(*r[i].f, r[i].s);
  return (w + 8) / 16;
}
static void runs(int x, int top, int lineH, const SFont &parent, const Run *r, int n) {
  int base = baseOf(parent, top, lineH), pen = x * 16;
  for (int i = 0; i < n; i++) pen = run(*r[i].f, pen, base, r[i].s, r[i].c);
}
static void runsR(int right, int top, int lineH, const SFont &parent, const Run *r, int n) {
  runs(right - runsW(r, n), top, lineH, parent, r, n);
}

// ── Pieces shared by several screens ────────────────────────────────────────
static const char *arrow(int8_t climb) { return climb > 0 ? " \x01" : climb < 0 ? " \x02" : ""; }

static void chip(const UiView &v, uint32_t now) {
  if (v.badge == BADGE_SYNC) {
    rrect(226, 2, 54, 14, 7, PANEL);
    // the arc: three quarters of a circle (radius 4, 2 px) turning once a second
    float t = (now % 1000) / 1000.0f * 2 * (float)M_PI;
    for (int y = 3; y < 16; y++)
      for (int x = 229; x < 242; x++) {
        int n = 0;
        for (int sy = 0; sy < 4; sy++)
          for (int sx = 0; sx < 4; sx++) {
            float dx = x + (sx + 0.5f) / 4 - 235, dy = y + (sy + 0.5f) / 4 - 9;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 3 || d > 5) continue;
            float a = atan2f(dy, dx) - t;
            a = fmodf(a + 8 * (float)M_PI, 2 * (float)M_PI);
            if (a < 1.5f * (float)M_PI) n++;
          }
        if (n) pxa(x, y, CYAN, n * 16);
      }
    text(B12, 243, 3, 12, "SYNC", CYAN);
  } else if (v.badge == BADGE_OFFLINE) {
    int w = textW(B12, v.badgeText) + 20, x = 280 - w;
    rrect(x, 2, w, 14, 7, AMBER_BG);
    rrect(x + 6, 7, 4, 4, 2, AMBER);
    text(B12, x + 14, 3, 12, v.badgeText, AMBER);
  }
}
static void pageDots(int page, int pages) {
  for (int i = 0; i < pages; i++) rrect(277, 16 + 12 * i, 4, i == page ? 10 : 6, 2, i == page ? CYAN : RING);
}
static void you() { triangle(137, 76, 142, 68, 147, 76, WHITE); }
static void drawQr(const uint8_t *q, int n, int x0, int y0, int box) {
  rect(x0, y0, box, box, C(0xFFFFFF));
  if (!q || n <= 0) return;
  int m = (box - 4) / n;
  if (m < 1) m = 1;
  int off = (box - m * n) / 2;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (q[y * n + x]) rect(x0 + off + x * m, y0 + off + y * m, m, m, BG);
}

// ── 1 · Nearest ─────────────────────────────────────────────────────────────
static void nearest(const UiView &v, uint32_t now) {
  uint16_t main = v.dim ? DIM : WHITE, accent = v.low ? AMBER : MAGENTA;
  ring(32, 38, 26, 28, RING, 16);
  rect(30, 6, 4, 6, CYAN);
  aircraft(v.cls, 15, 21, 34, v.track, main);
  int distW;
  {
    char d[16];
    snprintf(d, sizeof d, "%s %s", v.distNum, v.distUnit);
    char dir[8];
    snprintf(dir, sizeof dir, " %s", v.dir);
    Run r[2] = {{&B18, d, main}, {&B18, dir, v.dim ? MAGENTA : accent}};
    runsR(280, 52, 20, B18, r, v.dir[0] ? 2 : 1);
    distW = runsW(r, v.dir[0] ? 2 : 1);
  }
  const SFont &cf = fit(v.callsign, 134, B32, B28, B26, B24);
  text(cf, 68, 2, 32, v.callsign, main);
  uint16_t routeCol = !v.routeKnown && !v.low ? MUTED : v.dim ? DIM : accent;
  textCut(B16, 68, 36, 18, v.route, routeCol, 134);
  textCut(M13, 68, 58, 14, v.line3, MUTED, 280 - distW - 6 - 68);
  text(M12, 206, 4, 12, "ALT", MUTED);
  rbox(206, 18, 74, 28, 3, 2, v.dim ? DIMBOX : CYAN);
  Run a[2] = {{&B21, v.alt, v.dim ? DIM : CYAN}, {&B12, arrow(v.climb), GREEN}};
  runs(243 - runsW(a, 2) / 2, 21, 21, B21, a, 2);
  chip(v, now);
}

// ── 2 · Radar ───────────────────────────────────────────────────────────────
static void radar(const UiView &v, uint32_t now) {
  ring(142, 74, 68, 70, RING);
  ring(142, 74, 34, 35, RING, 42);
  rect(141, 4, 2, 6, CYAN);
  // the sweep: a 66 px line fading out, once round every 4 seconds
  float ang = -38 + (now % 4000) / 4000.0f * 360;   // degrees, 0 = to the right, minus = up
  float ca = cosf(ang * (float)M_PI / 180), sa = sinf(ang * (float)M_PI / 180);
  for (float d = 0; d < 66; d += 0.25f) {
    float x = 141 + 1 + d * ca, y = 74 + d * sa;
    int a = (int)(0.9f * (1 - d / 66) * 64);
    for (int t = 0; t < 2; t++) pxa((int)floorf(x - t * sa), (int)floorf(y + t * ca), CYAN, a);
  }
  you();
  float k = 69.0f / v.range;
  float f = v.facing * (float)M_PI / 180, cf = cosf(f), sf = sinf(f);
  for (int i = 0; i < v.planeCount; i++) {
    const UiPlane &p = v.planes[i];
    float rx = p.east * cf - p.north * sf, ry = p.east * sf + p.north * cf;   // turned so "facing" is up
    float x = 142 + rx * k, y = 74 - ry * k;
    if (rx * rx + ry * ry > v.range * v.range || y > 72) continue;
    float t = (p.track - v.facing) * (float)M_PI / 180, ct = cosf(t), st = sinf(t);
    if (i == v.nearestIdx) continue;
    // a small triangle pointing where it flies
    float px[3] = {0, 4, -4}, py[3] = {-4.5f, 3.5f, 3.5f};
    float X[3], Y[3];
    for (int j = 0; j < 3; j++) { X[j] = x + px[j] * ct - py[j] * st; Y[j] = y + px[j] * st + py[j] * ct; }
    triangle(X[0], Y[0], X[1], Y[1], X[2], Y[2], CYAN);
  }
  if (v.nearestIdx >= 0 && v.nearestIdx < v.planeCount) {
    const UiPlane &p = v.planes[v.nearestIdx];
    float rx = p.east * cf - p.north * sf, ry = p.east * sf + p.north * cf;
    float x = 142 + rx * k, y = 74 - ry * k;
    if (rx * rx + ry * ry <= v.range * v.range * 1.02f && y <= 72) {
      aircraft(p.cls, x - 6, y - 6, 12, p.track - v.facing, MAGENTA);
      int w = textW(B12, p.callsign);
      int lx = x + 8 + w < 232 ? (int)x + 8 : (int)x - 8 - w;
      text(B12, lx, (int)y - 8, 12, p.callsign, MAGENTA);
    }
  }
  text(M12, 4, 4, 12, "NEAREST", MUTED);
  if (v.nearestIdx >= 0) {
    text(fit(v.callsign, 66, B26, B24, B22, B18), 4, 20, 26, v.callsign, WHITE);
    char d[16];
    snprintf(d, sizeof d, "%s %s", v.distNum, v.distUnit);
    text(B16, 4, 52, 18, d, MAGENTA);
  } else {
    text(B26, 4, 20, 26, "--", DIM);
  }
  textR(M12, 280, 4, 12, "RANGE", MUTED);
  textR(B24, 280, 20, 24, v.rangeText, CYAN);
  char tfc[20];
  snprintf(tfc, sizeof tfc, "%s \x03\x04", v.traffic);
  textR(B14, 280, 54, 16, tfc, WHITE);
}

// ── 3 · List ────────────────────────────────────────────────────────────────
static void list(const UiView &v) {
  for (int i = 0; i < v.rowCount; i++) {
    const UiPlane &p = v.rows[i];
    bool on = v.first + i == v.sel;
    int y = 24 * i;
    if (on) rrect(2, 2 + y, 272, 24, 3, PANEL);
    aircraft(p.cls, 6, 6 + y, 16, 90, on ? MAGENTA : LIGHT);
    textCut(fit(p.callsign, 72, B18, B16, B14, B13), 28, 5 + y, 18, p.callsign, on ? WHITE : LIGHT, 72);
    textCut(M13, 102, 8 + y, 13, p.type, MUTED, 60);
    textR(M13, 214, 8 + y, 13, p.alt, MUTED);
    Run r[2] = {{&B18, p.dist, on ? MAGENTA : LIGHT}, {&B12, " KM", on ? MAGENTA : LIGHT}};
    r[1].s = v.distUnit[0] == 'N' ? " NM" : v.distUnit[0] == 'M' ? " MI" : " KM";
    runsR(270, 5 + y, 18, B18, r, 2);
  }
  rect(279, 4, 2, 68, PANEL);
  if (v.count > 0) {
    int h = 68 * 3 / (v.count > 3 ? v.count : 3), top = 4 + (68 - h) * (v.count > 1 ? v.sel : 0) / (v.count > 1 ? v.count - 1 : 1);
    rect(279, top, 2, h, CYAN);
  }
}

// ── 4 · Detail ──────────────────────────────────────────────────────────────
static void detailFlight(const UiView &v) {
  text(fit(v.callsign, 104, B32, B28, B26, B24), 4, 2, 32, v.callsign, WHITE);
  textCut(fit(v.airline, 104, M14, M13, M12, M12), 4, 36, 14, v.airline, MUTED, 104);
  text(M13, 4, 54, 13, v.status, GREEN);
  if (v.from[0] && v.to[0]) {
    text(B32, 112, 6, 32, v.from, CYAN);
    textCut(M12, 112, 40, 12, v.fromCity, MUTED, 92);
    rect(166, 22, 34, 2, MAGENTA);
    aircraft(CL_WIDE, 176, 16, 14, 90, MAGENTA);
    text(B32, 208, 6, 32, v.to, CYAN);
    textCut(M12, 208, 40, 12, v.toCity, MUTED, 66);
    if (v.progress >= 0) {
      rrect(112, 60, 156, 4, 2, PANEL);
      int w = (int)(156 * (v.progress > 1 ? 1 : v.progress) + 0.5f);
      if (w >= 4) rrect(112, 60, w, 4, 2, MAGENTA);
    }
  } else {
    text(B32, 112, 6, 32, v.low ? "LOCAL" : "NO ROUTE", v.low ? AMBER : DIM);
    text(M12, 112, 40, 12, v.low ? "NO ROUTE FILED" : "NOT IN THE ROUTE DATABASE", MUTED);
  }
  pageDots(0, 4);
}
static void detailData(const UiView &v) {
  text(M12, 4, 4, 12, v.altLabel, MUTED);
  Run a[2] = {{&B26, v.alt, WHITE}, {&B12, arrow(v.climb), GREEN}};
  runs(4, 18, 26, B26, a, 2);
  text(M12, 96, 4, 12, v.speedLabel, MUTED);
  text(B26, 96, 18, 26, v.speed, WHITE);
  text(M12, 176, 4, 12, "DISTANCE", MUTED);
  char u[12];
  snprintf(u, sizeof u, " %s %s", v.distUnit, v.dir);
  Run d[2] = {{&B26, v.distNum, MAGENTA}, {&B12, u, MAGENTA}};
  runs(176, 18, 26, B26, d, 2);
  rect(4, 50, 266, 1, RING);
  char s[24];
  snprintf(s, sizeof s, " %s", v.hdg);
  Run h[2] = {{&M14, "HDG", MUTED}, {&B14, s, WHITE}};
  runs(4, 56, 16, B14, h, 2);
  char vs[24];
  snprintf(vs, sizeof vs, " %s", v.vs);
  Run r[2] = {{&M14, "V/S", MUTED}, {&B14, vs, WHITE}};
  runs(96, 56, 16, B14, r, 2);
  char q[12];
  snprintf(q, sizeof q, " %s", v.sqk[0] ? v.sqk : "----");
  Run k[2] = {{&M14, "SQK", MUTED}, {&B14, q, WHITE}};
  runs(196, 56, 16, B14, k, 2);
  pageDots(1, 4);
}
static void detailType(const UiView &v) {
  disc(38, 38, 34, PANEL);
  aircraft(v.cls, 10, 10, 56, 0, WHITE, PANEL);
  text(fit(v.typeName, 192, B22, B18, B16, B14), 80, 2, 22, v.typeName, WHITE);
  char a[16], b[24], c[16];
  snprintf(a, sizeof a, " \xC2\xB7 %s", v.rangeKm);
  snprintf(b, sizeof b, " %s", v.rangeUnit);
  snprintf(c, sizeof c, " \xC2\xB7 %s", v.year);
  Run r[5] = {{&B13, v.seats, WHITE}, {&M13, " SEATS", MUTED}, {&B13, a, WHITE}, {&M13, b, MUTED}, {&B13, c, WHITE}};
  if (v.seats[0]) runs(80, 28, 14, B13, r, 5);
  else text(M13, 80, 28, 14, v.line, MUTED);
  textCut(fit(v.fun, 192, M14, M13, M12, M12), 80, 48, 16, v.fun, MAGENTA, 194);
  pageDots(2, 4);
}
static void detailReg(const UiView &v) {
  text(M12, 4, 4, 12, "REGISTRATION", MUTED);
  text(fit(v.reg, 180, B32, B28, B26, B24), 4, 18, 32, v.reg[0] ? v.reg : "UNKNOWN", v.reg[0] ? WHITE : DIM);
  text(B13, 4, 54, 14, v.qr ? "SCAN FOR PHOTOS \xE2\x80\xBA" : "NO REGISTRATION SENT", v.qr ? CYAN : MUTED);
  if (v.qr) drawQr(v.qr, v.qrSize, 188, 0, 76);
  pageDots(3, 4);
}

// ── 5 · Stats ───────────────────────────────────────────────────────────────
const char *uiClassName(uint8_t cls) {
  static const char *n[CL_COUNT] = {"NARROW", "WIDE", "JUMBO", "PROP", "BIZ", "SMALL", "HELI", "CARGO"};
  return cls < CL_COUNT ? n[cls] : "?";
}
static void statsTop(const UiView &v) {
  char n[12];
  snprintf(n, sizeof n, "%d", v.total);
  text(M12, 4, 4, 12, "TODAY", MUTED);
  text(fit(n, 64, B32, B28, B26, B24), 4, 18, 32, n, WHITE);
  text(M12, 4, 52, 12, v.total == 1 ? "PLANE" : "PLANES", MUTED);
  int top = v.topN ? v.topCount[0] : 1;
  for (int i = 0; i < v.topN && i < 5; i++) {
    int y = 14 * i;
    textCut(M12, 72, 3 + y, 12, v.topName[i], i ? LIGHT : WHITE, 42);
    int w = top ? 136 * v.topCount[i] / top : 0;
    if (w < 2) w = 2;
    rrect(116, 5 + y, w, 10, 1, i ? CYAN : MAGENTA);
    snprintf(n, sizeof n, "%d", v.topCount[i]);
    textR(B12, 280, 3 + y, 12, n, i ? MUTED : WHITE);
  }
  if (!v.topN) text(M12, 116, 31, 12, "NOTHING SEEN YET TODAY", MUTED);
}
static void statsClass(const UiView &v) {
  // the stacked bar and the legend count jumbos with the widebodies
  static const uint8_t order[7] = {CL_NARROW, CL_WIDE, CL_PROP, CL_HELI, CL_BIZ, CL_LIGHT, CL_CARGO};
  static const uint16_t col[7] = {CYAN, MAGENTA, GREEN, AMBER, PURPLE, WHITE, ORANGE};
  static const char *name[7] = {"NARROW", "WIDE", "PROP", "HELI", "BIZ", "SMALL", "CARGO"};
  int cnt[7], sum = 0;
  for (int i = 0; i < 7; i++) {
    cnt[i] = v.classCount[order[i]] + (order[i] == CL_WIDE ? v.classCount[CL_SUPER] : 0);
    sum += cnt[i];
  }
  char t[40];
  snprintf(t, sizeof t, "BY CLASS \xC2\xB7 %d TODAY", v.total);
  text(M12, 4, 4, 12, t, MUTED);
  if (sum) {
    int segs = 0;
    for (int i = 0; i < 7; i++) segs += cnt[i] > 0;
    int room = 271 - (segs - 1), x = 4, used = 0, left = segs;
    for (int i = 0; i < 7; i++) {
      if (!cnt[i]) continue;
      left--;
      int w = left ? room * cnt[i] / sum : room - used;
      if (w < 2) w = 2;
      if (used + w > room) w = room - used;
      rect(x, 20, w, 16, col[i]);
      x += w + 1;
      used += w;
    }
  } else {
    rect(4, 20, 271, 16, PANEL);
  }
  for (int i = 0; i < 7; i++) {
    int x = 4 + 70 * (i % 4), y = i < 4 ? 42 : 60;
    rect(x, y + 3, 6, 6, col[i]);
    char c[8];
    snprintf(c, sizeof c, " %d", cnt[i]);
    Run r[2] = {{&M12, name[i], MUTED}, {&M12, c, WHITE}};
    runs(x + 10, y, 12, M12, r, 2);
  }
}
static void statsRecords(const UiView &v) {
  static const char *label[3] = {"HIGHEST", "FASTEST", "CLOSEST"};
  for (int i = 0; i < 3; i++) {
    int x = 4 + 94 * i;
    text(M12, x, 4, 12, label[i], MUTED);
    if (v.recVal[i][0]) {
      char u[8];
      snprintf(u, sizeof u, " %s", v.recUnit[i]);
      Run r[2] = {{&B28, v.recVal[i], i == 2 ? MAGENTA : WHITE}, {&B12, u, CYAN}};
      runs(x, 20, 28, B28, r, 2);
      textCut(M13, x, 56, 14, v.recSub[i], LIGHT, 86);
    } else {
      text(B28, x, 20, 28, "--", DIM);
    }
  }
  rect(92, 6, 1, 64, RING);
  rect(186, 6, 1, 64, RING);
}
static void statsHours(const UiView &v) {
  text(M12, 4, 4, 12, "BUSIEST", MUTED);
  int top = 0;
  for (int h = 0; h < 24; h++)
    if (v.hist[h] > top) top = v.hist[h];
  char t[16];
  if (v.busiest >= 0 && top) {
    snprintf(t, sizeof t, "%02d:00", v.busiest);
    text(B30, 4, 18, 30, t, WHITE);
    snprintf(t, sizeof t, "%d PER HOUR", top);
    text(M12, 4, 52, 12, t, MUTED);
  } else {
    text(B30, 4, 18, 30, "--:--", DIM);
  }
  for (int h = 0; h < 24; h++) {
    int bh = top ? 46 * v.hist[h] / top : 0;
    if (bh < 1) bh = 1;
    rrect(84 + 8 * h, 60 - bh, 6, bh, bh > 2 ? 1 : 0, h == v.busiest && top ? MAGENTA : CYAN);
  }
  rect(84, 60, 190, 1, RING);
  text(M12, 84, 63, 12, "0", MUTED);
  text(M12, 132, 63, 12, "6", MUTED);
  text(M12, 180, 63, 12, "12", MUTED);
  text(M12, 228, 63, 12, "18", MUTED);
}

// ── 6 · Alerts ──────────────────────────────────────────────────────────────
static uint8_t glow[64 * 64], glowTmp[64 * 64];
static void overhead(const UiView &v, uint32_t now) {
  // background: radial-gradient(ellipse at 140px 38px, #3A1240 0%, #081024 70%), dithered
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  for (int y = 0; y < UI_H; y++)
    for (int x = 0; x < UI_W; x++) {
      float dx = (x + 0.5f - 140) / 200.8f, dy = (y + 0.5f - 38) / 54.5f;
      float t = sqrtf(dx * dx + dy * dy) / 0.7f;
      if (t > 1) t = 1;
      float r = 0x3A + (0x08 - 0x3A) * t, g = 0x12 + (0x10 - 0x12) * t, b = 0x40 + (0x24 - 0x40) * t;
      float d = bayer[y & 3][x & 3] / 16.0f;
      int R = (int)(r / 8 + d), G = (int)(g / 4 + d), B = (int)(b / 8 + d);
      F[y * UI_W + x] = (uint16_t)((R > 31 ? 31 : R) << 11 | (G > 63 ? 63 : G) << 5 | (B > 31 ? 31 : B));
    }
  rbox(0, 0, 284, 76, 0, 2, MAGENTA);
  rect(4, 37, 276, 1, RING);
  // the plane glides left to right in 6 s, a fading trail behind it
  float p = ((now - v.alertAt) % 6000) / 6000.0f;
  int left = (int)(-76 + p * 384);
  for (int i = 0; i < 60; i++) {
    int a = (int)(0.7f * i / 59 * 256);
    for (int j = 0; j < 3; j++) pxa(left - 56 + i, 36 + j, MAGENTA, a);
  }
  // glow: the plane's shape blurred 4 px, in magenta (drop-shadow), made once per shape
  uint8_t shape = v.cls == CL_HELI ? CL_HELI : CL_WIDE;
  static int glowFor = -1;
  if (glowFor != shape) {
    glowFor = shape;
    memset(glow, 0, sizeof glow);
    maskBuf = glow;
    aircraft(shape, 12, 12, 40, 90, WHITE);
    maskBuf = nullptr;
    for (int pass = 0; pass < 2; pass++) {    // two box blurs, radius 2 each
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          int s = 0;
          for (int k = -2; k <= 2; k++) { int xx = x + k; if (xx >= 0 && xx < 64) s += glow[y * 64 + xx]; }
          glowTmp[y * 64 + x] = s / 5;
        }
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
          int s = 0;
          for (int k = -2; k <= 2; k++) { int yy = y + k; if (yy >= 0 && yy < 64) s += glowTmp[yy * 64 + x]; }
          glow[y * 64 + x] = s / 5;
        }
    }
  }
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 64; x++)
      if (glow[y * 64 + x]) pxa(left - 12 + x, 18 - 12 + y, MAGENTA, glow[y * 64 + x] * 3 / 2);
  aircraft(shape, left, 18, 40, 90, WHITE);
  rbox(0, 0, 284, 76, 0, 2, MAGENTA);
  text(B26, 8, 6, 26, "OVERHEAD", MAGENTA);
  textCut(B14, 8, 52, 16, v.line3, WHITE, 180);
  Run d[2] = {{&B26, v.distNum, WHITE}, {&B12, " KM", WHITE}};
  char u[6];
  snprintf(u, sizeof u, " %s", v.distUnit);
  d[1].s = u;
  runsR(276, 6, 26, B26, d, 2);
  char a[16];
  snprintf(a, sizeof a, "%s", v.alt);
  Run h[2] = {{&B14, a, MUTED}, {&B14, arrow(v.climb), GREEN}};
  runsR(276, 52, 16, B14, h, 2);
}
static void rare(const UiView &v) {
  rbox(0, 0, 284, 76, 0, 2, AMBER);
  disc(38, 38, 32, RARE_DISC);
  aircraft(v.cls, 10, 10, 56, 0, AMBER, RARE_DISC);
  const char *tag = v.title[0] ? v.title : "RARE SPOT";
  int tw = textW(B12, tag) + 14;
  rrect(80, 4, tw, 16, 8, AMBER);
  text(B12, 87, 6, 12, tag, BG);
  textR(M13, 278, 6, 13, v.callsign, MUTED);
  text(fit(v.typeName, 196, B24, B22, B18, B16), 80, 24, 24, v.typeName, WHITE);
  char d[20];
  snprintf(d, sizeof d, "%s %s %s", v.distNum, v.distUnit, v.dir);
  int dw = textW(B14, d);
  textR(B14, 278, 54, 16, d, WHITE);
  textCut(M14, 80, 54, 16, v.fun, AMBER, 278 - dw - 8 - 80);
}

// ── 7 · Empty sky, waiting ──────────────────────────────────────────────────
static void sky(uint32_t now) {
  ring(142, 100, 69, 70, RING, 44);
  static const uint16_t stars[8][2] = {{24, 10}, {58, 22}, {110, 8}, {170, 18}, {226, 12}, {262, 26}, {140, 20}, {40, 40}};
  for (int i = 0; i < 8; i++) {
    float tw = 0.65f + 0.35f * sinf(now / 900.0f + i * 1.7f);   // a slow twinkle
    pxa(stars[i][0], stars[i][1], STAR, (int)(tw * 256));
  }
  you();
}
static void empty(const UiView &v, uint32_t now) {
  sky(now);
  text(M12, 4, 4, 12, v.line, MUTED);
  textC(B24, 142, 36, 24, "CLEAR SKIES", LIGHT);
  textR(M12, 280, 4, 12, v.corner, MUTED);
  text(M12, 4, 60, 12, v.sub, MUTED);
}
static void wait(const UiView &v, uint32_t now) {
  sky(now);
  text(M12, 4, 4, 12, v.line, MUTED);
  textC(fit(v.title, 260, B24, B22, B18, B16), 142, 36, 24, v.title, LIGHT);
  textR(M12, 280, 4, 12, v.corner, MUTED);
  textCut(M12, 4, 60, 12, v.sub, MUTED, 120);
}

// ── 9 · Setup, about ────────────────────────────────────────────────────────
static void setup(const UiView &v) {
  drawQr(v.qr, v.qrSize, 0, 0, 76);
  text(fit(v.title, 194, B24, B22, B18, B16), 86, 4, 24, v.title, WHITE);
  textCut(M13, 86, 34, 14, v.sub, MUTED, 194);
  textCut(B13, 86, 54, 14, v.line, CYAN, 194);
}
static void about(const UiView &v) {
  text(B24, 4, 4, 24, v.title, WHITE);
  textCut(M13, 4, 34, 14, v.sub, MUTED, 276);
  textCut(M13, 4, 54, 14, v.line, MUTED, 276);
}

// ── 11 · Menu ───────────────────────────────────────────────────────────────
static void menu(const UiView &v) {
  text(M12, 4, 4, 12, "MENU", MUTED);
  int n = v.itemCount, first = v.sel - 1;
  if (first > n - 3) first = n - 3;
  if (first < 0) first = 0;
  for (int r = 0; r < 3 && first + r < n; r++) {
    int i = first + r, y = 24 * r;
    bool on = i == v.sel;
    if (on) rrect(56, 2 + y, 218, 24, 3, PANEL);
    text(B18, 64, 5 + y, 18, v.items[i], on ? WHITE : LIGHT);
    char val[24];
    snprintf(val, sizeof val, on ? "%s \xE2\x80\xBA" : "%s", v.values[i]);
    textR(B16, 268, 6 + y, 16, val, on ? CYAN : MUTED);
  }
  char m[16];
  if (first + 3 < n) {
    snprintf(m, sizeof m, "%d MORE \x04", n - first - 3);
    text(M12, 4, 60, 12, m, MUTED);
  }
  if (first > 0) {
    snprintf(m, sizeof m, "%d MORE \x03", first);
    text(M12, 4, 20, 12, m, MUTED);
  }
  rect(279, 4, 2, 68, PANEL);
  int h = 68 / (n > 0 ? n : 1);
  rect(279, 4 + 68 * v.sel / (n > 0 ? n : 1) + 1, 2, h, CYAN);
}

void uiDraw(uint16_t *fb, const UiView &v, uint32_t now) {
  F = fb;
  clipX1 = UI_W;
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = BG;
  switch (v.screen) {
    case UI_NEAREST: nearest(v, now); break;
    case UI_RADAR: radar(v, now); break;
    case UI_LIST: list(v); break;
    case UI_DETAIL:
      if (v.page == 0) detailFlight(v);
      else if (v.page == 1) detailData(v);
      else if (v.page == 2) detailType(v);
      else detailReg(v);
      break;
    case UI_STATS:
      if (v.page == 0) statsTop(v);
      else if (v.page == 1) statsClass(v);
      else if (v.page == 2) statsRecords(v);
      else statsHours(v);
      break;
    case UI_OVERHEAD: overhead(v, now); break;
    case UI_RARE: rare(v); break;
    case UI_EMPTY: empty(v, now); break;
    case UI_SETUP: setup(v); break;
    case UI_MENU: menu(v); break;
    case UI_WAIT: wait(v, now); break;
    case UI_ABOUT: about(v); break;
  }
}
