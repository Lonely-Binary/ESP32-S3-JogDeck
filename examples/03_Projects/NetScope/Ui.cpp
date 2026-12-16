// NetScope screens: direction B "SONAR". Every screen is drawn from a UiView;
// positions, sizes and colours follow the design's spec (spec/spec.json).
#include "Ui.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "Assets.h"

// ── Pixels ──────────────────────────────────────────────────────────────────
static uint16_t *FB;
static inline int jsRound(float x) { return (int)floorf(x + 0.5f); }
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

// Blend a colour over one pixel; a = 0..255
static inline void blend(int x, int y, uint32_t c, int a) {
  if (a <= 0 || x < 0 || y < 0 || x >= UI_W || y >= UI_H) return;
  uint16_t &p = FB[y * UI_W + x];
  if (a >= 255) { p = ui565(c); return; }
  int r0 = (p >> 11) & 31, g0 = (p >> 5) & 63, b0 = p & 31;
  r0 = r0 << 3 | r0 >> 2; g0 = g0 << 2 | g0 >> 4; b0 = b0 << 3 | b0 >> 2;
  int r1 = (c >> 16) & 255, g1 = (c >> 8) & 255, b1 = c & 255;
  int r = r0 + ((r1 - r0) * a + 127) / 255, g = g0 + ((g1 - g0) * a + 127) / 255, b = b0 + ((b1 - b0) * a + 127) / 255;
  p = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static void R(int x, int y, int w, int h, uint32_t c, float alpha = 1) {
  int a = jsRound(alpha * 255);
  for (int yy = y; yy < y + h; yy++)
    for (int xx = x; xx < x + w; xx++) blend(xx, yy, c, a);
}
// strokeRect, lines of lw on the inside
static void SR(int x, int y, int w, int h, uint32_t c, int lw = 1, float alpha = 1) {
  R(x, y, w, lw, c, alpha);
  R(x, y + h - lw, w, lw, c, alpha);
  R(x, y + lw, lw, h - 2 * lw, c, alpha);
  R(x + w - lw, y + lw, lw, h - 2 * lw, c, alpha);
}

// ── Anti-aliased shapes: coverage is collected, then painted once ───────────
static uint8_t cov[UI_W * UI_H];
static int bx0 = UI_W, by0 = UI_H, bx1 = -1, by1 = -1;
static inline void mark(int x, int y, float c) {
  if (c <= 0 || x < 0 || y < 0 || x >= UI_W || y >= UI_H) return;
  int v = jsRound(clampf(c, 0, 1) * 255);
  uint8_t &q = cov[y * UI_W + x];
  if (v > q) q = (uint8_t)v;
  if (x < bx0) bx0 = x;
  if (x > bx1) bx1 = x;
  if (y < by0) by0 = y;
  if (y > by1) by1 = y;
}
static void paint(uint32_t c, float alpha = 1) {
  for (int y = by0; y <= by1; y++)
    for (int x = bx0; x <= bx1; x++) {
      uint8_t &q = cov[y * UI_W + x];
      if (q) { blend(x, y, c, jsRound(q * alpha)); q = 0; }
    }
  bx0 = UI_W; by0 = UI_H; bx1 = by1 = -1;
}
// a straight piece of line (butt ends)
static void seg(float x0, float y0, float x1, float y1, float w) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 0.01f) return;
  float ux = dx / len, uy = dy / len, hw = w / 2;
  int X0 = (int)floorf(fminf(x0, x1) - hw - 1), X1 = (int)ceilf(fmaxf(x0, x1) + hw + 1);
  int Y0 = (int)floorf(fminf(y0, y1) - hw - 1), Y1 = (int)ceilf(fmaxf(y0, y1) + hw + 1);
  for (int y = clampi(Y0, 0, UI_H - 1); y <= clampi(Y1, 0, UI_H - 1); y++)
    for (int x = clampi(X0, 0, UI_W - 1); x <= clampi(X1, 0, UI_W - 1); x++) {
      float px = x + 0.5f - x0, py = y + 0.5f - y0;
      float along = px * ux + py * uy, perp = fabsf(-px * uy + py * ux);
      float c = clampf(hw + 0.5f - perp, 0, 1) * clampf(along + 0.5f, 0, 1) * clampf(len - along + 0.5f, 0, 1);
      mark(x, y, c);
    }
}
static void LN(const float *pts, int n, uint32_t c, float w = 1, float alpha = 1) {
  for (int i = 0; i + 3 < n * 2; i += 2) seg(pts[i], pts[i + 1], pts[i + 2], pts[i + 3], w);
  paint(c, alpha);
}
static void line(float x0, float y0, float x1, float y1, uint32_t c, float w = 1, float alpha = 1) {
  seg(x0, y0, x1, y1, w);
  paint(c, alpha);
}
// a circle or an arc (degrees, clockwise on screen like the canvas)
static void ring(float cx, float cy, float r, float w, bool part = false, float a0 = 0, float a1 = 360) {
  float hw = w / 2;
  int X0 = (int)floorf(cx - r - hw - 1), X1 = (int)ceilf(cx + r + hw + 1);
  int Y0 = (int)floorf(cy - r - hw - 1), Y1 = (int)ceilf(cy + r + hw + 1);
  float span = a1 - a0;
  for (int y = clampi(Y0, 0, UI_H - 1); y <= clampi(Y1, 0, UI_H - 1); y++)
    for (int x = clampi(X0, 0, UI_W - 1); x <= clampi(X1, 0, UI_W - 1); x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
      float c = clampf(hw + 0.5f - fabsf(d - r), 0, 1);
      if (c <= 0) continue;
      if (part) {
        float a = atan2f(dy, dx) * 57.29578f - a0;
        a = fmodf(fmodf(a, 360) + 360, 360);
        if (a > span) continue;
      }
      mark(x, y, c);
    }
}
static void CIRC(float cx, float cy, float r, uint32_t c, float w = 1, float alpha = 1) {
  if (alpha <= 0.001f || r <= 0) return;
  ring(cx, cy, r, w);
  paint(c, alpha);
}
static void ARC(float cx, float cy, float r, float a0, float a1, uint32_t c, float w = 1, float alpha = 1) {
  if (a1 <= a0) return;
  ring(cx, cy, r, w, true, a0, a1);
  paint(c, alpha);
}
// filled shapes, 4 x 4 samples a pixel
static inline float cross(float ax, float ay, float bx, float by, float px, float py) {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}
static void fillTri(float ax, float ay, float bx, float by, float cx, float cy, uint32_t c, float alpha) {
  int X0 = (int)floorf(fminf(ax, fminf(bx, cx))), X1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
  int Y0 = (int)floorf(fminf(ay, fminf(by, cy))), Y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
  float s = cross(ax, ay, bx, by, cx, cy) < 0 ? -1 : 1;
  for (int y = clampi(Y0, 0, UI_H - 1); y <= clampi(Y1, 0, UI_H - 1); y++)
    for (int x = clampi(X0, 0, UI_W - 1); x <= clampi(X1, 0, UI_W - 1); x++) {
      int in = 0;
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
          float px = x + (i + 0.5f) / 4, py = y + (j + 0.5f) / 4;
          if (s * cross(ax, ay, bx, by, px, py) >= 0 && s * cross(bx, by, cx, cy, px, py) >= 0 &&
              s * cross(cx, cy, ax, ay, px, py) >= 0)
            in++;
        }
      mark(x, y, in / 16.0f);
    }
  paint(c, alpha);
}
static void fillPie(float cx, float cy, float r, float a0, float a1, uint32_t c, float alpha) {
  float span = a1 - a0;
  for (int y = clampi((int)(cy - r - 1), 0, UI_H - 1); y <= clampi((int)(cy + r + 1), 0, UI_H - 1); y++)
    for (int x = clampi((int)(cx - r - 1), 0, UI_W - 1); x <= clampi((int)(cx + r + 1), 0, UI_W - 1); x++) {
      int in = 0;
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
          float dx = x + (i + 0.5f) / 4 - cx, dy = y + (j + 0.5f) / 4 - cy;
          if (dx * dx + dy * dy > r * r) continue;
          float a = fmodf(fmodf(atan2f(dy, dx) * 57.29578f - a0, 360) + 360, 360);
          if (a <= span) in++;
        }
      mark(x, y, in / 16.0f);
    }
  paint(c, alpha);
}

// ── Text ────────────────────────────────────────────────────────────────────
static const NFont *FONTS[] = {&M12, &M13, &B12, &B13, &B14, &B24, &B26, &B32, &B34, &B40};

static int next(const char *&s) {        // one UTF-8 character
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    int v = ((c & 0x0F) << 12) | (((uint8_t)s[0] & 0x3F) << 6) | ((uint8_t)s[1] & 0x3F);
    s += 2;
    return v;
  }
  return '?';
}
static int chars(const char *s) {
  int n = 0;
  while (*s) { next(s); n++; }
  return n;
}
int uiTextWidth(uint8_t font, const char *s) { return jsRound(chars(s) * FONTS[font]->adv16 / 16.0f); }

static const NGlyph *glyph(const NFont &f, int code) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  return &f.glyphs['?' - 32];
}
enum { LEFT, RIGHT, CENTER };
// y: the top of the capitals (as in the design). Returns the width.
static int T(const char *s, int x, int y, uint8_t font, uint32_t c, int align = LEFT, float alpha = 1) {
  const NFont &f = *FONTS[font];
  int w = uiTextWidth(font, s);
  int lx = align == RIGHT ? x - w : align == CENTER ? jsRound(x - w / 2.0f) : x;
  int base = y + f.cap;
  int a0 = jsRound(alpha * 255);
  for (int i = 0; *s; i++) {
    int code = next(s);
    int px = (lx * 16 + i * f.adv16 + 8) >> 4;
    const NGlyph *g = glyph(f, code);
    const uint8_t *b = f.bits + g->at;
    for (int yy = 0; yy < g->h; yy++)
      for (int xx = 0; xx < g->w; xx++) {
        uint8_t a = b[yy * g->w + xx];
        if (a) blend(px + g->x + xx, base + g->y + yy, c, a * a0 / 255);
      }
  }
  return w;
}
void uiFit(char *s, size_t n, uint8_t font, int maxW) {
  if (uiTextWidth(font, s) <= maxW) return;
  int len = (int)strlen(s);
  char tmp[96];
  while (len > 1) {
    len--;
    while (len > 0 && ((uint8_t)s[len] & 0xC0) == 0x80) len--;   // whole characters
    snprintf(tmp, sizeof tmp, "%.*s\xE2\x80\xA6", len, s);
    if (uiTextWidth(font, tmp) <= maxW) break;
  }
  snprintf(s, n, "%s", tmp);
}
// a copy cut to fit
static const char *fit(const char *s, uint8_t font, int maxW) {
  static char buf[4][96];
  static int k = 0;
  char *b = buf[k++ & 3];
  snprintf(b, 96, "%s", s);
  uiFit(b, 96, font, maxW);
  return b;
}

// ── Icons ───────────────────────────────────────────────────────────────────
static const NIcon *ICON28[] = {&A_IC_WIFISCAN, &A_IC_CHANNELS, &A_IC_HUNT, &A_IC_WHOSON, &A_IC_NEWDEV, &A_IC_HEALTH, &A_IC_OUTAGE,
                                &A_IC_PORTS, &A_IC_BLE, &A_IC_TRACKER, &A_IC_FINDIT, &A_IC_GUEST, &A_IC_WIFIOFF, &A_IC_PHONE,
                                &A_IC_SOUND, &A_IC_APPS, &A_IC_CHECK, &A_IC_SHIELD, &A_IC_TAG};
static const NIcon *ICON10[] = {&A_BT_HEAD, &A_BT_WATCH, &A_BT_PHONE, &A_BT_TAG, &A_BT_BEACON, &A_BT_UNKNOWN};
static void icon(const NIcon &ic, int x, int y, uint32_t c) {
  for (int yy = 0; yy < ic.h; yy++)
    for (int xx = 0; xx < ic.w; xx++) blend(x + xx, y + yy, c, ic.bits[yy * ic.w + xx]);
}
static void ICON(uint8_t id, int x, int y, uint32_t c) {
  if (id < sizeof ICON28 / sizeof ICON28[0]) icon(*ICON28[id], x, y, c);
}
static void GLYPH(uint8_t id, int x, int y, uint32_t c) {
  if (id < 6) icon(*ICON10[id], x, y, c);
}

// ── Shared furniture ────────────────────────────────────────────────────────
static void bg() {
  uint16_t c = ui565(C_BG);
  for (int i = 0; i < UI_W * UI_H; i++) FB[i] = c;
}
static int label(const char *s, int x, int y, uint32_t c = C_DIM) { return T(s, x, y, F_M12, c); }
static void scrollbar(int idx, int n, int y0, int h) {
  R(278, y0, 2, h, C_GRID);
  if (n <= 1) return;
  int th = jsRound(fmaxf(6, (float)jsRound((float)h / (n < 12 ? n : 12))));
  int ty = y0 + jsRound((float)(h - th) * idx / (n - 1));
  R(278, ty, 2, th, C_AMB);
}
static int tag(const char *s, int x, int y, uint32_t c, bool filled) {
  int w = uiTextWidth(F_B12, s) + 6;
  if (filled) { R(x, y, w, 13, c); T(s, x + 3, y + 2, F_B12, C_BG); }
  else { SR(x, y, w, 13, c); T(s, x + 3, y + 2, F_B12, c); }
  return w;
}
static void bars(int x, int y, int dbm, int s = 1) {
  int lvl = dbm > -55 ? 4 : dbm > -65 ? 3 : dbm > -75 ? 2 : 1;
  for (int i = 0; i < 4; i++) {
    int h = (i + 1) * 2 * s;
    R(x + i * 2 * s, y + 8 * s - h, s, h, i < lvl ? C_AMB : C_GRID);
  }
}
static void beepIcon(int x, int y, bool on, uint32_t c = C_AMB) {
  R(x, y + 3, 3, 4, c);
  float p[] = {(float)x + 3, (float)y + 3, (float)x + 6, (float)y, (float)x + 6, (float)y + 10, (float)x + 3, (float)y + 7};
  LN(p, 4, c, 1);
  ARC(x + 6, y + 5, 3.5f, -50, 50, c, 1, on ? 1 : 0.25f);
  ARC(x + 6, y + 5, 6.5f, -50, 50, c, 1, on ? 0.8f : 0.15f);
}

// ── Sonar menu (tool menu + long-press menu) ────────────────────────────────
const float UI_MENU_A[12] = {-53, -45, -37, -23, -15, -7, 1, 9, 23, 31, 39, 53};
const uint8_t UI_MENU_G[12] = {0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 3};
const float UI_SET_A[3] = {-22, 0, 22};
const uint8_t UI_SET_G[3] = {0, 0, 0};
static const float AX = 290, AY = 38, AR = 34;
static void arcPt(float deg, float r, float &x, float &y) {
  float t = deg * 0.01745329f;
  x = AX - r * cosf(t);
  y = AY + r * sinf(t);
}
static void scrMenu(const UiView &v, uint32_t t) {
  CIRC(AX, AY, 20, C_GRID);
  CIRC(AX, AY, AR, C_GRID);
  CIRC(AX, AY, 48, C_FAINT);
  for (int i = 0; i < v.dots; i++) {
    if (i == v.sel) continue;
    float x, y;
    arcPt(v.angles[i], AR, x, y);
    R(jsRound(x) - 1, jsRound(y) - 1, 2, 2, v.groups[i] == v.groups[v.sel] ? C_DIM : C_DEEP);
  }
  float ex, ey, tx, ty, lx, ly, sx, sy;
  arcPt(v.sweep, 60, ex, ey);
  arcPt(v.sweep - 16, 60, tx, ty);
  fillTri(AX, AY, ex, ey, tx, ty, C_AMB, 0.13f);
  arcPt(v.sweep, 46, lx, ly);
  line(AX, AY, lx, ly, C_AMB);
  arcPt(v.angles[v.sel], AR, sx, sy);
  int dx = jsRound(sx), dy = jsRound(sy);
  R(dx - 3, dy - 3, 6, 6, C_AMB);
  SR(dx - 5, dy - 5, 10, 10, C_AMB, 1, 0.5f);
  float ph = (t % 1400) / 1400.0f;
  CIRC(dx, dy, 4 + ph * 9, C_AMB, 1, (1 - ph) * 0.6f);
  label(v.header, 4, 4);
  ICON(v.icon, 4, 25, C_AMB);
  if (uiTextWidth(F_B26, v.title) <= 206) {
    T(v.title, 40, 22, F_B26, C_AMB);
    T(v.line2, 40, 54, F_M12, C_DIM);
  } else {                                   // two lines (NEW DEVICE ALERT)
    char a[40];
    snprintf(a, sizeof a, "%s", v.title);
    char *sp = strrchr(a, ' ');
    const char *b = "";
    if (sp) { *sp = 0; b = sp + 1; }
    T(a, 40, 20, F_B24, C_AMB);
    T(b, 40, 46, F_B24, C_AMB);
  }
}

// ── Split list: big card left, mini list right ─────────────────────────────
typedef void (*RowFn)(const UiView &v, const UiRow &r, int y, bool sel);
static void miniList(const UiView &v, int x0, RowFn fn) {
  const int pitch = 17, vis = 4;
  int start = clampi(v.sel - 1, 0, v.rowCount - vis > 0 ? v.rowCount - vis : 0);
  for (int k = 0; k < vis && start + k < v.rowCount; k++) {
    int i = start + k, y = 4 + k * pitch;
    if (i == v.sel) SR(x0 - 3, y - 1, 278 - (x0 - 3) - 3, 15, C_AMB);
    fn(v, v.rows[i], y, i == v.sel);
  }
  scrollbar(v.sel, v.rowCount, 4, 68);
}

// ── WIFI SCAN ───────────────────────────────────────────────────────────────
static void netRow(const UiView &v, const UiRow &n, int y, bool sel) {
  if (n.sortRow) {
    T(n.name, 160, y + 2, sel ? F_B12 : F_M12, sel ? C_AMB : C_DIM);
    return;
  }
  bars(160, y + 1, n.dbm);
  T(fit(n.name, F_M12, 76), 171, y + 2, sel ? F_B12 : F_M12, sel ? C_AMB : C_MID);
  if (n.bad) R(252, y + 4, 4, 4, C_RED);
  T(n.right, 275, y + 2, F_M12, sel ? C_AMB : C_DEEP, RIGHT);
}
static void scrWifi(const UiView &v, uint32_t t) {
  R(154, 4, 1, 68, C_GRID);
  if (v.scanning) {
    label(v.header, 4, 4);
    T(v.title, 4, 17, F_B24, C_AMB);
    T(v.line2, 4, 44, F_B12, C_AMB);
    for (int i = 0; i < 18; i++) R(4 + i * 8, 62, 6, 4, i < jsRound(v.progress * 18) ? C_AMB : C_GRID);
    for (int k = 0; k < v.rowCount && k < 4; k++) netRow(v, v.rows[k], 4 + k * 17, false);
    int sx = 158 + jsRound(((t % 800) / 800.0f) * 118);
    R(sx, 4, 1, 68, C_AMB);
    R(sx - 6, 4, 6, 68, C_AMB, 0.12f);
    scrollbar(0, 1, 4, 68);
    return;
  }
  label(v.header, 4, 4);
  if (v.rowCount && v.rows[v.sel].sortRow) {
    T("SORT", 4, 17, F_B24, C_AMB);
    T(v.line2, 4, 44, F_B12, C_AMB);
    T(v.line3, 4, 60, F_M12, C_DIM);
  } else if (v.rowCount) {
    T(fit(v.title, F_B24, 146), 4, 17, F_B24, C_AMB);
    int x = 4;
    bars(x, 43, v.dbm);
    x += 11;
    char b[16];
    snprintf(b, sizeof b, "%ddBm", v.dbm);
    x += T(b, x, 44, F_B12, C_AMB) + 6;
    snprintf(b, sizeof b, "CH %d", v.channel);
    x += T(b, x, 44, F_M12, C_MID) + 6;
    tag(v.enc, x, 42, v.encBad ? C_RED : C_MID, false);
    if (v.encBad) T(v.badNote, 4, 60, F_M12, C_RED);
    else T(v.line3, 4, 60, F_M12, C_DEEP);
  } else {
    T(v.title, 4, 17, F_B24, C_AMB);
    T(v.line3, 4, 60, F_M12, C_DIM);
  }
  miniList(v, 160, netRow);
}
static void scrNetDetail(const UiView &v, uint32_t t) {
  T(fit(v.title, F_B24, 190), 4, 4, F_B24, C_AMB);
  char b[16];
  snprintf(b, sizeof b, "%d", v.dbm);
  if (v.dbm > -127) T(b, 248, 4, F_B24, C_AMB, RIGHT);
  else T("--", 248, 4, F_B24, C_DEEP, RIGHT);
  T("dBm", 280, 15, F_M12, C_DIM, RIGHT);
  T(v.mac, 4, 28, F_M12, C_MID);
  int ew = uiTextWidth(F_B12, v.enc) + 6;
  tag(v.enc, 280 - ew, 26, v.encBad ? C_RED : C_MID, false);
  snprintf(b, sizeof b, "CH %d", v.channel);
  T(b, 280 - ew - 6, 28, F_M12, C_MID, RIGHT);
  const int x0 = 4, y0 = 44, w = 276, h = 28;
  R(x0, y0, w, h, C_FAINT);
  for (int i = 1; i < 4; i++) R(x0, y0 + i * 7, w, 1, C_BG);
  float pts[139 * 2];
  int n = 0;
  for (int i = 0; i < 139; i++) {
    if (v.curve[i] == -128) {                  // a gap: draw what came before
      if (n > 1) LN(pts, n, C_AMB);
      n = 0;
      continue;
    }
    pts[n * 2] = x0 + i * 2;
    pts[n * 2 + 1] = y0 + h - 2 - clampf((v.curve[i] + 95) / 65.0f, 0, 1) * (h - 4);
    n++;
  }
  if (n > 1) LN(pts, n, C_AMB);
}

// ── CHANNELS ────────────────────────────────────────────────────────────────
static void scrChannels(const UiView &v, uint32_t t) {
  const int x0 = 72;
  for (int c = 1; c <= 13; c++) R(x0 + (c - 1) * 16 + 3, 56, 10, 1, C_GRID);
  T("BEST", 4, 4, F_M12, C_DIM);
  T("CHANNEL", 4, 18, F_M12, C_DIM);
  char b[8];
  if (v.best) { snprintf(b, sizeof b, "%d", v.best); T(b, 4, 34, F_B40, C_AMB); }
  else T("--", 4, 34, F_B40, C_DEEP);
  for (int c = 1; c <= 13; c++) {
    int x = x0 + (c - 1) * 16;
    int shown = jsRound(v.chanN[c] * v.progress);
    for (int k = 0; k < shown && k < 8; k++) {
      int d = v.chan[c][k];
      R(x + 3, 52 - k * 4, 10, 3, d > -60 ? C_AMB : d > -75 ? C_MID : C_DEEP);
    }
    snprintf(b, sizeof b, "%d", c);
    if (c == v.best) {
      SR(x, 4, 16, 68, C_AMB);
      R(x + 1, 59, 14, 13, C_AMB);
      T(b, x + 8, 61, F_B12, C_BG, CENTER);
    } else {
      T(b, x + 8, 61, F_M12, C_DIM, CENTER);
    }
    if (v.chanN[c] && c != v.best) {
      int n = v.chanN[c] < 8 ? v.chanN[c] : 8;
      snprintf(b, sizeof b, "%d", v.chanN[c]);
      T(b, x + 8, 49 - n * 4 - 4, F_M12, C_MID, CENTER);
    }
  }
}

// ── SIGNAL HUNT ─────────────────────────────────────────────────────────────
static void scrHunt(const UiView &v, uint32_t t) {
  const float cx = 192, cy = 98, r = 82, a0 = -155, a1 = -25;
  ARC(cx, cy, r, a0, a1, C_GRID, 2);
  for (int i = 0; i <= 26; i++) {
    float a = (a0 + (a1 - a0) * i / 26) * 0.01745329f, r2 = i % 5 == 0 ? r - 9 : r - 5;
    line(cx + (r - 3) * cosf(a), cy + (r - 3) * sinf(a), cx + r2 * cosf(a), cy + r2 * sinf(a), i % 5 ? C_GRID : C_DEEP);
  }
  bool have = v.dbm > -127;
  float f = have ? clampf((v.dbm + 90) / 60.0f, 0, 1) : 0, fp = clampf((v.peak + 90) / 60.0f, 0, 1);
  float av = a0 + (a1 - a0) * f;
  if (have) ARC(cx, cy, r, a0, av, C_AMB, 2);
  if (v.peak > -127) {
    float ap = (a0 + (a1 - a0) * fp) * 0.01745329f;
    R(jsRound(cx + (r + 4) * cosf(ap)) - 1, jsRound(cy + (r + 4) * sinf(ap)) - 1, 3, 3, C_HOT);
  }
  float ar = av * 0.01745329f;
  if (have) line(cx + 40 * cosf(ar), cy + 40 * sinf(ar), cx + (r + 2) * cosf(ar), cy + (r + 2) * sinf(ar), C_HOT, 2);
  label(v.header, 4, 4);
  char b[24];
  if (have) { snprintf(b, sizeof b, "%d", v.dbm); T(b, 4, 16, F_B40, C_AMB); }
  else T("--", 4, 16, F_B40, C_DEEP);
  T(v.line2, 4, 50, F_M12, C_DIM);
  beepIcon(4, 62, v.beepOn);
  T(v.line3, 22, 63, F_M12, C_MID);
}

// ── Radar (WHO'S ON, tracker) ───────────────────────────────────────────────
static void radar(int cx, int cy, int r, float sweep, const UiBlip *bl, int n) {
  CIRC(cx, cy, r, C_GRID);
  CIRC(cx, cy, jsRound(r * 2 / 3.0f), C_GRID);
  CIRC(cx, cy, jsRound(r / 3.0f), C_GRID);
  R(cx - r, cy, r * 2, 1, C_FAINT);
  R(cx, cy - r, 1, r * 2, C_FAINT);
  fillPie(cx, cy, r, sweep - 40, sweep, C_AMB, 0.14f);
  float a = sweep * 0.01745329f;
  line(cx, cy, cx + r * cosf(a), cy + r * sinf(a), C_AMB);
  for (int i = 0; i < n; i++) {
    float age = fmodf(fmodf(sweep - bl[i].a, 360) + 360, 360);
    float al = fmaxf(0.25f, 1 - age / 300);
    float ba = bl[i].a * 0.01745329f;
    int s = bl[i].big ? 3 : 2;
    R(cx + jsRound(bl[i].r * cosf(ba)) - 1, cy + jsRound(bl[i].r * sinf(ba)) - 1, s, s, bl[i].col, al);
  }
}
typedef void (*BigFn)(const UiView &v, const UiRow &r, int y, int dx);
static void bigList(const UiView &v, int x0, int x1, BigFn small, BigFn big, int dx = 0) {
  int start = clampi(v.sel - 1, 0, v.rowCount - 3 > 0 ? v.rowCount - 3 : 0);
  int y = 5;
  for (int i = start; i < start + 3 && i < v.rowCount; i++) {
    if (i == v.sel) { SR(x0 + dx, y, x1 - x0, 28, C_AMB); big(v, v.rows[i], y, dx); y += 30; }
    else { small(v, v.rows[i], y, dx); y += 18; }
  }
  scrollbar(v.sel, v.rowCount, 4, 68);
}
static void devSmall(const UiView &v, const UiRow &d, int y, int dx) {
  T(fit(d.name, F_M12, 104), 134 + dx, y + 3, F_M12, C_MID);
  if (d.isNew) R(244 + dx, y + 5, 4, 4, C_HOT);
  T(d.right, 274 + dx, y + 3, F_M12, C_DEEP, RIGHT);
}
static void devBig(const UiView &v, const UiRow &d, int y, int dx) {
  T(fit(d.name, F_B13, 104), 134 + dx, y + 5, F_B13, C_AMB);
  T(fit(d.sub, F_M12, 138), 134 + dx, y + 17, F_M12, C_DIM);
  if (d.isNew) tag("NEW", 272 - (uiTextWidth(F_B12, "NEW") + 6) + dx, y + 4, C_HOT, true);
}
static void scrWhoson(const UiView &v, uint32_t t) {
  radar(38, 38, 33, v.sweep, v.blips, v.blipCount);
  char b[16];
  snprintf(b, sizeof b, "%d", v.count);
  T(b, 78, 12, F_B34, C_AMB);
  T("DEVICES", 79, 46, F_M12, C_DIM);
  if (v.newCount) { snprintf(b, sizeof b, "%d NEW", v.newCount); T(b, 79, 60, F_B12, C_HOT); }
  if (!v.rowCount) {
    T(v.line3[0] ? v.line3 : "listening\xE2\x80\xA6", 134, 32, F_M12, C_DIM);
    scrollbar(0, 1, 4, 68);
    return;
  }
  bigList(v, 130, 276, devSmall, devBig, v.slide);
}
static void scrDevDetail(const UiView &v, uint32_t t) {
  label(v.header, 4, 4);
  if (v.encBad) tag("NEW", 280 - (uiTextWidth(F_B12, "NEW") + 6), 3, C_HOT, true);
  else tag("KNOWN", 280 - (uiTextWidth(F_B12, "KNOWN") + 6), 3, C_MID, false);
  T(fit(v.title, F_B24, 276), 4, 20, F_B24, C_AMB);
  T(v.line2, 4, 44, F_B12, C_AMB);
  T(v.mac, 280, 44, F_M12, C_MID, RIGHT);
  T(fit(v.line3, F_M12, 276), 4, 60, F_M12, C_DIM);
}

// ── NEW DEVICE ALERT ────────────────────────────────────────────────────────
static void scrWatch(const UiView &v, uint32_t t) {
  label(v.header, 4, 4);
  T(v.title, 4, 17, F_B24, v.titleCol);
  T(fit(v.line2, F_M12, 206), 4, 44, F_M12, C_MID);
  T(v.line3, 4, 60, F_M12, C_DIM);
  if (v.ping) {
    float ph = (t % 2000) / 2000.0f;
    CIRC(248, 38, 6, C_AMB);
    R(247, 37, 3, 3, C_AMB);
    CIRC(248, 38, 6 + ph * 24, C_AMB, 1, (1 - ph) * 0.7f);
  } else {
    CIRC(248, 38, 6, C_DEEP);
    R(247, 37, 3, 3, C_DEEP);
  }
}
static void scrAlert(const UiView &v, uint32_t t) {
  bool blink = (t % 600) < 300;
  SR(0, 0, UI_W, UI_H, blink ? C_AMB : C_DEEP, 2);
  for (int k = 0; k < 3; k++) {
    float ph = fmodf(t / 1200.0f + k / 3.0f, 1);
    CIRC(28, 38, 4 + ph * 22, C_HOT, 1, (1 - ph) * 0.9f);
  }
  R(26, 36, 5, 5, C_HOT);
  T(v.title, 58, 10, F_B24, C_HOT);
  T(fit(v.line2, F_B12, 154), 58, 38, F_B12, C_AMB);
  T(fit(v.line3, F_M12, 154), 58, 54, F_M12, C_DIM);
  SR(216, 8, 60, 60, C_AMB);
  T("PRESS", 246, 14, F_M12, C_DIM, CENTER);
  T("KNOWN", 246, 28, F_B14, C_AMB, CENTER);
  T("HOLD:", 246, 44, F_M12, C_DEEP, CENTER);
  T("LATER", 246, 56, F_M12, C_DEEP, CENTER);
}

// ── One message: icon, header, big line, two lines ──────────────────────────
static void scrMessage(const UiView &v, uint32_t t) {
  if (v.msgIcon != IC_NONE) ICON(v.msgIcon, v.msgIconX, 24, v.msgIconCol);
  if (v.ping) {
    float ph = (t % 1600) / 1600.0f;
    CIRC(v.msgIconX + 14, 38, 14 + ph * 10, C_AMB, 1, (1 - ph) * 0.6f);
  }
  int maxW = (v.qrBox ? 204 : 280) - v.msgX;
  if (v.header[0]) label(fit(v.header, F_M12, maxW), v.msgX, 4);
  T(fit(v.title, v.titleFont, maxW), v.msgX, v.titleY, v.titleFont, v.titleCol);
  T(fit(v.line2, v.line2Font, maxW), v.msgX, v.line2Y, v.line2Font, v.line2Col);
  T(fit(v.line3, v.line3Font, maxW), v.msgX, v.line3Y, v.line3Font, v.line3Col);
}

// ── HEALTH ──────────────────────────────────────────────────────────────────
static float latY(float ms) {
  const int gy = 4, gh = 68;
  return gy + gh - 2 - clampf(log10f(fmaxf(ms, 1)) / 3.0f, 0, 1) * (gh - 4);
}
static void scrHealth(const UiView &v, uint32_t t) {
  const int gx = 158, gy = 4, gw = 120, gh = 68;
  R(gx, gy, gw, gh, C_FAINT);
  for (int m = 10; m <= 100; m *= 10) {
    int y = jsRound(latY(m));
    for (int x = gx; x < gx + gw; x += 4) R(x, y, 2, 1, C_GRID);
  }
  uint32_t lc = v.verdict == 0 ? C_OK : C_AMB;
  float pts[120];
  int n = 0;
  for (int i = 0; i < 60; i++) {
    if (v.lat[i] < 0) {
      if (n > 2) LN(pts, n, lc);
      n = 0;
      if (v.lat[i] == -1) R(gx + i * 2, gy, 2, gh, C_REDDIM);
      continue;
    }
    pts[n * 2] = gx + i * 2 + 1;
    pts[n * 2 + 1] = latY(v.lat[i]);
    n++;
  }
  if (n > 2) LN(pts, n, lc);
  label(v.header, 4, 4);
  static const uint32_t VC[4] = {C_OK, C_AMB, C_RED, C_AMB};
  T(v.title, 4, 17, v.titleFont, VC[v.verdict & 3]);
  T(v.line2, 4, 46, F_B12, v.verdict == 2 ? C_MID : C_AMB);
  int x = 4;
  x += T(v.loss, x, 60, F_M12, v.verdict == 2 ? C_RED : C_MID) + 8;
  static const char *CK[3] = {"GW", "DNS", "IP"};
  for (int k = 0; k < 3; k++) {
    R(x, 61, 6, 6, v.checks[k] > 0 ? C_OK : v.checks[k] == 0 ? C_RED : C_GRID);
    x += 8;
    x += T(CK[k], x, 60, F_M12, C_MID) + 6;
  }
}

// ── OUTAGE LOG ──────────────────────────────────────────────────────────────
static int opx(int m) { return 4 + jsRound(m / 1440.0f * 276); }
static void scrOutage(const UiView &v, uint32_t t) {
  const int y = 44, h = 10;
  char b[8];
  snprintf(b, sizeof b, "%d", v.count);
  int w = T(b, 4, 6, F_B40, C_AMB);
  int lx = 4 + w + 6 > 34 ? 4 + w + 6 : 34;
  T(v.title, lx, 8, F_B12, C_AMB);
  T(v.line2, lx, 24, F_M12, C_DIM);
  T(v.header, 280, 8, F_B12, C_HOT, RIGHT);
  T(v.line3, 280, 24, F_M12, C_DIM, RIGHT);
  R(4, y, 276, h, C_FAINT);
  if (v.nowMin > v.fromMin) R(opx(v.fromMin), y, opx(v.nowMin) - opx(v.fromMin), h, C_GRID);
  for (int i = 0; i < v.segCount; i++) {
    int a = opx(v.segs[i].a), bb = opx(v.segs[i].b);
    if (bb < a + 2) bb = a + 2;
    R(a, y, bb - a, h, C_RED);
  }
  if (v.segSel >= 0 && v.segSel < v.segCount) R(opx(v.segs[v.segSel].a), y - 4, 2, 3, C_HOT);
  R(opx(v.nowMin), y - 3, 1, h + 6, C_AMB);
  static const char *HL[5] = {"0", "6", "12", "18", "24"};
  for (int k = 0; k < 5; k++) T(HL[k], 4 + jsRound(k * 276 / 4.0f), 60, F_M12, C_DIM, k == 0 ? LEFT : k == 4 ? RIGHT : CENTER);
}

// ── PORT CHECK / FIND IT pick lists ─────────────────────────────────────────
static void pickRow(const UiView &v, const UiRow &d, int y, bool s) {
  if (d.icon != IC_NONE) {
    GLYPH(d.icon, 160, y + 1, s ? C_AMB : C_MID);
    T(fit(d.name, F_M12, 100), 174, y + 2, s ? F_B12 : F_M12, s ? C_AMB : C_MID);
    if (d.right[0]) T(d.right, 275, y + 2, F_M12, s ? C_AMB : C_DEEP, RIGHT);
    return;
  }
  T(fit(d.name, F_M12, 84), 160, y + 2, s ? F_B12 : F_M12, s ? C_AMB : C_MID);
  T(d.right, 275, y + 2, F_M12, s ? C_AMB : C_DEEP, RIGHT);
}
static void scrPick(const UiView &v, uint32_t t) {
  R(154, 4, 1, 68, C_GRID);
  label(fit(v.header, F_M12, 146), 4, 4);
  T(fit(v.title, F_B24, 146), 4, 17, F_B24, C_AMB);
  T(fit(v.line2, F_M12, 146), 4, 44, F_M12, C_MID);
  T(v.line3, 4, 60, F_M12, C_DIM);
  miniList(v, 160, pickRow);
}
static void scrPorts(const UiView &v, uint32_t t) {
  label(fit(v.header, F_M12, 208), 4, 4);
  if (v.running) {
    T(v.title, 4, 17, F_B24, C_AMB);
    T(v.line2, 4, 44, F_M12, C_MID);
    for (int i = 0; i < v.portCount; i++) R(4 + i * 12, 62, 10, 4, i < v.portsDone ? C_AMB : C_GRID);
  } else {
    T(fit(v.title, F_B24, 208), 4, 18, F_B24, v.titleCol);
    T(fit(v.line2, F_B12, 208), 4, 44, F_B12, C_AMB);
    T(fit(v.line3, F_M12, 208), 4, 60, F_M12, C_DIM);
  }
  R(216, 4, 1, 68, C_GRID);
  char b[8];
  for (int k = 0; k < 5 && v.portFirst + k < v.portCount; k++) {
    const UiPort &p = v.ports[v.portFirst + k];
    int y = 5 + k * 14;
    snprintf(b, sizeof b, "%u", p.port);
    T(b, 222, y, F_M12, C_MID);
    bool risk = p.risky && p.state == 1;
    const char *s = p.state == 0 ? "..." : p.state == 1 ? "OPEN" : "SHUT";
    T(s, 280, y, risk ? F_B12 : F_M12, p.state == 0 ? C_DEEP : risk ? C_RED : p.state == 1 ? C_AMB : C_DEEP, RIGHT);
  }
  if (v.portCount > 5) {
    // a thin marker of where the column is (more ports below or above)
    int th = 68 * 5 / v.portCount, ty = 4 + (68 - th) * v.portFirst / (v.portCount - 5);
    R(213, 4, 1, 68, C_FAINT);
    R(213, ty, 1, th, C_DEEP);
  }
}

// ── BLE SCAN ────────────────────────────────────────────────────────────────
static void bleSmall(const UiView &v, const UiRow &d, int y, int dx) {
  GLYPH(d.icon, 84, y + 2, C_MID);
  T(fit(d.name, F_M13, 148), 98, y + 3, F_M13, C_MID);
  T(d.right, 274, y + 3, F_M12, C_DEEP, RIGHT);
}
static void bleBig(const UiView &v, const UiRow &d, int y, int dx) {
  GLYPH(d.icon, 84, y + 5, C_AMB);
  T(fit(d.name, F_B13, 172), 98, y + 5, F_B13, C_AMB);
  T(fit(d.sub, F_M12, 172), 98, y + 17, F_M12, d.hot ? C_HOT : C_DIM);
}
static void scrBle(const UiView &v, uint32_t t) {
  char b[8];
  snprintf(b, sizeof b, "%d", v.count);
  T(b, 4, 6, F_B34, C_AMB);
  T("NEARBY", 5, 40, F_M12, C_DIM);
  if (v.crowd[0]) {
    int w = T(v.crowd, 5, 56, F_B12, C_MID);
    T("PEOPLE", 5 + w + 5, 56, F_M12, C_DEEP);
  }
  R(74, 4, 1, 68, C_GRID);
  if (!v.rowCount) {
    T(v.line3[0] ? v.line3 : "listening\xE2\x80\xA6", 84, 32, F_M12, C_DIM);
    scrollbar(0, 1, 4, 68);
    return;
  }
  bigList(v, 80, 276, bleSmall, bleBig);
}

// ── TRACKER CHECK ───────────────────────────────────────────────────────────
static void scrTrackScan(const UiView &v, uint32_t t) {
  radar(38, 38, 30, fmodf(t / 2000.0f * 360, 360), v.blips, v.blipCount);
  ARC(38, 38, 33, -90, -90 + 360.0f * v.elapsed / (v.total ? v.total : 1), C_AMB, 2);
  label(v.header, 80, 4);
  T(v.title, 80, 18, F_B24, C_AMB);
  T(v.line2, 80, 44, F_B12, C_AMB);
  T(fit(v.line3, F_M12, 200), 80, 60, F_M12, C_DIM);
}
static void scrSteps(const UiView &v, uint32_t t) {
  label(v.header, 4, 4);
  char b[12];
  snprintf(b, sizeof b, "%d", v.sel + 1);
  T(b, 4, 22, F_B40, C_AMB);
  T(v.title, 40, 22, F_B14, C_AMB);
  T(v.line2, 40, 40, F_B14, C_AMB);
  T(v.line3, 40, 60, F_M12, C_DIM);
  for (int k = 0; k < v.count; k++) R(270, 24 + k * 10, 6, 6, k == v.sel ? C_AMB : C_GRID);
}

// ── FIND IT ─────────────────────────────────────────────────────────────────
static void scrFind(const UiView &v, uint32_t t) {
  float f = v.level;
  int lvl = jsRound(f * 23);
  label(fit(v.header, F_M12, 276), 4, 4);
  T(v.word, 4, 18, F_B24, f > 0.62f ? C_HOT : C_AMB);
  char b[16];
  if (v.dbm > -127) { snprintf(b, sizeof b, "%d dBm", v.dbm); T(b, 280, 22, F_B14, C_AMB, RIGHT); }
  else T("-- dBm", 280, 22, F_B14, C_DEEP, RIGHT);
  static const uint32_t ramp[23] = {C_DEEP, C_DEEP, C_DEEP, C_DEEP, C_DEEP, C_DIM, C_DIM, C_DIM, C_DIM, C_MID, C_MID, C_MID,
                                    C_MID, C_AMB, C_AMB, C_AMB, C_AMB, C_AMB, C_HOT, C_HOT, C_HOT, C_WHITE, C_WHITE};
  for (int i = 0; i < 23; i++) {
    int x = 4 + i * 12;
    if (i < lvl) R(x, 42, 10, 12, ramp[i]);
    else SR(x, 42, 10, 12, C_GRID);
  }
  if (lvl > 0) R(4 + (lvl - 1) * 12 + 3, 37, 4, 3, C_HOT);
  beepIcon(4, 62, v.beepOn);
  T(v.line3, 22, 63, F_M12, C_MID);
  T(v.line2, 280, 63, F_M12, C_DIM, RIGHT);
}

// ── GUEST QR ────────────────────────────────────────────────────────────────
static void qrSquare(const uint8_t *m, int n) {
  R(208, 0, 76, 76, C_QRLIGHT);
  if (!m || n <= 0) return;
  int ms = n * 2 <= 72 ? 2 : 1, off = (76 - n * ms) / 2;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (m[y * n + x]) R(208 + off + x * ms, off + y * ms, ms, ms, C_QRDARK);
}
static void scrGuest(const UiView &v, uint32_t t) {
  qrSquare(v.qr, v.qrSize);
  label(v.header, 4, 4);
  T(fit(v.title, F_B24, 200), 4, 17, F_B24, C_AMB);
  T(v.line2, 4, 42, F_B14, C_AMB);
  T(fit(v.line3, F_M12, 200), 4, 60, F_M12, C_DIM);
}

void uiDraw(uint16_t *fb, const UiView &v, uint32_t t) {
  FB = fb;
  bg();
  switch (v.screen) {
    case UI_MENU: scrMenu(v, t); break;
    case UI_WIFI: scrWifi(v, t); break;
    case UI_NETDETAIL: scrNetDetail(v, t); break;
    case UI_CHANNELS: scrChannels(v, t); break;
    case UI_HUNT: scrHunt(v, t); break;
    case UI_WHOSON: scrWhoson(v, t); break;
    case UI_DEVDETAIL: scrDevDetail(v, t); break;
    case UI_WATCH: scrWatch(v, t); break;
    case UI_ALERT: scrAlert(v, t); break;
    case UI_MESSAGE: scrMessage(v, t); if (v.qrBox) qrSquare(v.qr, v.qrSize); break;
    case UI_HEALTH: scrHealth(v, t); break;
    case UI_OUTAGE: scrOutage(v, t); break;
    case UI_PICK: scrPick(v, t); break;
    case UI_PORTS: scrPorts(v, t); break;
    case UI_BLE: scrBle(v, t); break;
    case UI_TRACKSCAN: scrTrackScan(v, t); break;
    case UI_STEPS: scrSteps(v, t); break;
    case UI_FIND: scrFind(v, t); break;
    case UI_GUEST: scrGuest(v, t); break;
  }
}
