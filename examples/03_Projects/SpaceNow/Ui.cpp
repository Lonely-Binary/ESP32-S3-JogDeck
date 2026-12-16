// SpaceNow drawing. Positions, colours and timings are the design's
// ("Mission Control", 284 x 76): see Ui.h.
#include "Ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "Assets.h"
#include "Places.h"

// ── Colours ─────────────────────────────────────────────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
static const uint16_t BG = C(0x050A07), ROW = C(0x0B1A10), GREEN = C(0x3DFF8A), AMBER = C(0xFFB000);
static const uint16_t LINE = C(0x1E6B3F), DIM = C(0x5FAF7F), DIM2 = C(0x4A8963), MID = C(0x2FAF63);
static const uint16_t NIGHT = C(0x0F3320), DAY = C(0x1E6B3F), RED = C(0xFF5A4A), PAPER = C(0xE8FFF0);
static const uint16_t PHA = C(0x7A5A10), ELBAR = C(0x4A3A00), MOONDARK = C(0x0B1A10), SPECK = C(0x2FCF72);

static uint16_t toneColour(uint8_t t) {
  switch (t) {
    case T_AMBER: return AMBER;
    case T_RED: return RED;
    case T_DIM: return DIM;
    default: return GREEN;
  }
}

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
static void rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) px(i, j, c);
}
static void frame(int x, int y, int w, int h, uint16_t c) {   // a 1-pixel outline
  rect(x, y, w, 1, c);
  rect(x, y + h - 1, w, 1, c);
  rect(x, y, 1, h, c);
  rect(x + w - 1, y, 1, h, c);
}
static void image(const LImage &im, int x, int y, uint16_t tint = 0, bool useTint = false) {
  for (int j = 0; j < im.h; j++)
    for (int i = 0; i < im.w; i++) {
      int a = im.alpha[j * im.w + i];
      if (a) pxa(x + i, y + j, useTint ? tint : im.px[j * im.w + i], a + (a >> 7));
    }
}

// ── Text ────────────────────────────────────────────────────────────────────
static uint16_t nextCode(const char *&s) {
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) { uint16_t r = (c & 31) << 6; r |= (*s++ & 63); return r; }
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) { uint16_t r = (c & 15) << 12; r |= (*s++ & 63) << 6; r |= (*s++ & 63); return r; }
  return '?';
}
// The glyph for a character, in the copy for this quarter pixel (0..3)
static const LGlyph *glyphOf(const LFont &f, uint16_t code, int phase) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i * 4].code == code) return &f.glyphs[i * 4 + phase];
  return nullptr;
}
static int letters(const char *s) {
  int n = 0;
  while (*s) { nextCode(s); n++; }
  return n;
}
static int textW(const LFont &f, const char *s) { return (letters(s) * f.adv16 + 8) >> 4; }
int uiTextW12(const char *s) { return textW(F12, s); }

// Draw from the pen position x (left of the first letter's box) on the baseline y.
// Returns the x after the text.
static int text(const LFont &f, int x, int y, const char *s, uint16_t c) {
  int pen16 = x * 16;
  while (*s) {
    uint16_t code = nextCode(s);
    int q = ((pen16 & 15) + 2) >> 2;        // nearest quarter pixel
    int px0 = (pen16 >> 4) + (q >> 2);
    const LGlyph *g = glyphOf(f, code, q & 3);
    if (g && g->w) {
      const uint8_t *b = f.bits + g->at;
      for (int j = 0; j < g->h; j++)
        for (int i = 0; i < g->w; i++) {
          int a = b[j * g->w + i];
          if (a) pxa(px0 + g->x + i, y + g->y + j, c, a + (a >> 7));
        }
    }
    pen16 += f.adv16;
  }
  return (pen16 + 8) >> 4;
}
// Right-aligned: the last letter's ink ends at about x
static int textR(const LFont &f, int x, int y, const char *s, uint16_t c) {
  int w = textW(f, s);
  return text(f, x - w + f.size / 12, y, s, c);
}
static void textC(const LFont &f, int cx, int y, const char *s, uint16_t c) { text(f, cx - textW(f, s) / 2, y, s, c); }

// ── Shared pieces ───────────────────────────────────────────────────────────
static void pageDots(int page) {       // the six pages, on the right edge
  for (int i = 0; i < UI_PAGES; i++) {
    if (i == page) rect(280, 21 + 6 * i, 2, 4, GREEN);
    else rect(280, 21 + 6 * i, 2, 2, LINE);
  }
}
static void vline(int x) { rect(x, 0, 1, UI_H, LINE); }
static void arrowUp(int x, int y, uint16_t c) {      // 5 x 3, tip at the top
  rect(x + 2, y, 1, 1, c);
  rect(x + 1, y + 1, 3, 1, c);
  rect(x, y + 2, 5, 1, c);
}
static void arrowDown(int x, int y, uint16_t c) {
  rect(x, y, 5, 1, c);
  rect(x + 1, y + 1, 3, 1, c);
  rect(x + 2, y + 2, 1, 1, c);
}

// A list page: a title line, three rows (the chosen one on a band), arrows
static void listPage(const UiView &v) {
  text(F12B, 4, 14, v.title, GREEN);
  if (v.titleRight[0]) textR(F12, 275, 14, v.titleRight, DIM);
  rect(0, 19, UI_W, 1, LINE);
  for (int r = 0; r < v.rowCount && r < 3; r++) {
    int y = 35 + 18 * r;
    bool on = r == v.sel;
    if (on) rect(0, y - 13, 276, 17, ROW);
    for (int k = 0; k < 5; k++) {
      const char *s = v.rows[r].c[k];
      if (!s[0]) continue;
      uint16_t c = on && v.rows[r].tone[k] != T_DIM ? toneColour(v.rows[r].tone[k]) : DIM;
      const LFont &f = on ? F12B : F12;
      if (v.cols[k] < 0) textR(f, -v.cols[k], y, s, c);
      else text(f, v.cols[k], y, s, c);
    }
  }
  if (v.moreAbove) arrowUp(277, 23, DIM);
  if (v.moreBelow) arrowDown(277, 71, DIM);
}

// ── The world map ───────────────────────────────────────────────────────────
static const float MAP_W = 190.0f, MAP_Y0 = 38.0f, MAP_KY = 21.0f / 55.0f;
static float mapX(float lon) { return (lon + 180.0f) / 360.0f * MAP_W; }
static float mapY(float lat) { return MAP_Y0 - lat * MAP_KY; }

static void dot2(int x, int y, uint16_t c) { rect(x, y, 2, 2, c); }

// A line of the ground track, 1 or 2 pixels wide
static void trackLine(float x0, float y0, float x1, float y1, uint16_t c, int w) {
  float dx = x1 - x0, dy = y1 - y0;
  int n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) * 2 + 1;
  for (int i = 0; i <= n; i++) {
    float x = x0 + dx * i / n, y = y0 + dy * i / n;
    int xi = (int)floorf(x), yi = (int)floorf(y);
    if (w == 1) px(xi, yi, c);
    else rect(xi, yi, 2, 2, c);
  }
}
static void track(const float (*p)[2], int n, uint16_t c, int w) {
  for (int i = 1; i < n; i++) {
    float lon0 = p[i - 1][1], lon1 = p[i][1];
    if (fabsf(lon1 - lon0) > 180) continue;   // across the date line: no line across the map
    trackLine(mapX(lon0), mapY(p[i - 1][0]), mapX(lon1), mapY(p[i][0]), c, w);
  }
}

static void worldMap(const UiView &v, uint32_t now) {
  clip(0, 15, 190, UI_H);
  // Land dots, lit where it is day (the Sun above the horizon there)
  const float D = 0.01745329f;
  float sl = sinf(v.sunLat * D), cl = cosf(v.sunLat * D);
  for (int j = 0; j < 11; j++) {
    int y = 17 + 4 * j;
    float lat = (MAP_Y0 - (y + 1)) / MAP_KY;
    float sa = sinf(lat * D), ca = cosf(lat * D);
    for (int i = 0; i < 48; i++) {
      if (!((MAP_DOTS[j] >> i) & 1)) continue;
      int x = 1 + 4 * i;
      float lon = (x + 1) / MAP_W * 360.0f - 180.0f;
      bool day = sa * sl + ca * cl * cosf((lon - v.sunLon) * D) > 0;
      dot2(x, y, day ? DAY : NIGHT);
    }
  }
  // The track: behind thin, ahead thick
  track(v.track[0], v.trackN[0], MID, 1);
  track(v.track[1], v.trackN[1], GREEN, 2);
  // Home and the station
  if (v.home) image(IMG_HOME, (int)floorf(mapX(v.homeLon)) - 2, (int)floorf(mapY(v.homeLat)) - 2);
  int sx = (int)floorf(mapX(v.satLon)), sy = (int)floorf(mapY(v.satLat));
  if (v.tiangong) image(IMG_TIANGONG, sx - 6, sy - 6);
  else image(*IMG_ISS[(now / 500) & 1], sx - 6, sy - 6);
  noClip();
}

// ── 1 ISS ───────────────────────────────────────────────────────────────────
static void issPage(const UiView &v, uint32_t now) {
  worldMap(v, now);
  vline(190);
  int x = text(F12B, 4, 14, v.tiangong ? "TIANGONG" : "ISS", GREEN);
  char t[40];
  // "ISS OVER SOUTH PACIFIC"; "TIANGONG INDIAN OCEAN" when OVER does not fit
  snprintf(t, sizeof t, " OVER %s", v.over);
  if (x + textW(F12, t) > 186) snprintf(t, sizeof t, " %s", v.over);
  text(F12, x, 14, t, DIM);
  if (v.stale[0]) {
    rect(0, 58, 190, 18, AMBER);
    text(F12B, 4, 71, v.stale, BG);
  } else {
    char a[32];
    snprintf(a, sizeof a, "%.*s", v.bottomSplit, v.bottom);
    int e = text(F12, 4, 72, a, DIM);
    text(F12, e, 72, v.bottom + v.bottomSplit, DIM2);
  }
  // The next visible pass
  uint16_t c = v.passSoon ? AMBER : DIM;
  text(F12B, 196, 16, v.passLabel, v.passSoon ? AMBER : DIM);
  text(F26, 196, 44, v.passBig, AMBER);
  text(F12B, 196, 58, v.passLine1, AMBER);
  text(F12, 196, 72, v.passLine2, c == AMBER ? DIM : DIM);
  pageDots(0);
}

// ── Alert: a pass in 10 minutes ─────────────────────────────────────────────
static void compassArrow(int cx, int cy, float az, int len, uint16_t c) {
  float a = az * 0.01745329f, dx = sinf(a), dy = -cosf(a);
  float tx = cx + dx * len, ty = cy + dy * len;
  for (int i = 0; i <= len * 2; i++) {   // the shaft, 2 px
    float x = cx + dx * i / 2, y = cy + dy * i / 2;
    rect((int)floorf(x), (int)floorf(y), 2, 2, c);
  }
  // the head: a small filled triangle at the tip
  float px1 = -dy, py1 = dx;    // across
  for (int k = 0; k < 6; k++)
    for (int s = -k; s <= k; s++) {
      float x = tx - dx * k + px1 * s * 0.6f, y = ty - dy * k + py1 * s * 0.6f;
      px((int)floorf(x), (int)floorf(y), c);
      px((int)floorf(x + 0.5f), (int)floorf(y + 0.5f), c);
    }
}
static void circle(int cx, int cy, float r, uint16_t c, bool dashed) {
  int n = (int)(r * 6.3f) * 2;
  for (int i = 0; i < n; i++) {
    if (dashed && ((i * 2 / 3) & 1)) continue;
    float a = i * 6.2831853f / n;
    px((int)floorf(cx + r * cosf(a) + 0.5f), (int)floorf(cy + r * sinf(a) + 0.5f), c);
  }
}
static void alertPage(const UiView &v, uint32_t now) {
  text(F12B, 4, 16, v.title[0] ? v.title : "ISS PASS \xC2\xB7 GET OUTSIDE", AMBER);
  text(F30, 4, 50, v.alertBig, AMBER);
  text(F12, 4, 70, v.alertLine, DIM);
  vline(190);
  // The pulse ring around the compass, then the compass
  static const uint8_t SEQ[8] = {1, 1, 2, 3, 4, 5, 0, 1};
  int f = SEQ[(now / 180) % 8];
  image(*IMG_RING[f], 192, 8);
  circle(224, 40, 20, LINE, false);
  compassArrow(224, 41, v.lookAz, 15, AMBER);
  text(F12, 253, 30, "LOOK", DIM);
  text(F20, 252, 50, v.lookDir, AMBER);
}

// ── A pass now: where to look ───────────────────────────────────────────────
static void passPage(const UiView &v) {
  int x = text(F12B, 4, 14, v.tiangong ? "TIANGONG NOW" : "ISS NOW", GREEN);
  text(F12B, x, 14, " \xC2\xB7 LOOK", GREEN);
  textR(F12B, 215, 14, v.leftText, AMBER);
  char t[16];
  snprintf(t, sizeof t, "%s %d\xC2\xB0", v.lookDir, (int)lroundf(v.lookEl));
  text(F30, 4, 46, t, GREEN);
  // The compass tape: 8 px for 5 degrees, the direction now in the middle (x 109)
  rect(4, 54, 208, 18, ROW);
  clip(4, 54, 212, 72);
  float az = v.lookAz;
  int first = (int)floorf((az - 64) / 5.0f) * 5;
  for (int d = first; d <= az + 64; d += 5) {
    int tx = (int)lroundf(108 + (d - az) * 1.6f);
    int dd = ((d % 360) + 360) % 360;
    bool major = dd % 45 == 0;
    rect(tx, 54, 1, major ? 6 : 3, MID);
    if (major && tx >= 4 + 7 && tx <= 212 - 7) {
      static const char *N[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
      textC(F12, tx + 1, 69, N[dd / 45], DIM2);
    }
  }
  noClip();
  for (int k = 0; k < 5; k++) rect(104 + k, 54 + k, 11 - 2 * k, 1, AMBER);
  // The elevation scale: 0 at y 70, 90 at y 14
  rect(222, 0, 1, UI_H, LINE);
  for (int e = 0; e <= 90; e += 15) {
    int y = (int)lroundf(70 - e * 56 / 90.0f);
    bool major = e % 45 == 0;
    rect(231, y, major ? 7 : 4, 1, LINE);
    if (major) {
      char n[4];
      snprintf(n, sizeof n, "%d", e);
      text(F12, 242, y + 4, n, DIM2);
    }
  }
  float el = v.lookEl < 0 ? 0 : v.lookEl > 90 ? 90 : v.lookEl;
  int ey = (int)lroundf(70 - el * 56 / 90.0f);
  rect(232, ey - 1, 46, 3, ELBAR);
  for (int k = 0; k < 4; k++) rect(225 + k, ey - 3 + k, 1, 7 - 2 * k, AMBER);
}

// ── 2 People ────────────────────────────────────────────────────────────────
static void ticker(const char *s, int x0, int x1, int y, uint16_t c, uint32_t now) {
  int w = textW(F12, s);
  clip(x0, 0, x1, UI_H);
  if (w <= x1 - x0) {
    text(F12, x0, y, s, c);
  } else {
    const char *gap = "  \xC2\xB7  ";
    int loop = w + textW(F12, gap);
    int off = (int)((now / 40) % (uint32_t)loop);   // 25 px a second
    int x = x0 - off;
    x = text(F12, x, y, s, c);
    x = text(F12, x, y, gap, c);
    text(F12, x, y, s, c);
  }
  noClip();
}
static void peoplePage(const UiView &v, uint32_t now) {
  char n[8];
  snprintf(n, sizeof n, "%d", v.peopleTotal);
  text(F48, 4, 50, n, GREEN);
  text(F12, 4, 70, "IN SPACE", DIM);
  vline(84);
  text(F12B, 90, 16, v.st1, AMBER);
  textR(F12B, 273, 16, v.st1Right, AMBER);
  ticker(v.names1, 90, 276, 33, GREEN, now);
  rect(90, 40, 186, 1, LINE);
  text(F12B, 90, 54, v.st2, AMBER);
  textR(F12B, 273, 54, v.st2Right, AMBER);
  ticker(v.names2, 90, 276, 71, GREEN, now + 3000);
  pageDots(1);
}

// ── 3 Tonight's sky ─────────────────────────────────────────────────────────
// The Moon, 57 px across, lit as it really is: the boundary is an ellipse
// (half of it), with a 2-pixel checkered edge; seen from the south the lit
// side is on the other hand.
static void moon(int cx, int cy, float r, float lit, bool waxing, bool south) {
  bool rightLit = waxing != south;
  float k = 1 - 2 * lit;                 // terminator: x = k * half-width (lit beyond it)
  for (int y = (int)floorf(cy - r); y <= (int)ceilf(cy + r); y++) {
    float dy = (y + 0.5f - cy) / r;
    if (fabsf(dy) > 1) continue;
    float hw = sqrtf(1 - dy * dy);
    for (int x = (int)floorf(cx - r); x <= (int)ceilf(cx + r); x++) {
      float dx = (x + 0.5f - cx) / r;
      if (dx * dx + dy * dy > 1) continue;
      float u = rightLit ? dx : -dx;     // > k * hw: lit
      float edge = (u - k * hw) * r;     // pixels past the terminator
      uint16_t c;
      if (edge > 1) c = GREEN;
      else if (edge < -1) c = MOONDARK;
      else c = ((x + y) & 1) ? GREEN : MOONDARK;
      // speckles on the lit part: the seas, as a fixed pattern
      if (c == GREEN) {
        uint32_t hsh = (uint32_t)(x * 73856093u) ^ (uint32_t)(y * 19349663u);
        if ((hsh % 23) == 0) c = SPECK;
      }
      px(x, y, c);
    }
  }
}
static const LImage *planetIcon(uint8_t p) {
  switch (p) {
    case 1: return &IMG_MERCURY;
    case 2: return &IMG_VENUS;
    case 3: return &IMG_MARS;
    case 4: return &IMG_JUPITER;
    case 5: return &IMG_SATURN;
  }
  return nullptr;
}
static void skyPage(const UiView &v) {
  moon(34, 38, 28.0f, v.moonLit, v.moonWaxing, v.south);
  text(F26, 72, 30, v.moonPct, GREEN);
  int x = text(F12, 72, 49, "MOON ", DIM2);
  text(F12, x, 49, v.moonLine, DIM);
  x = text(F12B, 72, 68, "DARK ", AMBER);
  text(F12B, x, 68, v.darkLine, AMBER);
  vline(160);
  if (!v.planetCount) {
    text(F12, 167, 17, "NO BRIGHT", DIM);
    text(F12, 167, 40, "PLANETS", DIM);
    text(F12, 167, 62, "TONIGHT", DIM);
  }
  for (int i = 0; i < v.planetCount && i < 3; i++) {
    int y = 17 + 22 * i + (i ? 1 : 0);
    const LImage *ic = planetIcon(v.planet[i]);
    if (ic) image(*ic, 166, y - 8);
    text(F12B, 180, y, v.planetName[i], GREEN);
    text(F12, 209, y, v.planetDir[i], DIM2);
    textR(F12B, 273, y, v.planetTime[i], AMBER);
  }
  pageDots(2);
}

// ── 4 Space weather ─────────────────────────────────────────────────────────
static uint16_t kpColour(float kp) { return kp >= 7 ? RED : kp >= 5 ? AMBER : MID; }
static void weatherPage(const UiView &v, uint32_t now) {
  text(F12, 4, 13, "KP", DIM);
  char n[4];
  snprintf(n, sizeof n, "%d", v.kp);
  text(F48, 4, 59, n, v.kp >= 7 ? RED : v.kp >= 5 ? AMBER : GREEN);
  for (int i = 0; i < 24; i++) {
    float k = v.kpBars[i];
    int h = (int)lroundf(k * 5);
    if (h < 1) h = 1;
    int x = 40 + 6 * i;
    if (i < 23) {
      rect(x, 61 - h, 5, h, kpColour(k));
    } else {                         // now: an outline, filled every other half second
      uint16_t c = v.kp >= 7 ? RED : v.kp >= 5 ? AMBER : GREEN;
      frame(x, 61 - h, 5, h, c);
      if ((now / 600) & 1) rect(x + 1, 62 - h, 3, h - 2, mix(BG, c, 90));
    }
  }
  rect(40, 61, 145, 1, LINE);
  text(F12, 41, 73, "-24H", DIM);
  textR(F12, 184, 73, "NOW", DIM2);
  vline(192);
  bool storm = v.kp >= 7;
  if (storm) {
    text(F20, 198, 22, v.aurora1, RED);
    text(F12B, 198, 38, v.aurora2, AMBER);
  } else {
    text(F12, 198, 15, v.aurora1, DIM);
    text(F12B, 198, 32, v.aurora2, v.kp >= 5 ? AMBER : GREEN);
  }
  text(F12, 198, 55, "SUN", DIM);
  text(F12B, 198, 72, v.sunText, toneColour(v.sunTone));
  pageDots(3);
}

// ── 5 Asteroids ─────────────────────────────────────────────────────────────
static void rocksPage(const UiView &v) {
  char n[8];
  snprintf(n, sizeof n, "%d", v.rockCount);
  text(v.rockCount > 9 ? F30 : F48, 4, 50, n, GREEN);
  text(F12, 4, 70, "TODAY", DIM);
  vline(46);
  if (!v.rockCount) {
    text(F12, 53, 16, v.rockName[0] ? v.rockName : "NO DATA YET", DIM);
    text(F12, 53, 70, v.rockLine, DIM);
  } else {
    int x = text(F12, 52, 16, "CLOSEST ", DIM);
    text(F12B, x, 16, v.rockName, GREEN);
    if (v.rockPha) {
      frame(238, 4, 38, 15, PHA);
      textC(F12B, 257, 15, "PHA", AMBER);
    }
    text(F26, 52, 45, v.rockDist, AMBER);
    text(F12, 52, 70, v.rockLine, DIM);
  }
  pageDots(4);
}

// ── 6 Voyager ───────────────────────────────────────────────────────────────
static void voyagerPage(const UiView &v) {
  text(F12B, 4, 16, v.voyager == 2 ? "VOYAGER 2" : "VOYAGER 1", GREEN);
  textR(F12, 275, 16, "KM FROM EARTH", DIM2);
  text(F24, 4, 46, v.voyKm, GREEN);
  int x = text(F12B, 4, 70, "SIGNAL ", AMBER);
  text(F12B, x, 70, v.voySignal, AMBER);
  textR(F12, 275, 70, v.voyYears, DIM);
  pageDots(5);
}

// ── Updating, offline, setup, wait ──────────────────────────────────────────
static void updatingPage(const UiView &v, uint32_t now) {
  text(F26, 4, 40, v.big[0] ? v.big : "UPDATING", GREEN);
  text(F12, 4, 59, v.line1, DIM);
  for (int i = 0; i < v.steps && i < 6; i++) rect(4 + 44 * i, 66, 40, 4, i < v.stepsDone ? GREEN : LINE);
  if (v.corner[0]) textR(F12, 274, 16, v.corner, DIM);
  if (v.spinner) image(*IMG_SPIN[(now / 100) & 7], 256, 34);
}
static void offlinePage(const UiView &v) {
  text(F26, 4, 40, v.big[0] ? v.big : "NO WI-FI", AMBER);
  text(F12B, 4, 56, v.line1, GREEN);
  text(F12, 4, 71, v.line2, DIM);
  image(IMG_NOWIFI, 234, 19);
}
static void setupPage(const UiView &v) {
  if (v.qrLight) rect(0, 0, 76, 76, PAPER);
  text(F26, 86, 33, v.big, GREEN);
  text(F12, 86, 51, v.line1, DIM);
  text(F12B, 85, 69, v.line2, AMBER);
  if (v.corner[0]) textR(F12, 274, 14, v.corner, DIM);
}
static void waitPage(const UiView &v) {
  text(F26, 4, 34, v.big, GREEN);
  text(F12, 4, 52, v.line1, DIM);
  text(F12B, 4, 69, v.line2, AMBER);
}

// ── Menu ────────────────────────────────────────────────────────────────────
static void menuPage(const UiView &v) {
  text(F12, 4, 13, "MENU", DIM);
  int i = v.item;
  if (i > 0) text(F12, 48, 17, v.items[i - 1], DIM);
  rect(0, 26, UI_W, 30, ROW);
  rect(0, 26, 3, 30, GREEN);
  text(F24, 10, 48, v.items[i], GREEN);
  if (v.values[i] && v.values[i][0]) textR(F24, 259, 48, v.values[i], AMBER);
  if (i + 1 < v.itemCount) text(F12, 48, 71, v.items[i + 1], DIM);
  if (i > 0) arrowUp(277, 23, DIM2);
  if (i + 1 < v.itemCount) arrowDown(277, 61, DIM2);
}

bool uiDraw(uint16_t *fb, const UiView &v, uint32_t now) {
  F = fb;
  noClip();
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = BG;
  switch (v.screen) {
    case UI_ISS: issPage(v, now); return true;
    case UI_ISS_LIST: case UI_PEOPLE_LIST: case UI_SKY_LIST: case UI_WEATHER_LIST: case UI_ROCKS_LIST:
      listPage(v);
      return false;
    case UI_ALERT: alertPage(v, now); return true;
    case UI_PASS: passPage(v); return true;
    case UI_PEOPLE: peoplePage(v, now); return true;
    case UI_SKY: skyPage(v); return false;
    case UI_WEATHER: weatherPage(v, now); return true;
    case UI_ROCKS: rocksPage(v); return false;
    case UI_VOYAGER: voyagerPage(v); return true;
    case UI_UPDATING: updatingPage(v, now); return true;
    case UI_OFFLINE: offlinePage(v); return false;
    case UI_SETUP: setupPage(v); return false;
    case UI_MENU: menuPage(v); return false;
    case UI_WAIT: waitPage(v); return false;
  }
  return false;
}

// ── Over which country or sea (Places.h: a 1-degree grid, run-length coded) ─
const char *uiPlaceName(float lat, float lon) {
  int r = (int)floorf(90.0f - lat), c = (int)floorf(lon + 180.0f);
  if (r < 0) r = 0;
  if (r > 179) r = 179;
  c = ((c % 360) + 360) % 360;
  int col = 0;
  for (int i = PLACE_ROW[r]; i < PLACE_ROW[r + 1]; i += 2) {
    col += PLACE_RLE[i];
    if (c < col) return PLACE_NAMES[PLACE_RLE[i + 1]];
  }
  return PLACE_NAMES[0];
}
