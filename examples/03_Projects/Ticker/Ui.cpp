// Ui.cpp - the Terminal Grid look (design direction B), drawn pixel by pixel.
#include "Ui.h"
#include "Assets.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

// ── Colours (already exact in RGB565) ─────────────────────────────────────────
static constexpr uint16_t rgb(uint32_t hex) {
  return (uint16_t)((((hex >> 16) & 0xF8) << 8) | (((hex >> 8) & 0xFC) << 3) | ((hex & 0xFF) >> 3));
}
static const uint16_t BG = rgb(0x000808), RULE = rgb(0x182831), TEXT = rgb(0xEFF3FF), MUTE = rgb(0x94A2AD),
                      DIM = rgb(0x5A6D7B), AMBER = rgb(0xFF9E18), CYAN = rgb(0x5ACBFF), GREEN = rgb(0x00D36B),
                      RED = rgb(0xFF3C39), INK = rgb(0x001008), GREENBG = rgb(0x002C18), REDBG = rgb(0x291010),
                      WHITE = 0xFFFF, BLACK = 0x0000;
static const uint16_t FLASH_GREEN[4] = {rgb(0x00D36B), rgb(0x008242), rgb(0x004521), rgb(0x000808)};
static const uint16_t FLASH_RED[4] = {rgb(0xFF3C39), rgb(0x9C2421), rgb(0x4A1810), rgb(0x000808)};

// ── Drawing ───────────────────────────────────────────────────────────────────
static uint16_t *fb;
static int clipX0 = 0, clipX1 = SW;  // drawing is kept inside these columns

static inline void px(int x, int y, uint16_t c) {
  if (x >= clipX0 && x < clipX1 && y >= 0 && y < SH) fb[y * SW + x] = c;
}
static inline uint16_t mix(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a == 255) return fg;
  if (a == 0) return bg;
  uint32_t r = ((fg >> 11) * a + (bg >> 11) * (255 - a)) / 255;
  uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (255 - a)) / 255;
  uint32_t b = ((fg & 31) * a + (bg & 31) * (255 - a)) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}
static inline void blend(int x, int y, uint16_t c, uint8_t a) {
  if (x >= clipX0 && x < clipX1 && y >= 0 && y < SH) fb[y * SW + x] = mix(fb[y * SW + x], c, a);
}
static void fill(int x, int y, int w, int h, uint16_t c) {
  int x0 = x < clipX0 ? clipX0 : x, x1 = x + w > clipX1 ? clipX1 : x + w;
  int y0 = y < 0 ? 0 : y, y1 = y + h > SH ? SH : y + h;
  for (int yy = y0; yy < y1; yy++)
    for (int xx = x0; xx < x1; xx++) fb[yy * SW + xx] = c;
}

static const TGlyph *glyph(const TFont &f, char ch) {
  const char *p = strchr(f.chars, ch);
  if (!p || !ch) p = strchr(f.chars, '?');
  if (!p) return nullptr;
  return &f.glyphs[p - f.chars];
}
// Width in pixels; spacing is extra pixels per character (the design uses -1)
static int textWidth(const TFont &f, const char *s, int spacing = 0) {
  int w16 = 0, n = 0;
  for (; *s; s++, n++) {
    const TGlyph *g = glyph(f, *s);
    if (g) w16 += g->adv16;
  }
  return (w16 + 8) / 16 + (n > 0 ? (n - 1) * spacing : 0);
}
// Draw s with its line box's top-left at (x, top). Returns the width.
static int text(const TFont &f, const char *s, int x, int top, uint16_t c, int spacing = 0) {
  int x16 = x * 16, base = top + f.base;
  const char *s0 = s;
  for (; *s; s++) {
    const TGlyph *g = glyph(f, *s);
    if (!g) continue;
    int gx = (x16 + 8) / 16 + g->x, gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int yy = 0; yy < g->h; yy++)
      for (int xx = 0; xx < g->w; xx++) {
        uint8_t a = b[yy * g->w + xx];
        if (a) blend(gx + xx, gy + yy, c, a);
      }
    x16 += g->adv16 + spacing * 16;
  }
  return textWidth(f, s0, spacing);
}
static int textRight(const TFont &f, const char *s, int right, int top, uint16_t c, int spacing = 0) {
  int w = textWidth(f, s, spacing);
  text(f, s, right - w, top, c, spacing);
  return w;
}
// Text turned a quarter turn clockwise: it reads from top to bottom, and its
// line box (f.line wide) has its top-right corner at (x + f.line, y).
static void textDown(const TFont &f, const char *s, int x, int y, uint16_t c) {
  int y16 = y * 16;
  for (; *s; s++) {
    const TGlyph *g = glyph(f, *s);
    if (!g) continue;
    int gx = (y16 + 8) / 16 + g->x, gy = f.base + g->y;  // in the unturned line box
    const uint8_t *b = f.bits + g->at;
    for (int yy = 0; yy < g->h; yy++)
      for (int xx = 0; xx < g->w; xx++) {
        uint8_t a = b[yy * g->w + xx];
        if (a) blend(x + f.line - 1 - (gy + yy), gx + xx, c, a);
      }
    y16 += g->adv16;
  }
}
static void icon(const TIcon &ic, int frame, int x, int y) {
  int stride = ic.w * ic.frames;
  for (int yy = 0; yy < ic.h; yy++)
    for (int xx = 0; xx < ic.w; xx++) {
      int i = yy * stride + frame * ic.w + xx;
      if (ic.alpha[i]) blend(x + xx, y + yy, ic.rgb[i], ic.alpha[i]);
    }
}
// A 2-pixel line from (x0, y0) to (x1, y1); dashed: 3 on, 2 off (by column)
static void line2(int x0, int y0, int x1, int y1, uint16_t c, bool dashed) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  int step = 0;
  while (true) {
    if (!dashed || (step % 5) < 3) {
      px(x0, y0, c); px(x0 + 1, y0, c); px(x0, y0 + 1, c); px(x0 + 1, y0 + 1, c);
    }
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; step++; }
    if (e2 <= dx) { err += dx; y0 += sy; if (e2 < dy) step++; }
  }
}

// ── Numbers ───────────────────────────────────────────────────────────────────
static int decimalsFor(double v) {
  v = fabs(v);
  if (v >= 10000) return 0;
  if (v >= 1000) return 1;
  if (v >= 10) return 2;
  if (v >= 1) return 3;
  return 5;
}
// v with `dec` decimals and thousands commas
static void withCommas(double v, int dec, char *out, int n) {
  char raw[40];
  snprintf(raw, sizeof raw, "%.*f", dec, fabs(v));
  char *dot = strchr(raw, '.');
  int intLen = dot ? (int)(dot - raw) : (int)strlen(raw);
  char res[48];
  int k = 0;
  if (v < 0) res[k++] = '-';
  for (int i = 0; i < intLen; i++) {
    res[k++] = raw[i];
    int left = intLen - 1 - i;
    if (left > 0 && left % 3 == 0) res[k++] = ',';
  }
  if (dot) { strcpy(res + k, dot); k += strlen(dot); }
  res[k] = 0;
  snprintf(out, n, "%s", res);
}

void formatPrice(double v, char *out, int n) {
  double a = fabs(v);
  if (a >= 1e9) snprintf(out, n, "%.*fB", a >= 1e11 ? 1 : (a >= 1e10 ? 2 : 3), v / 1e9);
  else if (a >= 1e6) snprintf(out, n, "%.*fM", a >= 1e8 ? 1 : (a >= 1e7 ? 2 : 3), v / 1e6);
  else if (a > 0 && a < 0.001) {  // very small coins: 1.234e-5
    int e = (int)floor(log10(a));
    snprintf(out, n, "%.2fe%d", v / pow(10, e), e);
  } else withCommas(v, decimalsFor(v), out, n);
}
void formatChange(double v, double ref, char *out, int n) {
  char body[32];
  double a = fabs(ref);
  if (a >= 1e6 || (a > 0 && a < 0.001)) formatPrice(fabs(v), body, sizeof body);
  else withCommas(fabs(v), decimalsFor(ref), body, sizeof body);
  snprintf(out, n, "%c%s", v < 0 ? '-' : '+', body);
}
void formatPct(double v, char *out, int n) {
  double a = fabs(v);
  snprintf(out, n, "%c%.*f%%", v < 0 ? '-' : '+', a >= 100 ? 0 : (a >= 10 ? 1 : 2), a);
}

// ── Shared pieces ─────────────────────────────────────────────────────────────
static uint16_t upColour(const View &v) { return v.redUp ? RED : GREEN; }
static uint16_t downColour(const View &v) { return v.redUp ? GREEN : RED; }
static uint16_t moveColour(const View &v, double change) { return change < 0 ? downColour(v) : upColour(v); }
static uint16_t moveBg(const View &v, double change) {
  bool green = (change < 0) == v.redUp;
  return green ? GREENBG : REDBG;
}
static const uint16_t *flashTable(const View &v, int dir) {
  bool green = (dir > 0) != v.redUp;
  return green ? FLASH_GREEN : FLASH_RED;
}
static bool isBig(const Item &it, const View &v) {
  return it.has && !it.closed && v.bigPct > 0 && fabs(it.pct) >= v.bigPct;
}
// The flash frame (0-3) of this item now, or -1
static int flashFrame(const View &v, int i) {
  if (!v.flashDir[i]) return -1;
  uint32_t t = v.now - v.flashAt[i];
  return t < 400 ? (int)(t / 100) : -1;
}

static void topScan(const View &v, int width) {
  // updating: a 2 px line with a cyan piece moving across in 1.2 s
  fill(0, 0, width, 2, RULE);
  int x = (int)(((v.now - v.updatingSince) % 1200) * (width - 40) / 1200);
  fill(x, 0, 40, 2, CYAN);
}

static void rightRail(const View &v) {
  fill(262, 0, 22, 76, BG);
  fill(262, 0, 1, 76, RULE);
  if (v.updating) icon(ICON_SPINNER, (v.now / 120) % 4, 267, 3);
  else icon(v.online && !v.failed ? ICON_WIFI : ICON_WIFI_OFF, 0, 267, 4);
  textDown(FONT_12, v.clock, 267, 22, CYAN);
  icon(ICON_BATTERY, v.batteryBars < 0 ? 0 : (v.batteryBars > 3 ? 3 : v.batteryBars), 266, 64);
}

static void hhmm(int64_t t, char *out, int n) {
  if (t <= 0) { snprintf(out, n, "--:--"); return; }
  time_t tt = (time_t)t;
  struct tm tm;
  localtime_r(&tt, &tm);
  snprintf(out, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

// ── Ticker ────────────────────────────────────────────────────────────────────
static void priceText(const Item &it, char *out, int n) {
  if (it.has) formatPrice(it.price, out, n);
  else snprintf(out, n, "----");
}

int uiCellWidth(const Item &it, const View &v) {
  char p[24], pc[16];
  priceText(it, p, sizeof p);
  if (!it.has) snprintf(pc, sizeof pc, "%s", it.err[0] ? it.err : "");
  else if (it.closed) snprintf(pc, sizeof pc, "CLOSED");
  else formatPct(it.pct, pc, sizeof pc);
  float a = strlen(p) * 14.6f, b = (strlen(it.sym) + 1 + strlen(pc)) * 7.2f;
  int w = 16 + (int)ceilf(a > b ? a : b);
  if (isBig(it, v)) w += 8;
  return w;
}
int uiStripWidth(const Item *items, int count, const View &v) {
  int w = 0;
  for (int i = 0; i < count; i++) w += uiCellWidth(items[i], v);
  return w;
}
int uiItemAt(const Item *items, int count, const View &v, int x) {
  int total = uiStripWidth(items, count, v);
  if (total <= 0) return 0;
  int at = (int)fmodf(v.scroll + x, (float)total);
  for (int i = 0; i < count; i++) {
    int w = uiCellWidth(items[i], v);
    if (at < w) return i;
    at -= w;
  }
  return 0;
}

static void cell(const Item &it, int idx, int cx, int w, const View &v) {
  bool big = isBig(it, v);
  bool muted = it.closed || v.failed || !it.has;
  uint16_t mc = it.has && !it.closed ? moveColour(v, it.change) : DIM;
  if (big) {
    fill(cx, 0, w - 2, 76, moveBg(v, it.change));
    fill(cx, 0, w - 2, 2, mc);
  }
  fill(cx + w - 2, 0, 2, 76, RULE);
  text(FONT_12, it.sym, cx + 8, 5, AMBER);
  char pc[16];
  if (!it.has) {
    textRight(FONT_12, it.err, cx + w - 10, 5, DIM);
  } else if (it.closed) {
    textRight(FONT_12, "CLOSED", cx + w - 10, 5, DIM);
  } else {
    formatPct(it.pct, pc, sizeof pc);
    if (big) {
      int tw = textWidth(FONT_12, pc);
      fill(cx + w - 10 - tw - 4, 4, tw + 7, 14, mc);
      textRight(FONT_12, pc, cx + w - 10, 5, INK);
    } else {
      textRight(FONT_12, pc, cx + w - 10, 5, mc);
    }
  }
  char p[24];
  priceText(it, p, sizeof p);
  int ff = flashFrame(v, idx);
  uint16_t pcol = muted ? MUTE : TEXT;
  if (ff >= 0 && ff < 3) {
    int pw = textWidth(FONT_26, p, -1);
    fill(cx + 4, 20, pw + 8, 30, flashTable(v, v.flashDir[idx])[ff]);
    if (ff == 0) pcol = INK;
  }
  text(FONT_26, p, cx + 8, 20, pcol, -1);
  fill(cx + 8, 60, w - 18, 4, mc);
}

static void staleBlock(const View &v, bool haveData) {
  fill(0, 0, 92, 76, AMBER);
  char t[24], h[8];
  if (haveData) {
    text(FONT_24, "STALE", 8, 7, INK);
    hhmm(v.lastOk, h, sizeof h);
    snprintf(t, sizeof t, "LAST %s", h);
    text(FONT_12, t, 8, 40, INK);
  } else {
    text(FONT_24, "NO", 8, 7, INK);
    text(FONT_12, "DATA YET", 8, 40, INK);
  }
  if (v.retryIn > 0) snprintf(t, sizeof t, "RETRY %ds", v.retryIn);
  else snprintf(t, sizeof t, "RETRYING");
  text(FONT_12, t, 8, 58, INK);
}

static void drawTicker(const Item *items, int count, const View &v) {
  fill(0, 0, 262, 76, BG);
  clipX0 = 0; clipX1 = 262;
  int total = uiStripWidth(items, count, v);
  bool anyData = false;
  for (int i = 0; i < count; i++) anyData |= items[i].has;
  bool blank = v.failed && !anyData;   // nothing to show behind the message
  if (total > 0 && !blank) {
    int x = -(int)fmodf(v.scroll, (float)total);
    int i = 0;
    while (x < 262) {
      int w = uiCellWidth(items[i], v);
      if (x + w > 0) cell(items[i], i, x, w, v);
      x += w;
      i = (i + 1) % count;
    }
  }
  if (v.failed) {
    staleBlock(v, anyData);
    if (!anyData) {
      text(FONT_12R, "Cannot reach the", 102, 20, DIM);
      text(FONT_12R, "price servers.", 102, 34, DIM);
      text(FONT_12, v.online ? "Check the internet" : "Wi-Fi is down", 102, 52, CYAN);
    }
  }
  if (v.updating) topScan(v, 262);
  clipX0 = 0; clipX1 = SW;
}

// The colour direction hint, after a long press in the ticker (1.5 s)
static void colourHint(const View &v) {
  fill(140, 0, 122, 76, BG);
  fill(140, 0, 1, 76, RULE);
  text(FONT_12, "COLORS", 148, 5, DIM);
  text(FONT_24, v.redUp ? "RED UP" : "GREEN UP", 148, 20, upColour(v));
  fill(148, 54, 52, 14, upColour(v));
  icon(ICON_ARROW_UP, 0, 152, 58);
  text(FONT_12, "UP", 164, 55, INK);
  fill(204, 54, 52, 14, downColour(v));
  icon(ICON_ARROW_DOWN, 0, 208, 58);
  text(FONT_12, "DOWN", 220, 55, INK);
}

// ── Detail ────────────────────────────────────────────────────────────────────
static void nextOpenText(int64_t t, char *out, int n) {
  if (t <= 0) { snprintf(out, n, "CLOSED"); return; }
  static const char *days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  time_t tt = (time_t)t;
  struct tm tm;
  localtime_r(&tt, &tm);
  snprintf(out, n, "%s %02d:%02d", days[tm.tm_wday], tm.tm_hour, tm.tm_min);
}

static void drawDetail(const Item *items, int count, const View &v) {
  fill(0, 0, SW, SH, BG);
  const Item &it = items[v.sel < count ? v.sel : 0];
  bool big = isBig(it, v);
  bool muted = it.closed || v.failed || !it.has;
  uint16_t mc = it.has && !it.closed ? moveColour(v, it.change) : DIM;

  // left column
  if (big) {
    fill(0, 0, 131, 76, moveBg(v, it.change));
    fill(0, 0, 131, 2, mc);
  }
  fill(131, 0, 1, 76, RULE);
  int x = 6 + text(FONT_12, it.sym, 6, 5, AMBER) + 6;
  char tag[24];
  static const char *rangeNames[] = {"24H", "1W", "1M"};
  const char *rn = it.stock && v.range == R_DAY ? "1D" : rangeNames[v.range];
  char h[8];
  if (v.failed && it.has) {
    hhmm(v.lastOk, h, sizeof h);
    snprintf(tag, sizeof tag, "STALE %s", h);
    int tw = textWidth(FONT_12, tag);
    fill(x - 2, 4, tw + 5, 14, AMBER);
    text(FONT_12, tag, x, 5, INK);
  } else if (big) {
    int tw = textWidth(FONT_12, "BIG MOVE");
    fill(x - 2, 4, tw + 5, 14, AMBER);
    text(FONT_12, "BIG MOVE", x, 5, INK);
  } else if (it.closed) {
    text(FONT_12, "CLOSED", x, 5, DIM);
  } else {
    if (it.stock && v.stockEvery > 0) snprintf(tag, sizeof tag, "%s %d MIN", rn, v.stockEvery);
    else snprintf(tag, sizeof tag, "%s %s", rn, it.stock ? "" : v.currency);
    text(FONT_12, tag, x, 5, DIM);
  }

  char p[24];
  priceText(it, p, sizeof p);
  int ff = flashFrame(v, v.sel);
  uint16_t pcol = muted ? MUTE : TEXT;
  if (ff >= 0 && ff < 3) {
    fill(4, 22, 124, 32, flashTable(v, v.flashDir[v.sel])[ff]);
    if (ff == 0) pcol = INK;
  }
  text(FONT_28, p, 6, 22, pcol, -1);

  char pc[16], ch[24];
  if (!it.has) {
    text(FONT_12R, it.err[0] ? it.err : "WAITING", 6, 59, DIM);
  } else if (it.closed) {
    formatPct(it.pct, pc, sizeof pc);
    int w = text(FONT_12R, pc, 6, 59, DIM);
    nextOpenText(it.nextOpen, ch, sizeof ch);
    if (strcmp(ch, "CLOSED")) text(FONT_12R, ch, 6 + w + 7, 59, DIM);
  } else {
    formatPct(it.pct, pc, sizeof pc);
    int tw = textWidth(FONT_12, pc);
    fill(6, 58, tw + 22, 14, mc);
    icon(it.change < 0 ? ICON_ARROW_DOWN : ICON_ARROW_UP, 0, 10, 62);
    text(FONT_12, pc, 22, 59, INK);
    formatChange(it.change, it.price, ch, sizeof ch);
    text(FONT_12R, ch, 6 + tw + 22 + 5, 59, MUTE);
  }

  // the chart
  for (int gy = 19; gy < 76; gy += 19) fill(132, gy, 130, 1, RULE);
  const Chart &c = it.chart[v.range];
  if (c.n >= 2) {
    char hl[24], num[20];
    formatPrice(c.hi, num, sizeof num);
    snprintf(hl, sizeof hl, "H %s", num);
    text(FONT_12R, hl, 136, 3, DIM);
    formatPrice(c.lo, num, sizeof num);
    snprintf(hl, sizeof hl, "L %s", num);
    text(FONT_12R, hl, 136, 63, DIM);
    float span = c.hi - c.lo;
    if (span <= 0) span = 1;
    int lx = 0, ly = 0;
    uint16_t lc = it.closed ? DIM : CYAN;
    for (int i = 0; i < c.n; i++) {
      int xx = 136 + (int)lroundf(i * 118.0f / (c.n - 1));
      int yy = 16 + (int)lroundf((c.hi - c.pts[i]) * 42.0f / span);
      if (i) line2(lx, ly, xx, yy, lc, it.closed);
      lx = xx; ly = yy;
    }
    fill(lx - 1, ly - 1, 4, 4, TEXT);
  } else {
    const char *msg = c.failed ? (c.why[0] ? c.why : "NO CHART") : (v.chartSlow ? "NO CHART" : "LOADING");
    bool failed = c.failed;
    if (!it.has && it.err[0]) {          // no price, so no chart either: say why
      failed = true;
      msg = !strcmp(it.err, "NEED KEY") ? "NEEDS API KEY" : (!strcmp(it.err, "LIMIT") ? "RATE LIMIT" : it.err);
    }
    bool limit = failed && !strcmp(msg, "RATE LIMIT");
    fill(132, 20, 130, 36, BG);          // a quiet band for the message
    text(FONT_12, msg, 132 + (130 - textWidth(FONT_12, msg)) / 2, 22, failed ? AMBER : DIM);
    const char *sub = !failed && !v.chartSlow ? "" :
                      limit ? "RETRY IN 1 MIN" :
                      !strcmp(msg, "NEEDS API KEY") ? "SEE SETTINGS PAGE" : "RETRY SOON";
    text(FONT_12R, sub, 132 + (130 - textWidth(FONT_12R, sub)) / 2, 41, DIM);
  }

  // D / W / M, next to the wheel
  fill(262, 0, 1, 76, RULE);
  static const char *dwm[] = {"D", "W", "M"};
  for (int i = 0; i < 3; i++) {
    int y = 1 + 25 * i;
    bool on = i == v.range;
    if (on) fill(263, y, 21, 24, CYAN);
    text(FONT_12, dwm[i], 263 + (21 - textWidth(FONT_12, dwm[i])) / 2, y + 6, on ? BG : DIM);
  }
  if (v.updating) topScan(v, 131);
}

// ── Setup and messages ────────────────────────────────────────────────────────
static void drawSetup(const View &v) {
  fill(0, 0, SW, SH, BG);
  fill(1, 1, 74, 74, WHITE);
  if (v.qr && v.qrSize > 0) {
    int m = 66 / v.qrSize;                 // module size: 3 px for 21 modules
    if (m < 1) m = 1;
    int off = 1 + (74 - m * v.qrSize) / 2;
    for (int y = 0; y < v.qrSize; y++)
      for (int x = 0; x < v.qrSize; x++)
        if (v.qr[y * v.qrSize + x]) fill(off + x * m, off + y * m, m, m, BLACK);
  }
  fill(81, 4, 2, 68, AMBER);
  text(FONT_24, "SET UP WI-FI", 90, 12, TEXT);
  text(FONT_12R, v.line1, 90, 46, DIM);
  text(FONT_12, v.line2, 90, 60, CYAN);
  icon(ICON_WIFI_OFF, 0, 267, 4);
}

// A title with two lines under it, the setup screen's layout without the code
static void drawMessage(const View &v, const char *title, const char *l1, const char *l2) {
  fill(0, 0, 262, 76, BG);
  fill(6, 4, 2, 68, AMBER);
  text(FONT_24, title, 16, 12, TEXT);
  text(FONT_12R, l1, 16, 46, DIM);
  text(FONT_12, l2, 16, 60, CYAN);
  rightRail(v);
}

// Hold in the ticker: a short menu, its rows next to the wheel
static void drawMenu(const View &v) {
  fill(0, 0, SW, SH, BG);
  fill(6, 4, 2, 68, AMBER);
  text(FONT_24, "MENU", 16, 12, TEXT);
  text(FONT_12R, "Up/down: pick", 16, 46, DIM);
  text(FONT_12R, "Press: choose", 16, 60, DIM);
  fill(131, 0, 1, 76, RULE);
  const char *rows[3] = {"SETTINGS PAGE", v.redUp ? "COLORS: RED UP" : "COLORS: GREEN UP", "BACK"};
  for (int i = 0; i < 3; i++) {
    int y = 1 + 25 * i;
    bool on = i == v.menuSel;
    if (on) fill(132, y, 152, 24, CYAN);
    else if (i) fill(132, y - 1, 152, 1, RULE);
    text(FONT_12, rows[i], 142, y + 6, on ? BG : (i == 1 ? (v.redUp ? RED : GREEN) : TEXT));
  }
}

// Where the settings page is: the code to scan, the address and the name
static void drawInfo(const View &v) {
  fill(0, 0, SW, SH, BG);
  fill(1, 1, 74, 74, WHITE);             // the code is drawn on top by the sketch
  fill(81, 4, 2, 68, AMBER);
  text(FONT_12, v.infoTitle, 90, 4, AMBER);
  if (v.ip[0]) {
    int sp = textWidth(FONT_24, v.ip, -1) <= 190 ? -1 : -2;   // a long address sits closer
    text(FONT_24, v.ip, 90, 19, TEXT, sp);
    text(FONT_12R, "or", 90, 48, DIM);
    text(FONT_12, "jogdeck.local", 90 + textWidth(FONT_12R, "or "), 48, CYAN);
  } else {
    text(FONT_24, "NO WI-FI", 90, 19, TEXT);
    text(FONT_12R, "Hold in at power-on", 90, 48, DIM);
  }
  char l[48];
  if (v.ip[0] && v.wifi[0]) snprintf(l, sizeof l, "Wi-Fi: %.19s", v.wifi);
  else snprintf(l, sizeof l, "Press: back");
  text(FONT_12R, l, 90, 62, DIM);
}

void uiDraw(uint16_t *frame, const Item *items, int count, const View &v) {
  fb = frame;
  clipX0 = 0; clipX1 = SW;
  char l[40];
  switch (v.screen) {
    case S_SETUP: drawSetup(v); break;
    case S_JOINING: drawMessage(v, "JOINING WI-FI", "To pick another network, hold", "the wheel in while it starts"); break;
    case S_EMPTY: drawMessage(v, "NO SYMBOLS", "Add them on the settings page:", v.address); break;
    case S_LOADING:
      snprintf(l, sizeof l, "Fetching %d symbol%s", v.symbols, v.symbols == 1 ? "" : "s");
      drawMessage(v, "LOADING PRICES", l, v.address);
      if (v.updating) topScan(v, 262);
      break;
    case S_DETAIL: drawDetail(items, count, v); break;
    case S_MENU: drawMenu(v); break;
    case S_INFO: drawInfo(v); break;
    default:
      drawTicker(items, count, v);
      rightRail(v);
      if ((int32_t)(v.hintUntil - v.now) > 0) colourHint(v);
      break;
  }
}
