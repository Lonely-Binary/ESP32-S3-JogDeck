// AgentLight drawing. Positions, colours and timings are the design's
// ("A - ON AIR lightbox", 284 x 76): see the README's design notes.
// Text is placed by the top of its capitals: text(F, x, y, ...) puts the top
// of an "H" on row y, as the design's spec table gives it.
#include "Ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "Assets.h"

// ── Colours (the design's palette, already RGB565) ───────────────────────────
static constexpr uint16_t C(uint32_t rgb) {
  return (uint16_t)(((((rgb >> 16) & 255) * 31 + 127) / 255) << 11 | ((((rgb >> 8) & 255) * 63 + 127) / 255) << 5 |
                    (((rgb & 255) * 31 + 127) / 255));
}
static const uint16_t BG = 0, PANEL = C(0x101418), LINE = C(0x292C31), TEXT = C(0xE7E3DE), DIM = C(0x8C867B);
static const uint16_t FAINT = C(0x4A4542), ORANGE = C(0xFF8A21), INK = C(0x180C00), INK_SOFT = C(0x5A2C00);
static const uint16_t BLUE = C(0x4A8EFF), BLUE2 = C(0x2F5BAA), BLUE3 = C(0x1E3A6E), CYAN = C(0x31E7D6);
static const uint16_t GREEN = C(0x39DB84), RED = C(0xFF4D4A), AMBER = C(0xFFC38C), WHITE = 0xFFFF;

static uint16_t stateColour(AgState s) {
  switch (s) {
    case AG_WAITING: return ORANGE;
    case AG_ERROR: return RED;
    case AG_WORKING: return CYAN;
    case AG_THINKING: return BLUE;
    case AG_DONE: return GREEN;
    default: return DIM;
  }
}

// ── Pixels ───────────────────────────────────────────────────────────────────
static uint16_t *F;
static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

static uint16_t mix(uint16_t a, uint16_t b, int alpha) {    // b over a, alpha 0..256
  if (alpha <= 0) return a;
  if (alpha >= 256) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int r = ar + (((br - ar) * alpha + 128) >> 8), g = ag + (((bg - ag) * alpha + 128) >> 8);
  int bl = ab + (((bb - ab) * alpha + 128) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | bl);
}
static inline void px(int x, int y, uint16_t c) {
  if (x >= 0 && x < UI_W && y >= 0 && y < UI_H) F[y * UI_W + x] = c;
}
static inline void pxa(int x, int y, uint16_t c, int alpha) {
  if (x >= 0 && x < UI_W && y >= 0 && y < UI_H) F[y * UI_W + x] = mix(F[y * UI_W + x], c, alpha);
}
// b over a with a fractional alpha (0..1), ordered dither so soft light has no bands
static inline void pxDither(int x, int y, uint16_t c, float a) {
  if (x < 0 || x >= UI_W || y < 0 || y >= UI_H || a <= 0) return;
  if (a > 1) a = 1;
  uint16_t o = F[y * UI_W + x];
  float d = BAYER[(y & 3) * 4 + (x & 3)] / 16.0f - 0.5f;
  float r = (o >> 11) + (float)((c >> 11) - (o >> 11)) * a;
  float g = ((o >> 5) & 63) + (float)(((c >> 5) & 63) - ((o >> 5) & 63)) * a;
  float b = (o & 31) + (float)((c & 31) - (o & 31)) * a;
  int ri = (int)floorf(r + d + 0.5f), gi = (int)floorf(g + d + 0.5f), bi = (int)floorf(b + d + 0.5f);
  ri = ri < 0 ? 0 : ri > 31 ? 31 : ri;
  gi = gi < 0 ? 0 : gi > 63 ? 63 : gi;
  bi = bi < 0 ? 0 : bi > 31 ? 31 : bi;
  F[y * UI_W + x] = (uint16_t)(ri << 11 | gi << 5 | bi);
}
static void rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) px(i, j, c);
}
// A rectangle with round corners of radius r (edges anti-aliased)
static void rrect(int x, int y, int w, int h, int r, uint16_t c) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      float cx = i < r ? r - (i + 0.5f) : (i >= w - r ? (i + 0.5f) - (w - r) : 0);
      float cy = j < r ? r - (j + 0.5f) : (j >= h - r ? (j + 0.5f) - (h - r) : 0);
      if (cx > 0 && cy > 0) {
        float cov = r - sqrtf(cx * cx + cy * cy) + 0.5f;
        if (cov <= 0) continue;
        if (cov < 1) { pxa(x + i, y + j, c, (int)(cov * 256)); continue; }
      }
      px(x + i, y + j, c);
    }
}
// The soft light around a box: a canvas shadowBlur of `blur` px (a Gaussian
// of sigma blur / 2), at strength 0..1. Drawn before the box itself.
static void glow(int x, int y, int w, int h, uint16_t c, float blur, float strength) {
  float s = blur / 2;
  if (s < 0.5f) return;
  int m = (int)ceilf(s * 3);
  float ex[UI_W], ey[UI_H];
  const float k = 1.0f / (s * 1.41421356f);
  for (int i = x - m; i < x + w + m; i++)
    if (i >= 0 && i < UI_W) ex[i] = 0.5f * (erff((i + 0.5f - x) * k) - erff((i + 0.5f - x - w) * k));
  for (int j = y - m; j < y + h + m; j++)
    if (j >= 0 && j < UI_H) ey[j] = 0.5f * (erff((j + 0.5f - y) * k) - erff((j + 0.5f - y - h) * k));
  for (int j = y - m; j < y + h + m; j++) {
    if (j < 0 || j >= UI_H) continue;
    for (int i = x - m; i < x + w + m; i++) {
      if (i < 0 || i >= UI_W) continue;
      if (i >= x && i < x + w && j >= y && j < y + h) continue;   // under the box
      pxDither(i, j, c, ex[i] * ey[j] * strength);
    }
  }
}

// ── Pixel icons (the design's, 1 = lit) ──────────────────────────────────────
struct Icon { uint8_t w, h; const char *rows; };
static const Icon IC_SPARK = {10, 10,
  "....##...." ".#..##..#." "..#.##.#.." "....##...." "##########"
  "##########" "....##...." "..#.##.#.." ".#..##..#." "....##...."};
static const Icon IC_EDIT = {16, 16,
  "..............##" ".............###" "............###." "...........###.." "..........###..."
  ".........###...." "........###....." ".......###......" "......###......." ".....###........"
  "....###........." "...###.........." "..###..........." ".##............." "###............."
  "##.............."};
static const Icon IC_RUN = {16, 16,
  "................" "##.............." ".##............." "..##............" "...##..........."
  "....##.........." "...##..........." "..##............" ".##............." "##.............."
  "................" "................" "......#########." "......#########." "................"
  "................"};
static const Icon IC_READ = {16, 16,
  "..#########....." "..#.......##...." "..#.......#.#..." "..#.......####.." "..#..........#.."
  "..#.######...#.." "..#..........#.." "..#.########.#.." "..#..........#.." "..#.#######..#.."
  "..#..........#.." "..#.#####....#.." "..#..........#.." "..#..........#.." "..############.."
  "................"};
static const Icon IC_CHECK = {16, 16,
  "................" "................" "................" "..............##" ".............###"
  "............###." "...........###.." "##........###..." "###......###...." ".###....###....."
  "..###..###......" "...######......." "....####........" ".....##........." "................"
  "................"};
static const Icon IC_CROSS = {16, 16,
  "................" ".##..........##." ".###........###." "..###......###.." "...###....###..."
  "....###..###...." ".....######....." "......####......" "......####......" ".....######....."
  "....###..###...." "...###....###..." "..###......###.." ".###........###." ".##..........##."
  "................"};
static const Icon IC_PLUG = {16, 16,
  "................" "....#....#......" "....#....#......" "....#....#......" "..##########...."
  "..#........#...." "..#........#...." "..#........#...." "...#......#....." "....######......"
  ".......#........" ".......#........" ".......#....##.." "........####...." "................"
  "................"};
static const Icon IC_PRESS = {8, 7, "..####.." ".######." "########" "##.##.##" "########" ".######." "..####.."};
static const Icon IC_UP = {8, 4, "...##..." "..####.." ".######." "########"};
static const Icon IC_DOWN = {8, 4, "########" ".######." "..####.." "...##..."};
static const Icon IC_MOON = {10, 10,
  "...####..." ".###......" "###......." "##........" "##........"
  "##........" "###......." ".###....#." "..######.." "...####..."};

static void icon(const Icon &ic, int x, int y, uint16_t c, int cols = 99) {
  for (int r = 0; r < ic.h; r++)
    for (int k = 0; k < ic.w && k < cols; k++)
      if (ic.rows[r * ic.w + k] == '#') px(x + k, y + r, c);
}

// ── Text ─────────────────────────────────────────────────────────────────────
static uint16_t nextCode(const char *&s) {     // UTF-8, enough for … and ·
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return (uint16_t)(((c & 0x1F) << 6) | (*s++ & 0x3F));
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    uint16_t u = (uint16_t)(((c & 0x0F) << 12) | ((s[0] & 0x3F) << 6) | (s[1] & 0x3F));
    s += 2;
    return u;
  }
  return '?';
}
static const AGlyph *glyphOf(const AFont &f, uint16_t code) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return &f.glyphs[i];
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == '?') return &f.glyphs[i];
  return &f.glyphs[0];
}
static int textW(const AFont &f, const char *s) {
  int pen = 0;
  while (*s) pen += glyphOf(f, nextCode(s))->adv16;
  return (pen + 8) >> 4;
}
// Draw s with the top of its capitals on row y. Returns the x after it.
static int text(const AFont &f, int x, int y, const char *s, uint16_t col) {
  int base = y + f.capH;
  int pen = x * 16;
  while (*s) {
    const AGlyph *g = glyphOf(f, nextCode(s));
    int gx = ((pen + 8) >> 4) + g->x, gy = base + g->y;
    const uint8_t *b = f.bits + g->at;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++) {
        uint8_t a = b[j * g->w + i];
        if (a) pxa(gx + i, gy + j, col, a == 255 ? 256 : a);
      }
    pen += g->adv16;
  }
  return (pen + 8) >> 4;
}
static bool hasGlyph(const AFont &f, uint16_t code) {
  for (int i = 0; i < f.count; i++)
    if (f.glyphs[i].code == code) return true;
  return false;
}
// s cut from the end to fit maxW, with "…" (the design's fit())
static void fit(const AFont &f, const char *s, int maxW, char *out, size_t n) {
  snprintf(out, n, "%s", s);
  if (textW(f, out) <= maxW) return;
  const char *ell = hasGlyph(f, 0x2026) ? "\xE2\x80\xA6" : ".";
  size_t len = strlen(out);
  while (len > 0) {
    len--;
    while (len > 0 && ((uint8_t)out[len] & 0xC0) == 0x80) len--;   // whole characters
    char tmp[128];
    snprintf(tmp, sizeof tmp, "%.*s%s", (int)len, out, ell);
    if (textW(f, tmp) <= maxW) { snprintf(out, n, "%s", tmp); return; }
  }
  snprintf(out, n, "%s", ell);
}
static int textFit(const AFont &f, int x, int y, const char *s, uint16_t col, int maxW) {
  char buf[128];
  fit(f, s, maxW, buf, sizeof buf);
  return text(f, x, y, buf, col);
}
// A path too long to show keeps its file name: "…/websocket_client.cpp"
static void fitPath(const AFont &f, const char *s, int maxW, char *out, size_t n) {
  snprintf(out, n, "%s", s);
  if (textW(f, out) <= maxW || strchr(s, ' ') || !strchr(s, '/')) { fit(f, s, maxW, out, n); return; }
  for (const char *p = s; *p; p++) {
    if (*p != '/' || !p[1]) continue;
    char tmp[128];
    snprintf(tmp, sizeof tmp, "\xE2\x80\xA6%s", p);
    if (textW(f, tmp) <= maxW) { snprintf(out, n, "%s", tmp); return; }
  }
  const char *name = strrchr(s, '/');
  fit(f, name && name[1] ? name + 1 : s, maxW, out, n);
}

// A project name too long to show drops the usual first words ("ESP32-S3-",
// "LonelyBinary"), then is cut at the end: "HUB75-RGB-Ma…"
static void fitName(const AFont &f, const char *s, int maxW, char *out, size_t n) {
  static const char *const COMMON[] = {"esp32s3", "esp32", "s3", "lonelybinary", "lonely", "binary", "lb",
                                       "arduino", "my", "the", "project"};
  const char *p = s;
  for (bool again = true; again && textW(f, p) > maxW;) {
    again = false;
    for (const char *w : COMMON) {
      size_t k = strlen(w);
      if (strncasecmp(p, w, k) || strlen(p) < k + 3) continue;
      char next = p[k];
      bool sep = next == '-' || next == '_' || next == '.' || next == ' ';
      bool camel = next >= 'A' && next <= 'Z' && p[k - 1] >= 'a' && p[k - 1] <= 'z';
      if (!sep && !camel) continue;
      p += k + (sep ? 1 : 0);
      again = true;
      break;
    }
  }
  fit(f, p, maxW, out, n);
}
static int nameFit(const AFont &f, int x, int y, const char *s, uint16_t col, int maxW) {
  char buf[64];
  fitName(f, s, maxW, buf, sizeof buf);
  return text(f, x, y, buf, col);
}
// "now", "3m", "2h", "4d"
static void ago(char *out, size_t n, uint32_t sec) {
  if (sec < 60) snprintf(out, n, "now");
  else if (sec < 3600) snprintf(out, n, "%um", (unsigned)(sec / 60));
  else if (sec < 86400) snprintf(out, n, "%uh", (unsigned)(sec / 3600));
  else snprintf(out, n, "%ud", (unsigned)(sec / 86400));
}
// 75 min -> "1h15", 12 min -> "12m", 40 s -> "40s"
static void span(char *out, size_t n, uint32_t sec) {
  if (sec < 60) snprintf(out, n, "%us", (unsigned)sec);
  else if (sec < 3600) snprintf(out, n, "%um", (unsigned)(sec / 60));
  else snprintf(out, n, "%uh%02u", (unsigned)(sec / 3600), (unsigned)(sec / 60 % 60));
}

void uiClock(char *out, size_t n, uint32_t sec) {
  uint32_t m = sec / 60;
  if (m < 100) snprintf(out, n, "%02u:%02u", (unsigned)m, (unsigned)(sec % 60));
  else snprintf(out, n, "%uh%02u", (unsigned)(m / 60), (unsigned)(m % 60));
}

// ── The right column: tool, time, context, project ───────────────────────────
static void rightCol(const UiSession &s, uint16_t iconCol) {
  icon(IC_SPARK, 208, 4, iconCol);
  textFit(F_O12S, 222, 4, s.codex ? "CODEX" : "CLAUDE", TEXT, 58);
  char t[12];
  uiClock(t, sizeof t, s.elapsed);
  text(F_O24S, 208, 24, t, TEXT);
  nameFit(F_J12, 208, 58, s.project, DIM, 72);
  if (s.ctx >= 0) {
    rect(208, 52, 72, 2, LINE);
    rect(208, 52, (72 * (s.ctx > 100 ? 100 : s.ctx) + 50) / 100, 2, s.ctx > 85 ? RED : DIM);
  }
}

// ── Screens ──────────────────────────────────────────────────────────────────
static void drawWaiting(const UiSession &s, uint32_t now, bool v2) {
  const int bw = v2 ? 176 : 196;
  if (s.dismissed) {                         // pressed away: a 2 px outline, still
    rrect(4, 4, bw, 44, 4, ORANGE);
    rrect(6, 6, bw - 4, 40, 3, BG);
  } else {                                   // the lightbox breathes, once a second
    float k = sinf((now % 1000) / 1000.0f * 6.2831853f) * 0.5f + 0.5f;
    glow(4, 4, bw, 44, ORANGE, 6 + 6 * k, 0.55f + 0.45f * k);
    rrect(4, 4, bw, 44, 4, ORANGE);
  }
  const AFont &hf = v2 ? F_O32B : F_O34B;
  text(hf, 12, 4 + (44 - hf.capH) / 2, "NEEDS YOU", s.dismissed ? ORANGE : INK);
  textFit(F_J12, 4, 58, s.text, AMBER, bw);
  if (!v2) { rightCol(s, ORANGE); return; }
  icon(IC_PRESS, 214, 8, GREEN);
  text(F_O12S, 226, 8, "PRESS", DIM);
  text(F_O14B, 226, 22, "ALLOW", GREEN);
  icon(IC_DOWN, 214, 46, RED);
  text(F_O12S, 226, 42, "DOWN", DIM);
  text(F_O14B, 226, 56, "DENY", RED);
  rect(188, 4, 1, 68, LINE);
}

static void wave(int x, int y, float t) {      // 25 bars running right to left, 1 s
  float ph = t * 6.2831853f;
  for (int i = 0; i < 25; i++) {
    float a = sinf(ph - i * 0.45f) * 0.5f + 0.5f;
    int h = 2 + (int)lroundf(a * 10);
    uint16_t c = a > 0.66f ? BLUE : a > 0.33f ? BLUE2 : BLUE3;
    rect(x + i * 8, y + 8 - h / 2, 4, h, c);
  }
}

static void drawThinking(const UiSession &s, uint32_t now) {
  text(F_O24B, 4, 6, "THINKING", BLUE);
  nameFit(F_J12, 4, 32, s.text[0] ? s.text : s.project, DIM, 196);
  wave(4, 50, (now % 100000) / 1000.0f);
  rightCol(s, ORANGE);
}

static void drawWorking(const UiSession &s, uint32_t now) {
  const char *v = s.verb[0] ? s.verb : "WORK";
  const Icon &ic = (!strcmp(v, "EDIT") || !strcmp(v, "WRITE")) ? IC_EDIT : !strcmp(v, "RUN") ? IC_RUN : IC_READ;
  icon(ic, 4, 6, CYAN);
  text(F_O24B, 26, 6, v, CYAN);
  char t[128];
  fitPath(F_J14, s.target, 196, t, sizeof t);
  text(F_J14, 4, 38, t, TEXT);
  float p = (now % 533) / 533.0f;            // the scan bar, 0.53 s across
  rect(4, 66, 196, 2, PANEL);
  rect(4 + (int)lroundf(p * 164), 66, 32, 2, CYAN);
  rightCol(s, ORANGE);
}

static void drawDone(const UiSession &s, uint32_t now) {
  uint32_t t = now - s.since;
  int f = t / 50 > 6 ? 6 : (int)(t / 50);    // the tick draws in, 6 x 50 ms
  icon(IC_CHECK, 4, 8, GREEN, (16 * f + 3) / 6);
  text(F_O34B, 26, 4, "DONE", GREEN);
  float u = t >= 330 ? 1 : t / 330.0f;       // the line, 0.33 s ease-out
  rect(4, 50, (int)lroundf(196 * (1 - powf(1 - u, 3))), 2, GREEN);
  char sum[64], clk[12];
  uiClock(clk, sizeof clk, s.elapsed);
  if (s.files > 0) snprintf(sum, sizeof sum, "in %s \xC2\xB7 %d file%s changed", clk, s.files, s.files == 1 ? "" : "s");
  else snprintf(sum, sizeof sum, "in %s", clk);
  textFit(F_J12, 4, 58, sum, TEXT, 196);
  rightCol(s, GREEN);
}

static void drawError(const UiSession &s, uint32_t now) {
  uint32_t t = now - s.since;
  if (t > 2400 || (t / 400) % 2 == 0) icon(IC_CROSS, 4, 8, RED);   // blinks 3 times
  text(F_O34B, 26, 4, "ERROR", RED);
  textFit(F_J12, 4, 42, s.text[0] ? s.text : "The turn stopped", TEXT, 196);
  text(F_O12S, 4, 58, "press to clear", DIM);
  rightCol(s, RED);
}

static const char *stateWord(AgState s) {
  switch (s) {
    case AG_WAITING: return "WAITING";
    case AG_ERROR: return "ERROR";
    case AG_WORKING: return "WORKING";
    case AG_THINKING: return "THINKING";
    case AG_DONE: return "DONE";
    default: return "IDLE";
  }
}

// Every agent idle: the clock and date on the left, the sessions heard from
// last on the right, today's numbers along the bottom.
static void drawIdle(const UiView &v, uint32_t now) {
  char hh[4], mm[4];
  if (v.haveTime) { snprintf(hh, 4, "%02d", v.hh); snprintf(mm, 4, "%02d", v.mm); }
  else { strcpy(hh, "--"); strcpy(mm, "--"); }
  int w1 = textW(F_O34B, hh);
  text(F_O34B, 4, 6, hh, TEXT);
  if (!v.haveTime || (now / 500) % 2 == 0) { rect(4 + w1 + 2, 13, 3, 3, TEXT); rect(4 + w1 + 2, 25, 3, 3, TEXT); }
  text(F_O34B, 4 + w1 + 8, 6, mm, TEXT);
  if (v.quiet) { icon(IC_MOON, 4, 40, DIM); text(F_O12S, 18, 40, "QUIET", DIM); }
  else textFit(F_O12S, 4, 40, v.date, DIM, 80);
  rect(90, 4, 1, 46, LINE);

  // the last sessions: a square in the colour of how it ended, the project, DONE 3m
  if (v.recentCount == 0) text(F_O12S, 98, 8, "NO SESSIONS YET", DIM);
  for (int i = 0; i < v.recentCount && i < 3; i++) {
    const UiView::Recent &r = v.recent[i];
    int y = 6 + i * 16;
    uint16_t col = r.result == AG_IDLE ? FAINT : stateColour(r.result);
    rrect(98, y + 1, 7, 7, 1, col);
    nameFit(F_J12, 111, y, r.project, i == 0 ? TEXT : DIM, 104);
    char a[8];
    ago(a, sizeof a, r.ageSec);
    int aw = textW(F_O12S, a);
    text(F_O12S, 280 - aw, y, a, DIM);
    const char *wd = stateWord(r.result);
    text(F_O12S, 280 - aw - 6 - textW(F_O12S, wd), y, wd, r.result == AG_IDLE ? DIM : col);
  }

  // today: DONE  ·  agent time  ·  longest turn
  rect(4, 55, 276, 1, LINE);
  char n1[12], n2[12], n3[12];
  snprintf(n1, sizeof n1, "%d", v.doneToday);
  span(n2, sizeof n2, v.agentSecToday);
  span(n3, sizeof n3, v.longestSecToday);
  int x = 4;
  x = text(F_O14B, x, 61, n1, GREEN) + 4;
  x = text(F_O12S, x, 63, "DONE TODAY", DIM) + 16;
  x = text(F_O14B, x, 61, n2, TEXT) + 4;
  x = text(F_O12S, x, 63, "AGENT TIME", DIM) + 16;
  x = text(F_O14B, x, 61, n3, TEXT) + 4;
  text(F_O12S, x, 63, "LONGEST", DIM);
}

// One idle session picked with the wheel: what it did last
static void drawIdleSession(const UiSession &s) {
  text(F_O24B, 4, 6, "IDLE", DIM);
  textFit(F_O12S, 4 + textW(F_O24B, "IDLE") + 10, 15, "waiting for a prompt", FAINT, 120);
  nameFit(F_J12, 4, 38, s.text[0] ? s.text : s.project, TEXT, 196);
  if (s.elapsed > 0) {
    char sum[64], clk[12];
    uiClock(clk, sizeof clk, s.elapsed);
    if (s.files > 0) snprintf(sum, sizeof sum, "last turn %s \xC2\xB7 %d file%s", clk, s.files, s.files == 1 ? "" : "s");
    else snprintf(sum, sizeof sum, "last turn %s", clk);
    textFit(F_J12, 4, 58, sum, DIM, 196);
  }
  rightCol(s, DIM);
}

// What a list row says after the project: the tool and file, the prompt, the question
static void rowDetail(const UiSession &s, char *out, size_t n, const AFont &f, int maxW) {
  char tmp[128];
  switch (s.state) {
    case AG_WORKING: {
      const char *name = strrchr(s.target, '/');
      snprintf(tmp, sizeof tmp, "%s %s", s.verb[0] ? s.verb : "WORK", strchr(s.target, ' ') || !name ? s.target : name + 1);
      break;
    }
    case AG_DONE:
      if (s.files > 0) snprintf(tmp, sizeof tmp, "%d file%s changed", s.files, s.files == 1 ? "" : "s");
      else snprintf(tmp, sizeof tmp, "finished");
      break;
    case AG_IDLE: snprintf(tmp, sizeof tmp, "%s", s.text[0] ? s.text : "waiting for a prompt"); break;
    default: snprintf(tmp, sizeof tmp, "%s", s.text); break;
  }
  for (char *p = tmp; *p; p++)                 // "RUN  git push" -> "RUN git push"
    if (p[0] == ' ' && p[1] == ' ') { memmove(p, p + 1, strlen(p)); p--; }
  fit(f, tmp, maxW, out, n);
}

// The sessions, most urgent first, filling the screen: 2 rows of two lines,
// or 3 to 4 rows of one line
static void drawList(const UiView &v) {
  int n = v.rowCount > 4 ? 4 : v.rowCount;
  if (n <= 0) return;
  int gap = n > 3 ? 2 : 4;
  int rh = (68 - gap * (n - 1)) / n;
  bool tall = rh >= 30;
  for (int i = 0; i < n; i++) {
    const UiSession &s = *v.rows[i];
    int y = 4 + i * (rh + gap);
    bool hot = s.state == AG_WAITING && !s.dismissed;
    uint16_t col = stateColour(s.state);
    if (hot) {
      glow(4, y, 262, rh, ORANGE, 6, 1);
      rrect(4, y, 262, rh, 3, ORANGE);
    } else {
      rrect(4, y, 262, rh, 3, PANEL);
      rect(8, y + 3, 4, rh - 6, col);
    }
    if (i == v.cursor) rect(1, y, 2, rh, TEXT);
    uint16_t ink = hot ? INK : TEXT, sub = hot ? INK_SOFT : DIM;
    int ty = tall ? y + 5 : y + (rh - 10) / 2;
    text(F_O12B, hot ? 10 : 18, ty, stateWord(s.state), hot ? ink : col);
    char t[12], d[96];
    if (s.state == AG_IDLE) t[0] = 0;
    else uiClock(t, sizeof t, s.elapsed);
    int tw = textW(F_O12S, t);
    text(F_O12S, 262 - tw, ty, t, ink);
    if (tall) {
      nameFit(F_J12, 80, ty, s.project, ink, 176 - tw);
      rowDetail(s, d, sizeof d, F_J12, 196);
      text(F_J12, hot ? 10 : 18, ty + 14, d, sub);
      const char *ag = s.codex ? "CODEX" : "CLAUDE";
      text(F_O12S, 262 - textW(F_O12S, ag), ty + 14, ag, hot ? INK_SOFT : FAINT);
    } else {
      nameFit(F_J12, 72, ty, s.project, ink, 68);
      rowDetail(s, d, sizeof d, F_O12S, 256 - tw - 146);
      text(F_O12S, 146, ty, d, sub);
    }
  }
  icon(IC_UP, 272, 6, DIM);
  rect(275, 16, 2, 44, LINE);
  int th = 44 / n;
  if (th < 8) th = 8;
  int sy = 16 + (n > 1 ? (int)lroundf((44 - th) * (float)v.cursor / (n - 1)) : 0);
  rect(275, sy, 2, th, ORANGE);
  icon(IC_DOWN, 272, 66, DIM);
}

static void drawSetup(const UiView &v) {
  text(F_O24B, 4, 4, v.title, ORANGE);
  textFit(F_O12S, 4, 34, v.line1, TEXT, 200);
  textFit(F_O12S, 4, 48, v.line2, TEXT, 200);
  textFit(F_J12, 4, 62, v.command, AMBER, 200);
  rect(208, 0, 76, 76, WHITE);               // the sketch draws the code in here
}

static void drawOffline(const UiView &v, uint32_t now) {
  icon(IC_PLUG, 4, 6, DIM);
  text(F_O24B, 26, 6, v.headline, DIM);
  textFit(F_O12S, 4, 38, v.message, TEXT, 200);
  int k = (now / 500) % 3;
  for (int i = 0; i < 3; i++) rrect(4 + i * 12, 58, 6, 6, 1, i <= k ? DIM : PANEL);
  textFit(F_O12S, 208, 4, v.lastSeen, DIM, 76);
  textFit(F_O12S, 208, 58, v.wifi, DIM, 76);
}

static void drawMenu(const UiView &v) {
  int n = v.itemCount, i = v.sel;
  if (n <= 0) return;
  text(F_O12S, 12, 4, v.items[(i + n - 1) % n], FAINT);
  rect(4, 28, 3, 20, ORANGE);
  text(F_O24B, 12, 26, v.items[i], TEXT);
  text(F_O12S, 12, 60, v.items[(i + 1) % n], FAINT);
  int px0 = 236;
  const char *val = v.values ? v.values[i] : "";
  if (val && val[0]) {
    int e = text(F_O14S, 208, 30, val, ORANGE);
    if (e + 6 > px0) px0 = e + 6;
  }
  icon(IC_UP, 272, 6, DIM);
  icon(IC_DOWN, 272, 66, DIM);
  text(F_O12S, px0, 30 + F_O14S.capH - F_O12S.capH, "PRESS", DIM);
}

void uiDraw(uint16_t *fb, const UiView &v, uint32_t now) {
  F = fb;
  for (int i = 0; i < UI_W * UI_H; i++) fb[i] = BG;
  switch (v.screen) {
    case UI_SESSION:
      if (!v.s) break;
      switch (v.s->state) {
        case AG_WAITING: drawWaiting(*v.s, now, false); break;
        case AG_THINKING: drawThinking(*v.s, now); break;
        case AG_WORKING: drawWorking(*v.s, now); break;
        case AG_DONE: drawDone(*v.s, now); break;
        case AG_ERROR: drawError(*v.s, now); break;
        default: drawIdleSession(*v.s); break;
      }
      break;
    case UI_WAIT_V2: if (v.s) drawWaiting(*v.s, now, true); break;
    case UI_IDLE: drawIdle(v, now); break;
    case UI_LIST: drawList(v); break;
    case UI_SETUP: drawSetup(v); break;
    case UI_OFFLINE: drawOffline(v, now); break;
    case UI_MENU: drawMenu(v); break;
  }
}
