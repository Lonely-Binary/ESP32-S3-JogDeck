// blocks.h - the BLOCKS game and its drawing, with no hardware in it
//
// Board: 20 columns x 10 rows of 7 px cells. Pieces appear at the right, next
// to the jog lever, and fall LEFT onto the cyan floor at column 0. A "line" is
// a full column of 10 cells.
//
// The sketch gives this file a framebuffer (fb) and these hooks:
//   sfx(id)            play a sound and flash the RGB light
//   rnd32()            a random number
//   saveBest(score)    a new high score, keep it
//   saveOptions()      start level or sound changed, keep them
// and calls control() with the lever and tick() + render() every frame.
// When g.wantApps turns true (a 3 s hold on the title) the sketch opens the
// Apps screen, then clears it.
#pragma once

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "assets.h"

#define SW 284
#define SH 76

enum Sfx { SFX_MOVE, SFX_ROTATE, SFX_LAND, SFX_CLEAR1, SFX_CLEAR2, SFX_CLEAR3, SFX_CLEAR4,
           SFX_LEVEL, SFX_OVER, SFX_BEST, SFX_START, SFX_MENU, SFX_PAUSE };

static void sfx(int id);
static uint32_t rnd32();
static void saveBest(uint32_t score);
static void saveOptions();

static uint16_t *fb = nullptr;

namespace blk {

const int CELL = 7, COLS = 20, ROWS = 10, BX = 4, BY = 3;

// Controls (ms). Moves repeat faster than the library's menu repeat, so a
// piece crosses the 10 rows in about half a second.
const uint32_t MOVE_DELAY = 170, MOVE_REPEAT = 55;
const uint32_t TAP_MAX = 220;      // shorter press = rotate
const uint32_t SOFT_STEP = 28;     // soft drop: one cell per this, while held
const uint32_t HARD_AT = 600;      // still held: hard drop
const uint32_t PAUSE_AT = 1500;    // still held: pause
const uint32_t APPS_HINT = 1200;   // title, still held: "HOLD FOR APPS"
const uint32_t APPS_AT = 3000;     // title, still held: the Apps screen
const uint32_t LOCK_MS = 450;      // time on the ground before a piece locks
const int LOCK_RESETS = 15;

static const uint16_t GRAV[16] = {800, 700, 610, 520, 440, 370, 300, 240, 190, 150, 120, 100, 90, 80, 70, 60};
static const uint16_t PTS[5] = {0, 100, 300, 500, 800};
enum { PI_I, PI_O, PI_T, PI_S, PI_Z, PI_J, PI_L, PI_GREY };

// ── Shapes: the standard boxes, turned so gravity points left ────────────────
static const int8_t STD[7][4][2] = {
  {{0, 1}, {1, 1}, {2, 1}, {3, 1}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}}, {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
  {{1, 0}, {2, 0}, {0, 1}, {1, 1}}, {{0, 0}, {1, 0}, {1, 1}, {2, 1}}, {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
  {{2, 0}, {0, 1}, {1, 1}, {2, 1}}};
static const int8_t BOXN[7] = {4, 2, 3, 3, 3, 3, 3};
static int8_t ROTS[7][4][4][2];

static void makeRotations() {
  for (int k = 0; k < 7; k++) {
    int8_t c[4][2];
    memcpy(c, STD[k], sizeof c);
    int n = BOXN[k];
    for (int r = 0; r < 5; r++) {  // first turn is rotation 0, as in the design
      int8_t t[4][2];
      for (int i = 0; i < 4; i++) { t[i][0] = n - 1 - c[i][1]; t[i][1] = c[i][0]; }
      memcpy(c, t, sizeof c);
      if (r < 4) memcpy(ROTS[k][r], c, sizeof c);
    }
  }
}

// ── State ────────────────────────────────────────────────────────────────────
enum Screen { TITLE, PLAY, PAUSE, OVER };
enum Anim { A_NONE, A_CLEAR, A_LEVELUP, A_OVER };
enum Banner { B_NONE, B_TXT, B_QUAD, B_LVL };
struct Piece { int8_t k, r, x, y; };

struct Game {
  Screen screen = TITLE;
  uint8_t grid[COLS][ROWS];       // 0 empty, else piece + 1
  uint32_t score = 0, best = 0;
  int level = 1, lines = 0, startLevel = 1, sound = 2;   // sound: 0 off, 1 low, 2 high
  int next = 0;
  bool hasPiece = false;
  Piece p;
  int ghost = 0;
  Anim anim = A_NONE; uint32_t animT = 0; int animF = 0;
  int8_t cols[4]; int nCols = 0;
  Banner banner = B_NONE; uint32_t bannerT = 0; int bannerF = 0; int bannerN = 0;
  uint32_t t = 0; bool blink = true; int blinkF = 0;
  uint32_t charge = 0;
  bool newBest = false;
  int8_t bag[7]; int bagN = 0;
  uint32_t fallT = 0, lockT = 0; int moves = 0;
  int msg = 0; uint32_t msgT = 0;  // title: 1 start level, 2 sound, shown for a while
  uint32_t pieces = 0;             // counts spawned pieces (for the autoplayer)
  uint32_t appsT = 0;              // title: how long the press has been held, for APPS
  bool wantApps = false;           // the sketch opens the Apps screen
};
static Game g;

static int levelTube(int level) { return (level - 1) % 6; }

static bool fits(int k, int r, int px, int py) {
  for (int i = 0; i < 4; i++) {
    int cx = px + ROTS[k][r][i][0], cy = py + ROTS[k][r][i][1];
    if (cx < 0 || cy < 0 || cy >= ROWS || cx >= COLS + 2) return false;
    if (cx < COLS && g.grid[cx][cy]) return false;
  }
  return true;
}

static int drawBag() {
  if (!g.bagN) {
    for (int i = 0; i < 7; i++) g.bag[i] = i;
    for (int i = 6; i > 0; i--) {
      int j = rnd32() % (i + 1);
      int8_t t = g.bag[i]; g.bag[i] = g.bag[j]; g.bag[j] = t;
    }
    g.bagN = 7;
  }
  return g.bag[--g.bagN];
}

static void updGhost() {
  int x = g.p.x;
  while (fits(g.p.k, g.p.r, x - 1, g.p.y)) x--;
  g.ghost = x;
}

static void gameOver();

static void spawn() {
  int k = g.next;
  g.next = drawBag();
  int mx = 0;
  for (int i = 0; i < 4; i++) if (ROTS[k][0][i][0] > mx) mx = ROTS[k][0][i][0];
  g.p = {(int8_t)k, 0, (int8_t)(COLS - 1 - mx), 3};
  if (!fits(k, 0, g.p.x, g.p.y)) { gameOver(); return; }
  g.hasPiece = true;
  g.pieces++;
  g.lockT = 0; g.moves = 0; g.fallT = 0;
  updGhost();
}

static void toTitle() {
  g.screen = TITLE; g.t = 0; g.anim = A_NONE; g.banner = B_NONE; g.hasPiece = false; g.charge = 0; g.msg = 0;
  g.appsT = 0;
}

static void start() {
  memset(g.grid, 0, sizeof g.grid);
  g.bagN = 0;
  g.score = 0; g.lines = 0; g.level = g.startLevel;
  g.anim = A_NONE; g.banner = B_NONE; g.charge = 0; g.newBest = false;
  g.next = drawBag();
  g.screen = PLAY; g.t = 0;
  sfx(SFX_START);
  spawn();
}

static bool busy() { return !g.hasPiece || g.anim == A_CLEAR || g.screen != PLAY; }

static void resetLock() {
  if (g.lockT > 0 && g.moves < LOCK_RESETS) { g.lockT = 0; g.moves++; }
}

static void move(int dy) {
  if (busy()) return;
  if (fits(g.p.k, g.p.r, g.p.x, g.p.y + dy)) {
    g.p.y += dy; sfx(SFX_MOVE); resetLock(); updGhost();
  }
}

static void rotate() {
  if (busy()) return;
  static const int8_t KICK[8][2] = {{0, 0}, {0, -1}, {0, 1}, {1, 0}, {0, -2}, {0, 2}, {1, -1}, {1, 1}};
  int nr = (g.p.r + 1) % 4;
  for (int i = 0; i < 8; i++) {
    if (fits(g.p.k, nr, g.p.x + KICK[i][0], g.p.y + KICK[i][1])) {
      g.p.r = nr; g.p.x += KICK[i][0]; g.p.y += KICK[i][1];
      sfx(SFX_ROTATE); resetLock(); updGhost();
      return;
    }
  }
}

static void place() {
  for (int i = 0; i < 4; i++) {
    int x = g.p.x + ROTS[g.p.k][g.p.r][i][0], y = g.p.y + ROTS[g.p.k][g.p.r][i][1];
    if (x >= COLS) { gameOver(); return; }
    g.grid[x][y] = g.p.k + 1;
  }
  g.hasPiece = false;
  g.nCols = 0;
  for (int c = 0; c < COLS; c++) {
    bool full = true;
    for (int r = 0; r < ROWS; r++) if (!g.grid[c][r]) { full = false; break; }
    if (full && g.nCols < 4) g.cols[g.nCols++] = c;
  }
  if (g.nCols) {
    int n = g.nCols;
    g.anim = A_CLEAR; g.animT = 0; g.animF = 0;
    g.banner = n == 4 ? B_QUAD : B_TXT; g.bannerN = n; g.bannerT = 0; g.bannerF = 0;
    g.score += PTS[n] * g.level;
    if (g.score > 999999) g.score = 999999;
    sfx(SFX_CLEAR1 + n - 1);
  } else {
    sfx(SFX_LAND);
    spawn();
  }
}

static void softStep() {
  if (busy()) return;
  if (fits(g.p.k, g.p.r, g.p.x - 1, g.p.y)) { g.p.x--; g.score++; g.fallT = 0; }
}

static void hardDrop() {
  if (busy()) return;
  g.score += 2 * (g.p.x - g.ghost);
  g.p.x = g.ghost;
  place();
}

static void finishClear() {
  uint8_t ng[COLS][ROWS];
  memset(ng, 0, sizeof ng);
  int w = 0;
  for (int c = 0; c < COLS; c++) {
    bool gone = false;
    for (int i = 0; i < g.nCols; i++) if (g.cols[i] == c) gone = true;
    if (!gone) memcpy(ng[w++], g.grid[c], ROWS);
  }
  memcpy(g.grid, ng, sizeof ng);
  int before = g.level;
  g.lines += g.nCols;
  g.level = g.startLevel + g.lines / 10;
  if (g.level > 99) g.level = 99;
  g.anim = A_NONE;
  if (g.level > before) {
    g.anim = A_LEVELUP; g.animT = 0; g.animF = 0;
    g.banner = B_LVL; g.bannerT = 0; g.bannerF = 0;
    sfx(SFX_LEVEL);
  }
  spawn();
}

static void gameOver() {
  g.hasPiece = false; g.screen = OVER; g.anim = A_OVER; g.animT = 0; g.animF = 0; g.banner = B_NONE;
  g.charge = 0;
  g.newBest = g.score > g.best;
  if (g.newBest) { g.best = g.score; saveBest(g.score); }
  sfx(g.newBest ? SFX_BEST : SFX_OVER);
  g.t = 0;
}

static void pause() {
  if (g.screen == PLAY) { g.screen = PAUSE; g.charge = 0; g.t = 0; sfx(SFX_PAUSE); }
}

// ── Time ─────────────────────────────────────────────────────────────────────
static void tick(uint32_t dt) {
  g.t += dt;
  g.blink = (g.t / 600) % 2 == 0;
  g.blinkF = g.t / 120;
  if (g.screen == TITLE) { if (g.msg) { g.msgT += dt; if (g.msgT > 1500) g.msg = 0; } return; }
  if (g.banner) {
    g.bannerT += dt; g.bannerF = g.bannerT / 90;
    if (g.bannerT > (g.banner == B_QUAD ? 1100u : 900u)) g.banner = B_NONE;
  }
  if (g.anim) {
    g.animT += dt;
    if (g.anim == A_CLEAR) {
      g.animF = g.animT / 50;
      if (g.animF >= 6) finishClear();
      return;
    } else if (g.anim == A_OVER) {
      g.animF = g.animT / 40;
      if (g.animF > COLS) g.anim = A_NONE;
      return;
    } else if (g.anim == A_LEVELUP) {     // only the tube changes: play goes on
      g.animF = g.animT / 40;
      if (g.animF >= 8) g.anim = A_NONE;
    }
  }
  if (g.screen != PLAY || !g.hasPiece) return;
  uint32_t grav = GRAV[g.level - 1 < 15 ? g.level - 1 : 15];
  if (fits(g.p.k, g.p.r, g.p.x - 1, g.p.y)) {
    g.lockT = 0; g.fallT += dt;
    if (g.fallT >= grav) { g.fallT = 0; g.p.x--; }
  } else {
    g.lockT += dt;
    if (g.lockT > LOCK_MS) place();
  }
}

// ── The lever ────────────────────────────────────────────────────────────────
// Called every frame with what is held right now (JogDeck.held()).
struct Lever {
  bool up = false, down = false, ctr = false;
  uint32_t upT = 0, upNext = 0, downT = 0, downNext = 0;
  uint32_t ctrT = 0, softAcc = 0;
  bool dropped = false, block = true;   // block: ignore the press until it is let go
  bool apps = false; int appsSound = 0; // a press that began on the title, and the sound then
};
static Lever lv;

static void optionLevel(int d) {
  int n = g.startLevel + d;
  if (n < 1) n = 1;
  if (n > 15) n = 15;
  if (n != g.startLevel) { g.startLevel = n; saveOptions(); }
  g.msg = 1; g.msgT = 0;
  sfx(SFX_MENU);
}

static void dirAction(int dy) {
  if (g.screen == PLAY) move(dy);
  else if (g.screen == TITLE) optionLevel(-dy);   // up = higher start level
}

static void repeatDir(bool now, bool &was, uint32_t &t, uint32_t &next, uint32_t dt, int dy) {
  bool menu = g.screen != PLAY;
  if (now && !was) { dirAction(dy); t = 0; next = menu ? 400 : MOVE_DELAY; }
  else if (now) {
    t += dt;
    while (t >= next) { dirAction(dy); next += menu ? 120 : MOVE_REPEAT; }
  }
  was = now;
}

static void control(bool up, bool down, bool ctr, uint32_t dt) {
  repeatDir(up, lv.up, lv.upT, lv.upNext, dt, -1);
  repeatDir(down, lv.down, lv.downT, lv.downNext, dt, 1);

  if (ctr && !lv.ctr) {
    lv.ctrT = 0; lv.softAcc = 0; lv.dropped = false;
    lv.apps = !lv.block && g.screen == TITLE; lv.appsSound = g.sound; g.appsT = 0;
  }
  // Title: keep holding past the sound change and at 3 s the Apps screen opens.
  // That press was not meant for the sound, so it goes back to what it was.
  if (ctr && lv.apps && g.screen == TITLE) {
    g.appsT += dt;
    if (g.appsT >= APPS_AT) {
      if (g.sound != lv.appsSound) { g.sound = lv.appsSound; saveOptions(); }
      lv.apps = false; lv.block = true; g.appsT = 0; g.msg = 0;
      g.wantApps = true;
    }
  }
  if (ctr && !lv.block) {
    lv.ctrT += dt;
    if (g.screen == PLAY) {
      g.charge = lv.ctrT;
      if (!lv.dropped && lv.ctrT >= TAP_MAX && lv.ctrT < HARD_AT) {
        lv.softAcc += dt;
        while (lv.softAcc >= SOFT_STEP) { lv.softAcc -= SOFT_STEP; softStep(); }
      }
      if (!lv.dropped && lv.ctrT >= HARD_AT) { lv.dropped = true; hardDrop(); }
      if (lv.ctrT >= PAUSE_AT && g.screen == PLAY) { pause(); lv.block = true; }
    } else if (lv.ctrT >= HARD_AT) {
      if (g.screen == TITLE) {
        g.sound = (g.sound + 2) % 3;              // high -> low -> off -> high
        saveOptions();
        g.msg = 2; g.msgT = 0;
        sfx(SFX_MENU);
      } else if (g.screen == PAUSE) {
        toTitle();
        sfx(SFX_MENU);
      }
      lv.block = true;
    }
  }
  if (!ctr && lv.ctr) {
    if (!lv.block) {
      if (g.screen == PLAY && lv.ctrT < TAP_MAX) rotate();
      else if (g.screen == TITLE && lv.ctrT < HARD_AT) start();
      else if (g.screen == PAUSE && lv.ctrT < HARD_AT) { g.screen = PLAY; sfx(SFX_PAUSE); }
      else if (g.screen == OVER && lv.ctrT < HARD_AT && g.anim == A_NONE && g.t > 800) { toTitle(); sfx(SFX_MENU); }
    }
    lv.block = false;
    lv.dropped = false;
    g.charge = 0;
  }
  if (!ctr) { lv.apps = false; g.appsT = 0; }
  if (!ctr) lv.block = false;
  lv.ctr = ctr;
  if (g.screen != PLAY) g.charge = 0;
}

// ── Drawing ──────────────────────────────────────────────────────────────────
static inline void R(int x, int y, int w, int h, uint16_t c) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SW) w = SW - x;
  if (y + h > SH) h = SH - y;
  for (int j = 0; j < h; j++) {
    uint16_t *q = fb + (y + j) * SW + x;
    for (int i = 0; i < w; i++) q[i] = c;
  }
}
static inline void P(int x, int y, uint16_t c) {
  if ((unsigned)x < SW && (unsigned)y < SH) fb[y * SW + x] = c;
}

static void gem(int x, int y, int k) {
  const uint16_t *c = GEM[k];
  R(x, y, 7, 7, c[0]); R(x + 1, y + 1, 5, 5, c[1]);
  R(x + 1, y + 1, 2, 1, c[2]); P(x + 1, y + 2, c[2]);
  R(x + 4, y + 4, 2, 2, c[4]); P(x + 5, y + 1, c[3]);
}

static void ghostCell(int x, int y) {
  for (int i = 0; i < 7; i += 2) {
    P(x + i, y, COL_GHOST); P(x + i, y + 6, COL_GHOST); P(x, y + i, COL_GHOST); P(x + 6, y + i, COL_GHOST);
  }
}

static int glyphIndex(char ch) {
  const char *s = strchr(FONT_CHARS, ch);
  return s && ch ? (int)(s - FONT_CHARS) : 0;
}

static int textWidth(const char *s, bool big) {
  const Glyph *f = big ? FONT_BIG : FONT_SMALL;
  int w = 0;
  for (; *s; s++) w += f[glyphIndex(*s)].adv;
  return w;
}

// align: 0 left, 1 right, 2 centre. Returns the width.
static int text(const char *s, int x, int base, bool big, uint16_t col, int align = 0) {
  const Glyph *f = big ? FONT_BIG : FONT_SMALL;
  const uint32_t *rows = big ? FONT_BIG_ROWS : FONT_SMALL_ROWS;
  int w = textWidth(s, big);
  int ox = align == 1 ? x - w : align == 2 ? x - (w + 1) / 2 : x;   // JS Math.round(w/2)
  for (; *s; s++) {
    const Glyph &gl = f[glyphIndex(*s)];
    for (int j = 0; j < gl.h; j++) {
      uint32_t m = rows[gl.row + j];
      int yy = base + gl.y + j;
      for (int i = 0; m; i++, m >>= 1) if (m & 1) P(ox + gl.x + i, yy, col);
    }
    ox += gl.adv;
  }
  return w;
}

static void frame(uint16_t tube, uint16_t halo, uint16_t floor = COL_CYAN) {
  R(2, 1, 145, 1, halo); R(2, 74, 145, 1, halo); R(146, 1, 1, 74, halo);
  R(3, 2, 142, 1, tube); R(3, 73, 142, 1, tube); R(145, 2, 1, 72, tube); R(2, 2, 1, 72, floor);
}

static void scanlines() {
  for (int y = 0; y < SH; y++) {
    uint16_t c = (y & 1) ? COL_SCAN : COL_BG;
    uint32_t c2 = c | ((uint32_t)c << 16);
    uint32_t *q = (uint32_t *)(fb + y * SW);   // 284 is even: rows stay 4-byte aligned
    for (int i = 0; i < SW / 2; i++) q[i] = c2;
  }
}

static void pieceAt(int k, int r, int ox, int oy) {
  for (int i = 0; i < 4; i++) gem(ox + ROTS[k][r][i][0] * CELL, oy + ROTS[k][r][i][1] * CELL, k);
}

static void nextBox(int k) {
  R(250, 4, 30, 30, COL_WELL);
  R(250, 4, 30, 1, COL_NEXTB); R(250, 33, 30, 1, COL_NEXTB); R(250, 4, 1, 30, COL_NEXTB); R(279, 4, 1, 30, COL_NEXTB);
  int x0 = 9, x1 = -9, y0 = 9, y1 = -9;
  for (int i = 0; i < 4; i++) {
    int x = ROTS[k][0][i][0], y = ROTS[k][0][i][1];
    if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
  }
  int w = (x1 - x0 + 1) * 7, h = (y1 - y0 + 1) * 7;
  int ox = 250 + (30 - w) / 2 - x0 * 7, oy = 4 + (30 - h) / 2 - y0 * 7;
  pieceAt(k, 0, ox, oy);
}

static void chargeBar(uint32_t t) {
  R(250, 37, 30, 3, COL_WELL);
  if (!t) return;
  if (t < HARD_AT) R(250, 37, (30 * t + HARD_AT / 2) / HARD_AT, 3, COL_CYAN);
  else if (t < PAUSE_AT) {
    R(250, 37, 30, 3, COL_WHITE);
    R(250, 37, (30 * (t - HARD_AT) + 450) / (PAUSE_AT - HARD_AT), 3, COL_GOLD);
  } else R(250, 37, 30, 3, COL_GOLD);
}

static void lineBar(int n) {
  for (int i = 0; i < 10; i++) R(150 + i * 9, 31, 8, 3, i < n ? COL_CYAN : COL_SEG);
}

static void hudStats() {
  char b[12];
  snprintf(b, sizeof b, "LV %02d", g.level);
  text(b, 150, 25, false, COL_GOLD);
  lineBar(g.lines % 10);
}

static void score(uint16_t col) {
  char b[12];
  snprintf(b, sizeof b, "%lu", (unsigned long)g.score);
  text(b, 280, 71, true, col, 1);
}

static void drawBanner() {
  if (g.banner == B_QUAD) {
    R(148, 3, 100, 34, COL_QUADBG); R(148, 3, 2, 34, COL_CYAN);
    text("QUAD", 154, 34, true, g.bannerF % 2 ? COL_CYAN : COL_WHITE);
  } else if (g.banner == B_LVL) {
    text("LV UP!", 150, 25, false, g.bannerF % 2 ? COL_WHITE : COL_GOLD);
    lineBar(0);
  } else {
    static const char *L[4] = {"", "SINGLE", "DOUBLE", "TRIPLE"};
    text(L[g.bannerN], 150, 25, false, COL_CYAN);
    lineBar(g.lines % 10);
  }
}

static void clearFx() {
  int f = g.animF;
  bool quad = g.nCols == 4;
  if (quad && f < 3) frame(COL_WHITE, COL_HALOWHITE, COL_WHITE);
  int maxc = 0;
  for (int i = 0; i < g.nCols; i++) {
    int x = BX + g.cols[i] * CELL;
    if (g.cols[i] > maxc) maxc = g.cols[i];
    R(x, BY, 7, 70, COL_WELL);
    if (f <= 1) {
      R(x, BY, 7, 70, COL_WHITE);
      if (f == 1) { R(x - 1, BY, 1, 70, COL_CYAN); R(x + 7, BY, 1, 70, COL_MAGENTA); }
    } else if (f <= 4) {
      static const int W3[3] = {5, 3, 1};
      int w = W3[f - 2];
      R(x + ((7 - w) >> 1), BY, w, 70, f == 4 ? COL_GOLD : COL_WHITE);
    }
  }
  if (quad) {
    int sx = BX + (maxc + 1) * CELL;
    static const uint16_t SP[3] = {COL_CYAN, COL_MAGENTA, COL_GOLD};
    for (int i = 0; i < 12; i++) {
      int px = sx + 2 + ((i * 11) % 18) + f * 6, py = BY + 3 + ((i * 17) % 64);
      if (px < 144) R(px, py, 2, 2, SP[i % 3]);
    }
  }
}

static void sparkle(int f) {
  static const int PTS2[5][2] = {{152, 46}, {200, 38}, {244, 40}, {176, 73}, {230, 73}};
  for (int i = 0; i < 5; i++) {
    int x = PTS2[i][0], y = PTS2[i][1], on = (i + f) % 3;
    if (on == 0) { R(x, y - 1, 1, 3, COL_GOLD); R(x - 1, y, 3, 1, COL_GOLD); }
    else if (on == 1) P(x, y, COL_WHITE);
  }
}

static void drawTitle() {
  scanlines();
  R(4, 3, 58, 70, COL_WELL);
  uint16_t t = TUBE[0];
  R(4, 2, 58, 1, t); R(4, 73, 58, 1, t); R(62, 2, 1, 72, t); R(3, 2, 1, 72, COL_CYAN);
  static const char *TOWER[9] = {"LLJJ.....", "LSJT.....", "LSSTT....", "OOST.....", "OOZZI....",
                                 "IZZ.I....", "I...I....", "IJJ.I....", "LJOO....."};
  static const char *KEYS = "IOTSZJL";
  for (int r = 0; r < 9; r++)
    for (int c = 0; TOWER[r][c]; c++) {
      const char *k = strchr(KEYS, TOWER[r][c]);
      if (TOWER[r][c] != '.' && k) gem(5 + c * 7, 7 + r * 7, k - KEYS);
    }
  int bw = text("BLOCKS", 72, 36, true, COL_TEXT);
  R(72, 40, bw, 2, TUBE[0]);
  char b[24];
  if (g.appsT >= APPS_HINT) {
    int w = text("HOLD FOR APPS", 72, 68, false, COL_CYAN);
    R(72, 71, w, 2, COL_SEG);
    R(72, 71, w * (g.appsT - APPS_HINT) / (APPS_AT - APPS_HINT), 2, COL_CYAN);
  } else if (g.msg == 1) {
    snprintf(b, sizeof b, "START LV %02d", g.startLevel);
    text(b, 72, 68, false, COL_GOLD);
  } else if (g.msg == 2) {
    static const char *S[3] = {"SOUND OFF", "SOUND LOW", "SOUND HIGH"};
    text(S[g.sound], 72, 68, false, COL_GOLD);
  } else {
    int phase = (g.t / 600) % 4;           // design: prompt and best swap every 600 ms
    if (phase == 0 || phase == 2) text("PRESS TO START", 72, 68, false, COL_CYAN);
    else if (phase == 1) { snprintf(b, sizeof b, "BEST %06lu", (unsigned long)g.best); text(b, 72, 68, false, COL_GOLD); }
    else { snprintf(b, sizeof b, "START LV %02d", g.startLevel); text(b, 72, 68, false, COL_DIM); }
  }
}

static void render() {
  if (g.screen == TITLE) { drawTitle(); return; }
  int tube = levelTube(g.level);
  scanlines();
  R(3, 2, 142, 72, COL_WELL);
  frame(TUBE[tube], HALO[tube]);
  if (g.anim == A_LEVELUP) {
    int old = levelTube(g.level - 1 < 1 ? 1 : g.level - 1);
    int f = g.animF;
    int cut = 3 + (142 * (f + 1 < 8 ? f + 1 : 8) + 4) / 8;
    frame(TUBE[old], HALO[old]);
    R(3, 2, cut - 3, 1, TUBE[tube]); R(3, 73, cut - 3, 1, TUBE[tube]);
    if (f >= 7) R(145, 2, 1, 72, TUBE[tube]);
    R(cut, 2, 2, 72, COL_WHITE);
  }
  bool clearing = g.anim == A_CLEAR;
  int greyF = g.anim == A_OVER ? g.animF : (g.screen == OVER ? 99 : -1);
  for (int c = 0; c < COLS; c++)
    for (int r = 0; r < ROWS; r++)
      if (g.grid[c][r]) gem(BX + c * CELL, BY + r * CELL, c < greyF ? PI_GREY : g.grid[c][r] - 1);
  if (clearing) clearFx();
  if (g.screen == PLAY && g.hasPiece && !clearing) {
    for (int i = 0; i < 4; i++)
      ghostCell(BX + (g.ghost + ROTS[g.p.k][g.p.r][i][0]) * CELL, BY + (g.p.y + ROTS[g.p.k][g.p.r][i][1]) * CELL);
    pieceAt(g.p.k, g.p.r, BX + g.p.x * CELL, BY + g.p.y * CELL);
  }
  if (g.screen == PAUSE)
    for (int y = 2; y < 74; y++)
      for (int x = 3 + (y % 2); x < 145; x += 2) fb[y * SW + x] = COL_BG;

  if (g.screen == PLAY) {
    if (g.banner) drawBanner(); else hudStats();
    nextBox(g.next);
    chargeBar(g.charge);
    score(COL_TEXT);
  } else if (g.screen == PAUSE) {
    text("PAUSED", 150, 25, false, COL_TEXT);
    lineBar(g.lines % 10);
    text(g.blink ? "TAP  GO" : "HOLD  QUIT", 150, 71, false, g.blink ? COL_CYAN : COL_DIM);
  } else if (g.screen == OVER) {
    char b[16];
    if (g.newBest) text(g.blink ? "NEW BEST!" : "TAP AGAIN", 150, 25, false, g.blink ? COL_GOLD : COL_DIM);
    else {
      snprintf(b, sizeof b, "HI %lu", (unsigned long)g.best);
      text(b, 150, 25, false, COL_DIM);
      if (g.anim == A_NONE) {
        R(4, 26, 140, 24, COL_WELL); R(4, 26, 140, 1, COL_MAGENTA); R(4, 49, 140, 1, COL_MAGENTA);
        text("GAME OVER", 74, 48, false, g.blink ? COL_MAGENTA : COL_WHITE, 2);
      }
    }
    score(g.newBest ? COL_GOLD : COL_TEXT);
    if (g.newBest) sparkle(g.blinkF);
  }
}

}  // namespace blk
