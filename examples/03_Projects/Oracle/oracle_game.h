// oracle_game.h - the Oracle's state machine: spin, slow down, land, reveal.
//
// Follows the design's prototype: a fixed 30 Hz step(), a scene() that says
// what to draw, and the input handlers onDir / onDirUp / onPress / onLong.
// The sketch provides the sounds and the random numbers (see the externs).
#pragma once
#include "oracle_render.h"
#include "content.h"

// ── Provided by the sketch (or the Mac preview) ──────────────────────────────
void sfxTick(float pitch);        // the "tick" of one item passing the pointer
void sfxClack();                  // a stick knocking in the cylinder
void sfxChord(bool minor);        // the reveal
void sfxWhoosh();                 // a card or stick coming out
uint32_t oRandom();               // any 32-bit random number

static inline float frand() { return (oRandom() >> 8) / 16777216.0f; }   // 0 .. <1
static inline int irand(int n) { return (int)(frand() * n); }

// ── Decision lists: the user's own (from the settings page) and built-in ─────
#define MAX_LISTS 12
#define MAX_ITEMS 12
#define ITEM_LEN 12
struct OList { char name[ITEM_LEN + 1]; uint8_t n; char item[MAX_ITEMS][ITEM_LEN + 1]; const char *ptr[MAX_ITEMS]; };
static OList g_lists[MAX_LISTS];
static int g_nLists = 0;

// The mode menu: every list, then TAROT, then FORTUNE (the sketch adds SETTINGS and APPS after them)
static const char *g_menu[MAX_LISTS + 4];
static int g_nMenu = 0;

static void copyField(char *dst, const char *src, int max) {
  int n = 0;
  while (*src && n < max) {
    unsigned char c = *src++;
    if (c == '\r' || c == '\t') continue;
    if (c < 32 || c > 126) c = '?';
    dst[n++] = (char)c;
  }
  while (n && dst[n - 1] == ' ') n--;
  dst[n] = 0;
}
// Add a list; items are one per line. Returns false if it was empty or full.
static bool addList(const char *name, const char *lines) {
  if (g_nLists >= MAX_LISTS) return false;
  OList &L = g_lists[g_nLists];
  memset(&L, 0, sizeof L);
  copyField(L.name, name, ITEM_LEN);
  const char *p = lines;
  while (*p && L.n < MAX_ITEMS) {
    const char *e = p;
    while (*e && *e != '\n') e++;
    char buf[64];
    int len = e - p < 63 ? e - p : 63;
    memcpy(buf, p, len); buf[len] = 0;
    char *b = buf;
    while (*b == ' ') b++;
    copyField(L.item[L.n], b, ITEM_LEN);
    if (L.item[L.n][0]) L.n++;
    p = *e ? e + 1 : e;
  }
  if (L.n < 2 || !L.name[0]) return false;
  for (int i = 0; i < L.n; i++) L.ptr[i] = L.item[i];
  g_nLists++;
  return true;
}
static void addBuiltinLists() {
  for (int s = 0; s < BUILTIN_SETS && g_nLists < MAX_LISTS; s++) {
    char lines[MAX_ITEMS * (ITEM_LEN + 1) + 1] = "";
    for (int i = 0; i < BUILTIN[s].n; i++) { strcat(lines, BUILTIN[s].items[i]); strcat(lines, "\n"); }
    addList(BUILTIN[s].name, lines);
  }
}
static void buildMenu() {
  g_nMenu = 0;
  for (int i = 0; i < g_nLists; i++) g_menu[g_nMenu++] = g_lists[i].name;
  g_menu[g_nMenu++] = "TAROT";
  g_menu[g_nMenu++] = "FORTUNE";
}

// ── State ────────────────────────────────────────────────────────────────────
enum Mode : uint8_t { M_DECIDE, M_TAROT, M_FORTUNE };
enum Phase : uint8_t { PH_IDLE, PH_SPIN, PH_SETTLE, PH_FLASH, PH_REVEAL, PH_LIFT, PH_FLIP, PH_HOLD, PH_TMOVE, PH_TRESULT,
                       PH_SHAKE, PH_RISE, PH_OUT, PH_UNROLL, PH_FRESULT, PH_MENU };
static const char *const PHASE_NAME[] = {"idle", "spin", "settle", "flash", "reveal", "lift", "flip", "hold", "tmove", "tresult",
                                         "shake", "rise", "out", "unroll", "fresult", "menu"};
#define VMAX_ITEMS 14.0f            // items a second at full speed

struct Game {
  Mode mode = M_DECIDE; int set = 0;
  Phase phase = PH_IDLE;
  double t = 0, ph0 = 0;
  bool holding = false; double hold0 = 0; int rep = 0;
  double off = 0, v = 0;
  bool planned = false; double pO0 = 0, pTo = 0, pT = 1, pU = 0;
  float warp = 1;
  int result = 0, lastCell = 0; double tickT = -1;
  double shakeEnd = -1;
  int card = 0; bool cardRev = false;
  int rise = 0, fortune = 2, fline = 0, stickNo = 1;
  double menuOff = 0; int menuTarget = 0;
  char stickLabel[8] = "No.1";
  char subText[16] = "";
} G;

static inline double el() { return G.t - G.ph0; }
static void setPhase(Phase p) { G.phase = p; G.ph0 = G.t; }
static int chargeLamps() { return G.rep >= 8 ? 3 : G.rep >= 3 ? 2 : 1; }
static const OList &curList() { return g_lists[G.set < g_nLists ? G.set : 0]; }

static int pitchOf() {
  if (G.mode == M_TAROT) return 38;
  if (G.mode == M_DECIDE) {
    const OList &L = curList();
    int m = 0;
    for (int i = 0; i < L.n; i++) { int w = textW(FONT_J30, L.ptr[i]); if (w > m) m = w; }
    return m + 34;
  }
  return 0;
}
static int menuIndexOfMode() {
  if (G.mode == M_DECIDE) return G.set;
  return g_nLists + (G.mode == M_TAROT ? 0 : 1);
}
static void startSpin() {
  G.rep = 0; G.warp = 1;
  if (G.mode == M_FORTUNE) { setPhase(PH_SHAKE); G.shakeEnd = -1; return; }
  G.v = VMAX_ITEMS * pitchOf();
  setPhase(PH_SPIN);
  G.planned = false;
}
// Plan the slow-down so the wheel lands exactly on a random item
static void release() {
  int lamps = chargeLamps();
  if (G.mode == M_FORTUNE) { G.shakeEnd = G.t + 0.7 + 0.45 * lamps; return; }
  if (G.phase != PH_SPIN || G.planned) return;
  int p = pitchOf(), n = G.mode == M_TAROT ? 22 : curList().n;
  double T = 1.7 + 0.85 * lamps, D = G.v * T / 3;
  int r = irand(n);
  G.result = r;
  double fin = G.off + D, cyc = (double)n * p;
  double target;
  if (G.mode == M_TAROT) target = ceil(fin / p) * p;   // the backs all look alike: land on the next card
  else {                                               // the nearest place where item r comes round
    target = floor((fin - r * p) / cyc + 0.5) * cyc + r * p;
    while (target - G.off < D * 0.6) target += cyc;
  }
  T = 3 * (target - G.off) / G.v;
  G.planned = true; G.pO0 = G.off; G.pTo = target; G.pT = T; G.pU = 0;
}

static void step(double dt) {
  G.t += dt;
  if (G.holding) {                             // the wheel's auto-repeat: 0.4 s, then 8 a second
    double h = G.t - G.hold0;
    int reps = h < 0.4 ? 0 : (int)floor((h - 0.4) * 8) + 1;
    if (reps > G.rep) G.rep = reps;
  }
  Phase ph = G.phase;
  if (ph == PH_SPIN) {
    int p = pitchOf();
    if (!G.planned) G.off += G.v * dt;
    else {
      G.pU += dt * G.warp / G.pT;
      if (G.pU > 1) G.pU = 1;
      double e = 1 - pow(1 - G.pU, 3);
      G.off = G.pO0 + (G.pTo - G.pO0) * e;
      G.v = 3 * (G.pTo - G.pO0) / G.pT * pow(1 - G.pU, 2);
      if (G.pU >= 1) { G.off = G.pTo; setPhase(PH_SETTLE); }
    }
    int cell = (int)floor((G.off + p / 2.0) / p);
    if (cell != G.lastCell) { G.lastCell = cell; G.tickT = G.t; sfxTick(G.mode == M_TAROT ? 0.8f : 1); }
  } else if (ph == PH_SETTLE && el() > 0.18) {
    if (G.mode == M_DECIDE) setPhase(PH_FLASH);
    else { setPhase(PH_LIFT); sfxWhoosh(); G.card = G.result; G.cardRev = frand() < 0.3f; }
  } else if (ph == PH_FLASH && el() > 0.1) { setPhase(PH_REVEAL); sfxChord(false); }
  else if (ph == PH_LIFT && el() > 0.25) setPhase(PH_FLIP);
  else if (ph == PH_FLIP && el() > 0.32) { setPhase(PH_HOLD); sfxChord(G.cardRev); }
  else if (ph == PH_HOLD && el() > 0.45) setPhase(PH_TMOVE);
  else if (ph == PH_TMOVE && el() > 0.4) setPhase(PH_TRESULT);
  else if (ph == PH_SHAKE) {
    if (frand() < dt * 14) sfxClack();
    if (G.shakeEnd > 0 && G.t > G.shakeEnd) {
      setPhase(PH_RISE); G.rise = irand(9); sfxWhoosh();
      int x = irand(100), acc = 0;
      G.fortune = 2;
      for (int i = 0; i < 5; i++) { acc += FORTUNE[i].pct; if (x < acc) { G.fortune = i; break; } }
      G.fline = irand(3);
      G.stickNo = 1 + irand(64);
      snprintf(G.stickLabel, sizeof G.stickLabel, "No.%d", G.stickNo);
    }
  } else if (ph == PH_RISE && el() > 0.35) setPhase(PH_OUT);
  else if (ph == PH_OUT && el() > 0.35) setPhase(PH_UNROLL);
  else if (ph == PH_UNROLL && el() > 0.4) { setPhase(PH_FRESULT); sfxChord(G.fortune >= 3); }
  if (ph == PH_MENU) {
    double d = G.menuTarget * 26.0 - G.menuOff, m = 26 * dt / 0.12;
    G.menuOff += (d > 0 ? 1 : d < 0 ? -1 : 0) * (fabs(d) < m ? fabs(d) : m);
  }
}

static inline void lampsAll(Scene &S, uint8_t v) { S.lamps[0] = S.lamps[1] = S.lamps[2] = v; }
static void speedLamps(Scene &S) {
  int p = pitchOf();
  double r = G.v / (VMAX_ITEMS * p);
  int n = G.holding ? chargeLamps() : (int)ceil(r * 3 - 0.05);
  for (int i = 0; i < 3; i++) S.lamps[i] = (2 - i) < n ? 1 : 0;
}

static Scene scene() {
  Phase ph = G.phase;
  double t = G.t, e = el();
  Scene S;
  S.left = L_ICON;
  S.icon = G.mode;
  S.label = G.mode == M_DECIDE ? curList().name : G.mode == M_TAROT ? "TAROT" : "FORTUNE";
  const OImg *skin = G.mode == M_DECIDE ? &IMG_skin_decide : G.mode == M_TAROT ? &IMG_skin_tarot : &IMG_skin_fortune;
  S.skin = skin;
  if (ph == PH_MENU) {
    int k = ((G.menuTarget % g_nMenu) + g_nMenu) % g_nMenu;
    S.icon = k < g_nLists ? 0 : k == g_nLists ? 1 : 2;
    S.label = "MODE";
    S.win = W_MENU; S.skin = &IMG_skin_menu; S.menu = g_menu; S.nMenu = g_nMenu; S.offset = (int)lround(G.menuOff);
    S.arrows = true;
    return S;
  }
  if (ph == PH_IDLE) {
    int k = (int)floor(t / 0.45) % 4;
    for (int i = 0; i < 3; i++) S.lamps[i] = i == k;
    if (G.mode == M_DECIDE) {
      S.win = W_TITLE; S.text = curList().name;
      snprintf(G.subText, sizeof G.subText, "%d CHOICES", curList().n);
      S.sub = G.subText;
    } else if (G.mode == M_TAROT) S.win = W_FAN;
    else S.win = W_STICKS;
    return S;
  }
  if (G.mode == M_DECIDE) {
    const OList &L = curList();
    int p = pitchOf();
    if (ph == PH_SPIN || ph == PH_SETTLE) {
      bool fast = G.v > VMAX_ITEMS * p * 0.55;
      S.win = W_WORDS; S.items = L.ptr; S.nItems = L.n; S.pitch = p; S.offset = (int)lround(G.off);
      S.ghost = fast ? (int)lround(G.v / 30 / 3) : 0;
      speedLamps(S);
      S.tick = (t - G.tickT) < 0.06;
    } else {
      S.win = W_ANSWER; S.skin = ph == PH_FLASH ? &IMG_skin_flash : &IMG_skin_decide;
      S.text = L.ptr[G.result]; S.flash = ph == PH_FLASH;
      int k = (int)floor(e / 0.09);
      if (e < 1.2) for (int i = 0; i < 3; i++) S.lamps[i] = i == k % 3;
      else lampsAll(S, 1);
      S.sparkle = (int)floor(e / 0.06);
      S.label = "PICKED";
    }
    return S;
  }
  if (G.mode == M_TAROT) {
    int off = (int)lround(G.off);
    if (ph == PH_SPIN || ph == PH_SETTLE) {
      S.win = W_CARDS; S.offset = off; speedLamps(S); S.tick = (t - G.tickT) < 0.06;
      return S;
    }
    S.win = W_CARDS; S.offset = off; lampsAll(S, 1);
    if (ph == PH_LIFT) { int l = (int)floor(e / 0.06); S.lift = l < 3 ? l : 3; }
    else if (ph == PH_FLIP) {
      static const float SX[8] = {1, .75f, .45f, .12f, .12f, .45f, .75f, 1};
      int f = (int)floor(e / 0.04); if (f > 7) f = 7;
      S.lift = 3; S.flip = true; S.flipFace = f < 4 ? -1 : G.card; S.flipSx = SX[f]; S.flipRev = G.cardRev;
    } else if (ph == PH_HOLD || (ph == PH_TMOVE && e < 0.2)) {
      S.lift = 3; S.flip = true; S.flipFace = G.card; S.flipSx = 1; S.flipRev = G.cardRev;
    } else {                                   // TMOVE (second half) and TRESULT
      const OTarot &c = TAROT[G.card];
      S.win = W_TAROT; S.text = c.name; S.line = G.cardRev ? c.rev : c.up; S.rev = G.cardRev;
      S.wipe = ph == PH_TMOVE ? (float)(e / 0.4 < 1 ? e / 0.4 : 1) : 1;
      S.left = L_CARD; S.card = G.card; S.cardRev = G.cardRev;
      lampsAll(S, G.cardRev ? 2 : 1);
    }
    return S;
  }
  // fortune
  if (ph == PH_SHAKE) {
    int f = (int)floor(t * 30);
    S.win = W_STICKS;
    for (int i = 0; i < 9; i++) S.jit[i] = ((f * 7 + i * 13) % 5) - 2;
    S.dx = f % 2 ? 2 : -2;
    if (G.holding) speedLamps(S);
    else for (int i = 0; i < 3; i++) S.lamps[i] = (f + i) % 2;
    return S;
  }
  if (ph == PH_RISE) {
    S.win = W_STICKS; S.riseI = G.rise; int dy = (int)lround(e / 0.35 * 14); S.riseDy = dy < 14 ? dy : 14;
    lampsAll(S, 1);
    return S;
  }
  if (ph == PH_OUT) {
    float u = (float)(e / 0.35 < 1 ? e / 0.35 : 1);
    S.win = W_STICKOUT; S.stickX = WIN_CX - 48 + G.rise * 12 + u * 130; S.stickRot = u;
    lampsAll(S, 1);
    return S;
  }
  const OFortune &F = FORTUNE[G.fortune];
  S.win = W_PAPER; S.text = F.label; S.line = F.lines[G.fline]; S.color = F.color;
  S.unroll = ph == PH_UNROLL ? (float)(e / 0.4 < 1 ? e / 0.4 : 1) : 1;
  S.left = L_STICK; S.label = G.stickLabel;
  if (F.lamps == -1) lampsAll(S, ((int)floor(t / 0.25)) % 2 ? 1 : 0);
  else if (F.lamps == -2) S.lamps[2] = 2;
  else for (int i = 0; i < 3; i++) S.lamps[i] = (2 - i) < F.lamps ? 1 : 0;
  if (G.fortune == 0) S.sparkle = (int)floor(e / 0.08);
  return S;
}

// ── Input (the three-way wheel) ──────────────────────────────────────────────
static bool busy() {
  Phase p = G.phase;
  return !(p == PH_IDLE || p == PH_REVEAL || p == PH_TRESULT || p == PH_FRESULT || p == PH_MENU);
}
static void chooseMode(Mode m, int set) {
  G.mode = m; if (m == M_DECIDE) G.set = set < g_nLists ? set : 0;
  G.off = 0; G.lastCell = 0; G.holding = false;
  setPhase(PH_IDLE);
}
// UP (-1) or DOWN (+1): the first event of a push. In the menu every repeat counts.
static void onDir(int d, bool repeat) {
  if (G.phase == PH_MENU) { G.menuTarget += d; sfxTick(1.2f); return; }
  if (repeat) return;
  if (!busy() || (G.phase == PH_SPIN && !G.planned)) {
    if (G.phase != PH_SPIN) startSpin();
    G.holding = true; G.hold0 = G.t;
  }
}
static void onDirUp() { if (G.holding) { G.holding = false; release(); } }
static void onPress() {
  if (G.phase == PH_MENU) {
    int k = ((G.menuTarget % g_nMenu) + g_nMenu) % g_nMenu;
    if (k < g_nLists) chooseMode(M_DECIDE, k);
    else chooseMode(k == g_nLists ? M_TAROT : M_FORTUNE, G.set);
    sfxChord(false);
    return;
  }
  if (G.phase == PH_SPIN) { if (G.planned) G.warp = 2; return; }
  if (busy()) return;
  startSpin(); G.rep = 0; release();
}
static void onLong() {
  if (busy()) return;
  if (G.phase == PH_MENU) { setPhase(PH_IDLE); return; }
  int i = menuIndexOfMode();
  G.menuTarget = i; G.menuOff = i * 26.0;
  setPhase(PH_MENU); sfxWhoosh();
}
