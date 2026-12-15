// Fishing - a one-minute fishing game on a long, thin lake
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
//        Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)
// Setup guide: see ../../01_Basics/README.md
// Library: Lonely Binary JogDeck
//
//   hold press   charge the cast; let go to throw
//   (wait)       watch the float. When it goes under, PRESS quickly
//   hold DOWN    reel in: the fish comes closer, the line gets tighter
//   let go       the line slowly eases off
//   hold UP      give line: it eases off fast, but the fish swims away
//   UP / DOWN    on the title: your fish book. Its last page is APPS: press
//                there to update this game or install another over Wi-Fi
//                (hold there to come back)
//
// The line breaks if it gets too tight, and the fish is gone if it gets too
// far away or the line stays slack too long. Watch the line, the rod and the
// edge of the screen: red means let go. Eight fish to find, one of them only
// at night. Your best catches are kept when the power is off.
//
// The pictures come from art/make_assets.py, which writes assets.h.

#define APP_VERSION "1.2.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include "gfx.h"
#include "sound.h"
#include "state.h"

#define FRAME_MS        30        // about 33 frames a second
#define BITE_WINDOW_MS  700       // time to press when the fish bites
#define SLEEP_AFTER_MS  120000    // on the title, with nobody playing

// ── The fish ────────────────────────────────────────────────────────────────
struct FishInfo {
  float minKg, maxKg;
  uint8_t chance[4];     // how often, at dawn, noon, dusk, night
  float strength;        // how hard it pulls, 0..1
  float surges;          // sudden runs per second
  bool jumper;           // leaps out of the water
};
static const FishInfo FISH[8] = {
  {0.05, 0.40, {30, 30, 26, 18}, 0.22, 0.06, false},   // SILVER DACE
  {0.20, 1.60, {24, 26, 20, 10}, 0.38, 0.10, true},    // REED PERCH
  {0.30, 1.80, {18, 22, 18, 8}, 0.42, 0.10, false},    // SUN BREAM
  {0.60, 3.50, {16, 6, 9, 4}, 0.55, 0.20, true},       // DAWN TROUT
  {1.50, 12.0, {4, 3, 12, 22}, 0.72, 0.09, false},     // MUD CATFISH
  {2.00, 11.0, {6, 6, 8, 5}, 0.78, 0.26, true},        // NEEDLE PIKE
  {1.50, 9.50, {3, 6, 4, 3}, 0.70, 0.16, true},        // MOON CARP
  {12.0, 30.0, {0, 0, 0, 3}, 0.92, 0.22, true},        // LANTERN KING
};
#define LEGEND 7

// ── Saved between games ─────────────────────────────────────────────────────
Preferences prefs;
float    bestKg[8];
uint16_t caught[8];
uint8_t  rounds = 0;               // the time of day moves on every two

void loadRecords() {
  prefs.begin("fishing", true);
  for (int i = 0; i < 8; i++) {
    char k[8];
    snprintf(k, sizeof(k), "kg%d", i);
    bestKg[i] = prefs.getFloat(k, 0);
    snprintf(k, sizeof(k), "n%d", i);
    caught[i] = prefs.getUShort(k, 0);
  }
  rounds = prefs.getUChar("rounds", 2);
  prefs.end();
}

void saveRecord(int i) {
  prefs.begin("fishing", false);
  char k[8];
  snprintf(k, sizeof(k), "kg%d", i);
  prefs.putFloat(k, bestKg[i]);
  snprintf(k, sizeof(k), "n%d", i);
  prefs.putUShort(k, caught[i]);
  prefs.putUChar("rounds", rounds);
  prefs.end();
}

void saveRounds() {
  prefs.begin("fishing", false);
  prefs.putUChar("rounds", rounds);
  prefs.end();
}

uint8_t todNow() { return (rounds / 2) % 4; }

// ── Input: the wheel, from JogDeck.held() ───────────────────────────────────
static bool dbgHeld(JogEvent e);   // the same wheel, typed on the serial port (debug.h)
struct Button {
  JogEvent where;
  bool down = false, pressed = false, released = false, raw = false;
  uint32_t since = 0;
  // Once a frame: is it held, did that just start, did it just end
  void read(uint32_t now) {
#ifndef AUTOPLAY
    raw = JogDeck.held(where) || dbgHeld(where);
#endif
    pressed = raw && !down;
    released = !raw && down;
    if (raw != down) since = now;
    down = raw;
  }
  uint32_t heldFor(uint32_t now) const { return down ? now - since : 0; }
};
Button btnUp{JOG_UP}, btnDown{JOG_DOWN}, btnPress{JOG_CENTER};
bool inputLocked = true;           // until every switch has been let go once

// ── Little moving things ────────────────────────────────────────────────────
struct Drop { float x, y, vx, vy; int16_t life; uint16_t color; };
Drop drops[48];

void splash(float x, float y, int n, float power, uint16_t color = 0) {
  for (int k = 0; k < 48 && n > 0; k++) {
    if (drops[k].life > 0) continue;
    Drop &d = drops[k];
    d.x = x + random(-4, 5) * 0.6f;
    d.y = y;
    float a = (random(-70, 71) / 100.0f) * 1.2f;
    float v = power * (0.5f + random(50) / 100.0f);
    d.vx = sinf(a) * v * 0.8f;
    d.vy = -cosf(a) * v;
    d.life = 500 + random(400);
    d.color = color ? color : (random(3) ? K_WHITE : pal[S_GLINT2]);
    n--;
  }
}

void updateDrops(float dt, int waterLine = SH) {
  for (auto &d : drops) {
    if (d.life <= 0) continue;
    d.vy += 140 * dt;
    d.x += d.vx * dt * 30;
    d.y += d.vy * dt;
    d.life -= (int)(dt * 1000);
    if (d.y > waterLine) d.life = 0;
    if (d.life > 0) {
      pset((int)d.x, (int)d.y, d.color);
      if (d.vy < -20) pset((int)d.x, (int)d.y + 1, d.color);
    }
  }
}

struct Ring { float x, y; int16_t age; uint8_t size; };
Ring rings[6];

void ripple(float x, float y, uint8_t size = 1) {
  for (auto &r : rings)
    if (r.age <= 0) {
      r.x = x;
      r.y = y;
      r.age = 1;
      r.size = size;
      return;
    }
}

void drawRings(float dt) {
  for (auto &r : rings) {
    if (r.age <= 0) continue;
    r.age += (int)(dt * 1000);
    int life = 900 + r.size * 400;
    if (r.age > life) {
      r.age = 0;
      continue;
    }
    float k = (float)r.age / life;
    float rx = 3 + k * (10 + r.size * 8), ry = rx * 0.22f + 0.5f;
    uint16_t c = k < 0.5f ? K_WHITE : pal[S_GLINT2];
    for (int a = 0; a < 48; a++) {
      if (k > 0.6f && (a & 1)) continue;
      float an = a * (6.2832f / 48);
      int x = (int)(r.x + cosf(an) * rx), y = (int)(r.y + sinf(an) * ry);
      if (y > HORIZON) pset(x, y, c);
    }
  }
}

// "+" sparkles round a caught fish
void sparkle(int x, int y, uint32_t t, int phase) {
  uint32_t k = (t / 70 + phase) % 14;
  if (k > 8) return;
  uint16_t c = k < 3 ? K_WHITE : C(0xFFDE7B);
  int r = k < 3 ? 2 : (k < 6 ? 1 : 0);
  pset(x, y, c);
  for (int i = 1; i <= r; i++) {
    pset(x - i, y, c);
    pset(x + i, y, c);
    pset(x, y - i, c);
    pset(x, y + i, c);
  }
}

// ── The rod, the reel, the line, the float ──────────────────────────────────
const float BUTT_X = 300, BUTT_Y = 80;     // off screen, bottom right
const int REEL_X = 256, REEL_Y = 62;       // next to the real wheel
float tipX = 200, tipY = 41;               // where the rod ends now
float tipGoalX = 200, tipGoalY = 41;
float bendX = 0, bendY = 0;                // how far the rod is pulled over
float reelAngle = 0;

void moveRod(float dt) {
  float k = 1 - expf(-dt * 12);
  tipX += (tipGoalX + bendX - tipX) * k;
  tipY += (tipGoalY + bendY - tipY) * k;
}

void drawRod() {
  // straight rod to the goal, curved by the bend
  float sx = tipGoalX, sy = tipGoalY;
  float cx = BUTT_X + (sx - BUTT_X) * 0.55f, cy = BUTT_Y + (sy - BUTT_Y) * 0.55f;
  const bool night = timeOfDay == 3;                      // moonlight on the rod
  const uint16_t body = night ? C(0x2C3C5E) : tint(C(0x182839));
  const uint16_t shine = night ? C(0x8BA4D5) : tint(C(0x39484A));
  const uint16_t cork = night ? C(0x3C3C52) : tint(C(0x292829));
  const uint16_t guide = tint(C(0xFF7918));
  const int N = 150;
  for (int i = 0; i <= N; i++) {
    float t = (float)i / N, u = 1 - t;
    float x = u * u * BUTT_X + 2 * u * t * cx + t * t * tipX;
    float y = u * u * BUTT_Y + 2 * u * t * cy + t * t * tipY;
    int w = (int)(4.6f - 3.8f * t);
    if (w < 1) w = 1;
    int xi = (int)x, yi = (int)(y - w / 2.0f);
    for (int j = 0; j < w; j++) {
      uint16_t c = body;
      if (t < 0.22f) c = (t > 0.13f && t < 0.19f) ? guide : cork;
      else if (j == 0 && w >= 3) c = shine;
      pset(xi, yi + j, c);
    }
    // the rings the line runs through
    if ((i == 82 || i == 103 || i == 122 || i == 139)) {
      pset(xi, yi + w, guide);
      pset(xi + 1, yi + w, guide);
    }
  }
}

void drawReel() {
  const uint16_t rim = tint(C(0x393C41)), face = tint(C(0xCDCED5)), hub = tint(C(0x7B858B));
  const uint16_t arm = tint(C(0x182029)), knob = tint(C(0xF6B231));
  for (int y = -9; y <= 9; y++)
    for (int x = -9; x <= 9; x++) {
      int d = x * x + y * y;
      if (d <= 64) pset(REEL_X + x, REEL_Y + y, face);
      else if (d <= 82) pset(REEL_X + x, REEL_Y + y, rim);
    }
  pset(REEL_X, REEL_Y - 10, rim);                         // the foot
  pset(REEL_X, REEL_Y + 10, rim);
  pset(REEL_X - 5, REEL_Y - 5, K_WHITE);                    // shine
  pset(REEL_X - 6, REEL_Y - 4, K_WHITE);
  fillCircle(REEL_X, REEL_Y, 2, hub);
  int hx = REEL_X + (int)roundf(cosf(reelAngle) * 6), hy = REEL_Y + (int)roundf(sinf(reelAngle) * 6);
  line(REEL_X, REEL_Y, hx, hy, arm);
  fillRect(hx - 1, hy - 1, 3, 3, knob);
}

uint16_t lineColor(float tension) {
  if (tension < 0.45f) return timeOfDay == 3 ? C(0xC5D5F6) : K_WHITE;
  if (tension < 0.72f) return C(0xFFAE29);
  if (tension < 0.88f) return C(0xFF7918);
  return K_RED;
}

void drawFloat(int x, int y, int sink) {
  // red top, white band, dark stem; `sink` rows are under the water
  static const uint32_t rows[6] = {0xFF3831, 0xFF3831, 0xFF7B6A, 0xFFFFFF, 0x182839, 0x182839};
  for (int j = sink; j < 6; j++) {
    int yy = y - 6 + j + sink;
    uint16_t c = tint(C(rows[j - sink]));
    if (yy > y) break;
    pset(x, yy, c);
    if (j > 0 && j < 5) pset(x + 1, yy, c);
    if (j == 1) pset(x - 1, yy, c);
  }
  // its reflection and ring on the water
  if (!sink) {
    pblend(x, y + 1, C(0xFF3831), 12);
    pblend(x, y + 2, C(0xFF3831), 8);
  }
  pset(x - 2, y + 1, pal[S_GLINT]);
  pset(x + 3, y + 1, pal[S_GLINT]);
}

// Where something at distance d (0 = at your feet, 1 = far out) is on screen
float waterX(float d) { return 196 - d * 172; }
float waterY(float d) { return 58 - min(d, 1.0f) * 24; }

// ── The game ────────────────────────────────────────────────────────────────
State state = TITLE;
uint32_t stateAt = 0;
uint32_t now = 0;
uint32_t frameStartUs = 0;

void go(State s) {
  state = s;
  stateAt = now;
}
uint32_t inState() { return now - stateAt; }

// this cast
float castPower = 0, castD = 0;
float floatX = 0, floatY = 0;
uint32_t nextNibbleAt = 0, biteAt = 0;
int nibbles = 0;
const char *note = nullptr;        // a short message on the wait screen
uint32_t noteUntil = 0;

// this fish
int fishKind = 0;
float fishKg = 0;
bool bigOne = false;
float D = 0, tension = 0, stamina = 1;
float fishWob = 0;
bool surging = false;
uint32_t surgeUntil = 0, slackSince = 0, tightSince = 0;
uint32_t jumpAt = 0;               // a leap is under way since then (0 = none)
float jumpX = 0;
bool fishFacingLeft = false;
float lastD = 0;
bool lostSnap = false;
const char *lostWhy = "";
bool newRecord = false;
int bookPage = 0;
#define BOOK_APPS  8                // the page after the eight fish: the Apps screen
#define BOOK_PAGES 9

int pickFish(float distance) {
  uint8_t tod = todNow();
  float w[8], sum = 0;
  for (int i = 0; i < 8; i++) {
    w[i] = FISH[i].chance[tod];
    if (i >= 4) w[i] *= 0.5f + distance * 1.2f;     // big fish live further out
    else w[i] *= 1.3f - distance * 0.5f;
    sum += w[i];
  }
  float r = random(10000) / 10000.0f * sum;
  for (int i = 0; i < 8; i++) {
    r -= w[i];
    if (r <= 0) return i;
  }
  return 0;
}

void newFish() {
  fishKind = pickFish(castD);
  const FishInfo &f = FISH[fishKind];
  float r = random(10000) / 10000.0f;
  float k = powf(r, 2.2f - castD);                   // far casts, heavier fish
  fishKg = f.minKg + (f.maxKg - f.minKg) * k;
  fishKg = roundf(fishKg * (fishKg < 1 ? 100 : 10)) / (fishKg < 1 ? 100 : 10);
  bigOne = fishKind >= 4 || k > 0.7f;
}

float weightFrac() {
  const FishInfo &f = FISH[fishKind];
  return (fishKg - f.minKg) / (f.maxKg - f.minKg);
}

void startRound() {
  buildScenery(todNow(), 0);
  tipGoalX = 200;
  tipGoalY = 41;
  bendX = bendY = 0;
  go(READY);
}

// ── Drawing each state ──────────────────────────────────────────────────────
void drawPressBox(bool blink) {
  if (blink && (now / 160) % 2) return;
  int x = 246, y = 3, w = 35, h = 17;
  fillRect(x - 1, y - 1, w + 2, h + 2, K_NAVY);
  fillRect(x, y, w, h, K_YELLOW);
  TextStyle s = THIN;
  s.color = K_NAVY;
  text("PRESS", x + 2, y + 2, s);
}

// ── Control hints, next to the wheel ────────────────────────────────────────
// Three rows at the right edge, in the same order as the wheel itself:
// UP at the top, pressing in the middle, DOWN below. Each has a little icon
// and a word for what that move does on this screen.
const int HINT_X = 276;                         // icon centre
const int HINT_Y[3] = {2, 20, 38};              // row tops; 14 px tall

void hintIcon(Hint h, int cx, int top, uint16_t c) {
  int cy = top + 7;
  if (h == H_PRESS) {
    fillCircle(cx, cy, 5, K_NAVY);
    fillCircle(cx, cy, 4, c);
    fillCircle(cx, cy, 1, K_NAVY);
    return;
  }
  for (int pass = 0; pass < 2; pass++) {        // outline, then colour
    int grow = pass ? 0 : 1;
    for (int i = 0; i < 5; i++) {
      int row = h == H_UP ? cy - 3 + i : cy + 3 - i;
      fillRect(cx - i - grow, row - grow, 2 * i + 1 + 2 * grow, 1 + 2 * grow, pass ? c : K_NAVY);
    }
  }
}

void hint(Hint h, const char *label, uint16_t c = K_YELLOW, int top = -1) {
  if (top < 0) top = HINT_Y[h];
  hintIcon(h, HINT_X, top, c);
  if (label && *label) {
    TextStyle s = SMALL;
    s.color = c;
    text(label, HINT_X - 9 - textWidth(label, 1, 2), top, s);
  }
}

bool blinkOn(uint32_t period = 320) { return (now / period) % 2 == 0; }

void drawScene(float dt, bool showLine, int lineToX, int lineToY, float lineSag) {
  moveRod(dt);
  if (showLine) curve(tipX, tipY, lineToX, lineToY, lineSag, lineColor(tension), tension > 0.88f);
  drawRod();
  drawReel();
}

void drawTitle(float dt) {
  drawScenery(now);
  drawRings(dt);
  floatX = 120;
  drawScene(dt, false, 0, 0, 0);
  text("GONE FISHING", 6, 5, HEADLINE);
  TextStyle s = NAME;
  if ((now / 600) % 3 != 2) text("PRESS TO CAST", 8, 41, s);
  TextStyle t = SMALL;
  t.color = K_YELLOW;
  text(TIME_NAMES[timeOfDay], 8, 59, t);
  hint(H_UP, "BOOK", pal[S_GLINT]);
  hint(H_PRESS, "CAST");
}

void drawReady(float dt) {
  drawScenery(now);
  drawRings(dt);
  drawScene(dt, false, 0, 0, 0);
  TextStyle s = NAME;
  text("HOLD TO CAST", 8, 5, s);
  TextStyle t = SMALL;
  t.color = pal[S_GLINT];
  text(TIME_NAMES[timeOfDay], 8, 24, t);
  hint(H_UP, "BOOK", pal[S_GLINT]);
  hint(H_PRESS, "HOLD");
}

// the power bar, next to the wheel
void drawPower(float p) {
  int x = 270, y = 4, w = 9, h = 44;
  fillRect(x - 1, y - 1, w + 2, h + 2, K_NAVY);
  fillRect(x, y, w, h, C(0x0C1C2C));
  int fill = (int)(p * (h - 2));
  for (int j = 0; j < fill; j++) {
    float k = (float)j / (h - 2);
    uint16_t c = k < 0.5f ? C(0x5AD552) : (k < 0.8f ? K_YELLOW : K_RED);
    fillRect(x + 1, y + h - 2 - j, w - 2, 1, c);
  }
  for (int j = 8; j < h; j += 9) fillRect(x + 1, y + j, 2, 1, K_NAVY);
}

void drawCharge(float dt) {
  drawScenery(now);
  drawRings(dt);
  tipGoalX = 214 + castPower * 22;
  tipGoalY = 34 - castPower * 18;
  drawScene(dt, false, 0, 0, 0);
  drawPower(castPower);
  TextStyle s = NAME;
  text(castPower > 0.85f ? "FAR!" : "LET GO TO CAST", 8, 5, s);
  TextStyle t = SMALL;
  t.color = K_YELLOW;
  text("LET GO", 262 - textWidth("LET GO", 1, 2), HINT_Y[H_PRESS], t);
}

void drawCasting(float dt) {
  drawScenery(now);
  float k = min(1.0f, inState() / 650.0f);
  float x = tipX + (floatX - tipX) * k;
  float y = tipY + (floatY - tipY) * k - sinf(k * 3.1416f) * (14 + castD * 14);
  tension = 0;
  drawRings(dt);
  drawScene(dt, true, (int)x, (int)y, 3);
  drawFloat((int)x, (int)y, 0);
}

void drawWait(float dt) {
  drawScenery(now);
  drawRings(dt);
  int bob = ((now / 700) % 4 == 0) ? 1 : 0;
  int sink = 0;
  if (nibbles > 0 && now - nextNibbleAt < 160) sink = 2;  // just nibbled
  tension = 0.1f;
  drawScene(dt, true, (int)floatX, (int)floatY - 3 + bob + sink, 5);
  drawFloat((int)floatX, (int)floatY + bob, sink);
  updateDrops(dt);
  hint(H_DOWN, "REEL IN", pal[S_GLINT]);
  if (inState() < 4000) hint(H_PRESS, "ON A BITE", pal[S_GLINT]);
  if (note && now < noteUntil) {
    TextStyle s = NAME;
    s.color = K_YELLOW;
    text(note, 8, 5, s);
  }
}

void drawBite(float dt) {
  drawScenery(now);
  // the dark shape of the fish under the float
  const Sprite &sh = FISH_SWIM[fishKind][bigOne ? 3 : 2][0];
  int sx = (int)floatX - sh.w / 2 - 6, sy = (int)floatY - sh.h / 2 + 3;
  spriteShape(sh, sx, sy, C(0x10304A), bigOne ? 16 : 12);
  drawRings(dt);
  tension = 0.5f;
  bendX = -6;
  bendY = 10;
  drawScene(dt, true, (int)floatX, (int)floatY + 2, 0);
  updateDrops(dt);
  if (inState() < 260 && random(2)) splash(floatX + random(-6, 7), floatY, 3, bigOne ? 70 : 50);
  text(bigOne ? "BIG ONE!" : "HIT!", bigOne ? 66 : 92, 4, HEADLINE);
  if (bigOne) {
    // the "!" is red in the design
    int x = 66 + textWidth("BIG ONE", 3, 3) + 3;
    glyphFill('!', x, 4, 3, 4, K_RED, 0);
  } else {
    glyphFill('!', 92 + textWidth("HIT", 3, 3) + 3, 4, 3, 4, K_RED, 0);
  }
  drawPressBox(false);
  if (blinkOn(120)) hintIcon(H_PRESS, HINT_X, HINT_Y[H_PRESS], K_YELLOW);
}

int fishSize() {
  if (D > 0.66f) return 0;
  if (D > 0.40f) return 1;
  if (D > 0.17f) return 2;
  return 3;
}

void drawFight(float dt) {
  drawScenery(now);
  float fx = waterX(D) + sinf(fishWob) * 5, fy = waterY(D);
  int mouthX, mouthY;
  bool leaping = jumpAt && now - jumpAt < 900;
  if (leaping) {
    // out of the water, as in the design's frame 2
    float k = (now - jumpAt) / 900.0f;
    const Sprite &s = FISH_JUMP[fishKind];
    int x = (int)jumpX - s.w / 2, y = (int)(fy - sinf(k * 3.1416f) * 20) - s.h + 6;
    if (y < 1) y = 1;
    bool flip = fishFacingLeft;
    // splash where it left the water
    int wy = (int)fy;
    for (int i = -14; i <= 14; i += 2)
      if (random(3)) pset((int)jumpX + i, wy - random(0, 2 + (14 - abs(i)) / 3), K_WHITE);
    sprite(s, x, y, (flip ? SPR_FLIP : 0) | SPR_TINT);
    mouthX = flip ? x + 2 : x + s.w - 3;
    mouthY = y + 3;
    if (k > 0.92f) splash(jumpX, fy, 10, 60);
  } else {
    int sz = fishSize();
    const Sprite &s = FISH_SWIM[fishKind][sz][(now / (surging ? 70 : 140)) % 4];
    int x = (int)fx - s.w / 2, y = (int)fy - s.h / 2 + 2;
    uint8_t a = 12 + sz * 4 + (timeOfDay == 3 ? 6 : 0);
    sprite(s, x, y, (fishFacingLeft ? SPR_FLIP : 0) | SPR_TINT, a, SH, pal[S_WAT2], 6);
    mouthX = fishFacingLeft ? x + 1 : x + s.w - 2;
    mouthY = y + s.h * 2 / 5;
    // the wake: small marks on the surface
    if ((now / 120) % 2) {
      pset(mouthX + (fishFacingLeft ? -2 : 2), y, K_WHITE);
      pset(x + s.w / 2, y + 1, pal[S_GLINT]);
    }
    if (surging && random(3) == 0) splash(fx, fy - 2, 2, 50);
  }
  drawRings(dt);
  // the rod bends toward the fish as the line tightens
  float dx = mouthX - tipGoalX, dy = mouthY - tipGoalY;
  float len = sqrtf(dx * dx + dy * dy) + 1;
  bendX = dx / len * 16 * tension;
  bendY = dy / len * 16 * tension + 6 * tension;
  drawScene(dt, true, mouthX, mouthY, (1 - tension) * 9);
  updateDrops(dt);
  int level = tension < 0.70f ? 0 : (tension < 0.80f ? 1 : (tension < 0.88f ? 2 : (tension < 0.95f ? 3 : 4)));
  redEdge(level, now);
  // What to do: shown at the start of every fight, then whenever it matters
  bool start = inState() < 5000;
  if (tension > 0.85f || (surging && tension > 0.6f)) {
    if (blinkOn(160)) hint(H_UP, "GIVE", K_RED);
  } else if (start) {
    hint(H_UP, "GIVE", pal[S_GLINT]);
  }
  if (slackSince && now - slackSince > 600) {
    if (blinkOn(200)) hint(H_DOWN, "REEL", K_YELLOW);
  } else if (start || (!btnDown.down && tension < 0.5f && inState() < 15000)) {
    hint(H_DOWN, "REEL", start ? K_YELLOW : pal[S_GLINT]);
  }
}

void drawLanding(float dt) {
  drawScenery(now);
  tipGoalX = 156;
  tipGoalY = 22;
  bendX = 0;
  bendY = 4;
  float k = min(1.0f, inState() / 500.0f);
  const Sprite &s = FISH_HANG[fishKind];
  float swing = sinf(inState() / 210.0f) * 4 * (1 - min(1.0f, inState() / 2200.0f));
  int x = (int)(tipX + swing) - s.w / 2;
  int y = (int)(tipY + 6 + (1 - k) * 34);
  tension = 0.3f;
  drawRings(dt);
  drawScene(dt, true, x + s.w / 2, y + 1, 0);
  sprite(s, x, y, SPR_TINT);
  if (random(4) == 0) splash(x + random(s.w), y + s.h - 2, 1, 6);
  updateDrops(dt);
  sparkle(x - 10, y + 8, now, 0);
  sparkle(x + s.w + 9, y + 2, now, 5);
  sparkle(x + s.w + 4, y + s.h - 6, now, 9);
  sparkle(x - 6, y + s.h - 2, now, 3);
}

// rays behind the fish on the catch card: an angle for each pixel, once
uint8_t rayAngle[150 * SH];
void makeRays() {
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < 150; x++)
      rayAngle[y * 150 + x] = (uint8_t)((atan2f(y - 38, (x - 70) * 0.6f) + 3.1416f) * 128 / 3.1416f);
}

void drawRays(uint16_t rayColor) {
  uint8_t turn = now / 45;
  for (int y = 0; y < SH; y++)
    for (int x = 0; x < 150; x++) {
      uint8_t a = rayAngle[y * 150 + x] + turn;
      if ((a & 31) < 12 && ((x + y) & 1)) pblend(x, y, rayColor, 9);
    }
}

void drawRaysAndFish(const Sprite &s, bool silhouetteOnly, uint16_t rayColor) {
  drawRays(rayColor);
  int x = 70 - s.w / 2, y = 38 - s.h / 2;
  if (silhouetteOnly) sprite(FISH_SIL[bookPage], x, y);
  else sprite(s, x, y);
}

char kgText[16];
void formatKg(float kg) {
  if (kg < 1) snprintf(kgText, sizeof(kgText), "%.2f", kg);
  else snprintf(kgText, sizeof(kgText), "%.1f", kg);
}

void drawCard(float dt) {
  (void)dt;
  drawScenery(now, false);
  bool legend = fishKind == LEGEND;
  drawRaysAndFish(FISH_CARD[fishKind], false, legend ? C(0x6AF6FF) : C(0xB4E2FF));
  int t = inState();
  sparkle(14, 10, now, 0);
  sparkle(118, 8, now, 6);
  sparkle(128, 60, now, 3);
  sparkle(20, 66, now, 10);
  int tx = 148;
  text(FISH_NAMES[fishKind], tx, 6, NAME);
  // the weight counts up
  float shown = t < 700 ? fishKg * t / 700.0f : fishKg;
  formatKg(shown);
  int w = text(kgText, tx, 26, NUMBER);
  text("KG", tx + w + 5, 40, LABEL);
  if (t > 750) {
    if (newRecord) {
      int bw = 76;
      fillRect(tx, 58, bw, 16, K_RED);
      text(legend && caught[fishKind] == 1 ? "LEGENDARY!" : "NEW RECORD", tx + 4, 59, THIN);
    } else {
      TextStyle s = SMALL;
      s.color = pal[S_GLINT];
      formatKg(bestKg[fishKind]);
      char b[24];
      snprintf(b, sizeof(b), "BEST %s KG", kgText);
      text(b, tx, 59, s);
    }
  }
  if (t > 900) hint(H_PRESS, "NEXT", K_YELLOW, 58);
}

void drawLost(float dt) {
  drawScenery(now);
  drawRings(dt);
  float k = min(1.0f, inState() / 900.0f);
  // the fish swims off, fast
  if (inState() < 900) {
    const Sprite &s = FISH_SWIM[fishKind][min(3, fishSize())][(now / 60) % 4];
    float fx = waterX(D) - k * 80, fy = waterY(D) - k * 6;
    sprite(s, (int)fx - s.w / 2, (int)fy - s.h / 2, SPR_FLIP | SPR_TINT, (uint8_t)(18 * (1 - k)) + 2);
  }
  tension = 0;
  bendX = bendY = 0;
  tipGoalX = 200;
  tipGoalY = 41;
  if (lostSnap) {
    // the broken end of the line, falling
    moveRod(dt);
    float droop = min(1.0f, inState() / 400.0f);
    curve(tipX, tipY, tipX - 22 + droop * 8, tipY + 4 + droop * 22, 4 + droop * 4, K_WHITE);
    drawRod();
    drawReel();
  } else {
    drawScene(dt, true, (int)(tipX - 14), (int)waterY(0.25f), 2);
  }
  updateDrops(dt);
  TextStyle h = HEADLINE;
  if (lostSnap) h.color = K_RED;
  text(lostSnap ? "SNAP!" : "GOT AWAY", 8, 5, h);
  TextStyle s = SMALL;
  s.color = K_WHITE;
  text(lostWhy, 10, 44, s);
  if (inState() > 1200) drawPressBox(true);
}

// The book's last page: the way to the Apps screen
void drawBookApps() {
  drawScenery(now, false);
  drawRays(C(0xB4E2FF));
  int tx = 132;
  text("APPS", tx, 6, NAME);
  TextStyle s = SMALL;
  s.color = K_YELLOW;
  text("UPDATE THIS", tx, 28, s);
  s.color = K_WHITE;
  text("OR GET ANOTHER", tx, 46, s);
  s.color = pal[S_GLINT];
  text("WI-FI", 264 - textWidth("WI-FI", 1, 2), 60, s);
  hint(H_UP, "");
  hint(H_PRESS, "OPEN");
  hint(H_DOWN, "");
}

void drawBook() {
  if (bookPage == BOOK_APPS) { drawBookApps(); return; }
  drawScenery(now, false);
  bool have = caught[bookPage] > 0;
  drawRaysAndFish(FISH_CARD[bookPage], !have, C(0xB4E2FF));
  int tx = 132;
  text(have ? FISH_NAMES[bookPage] : "???", tx, 6, NAME);
  TextStyle s = SMALL;
  if (have) {
    formatKg(bestKg[bookPage]);
    char b[24];
    snprintf(b, sizeof(b), "BEST %s KG", kgText);
    s.color = K_YELLOW;
    text(b, tx, 28, s);
    snprintf(b, sizeof(b), "CAUGHT %u", caught[bookPage]);
    s.color = K_WHITE;
    text(b, tx, 46, s);
  } else {
    s.color = pal[S_GLINT2];
    text(bookPage == LEGEND ? "ONLY AT NIGHT" : "NOT YET CAUGHT", tx, 28, s);
  }
  // the page, and what the wheel does here
  char p[8];
  snprintf(p, sizeof(p), "%d/8", bookPage + 1);
  s.color = pal[S_GLINT];
  text(p, 264 - textWidth(p, 1, 2), 60, s);
  hint(H_UP, "");
  hint(H_PRESS, "BACK");
  hint(H_DOWN, "");
}

// ── Game rules ──────────────────────────────────────────────────────────────
void startFight() {
  D = castD;
  lastD = D;
  tension = 0.35f;
  stamina = 1;
  surging = false;
  surgeUntil = 0;
  slackSince = 0;
  tightSince = 0;
  jumpAt = 0;
  fishFacingLeft = true;
  tipGoalX = 190;
  tipGoalY = 33;
  sfxHook();
  go(FIGHT);
}

void lose(bool snap, const char *why) {
  lostSnap = snap;
  lostWhy = why;
  if (snap) sfxSnap();
  else sfxEscape();
  splash(waterX(D), waterY(D), 12, 60);
  ripple(waterX(D), waterY(D), 2);
  rounds++;
  saveRounds();
  go(LOST);
}

void land() {
  caught[fishKind]++;
  newRecord = fishKg > bestKg[fishKind];
  if (newRecord) bestKg[fishKind] = fishKg;
  rounds++;
  saveRecord(fishKind);
  sfxLanded();
  if (newRecord) sfxRecord();
  splash(waterX(0), waterY(0), 16, 80);
  go(LANDING);
}

void fightStep(float dt) {
  const FishInfo &f = FISH[fishKind];
  float wf = weightFrac();
  // surges: sudden runs
  if (surging && now > surgeUntil) surging = false;
  if (!surging && stamina > 0.25f && random(100000) < f.surges * dt * 100000) {
    surging = true;
    surgeUntil = now + 700 + random(800);
    fishFacingLeft = true;
    sfxSurge();
    splash(waterX(D), waterY(D), 8, 55);
    ripple(waterX(D), waterY(D), 1);
    if (f.jumper && random(100) < 55 && !(jumpAt && now - jumpAt < 900) && D > 0.12f) {
      jumpAt = now;
      jumpX = waterX(D);
    }
  }
  float pull = f.strength * (0.35f + 0.65f * stamina) * (0.85f + 0.3f * wf);
  if (surging) pull *= 1.9f;

  bool reeling = btnDown.down, giving = btnUp.down && !reeling;   // DOWN reels in, UP gives line
  if (reeling) {
    D -= 0.26f * (1 - 0.5f * min(1.0f, pull)) * dt;
    tension += (0.15f + 0.55f * pull) * dt;
    reelAngle += dt * 14;
    sfxReel(now, 60);
  } else if (giving) {
    tension -= 0.85f * dt;
    D += (0.05f + 0.10f * pull) * dt;
    reelAngle -= dt * 22;
    sfxDrag(now);
  } else {
    tension += (0.4f * pull - 0.38f) * dt;
    D += 0.02f * pull * dt;
  }
  if (surging) {
    tension += 0.85f * f.strength * dt;
    D += 0.08f * dt;
  }
  stamina -= 0.045f * (tension + 0.2f) * dt * (reeling ? 1.4f : 1);
  if (tension < 0.2f) stamina += 0.02f * dt;
  stamina = constrain(stamina, 0.1f, 1.0f);
  tension = constrain(tension, 0.0f, 1.05f);
  fishWob += dt * (surging ? 9 : 3);
  if (D < lastD - 0.002f) fishFacingLeft = false;
  else if (D > lastD + 0.002f) fishFacingLeft = true;
  lastD = D;

  if (tension > 0.85f) sfxWarn(now);

  // the end
  if (tension >= 1.0f) {
    if (!tightSince) tightSince = now;
    if (now - tightSince > 120) return lose(true, "THE LINE BROKE");
  } else {
    tightSince = 0;
  }
  if (tension < 0.03f) {
    if (!slackSince) slackSince = now;
    if (now - slackSince > 3000) return lose(false, "THE LINE WENT SLACK");
  } else {
    slackSince = 0;
  }
  if (D >= 1.30f) return lose(false, "IT SWAM TOO FAR");   // off the left edge
  if (D <= 0.0f) {
    D = 0;
    land();
  }
}

#ifdef AUTOPLAY
#include "autoplay.h"
#endif
#include "debug.h"

// The Apps screen draws on the display itself and waits for the wheel. When it
// comes back: the title, with the wheel, sound and moving things reset.
void openApps() {
  JogDeckApps.open();                  // installing restarts JogDeck instead
  sfxStop();
  sfxBusyUntil = 0;
  for (auto &d : drops) d.life = 0;
  for (auto &r : rings) r.age = 0;
  btnUp = Button{JOG_UP};
  btnDown = Button{JOG_DOWN};
  btnPress = Button{JOG_CENTER};
  inputLocked = true;                  // nothing counts until the wheel is let go
  now = millis();
  bookPage = 0;
  buildScenery(todNow(), 0);
  go(TITLE);
  JogDeck.stayAwake();
}

// ── Main ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);            // faster than the default 8 MHz
  JogDeck.begin();
  JogDeckApps.begin("Fishing", APP_VERSION);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("Fishing needs the screen buffer (PSRAM).");
    while (true) delay(1000);
  }
  JogDeck.speaker.volume(35);
  loadRecords();
  makeGlints();
  makeRays();
  buildScenery(todNow(), 0);
  now = millis();
  go(TITLE);
}

void loop() {
  static uint32_t last = millis();
  now = millis();
  uint32_t elapsed = now - last;
  if (elapsed < FRAME_MS) {
    delay(FRAME_MS - elapsed);
    now = millis();
    elapsed = now - last;
  }
  float dt = min(0.1f, elapsed / 1000.0f);
  last = now;
  frameStartUs = micros();

#ifdef AUTOPLAY
  autoplay();
#endif
  btnUp.read(now);
  btnDown.read(now);
  btnPress.read(now);
  if (inputLocked) {
    if (btnUp.raw || btnDown.raw || btnPress.raw) {
      btnUp.pressed = btnDown.pressed = btnPress.pressed = false;
      btnPress.released = false;
    } else {
      inputLocked = false;
    }
  }

  switch (state) {
    case TITLE:
    case READY:
      buildScenery(todNow(), 0);
      if (btnPress.pressed) {
        castPower = 0;
        go(CHARGE);
      } else if (btnUp.pressed || btnDown.pressed) {
        bookPage = 0;
        sfxMenu();
        go(BOOK);
      } else if (JogDeck.idle() > SLEEP_AFTER_MS) {
        JogDeck.sleep();
      }
      if (state == TITLE) drawTitle(dt);
      else if (state == READY) drawReady(dt);
      else drawCharge(dt);
      break;

    case CHARGE: {
      // the power swings up and down while you hold
      float ph = fmodf(inState() / 1300.0f, 2.0f);
      castPower = ph < 1 ? ph : 2 - ph;
      castPower = 0.08f + castPower * 0.92f;
      if (btnPress.released || !btnPress.down) {
        castD = 0.22f + castPower * 0.78f;
        floatX = waterX(castD);
        floatY = waterY(castD);
        tipGoalX = 200;
        tipGoalY = 41;
        sfxCast();
        go(CASTING);
      }
      drawCharge(dt);
      break;
    }

    case CASTING:
      if (inState() >= 650) {
        sfxPlop();
        ripple(floatX, floatY, 1);
        splash(floatX, floatY, 6, 40);
        nibbles = 0;
        biteAt = now + 2500 + random(7000) + (uint32_t)(castD * 2000);
        nextNibbleAt = now + 1200 + random(2500);
        note = nullptr;
        go(WAIT);
      }
      drawCasting(dt);
      break;

    case WAIT:
      if (btnDown.pressed) {                     // reel in, cast again
        sfxMenu();
        startRound();
        break;
      }
      if (now >= nextNibbleAt && now < biteAt - 600) {
        nibbles++;
        sfxNibble();
        ripple(floatX, floatY, 0);
        nextNibbleAt = now + 1200 + random(3000);
      }
      if (btnPress.pressed) {
        // too soon: the fish was only nibbling
        sfxTooSoon();
        note = "TOO SOON";
        noteUntil = now + 1400;
        biteAt = now + 3000 + random(5000);
        nextNibbleAt = now + 1500 + random(2000);
      }
      if (now >= biteAt) {
        newFish();
        buildScenery(todNow(), 1);
        sfxBite(bigOne);
        ripple(floatX, floatY, 2);
        splash(floatX, floatY, 14, bigOne ? 80 : 60);
        go(BITE);
      }
      drawWait(dt);
      break;

    case BITE:
      if (btnPress.pressed) {
        buildScenery(todNow(), 0);
        startFight();
        drawFight(dt);
        break;
      }
      if (inState() > BITE_WINDOW_MS) {
        buildScenery(todNow(), 0);
        bendX = bendY = 0;
        sfxTooSoon();
        note = "TOO LATE";
        noteUntil = now + 1400;
        biteAt = now + 4000 + random(6000);
        nextNibbleAt = now + 1500 + random(2000);
        go(WAIT);
        drawWait(dt);
        break;
      }
      drawBite(dt);
      break;

    case FIGHT:
      fightStep(dt);
      if (state == FIGHT) drawFight(dt);
      else if (state == LANDING) drawLanding(dt);
      else drawLost(dt);
      break;

    case LANDING:
      if (inState() > 2300 || (inState() > 600 && btnPress.pressed)) {
        buildScenery(todNow() == timeOfDay ? timeOfDay : timeOfDay, 2);
        go(CARD);
        drawCard(dt);
        break;
      }
      drawLanding(dt);
      break;

    case CARD:
      if (inState() > 900 && btnPress.pressed) {
        sfxMenu();
        startRound();
        drawReady(dt);
        break;
      }
      drawCard(dt);
      break;

    case LOST:
      if (inState() > 1200 && btnPress.pressed) {
        sfxMenu();
        startRound();
        drawReady(dt);
        break;
      }
      drawLost(dt);
      break;

    case BOOK:
      buildScenery(todNow(), 2);
      if (btnUp.pressed) {
        bookPage = (bookPage + BOOK_PAGES - 1) % BOOK_PAGES;
        sfxMenu();
      }
      if (btnDown.pressed) {
        bookPage = (bookPage + 1) % BOOK_PAGES;
        sfxMenu();
      }
      if (btnPress.pressed && bookPage == BOOK_APPS) {
        sfxMenu();
        openApps();
        drawTitle(dt);
        break;
      }
      if (btnPress.pressed) {
        sfxMenu();
        buildScenery(todNow(), 0);
        go(TITLE);
        drawTitle(dt);
        break;
      }
      drawBook();
      break;
  }
  dbgPoll();
  uint32_t t0 = micros();
  JogDeck.display.flush();
  // every 5 seconds: how long drawing and sending a frame take
  static uint32_t frames = 0, sendUs = 0, workUs = 0, reportAt = 0;
  frames++;
  sendUs += micros() - t0;
  workUs += t0 - frameStartUs;
  if (now - reportAt > 5000) {
    Serial.printf("state %d  %lu fps  draw %lu us  send %lu us\n", state, (unsigned long)(frames * 1000 / (now - reportAt)),
                  (unsigned long)(workUs / frames), (unsigned long)(sendUs / frames));
    frames = sendUs = workUs = 0;
    reportAt = now;
  }
}
