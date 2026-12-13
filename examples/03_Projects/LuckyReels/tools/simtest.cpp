// simtest.cpp - play Lucky Reels on the Mac with the sketch's own game code.
//   c++ -std=c++17 -O2 -I.. tools/simtest.cpp -o /tmp/lr_sim && /tmp/lr_sim [OUTDIR]
// 1) 20000 random spins: checks nothing gets stuck, counts the money flow and timings.
// 2) Scripted runs (tap-stop, tension, jackpot, out of stars) saving a few frames.
#include <stdio.h>
#include <string>
#include "../lr_render.h"

static int sounds[32];
static void hook(int s, int) { sounds[s]++; }
static uint16_t fbuf[LW * LH];
static std::string outDir;
static Renderer R;

static void save(Game &g, const char *name) {
  if (outDir.empty()) return;
  R.draw(g, fbuf);
  std::string p = outDir + "/" + name + ".ppm";
  FILE *f = fopen(p.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", LW, LH);
  for (int i = 0; i < LW * LH; i++) {
    uint16_t v = fbuf[i];
    uint8_t r = (v >> 11) << 3, gg = ((v >> 5) & 63) << 2, b = (v & 31) << 3;
    fputc(r | r >> 5, f); fputc(gg | gg >> 6, f); fputc(b | b >> 5, f);
  }
  fclose(f);
}

static uint32_t T = 1000;
static void run(Game &g, uint32_t ms) { for (uint32_t e = 0; e < ms; e += 25) { T += 25; g.update(T); } }

int main(int argc, char **argv) {
  if (argc > 1) outDir = argv[1];
  int fails = 0;
  // ── 1. many spins ──
  {
    Game g; g.sfx = hook; g.rng = 99; g.begin(T); g.update(T);
    g.stars = 1000000; g.shownStars = g.stars; g.bet = 1;
    long paid = 0, wins = 0, triples = 0, jack = 0, tens = 0;
    uint32_t maxSpin = 0, minSpin = 999999;
    for (int i = 0; i < 20000; i++) {
      if (g.scr != SC_GAME) { g.press(KEY_PRESS); g.endParty(); g.go(SC_GAME); }
      int32_t before = g.stars;
      g.press(KEY_DOWN);
      if (!g.spinning) { printf("spin %d did not start (scr %d)\n", i, g.scr); fails++; break; }
      uint32_t t0 = T; bool sawTension = false;
      while (g.spinning && T - t0 < 10000) { run(g, 25); sawTension |= g.tension; }
      if (g.spinning) { printf("spin %d stuck\n", i); fails++; break; }
      uint32_t d = T - t0; if (d > maxSpin) maxSpin = d; if (d < minSpin) minSpin = d;
      tens += sawTension;
      int32_t w = g.stars - (before - 1);
      if (w != g.win) { printf("spin %d: stars %d -> %d but win %d\n", i, before, g.stars, g.win); fails++; }
      // the landed symbols must be the targets
      for (int r = 0; r < 3; r++) {
        int c = (int)floorf(g.reels[r].pos + 0.5f) % STRIP_LEN;
        if (c != g.reels[r].target) { printf("spin %d reel %d landed %d target %d\n", i, r, c, g.reels[r].target); fails++; }
        if (fabsf(g.reels[r].pos - roundf(g.reels[r].pos)) > 0.001f) { printf("spin %d reel %d off grid %f\n", i, r, g.reels[r].pos); fails++; }
      }
      paid += g.win; wins += g.win > 0; triples += g.winKind == 2; jack += g.winKind == 2 && g.winSym == S_SPECIAL;
      run(g, 50);
      g.finishCount();
      if (fails > 5) break;
    }
    printf("20000 spins: return %.3f, wins %.3f, triples 1/%.0f, jackpots %ld, tension %.3f, spin %u..%u ms\n",
           paid / 20000.0, wins / 20000.0, triples ? 20000.0 / triples : 0, jack, tens / 20000.0, minSpin, maxSpin);
  }
  // ── 2. tap stops: three quick presses stop the reels early, in order ──
  {
    Game g; g.sfx = hook; g.rng = 5; g.begin(T); g.update(T); g.go(SC_GAME);
    g.force[0] = 0; g.force[1] = 0; g.force[2] = 2;   // cherry, bell: no tension
    uint32_t t0 = T;
    g.press(KEY_DOWN); run(g, 500);
    g.press(KEY_PRESS); run(g, 100); g.press(KEY_PRESS); run(g, 100); g.press(KEY_PRESS);
    while (g.spinning && T - t0 < 6000) run(g, 25);
    printf("tap-stop: all stopped after %u ms (auto would be ~2100+)\n", T - t0);
    if (T - t0 > 1700) { printf("  tap stop too slow\n"); fails++; }
  }
  // ── 3. tension: reels 1 and 2 both seven ──
  {
    Game g; g.sfx = hook; g.rng = 5; g.begin(T); g.update(T); g.go(SC_GAME);
    int i7a = -1, i7b = -1, i7c = -1;
    for (int i = 0; i < STRIP_LEN; i++) { if (STRIPS[0][i] == S_SEVEN) i7a = i; if (STRIPS[1][i] == S_SEVEN) i7b = i; if (STRIPS[2][i] == S_SPECIAL) i7c = i; }
    g.force[0] = i7a; g.force[1] = i7b; g.force[2] = i7c;
    uint32_t t0 = T; g.press(KEY_DOWN);
    bool shot = false;
    while (g.spinning && T - t0 < 8000) {
      run(g, 25);
      if (g.tension && !shot && T - g.tensionT0 > 400) { save(g, "sim_tension"); shot = true; }
    }
    printf("tension: last reel landed after %u ms, sound tension %d\n", T - t0, sounds[SFX_TENSION]);
    if (!shot) { printf("  no tension\n"); fails++; }
    save(g, "sim_tension_end");
  }
  // ── 4. jackpot party, then back ──
  {
    Game g; g.sfx = hook; g.rng = 5; g.begin(T); g.update(T); g.go(SC_GAME); g.bet = 3; g.stars = 240;
    for (int r = 0; r < 3; r++) for (int i = 0; i < STRIP_LEN; i++) if (STRIPS[r][i] == S_SPECIAL) g.force[r] = i;
    uint32_t t0 = T; g.press(KEY_DOWN);
    while (g.spinning) run(g, 25);
    printf("jackpot: win %d scr %d (6 = party) stars %d jackpots %d\n", g.win, g.scr, g.stars, g.rec.jackpots);
    uint32_t p0 = T;
    for (int k = 0; k < 12; k++) { run(g, 250); char n[32]; snprintf(n, sizeof n, "sim_party_%02d", k); save(g, n); }
    printf("  party lasted until scr %d after %u ms, shown %d\n", g.scr, T - p0, g.shownStars);
    if (g.scr != SC_GAME || g.win != 1500) fails++;
    (void)t0;
  }
  // ── 5. out of stars, free stars, daily ──
  {
    Game g; g.sfx = hook; g.rng = 3; g.begin(T); g.update(T); g.go(SC_GAME); g.stars = g.shownStars = 1; g.bet = 3;
    g.force[0] = 1; g.force[1] = 2; g.force[2] = 4;      // lemon bell bell? no win
    g.press(KEY_DOWN);
    while (g.spinning) run(g, 25);
    run(g, 1500);
    printf("out: scr %d (5 = out) stars %d\n", g.scr, g.stars);
    save(g, "sim_out");
    if (g.scr != SC_OUT) fails++;
    run(g, 61000);
    printf("  after a minute: scr %d stars %d\n", g.scr, g.stars);
    if (g.stars != FREE_STARS) fails++;
    g.go(SC_OUT); g.stars = 0; g.dailyReady = true; g.press(KEY_PRESS);
    printf("  daily: scr %d stars %d ready %d\n", g.scr, g.stars, g.dailyReady);
    if (g.stars != DAILY_STARS) fails++;
  }
  // ── 6. menu: sound toggle, reset needs two presses ──
  {
    Game g; g.sfx = hook; g.begin(T); g.update(T); g.go(SC_GAME); g.stars = 7;
    g.press(KEY_HOLD); int v0 = g.volume; g.press(KEY_PRESS);
    if (g.volume != (v0 + 1) % 5) { printf("volume step failed\n"); fails++; }
    for (int i = 0; i < 4; i++) g.press(KEY_PRESS);        // round to where it was
    if (g.volume != v0 || g.soundOn != (v0 > 0)) { printf("volume cycle failed\n"); fails++; }
    g.press(KEY_DOWN); g.press(KEY_PRESS);
    if (g.stars != 7) { printf("reset after one press\n"); fails++; }
    run(g, 200); g.press(KEY_PRESS);
    if (g.stars != START_STARS) { printf("reset failed\n"); fails++; }
    g.press(KEY_HOLD); g.press(KEY_UP); g.press(KEY_PRESS);   // up from SOUND -> ... check pays
    printf("menu ok: scr %d\n", g.scr);
  }
  printf(fails ? "FAILS %d\n" : "all good\n", fails);
  return fails != 0;
}
