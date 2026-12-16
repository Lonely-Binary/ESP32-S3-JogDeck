// FitBuddy's screens, drawn as the design "Direction A - Track" draws them:
// every x, y, size and colour below is the design's own.
#include "Ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "Assets.h"
#include "Fonts.h"

// ── Colours (24-bit, as in the design) ──────────────────────────────────────
static const uint32_t C_BG = 0x0A0D0A, C_L = 0xC6FF3D, C_CO = 0x2F5BFF, C_G = 0x8E9C8A, C_D = 0x243024,
                      C_W = 0xFFFFFF, C_INK = 0x0A0D0A, C_LD = 0x2E3D10, C_LT = 0xA9D92F, C_CG = 0x9FB4FF,
                      C_CD = 0x1A3AC0, C_REST3 = 0x7F9BFF;

static const int SW = 284, SH = 76;
static uint16_t *fb;

static inline uint16_t rgb565(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

// ── Pixels ──────────────────────────────────────────────────────────────────
static void rect(int x, int y, int w, int h, uint32_t c) {
  int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > SW ? SW : x + w, y1 = y + h > SH ? SH : y + h;
  uint16_t p = rgb565(c);
  for (int yy = y0; yy < y1; yy++)
    for (int xx = x0; xx < x1; xx++) fb[yy * SW + xx] = p;
}

// colour c over the pixel at coverage a (0..255)
static void blend(int x, int y, uint32_t c, int a) {
  if (a <= 0 || x < 0 || y < 0 || x >= SW || y >= SH) return;
  uint16_t *p = &fb[y * SW + x];
  if (a >= 255) { *p = rgb565(c); return; }
  int r5 = *p >> 11, g6 = (*p >> 5) & 63, b5 = *p & 31;
  int r = (r5 << 3) | (r5 >> 2), g = (g6 << 2) | (g6 >> 4), b = (b5 << 3) | (b5 >> 2);
  int fr = (c >> 16) & 255, fg = (c >> 8) & 255, fbb = c & 255;
  r += ((fr - r) * a + 127) / 255;
  g += ((fg - g) * a + 127) / 255;
  b += ((fbb - b) * a + 127) / 255;
  *p = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static void mask(const FMask &m, int x, int y, uint32_t c) {
  for (int j = 0; j < m.h; j++)
    for (int i = 0; i < m.w; i++) blend(x + m.x + i, y + m.y + j, c, m.bits[j * m.w + i]);
}

// ── Text ────────────────────────────────────────────────────────────────────
static uint32_t nextChar(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 31) << 6) | (*s++ & 63);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    uint32_t u = ((c & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63);
    s += 2;
    return u;
  }
  return '?';
}

// the letter, drawn `phase` quarter pixels right of a whole pixel
static const FGlyph *glyph(const FFont &f, uint32_t code, int phase = 0) {
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    const FGlyph *g = &f.glyphs[m * f.phases];
    if (g->code == code) return g + phase;
    if (g->code < code) lo = m + 1;
    else hi = m - 1;
  }
  return code == '?' ? nullptr : glyph(f, '?', phase);
}

static int kern(const FFont &f, uint32_t a, uint32_t b) {
  int lo = 0, hi = f.kernCount - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    const FKern &k = f.kerns[m];
    if (k.a == a && k.b == b) return k.k64;
    if (k.a < a || (k.a == a && k.b < b)) lo = m + 1;
    else hi = m - 1;
  }
  return 0;
}

// the width as a browser lays it out: advances, kerning, and letter-spacing after every letter
static float textW(const FFont &f, const char *s, float ls) {
  float w = 0;
  uint32_t prev = 0;
  while (*s) {
    uint32_t c = nextChar(s);
    const FGlyph *g = glyph(f, c);
    if (prev) w += kern(f, prev, c) / 64.0f;
    w += (g ? g->adv64 / 64.0f : 0) + ls;
    prev = c;
  }
  return w;
}

enum { AL_LEFT, AL_CENTER, AL_RIGHT };

// The design's T(): (x, y) is the top-left of a line box as high as the font size.
// boxW > 0: centre or right-align the text in a box that wide. Returns the x after the text.
static int text(const FFont &f, int x, int y, uint32_t c, const char *s, float ls = 0, int boxW = 0,
                int align = AL_LEFT) {
  float pen = x;
  if (boxW > 0 && align != AL_LEFT) {
    float w = textW(f, s, ls);
    pen += align == AL_CENTER ? (boxW - w) / 2 : boxW - w;
  }
  uint32_t prev = 0;
  while (*s) {
    uint32_t ch = nextChar(s);
    if (prev) pen += kern(f, prev, ch) / 64.0f;
    prev = ch;
    // the nearest quarter pixel, as Chrome places letters
    int q = (int)floorf(pen * f.phases + 0.5f), whole = q >= 0 ? q / f.phases : -((-q + f.phases - 1) / f.phases);
    const FGlyph *g = glyph(f, ch, q - whole * f.phases);
    if (!g) continue;
    int gx = whole + g->x, gy = y + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) blend(gx + i, gy + j, c, b[j * g->w + i]);
    pen += g->adv64 / 64.0f + ls;
  }
  return (int)ceilf(pen);
}

// the Inter labels: 600, 1 px letter-spacing
static int label(int x, int y, uint32_t c, const char *s, float ls = 1) { return text(F_I12, x, y, c, s, ls); }

// ── The design's parts ──────────────────────────────────────────────────────
static void bar(int x, int y, int w, float p, uint32_t c = C_L, uint32_t tc = C_D) {
  if (p < 0) p = 0;
  if (p > 1) p = 1;
  rect(x, y, w, 2, tc);
  rect(x, y, (int)floorf(w * p + 0.5f), 2, c);
}

static void chevron(int x, int y, bool up, uint32_t c) { mask(up ? A_CHEV_UP : A_CHEV_DN, x, y, c); }

// right rail: divider, chevrons and the pill (the press's action)
static void rail(const char *pill, bool up = true, bool dn = true, uint32_t div = C_D) {
  rect(222, 6, 2, 64, div);
  if (up) chevron(245, 8, true, C_L);
  if (pill) {
    mask(A_PILL46, 230, 26, C_L);
    text(F_I12B, 230, 32, C_INK, pill, 0, 46, AL_CENTER);
  }
  if (dn) chevron(245, 60, false, C_L);
}

static void railPage(int page) {
  char t[8];
  snprintf(t, sizeof t, "%d/%d", page + 1, UI_PAGES);
  text(F_I12B, 232, 32, C_G, t, 1, 40, AL_CENTER);
}

// the page stripe on the left: 6 segments
static void stripe(int i) {
  for (int k = 0; k < UI_PAGES; k++) rect(0, 1 + k * 13, 4, 10, k == i ? C_L : C_D);
}

static void accent() { rect(0, 0, 6, 76, C_L); }

// ── Numbers ─────────────────────────────────────────────────────────────────
static void fmt1(char *o, size_t n, int t) {   // 724 -> "72.4"
  if (t == UI_NONE) { snprintf(o, n, "--"); return; }
  int a = t < 0 ? -t : t;
  snprintf(o, n, "%s%d.%d", t < 0 ? "-" : "", a / 10, a % 10);
}
static void sgn1(char *o, size_t n, int t) {   // -3 -> "−0.3", 0 -> "±0.0"
  if (t == UI_NONE) { snprintf(o, n, "--"); return; }
  int a = t < 0 ? -t : t;
  snprintf(o, n, "%s%d.%d", t > 0 ? "+" : t < 0 ? "\xE2\x88\x92" : "\xC2\xB1", a / 10, a % 10);
}
static void mmss(char *o, size_t n, int s) {
  if (s < 0) s = 0;
  snprintf(o, n, "%d:%02d", s / 60, s % 60);
}

// ── Screens ─────────────────────────────────────────────────────────────────
static void welcome(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  text(F_B40, 14, 6, C_L, "HELLO");
  label(14, 54, C_W, "GOAL + UNIT: USE PHONE");
  label(112, 10, C_G, v.wifiLabel);
  // the network or address: smaller if it would reach the rail
  const FFont &f = textW(F_I16B, v.wifiName, 0.5f) <= 108 ? F_I16B : F_I12B;
  text(f, 112, &f == &F_I16B ? 28 : 30, C_L, v.wifiName, &f == &F_I16B ? 0.5f : 0);
  rail("NEXT", false, false);
}

static void today(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_TODAY);
  label(12, 5, C_G, "TODAY");
  char w[12], m[8], s[8], wa[12];
  fmt1(w, sizeof w, v.cur);
  snprintf(m, sizeof m, "%d", v.moveMin);
  snprintf(s, sizeof s, "%d", v.stands);
  snprintf(wa, sizeof wa, "%d/%d", v.water, v.waterGoal);
  const char *lab[4] = {"WEIGHT", "MOVE", "STAND", "WATER"};
  const char *val[4] = {w, m, s, wa};
  static const int TX[4] = {12, 74, 124, 176};
  for (int i = 0; i < 4; i++) {
    label(TX[i], 22, C_G, lab[i], 0.5f);
    text(F_B32, TX[i], 38, i == 0 ? C_L : C_W, val[i]);
  }
  rail(nullptr);
  railPage(UI_TODAY);
}

static void weight(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_WEIGHT);
  char t[24];
  snprintf(t, sizeof t, "WEIGHT \xC2\xB7 %s", v.unit);
  label(12, 5, C_G, t);
  fmt1(t, sizeof t, v.cur);
  text(F_B56, 10, 18, C_L, t);
  const char *rows[3] = {"1 DAY", "7 DAYS", "TO GOAL"};
  for (int i = 0; i < 3; i++) {
    label(112, 6 + i * 22, C_G, rows[i]);
    if (i == 2) fmt1(t, sizeof t, v.toGoal);
    else sgn1(t, sizeof t, i == 0 ? v.day1 : v.day7);
    text(F_B20, 172, 2 + i * 22, C_W, t, 0, 44, AL_RIGHT);
  }
  rect(222, 6, 2, 64, C_D);
  text(F_I12, 232, 8, C_G, "DAYS", 1, 44, AL_CENTER);
  snprintf(t, sizeof t, "%d", v.streak);
  text(F_B40, 232, 24, C_L, t, 0, 44, AL_CENTER);
  bar(12, 70, 200, v.goalProgress);
}

static void input(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  char t[24];
  snprintf(t, sizeof t, "WEIGH-IN \xC2\xB7 %s", v.unit);
  label(14, 5, C_G, t);
  fmt1(t, sizeof t, v.draft);
  int end = text(F_B56, 12, 17, C_L, t);
  int x = end + 6 > 118 ? end + 6 : 118;           // 3-digit weights (lb) push it right
  if (v.last != UI_NONE) {
    sgn1(t, sizeof t, v.draft - v.last);
    text(F_B24, x, 22, C_W, t);
    label(x, 50, C_G, "VS LAST");
  } else {
    text(F_B24, x, 22, C_W, "FIRST");
    label(x, 50, C_G, "WEIGH-IN");
  }
  rail("SAVE");
  if (v.fast) text(F_I12B, 180, 6, C_L, v.fast, 1);
}

static uint8_t cov[SW * SH];   // the trend line's coverage, blended once

static void trend(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_TREND);
  label(12, 4, C_G, "30 DAYS");
  label(84, 4, C_L, "\xE2\x80\x94 7-DAY AVG");

  const int x0 = 12, x1 = 214, y0 = 20, y1 = 68;
  int n = 0, lo = 1 << 30, hi = -(1 << 30);
  float avg[30];
  bool has[30];
  for (int i = 0; i < 30; i++) {
    float s = 0;
    int k = 0;
    for (int j = i - 6; j <= i; j++)
      if (j >= 0 && v.trend[j] != UI_NONE) { s += v.trend[j]; k++; }
    has[i] = v.trend[i] != UI_NONE && k;
    avg[i] = k ? s / k : 0;
    if (v.trend[i] != UI_NONE) {
      n++;
      if (v.trend[i] < lo) lo = v.trend[i];
      if (v.trend[i] > hi) hi = v.trend[i];
    }
  }
  char t[16];
  if (n < 2) {
    label(x0, 36, C_W, "LOG A FEW DAYS");
    label(x0, 52, C_G, "TO SEE YOUR TREND");
  } else {
    // the scale: the data and the goal, half a unit around, at least 7 units high
    if (v.goal != UI_NONE) {
      if (v.goal < lo) lo = v.goal;
      if (v.goal > hi) hi = v.goal;
    }
    float L = lo / 10.0f - 0.5f, H = hi / 10.0f + 0.5f;
    if (H - L < 7) H = L + 7;
    if (H - L > 40) L = H - 40;
    auto X = [&](int i) { return (int)floorf(x0 + i * (x1 - x0) / 29.0f + 0.5f); };
    auto Y = [&](float val) { return (int)floorf(y0 + (H - val) / (H - L) * (y1 - y0) + 0.5f); };
    if (v.goal != UI_NONE) {                   // goal: 2 px, 4 on / 3 off
      int gy = Y(v.goal / 10.0f);
      if (gy >= y0 - 1 && gy <= y1 + 1)
        for (int x = x0; x < x1; x++)
          if ((x - x0) % 7 < 4) { rect(x, gy - 1, 1, 2, C_W); }
    }
    for (int i = 0; i < 30; i++)
      if (v.trend[i] != UI_NONE) rect(X(i) - 1, Y(v.trend[i] / 10.0f) - 1, 2, 2, C_G);
    // the 7-day average: a 2 px anti-aliased line through the days with a weigh-in
    memset(cov, 0, sizeof cov);
    int px = -1, py = 0;
    for (int i = 0; i < 30; i++) {
      if (!has[i]) continue;
      int qx = X(i), qy = Y(avg[i] / 10.0f);
      if (px >= 0) {
        float dx = qx - px, dy = qy - py, len2 = dx * dx + dy * dy;
        int bx0 = (px < qx ? px : qx) - 2, bx1 = (px > qx ? px : qx) + 2;
        int by0 = (py < qy ? py : qy) - 2, by1 = (py > qy ? py : qy) + 2;
        for (int y = by0; y <= by1; y++)
          for (int x = bx0; x <= bx1; x++) {
            if (x < 0 || y < 0 || x >= SW || y >= SH) continue;
            float cx = x + 0.5f - px, cy = y + 0.5f - py;
            float u = len2 > 0 ? (cx * dx + cy * dy) / len2 : 0;
            if (u < 0) u = 0;
            if (u > 1) u = 1;
            float ex = cx - u * dx, ey = cy - u * dy;
            float a = 1.5f - sqrtf(ex * ex + ey * ey);
            int c = a <= 0 ? 0 : a >= 1 ? 255 : (int)(a * 255);
            if (c > cov[y * SW + x]) cov[y * SW + x] = c;
          }
      }
      px = qx;
      py = qy;
    }
    for (int y = 0; y < SH; y++)
      for (int x = 0; x < SW; x++)
        if (cov[y * SW + x]) blend(x, y, C_L, cov[y * SW + x]);
  }
  rect(222, 6, 2, 64, C_D);
  label(230, 6, C_G, "AVG");
  fmt1(t, sizeof t, v.avgNow);
  text(F_B24, 230, 20, C_L, t);
  label(230, 48, C_W, "GOAL");
  fmt1(t, sizeof t, v.goal);
  text(F_I12B, 230, 60, C_W, t, 1);
}

static void celebrate(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  label(14, 5, C_G, "MILESTONE");
  int end = text(F_B56, 12, 17, C_L, v.celebBig);
  int x = end + 6 > 108 ? end + 6 : 108;
  text(F_B24, x, 26, C_W, v.celebLine);
  label(x, 52, C_G, v.celebSub);
  int f = v.spark & 7;
  mask(*A_SPARK_L[f], 186, 0, C_L);
  mask(*A_SPARK_W[f], 186, 0, C_W);
  text(F_I12B, 236, 62, C_G, "OK \xE2\x97\x8F", 1);
}

static void train(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_TRAIN);
  label(12, 5, C_G, "WORKOUT");
  text(F_B40, 10, 18, C_W, "TRAIN");
  char t[24];
  snprintf(t, sizeof t, "TODAY %d MIN", v.moveMin);
  label(12, 60, C_G, t);
  bar(122, 64, 92, v.moveGoal ? (float)v.moveMin / v.moveGoal : 1);
  snprintf(t, sizeof t, "GOAL %d", v.moveGoal);
  label(122, 46, C_G, t);
  rail("GO");
}

static void choose(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  char t[24];
  snprintf(t, sizeof t, "CHOOSE \xC2\xB7 %d/%d", v.preset + 1, v.presetCount);
  label(14, 5, C_G, t);
  text(F_B40, 12, 18, C_L, v.presetName);
  label(14, 60, C_W, v.presetDetail);
  if (v.presetTotal[0]) text(F_B24, 150, 22, C_W, v.presetTotal);
  rail("START");
}

static void run(const FitView &v) {
  bool last = v.last3;
  uint32_t bg = last ? C_BG : v.work ? C_L : C_CO, fg = last ? C_L : v.work ? C_INK : C_W,
           sub = last ? C_G : v.work ? C_LD : C_CG;
  rect(0, 0, SW, SH, bg);
  text(F_B24, 8, 6, last ? (v.work ? C_L : C_REST3) : fg, v.plank ? "PLANK" : v.work ? "WORK" : "REST", 1);
  char t[24];
  if (!v.plank) {
    snprintf(t, sizeof t, "ROUND %d / %d", v.round, v.rounds);
    label(8, 36, sub, t);
    snprintf(t, sizeof t, "NEXT %s", v.next);
    label(8, 54, sub, t);
  } else if (v.best[0]) {
    snprintf(t, sizeof t, "BEST %s", v.best);
    label(8, 36, sub, t);
  }
  if (last) {
    int k = v.last3Digit < 1 ? 1 : v.last3Digit > 3 ? 3 : v.last3Digit;
    if (v.pulse >= 0 && v.pulse < 5) mask(*A_PULSE[k - 1][v.pulse], 0, 0, C_L);
    else {
      snprintf(t, sizeof t, "%d", k);
      text(F_B72, 150, 2, C_L, t, 0, 126, AL_RIGHT);
    }
    for (int i = 0; i < 3; i++) rect(150 + i * 12, 64, 8, 4, i < k ? C_L : C_D);
  } else {
    mmss(t, sizeof t, v.timerSec);
    text(F_B72, 150, 2, fg, t, 0, 126, AL_RIGHT);
  }
  float p = v.progress < 0 ? 0 : v.progress > 1 ? 1 : v.progress;
  rect(0, 72, SW, 4, last ? C_D : v.work ? C_LT : C_CD);
  rect(0, 72, (int)floorf(SW * p + 0.5f), 4, last ? C_L : fg);
  if (v.paused) {
    rect(150, 0, 134, 72, bg);
    text(F_B32, 150, 22, fg, "PAUSED", 0, 126, AL_RIGHT);
  }
}

static void done(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  label(14, 5, C_G, "WORKOUT DONE");
  char t[16];
  mmss(t, sizeof t, v.doneSec);
  int end = text(F_B56, 12, 17, C_L, t);
  int x = end + 6 > 112 ? end + 6 : 112;
  label(x, 22, C_G, "TODAY");
  snprintf(t, sizeof t, "%d MIN", v.moveMin);
  text(F_B32, x, 36, C_W, t);
  rail("OK", false, false);
}

static void stand(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_STAND);
  label(12, 5, C_G, "STAND");
  char t[8];
  snprintf(t, sizeof t, "%d", v.stands);
  int end = text(F_B56, 10, 18, C_W, t);
  label(end + 8 > 48 ? end + 8 : 48, 52, C_G, "TIMES");
  label(110, 22, C_G, v.standLabel);
  text(F_B32, 110, 36, C_L, v.standValue);
  rail(nullptr);
  railPage(UI_STAND);
}

static void alert(const FitView &v) {
  rect(0, 0, SW, SH, C_L);
  char t[24];
  snprintf(t, sizeof t, "%d MIN SEATED", v.sitMin);
  text(F_I12B, 10, 5, C_LD, t, 1);
  text(F_B48, 8, 18, C_INK, "STAND UP");
  text(F_I12B, 10, 62, C_LD, "\xE2\x96\xBC 1-MIN STRETCH", 1);
  rect(222, 6, 2, 64, C_LD);
  mask(A_PILL48, 230, 26, C_INK);
  text(F_I12B, 230, 32, C_L, "I'M UP", 0, 48, AL_CENTER);
  chevron(247, 60, false, C_INK);
}

static const char *const MOVES[4] = {"REACH UP", "LEAN LEFT", "LEAN RIGHT", "SHOULDER ROLL"};

static void stretch(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  int i = v.stretchStep < 0 ? 0 : v.stretchStep > 3 ? 3 : v.stretchStep;
  mask(*A_FIG[i], 12, 6, C_L);
  char t[32];
  snprintf(t, sizeof t, "STEP %d / 4 \xC2\xB7 BREATHE", i + 1);
  label(62, 6, C_G, t);
  if (textW(F_B32, MOVES[i], 0) <= 158) text(F_B32, 60, 22, C_W, MOVES[i]);
  else text(F_B24, 60, 27, C_W, MOVES[i]);        // SHOULDER ROLL: smaller, clear of the timer
  bar(62, 64, 150, v.stretchProgress);
  rect(222, 6, 2, 64, C_D);
  mmss(t, sizeof t, v.stretchLeft);
  text(F_B32, 226, 22, C_L, t, 0, 54, AL_CENTER);
  text(F_I12, 226, 58, C_G, "\xE2\x97\x8F SKIP", 1, 54, AL_CENTER);
}

static void water(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  stripe(UI_WATER);
  label(12, 5, C_G, "WATER \xC2\xB7 CUPS");
  char t[24];
  snprintf(t, sizeof t, "%d", v.water);
  text(F_B56, 10, 18, C_L, t);
  snprintf(t, sizeof t, "/%d", v.waterGoal);
  text(F_B32, v.water >= 10 ? 66 : 40, 40, C_G, t);
  int cups = v.waterGoal < 8 ? v.waterGoal : 8;
  for (int i = 0; i < cups; i++) {
    bool full = i < v.water;
    mask(full ? A_CUP_FULL : A_CUP_EMPTY, 100 + i * 15, 30, full ? C_L : C_D);
  }
  bool met = v.water >= v.waterGoal;
  if (met) snprintf(t, sizeof t, "GOAL MET");
  else snprintf(t, sizeof t, "%d TO GO", v.waterGoal - v.water);
  label(100, 56, met ? C_L : C_G, t);
  rail("+1");
}

static void menu(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  int top = v.sel - 1;
  if (top > v.itemCount - 3) top = v.itemCount - 3;
  if (top < 0) top = 0;
  for (int k = 0; k < 3 && top + k < v.itemCount; k++) {
    int i = top + k, y = 3 + k * 24;
    bool on = i == v.sel;
    if (on) mask(A_ROW, 4, y, C_L);
    text(F_B20, 12, y + 3, on ? C_INK : C_W, v.items[i], 0.5f);
    if (v.values[i]) text(F_I12B, 150, y + 5, on ? C_INK : C_G, v.values[i], 1, 60, AL_RIGHT);
  }
  rail("OK");
}

static void message(const FitView &v) {
  rect(0, 0, SW, SH, C_BG);
  accent();
  text(F_B40, 14, 10, C_L, v.msgTitle);
  label(14, 56, C_W, v.msgLine);
}

void uiDraw(uint16_t *frame, const FitView &v) {
  fb = frame;
  switch (v.screen) {
    case UI_TODAY: today(v); break;
    case UI_WEIGHT: weight(v); break;
    case UI_TREND: trend(v); break;
    case UI_TRAIN: train(v); break;
    case UI_STAND: stand(v); break;
    case UI_WATER: water(v); break;
    case UI_WELCOME: welcome(v); break;
    case UI_INPUT: input(v); break;
    case UI_CELEB: celebrate(v); break;
    case UI_SELECT: choose(v); break;
    case UI_RUN: run(v); break;
    case UI_DONE: done(v); break;
    case UI_ALERT: alert(v); break;
    case UI_STRETCH: stretch(v); break;
    case UI_MENU: menu(v); break;
    case UI_MESSAGE: message(v); break;
  }
}
