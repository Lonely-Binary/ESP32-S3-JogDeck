// lr_render.h - draws every Lucky Reels screen into a 284 x 76 RGB565 buffer.
// Plain C++ (no Arduino): the Mac preview in tools/ uses the same code.
// Positions, sizes and colours are the design's (direction B, all screens).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "assets.h"
#include "lr_game.h"

#define LW 284
#define LH 76

static constexpr uint16_t C565(uint32_t h) {
  return (uint16_t)((((h >> 16) & 0xFF) >> 3) << 11 | (((h >> 8) & 0xFF) >> 2) << 5 | ((h & 0xFF) >> 3));
}
// The design's palette
#define K_BLACK   C565(0x000000)
#define K_GOLD    C565(0xFFB000)
#define K_RED     C565(0xFF3B30)
#define K_CREAM   C565(0xFFF4D6)
#define K_GREEN   C565(0x3DDC84)
#define K_DGREEN  C565(0x1E7A44)
#define K_PIPOFF  C565(0x24331F)
#define K_DIM     C565(0x3A2A10)
#define K_GREY    C565(0x8A7A5A)
#define K_BG1     C565(0x1A1206)
#define K_BG2     C565(0x0D0903)

struct Renderer {
  uint16_t *fb = nullptr;
  int cx0 = 0, cy0 = 0, cx1 = LW, cy1 = LH;    // clip

  void clip(int x, int y, int w, int h) { cx0 = x; cy0 = y; cx1 = x + w; cy1 = y + h; }
  void noClip() { cx0 = 0; cy0 = 0; cx1 = LW; cy1 = LH; }

  static uint16_t mix(uint16_t a, uint16_t b, int t) {       // t 0..256: a -> b
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
    int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((ar + ((br - ar) * t >> 8)) << 11) | ((ag + ((bg - ag) * t >> 8)) << 5) | (ab + ((bb - ab) * t >> 8)));
  }
  static uint16_t scale(uint16_t c, int t) {                  // t 0..256
    int r = (c >> 11) * t >> 8, g = ((c >> 5) & 63) * t >> 8, b = (c & 31) * t >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
  }
  // scale a colour the way the browser does: on 8-bit channels, then back to 565
  static uint16_t scaleExact(uint16_t c, float f) {
    int r = (c >> 11), g = (c >> 5) & 63, b = c & 31;
    int r8 = (r << 3) | (r >> 2), g8 = (g << 2) | (g >> 4), b8 = (b << 3) | (b >> 2);
    r8 = (int)(r8 * f + 0.5f); g8 = (int)(g8 * f + 0.5f); b8 = (int)(b8 * f + 0.5f);
    return (uint16_t)((r8 >> 3) << 11 | (g8 >> 2) << 5 | (b8 >> 3));
  }

  void px(int x, int y, uint16_t c) {
    if (x >= cx0 && x < cx1 && y >= cy0 && y < cy1) fb[y * LW + x] = c;
  }
  void blend(int x, int y, uint16_t c, int a) {               // a 0..256
    if (x >= cx0 && x < cx1 && y >= cy0 && y < cy1) {
      uint16_t &d = fb[y * LW + x];
      d = a >= 256 ? c : mix(d, c, a);
    }
  }
  void fill(int x, int y, int w, int h, uint16_t c) {
    int x0 = x < cx0 ? cx0 : x, y0 = y < cy0 ? cy0 : y;
    int x1 = x + w > cx1 ? cx1 : x + w, y1 = y + h > cy1 ? cy1 : y + h;
    for (int yy = y0; yy < y1; yy++) {
      uint16_t *p = fb + yy * LW;
      for (int xx = x0; xx < x1; xx++) p[xx] = c;
    }
  }
  void fillA(int x, int y, int w, int h, uint16_t c, int a) {
    for (int yy = y; yy < y + h; yy++)
      for (int xx = x; xx < x + w; xx++) blend(xx, yy, c, a);
  }
  void frame(int x, int y, int w, int h, int t, uint16_t c) {  // border inside the box
    fill(x, y, w, t, c); fill(x, y + h - t, w, t, c);
    fill(x, y + t, t, h - 2 * t, c); fill(x + w - t, y + t, t, h - 2 * t, c);
  }

  // ── Backgrounds ──────────────────────────────────────────────────────────────
  void checker() {                       // design: 2 px conic tile, #1A1206 / #0D0903
    for (int y = 0; y < LH; y++) {
      uint16_t *p = fb + y * LW;
      for (int x = 0; x < LW; x++) p[x] = ((x ^ y) & 1) ? K_BG1 : K_BG2;
    }
  }
  void bigChecker(int shift) {           // jackpot: 16 px tile, red / gold, swaps with shift
    for (int y = 0; y < LH; y++) {
      uint16_t *p = fb + y * LW;
      for (int x = 0; x < LW; x++) p[x] = (((x >> 3) ^ (y >> 3) ^ shift) & 1) ? K_RED : K_GOLD;
    }
  }

  // ── Text ─────────────────────────────────────────────────────────────────────
  static int idx(char c) {
    const char *p = strchr(LCHARS, c);
    if (!p || !c) return 0;
    return (int)(p - LCHARS);
  }
  // width in quarter pixels
  static int width4(const LFont &f, const char *s) {
    int w = 0;
    for (; *s; s++) w += f.g[idx(*s) * 4].adv4;
    return w;
  }
  // x4 = pen x in quarter pixels, y = top of the line (CSS line-height 1)
  void text4(const LFont &f, const char *s, int x4, int y, uint16_t c) {
    for (; *s; s++) {
      int i = idx(*s);
      const LGlyph &g = f.g[i * 4 + (x4 & 3)];
      int ox = (x4 >> 2) + g.x, oy = y + g.y;
      const uint8_t *b = f.bits + g.off;
      int n = 0;
      for (int yy = 0; yy < g.h; yy++)
        for (int xx = 0; xx < g.w; xx++, n++) {
          int a = (b[n >> 1] >> ((n & 1) * 4)) & 15;
          if (a) blend(ox + xx, oy + yy, c, a == 15 ? 256 : a * 256 / 15);
        }
      x4 += f.g[i * 4].adv4;
    }
  }
  void text(const LFont &f, const char *s, int x, int y, uint16_t c) { text4(f, s, x * 4, y, c); }
  void textShadow(const LFont &f, const char *s, int x, int y, uint16_t c, uint16_t sh) {
    text4(f, s, x * 4 + 8, y + 2, sh); text4(f, s, x * 4, y, c);
  }
  void textCenter(const LFont &f, const char *s, int x, int w, int y, uint16_t c, uint16_t sh = 1) {
    int x4 = x * 4 + (w * 4 - width4(f, s)) / 2;
    if (sh != 1) text4(f, s, x4 + 8, y + 2, sh);
    text4(f, s, x4, y, c);
  }

  // ── Symbols ──────────────────────────────────────────────────────────────────
  // 40 x 40, opaque over black (reel windows are black), brightness f
  void sym40(int s, int x, int y, float f, int blur) {
    const uint16_t *src = blur == 2 ? SYM_B2[s] : blur == 1 ? SYM_B1[s] : SYM[s];
    int t = (int)(f * 256 + 0.5f);
    for (int yy = 0; yy < 40; yy++) {
      int py = y + yy;
      if (py < cy0 || py >= cy1) continue;
      for (int xx = 0; xx < 40; xx++) {
        int pxx = x + xx;
        if (pxx < cx0 || pxx >= cx1) continue;
        uint16_t c = src[yy * 40 + xx];
        if (!c) continue;
        fb[py * LW + pxx] = t >= 256 ? c : (f > 0.3f ? scale(c, t) : scaleExact(c, f));
      }
    }
  }
  void symSmall(int s, int x, int y, bool half) {     // 0.6 (24 px) or 0.5 (20 px), with alpha
    int n = half ? SYM50_W : SYM60_W;
    const uint16_t *c = half ? SYM50_px[s] : SYM60_px[s];
    const uint8_t *a = half ? SYM50_a[s] : SYM60_a[s];
    for (int yy = 0; yy < n; yy++)
      for (int xx = 0; xx < n; xx++) {
        int al = a[yy * n + xx];
        if (al) blend(x + xx, y + yy, c[yy * n + xx], al >= 255 ? 256 : al);
      }
  }

  // ── Parts ────────────────────────────────────────────────────────────────────
  // The lever: 5 frames (design strip, 60 ms each)
  void lever(int frame) {
    static const int KNOB[5] = {4, 22, 40, 22, 4}, TOP[5] = {10, 24, 40, 24, 10}, LEN[5] = {46, 32, 16, 32, 46};
    if (frame < 0 || frame > 4) frame = 0;
    fill(262, TOP[frame], 1, LEN[frame], C565(0xDADADA));
    fill(263, TOP[frame], 4, LEN[frame], C565(0x8A8A8A));
    int ky = KNOB[frame];
    fill(258, ky, 12, 12, K_RED);
    fill(258, ky, 12, 2, C565(0xFF8A80)); fill(258, ky, 2, 12, C565(0xFF8A80));
    fill(268, ky, 2, 12, C565(0x9E1B14)); fill(258, ky + 10, 12, 2, C565(0x9E1B14));
    fill(254, 56, 20, 2, C565(0x6A6A6A));
    fill(254, 58, 20, 12, C565(0x3A3A3A));
    if (frame == 2) {                                  // speed lines next to the knob
      static const float OP[4] = {0.8f, 0.65f, 0.5f, 0.35f};
      for (int i = 0; i < 4; i++) fillA(250, 10 + i * 8, 2, 4, K_CREAM, (int)(OP[i] * 256 + 0.5f));
    }
  }

  void pips(int x, int y, int bet) {
    for (int i = 0; i < 3; i++) fill(x + i * 8, y, 6, 8, i < bet ? K_GREEN : K_PIPOFF);
  }
  void arrows(int x, int y, uint16_t c) { text4(F12_400, "^_", x * 4, y, c); }

  // A number in the right panel (194..252): 24 px when it fits, else 12 px bold
  void bigNum(const char *b, int x, int y, uint16_t c, uint16_t sh = 1) {
    if (width4(F24_700, b) <= 66 * 4) {          // 3 digits (advance 63) fit
      if (sh != 1) textShadow(F24_700, b, x, y, c, sh); else text(F24_700, b, x, y, c);
    } else {
      text(F12_700, b, x, y + 7, c);
    }
  }
  static void fmtStars(char *b, int32_t v) {
    if (v < 1000) snprintf(b, 12, "%d", (int)v);
    else if (v < 10000) snprintf(b, 12, "%d.%dK", (int)(v / 1000), (int)(v % 1000 / 100));
    else if (v < 1000000) snprintf(b, 12, "%dK", (int)(v / 1000));
    else snprintf(b, 12, "%dM", (int)(v / 1000000));
  }

  // One reel window. border colour, brightness of the centre symbol, blur from speed
  void reel(const Game &g, int r, uint16_t border, float centerF) {
    int x0 = 4 + 62 * r;
    frame(x0, 4, 60, 68, 2, border);
    fill(x0 + 2, 6, 56, 64, K_BLACK);
    clip(x0 + 2, 6, 56, 64);
    const Reel &R = g.reels[r];
    float pos = g.drawPos(r);
    float sp = g.speed(r);
    int blur = sp > 12 ? 2 : sp > 5 ? 1 : 0;
    int base = (int)floorf(pos);
    for (int i = base - 1; i <= base + 2; i++) {
      float d = pos - i;                       // > 0: below the line
      int y = d >= 0 ? 18 + (int)lroundf(d * 44) : 18 + (int)lroundf(d * 42);
      if (y <= -40 || y >= 76) continue;
      float ad = fabsf(d); if (ad > 1) ad = 1;
      float f = 0.1575f + (1 - 0.1575f) * (1 - ad);
      if (ad < 0.02f) f = centerF;
      sym40(R.sym(i), x0 + 10, y, f, blur);
    }
    noClip();
  }

  void payline() {                             // dashed, 4 on 2 off, 2 px
    for (int x = 4; x < 188; x++) if ((x - 4) % 6 < 4) { px(x, 37, K_CREAM); px(x, 38, K_CREAM); }
  }

  // ── Screens ──────────────────────────────────────────────────────────────────
  void attract(const Game &g) {
    checker();
    int ph = (int)((g.now - g.scrT0) / 140) % 3;
    for (int k = 0; k < 31; k++) {
      fill(6 + 8 * k, 2, 4, 4, ((k + 3 - ph) % 3 == 0) ? K_GOLD : K_DIM);
      fill(6 + 8 * k, 70, 4, 4, ((k + ph) % 3 == 2) ? K_GOLD : K_DIM);
    }
    textShadow(F24_700, "PULL TO", 6, 14, K_GOLD, K_RED);
    textShadow(F24_700, "PLAY", 6, 40, K_GOLD, K_RED);
    symSmall(S_SPECIAL, 96, 40, false);
    symSmall(S_SEVEN, 120, 40, false);
    symSmall(S_CHERRY, 144, 40, false);
    text(F12_400, "STARS", 176, 14, K_GOLD);
    char b[12]; snprintf(b, sizeof b, "%d", (int)g.shownStars);
    if (width4(F24_700, b) <= 76 * 4) text(F24_700, b, 176, 28, K_CREAM);
    else text(F12_700, b, 176, 34, K_CREAM);
    if (((g.now - g.scrT0) / 500) % 2 == 0) text4(F12_400, "_", 234 * 4, 58, K_CREAM);
    lever(0);
  }

  void game(const Game &g) {
    checker();
    bool betOv = g.betOpen();
    bool win = g.result && g.win > 0;
    // blink the winning frames for the first second
    bool blinkOff = win && (g.now - g.countT0) < 1000 && ((g.now - g.countT0) / 120) % 2 == 1;
    for (int r = 0; r < 3; r++) {
      uint16_t border = K_GOLD;
      if (g.spinning && g.tension && r == 2 && g.reels[2].ph != R_IDLE) border = K_RED;
      if (win) border = (g.winMask >> r & 1) ? (blinkOff ? K_DIM : K_GREEN) : K_DIM;
      reel(g, r, border, betOv ? 0.35f : 1.0f);
    }
    if (betOv) {
      fillA(4, 4, 184, 68, K_BLACK, 141);       // rgba(0,0,0,.55)
      textCenter(F12_700, "BET", 4, 184, 14, K_GOLD);
      char b[8]; snprintf(b, sizeof b, "%d", g.bet);
      textCenter(F24_700, b, 4, 184, 30, K_CREAM);
      snprintf(b, sizeof b, "WIN x%d", g.bet);
      textCenter(F12_700, b, 4, 184, 58, K_GREEN);
    } else {
      payline();
    }
    if (win && !blinkOff) {                      // the green box around the winners
      int m = g.winMask;
      int first = (m & 1) ? 0 : (m & 2) ? 1 : 2, last = (m & 4) ? 2 : (m & 2) ? 1 : 0;
      bool contiguous = (m != 5);
      if (contiguous) {
        int x = 4 + 62 * first, w = 62 * (last - first) + 60;
        frame(x, 4, w, 68, 2, K_GREEN);
        frame(x - 2, 2, w + 4, 72, 2, K_GREEN);
      } else {
        for (int r = 0; r < 3; r += 2) frame(4 + 62 * r - 2, 2, 64, 72, 2, K_GREEN);
      }
    }
    // right panel
    char b[12];
    if (win) {
      text(F12_700, "WIN", 194, 6, K_GREEN);
      snprintf(b, sizeof b, "+%d", g.win);
      bigNum(b, 194, 20, K_GREEN, K_DGREEN);
      text(F12_400, "STARS", 194, 48, K_GOLD);
      snprintf(b, sizeof b, "%d", (int)g.shownStars);
      text(F12_700, b, 194, 60, K_CREAM);
    } else {
      text(F12_400, "STARS", 194, 6, K_GOLD);
      snprintf(b, sizeof b, "%d", (int)g.shownStars);
      bigNum(b, 194, 20, K_CREAM);
      if (betOv) {
        pips(194, 48, g.bet);
        arrows(222, 46, K_CREAM);
      } else if (g.result && !g.spinning) {
        text(F12_400, "NO WIN", 194, 48, K_GREY);
      } else {
        text(F12_400, "BET", 194, 48, K_GOLD);
        pips(220, 50, g.bet);
      }
      if (g.spinning) {
        bool on = !g.tension || ((g.now - g.tensionT0) / 150) % 2 == 0;
        if (on) fill(194, 62, 50, 2, K_RED);
      }
    }
    int lf = g.leverAnim ? (int)((g.now - g.leverT0) / T_LEVER_FRAME) : 0;
    lever(lf);
  }

  void celeb(const Game &g) {
    uint32_t e = g.now - g.celebT0;
    bigChecker((e / 160) & 1);
    fill(6, 6, 248, 64, K_CREAM);
    fill(8, 8, 244, 60, K_BLACK);
    // sparkles: the design's 8 spots, twinkling in turn, plus a second set
    static const int SP[16][2] = {{12, 10}, {40, 58}, {70, 6}, {230, 8}, {206, 30}, {24, 40}, {160, 64}, {120, 4},
                                  {96, 60}, {188, 10}, {58, 30}, {140, 62}, {236, 46}, {178, 50}, {82, 12}, {12, 56}};
    int step = e / 110;
    for (int i = 0; i < 16; i++) {
      bool on = i < 8 ? ((i + step) % 4 != 0) : ((i + step) % 3 == 0);
      if (!on) continue;
      int x = SP[i][0], y = SP[i][1];
      fill(x, y, 6, 6, K_GOLD);
      fill(x + 5, y, 1, 6, C565(0x9E6B00)); fill(x, y + 5, 6, 1, C565(0x9E6B00));
    }
    int s = g.jackpotParty ? S_SPECIAL : g.winSym;
    symSmall(s, 16, 22, false);
    symSmall(s, 226, 22, false);
    // the title jumps in: drawn 2 px higher on alternate beats for the first second
    int dy = (e < 1000 && ((e / 125) & 1)) ? -2 : 0;
    textCenter(F24_700, g.jackpotParty ? "JACKPOT!" : "BIG WIN!", 8, 244, 16 + dy, K_GOLD, K_RED);
    char b[24], n[12];
    snprintf(n, sizeof n, "%d", (int)(g.shownStars - g.countFrom));
    snprintf(b, sizeof b, "+%s STARS", n);
    textCenter(F12_700, b, 8, 244, 46, K_CREAM);
    lever(0);
  }

  void out(const Game &g) {
    checker();
    fill(4, 4, 246, 68, K_BLACK);
    frame(4, 4, 246, 68, 2, K_RED);
    text(F24_700, "OUT OF STARS", 12, 12, K_RED);
    uint32_t e = g.freeT0 ? g.now - g.freeT0 : 0;
    if (e > T_FREE_WAIT) e = T_FREE_WAIT;
    uint32_t left = (T_FREE_WAIT - e + 999) / 1000;
    char b[32];
    snprintf(b, sizeof b, "FREE %d IN %d:%02d", FREE_STARS, (int)(left / 60), (int)(left % 60));
    text(F12_400, b, 12, 44, K_CREAM);
    fill(196, 44, 48, 4, K_DIM);
    fill(196, 44, (int)(e * 48 / T_FREE_WAIT), 4, K_GOLD);
    if (g.dailyReady) {
      snprintf(b, sizeof b, "PRESS: DAILY +%d", DAILY_STARS);
      text(F12_700, b, 12, 58, K_GOLD);
    } else {
      snprintf(b, sizeof b, "NEXT DAILY IN %dH", (int)(g.dailyHours ? g.dailyHours : 1));
      text(F12_400, b, 12, 58, K_GREY);
    }
    lever(0);
  }

  void stats(const Game &g) {
    checker();
    char b[16];
    text(F12_400, "BEST", 6, 4, K_GOLD);
    snprintf(b, sizeof b, "%d", (int)g.rec.best); text(F24_700, b, 6, 16, K_CREAM);
    text(F12_400, "BIG WIN", 130, 4, K_GOLD);
    snprintf(b, sizeof b, "%d", (int)g.rec.bigWin); text(F24_700, b, 130, 16, K_CREAM);
    text(F12_400, "SPINS", 6, 40, K_GOLD);
    snprintf(b, sizeof b, "%d", (int)g.rec.spins); text(F24_700, b, 6, 52, K_CREAM);
    text(F12_400, "JACKPOTS", 130, 40, K_GOLD);
    snprintf(b, sizeof b, "%d", (int)g.rec.jackpots); text(F24_700, b, 130, 52, K_CREAM);
    lever(0);
  }

  static const char *menuLabel(const Game &g, int i) {
    switch (i) {
      case MI_STATS: return "STATS";
      case MI_SOUND: {
        static const char *L[5] = {"SOUND OFF", "SOUND LOW", "SOUND MID", "SOUND HIGH", "SOUND MAX"};
        return L[g.volume < 0 || g.volume > 4 ? 3 : g.volume];
      }
      case MI_RESET: return "RESET STARS";
      case MI_PAYS: return "PAY TABLE";
      default: return "APPS";
    }
  }
  void menu(const Game &g) {
    checker();
    text(F12_700, "MENU", 6, 4, K_GOLD);
    bool confirm = g.menuIdx == MI_RESET && (int32_t)(g.confirmUntil - g.now) > 0;
    fill(4, 22, 236, 30, K_BLACK);
    frame(4, 22, 236, 30, 2, confirm ? K_RED : K_GOLD);
    text(F24_700, confirm ? "PRESS AGAIN" : menuLabel(g, g.menuIdx), 12, 26, confirm ? K_RED : K_CREAM);
    text(F12_400, menuLabel(g, (g.menuIdx + MI_COUNT - 1) % MI_COUNT), 12, 56, K_GREY);
    text(F12_400, menuLabel(g, (g.menuIdx + 1) % MI_COUNT), 120, 56, K_GREY);
    char b[8]; snprintf(b, sizeof b, "%d/%d", g.menuIdx + 1, MI_COUNT);
    text(F12_400, b, 228, 4, K_CREAM);
    lever(0);
  }

  // One pay table page, drawn at x offset dx (for the sideways slide)
  void payPage(int page, int dx) {
    struct Col { int sym, n, value; bool any; };
    static const Col P[4][3] = {
      {{S_SPECIAL, 3, 500, 0}, {S_SEVEN, 3, 100, 0}, {S_DIAMOND, 3, 50, 0}},
      {{S_STAR, 3, 25, 0}, {S_BELL, 3, 15, 0}, {S_CLOVER, 3, 10, 0}},
      {{S_LEMON, 3, 8, 0}, {S_CHERRY, 3, 6, 0}, {S_CHERRY, 2, 3, 1}},
      {{S_CHERRY, 1, 1, 1}, {-1, 0, 0, 0}, {-1, 0, 0, 0}},
    };
    for (int c = 0; c < 3; c++) {
      const Col &k = P[page][c];
      if (k.sym < 0) continue;
      int x = 6 + 78 * c + dx;
      for (int i = 0; i < k.n; i++) symSmall(k.sym, x + 20 * i, 20, true);
      if (k.any) text(F12_400, "ANY", x + 20 * k.n + 2, 26, K_GREY);
      char b[8]; snprintf(b, sizeof b, "%d", k.value);
      text(F24_700, b, x, 46, (page == 0 && c == 0) ? K_GOLD : K_CREAM);
    }
  }
  void pays(const Game &g) {
    checker();
    uint32_t e = g.now - g.pageT0;
    if (g.pageT0 && e < 220 && g.page != g.pageFrom) {
      float u = e / 220.0f; u = 1 - (1 - u) * (1 - u);
      bool fwd = (g.page == (g.pageFrom + 1) % 4);
      int off = (int)(250 * u);
      clip(0, 0, 250, LH);
      payPage(g.pageFrom, fwd ? -off : off);
      payPage(g.page, fwd ? 250 - off : off - 250);
      noClip();
    } else {
      payPage(g.page, 0);
    }
    text(F12_700, "PAYS", 6, 4, K_GOLD);
    char b[8]; snprintf(b, sizeof b, "%d/4", g.page + 1);
    text(F12_400, b, 200, 4, K_CREAM);
    arrows(232, 4, K_GOLD);
    fill(242, 62, 4, 4, K_CREAM);
    lever(0);
  }

  void draw(const Game &g, uint16_t *buf) {
    fb = buf; noClip();
    switch (g.scr) {
      case SC_ATTRACT: attract(g); break;
      case SC_GAME: game(g); break;
      case SC_CELEB: celeb(g); break;
      case SC_OUT: out(g); break;
      case SC_STATS: stats(g); break;
      case SC_MENU: menu(g); break;
      case SC_PAYS: pays(g); break;
    }
  }
};
