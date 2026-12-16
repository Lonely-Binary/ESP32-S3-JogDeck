// LaunchTracker drawing. Positions, colours and timings are the design's
// ("Departure Board", 284 x 76): see the README's design notes.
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
static const uint16_t BG = C(0x0A0A0B), AMBER = C(0xFFB000), AMBER_DIM = C(0x7A5500), WARM_BG = C(0x2A2620);
static const uint16_t WARM = C(0xFFD27A), TILE = C(0x1C1B1D), TILE_HOLD = C(0x141315), CREAM = C(0xF4EFE6);
static const uint16_t LIGHT = C(0xB8B2A7), GRAY = C(0x8A8680), DARK = C(0x4A4640), TRACK = C(0x242226);
static const uint16_t GREEN = C(0x3DDC84), RED = C(0xFF5B3A), BAR_TOP = C(0x9A6E10);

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

static inline void pxa(int x, int y, uint16_t c, int alpha) {
  if (x >= clipX0 && x < clipX1 && y >= clipY0 && y < clipY1) F[y * UI_W + x] = mix(F[y * UI_W + x], c, alpha);
}
static void rect(int x, int y, int w, int h, uint16_t c, int alpha = 256) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) pxa(i, j, c, alpha);
}
static void box(int x, int y, int w, int h, uint16_t c, int t = 2) {   // an outline, t pixels thick
  rect(x, y, w, t, c);
  rect(x, y + h - t, w, t, c);
  rect(x, y + t, t, h - 2 * t, c);
  rect(x + w - t, y + t, t, h - 2 * t, c);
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
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return nullptr;
}
// Letter spacing of each size, in 1/16 px (the design's CSS letter-spacing)
static int spacing(const LFont &f) {
  switch (f.size) {
    case 12: return 11;
    case 13: return 15;
    case 66: return 0;
    default: return 3;
  }
}
static int textW(const LFont &f, const char *s) {
  int pen = 0, sp = spacing(f);
  bool any = false;
  while (*s) {
    const LGlyph *g = glyphOf(f, nextCode(s));
    if (g) { pen += g->adv16 + sp; any = true; }
  }
  if (any) pen -= sp;                        // no space after the last letter
  return (pen + 8) / 16;
}
// Draw s in a line box of height lineH whose top-left is (x, top). Returns the width.
// How far the design's line boxes put the baseline above ours, per size
static int lift(const LFont &f) { return f.size == 66 ? 3 : (f.size == 28 || f.size == 26) ? 1 : 0; }
static int text(const LFont &f, int x, int top, int lineH, const char *s, uint16_t col, int alpha = 256) {
  int base = top + (int)lroundf((lineH - (f.asc + f.desc)) / 2.0f + f.asc) - lift(f);
  int pen = x * 16, sp = spacing(f);
  while (*s) {
    const LGlyph *g = glyphOf(f, nextCode(s));
    if (!g) continue;
    int gx = (pen + 8) / 16 + g->x, gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        int a = b[j * g->w + i];
        if (a) pxa(gx + i, gy + j, col, (a + (a >> 7)) * alpha >> 8);
      }
    pen += g->adv16 + sp;
  }
  return (pen + 8) / 16 - x;
}
// Right-aligned: like CSS, the last letter keeps its letter spacing
static int textR(const LFont &f, int right, int top, int lineH, const char *s, uint16_t col) {
  int w = textW(f, s) + (spacing(f) + 8) / 16;
  text(f, right - w, top, lineH, s, col);
  return right - w;
}
static void textC(const LFont &f, int x, int w, int top, int lineH, const char *s, uint16_t col) {   // centred
  text(f, x + (w - textW(f, s)) / 2, top, lineH, s, col);
}
// The biggest of the fonts given that fits maxW (the last one if none does)
static const LFont &fit(const char *s, int maxW, const LFont &a, const LFont &b, const LFont &c) {
  if (textW(a, s) <= maxW) return a;
  if (textW(b, s) <= maxW) return b;
  return c;
}
// Text cut to maxW pixels (whole letters), drawn left-aligned
static void textCut(const LFont &f, int x, int top, int lineH, const char *s, uint16_t col, int maxW) {
  clip(clipX0, clipY0, x + maxW < clipX1 ? x + maxW : clipX1, clipY1);
  text(f, x, top, lineH, s, col);
  noClip();
}

// ── Rockets ─────────────────────────────────────────────────────────────────
static const LRocket &rocketShape(uint8_t r, int size) {    // size 0 header, 1 small, 2 middle, 3 large
  switch (size) {
    case 0: return r == ROCKET_SS ? RK_SS_HDR : r == ROCKET_FH ? RK_FH_HDR : RK_F9_HDR;
    case 1: return r == ROCKET_SS ? RK_SS_SM : r == ROCKET_FH ? RK_FH_SM : RK_F9_SM;
    case 2: return r == ROCKET_SS ? RK_SS_MID : r == ROCKET_FH ? RK_FH_LG : RK_F9_MID;
    default: return r == ROCKET_SS ? RK_SS_LG : r == ROCKET_FH ? RK_FH_LG : RK_F9_LG;
  }
}
// Paint a rocket with its top-left at (x, y). Each pixel's shade goes on a ramp:
// dark (0) -> col (153, the paint in shadow) -> a warm highlight (255).
static void rocket(const LRocket &r, int x, int y, uint16_t col) {
  const uint16_t dark = mix(BG, col, 30), hi = mix(col, CREAM, 190);
  for (int j = 0; j < r.h; j++)
    for (int i = 0; i < r.w; i++) {
      const uint8_t *p = r.px + 2 * (j * r.w + i);
      if (!p[1]) continue;
      int s = p[0];
      uint16_t c = s <= 153 ? mix(dark, col, s * 256 / 153) : mix(col, hi, (s - 153) * 256 / 102);
      pxa(x + i, y + j, c, p[1] == 255 ? 256 : p[1]);
    }
}
// Centred on the row at y (the rockets differ in height)
static void rocketMid(uint8_t type, int size, int x, int cy, uint16_t col) {
  const LRocket &r = rocketShape(type, size);
  rocket(r, x, cy - r.h / 2, col);
}

// ── Flip tiles ──────────────────────────────────────────────────────────────
// Split-flap cards, the way FlipClock flips them: the old top half falls
// forward over the hinge (in perspective, darkening as it tilts, its shadow on
// the lower half), the new lower half comes down behind it and bounces a little.
// Each card's two faces are drawn on the fly, so any font and size can flip.
struct FlipTiming {
  uint16_t flipMs = 420;             // one flip, landing bounce included
  uint16_t staggerMs = 70;           // between cards that change together, right-most first
  float    fallPart = 0.80f;         // share of flipMs until the flap lands
  float    fallPower = 1.2f;         // 1 = steady speed, 2 = like a dropped flap
  float    bounceDeg = 11.0f;        // how far the flap jumps back after landing
  float    eye = 8.0f;               // viewer distance in half-card heights (perspective)
};
static const FlipTiming FT;

struct Face { const LFont *f; uint16_t bg, fg; char ch; };
static bool sameFace(const Face &a, const Face &b) { return a.ch == b.ch && a.bg == b.bg && a.fg == b.fg && a.f == b.f; }
#define MAX_TILES 24
static struct Tile {
  int16_t x, y; uint8_t w, h;
  Face cur, to;                      // shown, and where the flip goes
  uint32_t start, seen;
  bool used, flipping;
} tiles[MAX_TILES];
static uint32_t frameNow;
static uint16_t tileDelay = 0;       // set by tileRow: when this card's flip starts
static char tileSeed = 0;            // a new card starts from this character (0: no flip)

static bool anyFlipping() {
  for (auto &t : tiles)
    if (t.used && t.flipping && frameNow - t.seen < 200) return true;
  return false;
}
static Tile &tileAt(int x, int y, int w, int h, const Face &f) {
  Tile *t = nullptr;
  for (auto &c : tiles)
    if (c.used && c.x == x && c.y == y && c.w == w && c.h == h) { t = &c; break; }
  bool fresh = !t || frameNow - t->seen > 250;      // not drawn lately: start still
  if (!t) {
    t = &tiles[0];
    for (auto &c : tiles)
      if (!c.used || c.seen < t->seen) { t = &c; if (!c.used) break; }
  }
  if (fresh) {
    *t = Tile();
    t->x = x; t->y = y; t->w = w; t->h = h; t->used = true;
    t->cur = t->to = f;
    if (tileSeed && tileSeed != f.ch) { t->cur.ch = tileSeed; t->to = f; t->start = frameNow; t->flipping = true; }
  }
  t->seen = frameNow;
  return *t;
}
static bool tileWillFlip(int x, int y, int w, int h, const Face &f) {
  for (auto &c : tiles)
    if (c.used && c.x == x && c.y == y && c.w == w && c.h == h && frameNow - c.seen <= 250)
      return !c.flipping && !sameFace(c.cur, f);
  return false;
}

// 0 (lying on the top half) .. 180 (landed on the bottom), with the bounce
static float flipAngle(const Tile &t, bool &done) {
  done = false;
  if ((int32_t)(frameNow - t.start) <= 0) return 0;
  float u = (float)(frameNow - t.start) / FT.flipMs;
  if (u >= 1) { done = true; return 180; }
  if (u < FT.fallPart) return 180.0f * powf(u / FT.fallPart, FT.fallPower);
  float v = (u - FT.fallPart) / (1 - FT.fallPart);
  return 180.0f - FT.bounceDeg * sinf((float)M_PI * v) * (1 - 0.4f * v);
}

static uint16_t faceA[40 * 68], faceB[40 * 68];
static inline uint16_t dim565(uint16_t c, int k) {   // k 0..256
  if (k >= 256) return c;
  int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  return (uint16_t)((((r * k) >> 8) << 11) | (((g * k) >> 8) << 5) | ((b * k) >> 8));
}
// Draw a face where the card is, then copy it out
static void faceTo(uint16_t *buf, int x, int y, int w, int h, const Face &f) {
  rect(x, y, w, h, f.bg);
  if (f.ch != ' ') { char s[2] = {f.ch, 0}; textC(*f.f, x, w, y, h, s, f.fg); }
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int sx = x + i, sy = y + j;
      buf[j * w + i] = (sx >= 0 && sx < UI_W && sy >= 0 && sy < UI_H) ? F[sy * UI_W + sx] : BG;
    }
}
// Rows r0..r1-1 of a face, at brightness shade, with a shadow fading out downwards from screen row shadowY
static void blitFace(const uint16_t *face, int x, int y, int w, int r0, int r1, float shade, float shadowY = -1,
                     float shadow = 0) {
  for (int r = r0; r < r1; r++) {
    int sy = y + r;
    if (sy < 0 || sy >= UI_H) continue;
    float k = shade;
    if (shadow > 0 && shadowY >= 0) {
      float d = (sy + 0.5f - shadowY) / 13.0f;
      if (d >= 0 && d < 1) k *= 1 - shadow * (1 - d) * (1 - d);
    }
    int ki = (int)(k * 256);
    for (int c = 0; c < w; c++) {
      int sx = x + c;
      if (sx >= 0 && sx < UI_W) F[sy * UI_W + sx] = dim565(face[r * w + c], ki);
    }
  }
}
// One flap at deg degrees: top = the old top half falling (0..90), else the new bottom half coming down (90..180)
static void drawFlap(const uint16_t *face, int x, int y, int w, int h, bool top, float deg) {
  int hinge = h / 2;
  float psi = (top ? deg : 180 - deg) * (float)M_PI / 180;
  float cs = cosf(psi), sn = sinf(psi);
  if (cs < 0.004f) return;
  float vp = hinge + 0.5f;                         // pivot, in card rows
  float smax = top ? vp : h - vp;
  float D = FT.eye * hinge;
  float P = y + vp;
  float umax = smax * cs * D / (D - smax * sn);
  float cx = x + w * 0.5f;
  float bright = top ? 0.58f + 0.42f * cs : 0.62f + 0.38f * cs;
  int dir = top ? -1 : 1;
  int rows = (int)ceilf(umax + 0.5f);
  for (int j = 0; j < rows; j++) {
    int sy = top ? (int)floorf(P - 0.5f) - j : (int)floorf(P + 0.5f) + j;
    if (sy < 0 || sy >= UI_H) continue;
    float u = fabsf(sy + 0.5f - P);
    float cover = umax - (u - 0.5f);
    cover = cover < 0 ? 0 : cover > 1 ? 1 : cover;
    if (cover <= 0) continue;
    float sd = u * D / (cs * D + u * sn);
    if (sd > smax) sd = smax;
    float k = D / (D - sd * sn);
    float v = vp + dir * sd - 0.5f;
    int v0 = (int)floorf(v);
    float fv = v - v0;
    if (v0 < 0) { v0 = 0; fv = 0; }
    if (v0 >= h - 1) { v0 = h - 2; fv = 1; }
    float b = bright * (top ? 1.0f - 0.10f * sd / smax : 0.92f + 0.08f * sd / smax);
    int bi = (int)(b * 256);
    float half = w * 0.5f * k;
    int x0 = (int)floorf(cx - half), x1 = (int)ceilf(cx + half);
    for (int px = x0; px < x1; px++) {
      if (px < 0 || px >= UI_W) continue;
      float sx = w * 0.5f + (px + 0.5f - cx) / k - 0.5f;
      int u0 = (int)floorf(sx);
      float fu = sx - u0;
      float m = 0, cr = 0, cg = 0, cb = 0, ws = 0;
      for (int dy = 0; dy < 2; dy++)
        for (int dx = 0; dx < 2; dx++) {
          int xx = u0 + dx, yy = v0 + dy;
          float wt = (dx ? fu : 1 - fu) * (dy ? fv : 1 - fv);
          if (xx < 0 || xx >= w || wt <= 0) continue;
          if (yy == hinge) { continue; }          // the split has no colour; it is a gap
          m += wt;
          uint16_t c = face[yy * w + xx];
          cr += wt * (c >> 11); cg += wt * ((c >> 5) & 63); cb += wt * (c & 31); ws += wt;
        }
      if (m <= 0.002f || ws <= 0) continue;
      uint16_t c = (uint16_t)(((int)(cr / ws + 0.5f) << 11) | ((int)(cg / ws + 0.5f) << 5) | (int)(cb / ws + 0.5f));
      uint16_t *d = F + sy * UI_W + px;
      *d = mix(*d, dim565(c, bi), (int)(m * cover * 256));
    }
  }
}

// A w x h card at (x, y) with a character in the middle and the split across.
// flip: animate a change (the countdowns); false: just draw it.
static void tile(const LFont &f, int x, int y, int w, int h, char ch, uint16_t bg, uint16_t fg, bool flip = true) {
  Face nf = {&f, bg, fg, ch};
  int hinge = h / 2;
  if (!flip || w > 40 || h > 68) {
    faceTo(faceA, x, y, w, h, nf);
    rect(x, y + hinge, w, 1, BG);
    return;
  }
  Tile &t = tileAt(x, y, w, h, nf);
  if (!t.flipping && !sameFace(t.cur, nf)) { t.to = nf; t.start = frameNow + tileDelay; t.flipping = true; }
  bool done = false;
  float deg = t.flipping ? flipAngle(t, done) : 0;
  if (done) {
    t.cur = t.to;
    t.flipping = false;
    deg = 0;
    if (!sameFace(t.cur, nf)) { t.to = nf; t.start = frameNow; t.flipping = true; }
  }
  if (!t.flipping || deg <= 0) {
    faceTo(faceA, x, y, w, h, t.cur);
    rect(x, y + hinge, w, 1, BG);
    return;
  }
  faceTo(faceB, x, y, w, h, t.to);                 // the new card
  faceTo(faceA, x, y, w, h, t.cur);                // the old card
  rect(x, y, w, h, BG);
  // behind: the new top (in the falling flap's shade), the old bottom
  float topShade = deg < 90 ? 0.78f + 0.22f * (deg / 90) : 1;
  blitFace(faceB, x, y, w, 0, hinge, topShade);
  float P = y + hinge + 0.5f;
  if (deg < 90) {
    blitFace(faceA, x, y, w, hinge + 1, h, 1, P, 0.30f * sinf(deg * (float)M_PI / 180));
    drawFlap(faceA, x, y, w, h, true, deg);
  } else {
    float psi = (180 - deg) * (float)M_PI / 180;
    float D = FT.eye * hinge, smax = h - (hinge + 0.5f);
    float edge = P + smax * cosf(psi) * D / (D - smax * sinf(psi));
    blitFace(faceA, x, y, w, hinge + 1, h, 1, edge - 1, 0.40f * sinf(psi) + 0.12f);
    drawFlap(faceB, x, y, w, h, false, deg);
  }
}

// "T-" then [d][d] D [h][h] : [m][m] : [s][s] from x (the design's spacing:
// tiles 17 wide, 2 apart, colons 6 wide with 2 on each side). Returns the end.
struct TileLook { uint16_t bg, fg, colon, lastBg, lastFg; };
static const TileLook LIVE = {TILE, AMBER, AMBER_DIM, WARM_BG, WARM};
static const TileLook HELD = {TILE_HOLD, AMBER_DIM, AMBER_DIM, TILE_HOLD, AMBER_DIM};

static int tileRow(int x, int y, const char *s, const TileLook &k) {
  int n = (int)strlen(s);
  int xs[24], pos = x;
  for (int i = 0; i < n && i < 24; i++) {          // where each card goes
    xs[i] = pos;
    char c = s[i];
    pos += c == ':' ? 8 : c == 'D' ? 11 : c == ' ' ? 6 : 19;
  }
  uint16_t delay[24] = {0};                          // changed cards flip right to left, 70 ms apart
  int order = 0;
  for (int i = n - 1; i >= 0; i--) {
    char c = s[i];
    if (i >= 24 || c == ':' || c == 'D' || c == ' ') continue;
    bool last = i == n - 1;
    Face f = {&F28B, last ? k.lastBg : k.bg, last ? k.lastFg : k.fg, c};
    if (tileWillFlip(xs[i], y, 17, 30, f)) delay[i] = (uint16_t)(order++ * FT.staggerMs);
  }
  for (int i = 0; i < n && i < 24; i++) {
    char c = s[i];
    bool last = i == n - 1;
    if (c == ':') textC(F24B, xs[i], 6, y, 30, ":", k.colon);
    else if (c == 'D') textC(F13B, xs[i], 9, y + 14, 14, "D", AMBER_DIM);
    else if (c != ' ') {
      tileDelay = delay[i];
      tile(F28B, xs[i], y, 17, 30, c, last ? k.lastBg : k.bg, last ? k.lastFg : k.fg);
      tileDelay = 0;
    }
  }
  return pos;
}
// "2D14:05:33", "14:05:33", "09:58" (minutes) from seconds
static void clockText(char *out, size_t n, int32_t secs, bool minutesOnly) {
  if (secs < 0) secs = 0;
  int32_t d = secs / 86400, h = secs / 3600 % 24, m = secs / 60 % 60, s = secs % 60;
  if (minutesOnly) snprintf(out, n, "%02ld:%02ld", (long)(secs / 60 > 99 ? 99 : secs / 60), (long)s);
  else if (d > 0) snprintf(out, n, "%ldD%02ld:%02ld:%02ld", (long)(d > 99 ? 99 : d), (long)h, (long)m, (long)s);
  else snprintf(out, n, "%02ld:%02ld:%02ld", (long)h, (long)m, (long)s);
}

// ── Pieces shared by the screens ────────────────────────────────────────────
// The rocket's name at the top left: Starship in an amber tag, the others amber
// text. Returns where the next text may start.
static int rocketTag(uint8_t r, int x, int y, bool held = false) {
  if (r == ROCKET_SS) {
    rect(x, y, 50, 13, held ? GRAY : AMBER);
    textC(F13B, x, 50, y, 13, "STARSHIP", BG);
    return x + 54;
  }
  const char *n = r == ROCKET_FH ? "FALCON HEAVY" : r == ROCKET_F9 ? "FALCON 9" : "SPACEX";
  int w = text(F13B, x, y, 13, n, held ? AMBER_DIM : AMBER);
  return x + w + 6 > 58 ? x + w + 6 : 58;
}
static const char *rocketCode(uint8_t r) { return r == ROCKET_SS ? "SS" : r == ROCKET_FH ? "FH" : r == ROCKET_F9 ? "F9" : "--"; }

static void pageDots(int x, int n, int cur, int y0 = 24) {
  for (int i = 0; i < n; i++) rect(x, y0 + i * 8, 4, 4, i == cur ? AMBER : DARK);
}
static void scrollBar(int sel, int count) {
  rect(276, 4, 3, 68, TRACK);
  if (count < 1) return;
  int h = (int)lroundf(68.0f / count), y = 4 + (int)lroundf(68.0f * sel / count);
  if (h < 3) h = 3;
  rect(276, y, 3, h, AMBER);
}
static void counter(int sel, int count) {
  char c[12];
  snprintf(c, sizeof c, "%d/%d", sel + 1, count);
  textR(F13, 264, 3, 13, c, GRAY);
}

// Top right: how fresh the data is
static void badge(const UiView &v) {
  switch (v.badge) {
    case BADGE_AGE: textR(F12, 280, 3, 13, v.badgeText, GRAY); break;
    case BADGE_UPDATING:
      rect(224, 3, 8, 12, TILE);
      if ((frameNow / 400) % 2 == 0) rect(224, 6, 8, 6, AMBER);
      textR(F12, 280, 3, 13, "UPDATING", AMBER);
      break;
    case BADGE_OFFLINE:
      rect(222, 2, 58, 15, RED);
      textC(F12B, 222, 58, 2, 15, "NO WI-FI", BG);
      break;
    case BADGE_STALE:
      box(222, 2, 58, 15, AMBER, 1);
      textC(F12, 222, 58, 2, 15, v.badgeText, AMBER);
      break;
    default: break;
  }
}

// The status box at the right of the countdown
static void statusBox(uint8_t st, uint8_t mode) {
  if (mode == HOME_PLUS || st == LS_FLIGHT || st == LS_SUCCESS || st == LS_PARTIAL || st == LS_FAILURE) {
    if (mode == HOME_PLUS || st == LS_FLIGHT) {
      rect(236, 22, 44, 30, AMBER);
      textC(F13B, 236, 44, 22, 30, "LIFTOFF", BG);
      return;
    }
  }
  switch (st) {
    case LS_GO: box(236, 22, 44, 30, GREEN); textC(F24B, 236, 44, 22, 30, "GO", GREEN); break;
    case LS_HOLD: box(236, 22, 44, 30, RED); textC(F20B, 236, 44, 22, 30, "HOLD", RED); break;
    case LS_TBC: box(236, 22, 44, 30, GRAY); textC(F22B, 236, 44, 22, 30, "TBC", GRAY); break;
    case LS_SUCCESS: box(236, 22, 44, 30, GREEN); textC(F13B, 236, 44, 22, 30, "SUCCESS", GREEN); break;
    case LS_FAILURE: box(236, 22, 44, 30, RED); textC(F13B, 236, 44, 22, 30, "FAILURE", RED); break;
    case LS_PARTIAL: box(236, 22, 44, 30, AMBER); textC(F13B, 236, 44, 22, 30, "PARTIAL", AMBER); break;
    default: box(236, 22, 44, 30, GRAY); textC(F22B, 236, 44, 22, 30, "TBD", GRAY); break;
  }
}

// The result of a past launch: a mark and a word, ending at `right`
static void result(uint8_t st, int right, int y, int h, bool big) {
  const char *w = st == LS_SUCCESS ? "SUCCESS" : st == LS_FAILURE ? "FAILURE" : st == LS_PARTIAL ? "PARTIAL" : "UNKNOWN";
  uint16_t c = st == LS_SUCCESS ? GREEN : st == LS_FAILURE ? RED : st == LS_PARTIAL ? AMBER : GRAY;
  int x = right - textW(F13B, w);
  text(F13B, x, y, h, w, c);
  int s = big ? 9 : 8, mx = x - (big ? 12 : 11), my = y + (h - s) / 2 + (big ? 0 : 1);
  if (st == LS_SUCCESS) {               // a tick, 2 px
    for (int i = 0; i < 3; i++) { rect(mx + i, my + 4 + i, 2, 2, c); }
    for (int i = 0; i < 6; i++) { rect(mx + 3 + i, my + 6 - i, 2, 2, c); }
  } else if (st == LS_FAILURE) {        // a cross
    for (int i = 0; i < s - 1; i++) { rect(mx + i, my + i, 2, 2, c); rect(mx + s - 2 - i, my + i, 2, 2, c); }
  } else if (st == LS_PARTIAL) {        // a half-filled square
    box(mx, my, s, s, c, 1);
    rect(mx, my, s / 2, s, c);
  } else {
    box(mx, my, s, s, c, 1);
  }
}

// ── Screens ─────────────────────────────────────────────────────────────────
static void homeScreen(const UiView &v) {
  bool held = v.homeMode == HOME_HOLD;
  int mx = rocketTag(v.rocket, 4, 3, held);
  textCut(F13, mx, 3, 13, v.mission, LIGHT, 146 - mx);
  const LRocket &r = rocketShape(v.rocket, 0);
  rocket(r, 150, 9 - r.h / 2, held ? AMBER_DIM : AMBER);
  badge(v);

  char t[20];
  if (v.homeMode == HOME_NET) {
    text(F26B, 4, 22, 30, "NET", AMBER);
    int x = 40;
    for (const char *p = v.netText; *p; p++) {
      if (*p == ' ') { x += 6; continue; }
      tile(F28B, x, 22, 17, 30, *p, TILE, AMBER, false);
      x += 19;
    }
  } else {
    text(F26B, 4, 22, 30, v.homeMode == HOME_PLUS ? "T+" : "T-", held ? AMBER_DIM : AMBER);
    clockText(t, sizeof t, v.secs, false);
    tileRow(30, 22, t, held ? HELD : LIVE);
  }
  statusBox(v.status, v.homeMode);
  text(F13, 4, 58, 14, v.line, held ? RED : LIGHT);
  textR(F13, 280, 58, 14, v.site, GRAY);
  if (v.rocket == ROCKET_SS && !held) rect(0, 74, 284, 2, AMBER);
}

static void listScreen(const UiView &v) {
  text(F13B, 4, 3, 13, v.past ? "PAST LAUNCHES" : "UPCOMING", AMBER);
  if (v.count) counter(v.sel, v.count);
  scrollBar(v.sel, v.count);
  if (!v.rowCount) {
    textC(F13, 4, 268, 30, 14, v.past ? "NO PAST LAUNCHES YET" : "NO LAUNCHES TO SHOW", GRAY);
    return;
  }
  const UiRow &a = v.rows[0];
  bool ss = a.rocket == ROCKET_SS;
  if (ss && !v.past) { rect(4, 18, 268, 26, WARM_BG); box(4, 18, 268, 26, AMBER, 1); }
  else rect(4, 18, 268, 26, TILE);
  rocketMid(a.rocket, 1, 9, 31, AMBER);
  // the right column first: the name gets what is left
  int left;
  if (v.past) {
    result(a.status, 268, 19, 12, true);
    left = textR(F13, 268, 31, 13, a.date, LIGHT);
    int l2 = 268 - textW(F13B, "SUCCESS") - 12;
    if (l2 < left) left = l2;
  } else {
    left = textR(F13B, 268, 19, 13, a.when, AMBER);
    int l2 = textR(F13, 268, 31, 13, a.date, LIGHT);
    if (l2 < left) left = l2;
  }
  int maxW = left - 54 - 6;
  const LFont &f = fit(a.name, maxW, F24B, F20B, F13B);
  textCut(f, 54, 19, 26, a.name, CREAM, maxW);
  for (int i = 1; i < v.rowCount && i < 3; i++) {
    const UiRow &b = v.rows[i];
    int y = 46 + (i - 1) * 13;
    textC(F12B, 6, 18, y, 14, rocketCode(b.rocket), b.rocket == ROCKET_SS ? AMBER : GRAY);
    int l;
    if (v.past) { result(b.status, 268, y, 14, false); l = 268 - textW(F13B, "SUCCESS") - 14; }
    else l = textR(F13, 268, y, 14, b.date, GRAY);
    textCut(F13, 30, y, 14, b.name, LIGHT, l - 30 - 6);
  }
}

// Words of `s` that fit maxW, from *p on; advances *p. Returns the line's length.
static int wrapLine(const char *&p, int maxW, char *line, int n) {
  while (*p == ' ') p++;
  int len = 0, lastBreak = -1;
  const char *start = p;
  char buf[160];
  while (start[len] && start[len] != '\n' && len < (int)sizeof buf - 1) {
    memcpy(buf, start, len + 1);
    buf[len + 1] = 0;
    if (textW(F13, buf) > maxW) break;
    if (start[len] == ' ') lastBreak = len;
    len++;
  }
  int take = len;
  if (start[len] && start[len] != '\n' && lastBreak > 0) take = lastBreak;
  if (take == 0 && start[0] && start[0] != '\n') take = 1;
  int c = take < n - 1 ? take : n - 1;
  memcpy(line, start, c);
  line[c] = 0;
  p = start + take;
  if (*p == '\n') p++;
  return take;
}
#define ABOUT_W 262
int uiAboutLines(const char *text) {
  int n = 0;
  char line[100];
  for (const char *p = text; *p && n < 40;) {
    wrapLine(p, ABOUT_W, line, sizeof line);
    while (*p == ' ') p++;
    n++;
  }
  return n;
}

static void detailScreen(const UiView &v, uint32_t now) {
  static const char *titles[] = {"MISSION  1/4", "LAUNCH VEHICLE  2/4", "ABOUT  3/4", "WATCH LIVE  4/4"};
  text(F13B, 4, 3, 13, titles[v.page & 3], AMBER);
  if (v.page == 0) {
    pageDots(276, 4, 0);
    const LRocket &r = rocketShape(v.rocket, 2);
    int rx = 264 - r.w;
    rocket(r, rx, 33 - r.h / 2, AMBER);
    int maxW = rx - 4 - 8;
    const LFont &f = fit(v.mission, maxW, F28B, F24B, F20B);
    textCut(f, 4, 18, 30, v.mission, CREAM, maxW);
    textCut(F13, 4, 56, 14, v.kind, LIGHT, 268);
    return;
  }
  if (v.page == 1) {
    pageDots(276, 4, 1);
    if (v.detailLoading && !v.vehicle[0]) {
      text(F28B, 4, 17, 30, "LOADING", GRAY);
    } else {
      const LFont &f = fit(v.vehicle, 266, F28B, F24B, F20B);
      textCut(f, 4, 17, 30, v.vehicle, CREAM, 266);
      text(F13B, 4, 48, 12, v.landing, WARM);
    }
    textCut(F13, 4, 61, 12, v.pad, LIGHT, 266);
    return;
  }
  if (v.page == 2) {
    pageDots(276, 4, 2);
    const char *src = v.about && v.about[0] ? v.about : (v.detailLoading ? "Loading..." : "No description yet.");
    int total = uiAboutLines(src);
    // more than 3 lines: one line further every 3 s, a pause at the end, then from the top
    int first = 0;
    if (total > 3) {
      int steps = total - 3 + 2;
      first = (int)((now / 3000) % steps);
      if (first > total - 3) first = total - 3;
    }
    const char *p = src;
    char line[100];
    for (int i = 0; i < first; i++) wrapLine(p, ABOUT_W, line, sizeof line);
    for (int i = 0; i < 3 && *p; i++) {
      wrapLine(p, ABOUT_W, line, sizeof line);
      bool fade = i == 2 && first + 3 < total;
      text(F13, 4, 19 + i * 17, 15, line, fade || (total <= 3 && i == 2 && total == 3) ? LIGHT : CREAM);
    }
    if (total > 3) {
      rect(270, 20, 2, 52, TRACK);
      int h = 52 * 3 / total, y = 20 + (52 - h) * first / (total - 3);
      rect(270, y, 2, h, AMBER_DIM);
    }
    return;
  }
  // webcast
  pageDots(198, 4, 3);
  if (v.qr && v.qrSize > 0) {
    rect(208, 0, 76, 76, CREAM);
    int m = 74 / v.qrSize;
    if (m < 1) m = 1;
    int ox = 208 + (76 - v.qrSize * m) / 2, oy = (76 - v.qrSize * m) / 2;
    for (int y = 0; y < v.qrSize; y++)
      for (int x = 0; x < v.qrSize; x++)
        if (v.qr[y * v.qrSize + x]) rect(ox + x * m, oy + y * m, m, m, BG);
  }
  if (v.web == 2) {
    rect(4, 25, 8, 8, RED);
    text(F28B, 16, 17, 24, "LIVE", RED);
    text(F13B, 4, 46, 13, "SCAN TO WATCH", CREAM);
  } else if (v.web == 1) {
    text(F28B, 4, 17, 24, "WEBCAST", AMBER);
    text(F13B, 4, 46, 13, "SCAN TO WATCH", CREAM);
  } else {
    text(F28B, 4, 17, 24, v.detailLoading ? "LOADING" : "NO LINK YET", GRAY);
    text(F13B, 4, 46, 13, "NO WEBCAST LINK", LIGHT);
  }
  textCut(F12, 4, 60, 12, v.webLine, LIGHT, 190);
}

static void bigNumber(int n, int x, int y) {    // digits in tiles, e.g. 142
  char s[8];
  snprintf(s, sizeof s, "%d", n);
  for (int i = 0; s[i]; i++) tile(F28B, x + i * 19, y, 17, 30, s[i], TILE, AMBER, false);
}

static void statsScreen(const UiView &v) {
  char s[48];
  if (v.page == 0) {
    snprintf(s, sizeof s, "THIS YEAR \xC2\xB7 %d", v.year);
    text(F13B, 4, 3, 13, s, AMBER);
    pageDots(276, 3, 0, 26);
    if (!v.statsValid) { text(F13, 4, 30, 14, "COUNTING THIS YEAR'S LAUNCHES...", GRAY); return; }
    bigNumber(v.yearTotal, 4, 18);
    int n = v.yearTotal >= 1000 ? 4 : v.yearTotal >= 100 ? 3 : v.yearTotal >= 10 ? 2 : 1;
    text(F13, 4 + n * 19 + 5, 30, 14, "LAUNCHES", GRAY);
    snprintf(s, sizeof s, "SUCCESS %s \xC2\xB7 %s %d", v.success, v.month, v.monthCount);
    text(F13, 4, 58, 14, s, LIGHT);
    const struct { uint8_t r; const char *name; int n; int y; } rows[] = {
        {ROCKET_F9, "FALCON 9", v.f9, 15}, {ROCKET_FH, "HEAVY", v.fh, 34}, {ROCKET_SS, "STARSHIP", v.ss, 55}};
    for (auto &r : rows) {
      bool ss = r.r == ROCKET_SS;
      rocketMid(r.r, 1, 140, r.y + 7, ss ? AMBER : LIGHT);
      text(F12, 186, r.y, 14, r.name, GRAY);
      char c[8];
      snprintf(c, sizeof c, "%d", r.n);
      textR(F13B, 268, r.y - 1, 16, c, AMBER);
    }
    return;
  }
  if (v.page == 1) {
    text(F13B, 4, 3, 13, "LAUNCHES PER MONTH", AMBER);
    pageDots(276, 3, 1, 26);
    snprintf(s, sizeof s, "%s %d", v.month, v.monthCount);
    textR(F13B, 268, 3, 13, s, WARM);
    static const char *M = "JFMAMJJASOND";
    int mx = 1;
    for (int i = 0; i < 12; i++) if (v.perMonth[i] > mx) mx = v.perMonth[i];
    for (int i = 0; i < 12; i++) {
      int x = 4 + i * 22;
      bool cur = i == v.curMonth;
      if (i <= v.curMonth && v.perMonth[i] > 0) {
        int h = (int)lroundf(36.0f * v.perMonth[i] / mx);
        if (h < 2) h = 2;
        rect(x, 58 - h, 18, h, cur ? AMBER : AMBER_DIM);
        rect(x, 58 - h, 18, 1, cur ? WARM : BAR_TOP);
      }
      char m[2] = {M[i], 0};
      textC(F12B, x, 18, 60, 13, m, cur ? AMBER : GRAY);
    }
    rect(4, 58, 262, 1, DARK);
    return;
  }
  text(F13B, 4, 3, 13, "ALL TIME", AMBER);
  pageDots(276, 3, 2, 26);
  if (!v.allTime) { text(F13, 4, 30, 14, "LOADING...", GRAY); return; }
  bigNumber(v.allTime, 4, 18);
  int n = v.allTime >= 1000 ? 4 : v.allTime >= 100 ? 3 : 2;
  text(F13, 4 + n * 19 + 5, 30, 14, "LAUNCHES", GRAY);
  text(F12, 4, 58, 14, "FALCON 9 \xC2\xB7 HEAVY \xC2\xB7 STARSHIP", LIGHT);
  textR(F13, 268, 3, 13, "STARSHIP FLIGHTS", GRAY);
  rocket(RK_SS_MID, 140, 37 - RK_SS_MID.h / 2, AMBER);
  char c[8];
  snprintf(c, sizeof c, "%d", v.ssAll);
  int w = (int)strlen(c) * 19 - 2;
  for (int i = 0; c[i]; i++) tile(F28B, 266 - w + i * 19, 22, 17, 30, c[i], TILE, AMBER, false);
}

static void alertScreen(const UiView &v) {
  // the corners
  rect(0, 0, 10, 2, AMBER); rect(0, 0, 2, 10, AMBER);
  rect(274, 0, 10, 2, AMBER); rect(282, 0, 2, 10, AMBER);
  rect(0, 74, 10, 2, AMBER); rect(0, 66, 2, 10, AMBER);
  rect(274, 74, 10, 2, AMBER); rect(282, 66, 2, 10, AMBER);
  rect(14, 4, 76, 13, AMBER);
  textC(F13B, 14, 76, 4, 13, "LAUNCH ALERT", BG);
  char s[64];
  snprintf(s, sizeof s, "%s %s", v.rocket == ROCKET_SS ? "STARSHIP" : v.rocket == ROCKET_FH ? "FALCON HEAVY" : "FALCON 9",
           v.mission);
  textCut(F13, 96, 4, 13, s, LIGHT, 174);
  text(F26B, 14, 22, 30, "T-", AMBER);
  char t[12];
  clockText(t, sizeof t, v.secs, true);
  tileRow(40, 22, t, LIVE);
  textR(F24B, 270, 22, 30, v.alertIn, CREAM);
  text(F13, 14, 58, 14, v.line, LIGHT);
  textR(F13B, 270, 58, 14, "PRESS TO VIEW", AMBER);
}

static void finalScreen(const UiView &v) {
  if (v.rocket == ROCKET_SS) { rect(4, 4, 50, 13, AMBER); textC(F13B, 4, 50, 4, 13, "STARSHIP", BG); }
  else text(F13B, 4, 4, 13, v.rocket == ROCKET_FH ? "FALCON HEAVY" : "FALCON 9", AMBER);
  textCut(F13, 4, 20, 14, v.mission, LIGHT, 100);
  text(F13B, 4, 40, 14, "T-MINUS", AMBER);
  textCut(F13, 4, 58, 14, v.site, GRAY, 100);
  int n = v.secs < 0 ? 0 : v.secs > 10 ? 10 : v.secs;
  bool warm = n <= 3;
  uint16_t bg = warm ? WARM_BG : TILE, fg = warm ? WARM : AMBER;
  if (n >= 10) {
    tile(F66B, 108, 4, 40, 68, '1', bg, fg);
    tile(F66B, 152, 4, 40, 68, '0', bg, fg);
  } else {
    tileSeed = n == 9 ? '0' : 0;                       // 10 -> 9: the new card flips in
    tile(F66B, 130, 4, 40, 68, (char)('0' + n), bg, fg);
    tileSeed = 0;
  }
  for (int i = 0; i < 10; i++) {
    if (i < n) rect(268, 4 + i * 7, 8, 4, AMBER);
    else box(268, 4 + i * 7, 8, 4, DARK, 1);
  }
}

// The exhaust: a soft cone from the nozzle at (nx, cy) going left, white-hot
// at the nozzle, then amber, then orange, fading out at the edges and the end.
static void plume(int nx, int cy, float len, float rad, int32_t t) {
  static const uint16_t HOT = C(0xFFF6E0), YEL = C(0xFFD27A), ORA = C(0xE0701A);
  for (int px = nx - 1; px >= nx - (int)len && px >= 0; px--) {
    if (px >= UI_W) continue;
    float d = (nx - px) / len;                                   // 0 at the nozzle .. 1 at the end
    float wob = 0.12f * sinf(px * 0.45f + t * 0.05f);
    float rr = rad * (0.55f + 1.7f * sqrtf(d)) * (1 - 0.55f * d * d) * (1 + wob * d);
    int y0 = (int)floorf(cy - rr), y1 = (int)ceilf(cy + rr);
    for (int y = y0; y <= y1; y++) {
      float q = fabsf(y + 0.5f - cy) / rr;
      if (q >= 1) continue;
      float a = powf(1 - q * q, 1.4f) * (1 - powf(d, 1.6f));
      float heat = (1 - d) * (1 - q);
      uint16_t c = heat > 0.55f ? mix(YEL, HOT, (int)((heat - 0.55f) / 0.45f * 256))
                 : heat > 0.25f ? mix(AMBER, YEL, (int)((heat - 0.25f) / 0.30f * 256))
                                : mix(ORA, AMBER, (int)(heat / 0.25f * 256));
      pxa(px, y, c, (int)(a * 256));
    }
  }
}

// The liftoff: the word flips in, the rocket leaves to the right on a growing
// flame, a trail of exhaust stays, then the sketch goes back home.
static void liftoffScreen(const UiView &v, uint32_t now) {
  int32_t t = (int32_t)(now - v.liftAt);
  int mx = rocketTag(v.rocket, 4, 3);
  textCut(F13, mx, 3, 13, v.mission, LIGHT, 146 - mx);
  static const char *W = "LIFTOFF";
  for (int i = 0; i < 7; i++) {
    int x = 4 + i * 19;
    bool on = t >= i * 60 - 120;
    if (on) tile(F28B, x, 22, 17, 30, W[i], AMBER, BG);
    else tile(F28B, x, 22, 17, 30, ' ', TILE, BG);
  }
  // the rocket: x of its body, eased in
  float ft = (float)t;
  float bx = 152 + 0.04083f * ft + 1.0417e-5f * ft * ft;
  if (t > 1200) bx += 1.56e-4f * (ft - 1200) * (ft - 1200);
  int body = (int)lroundf(bx);
  const LRocket &r = rocketShape(v.rocket, 3);
  float grow = t < 0 ? 0 : t > 1200 ? 1 : t / 1200.0f;
  float flick = 1 + 0.07f * sinf(t * 0.031f) + 0.05f * sinf(t * 0.077f + 1.3f);
  float len = (16 + 52 * grow) * flick;
  int fx = body - 2;                                   // the engines' end of the rocket
  int tail = fx - (int)len;
  // the smoke it leaves: warm, soft, wider where it is older, fading away
  if (t >= 300 && tail > 140) {
    float fade = t < 1700 ? 1 : 1 - (t - 1700) / 1000.0f;
    int x1 = tail + 6 < UI_W ? tail + 6 : UI_W;
    for (int px = 140; px < x1 && fade > 0; px++) {
      float age = (x1 - px) / 150.0f;
      if (age > 1) age = 1;
      float rr = 1.6f + 4.0f * age;
      float cy = 37 + 0.9f * sinf(px * 0.17f + 0.5f) * age;
      float a0 = 0.42f * fade * (1 - 0.55f * age) * (px < 160 ? (px - 140) / 20.0f : 1);
      uint16_t c = mix(C(0x6A5C48), C(0xFFD27A), (int)((1 - age) * 150));
      for (int y = (int)(cy - rr); y <= (int)(cy + rr) + 1; y++) {
        float q = fabsf(y + 0.5f - cy) / rr;
        if (q < 1) pxa(px, y, c, (int)(a0 * powf(1 - q * q, 1.5f) * 256));
      }
    }
  }
  if (fx < UI_W + (int)len) {
    if (v.rocket == ROCKET_FH) {                       // three cores, three plumes
      int gap = (int)lroundf((r.h - 1) * 0.265f);      // core to core (see tools/make_assets.py)
      for (int k = -1; k <= 1; k++) plume(fx, 37 + k * gap, len * 0.9f, (r.h - 1) * 0.11f + 0.6f, t + k * 37);
    }
    else plume(fx, 37, len, r.h * 0.32f + 1, t);
    rocket(r, fx, 37 - r.h / 2, AMBER);
  }
  if (t < 200) {
    text(F13, 4, 58, 14, "T-00:00:00", LIGHT);
    textR(F13B, 280, 58, 14, "IGNITION", AMBER);
  } else {
    text(F13, 4, 58, 14, v.liftTime, LIGHT);
    textR(F13B, 280, 58, 14, "CLEAR OF THE TOWER", AMBER);
  }
  rect(0, 74, 284, 2, AMBER);
}

static void menuScreen(const UiView &v) {
  text(F13B, 4, 3, 13, "MENU", AMBER);
  counter(v.sel, v.itemCount);
  scrollBar(v.sel, v.itemCount);
  rect(4, 18, 268, 26, TILE);
  if (v.itemCount <= 0) return;
  text(F24B, 10, 19, 26, v.items[v.sel], CREAM);
  if (v.values && v.values[v.sel]) textR(F13B, 268, 19, 26, v.values[v.sel], AMBER);
  for (int i = 1; i < 3 && v.sel + i < v.itemCount; i++) {
    int k = v.sel + i, y = 46 + (i - 1) * 13;
    text(F13, 10, y, 14, v.items[k], LIGHT);
    if (v.values && v.values[k]) textR(F13, 268, y, 14, v.values[k], GRAY);
  }
}

// Setup and the settings page: the sketch draws the code at (1, 1) after this
static void codeScreen(const UiView &v) {
  rect(0, 0, 76, 76, CREAM);
  textCut(F13B, 86, 4, 13, v.title, AMBER, 194);
  const LFont &f = fit(v.big, 194, F28B, F24B, F20B);
  textCut(f, 86, 20, 30, v.big, CREAM, 194);
  textCut(F13, 86, 58, 14, v.sub, LIGHT, 194);
}

static void waitScreen(const UiView &v) {
  text(F13B, 4, 3, 13, "LAUNCH TRACKER", AMBER);
  badge(v);
  int x = 4;
  for (const char *p = v.big; *p && x < 230; p++) {
    if (*p == ' ') { x += 8; continue; }
    tile(F28B, x, 22, 17, 30, *p, TILE, AMBER);
    x += 19;
  }
  textCut(F13, 4, 58, 14, v.line, LIGHT, 276);
}

static void aboutScreen(const UiView &v) {
  text(F13B, 4, 3, 13, "ABOUT", AMBER);
  textR(F13, 280, 3, 13, v.sub, GRAY);
  text(F24B, 4, 18, 26, "LAUNCH TRACKER", CREAM);
  text(F13, 4, 46, 14, "DATA: LAUNCH LIBRARY 2 BY THE SPACE DEVS", LIGHT);
  text(F12, 4, 60, 14, "THESPACEDEVS.COM \xC2\xB7 FREE TIER, 15 REQUESTS AN HOUR", GRAY);
}

bool uiDraw(uint16_t *fb, const UiView &v, uint32_t now) {
  F = fb;
  frameNow = now;
  noClip();
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = BG;
  bool moving = false;
  switch (v.screen) {
    case UI_HOME: homeScreen(v); moving = v.badge == BADGE_UPDATING; break;
    case UI_LIST: listScreen(v); break;
    case UI_DETAIL: detailScreen(v, now); moving = v.page == 2; break;
    case UI_STATS: statsScreen(v); break;
    case UI_ALERT: alertScreen(v); break;
    case UI_FINAL: finalScreen(v); break;
    case UI_LIFTOFF: liftoffScreen(v, now); moving = true; break;
    case UI_SETUP: case UI_PHONE: codeScreen(v); break;
    case UI_MENU: menuScreen(v); break;
    case UI_ABOUT: aboutScreen(v); break;
    case UI_WAIT: waitScreen(v); moving = v.badge == BADGE_UPDATING; break;
  }
  return moving || anyFlipping();
}
