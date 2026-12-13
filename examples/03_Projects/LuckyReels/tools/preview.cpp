// preview.cpp - render Lucky Reels screens on the Mac with the sketch's own code.
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp -o /tmp/lr_preview && /tmp/lr_preview OUTDIR
// Writes OUTDIR/<name>.ppm: the design's states (for tools/compare.py) and a few
// frames of a real spin (anim_*.ppm).
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "../lr_render.h"

static uint16_t fbuf[LW * LH];
static std::string outDir = ".";

static void save(const char *name) {
  std::string p = outDir + "/" + name + ".ppm";
  FILE *f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", LW, LH);
  for (int i = 0; i < LW * LH; i++) {
    uint16_t v = fbuf[i];
    uint8_t r = (v >> 11) << 3, g = ((v >> 5) & 63) << 2, b = (v & 31) << 3;
    r |= r >> 5; g |= g >> 6; b |= b >> 5;
    fputc(r, f); fputc(g, f); fputc(b, f);
  }
  fclose(f);
}

// a reel showing top / centre / bottom, standing still on the centre
static uint8_t custom[3][3];
static void setReel(Game &g, int r, int top, int mid, int bot) {
  custom[r][0] = bot; custom[r][1] = mid; custom[r][2] = top;
  g.reels[r].strip = custom[r]; g.reels[r].len = 3; g.reels[r].pos = 1; g.reels[r].ph = R_IDLE;
}

static Game base() {
  Game g;
  g.begin(1000);
  g.update(1000);
  g.scr = SC_GAME;
  g.lastInput = 1000;
  return g;
}

int main(int argc, char **argv) {
  if (argc > 1) outDir = argv[1];
  Renderer R;
  const int T = 100000;

  { Game g = base(); g.scr = SC_ATTRACT; g.scrT0 = T; g.now = T; g.stars = g.shownStars = 240;
    R.draw(g, fbuf); save("01_attract"); }

  { Game g = base(); g.now = T; g.stars = g.shownStars = 239; g.bet = 1;
    setReel(g, 0, S_BELL, S_SEVEN, S_CHERRY); setReel(g, 1, S_SPECIAL, S_SEVEN, S_BELL);
    setReel(g, 2, S_CHERRY, S_SEVEN, S_SPECIAL);
    g.spinning = true; g.tension = true; g.tensionT0 = T;
    g.reels[2].ph = R_SPIN; g.reels[2].startAt = T - 2000; g.reels[2].vel = SPIN_SPEED;
    R.draw(g, fbuf); save("02_about_to_stop"); }

  { Game g = base(); g.now = T; g.stars = g.shownStars = 239; g.bet = 1;
    setReel(g, 0, S_BELL, S_SEVEN, S_CHERRY); setReel(g, 1, S_SPECIAL, S_STAR, S_BELL);
    setReel(g, 2, S_LEMON, S_CLOVER, S_DIAMOND);
    g.spinning = true; g.leverAnim = true; g.leverT0 = T - 2 * T_LEVER_FRAME;
    R.draw(g, fbuf); save("03_lever"); }

  { Game g = base(); g.now = T; g.stars = g.shownStars = 238;
    setReel(g, 0, S_BELL, S_LEMON, S_CHERRY); setReel(g, 1, S_SPECIAL, S_STAR, S_BELL);
    setReel(g, 2, S_CHERRY, S_CLOVER, S_SPECIAL);
    g.result = true; g.win = 0;
    R.draw(g, fbuf); save("04_no_win"); }

  { Game g = base(); g.now = T; g.stars = g.shownStars = 244; g.bet = 2;
    setReel(g, 0, S_BELL, S_CHERRY, S_LEMON); setReel(g, 1, S_SPECIAL, S_CHERRY, S_BELL);
    setReel(g, 2, S_STAR, S_CLOVER, S_SPECIAL);
    g.result = true; g.win = 6; g.winMask = 3; g.winKind = 1; g.countT0 = T - 5000;
    R.draw(g, fbuf); save("05_small_win"); }

  { Game g = base(); g.now = T; g.scr = SC_CELEB; g.celebT0 = T - 1400; g.jackpotParty = true;
    g.countFrom = 0; g.shownStars = 1500;
    R.draw(g, fbuf); save("06_jackpot"); }

  { Game g = base(); g.now = T; g.stars = g.shownStars = 240; g.bet = 2; g.betUntil = T + 1000;
    setReel(g, 0, S_BELL, S_SEVEN, S_CHERRY); setReel(g, 1, S_SPECIAL, S_STAR, S_BELL);
    setReel(g, 2, S_CHERRY, S_CLOVER, S_SPECIAL);
    R.draw(g, fbuf); save("07_bet"); }

  { Game g = base(); g.now = T; g.scr = SC_OUT; g.stars = 0; g.freeT0 = T - 18000;
    R.draw(g, fbuf); save("08_out_of_stars"); }

  for (int p = 0; p < 4; p++) {
    Game g = base(); g.now = T; g.scr = SC_PAYS; g.page = g.pageFrom = p;
    R.draw(g, fbuf); char n[16]; snprintf(n, sizeof n, "09_pays%d", p + 1); save(n);
  }

  { Game g = base(); g.now = T; g.scr = SC_STATS; g.rec = {812, 300, 1294, 2};
    R.draw(g, fbuf); save("10_stats"); }

  { Game g = base(); g.now = T; g.scr = SC_MENU; g.menuIdx = MI_SOUND;
    R.draw(g, fbuf); save("11_menu"); }

  // ── New screens (not in the design) ──
  { Game g = base(); g.now = T; g.scr = SC_CELEB; g.celebT0 = T - 900; g.jackpotParty = false; g.winSym = S_STAR;
    g.countFrom = 0; g.shownStars = 75;
    R.draw(g, fbuf); save("new_big_win"); }
  { Game g = base(); g.now = T; g.scr = SC_OUT; g.stars = 0; g.freeT0 = T - 5000; g.dailyReady = false; g.dailyHours = 13;
    R.draw(g, fbuf); save("new_out_no_daily"); }
  { Game g = base(); g.now = T; g.scr = SC_MENU; g.menuIdx = MI_RESET; g.confirmUntil = T + 1000;
    R.draw(g, fbuf); save("new_menu_reset_confirm"); }
  { Game g = base(); g.now = T; g.scr = SC_MENU; g.menuIdx = MI_PAYS;
    R.draw(g, fbuf); save("new_menu_pays"); }
  { Game g = base(); g.now = T; g.stars = g.shownStars = 1500 + 239; g.bet = 3;
    setReel(g, 0, S_BELL, S_SPECIAL, S_CHERRY); setReel(g, 1, S_BELL, S_SPECIAL, S_CHERRY);
    setReel(g, 2, S_BELL, S_SPECIAL, S_CHERRY);
    g.result = true; g.win = 1500; g.winMask = 7; g.winKind = 2; g.winSym = S_SPECIAL; g.countT0 = T - 5000;
    R.draw(g, fbuf); save("new_jackpot_after"); }
  { Game g = base(); g.now = T; g.stars = g.shownStars = 120; g.bet = 3;
    g.result = false;
    R.draw(g, fbuf); save("new_ready"); }
  { Game g = base(); g.now = T; g.scr = SC_PAYS; g.page = 1; g.pageFrom = 0; g.pageT0 = T - 90;
    R.draw(g, fbuf); save("new_pays_slide"); }

  // ── A real spin, frame by frame (40 fps) ──
  {
    Game g; g.rng = 7; g.begin(0); g.update(0); g.stars = g.shownStars = 100;
    g.force[0] = 6; g.force[1] = 13; g.force[2] = 6;     // cherry, cherry, ... see strips
    g.press(KEY_DOWN);
    for (int f = 0; f <= 160; f++) {
      uint32_t t = f * 25;
      g.update(t);
      R.draw(g, fbuf);
      if (f % 4 == 0) { char n[32]; snprintf(n, sizeof n, "anim_%03d", f); save(n); }
    }
    printf("spin: win %d stars %d scr %d\n", g.win, (int)g.stars, g.scr);
  }
  printf("ok\n");
  return 0;
}
