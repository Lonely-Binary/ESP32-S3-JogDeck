// lr_game.h - Lucky Reels: the game itself, in plain C++ (no Arduino), so the Mac preview
// in tools/ can run exactly the same code as the board.
//
// Time is milliseconds from the caller (millis() on the board). Input comes in as
// press(KEY_...). Sounds go out through the sfx hook; the light on the back is read
// from lightRGB().
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

// ── Symbols and pay table ─────────────────────────────────────────────────────
enum Sym { S_CHERRY, S_LEMON, S_BELL, S_CLOVER, S_STAR, S_DIAMOND, S_SEVEN, S_SPECIAL };
// Three of a kind pays this many times the bet. Cherries anywhere: 2 pay 3, 1 pays 1.
static const int PAY3[8] = {6, 8, 15, 10, 25, 50, 100, 500};
#define PAY_CHERRY2 3
#define PAY_CHERRY1 1
#define BIG_WIN_X 10        // three of a kind paying 10x or more gets the full-screen party

// The reel strips, 18 stops each: 3 cherry, 3 lemon, 3 bell, 3 clover, 2 star, 2 diamond,
// 1 seven, 1 special. Every stop is equally likely: 94 % back over time, a win on 44 % of
// spins, three of a kind about 1 in 46, the jackpot about 1 in 5800.
#define STRIP_LEN 18
static const uint8_t STRIPS[3][STRIP_LEN] = {
  {0, 1, 2, 3, 4, 0, 5, 1, 6, 2, 3, 0, 4, 1, 7, 2, 5, 3},
  {2, 0, 3, 1, 5, 2, 4, 0, 7, 3, 1, 6, 2, 0, 4, 3, 5, 1},
  {3, 1, 0, 4, 2, 6, 1, 3, 5, 0, 2, 7, 1, 4, 3, 0, 5, 2},
};

// ── Timing (ms) ──────────────────────────────────────────────────────────────
#define T_LEVER_FRAME   60      // design: lever strip, 5 frames x 60 ms
#define T_REEL_START    120     // reels start when the lever hits the bottom
#define T_REEL_GAP      70      // between reel starts
#define T_AUTO_STOP0    950     // reel 1 stops by itself (from the pull)
#define T_AUTO_GAP      420     // then reel 2, reel 3
#define T_TENSION       1500    // extra spin for reel 3 when reels 1 and 2 match
#define T_MIN_SPIN      320     // a tap cannot stop a reel sooner than this after it started
#define T_SETTLE        160     // after the last stop, before the result shows
#define T_BET_SHOW      1600    // bet overlay stays after the last flick
#define T_CELEB_BIG     2200
#define T_CELEB_JACKPOT 2600    // design: 2.5 s, then back
#define T_TO_ATTRACT    25000   // idle on the game screen -> attract
#define T_FREE_WAIT     60000   // out of stars: 10 free every minute
#define FREE_STARS      10
#define DAILY_STARS     50
#define START_STARS     100
static const uint8_t VOLUME_PCT[5] = {0, 35, 55, 75, 100};   // speaker volume per level
#define SPIN_SPEED      24.0f   // symbols per second at full speed

enum Key { KEY_NONE, KEY_UP, KEY_DOWN, KEY_PRESS, KEY_HOLD };
enum Scr { SC_ATTRACT, SC_GAME, SC_MENU, SC_STATS, SC_PAYS, SC_OUT, SC_CELEB };
enum ReelPh { R_IDLE, R_SPIN, R_STOP };
enum Sfx {
  SFX_LEVER, SFX_TICK, SFX_STOP, SFX_TENSION, SFX_WIN, SFX_NOWIN, SFX_COIN, SFX_BIG, SFX_JACKPOT,
  SFX_BET, SFX_MENU, SFX_SELECT, SFX_BONUS, SFX_FREE, SFX_EMPTY
};
enum MenuItem { MI_STATS, MI_SOUND, MI_RESET, MI_PAYS, MI_APPS, MI_COUNT };

struct Records { int32_t best, bigWin, spins, jackpots; };

struct Reel {
  const uint8_t *strip = STRIPS[0];
  int len = STRIP_LEN;
  float pos = 0;                 // symbol index on the payline (fractional while moving)
  float vel = 0;                 // symbols per second
  ReelPh ph = R_IDLE;
  uint32_t startAt = 0;          // when it starts to turn
  // stopping: pos(t) = from + dist * ease(t / dur), then a small bounce
  float from = 0, dist = 0;
  uint32_t stopT0 = 0, stopDur = 0;
  int target = 0;                // stop index it lands on
  int lastTick = 0;              // last symbol that crossed the payline, for the tick sound
  uint8_t sym(int i) const { i %= len; if (i < 0) i += len; return strip[i]; }
  uint8_t center() const { return sym((int)floorf(pos + 0.5f)); }
};

typedef void (*SfxHook)(int sfx, int param);

struct Game {
  // ── kept in NVS ──
  int32_t stars = START_STARS;
  int bet = 1;
  Records rec = {START_STARS, 0, 0, 0};
  bool soundOn = true;           // volume > 0
  int volume = 3;                // 0 off, 1 low, 2 mid, 3 high, 4 max
  bool dirty = false;            // something to save

  // ── screens ──
  Scr scr = SC_ATTRACT;
  uint32_t now = 0, scrT0 = 0, lastInput = 0;
  Reel reels[3];

  // spin
  bool spinning = false;
  uint32_t spinT0 = 0, leverT0 = 0;
  bool leverAnim = false;
  int nextStop = 0;              // next reel a tap stops
  uint32_t autoStop[3] = {0, 0, 0};
  bool tension = false;
  uint32_t tensionT0 = 0;
  uint32_t allStoppedAt = 0;

  // result
  bool result = false;           // a result is on screen
  int win = 0;                   // stars won
  int winMask = 0;               // reels that make the win (bits)
  int winKind = 0;               // 0 none, 1 cherries, 2 three of a kind
  int winSym = 0;
  int32_t shownStars = START_STARS;   // the number on screen, counts up after a win
  int32_t countFrom = 0, countTo = 0;
  uint32_t countT0 = 0, countDur = 0;
  int lastCoin = 0;

  // bet overlay
  uint32_t betUntil = 0;

  // party
  bool jackpotParty = false;
  uint32_t celebT0 = 0, celebDur = 0;

  // menu, pay table
  int menuIdx = MI_SOUND;
  uint32_t confirmUntil = 0;
  int page = 0, pageFrom = 0;
  uint32_t pageT0 = 0;
  Scr payBack = SC_MENU;
  bool appsWanted = false;       // APPS picked: the sketch opens the Apps screen

  // free stars
  uint32_t freeT0 = 0;
  bool dailyReady = true;        // set by the sketch from its clock
  uint32_t dailyHours = 0;       // hours left when not ready

  // forced outcome for tests (-1 = random)
  int force[3] = {-1, -1, -1};

  SfxHook sfx = nullptr;
  uint32_t rng = 0x12345678;

  // ───────────────────────────────────────────────────────────────────────────
  uint32_t rand32() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
  void play(int s, int p = 0) { if (sfx && soundOn) sfx(s, p); }
  void go(Scr s) { scr = s; scrT0 = now; }

  void begin(uint32_t t) {
    now = t; lastInput = t;
    for (int r = 0; r < 3; r++) {
      reels[r].strip = STRIPS[r];
      reels[r].len = STRIP_LEN;
      reels[r].pos = (float)(rand32() % STRIP_LEN);
      reels[r].ph = R_IDLE;
    }
    if (bet > stars && stars > 0) bet = stars;
    shownStars = stars;
    go(stars <= 0 ? SC_OUT : SC_ATTRACT);
    if (scr == SC_OUT) freeT0 = t;
  }

  // ── Input ───────────────────────────────────────────────────────────────────
  void press(Key k) {
    lastInput = now;
    switch (scr) {
      case SC_ATTRACT:
        if (k == KEY_DOWN) { go(SC_GAME); pull(); }
        else if (k == KEY_HOLD) openMenu();
        else if (k != KEY_NONE) go(SC_GAME);
        break;
      case SC_GAME: gameKey(k); break;
      case SC_CELEB:
        if (k == KEY_PRESS) endParty();          // not DOWN: a held lever repeats
        break;
      case SC_MENU: menuKey(k); break;
      case SC_STATS:
        if (k == KEY_PRESS || k == KEY_HOLD) { go(SC_MENU); play(SFX_MENU); }
        break;
      case SC_PAYS:
        if (k == KEY_UP || k == KEY_DOWN) {
          int n = (page + (k == KEY_DOWN ? 1 : 3)) % 4;
          pageFrom = page; page = n; pageT0 = now; play(SFX_MENU, page);
        } else if (k == KEY_PRESS || k == KEY_HOLD) { go(payBack); play(SFX_MENU); }
        break;
      case SC_OUT:
        if (k == KEY_PRESS && dailyReady) {
          dailyReady = false;
          stars += DAILY_STARS; dirty = true;
          startCount(0, stars, 900);
          bet = 1; result = false;
          play(SFX_BONUS);
          go(SC_GAME);
        } else if (k == KEY_HOLD) openMenu();
        break;
    }
  }

  void gameKey(Key k) {
    bool betOpen = (int32_t)(betUntil - now) > 0;
    if (spinning) {                            // press stops the next reel; a held lever does not
      if (k == KEY_PRESS) tapStop();
      return;
    }
    if (k == KEY_HOLD) { openMenu(); return; }
    if (betOpen && (k == KEY_UP || k == KEY_DOWN)) {
      int b = bet + (k == KEY_UP ? 1 : -1);
      int maxBet = stars < 3 ? (stars < 1 ? 1 : stars) : 3;
      if (b < 1) b = 1;
      if (b > maxBet) b = maxBet;
      if (b != bet) { bet = b; dirty = true; play(SFX_BET, bet); }
      else play(SFX_EMPTY);
      betUntil = now + T_BET_SHOW;
      return;
    }
    if (betOpen && k == KEY_PRESS) { betUntil = now; play(SFX_SELECT); return; }
    if (k == KEY_UP) { betUntil = now + T_BET_SHOW; play(SFX_BET, bet); return; }
    if (k == KEY_DOWN) { pull(); return; }
    if (k == KEY_PRESS) { finishCount(); }
  }

  void openMenu() { go(SC_MENU); confirmUntil = 0; play(SFX_SELECT); }

  void menuKey(Key k) {
    if (k == KEY_UP || k == KEY_DOWN) {
      menuIdx = (menuIdx + (k == KEY_DOWN ? 1 : MI_COUNT - 1)) % MI_COUNT;
      confirmUntil = 0; play(SFX_MENU, menuIdx);
    } else if (k == KEY_HOLD) {
      go(stars <= 0 ? SC_OUT : SC_GAME); play(SFX_MENU);
      if (scr == SC_OUT && !freeT0) freeT0 = now;
    } else if (k == KEY_PRESS) {
      switch (menuIdx) {
        case MI_STATS: go(SC_STATS); play(SFX_SELECT); break;
        case MI_PAYS: payBack = SC_MENU; page = pageFrom = 0; pageT0 = 0; go(SC_PAYS); play(SFX_SELECT); break;
        case MI_SOUND:                         // OFF -> LOW -> MID -> HIGH -> MAX -> OFF
          volume = (volume + 1) % 5; soundOn = volume > 0; dirty = true; play(SFX_BET, volume); break;
        case MI_RESET:
          if ((int32_t)(confirmUntil - now) > 0) {
            confirmUntil = 0;
            stars = START_STARS; shownStars = stars; bet = 1; result = false; dirty = true;
            play(SFX_BONUS);
            go(SC_GAME);
          } else { confirmUntil = now + 3000; play(SFX_SELECT); }
          break;
        case MI_APPS: appsWanted = true; play(SFX_SELECT); break;
      }
    }
  }

  // ── Spin ────────────────────────────────────────────────────────────────────
  void pull() {
    if (spinning) return;
    if (stars <= 0) { go(SC_OUT); freeT0 = now; play(SFX_EMPTY); return; }
    finishCount();
    if (bet > stars) bet = stars;
    stars -= bet; shownStars = stars;
    rec.spins++; dirty = true;
    spinning = true; result = false; win = 0; winMask = 0; winKind = 0;
    betUntil = 0;
    spinT0 = leverT0 = now; leverAnim = true;
    nextStop = 0; tension = false; allStoppedAt = 0;
    for (int r = 0; r < 3; r++) {
      Reel &R = reels[r];
      R.ph = R_SPIN;
      R.startAt = now + T_REEL_START + r * T_REEL_GAP;
      R.vel = 0;
      R.target = force[r] >= 0 ? force[r] : (int)(rand32() % R.len);
      R.lastTick = (int)floorf(R.pos);
      autoStop[r] = now + T_AUTO_STOP0 + r * T_AUTO_GAP;
    }
    play(SFX_LEVER);
  }

  void tapStop() {
    // stop the next reel that is still spinning
    for (int r = nextStop; r < 3; r++) {
      if (reels[r].ph != R_SPIN) continue;
      uint32_t earliest = reels[r].startAt + T_MIN_SPIN;
      if (tension && r == 2 && (int32_t)(tensionT0 + 600 - earliest) > 0) earliest = tensionT0 + 600;
      uint32_t at = (int32_t)(now - earliest) >= 0 ? now : earliest;
      if ((int32_t)(autoStop[r] - at) > 0) autoStop[r] = at;
      // later reels keep their gap after this one
      for (int q = r + 1; q < 3; q++)
        if ((int32_t)(autoStop[q] - (autoStop[q - 1] + 180)) < 0) autoStop[q] = autoStop[q - 1] + 180;
      nextStop = r + 1;
      return;
    }
  }

  void beginStop(Reel &R) {
    // Land on R.target about 1.6 - 2.6 symbols on, easing out from the spin speed. While the
    // reel is a blur, the strip is quietly turned by whole symbols so the target comes up at
    // that distance: the motion never jumps and every tap stops at once.
    const float D = 1.6f;
    float p = R.pos;
    float land = ceilf(p + D);
    int at = ((int)land) % R.len;
    int k = ((R.target - at) % R.len + R.len) % R.len;
    R.pos = p + k; land += k;
    R.from = R.pos; R.dist = land - R.pos;
    float v = R.vel > 4 ? R.vel : 4;
    float dur = 3.0f * R.dist / v * 1000.0f / 0.78f;          // ease-out cubic starts at 3*dist/dur
    if (dur < 220) dur = 220;
    if (dur > 1200) dur = 1200;
    R.stopDur = (uint32_t)dur;
    R.stopT0 = now;
    R.ph = R_STOP;
    R.lastTick = (int)floorf(R.pos);
  }

  // Ease-out cubic over the first 78 %, then a small bounce past the line and back
  static float easeStop(float t) {
    const float k = 0.78f;
    if (t >= k) return 1;
    float u = 1 - t / k;
    return 1 - u * u * u;
  }
  static float bounceOffset(float t) {           // in symbols, positive = past the line
    const float k = 0.78f;
    if (t < k || t >= 1) return 0;
    float u = (t - k) / (1 - k);
    return 0.12f * sinf(u * 3.14159f) * (1 - u * 0.3f);
  }

  void updateReels(float dt) {
    bool any = false;
    for (int r = 0; r < 3; r++) {
      Reel &R = reels[r];
      if (R.ph == R_SPIN) {
        any = true;
        if ((int32_t)(now - R.startAt) < 0) {
          // wind up: a small pull back against the spin before it goes
          continue;
        }
        float ts = (now - R.startAt) / 1000.0f;
        R.vel = ts < 0.18f ? SPIN_SPEED * (ts / 0.18f) : SPIN_SPEED;
        if (tension && r == 2) R.vel = SPIN_SPEED * 1.15f;
        R.pos += R.vel * dt;
        if (R.pos >= R.len * 64) R.pos -= R.len * 32;
        if ((int32_t)(now - autoStop[r]) >= 0 && mayStop(r)) beginStop(R);
      }
      if (R.ph == R_STOP) {
        any = true;
        float t = (float)(now - R.stopT0) / R.stopDur;
        if (t >= 1) {
          R.pos = fmodf(R.from + R.dist, (float)R.len);
          R.ph = R_IDLE; R.vel = 0;
          R.lastTick = (int)floorf(R.pos);
          play(SFX_STOP, r);
          onReelStopped(r);
        } else {
          float e = easeStop(t);
          float np = R.from + R.dist * e;
          R.vel = (np - R.pos) * 1000.0f / 25;   // rough, for the blur choice
          R.pos = np;
        }
      }
    }
    if (spinning && !any && allStoppedAt && (int32_t)(now - allStoppedAt) >= T_SETTLE) settle();
  }

  // reel 2 may start to slow down 180 ms after reel 1 did; reel 3 waits until reel 2 has
  // landed (that is when the tension starts)
  bool mayStop(int r) const {
    if (r == 0) return true;
    const Reel &P = reels[r - 1];
    if (P.ph == R_IDLE) return true;
    return r == 1 && P.ph == R_STOP && now - P.stopT0 >= 180;
  }

  // speed of a reel in symbols/s, for the blur
  float speed(int r) const {
    const Reel &R = reels[r];
    if (R.ph == R_SPIN) return (int32_t)(now - R.startAt) < 0 ? 0 : R.vel;
    if (R.ph == R_STOP) {
      float t = (float)(now - R.stopT0) / R.stopDur;
      const float k = 0.78f;
      if (t >= k) return 0;
      float u = t / k;
      return 3 * R.dist * (1 - u) * (1 - u) / (R.stopDur * k / 1000.0f);
    }
    return 0;
  }
  // where a reel is drawn: pos plus the bounce
  float drawPos(int r) const {
    const Reel &R = reels[r];
    if (R.ph == R_STOP) {
      float t = (float)(now - R.stopT0) / R.stopDur;
      return R.pos + bounceOffset(t);
    }
    return R.pos;
  }

  void onReelStopped(int r) {
    if (nextStop <= r) nextStop = r + 1;
    if (r == 1) {
      uint8_t a = reels[0].center(), b = reels[1].center();
      if (a == b) {
        tension = true;
        tensionT0 = now;
        uint32_t t = now + (nextStop >= 3 ? 700 : T_TENSION);
        if ((int32_t)(autoStop[2] - t) < 0) autoStop[2] = t;
        play(SFX_TENSION, a);
      }
    }
    if (r == 2) allStoppedAt = now;
  }

  void settle() {
    spinning = false; tension = false; leverAnim = false;
    uint8_t s[3] = {reels[0].center(), reels[1].center(), reels[2].center()};
    win = 0; winMask = 0; winKind = 0;
    if (s[0] == s[1] && s[1] == s[2]) {
      win = PAY3[s[0]] * bet; winMask = 7; winKind = 2; winSym = s[0];
    } else {
      int n = 0, m = 0;
      for (int r = 0; r < 3; r++) if (s[r] == S_CHERRY) { n++; m |= 1 << r; }
      if (n) { win = (n == 2 ? PAY_CHERRY2 : PAY_CHERRY1) * bet; winMask = m; winKind = 1; winSym = S_CHERRY; }
    }
    result = true;
    if (win) {
      int32_t before = stars;
      stars += win; dirty = true;
      if (win > rec.bigWin) rec.bigWin = win;
      if (stars > rec.best) rec.best = stars;
      bool party = winKind == 2 && PAY3[winSym] >= BIG_WIN_X;
      if (winKind == 2 && winSym == S_SPECIAL) rec.jackpots++;
      if (party) {
        jackpotParty = winSym == S_SPECIAL;
        celebT0 = now; celebDur = jackpotParty ? T_CELEB_JACKPOT : T_CELEB_BIG;
        startCount(before, stars, celebDur - 600);
        play(jackpotParty ? SFX_JACKPOT : SFX_BIG);
        go(SC_CELEB);
      } else {
        int d = 250 + win * 90; if (d > 1400) d = 1400;
        startCount(before, stars, d);
        play(SFX_WIN, win);
      }
    } else {
      play(SFX_NOWIN);
    }
  }

  void startCount(int32_t from, int32_t to, uint32_t dur) {
    countFrom = from; countTo = to; countT0 = now; countDur = dur; shownStars = from; lastCoin = 0;
  }
  void finishCount() { shownStars = stars; countDur = 0; }

  void endParty() {
    if (scr != SC_CELEB) return;
    finishCount();
    go(SC_GAME);
  }

  // ── Every frame ─────────────────────────────────────────────────────────────
  void update(uint32_t t) {
    float dt = (t - now) / 1000.0f;
    if (dt < 0 || dt > 0.1f) dt = 0.1f;
    now = t;
    if (leverAnim && now - leverT0 >= 5 * T_LEVER_FRAME) leverAnim = false;
    updateReels(dt);
    // tick when a symbol passes the payline on a reel at speed
    for (int r = 0; r < 3; r++) {
      Reel &R = reels[r];
      if (R.ph == R_IDLE) continue;
      int cur = (int)floorf(R.pos);
      if (cur != R.lastTick) { R.lastTick = cur; play(SFX_TICK, r); }
    }
    // counting stars up
    if (countDur) {
      uint32_t e = now - countT0;
      if (e >= countDur) { shownStars = countTo; countDur = 0; }
      else {
        float u = (float)e / countDur;
        u = 1 - (1 - u) * (1 - u);
        shownStars = countFrom + (int32_t)((countTo - countFrom) * u);
      }
      int coins = (int)(shownStars - countFrom);
      int step = (countTo - countFrom) > 40 ? (countTo - countFrom) / 30 : 1;
      if (coins / step != lastCoin / step) { lastCoin = coins; play(SFX_COIN, coins); }
    }
    if (scr == SC_CELEB && now - celebT0 >= celebDur) endParty();
    // out of stars?
    if (scr == SC_GAME && !spinning && result && stars <= 0 && !countDur && now - lastInput > 1200) {
      go(SC_OUT); freeT0 = now; play(SFX_EMPTY);
    }
    if (scr == SC_OUT && freeT0 && now - freeT0 >= T_FREE_WAIT) {
      stars += FREE_STARS; dirty = true; bet = 1; result = false;
      startCount(0, stars, 600);
      freeT0 = 0; play(SFX_FREE);
      go(SC_GAME);
    }
    // idle
    if ((scr == SC_GAME && !spinning) || scr == SC_MENU || scr == SC_STATS || scr == SC_PAYS) {
      if (now - lastInput > T_TO_ATTRACT && stars > 0) { finishCount(); go(SC_ATTRACT); }
    }
  }

  bool betOpen() const { return scr == SC_GAME && !spinning && (int32_t)(betUntil - now) > 0; }
  bool busy() const { return spinning || countDur || scr == SC_CELEB; }

  // ── The light on the back ──────────────────────────────────────────────────
  void lightRGB(uint8_t &r, uint8_t &g, uint8_t &b) const {
    r = g = b = 0;
    uint32_t t = now;
    if (scr == SC_CELEB) {                                  // rainbow
      float h = fmodf((t - celebT0) / 400.0f, 1.0f) * 6;
      int i = (int)h; float f = h - i;
      float v[6][3] = {{1, f, 0}, {1 - f, 1, 0}, {0, 1, f}, {0, 1 - f, 1}, {f, 0, 1}, {1, 0, 1 - f}};
      r = (uint8_t)(v[i][0] * 120); g = (uint8_t)(v[i][1] * 120); b = (uint8_t)(v[i][2] * 120);
      return;
    }
    if (spinning) {                                         // chase: amber / red, flicking each 70 ms
      int k = (t - spinT0) / 70;
      if (tension) { bool on = ((t - spinT0) / 110) & 1; r = on ? 140 : 20; g = on ? 10 : 0; return; }
      static const uint8_t C[4][3] = {{120, 60, 0}, {20, 8, 0}, {120, 20, 4}, {40, 20, 0}};
      r = C[k & 3][0]; g = C[k & 3][1]; b = C[k & 3][2];
      return;
    }
    if (scr == SC_GAME && result && win && countDur) {      // flash green while counting
      bool on = ((t - countT0) / 90) & 1;
      g = on ? 120 : 10; r = on ? 20 : 0; b = on ? 30 : 0;
      return;
    }
    if (scr == SC_ATTRACT) {                                // slow amber breathing
      float s = 0.5f - 0.5f * cosf((t - scrT0) / 1600.0f * 6.2832f);
      r = (uint8_t)(6 + 40 * s); g = (uint8_t)(2 + 18 * s);
      return;
    }
    if (scr == SC_OUT) { r = 18; return; }
  }
};
