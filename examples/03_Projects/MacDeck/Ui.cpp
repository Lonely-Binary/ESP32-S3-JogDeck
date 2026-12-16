// MacDeck's screens - see Ui.h
//
// Every screen is drawn three times per frame by the same code:
//   P_GLOW  the bright parts only, into the glow layer (then blurred)
//   P_BASE  the background and the dim parts, into the frame buffer
//   P_TOP   the glow layer is laid on, then the bright parts on top
// so the glow sits under the letters and lines, as on a vacuum fluorescent display.
#include "Ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Assets.h"

#ifdef ARDUINO
#include <esp_heap_caps.h>
// the glow layer is small: keep it in fast internal memory when there is room
static void *fastAlloc(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
}
#else
static void *fastAlloc(size_t n) { return malloc(n); }
#endif

// ── colours (as the design: RGB565) ──
#define C565(r, g, b) (uint16_t)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3)
static const uint16_t TEAL = C565(0x4C, 0xF5, 0xCF);    // lit
static const uint16_t DIM = C565(0x2C, 0x9C, 0x84);     // labels
static const uint16_t TRACK = C565(0x0E, 0x2B, 0x25);   // unlit segments, the ghost 8s
static const uint16_t AMBER = C565(0xFF, 0xB5, 0x47);
static const uint16_t RED = C565(0xFF, 0x4D, 0x5E);
static const uint16_t WHITE = C565(0xE9, 0xFF, 0xF9);
static const uint16_t BLACK = 0;

// how strongly each kind of thing glows (0: not at all)
#ifndef KT
#define KT 0.45f
#define KD 0.35f
#define KB 0.45f
#define KL 0.45f
#endif
static const float K_TEXT = KT, K_DIGITS = KD, K_BAR = KB, K_LINE = KL;
static const float TOP = -1;     // drawn last, no glow (icons: their glow is in the picture)

enum Pass { P_GLOW, P_BASE, P_TOP };
static Pass pass;
static uint16_t *fb;
// The glow layer, at half the screen's resolution (a soft blur loses nothing by it, and it
// is a quarter of the work): per cell the sums of the 2 x 2 pixels' R, G, B (premultiplied) and A
#define GW (UI_W / 2)
#define GH (UI_H / 2)
static uint16_t *glow;
static int gx0, gy0, gx1, gy1;   // the cells that have something

#ifdef ARDUINO
#include <Arduino.h>
static uint32_t uiMicros() { return micros(); }
#else
static uint32_t uiMicros() { return 0; }
#endif
uint32_t uiTimes[5];

bool uiBegin() {
  if (!glow) glow = (uint16_t *)fastAlloc(GW * GH * 4 * sizeof(uint16_t));
  return glow != nullptr;
}

static inline bool mine(float k) {   // does this pass draw a thing with glow k?
  if (pass == P_GLOW) return k > 0;
  if (pass == P_BASE) return k == 0;
  return k != 0;
}

// colour c over the pixel with coverage a (0..255)
static inline void blend(int x, int y, uint16_t c, int a, float k) {
  if ((unsigned)x >= UI_W || (unsigned)y >= UI_H || a <= 0) return;
  if (pass == P_GLOW) {
    int ga = (int)(a * k);
    if (ga <= 0) return;
    int cx = x >> 1, cy = y >> 1;
    uint16_t *g = glow + (cy * GW + cx) * 4;
    if (g[3] + ga > 1020) ga = 1020 - g[3];       // overlapping shapes: no more than full
    g[0] += ((c >> 11) << 3) * ga / 255;
    g[1] += (((c >> 5) & 63) << 2) * ga / 255;
    g[2] += ((c & 31) << 3) * ga / 255;
    g[3] += ga;
    if (cx < gx0) gx0 = cx; if (cx > gx1) gx1 = cx;
    if (cy < gy0) gy0 = cy; if (cy > gy1) gy1 = cy;
    return;
  }
  uint16_t &p = fb[y * UI_W + x];
  if (a >= 255) { p = c; return; }
  int r = (p >> 11) << 3, g = ((p >> 5) & 63) << 2, b = (p & 31) << 3;
  int cr = (c >> 11) << 3, cg = ((c >> 5) & 63) << 2, cb = (c & 31) << 3;
  r += (cr - r) * a / 255; g += (cg - g) * a / 255; b += (cb - b) * a / 255;
  p = C565(r, g, b);
}

static void fill(int x, int y, int w, int h, uint16_t c, float k = 0) {
  if (!mine(k)) return;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) blend(x + i, y + j, c, 255, k);
}
static void rect(int x, int y, int w, int h, uint16_t c, float k = 0) {   // 1 px outline
  fill(x, y, w, 1, c, k); fill(x, y + h - 1, w, 1, c, k);
  fill(x, y + 1, 1, h - 2, c, k); fill(x + w - 1, y + 1, 1, h - 2, c, k);
}
static void mask(int x, int y, int w, int h, const uint8_t *m, uint16_t c, float k = TOP, int scale = 255) {
  if (!mine(k)) return;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int a = m[j * w + i];
      if (a) blend(x + i, y + j, c, a * scale / 255, k);
    }
}

// A 2 px line (as the design's curves)
static void line(int x0, int y0, int x1, int y1, uint16_t c, float k = K_LINE) {
  if (!mine(k)) return;
  int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
  bool steep = dy > dx;
  while (true) {
    blend(x0, y0, c, 255, k);
    if (steep) blend(x0 + 1, y0, c, 255, k); else blend(x0, y0 + 1, c, 255, k);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
  }
}

// ── text: Share Tech Mono, each letter placed on its own at 0.54 em ──
static const MFont *fontOf(int size) {
  switch (size) {
    case 12: return &F12; case 16: return &F16; case 24: return &F24; case 28: return &F28;
    case 32: return &F32; case 40: return &F40; default: return &F48;
  }
}
// the next character of UTF-8 text (only · and ° are not ASCII)
static uint16_t nextChar(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint16_t u = ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F); return u; }
  while ((*s & 0xC0) == 0x80) s++;
  return '?';
}
static const MGlyph *glyphOf(const MFont *f, uint16_t code) {
  int lo = 0, hi = f->count - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    if (f->glyphs[m].code == code) return &f->glyphs[m];
    if (f->glyphs[m].code < code) lo = m + 1; else hi = m - 1;
  }
  return nullptr;
}
static int charCount(const char *s) { int n = 0; while (*s) { nextChar(s); n++; } return n; }
static int advance(int size, int n) { return (int)lroundf(n * fontOf(size)->adv256 / 256.0f); }
static int textWidth(int size, const char *s) {        // to the end of the last letter's box
  return advance(size, charCount(s));
}

static void glyphAt(const MFont *f, const MGlyph *g, int x, int y, uint16_t c, float k) {
  for (int j = 0; j < g->h; j++) {
    const uint8_t *row = f->bits + g->at + j * g->w;
    for (int i = 0; i < g->w; i++)
      if (row[i]) blend(x + g->x + i, y + g->y + j, c, row[i], k);
  }
}

// x: the left of the text, y: the top of its capitals. ghost: a dim 8 behind every digit.
// Returns the x after the text.
static int text(int size, int x, int y, const char *s, uint16_t c, float k = 0, bool ghost = false) {
  const MFont *f = fontOf(size);
  int n = 0;
  const char *p = s;
  while (*p) {
    uint16_t code = nextChar(p);
    int gx = x + (int)lroundf(n * f->adv256 / 256.0f);
    if (ghost && code >= '0' && code <= '9' && mine(0)) {
      const MGlyph *g8 = glyphOf(f, '8');
      if (g8) glyphAt(f, g8, gx, y, TRACK, 0);
    }
    const MGlyph *g = glyphOf(f, code);
    if (g && g->w && mine(k)) glyphAt(f, g, gx, y, c, k);
    n++;
  }
  return x + advance(size, n);
}
static int textR(int size, int right, int y, const char *s, uint16_t c, float k = 0, bool ghost = false) {
  return text(size, right - textWidth(size, s), y, s, c, k, ghost);
}

// ── the glow layer: blur it, then lay it on the frame buffer ──
// A Gaussian of sigma 0.8 cells (1.6 px), sums to 256
static const int KERNEL[3] = {128, 59, 5};

static void glowApply() {
  if (gx1 < gx0) return;
  int x0 = gx0 - 2 < 0 ? 0 : gx0 - 2, x1 = gx1 + 2 >= GW ? GW - 1 : gx1 + 2;
  int y0 = gy0 - 2 < 0 ? 0 : gy0 - 2, y1 = gy1 + 2 >= GH ? GH - 1 : gy1 + 2;
  uint16_t line[(GW > GH ? GW : GH) * 4];
  for (int y = y0; y <= y1; y++) {                  // across
    uint16_t *row = glow + y * GW * 4;
    memcpy(line, row, GW * 4 * sizeof(uint16_t));
    for (int x = x0; x <= x1; x++)
      for (int c = 0; c < 4; c++) {
        int s = line[x * 4 + c] * KERNEL[0];
        if (x > 0) s += line[(x - 1) * 4 + c] * KERNEL[1];
        if (x < GW - 1) s += line[(x + 1) * 4 + c] * KERNEL[1];
        if (x > 1) s += line[(x - 2) * 4 + c] * KERNEL[2];
        if (x < GW - 2) s += line[(x + 2) * 4 + c] * KERNEL[2];
        row[x * 4 + c] = s >> 8;
      }
  }
  for (int x = x0; x <= x1; x++) {                  // down
    for (int y = 0; y < GH; y++) memcpy(line + y * 4, glow + (y * GW + x) * 4, 4 * sizeof(uint16_t));
    for (int y = y0; y <= y1; y++)
      for (int c = 0; c < 4; c++) {
        int s = line[y * 4 + c] * KERNEL[0];
        if (y > 0) s += line[(y - 1) * 4 + c] * KERNEL[1];
        if (y < GH - 1) s += line[(y + 1) * 4 + c] * KERNEL[1];
        if (y > 1) s += line[(y - 2) * 4 + c] * KERNEL[2];
        if (y < GH - 2) s += line[(y + 2) * 4 + c] * KERNEL[2];
        glow[(y * GW + x) * 4 + c] = s >> 8;
      }
  }
  // back to full size: each pixel mixes its cell (3/4) and the nearest neighbour (1/4) each way
  for (int y = y0 * 2; y <= y1 * 2 + 1; y++) {
    int cy = y >> 1, ny = (y & 1) ? (cy + 1 < GH ? cy + 1 : cy) : (cy > 0 ? cy - 1 : 0);
    for (int x = x0 * 2; x <= x1 * 2 + 1; x++) {
      int cx = x >> 1, nx = (x & 1) ? (cx + 1 < GW ? cx + 1 : cx) : (cx > 0 ? cx - 1 : 0);
      const uint16_t *a = glow + (cy * GW + cx) * 4, *b = glow + (cy * GW + nx) * 4;
      const uint16_t *c = glow + (ny * GW + cx) * 4, *d = glow + (ny * GW + nx) * 4;
      int al = (9 * a[3] + 3 * b[3] + 3 * c[3] + d[3]) >> 6;      // /16 for the mix, /4 for the 2 x 2 sum
      if (al <= 0) continue;
      if (al > 255) al = 255;
      int gr = (9 * a[0] + 3 * b[0] + 3 * c[0] + d[0]) >> 6;
      int gg = (9 * a[1] + 3 * b[1] + 3 * c[1] + d[1]) >> 6;
      int gb = (9 * a[2] + 3 * b[2] + 3 * c[2] + d[2]) >> 6;
      uint16_t &p = fb[y * UI_W + x];
      int r = (p >> 11) << 3, g = ((p >> 5) & 63) << 2, bl = (p & 31) << 3;
      int keep = 256 - al;                                       // (x * keep) >> 8 instead of / 255
      r = ((r * keep) >> 8) + gr; g = ((g * keep) >> 8) + gg; bl = ((bl * keep) >> 8) + gb;
      p = C565(r > 255 ? 255 : r, g > 255 ? 255 : g, bl > 255 ? 255 : bl);
    }
  }
}

// ── pieces shared by the pages ──
static void ticks(const UiView &v) {
  for (int i = 0; i < v.pageCount; i++) fill(279, 6 + 9 * i, 2, 7, i == v.page ? TEAL : TRACK, i == v.page ? K_BAR : 0);
}
static void status(const UiView &v) {
  if (v.awake) mask(248, 3, 12, 12, ST_CUP, AMBER);
  if (v.muted) mask(262, 3, 12, 12, ST_MUTED, RED);
}
static uint16_t levelColor(int level) { return level >= 2 ? RED : level == 1 ? AMBER : TEAL; }
static void bars16(int x, const uint8_t *h, uint16_t c) {
  for (int i = 0; i < 16; i++) {
    fill(x + 3 * i, 64, 2, 8, TRACK);
    int n = (h[i] * 8 + 50) / 100;
    if (n > 8) n = 8;
    if (n > 0) fill(x + 3 * i, 72 - n, 2, n, c, K_BAR);
  }
}

// ── the pages ──
static void overview(const UiView &v) {
  text(12, 4, 6, "OVERVIEW", DIM);
  textR(12, 244, 6, v.mac, TEAL, K_TEXT);
  char b[12];
  struct Col { const char *label; const char *value; const char *unit; const uint8_t *h; uint16_t c; } cols[5];
  char cpu[12], mem[12], disk[12], bat[12];
  snprintf(cpu, sizeof cpu, "%d", v.cpu > 99 ? 99 : v.cpu);
  snprintf(mem, sizeof mem, "%d", v.memPct > 99 ? 99 : v.memPct);
  snprintf(disk, sizeof disk, "%d", v.diskFree > 999 ? 999 : v.diskFree);
  snprintf(bat, sizeof bat, "%d", v.battery > 99 ? 99 : v.battery);
  uint16_t mc = levelColor(v.memLevel);
  cols[0] = {"CPU", cpu, "%", v.hCpu, TEAL};
  cols[1] = {"MEM", mem, "%", v.hMem, mc};
  cols[2] = {"DISK G", disk, "", v.hDisk, TEAL};
  cols[3] = {"NET DN", v.netValue, v.netUnit, v.hNet, TEAL};
  cols[4] = {"BAT", bat, "%", v.hBat, TEAL};
  if (v.diskFree > 999) cols[2].label = "DISK T", snprintf(disk, sizeof disk, "%.1f", v.diskFree / 1000.0f);
  (void)b;
  int nc = v.battery >= 0 ? 5 : 4;
  for (int i = 0; i < nc; i++) {
    int x = 4 + 55 * i;
    const Col &c = cols[i];
    bool memCol = i == 1;
    text(12, x, 22, c.label, memCol && v.memLevel ? mc : DIM, memCol && v.memLevel ? K_TEXT : 0);
    if (memCol) fill(x + 30, 23, 6, 6, mc, K_BAR);
    int e = text(28, x, 40, c.value, c.c, K_DIGITS, true);
    if (c.unit[0]) text(12, e + 2, 52, c.unit, memCol && v.memLevel ? mc : DIM, memCol && v.memLevel ? K_TEXT : 0);
    bars16(x, c.h, c.c);
    if (i < 4) fill(x + 52, 22, 1, 50, TRACK);
  }
}

static void bigNumber(int x, int y, const char *s, int rollFrom, float roll, int value) {
  // the 40 px number; a digit that changed rolls up into place
  if (rollFrom < 0 || roll >= 1 || rollFrom == value) { text(40, x, y, s, TEAL, K_DIGITS, true); return; }
  char old[12];
  snprintf(old, sizeof old, "%d", rollFrom);
  if (strlen(old) != strlen(s)) { text(40, x, y, s, TEAL, K_DIGITS, true); return; }
  int adv = fontOf(40)->adv256;
  for (int i = 0; s[i]; i++) {
    int gx = x + (int)lroundf(i * adv / 256.0f);
    char one[2] = {s[i], 0}, was[2] = {old[i], 0};
    if (one[0] == was[0]) { text(40, gx, y, one, TEAL, K_DIGITS, true); continue; }
    text(40, gx, y, "8", TRACK);
    // old digit slides up, new one comes from below, clipped to the digit's cell
    const MFont *f = fontOf(40);
    int shift = (int)(roll * 36);
    for (int pass2 = 0; pass2 < 2; pass2++) {
      const MGlyph *g = glyphOf(f, pass2 ? one[0] : was[0]);
      if (!g || !mine(K_DIGITS)) continue;
      int dy = pass2 ? 36 - shift : -shift;
      for (int j = 0; j < g->h; j++) {
        int yy = y + g->y + j + dy;
        if (yy < y || yy >= y + f->capH) continue;
        const uint8_t *row = f->bits + g->at + j * g->w;
        for (int i2 = 0; i2 < g->w; i2++) if (row[i2]) blend(gx + g->x + i2, yy, TEAL, row[i2], K_DIGITS);
      }
    }
  }
}

static void cpuPage(const UiView &v) {
  text(12, 4, 6, "CPU", DIM);
  char b[16];
  snprintf(b, sizeof b, "%d", v.cpu > 99 ? 99 : v.cpu);
  bigNumber(4, 24, b, v.rollFrom, v.roll, v.cpu);
  text(12, 4 + advance(40, strlen(b)) + 2, 44, "%", DIM);
  snprintf(b, sizeof b, "%d CORES", v.cores);
  text(12, 4, 62, b, DIM);
  rect(80, 20, 96, 52, TRACK);
  int n = v.curveLen;
  for (int i = 1; i < n; i++) {
    int xa = 81 + (UI_HIST - n + i - 1) * 93 / (UI_HIST - 1), xb = 81 + (UI_HIST - n + i) * 93 / (UI_HIST - 1);
    int ya = 57 - v.curve[i - 1] * 33 / 100, yb = 57 - v.curve[i] * 33 / 100;
    line(xa, ya, xb, yb, TEAL);
  }
  int pc = v.pCount ? v.pCount : 1, pitch = pc > 11 ? 78 / pc : 7, w = pitch - 2;
  text(12, 184, 22, "P", DIM);
  for (int i = 0; i < v.pCount; i++) {
    int x = 194 + pitch * i;
    fill(x, 20, w, 22, TRACK);
    int h = (v.pLoad[i] * 22 + 50) / 100;
    if (h) fill(x, 42 - h, w, h, TEAL, K_BAR);
  }
  if (v.eCount) {
    text(12, 184, 62, "E", DIM);
    for (int i = 0; i < v.eCount; i++) {
      int x = 194 + 7 * i;
      fill(x, 50, 5, 22, TRACK);
      int h = (v.eLoad[i] * 22 + 50) / 100;
      if (h) fill(x, 72 - h, 5, h, DIM);
    }
  }
}

static void topPage(const UiView &v, const char *title) {
  text(12, 4, 6, title, DIM);
  for (int i = 0; i < v.rowCount && i < 3; i++) {
    int y = 22 + 19 * i;
    char r[4];
    snprintf(r, sizeof r, "%d", i + 1);
    text(16, 4, y, r, DIM);
    text(16, 18, y, v.rows[i].name, i == 0 ? TEAL : WHITE, i == 0 ? K_TEXT : 0);
    textR(16, 272, y, v.rows[i].value, TEAL, K_TEXT);
    fill(18, y + 13, 100, 1, TRACK);
    int w = v.rows[i].bar;
    if (w > 0) fill(18, y + 13, w > 100 ? 100 : w, 1, DIM);
  }
  if (!v.rowCount) text(12, 18, 36, "WAITING FOR THE MAC", DIM);
}

static const char *const LEVEL_NAME[3] = {"NORMAL", "ELEVATED", "CRITICAL"};
static void memoryPage(const UiView &v) {
  text(12, 4, 6, "MEMORY", DIM);
  text(12, 64, 6, v.swap, DIM);
  uint16_t c = levelColor(v.memLevel);
  text(12, 4, 22, "PRESSURE", v.memLevel ? c : DIM, v.memLevel ? K_TEXT : 0);
  text(24, 4, 39, LEVEL_NAME[v.memLevel > 2 ? 2 : v.memLevel], c, K_TEXT);
  text(12, 160, 22, "USED", DIM);
  int e = text(24, 160, 39, v.memUsed, TEAL, K_DIGITS, true);
  text(12, e + 2, 48, v.memTotal, DIM);
  int lit = (v.memPressure * 44 + 50) / 100;
  for (int i = 0; i < 44; i++) fill(4 + 6 * i, 62, 4, 10, i < lit ? c : TRACK, i < lit ? K_BAR : 0);
}

static void diskPage(const UiView &v) {
  text(12, 4, 6, "DISK", DIM);
  char b[12];
  if (v.diskFree >= 1000) snprintf(b, sizeof b, "%.1f", v.diskFree / 1000.0f); else snprintf(b, sizeof b, "%d", v.diskFree);
  int e = text(32, 4, 24, b, TEAL, K_DIGITS, true);
  text(12, e + 3, 38, v.diskFree >= 1000 ? "TB FREE" : "GB FREE", DIM);
  fill(4, 52, 136, 6, TRACK);
  int u = v.diskUsedPct * 136 / 100;
  if (u > 0) fill(4, 52, u, 6, TEAL, K_BAR);
  text(12, 4, 64, v.diskName, DIM);
  text(12, 150, 22, "R", DIM);
  textR(16, 272, 19, v.readSpeed, TEAL, K_TEXT);
  text(12, 150, 40, "W", DIM);
  textR(16, 272, 37, v.writeSpeed, TEAL, K_TEXT);
  fill(150, 53, 122, 1, TRACK);
  if (v.hasExt) {
    text(12, 150, 58, v.extName, DIM);
    textR(12, 272, 58, v.extFree, TEAL, K_TEXT);
    fill(150, 69, 122, 3, TRACK);
    int w = v.extUsedPct * 122 / 100;
    if (w > 0) fill(150, 69, w, 3, DIM);
  } else {
    text(12, 150, 58, "NO EXTERNAL DRIVE", DIM);
  }
}

static void curveOf(const float *d, int n, int x, int y, int w, int h, uint16_t c) {
  float top = 0.05f;
  for (int i = 0; i < n; i++) if (d[i] > top) top = d[i];
  for (int i = 1; i < n; i++) {
    int xa = x + (UI_HIST - n + i - 1) * (w - 1) / (UI_HIST - 1), xb = x + (UI_HIST - n + i) * (w - 1) / (UI_HIST - 1);
    int ya = y + h - 2 - (int)(d[i - 1] / top * (h - 2)), yb = y + h - 2 - (int)(d[i] / top * (h - 2));
    line(xa, ya, xb, yb, c);
  }
}

static void networkPage(const UiView &v) {
  text(12, 4, 6, "NETWORK", DIM);
  text(12, 4, 22, "DOWN", DIM);
  int e = text(24, 4, 39, v.down, TEAL, K_DIGITS, true);
  text(12, e + 2, 48, v.downUnit, DIM);
  text(12, 4, 64, "UP", DIM);
  text(12, 24, 64, v.up, AMBER, K_TEXT);
  rect(96, 20, 104, 52, TRACK);
  curveOf(v.downCurve, v.netLen, 97, 28, 102, 35, TEAL);
  curveOf(v.upCurve, v.netLen, 97, 57, 102, 10, AMBER);
  if (v.rssi) {
    mask(208, 18, 16, 16, WIFI16, TEAL);
    int lit = v.rssi > -55 ? 4 : v.rssi > -65 ? 3 : v.rssi > -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) fill(228 + 5 * i, 30 - 3 * i, 3, 4 + 3 * i, i < lit ? TEAL : TRACK, i < lit ? K_BAR : 0);
    char b[8];
    snprintf(b, sizeof b, "%d", v.rssi);
    text(12, 250, 26, b, DIM);
  } else {
    text(12, 208, 26, "WIRED", DIM);
  }
  text(12, 208, 48, "SINCE BOOT", DIM);
  text(16, 208, 61, v.total, TEAL, K_TEXT);
}

static void batteryPage(const UiView &v) {
  text(12, 4, 6, "BATTERY", DIM);
  char b[8];
  snprintf(b, sizeof b, "%d", v.battery < 0 ? 0 : v.battery > 99 ? 99 : v.battery);
  if (v.battery >= 100) snprintf(b, sizeof b, "100");
  bigNumber(4, 24, b, v.rollFrom, v.roll, v.battery);
  text(12, 4 + advance(40, strlen(b)) + 2, 44, "%", DIM);
  const char *src = v.charging ? "CHARGING" : v.onPower ? "ON POWER" : "ON BATTERY";
  text(12, 4, 62, src, v.charging ? TEAL : DIM, v.charging ? K_TEXT : 0);
  rect(96, 24, 74, 30, DIM);
  fill(170, 33, 3, 12, DIM);
  int lit = (v.battery + 5) / 10;
  uint16_t c = v.battery <= 15 && !v.charging ? AMBER : TEAL;
  for (int i = 0; i < 10; i++) fill(99 + 7 * i, 27, 5, 24, i < lit ? c : TRACK, i < lit ? K_BAR : 0);
  if (v.charging) mask(125, 31, 16, 16, BOLT16, WHITE);
  text(12, 96, 62, v.batTime, TEAL, K_TEXT);
  text(12, 186, 22, "HEALTH", DIM);
  textR(16, 272, 19, v.health, TEAL, K_TEXT);
  text(12, 186, 42, "CYCLES", DIM);
  textR(16, 272, 39, v.cycles, TEAL, K_TEXT);
  if (v.temp[0]) {
    text(12, 186, 62, "TEMP", DIM);
    textR(16, 272, 59, v.temp, TEAL, K_TEXT);
  }
}

// the icons, by action: selected (lit), selected but off (mic unmuted), neighbour
static const uint8_t *const IC_ON[A_COUNT] = {IC_AWAKE_ON_36, IC_MIC_ON_36, IC_FOCUS_ON_36, IC_LOCK_ON_36, IC_SCREEN_ON_36,
                                              IC_SNAP_ON_36, IC_THEME_ON_36, IC_EJECT_ON_36, IC_TRASH_ON_36};
static const uint8_t *const IC_OFF24[A_COUNT] = {IC_AWAKE_OFF_24, IC_MIC_OFF_24, IC_FOCUS_OFF_24, IC_LOCK_OFF_24, IC_SCREEN_OFF_24,
                                                 IC_SNAP_OFF_24, IC_THEME_OFF_24, IC_EJECT_OFF_24, IC_TRASH_OFF_24};
static const uint16_t IC_OFF24_C[A_COUNT] = {IC_AWAKE_OFF_24_COLOR, IC_MIC_OFF_24_COLOR, IC_FOCUS_OFF_24_COLOR, IC_LOCK_OFF_24_COLOR,
                                             IC_SCREEN_OFF_24_COLOR, IC_SNAP_OFF_24_COLOR, IC_THEME_OFF_24_COLOR,
                                             IC_EJECT_OFF_24_COLOR, IC_TRASH_OFF_24_COLOR};
static const char *const ACT_NAME[A_COUNT] = {"AWAKE", "MIC", "FOCUS", "LOCK", "SCREEN", "SNAP", "THEME", "EJECT", "TRASH"};

static void controlsPage(const UiView &v) {
  char b[24];
  snprintf(b, sizeof b, "CTRL %02d/%02d", v.action + 1, A_COUNT);
  text(12, 4, 6, b, DIM);
  int a = v.action;
  if (a > 0) mask(2, 24, 32, 32, IC_OFF24[a - 1], IC_OFF24_C[a - 1], TOP, 51);
  if (a + 1 < A_COUNT) mask(100, 24, 32, 32, IC_OFF24[a + 1], IC_OFF24_C[a + 1], TOP, 51);
  if (a + 2 < A_COUNT) mask(138, 24, 32, 32, IC_OFF24[a + 2], IC_OFF24_C[a + 2], TOP, 51);
  bool muted = a == A_MIC && v.actOn[A_MIC];
  uint16_t c = muted ? RED : TEAL;
  if (v.done >= 0 && v.done < DONE_FRAMES) {
    if (mine(TOP))
      for (int j = 0; j < 52; j++)
        for (int i = 0; i < 52; i++) fb[(18 + j) * UI_W + 42 + i] = DONE_STRIP[j * 52 * DONE_FRAMES + v.done * 52 + i];
  } else {
    rect(42, 18, 52, 52, DIM);
    const uint8_t *icon = (a == A_MIC && !muted) ? IC_MIC_OFF_36 : IC_ON[a];
    mask(46, 22, 44, 44, icon, c);
  }
  text(24, 182, 21, ACT_NAME[a], c, K_TEXT);
  const char *state = "", *hint = "";
  bool on = v.actOn[a];
  switch (a) {
    case A_AWAKE: state = on ? "SLEEP:BLOCKED" : "SLEEP:ALLOWED"; hint = on ? "PUSH TO ALLOW" : "PUSH TO BLOCK"; break;
    case A_MIC: state = on ? "MUTE:ON" : "MUTE:OFF"; hint = on ? "PUSH TO UNMUTE" : "PUSH TO MUTE"; break;
    case A_FOCUS: state = on ? "FOCUS:ON" : "FOCUS:OFF"; hint = on ? "PUSH TO END" : "PUSH TO START"; break;
    case A_LOCK: state = "LOCK SCREEN"; hint = "PUSH TO LOCK"; break;
    case A_SCREEN: state = "DISPLAY OFF"; hint = "PUSH TO SLEEP"; break;
    case A_SNAP: state = "SCREENSHOT"; hint = "PUSH TO SNAP"; break;
    case A_THEME: state = on ? "DARK:ON" : "DARK:OFF"; hint = on ? "PUSH FOR LIGHT" : "PUSH FOR DARK"; break;
    case A_EJECT: state = v.drives; hint = "PUSH TO EJECT"; break;
    case A_TRASH: state = v.trashSize; hint = "PUSH TO EMPTY"; break;
  }
  bool usable = v.allowed[a] && (a != A_FOCUS || v.focusReady);
  if (!v.allowed[a]) { state = "OFF IN HELPER"; hint = "ALLOW IT ON MAC"; }
  else if (a == A_FOCUS && !v.focusReady) { state = "NO SHORTCUTS"; hint = "SEE HELPER"; }
  if (v.note[0]) text(12, 182, 46, v.note, AMBER, K_TEXT);
  else text(12, 182, 46, state, muted ? RED : DIM, muted ? K_TEXT : 0);
  text(12, 182, 62, hint, usable ? TEAL : DIM, usable ? K_TEXT : 0);
}

static void confirmPage(const UiView &v) {
  text(12, 4, 6, "CTRL 09/09", DIM);
  rect(4, 20, 48, 52, AMBER, K_BAR);
  mask(6, 24, 44, 44, IC_TRASH_ON_36, AMBER);
  text(24, 60, 27, "EMPTY TRASH?", AMBER, K_TEXT);
  char b[40];
  snprintf(b, sizeof b, "%s \xC2\xB7 CANNOT UNDO", v.trashSize);
  text(12, 60, 50, b, DIM);
  text(12, 60, 64, "PUSH AGAIN = EMPTY", AMBER, K_TEXT);
  textR(12, 272, 64, "FLICK = BACK", DIM);
}

static void alertPage(const UiView &v) {
  uint16_t c = v.alertKind == AL_MEM ? RED : AMBER;
  fill(0, 0, UI_W, 2, c, K_BAR);
  fill(0, 74, UI_W, 2, c, K_BAR);
  text(12, 4, 8, "ALERT", c, K_TEXT);
  rect(4, 22, 46, 46, c, K_BAR);
  const uint8_t *icon = v.alertKind == AL_DISK ? ALI_DISK : v.alertKind == AL_BAT ? ALI_BATTERY
                       : v.alertKind == AL_BACKUP ? ALI_BACKUP : ALI_MEMORY;
  mask(5, 23, 44, 44, icon, c);
  text(24, 58, 27, v.alertBig, c, K_TEXT);
  text(12, 58, 50, v.alertSub, TEAL, K_TEXT);
  text(12, 58, 63, "PUSH TO DISMISS", DIM);
}

static void firstPage(const UiView &v) {
  (void)v;
  fill(0, 0, 76, 76, WHITE, TOP);
  if (mine(TOP)) {
    int off = (76 - HELPER_QR_N * 2) / 2;
    for (int y = 0; y < HELPER_QR_N; y++)
      for (int x = 0; x < HELPER_QR_N; x++)
        if (HELPER_QR[y * HELPER_QR_N + x]) fill(off + 2 * x, off + 2 * y, 2, 2, BLACK, TOP);
  }
  text(12, 84, 6, "HELLO", DIM);
  text(16, 84, 25, "GET THE HELPER", TEAL, K_TEXT);
  text(12, 84, 44, "SCAN, OR ON GITHUB:", DIM);
  text(12, 84, 60, "ESP32-S3-JOGDECK", TEAL, K_TEXT);
}

static void pairPage(const UiView &v) {
  text(12, 4, 6, v.repair ? "PAIR A NEW MAC" : "PAIR WITH MAC", DIM);
  const char *st = !v.code[0] ? "WAITING" : v.pairPressed ? "CONFIRM ON MAC" : "CHECK";
  textR(12, 280, 6, st, AMBER, K_TEXT);
  for (int i = 0; i < 4; i++) {
    rect(6 + 46 * i, 22, 38, 50, TRACK);
    char d[2] = {v.code[0] ? v.code[i] : (char)0, 0};
    if (d[0]) text(40, 14 + 46 * i, 36, d, TEAL, K_DIGITS, true);
    else text(40, 14 + 46 * i, 36, "8", TRACK);
  }
  if (!v.code[0]) {
    text(12, 194, 32, "OPEN JOGDECK", DIM);
    text(12, 194, 46, "HELPER ON", DIM);
    text(12, 194, 60, v.repair ? "MAC  HOLD=BACK" : "YOUR MAC", TEAL, K_TEXT);
  } else if (!v.pairPressed) {
    text(12, 194, 32, "SAME CODE", DIM);
    text(12, 194, 46, "ON MAC?", DIM);
    text(12, 194, 60, "PUSH = YES", TEAL, K_TEXT);
  } else {
    text(12, 194, 32, "CHECK THE", DIM);
    text(12, 194, 46, "SAME CODE", DIM);
    text(12, 194, 60, "ON MAC", TEAL, K_TEXT);
  }
}

static void asleepPage(const UiView &v) {
  text(12, 4, 6, v.mac, DIM);
  textR(12, 280, 6, "MAC ASLEEP", DIM);
  char b[8];
  if (v.haveTime) snprintf(b, sizeof b, "%02d:%02d", v.hh, v.mm); else snprintf(b, sizeof b, "--:--");
  text(48, 4, 32, b, DIM, 0, true);
  if (v.haveTime) {
    text(16, 142, 35, v.weekday, DIM);
    text(16, 142, 55, v.date, DIM);
  }
}

static void menuPage(const UiView &v) {
  text(12, 4, 6, "MENU", DIM);
  textR(12, 272, 6, "HOLD = EXIT", DIM);
  for (int k = -1; k <= 1; k++) {
    int i = v.sel + k;
    if (i < 0 || i >= v.itemCount) continue;
    const char *val = v.values[i] ? v.values[i] : "";
    if (k == 0) {
      rect(2, 38, 272, 17, DIM);
      fill(275, 38, 3, 17, TEAL, K_BAR);
      text(16, 8, 41, v.items[i], TEAL, K_TEXT);
      if (i == 0 && !strcmp(v.items[0], "BRIGHTNESS")) {   // a bar instead of the number
        int lit = (v.brightness + 5) / 10;
        for (int s = 0; s < 10; s++) fill(200 + 6 * s, 42, 4, 9, s < lit ? TEAL : TRACK, s < lit ? K_BAR : 0);
      } else {
        textR(16, 268, 41, val, TEAL, K_TEXT);
      }
    } else {
      int y = k < 0 ? 23 : 59;
      text(16, 8, y, v.items[i], DIM);
      textR(12, 268, y + 3, val, DIM);
    }
  }
}

static void messagePage(const UiView &v) {
  text(12, 4, 6, "MACDECK", DIM);
  text(24, 4, 25, v.msgTitle, TEAL, K_TEXT);
  text(12, 4, 50, v.msgLine1, DIM);
  text(12, 4, 64, v.msgLine2, DIM);
}

static void screen(const UiView &v) {
  if (pass == P_BASE) memcpy(fb, BG, sizeof BG);
  switch (v.screen) {
    case UI_OVERVIEW: overview(v); break;
    case UI_CPU: cpuPage(v); break;
    case UI_MEMORY: memoryPage(v); break;
    case UI_DISK: diskPage(v); break;
    case UI_NETWORK: networkPage(v); break;
    case UI_BATTERY: batteryPage(v); break;
    case UI_CONTROLS: controlsPage(v); break;
    case UI_CPU_TOP: topPage(v, "CPU \xC2\xB7 TOP 3"); break;
    case UI_MEM_TOP: topPage(v, "MEMORY \xC2\xB7 TOP 3"); break;
    case UI_CONFIRM: confirmPage(v); break;
    case UI_ALERT: alertPage(v); return;
    case UI_FIRST: firstPage(v); return;
    case UI_PAIR: pairPage(v); return;
    case UI_ASLEEP: asleepPage(v); return;
    case UI_MENU: menuPage(v); return;
    case UI_MESSAGE: messagePage(v); return;
  }
  ticks(v);
  status(v);
}

void uiDraw(uint16_t *out, const UiView &v) {
  fb = out;
  if (!uiBegin()) {                       // no glow layer: draw without it
    pass = P_BASE; screen(v);
    pass = P_TOP; screen(v);
    return;
  }
  uint32_t t[6];
  t[0] = uiMicros();
  memset(glow, 0, GW * GH * 4 * sizeof(uint16_t));
  gx0 = gy0 = 9999; gx1 = gy1 = -1;
  t[1] = uiMicros();
  pass = P_GLOW; screen(v);
  t[2] = uiMicros();
  pass = P_BASE; screen(v);
  t[3] = uiMicros();
  glowApply();
  t[4] = uiMicros();
  pass = P_TOP; screen(v);
  t[5] = uiMicros();
  for (int i = 0; i < 5; i++) uiTimes[i] = t[i + 1] - t[i];
}
