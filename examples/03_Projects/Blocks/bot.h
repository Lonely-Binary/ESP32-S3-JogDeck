// bot.h - an autoplayer, for testing only. It works the lever like a person
// (taps to rotate, pushes up/down to move, holds to drop), so everything it
// does goes through control() exactly as the real lever does.
#pragma once
#include "blocks.h"

namespace bot {
using namespace blk;

static int on = 0;                     // 0 off, 1 plays well, 2 drops everything at once
static uint32_t planned = 0;
static int tgtR = 0, tgtY = 0;
static uint32_t frameNo = 0;

static float evaluate() {
  int h[ROWS], holes = 0, agg = 0, bump = 0, full = 0;
  for (int r = 0; r < ROWS; r++) {
    h[r] = 0;
    for (int c = COLS - 1; c >= 0; c--) if (g.grid[c][r]) { h[r] = c + 1; break; }
    for (int c = 0; c < h[r]; c++) if (!g.grid[c][r]) holes++;
    agg += h[r];
    if (r) bump += h[r] > h[r - 1] ? h[r] - h[r - 1] : h[r - 1] - h[r];
  }
  for (int c = 0; c < COLS; c++) {
    bool f = true;
    for (int r = 0; r < ROWS; r++) if (!g.grid[c][r]) f = false;
    full += f;
  }
  return -0.51f * agg + 0.76f * full - 0.36f * holes - 0.18f * bump;
}

static void plan() {
  float best = -1e9f;
  tgtR = g.p.r; tgtY = g.p.y;
  for (int r = 0; r < 4; r++)
    for (int y = -3; y < ROWS; y++) {
      int x = g.p.x;
      if (!fits(g.p.k, r, x, y)) continue;
      while (fits(g.p.k, r, x - 1, y)) x--;
      uint8_t save[COLS][ROWS];
      memcpy(save, g.grid, sizeof save);
      bool ok = true;
      for (int i = 0; i < 4; i++) {
        int cx = x + ROTS[g.p.k][r][i][0], cy = y + ROTS[g.p.k][r][i][1];
        if (cx >= COLS) ok = false; else g.grid[cx][cy] = 1;
      }
      float v = ok ? evaluate() : -1e8f;
      memcpy(g.grid, save, sizeof save);
      if (v > best) { best = v; tgtR = r; tgtY = y; }
    }
  planned = g.pieces;
}

// What the bot holds this frame: up, down, centre.
static void step(bool &up, bool &down, bool &ctr) {
  up = down = ctr = false;
  if (!on) return;
  frameNo++;
  bool pulse = frameNo & 1;            // press on one frame, let go on the next
  if (g.screen == TITLE || g.screen == PAUSE) { ctr = pulse; return; }
  if (g.screen == OVER) { ctr = g.anim == A_NONE && g.t > 900 && pulse; return; }
  if (!g.hasPiece) return;
  if (on == 2) { ctr = !lv.dropped; return; }
  if (planned != g.pieces) plan();
  if (g.p.r != tgtR) { ctr = pulse; return; }
  if (g.p.y < tgtY) { down = pulse; return; }
  if (g.p.y > tgtY) { up = pulse; return; }
  ctr = !lv.dropped;                    // hold: soft drop, then hard drop, then let go
}
}  // namespace bot
