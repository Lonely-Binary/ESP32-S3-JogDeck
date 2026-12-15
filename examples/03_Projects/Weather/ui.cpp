// ui.cpp - the screens of Weather. Every position, colour and font size comes
// from the design (direction B "Pixel Instrument"); see the comments for the
// few screens the design did not draw.
#include "ui.h"
#ifdef UI_FONTS_FILE           // the preview tries other fonts
#include UI_FONTS_FILE
#else
#include "fonts.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ── Colours ──────────────────────────────────────────────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
struct Pal { uint16_t bg, amb, amb2, dim, off, cy, cyd, cyoff, wht, err, cloud, cloud2, bolt; };
static const Pal DAY   = { C(0x000000), C(0xFFB000), C(0xC88400), C(0x6A4600), C(0x241800), C(0x3FD2FF), C(0x1A6F8A),
                           C(0x0A232B), C(0xFFF2D6), C(0xFF5A3C), C(0xD89200), C(0x8A5C00), C(0xFFE040) };
static const Pal NIGHT = { C(0x000000), C(0xE09000), C(0xA86E00), C(0x553800), C(0x1C1300), C(0x2FB4DC), C(0x145A70),
                           C(0x081C22), C(0xD8CCB4), C(0xE0503A), C(0x9A6800), C(0x5E3F00), C(0xF0D030) };
static const uint16_t WHITE = C(0xFFFFFF), BLACK = 0;

// ── Pixels ───────────────────────────────────────────────────────────────────
static uint16_t *FB;

static void rect(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > UI_W) w = UI_W - x;
  if (y + h > UI_H) h = UI_H - y;
  if (w <= 0 || h <= 0) return;
  for (int j = 0; j < h; j++) {
    uint16_t *p = FB + (y + j) * UI_W + x;
    for (int i = 0; i < w; i++) p[i] = c;
  }
}

static inline uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a) {
  if (a == 255) return fg;
  if (a == 0) return bg;
  int r0 = bg >> 11, g0 = (bg >> 5) & 63, b0 = bg & 31;
  int r1 = fg >> 11, g1 = (fg >> 5) & 63, b1 = fg & 31;
  int r = r0 + ((r1 - r0) * a + 127) / 255;
  int g = g0 + ((g1 - g0) * a + 127) / 255;
  int b = b0 + ((b1 - b0) * a + 127) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

// ── Text ─────────────────────────────────────────────────────────────────────
enum Font : uint8_t { F_BIG, F_MID, F_HI, F_SM };
enum Align : uint8_t { LEFT, CENTER, RIGHT };

static const UiGlyph *glyph(const UiFont &f, uint16_t cp) {
  for (int i = 0; i < f.count; i++) if (f.g[i].cp == cp) return &f.g[i];
  return nullptr;
}
// The text is UTF-8; only ASCII and the degree sign are drawn.
static uint16_t nextCp(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint16_t cp = ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F); return cp; }
  while ((*s & 0xC0) == 0x80) s++;
  return '?';
}
static int width16(const UiFont &f, const char *s) {
  int w = 0;
  while (*s) { const UiGlyph *g = glyph(f, nextCp(s)); if (g) w += g->adv16; }
  return w;
}
static const UiFont &fontOf(Font f, int smPx) {
  switch (f) {
    case F_BIG: return FONT_BIG;
    case F_MID: return FONT_MID;
    case F_HI:  return FONT_HI;
    default:    return smPx >= 16 ? FONT_SM16 : smPx == 15 ? FONT_SM15 : smPx == 14 ? FONT_SM14 : FONT_SM13;
  }
}

// Draw s with its baseline at y. Small text that is wider than maxW steps
// down to 15, 14 and 13 px, as in the design; anything still too wide loses
// letters at the end. Returns the width drawn.
static int txt(const char *s, int x, int y, Font font, uint16_t color, Align align = LEFT, int maxW = 0) {
  const UiFont *f = &fontOf(font, 16);
  int w16 = width16(*f, s);
  if (maxW && w16 > maxW * 16 && font == F_SM) {
    for (int px = 15; px >= 13; px--) { f = &fontOf(font, px); w16 = width16(*f, s); if (w16 <= maxW * 16) break; }
  }
  if (maxW && w16 > maxW * 16 && font == F_MID) { f = &FONT_MID2; w16 = width16(*f, s); }
  char cut[64];
  if (maxW && w16 > maxW * 16) {               // still too wide: cut it short
    strncpy(cut, s, sizeof cut - 1); cut[sizeof cut - 1] = 0;
    int n = strlen(cut);
    while (n > 0 && width16(*f, cut) > maxW * 16) cut[--n] = 0;
    s = cut; w16 = width16(*f, s);
  }
  int w = (w16 + 8) >> 4;
  int left = align == RIGHT ? x - w : align == CENTER ? x - w / 2 : x;
  int pen = left * 16;
  while (*s) {
    const UiGlyph *g = glyph(*f, nextCp(s));
    if (!g) continue;
    int gx = ((pen + 8) >> 4) + g->x, gy = y + g->y;
    const uint8_t *bits = f->bits + g->at;
    for (int j = 0; j < g->h; j++) {
      int py = gy + j;
      if (py < 0 || py >= UI_H) continue;
      for (int i = 0; i < g->w; i++) {
        int px = gx + i;
        if (px < 0 || px >= UI_W) continue;
        uint8_t a = bits[j * g->w + i];
        if (a) { uint16_t *p = FB + py * UI_W + px; *p = blend(*p, color, a); }
      }
    }
    pen += g->adv16;
  }
  return w;
}

// ── Icons: 10 x 10 cells, 4 px a cell (40 x 40) or 2 px (20 x 20) ────────────
static const char *SUN[]   = {"....rr....", ".d......d.", "...aaaa...", "..aaaaaa..", "r.aaaaaa.r",
                              "r.aaaaaa.r", "..aaaaaa..", "...aaaa...", ".d......d.", "....rr...."};
static const char *MOON[]  = {"...aaa....", ".aaa......", ".aa.......", "aaa.....s.", "aaa.......",
                              "aaa.......", ".aaa...s..", ".aaaa.....", "..aaaaaa..", "....aa...."};
static const char *CLOUD[] = {"...cccc...", "..cccccc..", ".ccccccccc", "cccccccccc", "cccccccccc", ".cccccccc."};
static const char *SSUN[]  = {".aaa.", "aaaaa", "aaaaa", ".aaa."};
static const char *SMOON[] = {".aa", "a..", "a..", ".aa"};
static const char *FOG[]   = {"dddddddd..", "..dddddddd", ".ddddddd..", "...ddddddd"};

struct Anim { uint8_t frames; uint16_t ms; };
static Anim animOf(uint8_t cond, bool night) {
  switch (cond) {
    case C_CLEAR:    return night ? Anim{2, 700} : Anim{2, 500};
    case C_PARTLY:   return {4, 300};
    case C_OVERCAST: return {4, 400};
    case C_FOG:      return {4, 250};
    case C_DRIZZLE:  return {4, 150};
    case C_RAIN:     return {4, 100};
    case C_THUNDER:  return {6, 120};
    case C_SNOW:     return {4, 200};
    default:         return {4, 150};    // sleet
  }
}

struct Cells {
  int ox, oy, cell;
  void put(int x, int y, uint16_t c) const { rect(ox + x * cell, oy + y * cell, cell, cell, c); }
  // map: pairs of letter and colour, ended by 0
  void grid(const char **rows, int n, int dx, int dy, const char *keys, const uint16_t *cols) const {
    for (int y = 0; y < n; y++)
      for (int x = 0; rows[y][x]; x++) {
        const char *k = strchr(keys, rows[y][x]);
        if (k && rows[y][x] != '.') put(dx + x, dy + y, cols[k - keys]);
      }
  }
};

static void icon(uint8_t type, bool night, int frame, int x, int y, int cell, const Pal &P) {
  Cells c{x, y, cell};
  int f = frame % animOf(type, night).frames;
  uint16_t cloud = night ? P.cloud2 : P.cloud;
  auto shiftCloud = [&](int rowsY, int dx) { c.grid(CLOUD, 6, dx, rowsY, "c", &cloud); };
  static const int wob[4] = {0, 1, 1, 0};

  if (type == C_CLEAR) {
    if (!night) {
      bool on = f % 2 == 0;
      uint16_t cols[3] = {P.amb, on ? P.amb : P.dim, on ? P.dim : P.amb};
      c.grid(SUN, 10, 0, 0, "ard", cols);
    } else {
      uint16_t cols[2] = {P.amb, (uint16_t)(f % 2 ? P.dim : P.wht)};
      c.grid(MOON, 10, 0, 0, "as", cols);
    }
  } else if (type == C_PARTLY) {
    if (!night) c.grid(SSUN, 4, 0, 0, "a", &P.amb); else c.grid(SMOON, 4, 1, 0, "a", &P.amb);
    shiftCloud(4, wob[f % 4]);
  } else if (type == C_OVERCAST) {
    static const int back[4] = {0, 0, 1, 1};
    c.grid(CLOUD, 6, back[f % 4], 0, "c", &P.cloud2);
    shiftCloud(4, wob[(f + 1) % 4]);
    if (night) c.grid(SMOON, 4, 7, 0, "a", &P.dim);
  } else if (type == C_FOG) {
    for (int i = 0; i < 4; i++) {
      int s = (f + i) % 2;
      uint16_t col = i % 2 ? P.cloud2 : P.cloud;
      c.grid(&FOG[i], 1, s, 1 + i * 2 + (i > 1 ? 1 : 0), "d", &col);
    }
    if (night) c.grid(SMOON, 4, 7, 0, "a", &P.dim);
  } else {
    shiftCloud(0, 0);
    if (night) c.put(9, 0, P.dim);
    auto dropY = [&](int y0) { return 6 + ((y0 - 6 + f) % 4); };
    if (type == C_DRIZZLE) {
      static const int8_t d[][2] = {{2, 6}, {6, 8}};
      for (auto &p : d) c.put(p[0], dropY(p[1]), P.cy);
    } else if (type == C_RAIN) {
      static const int8_t d[][2] = {{1, 6}, {4, 8}, {7, 6}, {3, 7}, {8, 8}};
      for (auto &p : d) { int yy = dropY(p[1]); c.put(p[0], yy, P.cy); if (yy < 9) c.put(p[0], yy + 1, P.cyd); }
    } else if (type == C_THUNDER) {
      static const int8_t d[][2] = {{1, 6}, {8, 7}};
      for (auto &p : d) c.put(p[0], dropY(p[1]), P.cy);
      bool flash = f == 2 || f == 3;
      static const int8_t b[][2] = {{5, 6}, {4, 7}, {5, 7}, {4, 8}, {3, 9}};
      for (auto &p : b) c.put(p[0], p[1], flash ? P.bolt : P.dim);
    } else if (type == C_SNOW) {
      static const int8_t d[][2] = {{1, 7}, {4, 9}, {7, 7}, {5, 7}, {8, 9}, {2, 9}};
      for (int i = 0; i < 6; i++) {
        int dx = ((f + i) % 4 < 2) ? 0 : 1;
        int xx = d[i][0] + dx; if (xx > 9) xx = 9;
        c.put(xx, d[i][1], P.wht);
      }
    } else {   // sleet
      static const int8_t d[][2] = {{2, 6}, {7, 7}};
      for (auto &p : d) c.put(p[0], dropY(p[1]), P.cy);
      static const int8_t s[][2] = {{4, 7}, {8, 9}, {1, 9}};
      for (int i = 0; i < 3; i++) c.put(s[i][0] + ((f + i) % 2), s[i][1], P.wht);
    }
  }
}

// ── Words and numbers ───────────────────────────────────────────────────────
uint8_t uiCondOf(uint8_t w) {
  if (w <= 1) return C_CLEAR;
  if (w == 2) return C_PARTLY;
  if (w == 3) return C_OVERCAST;
  if (w == 45 || w == 48) return C_FOG;
  if (w == 56 || w == 57 || w == 66 || w == 67) return C_SLEET;
  if ((w >= 51 && w <= 55) || w == 61 || w == 80) return C_DRIZZLE;
  if (w == 63 || w == 65 || w == 81 || w == 82) return C_RAIN;
  if ((w >= 71 && w <= 77) || w == 85 || w == 86) return C_SNOW;
  if (w >= 95) return C_THUNDER;
  return C_OVERCAST;
}

const char *uiCondName(uint8_t w, uint8_t cond, bool night) {
  switch (cond) {
    case C_CLEAR:    return night ? "CLEAR NIGHT" : (w == 1 ? "MOSTLY CLEAR" : "CLEAR");
    case C_PARTLY:   return "PARTLY CLOUDY";
    case C_OVERCAST: return "OVERCAST";
    case C_FOG:      return "FOG";
    case C_DRIZZLE:  return (w >= 51 && w <= 55) ? "DRIZZLE" : w == 80 ? "SHOWERS" : "LIGHT RAIN";
    case C_RAIN:     return (w == 63 || w == 81) ? "RAIN" : "HEAVY RAIN";
    case C_THUNDER:  return "THUNDERSTORM";
    case C_SNOW:     return (w == 85 || w == 86) ? "SNOW SHOWERS" : "SNOW";
    default:         return "SLEET";
  }
}

static int deg(float c, bool f) { return (int)lroundf(f ? c * 9.0f / 5.0f + 32.0f : c); }

// An hour on the 12 or 24 hour clock: "3P" / "15:00"
static void fmtH(char *o, int h, bool c12) {
  h = ((h % 24) + 24) % 24;
  if (!c12) { sprintf(o, "%02d:00", h); return; }
  if (h == 0) strcpy(o, "12A");
  else if (h == 12) strcpy(o, "12P");
  else sprintf(o, "%d%c", h < 12 ? h : h - 12, h < 12 ? 'A' : 'P');
}
// minutes after midnight as a time; ampm adds AM/PM on the 12 hour clock
static void fmtT(char *o, int m, bool c12, bool ampm) {
  if (m < 0) { strcpy(o, "--:--"); return; }
  int h = (m / 60) % 24, mm = m % 60;
  if (!c12) { sprintf(o, "%02d:%02d", h, mm); return; }
  int h12 = h % 12 == 0 ? 12 : h % 12;
  if (ampm) sprintf(o, "%d:%02d%s", h12, mm, h < 12 ? "AM" : "PM");
  else sprintf(o, "%d:%02d", h12, mm);
}

static const char *compass(int d) {
  static const char *n[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return n[((d + 22) % 360) / 45];
}

static void pageDots(int page, const Pal &P) {
  for (int i = 0; i < 4; i++) rect(278, 22 + i * 8, 2, i == page ? 6 : 2, i == page ? P.amb : P.dim);
}

static const Weather &W(const UiState &s) { static Weather none; return s.wx ? *s.wx : none; }
static bool nightNow(const UiState &s) { return s.forceNight >= 0 ? s.forceNight : !W(s).day; }

// ── The four pages ───────────────────────────────────────────────────────────
static void drawNow(const UiState &s, uint32_t t) {
  const Weather &d = W(s);
  bool night = nightNow(s);
  const Pal &P = night ? NIGHT : DAY;
  bool F = s.fahrenheit;
  rect(0, 0, UI_W, UI_H, P.bg);
  uint8_t type = s.forceCond >= 0 ? s.forceCond : d.cond;
  icon(type, night, t / animOf(type, night).ms, 4, 6, 4, P);
  bool stale = s.status == ST_FAILED;
  char b[48];
  sprintf(b, "%d\xC2\xB0", deg(d.temp, F));
  txt(b, 50, 48, F_BIG, stale ? P.amb2 : P.amb);
  txt(uiCondName(s.forceCond >= 0 ? 0 : d.code, type, night), 4, 70, F_SM, stale ? P.dim : P.amb2, LEFT, 170);
  txt(s.cities ? s.city[s.cityIdx] : "", 178, 15, F_SM, P.amb2, LEFT, 96);
  sprintf(b, "FEELS %d\xC2\xB0", deg(d.feels, F));
  txt(b, 178, 31, F_SM, stale ? P.dim : P.amb2);
  // the next 12 hours of rain, 3 rows: 25 / 50 / 75 %
  int maxP = 0, iMax = 0;
  for (int i = 0; i < 12; i++) {
    if (d.hP[i] > maxP) { maxP = d.hP[i]; iMax = i; }
    for (int k = 0; k < 3; k++) {
      bool on = d.hP[i] >= (k + 1) * 25;
      rect(178 + i * 8, 50 - k * 6, 6, 4, on ? (stale ? P.cyd : P.cy) : P.cyoff);
    }
  }
  if (s.status == ST_UPDATING) {
    int n = ((t - s.statusAt) / 250) % 4;
    strcpy(b, "SYNC"); for (int i = 0; i < n; i++) strcat(b, ".");
    txt(b, 178, 70, F_SM, P.amb);
  } else if (stale) {
    rect(178, 58, 2, 8, P.err); rect(178, 68, 2, 2, P.err);
    char tm[12]; fmtT(tm, d.updated, s.clock12, true);
    sprintf(b, "LAST %s", tm);
    txt(b, 184, 70, F_SM, P.err, LEFT, 90);
  } else if (maxP >= 10) {
    char h[8]; fmtH(h, d.startHour + iMax, s.clock12);
    sprintf(b, "RAIN %d%% %s", maxP, h);
    txt(b, 178, 70, F_SM, P.cy, LEFT, 96);
  } else {
    txt("NO RAIN 12H", 178, 70, F_SM, P.cyd);
  }
  pageDots(P_NOW, P);
}

static void drawHourly(const UiState &s, uint32_t) {
  const Weather &d = W(s);
  const Pal &P = DAY;
  bool F = s.fahrenheit;
  rect(0, 0, UI_W, UI_H, P.bg);
  float mn = d.hT[0], mx = d.hT[0];
  for (int i = 1; i < 24; i++) { if (d.hT[i] < mn) mn = d.hT[i]; if (d.hT[i] > mx) mx = d.hT[i]; }
  for (int i = 0; i < 24; i++) {
    float span = mx - mn; if (span < 1) span = 1;
    int h = 2 + (int)lroundf((d.hT[i] - mn) / span * 8);
    for (int k = 0; k < 10; k++) rect(4 + i * 9, 50 - k * 4, 7, 3, k < h ? (i == 0 ? P.wht : P.amb) : P.off);
    int p = d.hP[i];
    if (p >= 20) rect(4 + i * 9, 54, 7, 2, p >= 40 ? P.cy : P.cyd);
  }
  char b[24];
  txt("NOW", 4, 72, F_SM, P.amb2);
  for (int j = 1; j < 4; j++) { fmtH(b, d.startHour + j * 6, s.clock12); txt(b, 4 + j * 54, 72, F_SM, P.amb2); }
  sprintf(b, "%d\xC2\xB0", deg(mx, F));
  txt(b, 228, 24, F_MID, P.amb);
  sprintf(b, "LO %d\xC2\xB0", deg(mn, F));
  txt(b, 228, 40, F_SM, P.amb2);
  int first = -1, last = -1;
  for (int i = 0; i < 24; i++) if (d.hP[i] >= 40) { if (first < 0) first = i; last = i; }
  if (first >= 0) {
    txt("RAIN", 228, 56, F_SM, P.cy);
    char a[8], z[8];
    if (s.clock12) { fmtH(a, d.startHour + first, true); fmtH(z, d.startHour + last + 1, true); sprintf(b, "%s-%s", a, z); }
    else sprintf(b, "%d-%dH", (d.startHour + first) % 24, (d.startHour + last + 1) % 24);
    txt(b, 228, 70, F_SM, P.cy, LEFT, 48);
  } else {
    txt("DRY", 228, 56, F_SM, P.cyd);
    txt("24H", 228, 70, F_SM, P.cyd);
  }
  pageDots(P_HOURLY, P);
}

static void drawDaily(const UiState &s, uint32_t t) {
  const Weather &d = W(s);
  const Pal &P = DAY;
  bool F = s.fahrenheit;
  static const char *WD[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  rect(0, 0, UI_W, UI_H, P.bg);
  char b[12];
  for (int i = 0; i < 7; i++) {
    const DayFc &dy = d.days[i];
    int x = 4 + i * 38, cx = x + 18;
    txt(i == 0 ? "TODAY" : WD[dy.wday % 7], cx, 14, F_SM, i == 0 ? P.amb : P.amb2, CENTER, 34);
    icon(dy.cond, false, i == 0 ? t / animOf(dy.cond, false).ms : 0, cx - 10, 18, 2, P);
    rect(x + 2, 41, 32, 2, P.cyoff);
    rect(x + 2, 41, (int)lroundf(32.0f * dy.pop / 100), 2, P.cy);
    sprintf(b, "%d\xC2\xB0", deg(dy.hi, F));
    txt(b, cx, 58, F_HI, P.amb, CENTER);
    sprintf(b, "%d\xC2\xB0", deg(dy.lo, F));
    txt(b, cx, 73, F_SM, P.amb2, CENTER);
  }
  pageDots(P_DAILY, P);
}

static void drawDetails(const UiState &s, uint32_t) {
  const Weather &d = W(s);
  const Pal &P = DAY;
  bool F = s.fahrenheit;
  rect(0, 0, UI_W, UI_H, P.bg);
  static const int cols[4] = {4, 72, 140, 208};
  for (int i = 1; i < 4; i++) rect(cols[i] - 4, 6, 1, 64, P.off);
  char b[24];
  txt("HUMIDITY", cols[0], 16, F_SM, P.amb2, LEFT, 58);
  sprintf(b, "%d%%", d.humidity);
  txt(b, cols[0], 46, F_MID, P.amb, LEFT, 58);
  int lit = (int)lroundf(d.humidity / 10.0f);
  for (int k = 0; k < 10; k++) rect(cols[0] + k * 6, 60, 4, 6, k < lit ? P.cy : P.cyoff);

  txt("WIND", cols[1], 16, F_SM, P.amb2, LEFT, 58);
  sprintf(b, "%d", (int)lroundf(F ? d.wind * 0.621371f : d.wind));
  txt(b, cols[1], 46, F_MID, P.amb, LEFT, 58);
  sprintf(b, "%s %s", F ? "MPH" : "KM/H", compass(d.windDir));
  txt(b, cols[1], 70, F_SM, P.amb2, LEFT, 58);

  txt("SUNRISE", cols[2], 16, F_SM, P.amb2, LEFT, 58);
  fmtT(b, d.sunrise, s.clock12, false);
  txt(b, cols[2], 46, F_MID, P.amb, LEFT, 58);
  char t2[12]; fmtT(t2, d.sunset, s.clock12, true);
  sprintf(b, "SET %s", t2);
  txt(b, cols[2], 70, F_SM, P.amb2, LEFT, 58);

  int uv = (int)lroundf(d.uv);
  const char *uvw = uv >= 11 ? "EXTREME" : uv >= 8 ? "V.HIGH" : uv >= 6 ? "HIGH" : uv >= 3 ? "MOD" : "LOW";
  txt("UV", cols[3], 16, F_SM, P.amb2);
  sprintf(b, "%d", uv);
  txt(b, cols[3], 46, F_MID, uv >= 6 ? P.err : P.amb);
  txt(uvw, cols[3], 70, F_SM, P.amb2);
  pageDots(P_DETAILS, P);
}

static void drawPage(const UiState &s, uint8_t page, uint32_t t) {
  switch (page) {
    case P_NOW:    drawNow(s, t); break;
    case P_HOURLY: drawHourly(s, t); break;
    case P_DAILY:  drawDaily(s, t); break;
    default:       drawDetails(s, t); break;
  }
}

// ── Code screens: setup (no Wi-Fi) and settings ─────────────────────────────
// The QR code drawn here is only the design's stand-in; the firmware draws the
// real one on top with JogDeckSettings::drawQr(1, 1, 74).
static const char *QR_SAMPLE =
  "111111101001101111111100000100101101000001101110101000101011101101110100010001011101101110100111101011101100000101111101000001111111101010101111111000000000000100000000101000110100000100101101111001100011010101000000101111111001010110100011100010111010111011110101110011011000000001011110101011111111101011111100111100000100110110101110101110100100101110010101110100101101000100101110101010100100111100000100111101001101111111101011100000011";

static void drawCode(const UiState &s, uint32_t t, bool waiting) {
  const Pal &P = DAY;
  rect(0, 0, UI_W, UI_H, P.bg);
  rect(1, 1, 74, 74, WHITE);
  if (!s.qrDrawnByCaller)
    for (int i = 0; i < 441; i++) if (QR_SAMPLE[i] == '1') rect(6 + (i % 21) * 3, 6 + (i / 21) * 3, 3, 3, BLACK);
  if (s.line3[0]) {   // three lines: title, the address (brightest), the other way in
    txt(s.line1, 86, 28, F_MID, P.amb, LEFT, 190);
    txt(s.line2, 86, 50, F_SM, P.amb, LEFT, 190);
    txt(s.line3, 86, 68, F_SM, P.amb2, LEFT, waiting ? 160 : 190);
  } else {
    txt(s.line1, 86, 34, F_MID, P.amb, LEFT, 190);
    txt(s.line2, 86, 58, F_SM, P.amb2, LEFT, waiting ? 166 : 190);
  }
  if (waiting) {     // three bars fill in, 400 ms a step
    int n = (t / 400) % 3;
    for (int i = 0; i < 3; i++) rect(258 + i * 6 - 6, 66 - i * 4, 4, 4 + i * 4, i <= n ? P.amb : P.off);
  }
}

// ── Menu: cities, units, settings, apps ───────────────────────────────────────────
static void menuItem(const UiState &s, int i, char *o) {
  int n = uiMenuCount(s);
  i = ((i % n) + n) % n;
  if (i < s.cities) strcpy(o, s.city[i]);
  else if (i == s.cities) strcpy(o, s.fahrenheit ? "UNITS \xC2\xB0""F" : "UNITS \xC2\xB0""C");
  else if (i == s.cities + 1) strcpy(o, "SETTINGS");
  else strcpy(o, "APPS");
}

static void drawMenu(const UiState &s, uint32_t) {
  const Pal &P = DAY;
  rect(0, 0, UI_W, UI_H, P.bg);
  char b[32];
  int i = s.menuIdx;
  menuItem(s, i - 1, b); txt(b, 24, 18, F_SM, P.dim, LEFT, 220);
  static const int8_t cur[][2] = {{0, 0}, {1, 1}, {2, 2}, {1, 3}, {0, 4}};
  for (auto &c : cur) rect(6 + c[0] * 2, 38 + c[1] * 2, 2, 2, P.amb);
  bool on = i < s.cities && i == s.cityIdx;
  menuItem(s, i, b); txt(b, 24, 48, F_MID, P.amb, LEFT, on ? 218 : 236);
  menuItem(s, i + 1, b); txt(b, 24, 70, F_SM, P.dim, LEFT, 220);
  for (int r = 0; r < 3; r++) {
    rect(268 - r * 2, 10 + r * 2, 2 + r * 4, 2, P.amb2);          // up
    rect(268 - r * 2, 58 + (2 - r) * 2, 2 + r * 4, 2, P.amb2);    // down
  }
  if (on) txt("ON", 246, 48, F_SM, P.cy);
}

// ── Not in the design: first start and no data ───────────────────────────────
// Built from the same parts: the 40 x 40 icon on the left, one 24 px line and
// one 16 px line, like the setup screen.
static void drawBoot(const UiState &s, uint32_t t, bool failed) {
  const Pal &P = DAY;
  rect(0, 0, UI_W, UI_H, P.bg);
  if (failed) {
    icon(C_OVERCAST, false, 0, 18, 18, 4, P);
    txt(s.line1, 74, 34, F_MID, P.amb, LEFT, 200);
    rect(74, 46, 2, 8, P.err); rect(74, 56, 2, 2, P.err);
    txt(s.line2, 80, 58, F_SM, P.err, LEFT, 194);
  } else {
    icon(C_PARTLY, false, t / 300, 18, 18, 4, P);
    txt(s.line1, 74, 34, F_MID, P.amb, LEFT, 200);
    char b[64];
    snprintf(b, sizeof b, "%s", s.line2);
    int n = (t / 250) % 4;
    for (int i = 0; i < n && strlen(b) < sizeof b - 1; i++) strcat(b, ".");
    txt(b, 74, 58, F_SM, P.amb2, LEFT, 200);
  }
}

// ── Putting it together ─────────────────────────────────────────────────────
static uint16_t *scratchA, *scratchB;

static void dimAll(uint16_t *fb, uint16_t dim) {
  // every colour becomes dim, as bright as it was (keeps the soft text edges)
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    if (!c) continue;
    int r = (c >> 11) * 2, g = (c >> 5) & 63, b = (c & 31) * 2;
    int m = r > g ? r : g; if (b > m) m = b;
    fb[i] = blend(0, dim, (uint8_t)(m * 255 / 63));
  }
}

void uiRender(uint16_t *fb, const UiState &s, uint32_t ms) {
  FB = fb;
  switch (s.screen) {
    case S_SETUP:    drawCode(s, ms, true); return;
    case S_SETTINGS: drawCode(s, ms, false); return;
    case S_BOOT:     drawBoot(s, ms, false); return;
    case S_NODATA:   drawBoot(s, ms, true); return;
    case S_MENU:
      if (ms - s.menuAt < 150) { drawPage(s, s.page, ms); dimAll(fb, DAY.dim); }
      else drawMenu(s, ms);
      return;
    case S_PAGES: break;
  }
  uint32_t e = ms - s.slideAt;
  if (s.slideDir && e < 200) {
    // 4 frames at 20 fps, 19 px a frame; the new page lands on the 4th
    int off = 76 - 19 * (int)(e / 50 + 1);
    if (!scratchA) scratchA = (uint16_t *)malloc(UI_W * UI_H * 2);
    if (!scratchB) scratchB = (uint16_t *)malloc(UI_W * UI_H * 2);
    if (scratchA && scratchB) {
      FB = scratchA; drawPage(s, s.fromPage, ms);
      FB = scratchB; drawPage(s, s.page, ms);
      FB = fb;
      int newY = s.slideDir > 0 ? off : -off;
      int oldY = s.slideDir > 0 ? off - UI_H : UI_H - off;
      for (int y = 0; y < UI_H; y++) {
        int sy = y - newY;
        const uint16_t *src = (sy >= 0 && sy < UI_H) ? scratchB + sy * UI_W : nullptr;
        if (!src) { sy = y - oldY; if (sy >= 0 && sy < UI_H) src = scratchA + sy * UI_W; }
        if (src) memcpy(fb + y * UI_W, src, UI_W * 2); else memset(fb + y * UI_W, 0, UI_W * 2);
      }
      return;
    }
  }
  if (s.menuClosedAt && ms - s.menuClosedAt < 150) {   // menu just closed
    drawMenu(s, ms); dimAll(fb, DAY.dim); return;
  }
  drawPage(s, s.page, ms);
}

bool uiAnimating(const UiState &s, uint32_t ms) {
  if (s.screen != S_PAGES) return true;
  if (ms - s.slideAt < 250 || ms - s.menuAt < 200 || ms - s.menuClosedAt < 200 || s.status == ST_UPDATING) return true;
  return s.page == P_NOW || s.page == P_DAILY;
}

// The light on the back: warm for sun, cold for water, a white flash with the
// lightning; the firmware scales it down (and further at night).
void uiColorOfWeather(const Weather &w, uint32_t ms, uint8_t *r, uint8_t *g, uint8_t *b) {
  uint32_t c;
  switch (w.cond) {
    case C_CLEAR:    c = 0xFFB000; break;
    case C_PARTLY:   c = 0xD89200; break;
    case C_OVERCAST: case C_FOG: c = 0x6A4600; break;
    case C_SNOW:     c = 0xFFF2D6; break;
    case C_THUNDER:  { int f = (ms / 120) % 6; c = (f == 2 || f == 3) ? 0xFFFFFF : 0x3FD2FF; } break;
    default:         c = 0x3FD2FF; break;
  }
  *r = c >> 16; *g = (c >> 8) & 255; *b = c & 255;
}
