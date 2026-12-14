// FlipClock drawing - see clock_ui.h
#include "clock_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "assets.h"

// ── Colours ─────────────────────────────────────────────────────────────────
// Card themes: 0 white cards, black digits; 1 black cards, white digits
struct CardTheme {
  uint8_t topA[3], topB[3];   // top half: at the top, at the hinge
  uint8_t botA[3], botB[3];   // bottom half: at the hinge, at the bottom
  uint8_t ink[3];             // the digits
  uint8_t edge[3];            // a flap seen edge-on
};
static const CardTheme THEMES[2] = {
  {{247, 245, 240}, {226, 224, 218}, {236, 234, 229}, {214, 212, 206}, {22, 24, 28}, {92, 92, 94}},
  {{62, 62, 65}, {46, 46, 49}, {42, 42, 45}, {30, 30, 33}, {240, 238, 232}, {120, 120, 124}},
};

static const uint16_t C_BG     = rgb565(8, 9, 11);
static const uint16_t C_TEXT   = rgb565(178, 180, 184);
static const uint16_t C_ACCENT = rgb565(43, 179, 185);
static const uint16_t C_CITY   = rgb565(240, 240, 236);
static const uint16_t C_DIM    = rgb565(120, 122, 128);
static const uint16_t C_DOT    = rgb565(58, 60, 66);

// Card positions: [six][card] -> x. Cards start at y = CARD_Y.
#define CARD_Y 3
static const int X6[6] = {7, 49, 101, 143, 195, 237};          // 40 wide
static const int X4[4] = {10, 73, 151, 214};                     // 60 wide
#define INFO_Y 62                                                // top of the text box

// ── Pixels ──────────────────────────────────────────────────────────────────
static inline void unpack(uint16_t c, int &r, int &g, int &b) {
  r = (c >> 11) & 31; g = (c >> 5) & 63; b = c & 31;
}
// a: 0..256
static inline uint16_t mix(uint16_t dst, uint16_t src, int a) {
  if (a >= 256) return src;
  if (a <= 0) return dst;
  int dr, dg, db, sr, sg, sb;
  unpack(dst, dr, dg, db);
  unpack(src, sr, sg, sb);
  int r = dr + (((sr - dr) * a) >> 8), g = dg + (((sg - dg) * a) >> 8), b = db + (((sb - db) * a) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | b);
}
// k: 0..256 brightness
static inline uint16_t shade565(uint16_t c, int k) {
  if (k >= 256) return c;
  int r, g, b;
  unpack(c, r, g, b);
  return (uint16_t)((((r * k) >> 8) << 11) | (((g * k) >> 8) << 5) | ((b * k) >> 8));
}
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// ── Building the cards ──────────────────────────────────────────────────────
bool FlipUi::buildSize(Size &s, int w, int h, const uint8_t *digits, void *(*alloc)(size_t)) {
  s.w = w; s.h = h; s.hinge = h / 2;
  s.mask = (uint8_t *)alloc(w * h);
  if (!s.mask) return false;
  const int R = 5, SS = 4;                    // corner radius, supersampling
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int cover = 0;
      for (int sy = 0; sy < SS; sy++)
        for (int sx = 0; sx < SS; sx++) {
          float px = x + (sx + 0.5f) / SS, py = y + (sy + 0.5f) / SS;
          float cx = px < R ? R : px > w - R ? w - R : px;
          float cy = py < R ? R : py > h - R ? h - R : py;
          float dx = px - cx, dy = py - cy;
          if (dx * dx + dy * dy <= R * R) cover++;
        }
      int m = cover * 255 / (SS * SS);
      if (y == s.hinge) m = 0;                                        // the split
      if ((x < 2 || x >= w - 2) && y >= s.hinge - 1 && y <= s.hinge + 1) m = 0;   // notches
      s.mask[y * w + x] = (uint8_t)m;
    }
  }
  s.digits = digits;
  for (int d = 0; d < 11; d++) {
    s.face[d] = (uint16_t *)alloc(w * h * 2);
    if (!s.face[d]) return false;
  }
  paintSize(s);
  return true;
}

// Colour the cards of one size in the current theme
void FlipUi::paintSize(Size &s) {
  const CardTheme &T = THEMES[_theme];
  const int w = s.w, h = s.h;
  for (int d = 0; d < 11; d++) {
    const uint8_t *dm = d < 10 ? s.digits + d * w * h : nullptr;
    for (int y = 0; y < h; y++) {
      float c[3], k = 1;
      if (y < s.hinge) {
        float t = (float)y / (s.hinge - 1);
        for (int i = 0; i < 3; i++) c[i] = T.topA[i] + (T.topB[i] - T.topA[i]) * t;
        if (y == s.hinge - 1) k = 0.84f;
      } else {
        float t = (float)(y - s.hinge - 1) / (h - s.hinge - 2);
        for (int i = 0; i < 3; i++) c[i] = T.botA[i] + (T.botB[i] - T.botA[i]) * clampf(t, 0, 1);
        if (y == s.hinge + 1) k = 0.74f;
        if (y == s.hinge + 2) k = 0.90f;
      }
      for (int x = 0; x < w; x++) {
        float a = dm ? dm[y * w + x] / 255.0f : 0;
        float px[3];
        for (int i = 0; i < 3; i++) px[i] = clampf((c[i] + (T.ink[i] - c[i]) * a) * k, 0, 255);
        s.face[d][y * w + x] = rgb565((uint8_t)px[0], (uint8_t)px[1], (uint8_t)px[2]);
      }
    }
  }
}

void FlipUi::theme(int t) {
  t = t == 1 ? 1 : 0;
  if (t == _theme) return;
  _theme = t;
  paintSize(_small);
  paintSize(_large);
}

bool FlipUi::begin(void *(*alloc)(size_t)) {
  return buildSize(_small, DIGIT_S_W, DIGIT_S_H, &DIGIT_S[0][0], alloc) &&
         buildSize(_large, DIGIT_L_W, DIGIT_L_H, &DIGIT_L[0][0], alloc);
}

// ── Cards ───────────────────────────────────────────────────────────────────
void FlipUi::setSeconds(bool on) {
  if (on == _six) return;
  _six = on;
  for (Card &c : _card) { c.cur = c.to = c.target; c.flipping = false; }
}

void FlipUi::set(const uint8_t *digits) {
  int n = _six ? 6 : 4;
  for (int i = 0; i < n; i++) {
    Card &c = _card[i];
    c.cur = c.to = c.target = digits[i];
    c.flipping = false;
  }
}

void FlipUi::startFlip(int i, uint32_t at) {
  Card &c = _card[i];
  if (c.riffle && c.cur != BLANK && c.target != BLANK) c.to = (uint8_t)((c.cur + 1) % c.wrap);
  else c.to = c.target;
  c.last = c.to == c.target;
  c.dur = c.last ? timing.flipMs : timing.riffleMs;
  c.fallPart = c.last ? timing.fallPart : 1.0f;
  c.start = at;
  c.flipping = true;
}

void FlipUi::show(const uint8_t *digits, uint32_t now, bool riffle, const uint8_t *wrap) {
  int n = _six ? 6 : 4, k = 0;
  for (int i = n - 1; i >= 0; i--) {
    Card &c = _card[i];
    if (digits[i] == c.target) continue;
    c.target = digits[i];
    c.riffle = riffle;
    c.wrap = wrap ? wrap[i] : 10;
    if (c.wrap < 2 || c.cur >= c.wrap) c.riffle = false;
    if (!c.flipping) startFlip(i, now + k * timing.staggerMs);
    k++;
  }
}

float FlipUi::angle(const Card &c, uint32_t now, bool &done) const {
  done = false;
  if ((int32_t)(now - c.start) <= 0) return 0;
  float t = (float)(now - c.start) / c.dur;
  if (t >= 1) { done = true; return 180; }
  if (t < c.fallPart) return 180.0f * powf(t / c.fallPart, timing.fallPower);
  float v = (t - c.fallPart) / (1 - c.fallPart);
  return 180.0f - timing.bounceDeg * sinf((float)M_PI * v) * (1 - 0.4f * v);
}

bool FlipUi::busy(uint32_t now) const {
  int n = _six ? 6 : 4;
  for (int i = 0; i < n; i++)
    if (_card[i].flipping) return true;
  if (now - _leftAt < 400 || now - _rightAt < 400) return true;
  return false;
}

// Draw rows r0..r1-1 of a face, brightness shade, and a shadow that fades
// out downwards from screen row shadowY.
void FlipUi::blit(uint16_t *fb, const Size &s, const uint16_t *face, int x, int y, int r0, int r1, float shade,
                  float shadowY, float shadow) const {
  for (int r = r0; r < r1; r++) {
    int sy = y + r;
    if (sy < 0 || sy >= UI_H) continue;
    float k = shade;
    if (shadow > 0 && shadowY >= 0) {
      float d = (sy + 0.5f - shadowY) / 13.0f;
      if (d >= 0 && d < 1) k *= 1 - shadow * (1 - d) * (1 - d);
    }
    int ki = (int)(k * 256);
    const uint16_t *src = face + r * s.w;
    const uint8_t *m = s.mask + r * s.w;
    uint16_t *dst = fb + sy * UI_W + x;
    for (int c = 0; c < s.w; c++) {
      if (x + c < 0 || x + c >= UI_W) continue;
      int a = m[c];
      if (!a) continue;
      uint16_t px = shade565(src[c], ki);
      dst[c] = a == 255 ? px : mix(dst[c], px, a + 1);
    }
  }
}

// One flap at deg degrees: top = the old top half falling (0..90),
// otherwise the new bottom half coming down (90..180).
void FlipUi::drawFlap(uint16_t *fb, const Size &s, const uint16_t *face, bool top, float deg, int x, int y) const {
  float psi = top ? deg : 180 - deg;                 // angle away from lying flat on the card
  float rad = psi * (float)M_PI / 180;
  float cs = cosf(rad), sn = sinf(rad);
  if (cs < 0.004f) return;
  float vp = s.hinge + 0.5f;                         // pivot, in card rows
  float smax = top ? vp : s.h - vp;
  float D = timing.eye * s.hinge;
  float P = y + vp;                                  // pivot on the screen
  float umax = smax * cs * D / (D - smax * sn);
  float cx = x + s.w * 0.5f;
  float bright = top ? 0.58f + 0.42f * cs : 0.62f + 0.38f * cs;
  // a little light catches the flap near the hinge, less at the free edge
  int dir = top ? -1 : 1;
  int rows = (int)ceilf(umax + 0.5f);
  for (int j = 0; j < rows; j++) {
    // screen row centre j+0.5 away from the pivot (pivot sits mid-row)
    int sy = top ? (int)floorf(P - 0.5f) - j : (int)floorf(P + 0.5f) + j;
    if (sy < 0 || sy >= UI_H) continue;
    float u = fabsf(sy + 0.5f - P);
    float cover = clampf(umax - (u - 0.5f), 0, 1);
    if (cover <= 0) continue;
    float sdist = u * D / (cs * D + u * sn);
    if (sdist > smax) sdist = smax;
    float k = D / (D - sdist * sn);
    float v = vp + dir * sdist - 0.5f;               // source row, centre-based
    int v0 = (int)floorf(v);
    float fv = v - v0;
    if (v0 < 0) { v0 = 0; fv = 0; }
    if (v0 >= s.h - 1) { v0 = s.h - 2; fv = 1; }
    float b = bright * (top ? 1.0f - 0.10f * sdist / smax : 0.92f + 0.08f * sdist / smax);
    int bi = (int)(b * 256);
    float half = s.w * 0.5f * k;
    int x0 = (int)floorf(cx - half), x1 = (int)ceilf(cx + half);
    for (int px = x0; px < x1; px++) {
      if (px < 0 || px >= UI_W) continue;
      float sx = s.w * 0.5f + (px + 0.5f - cx) / k - 0.5f;
      int u0 = (int)floorf(sx);
      float fu = sx - u0;
      // bilinear: mask with zero outside, colour clamped
      float m = 0;
      int r, g, bb;
      float cr = 0, cg = 0, cb = 0, wsum = 0;
      for (int dy = 0; dy < 2; dy++)
        for (int dx = 0; dx < 2; dx++) {
          int xx = u0 + dx, yy = v0 + dy;
          float w = (dx ? fu : 1 - fu) * (dy ? fv : 1 - fv);
          if (xx < 0 || xx >= s.w || w <= 0) continue;
          float mm = s.mask[yy * s.w + xx] / 255.0f;
          // the split row has no colour of its own: skip it, keep its weight in the mask
          m += w * mm;
          if (mm <= 0) continue;
          unpack(face[yy * s.w + xx], r, g, bb);
          cr += w * mm * r; cg += w * mm * g; cb += w * mm * bb; wsum += w * mm;
        }
      if (m <= 0.002f || wsum <= 0) continue;
      uint16_t c = (uint16_t)(((int)(cr / wsum + 0.5f) << 11) | ((int)(cg / wsum + 0.5f) << 5) | (int)(cb / wsum + 0.5f));
      c = shade565(c, bi);
      uint16_t *d = fb + sy * UI_W + px;
      *d = mix(*d, c, (int)(m * cover * 256));
    }
  }
}

void FlipUi::drawCard(uint16_t *fb, int i, uint32_t now) {
  const Size &s = _six ? _small : _large;
  const Card &c = _card[i];
  int x = _six ? X6[i] : X4[i], y = CARD_Y;
  bool done;
  float deg = c.flipping ? angle(c, now, done) : 0;
  if (!c.flipping || deg <= 0) {
    blit(fb, s, s.face[c.cur], x, y, 0, s.h, 1);
    return;
  }
  // behind: the new top (in the falling flap's shade), the old bottom
  float topShade = deg < 90 ? 0.78f + 0.22f * (deg / 90) : 1;
  blit(fb, s, s.face[c.to], x, y, 0, s.hinge, topShade);
  float P = y + s.hinge + 0.5f;
  if (deg < 90) {
    // the top flap leans out over the bottom half and darkens it a little
    blit(fb, s, s.face[c.cur], x, y, s.hinge, s.h, 1, P, 0.30f * sinf(deg * (float)M_PI / 180));
  } else {
    float psi = (180 - deg) * (float)M_PI / 180;
    float D = timing.eye * s.hinge, smax = s.h - (s.hinge + 0.5f);
    float edge = P + smax * cosf(psi) * D / (D - smax * sinf(psi));
    float strength = 0.40f * sinf(psi) + 0.12f;
    blit(fb, s, s.face[c.cur], x, y, s.hinge, s.h, 1, edge - 1, strength);
  }
}

// ── Info row ────────────────────────────────────────────────────────────────
int uiTextWidth(const char *s) {
  int pen = 0;
  for (; *s; s++) {
    int ch = (uint8_t)*s;
    if (ch < 32 || ch > 126) ch = '?';
    pen += SMALL_GLYPHS[ch - 32].adv16;
  }
  return (pen + 8) >> 4;
}

void uiText(uint16_t *fb, int x, int y, const char *s, uint16_t color, int clipTop, int clipBottom, uint8_t alpha,
            int accentChars, uint16_t accent, int dimFrom, uint16_t dim) {
  int pen = 0;
  for (int n = 0; s[n]; n++) {
    int ch = (uint8_t)s[n];
    if (ch < 32 || ch > 126) ch = '?';
    const SmallGlyph &g = SMALL_GLYPHS[ch - 32];
    uint16_t col = n < accentChars ? accent : n >= dimFrom ? dim : color;
    int gx = x + ((pen + 8) >> 4) + g.x0;
    for (int r = 0; r < SMALL_H; r++) {
      int sy = y + r;
      if (sy < clipTop || sy >= clipBottom || sy < 0 || sy >= UI_H) continue;
      for (int c = 0; c < g.w; c++) {
        int sx = gx + c;
        if (sx < 0 || sx >= UI_W) continue;
        int a = SMALL_DATA[g.off + r * g.w + c] * alpha / 255;
        if (!a) continue;
        uint16_t *d = fb + sy * UI_W + sx;
        *d = mix(*d, col, a + 1);
      }
    }
    pen += g.adv16;
  }
}

void FlipUi::info(const char *left, const char *right, uint32_t now, uint8_t accentLeft, uint8_t dimRightFrom) {
  if (strcmp(left, _left)) {
    strcpy(_oldLeft, _left); _oldAccent = _accent;
    strncpy(_left, left, sizeof _left - 1);
    _leftAt = now;
  }
  _accent = accentLeft;
  if (strcmp(right, _right)) {
    strcpy(_oldRight, _right); _oldDimFrom = _dimFrom;
    strncpy(_right, right, sizeof _right - 1);
    _rightAt = now;
  }
  _dimFrom = dimRightFrom;
}

static float easeOut(float t) { t = clampf(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }

void FlipUi::drawInfo(uint16_t *fb, uint32_t now) {
  const int top = 60, bottom = UI_H;
  const int lx = _six ? X6[0] : X4[0];
  const int rx = _six ? X6[5] + _small.w : X4[3] + _large.w;
  // left: rolls up when it changes
  float p = easeOut((now - _leftAt) / 360.0f);
  if (p < 1 && _oldLeft[0]) uiText(fb, lx, INFO_Y - (int)(p * 14), _oldLeft, C_TEXT, top, bottom, (uint8_t)(255 * (1 - p)), _oldAccent, C_ACCENT);
  uiText(fb, lx, INFO_Y + (int)((1 - p) * 14), _left, C_TEXT, top, bottom, (uint8_t)(255 * p), _accent, C_ACCENT);
  // right
  float q = easeOut((now - _rightAt) / 360.0f);
  if (q < 1 && _oldRight[0])
    uiText(fb, rx - uiTextWidth(_oldRight), INFO_Y - (int)(q * 14), _oldRight, C_CITY, top, bottom, (uint8_t)(255 * (1 - q)), 0, 0, _oldDimFrom, C_DIM);
  uiText(fb, rx - uiTextWidth(_right), INFO_Y + (int)((1 - q) * 14), _right, C_CITY, top, bottom, (uint8_t)(255 * q), 0, 0, _dimFrom, C_DIM);
  // dots between them
  if (_dotCount > 1) {
    int lw = lx + uiTextWidth(_left), rw = rx - uiTextWidth(_right);
    int span = (_dotCount - 1) * 6;
    if (rw - lw < span + 14) return;                  // no room: no dots
    int cx = (lw + rw) / 2 - span / 2;
    for (int i = 0; i < _dotCount; i++) {
      uint16_t col = i == _dotCur ? C_CITY : C_DOT;
      int x = cx + i * 6, y = 67;
      for (int dy = 0; dy < 2; dy++)
        for (int dx = 0; dx < 2; dx++)
          if (x + dx >= 0 && x + dx < UI_W) fb[(y + dy) * UI_W + x + dx] = col;
    }
  }
}

// ── A frame ─────────────────────────────────────────────────────────────────
bool FlipUi::render(uint16_t *fb, uint32_t now) {
  if (freeze) now = frozenAt;
  int n = _six ? 6 : 4;
  // move the cards on
  for (int i = 0; i < n; i++) {
    Card &c = _card[i];
    if (!c.flipping) continue;
    bool done;
    angle(c, now, done);
    if (done) {
      c.cur = c.to;
      c.flipping = false;
      _landed++;
      if (c.cur != c.target) startFlip(i, c.start + c.dur);
    }
  }
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = C_BG;
  for (int i = 0; i < n; i++) drawCard(fb, i, now);
  const Size &s = _six ? _small : _large;
  for (int i = 0; i < n; i++) {
    Card &c = _card[i];
    if (!c.flipping) continue;
    bool done;
    float deg = angle(c, now, done);
    if (deg <= 0) continue;
    int x = _six ? X6[i] : X4[i];
    if (deg < 90) drawFlap(fb, s, s.face[c.cur], true, deg, x, CARD_Y);
    else drawFlap(fb, s, s.face[c.to], false, deg, x, CARD_Y);
    if (fabsf(deg - 90) < 7) {                        // the flap edge-on: a thin line
      int y = CARD_Y + s.hinge;
      const uint8_t *E = THEMES[_theme].edge;
      uint16_t e = rgb565(E[0], E[1], E[2]);
      for (int px = x + 1; px < x + s.w - 1; px++) fb[y * UI_W + px] = e;
    }
  }
  drawInfo(fb, now);
  return busy(now);
}

// ── The settings menu ───────────────────────────────────────────────────────
struct Font { int h; const SmallGlyph *g; const uint8_t *data; };
static const Font F_SMALL = {SMALL_H, SMALL_GLYPHS, SMALL_DATA};
static const Font F_MED = {MED_H, MED_GLYPHS, MED_DATA};

static int fontWidth(const Font &f, const char *s, int n = -1) {
  int pen = 0;
  for (int i = 0; s[i] && (n < 0 || i < n); i++) {
    int ch = (uint8_t)s[i];
    if (ch < 32 || ch > 126) ch = '?';
    pen += f.g[ch - 32].adv16;
  }
  return (pen + 8) >> 4;
}
int uiMedWidth(const char *s) { return fontWidth(F_MED, s); }

// Text in font f; characters hlStart..hlStart+hlLen-1 in hlColor
static void fontText(uint16_t *fb, const Font &f, int x, int y, const char *s, uint16_t color, uint8_t alpha,
                     int hlStart = -1, int hlLen = 0, uint16_t hlColor = 0) {
  int pen = 0;
  for (int n = 0; s[n]; n++) {
    int ch = (uint8_t)s[n];
    if (ch < 32 || ch > 126) ch = '?';
    const SmallGlyph &g = f.g[ch - 32];
    uint16_t col = (n >= hlStart && n < hlStart + hlLen) ? hlColor : color;
    int gx = x + ((pen + 8) >> 4) + g.x0;
    for (int r = 0; r < f.h; r++) {
      int sy = y + r;
      if (sy < 0 || sy >= UI_H) continue;
      for (int c = 0; c < g.w; c++) {
        int sx = gx + c;
        if (sx < 0 || sx >= UI_W) continue;
        int a = f.data[g.off + r * g.w + c] * alpha / 255;
        if (a) fb[sy * UI_W + sx] = mix(fb[sy * UI_W + sx], col, a + 1);
      }
    }
    pen += g.adv16;
  }
}

static void roundRect(uint16_t *fb, int x0, int y0, int x1, int y1, int r, uint16_t col) {
  for (int y = y0; y < y1; y++) {
    if (y < 0 || y >= UI_H) continue;
    for (int x = x0; x < x1; x++) {
      if (x < 0 || x >= UI_W) continue;
      int dx = x < x0 + r ? x0 + r - x : x >= x1 - r ? x - (x1 - r - 1) : 0;
      int dy = y < y0 + r ? y0 + r - y : y >= y1 - r ? y - (y1 - r - 1) : 0;
      float d = sqrtf((float)(dx * dx + dy * dy)) - r + 0.5f;
      if (dx && dy && d >= 1) continue;
      int a = (dx && dy && d > 0) ? (int)((1 - d) * 256) : 256;
      fb[y * UI_W + x] = mix(fb[y * UI_W + x], col, a);
    }
  }
}

void uiMenu(uint16_t *fb, const MenuView &v) {
  static const uint16_t BAR = rgb565(30, 34, 40), WHITE = rgb565(240, 240, 236), DARK = rgb565(10, 12, 14);
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = C_BG;
  const int CY = 46, PITCH = 22, L = 12, R = UI_W - 12;
  roundRect(fb, 4, CY - 12, UI_W - 4, CY + 12, 5, BAR);
  for (int i = 0; i < v.count; i++) {
    float d = i - v.pos;
    if (d < -2 || d > 2) continue;
    const MenuRow &row = v.rows[i];
    bool cur = i == v.sel && fabsf(d) < 0.5f;
    const Font &f = cur ? F_MED : F_SMALL;
    int y = (int)lroundf(CY + d * PITCH) - f.h / 2 - (cur ? 1 : 0);
    if (y < 15 && !cur) continue;                             // keep clear of the top line
    float fade = 1 - fminf(1, fabsf(d)) * 0.55f;
    if (v.editing && !cur) fade *= 0.4f;
    uint8_t a = (uint8_t)(255 * fade);
    fontText(fb, f, L, y, row.label, cur ? WHITE : C_TEXT, a);
    int vx = R - fontWidth(f, row.value) - (row.more ? fontWidth(f, " >") : 0);
    if (cur && row.editStart >= 0) {
      int bx = vx + fontWidth(f, row.value, row.editStart) - 2;
      int bw = fontWidth(f, row.value + row.editStart, row.editLen) + 4;
      roundRect(fb, bx, CY - 10, bx + bw, CY + 10, 4, C_ACCENT);
    }
    fontText(fb, f, vx, y, row.value, cur ? C_ACCENT : C_DIM, a, cur ? row.editStart : -1, row.editLen, DARK);
    if (row.more) fontText(fb, f, R - fontWidth(f, " >"), y, " >", C_DIM, a);
  }
  // top line: where we are, or how to change the value
  if (v.editing && v.hint) fontText(fb, F_SMALL, L, 2, v.hint, C_ACCENT, 255);
  else {
    fontText(fb, F_SMALL, L, 2, v.title, C_ACCENT, 255);
    char n[12];
    snprintf(n, sizeof n, "%d / %d", v.sel + 1, v.count);
    fontText(fb, F_SMALL, R - fontWidth(F_SMALL, n), 2, n, C_DIM, 255);
  }
}

// ── Starting up ─────────────────────────────────────────────────────────────
void uiStart(uint16_t *fb, const StartView &v) {
  static const uint16_t WHITE = rgb565(240, 240, 236), GREY = rgb565(70, 74, 80), WARN = rgb565(236, 150, 60),
                        TRACK = rgb565(34, 38, 44);
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = C_BG;
  // the steps along the top: a dot each, joined by a line
  static const char *const NAMES3[3] = {"WI-FI", "TIME", "CLOCK"};
  const char *const *NAMES = v.names ? v.names : NAMES3;
  const int xs[3] = {12, 104, 190}, y = 9;
  for (int i = 0; i < v.steps && i < 3; i++) {
    bool done = i < v.step, curStep = i == v.step;
    uint16_t col = done ? C_ACCENT : curStep ? (v.failed ? WARN : WHITE) : GREY;
    // the dot: filled when done, a pulsing ring while it is the current step
    float r = 4;
    if (curStep && !v.failed) r = 3.5f + 1.2f * (0.5f + 0.5f * sinf(v.now * 0.008f));
    for (int dy = -6; dy <= 6; dy++)
      for (int dx = -6; dx <= 6; dx++) {
        float d = sqrtf((float)(dx * dx + dy * dy));
        float a = clampf(r + 0.5f - d, 0, 1);
        if (curStep && !v.failed) a *= clampf(d - (r - 2.2f) + 0.5f, 0, 1);    // ring
        int px = xs[i] + 4 + dx, py = y + 6 + dy;
        if (a > 0 && px >= 0 && px < UI_W && py >= 0 && py < UI_H) fb[py * UI_W + px] = mix(fb[py * UI_W + px], col, (int)(a * 256));
      }
    fontText(fb, F_SMALL, xs[i] + 13, y, NAMES[i], col, 255);
    if (i < v.steps - 1) {
      int x0 = xs[i] + 15 + fontWidth(F_SMALL, NAMES[i]), x1 = xs[i + 1] - 4;
      for (int x = x0; x < x1; x++) fb[(y + 6) * UI_W + x] = done ? C_ACCENT : GREY;
    }
  }
  // the message
  fontText(fb, F_MED, 12, 26, v.main ? v.main : "", v.failed ? WARN : WHITE, 255);
  int w = v.detail ? fontWidth(F_SMALL, v.detail) : 0;
  // a short detail sits right of the message while the bar runs; otherwise on its own line
  if (v.detail && v.progress >= 0) fontText(fb, F_SMALL, UI_W - 12 - w, 30, v.detail, C_DIM, 255);
  else if (v.detail) fontText(fb, F_SMALL, 12, 45, v.detail, C_TEXT, 255);
  // progress
  if (v.progress >= 0) {
    for (int x = 12; x < UI_W - 12; x++) fb[48 * UI_W + x] = TRACK, fb[49 * UI_W + x] = TRACK;
    int x1 = 12 + (int)((UI_W - 24) * clampf(v.progress, 0, 1));
    for (int x = 12; x < x1; x++) fb[48 * UI_W + x] = C_ACCENT, fb[49 * UI_W + x] = C_ACCENT;
  }
  // the wheel
  // the wheel: key names (all capitals) in teal, what they do in white
  if (v.keys) {
    int x = 12;
    const char *p = v.keys;
    char word[24];
    while (*p) {
      int n = 0;
      while (p[n] && p[n] != ' ' && n < 23) n++;
      memcpy(word, p, n); word[n] = 0;
      bool key = !strcmp(word, "PRESS") || !strcmp(word, "HOLD") || !strcmp(word, "UP") || !strcmp(word, "DOWN");
      fontText(fb, F_SMALL, x, 60, word, key ? C_ACCENT : (v.failed ? WHITE : C_TEXT), 255);
      x += fontWidth(F_SMALL, word);
      p += n;
      int sp = 0;
      while (*p == ' ') { sp++; p++; }
      x += sp == 0 ? 0 : sp == 1 ? 4 : 13;              // "KEY action", then a wider gap
    }
  }
}
