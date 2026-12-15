// Blocks - a falling-block puzzle: fill whole columns, the lever moves, turns and drops
//
// Pieces appear at the right, next to the lever, and fall left onto the cyan
// floor. Fill a whole column of 10 cells to clear it. Every 10 columns the
// level goes up, the pieces fall faster and the neon tube changes colour.
//
// The lever
//   Playing    up / down      move the piece up / down (hold to repeat)
//              tap            rotate
//              hold           soft drop, and at 0.6 s a hard drop
//                             (the bar under NEXT shows it filling)
//              keep holding   1.5 s: pause
//   Paused     tap resume,  hold 0.6 s back to the title
//   Title      tap start,   up / down start level 1-15,  hold 0.6 s sound
//              high / low / off,  keep holding to 3 s: APPS (update this
//              game or install another over Wi-Fi; hold there to come back)
//   Game over  tap (after a moment) back to the title
//
// The best score, start level and sound are kept when the power is off.
// It goes to sleep after 3 minutes untouched on the title, pause or game
// over screen; press the lever in or push it up to wake it.
//
// Files: blocks.h is the game and its drawing (no hardware), assets.h the
// colours and text (made by art/make_assets.py), bot.h an autoplayer and
// debug.h a serial test interface, both for testing.
//
// Board: ESP32-S3 DevKitC N16R8 (OPI PSRAM). MIT License - Lonely Binary
#define APP_VERSION "1.2.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include "blocks.h"
#include "bot.h"
#include "debug.h"

static const uint32_t FRAME_MS = 25;                  // up to 40 frames a second
static const uint32_t SLEEP_AFTER_MS = 3UL * 60 * 1000;
static Preferences prefs;

// ── Hooks for blocks.h ──────────────────────────────────────────────────────
static uint32_t rnd32() { return esp_random(); }

static void saveBest(uint32_t score) {
  prefs.putULong("best", score);
}

static void saveOptions() {
  prefs.putUChar("startLv", blk::g.startLevel);
  prefs.putUChar("sound", blk::g.sound);
  JogDeck.speaker.volume(blk::g.sound == 2 ? 35 : 15);
}

// The light on the back glows with big moments and fades out.
static uint8_t ledC[3];
static float ledK = 0;
static void flash(uint8_t r, uint8_t g, uint8_t b) { ledC[0] = r; ledC[1] = g; ledC[2] = b; ledK = 1; }

static void updateLed(uint32_t dt) {
  static uint8_t shown[3] = {1, 1, 1};
  if (ledK > 0) ledK -= dt / 400.0f;
  if (ledK < 0) ledK = 0;
  uint8_t v[3];
  for (int i = 0; i < 3; i++) v[i] = ledC[i] * ledK * ledK;
  if (memcmp(v, shown, 3)) { JogDeck.rgb(v[0], v[1], v[2]); memcpy(shown, v, 3); }
}

// Sounds: square-ish beeps from the design. Little sounds (move, rotate,
// land) never queue up behind each other or cut into a jingle.
static uint32_t jingleUntil = 0;
enum { C4 = 262, G4 = 392, C5 = 523, G5 = 784, C6 = 1047, E6 = 1319, G6 = 1568, C7 = 2093, E7 = 2637 };

static void small(float hz, uint32_t ms, float hz2 = 0) {
  if ((int32_t)(jingleUntil - millis()) > 0 || JogDeck.speaker.playing()) return;
  if (hz2) { JogDeck.speaker.tone(hz, ms / 2); JogDeck.speaker.tone(hz2, ms / 2); }
  else JogDeck.speaker.tone(hz, ms);
}

static void jingle(const uint16_t *notes, int n, uint32_t ms, uint32_t last = 0) {
  if ((int32_t)(jingleUntil - millis()) <= 0) JogDeck.speaker.stop();
  uint32_t total = 0;
  for (int i = 0; i < n; i++) {
    uint32_t d = (i == n - 1 && last) ? last : ms;
    JogDeck.speaker.tone(notes[i], d);
    total += d;
  }
  uint32_t from = (int32_t)(jingleUntil - millis()) > 0 ? jingleUntil : millis();
  jingleUntil = from + total;
}

static void sfx(int id) {
  static const uint16_t CL[4] = {C6, E6, G6, C7}, LV[4] = {G5, C6, E6, G6}, OV[4] = {G5, C5, G4, C4},
                        BE[5] = {C6, E6, G6, C7, E7}, ST[2] = {C6, G6};
  switch (id) {                                       // the light first: it works with the sound off
    case SFX_CLEAR1: case SFX_CLEAR2: case SFX_CLEAR3: flash(60, 60, 70); break;
    case SFX_CLEAR4: flash(0, 140, 160); break;
    case SFX_LEVEL:  flash(150, 110, 0); break;
    case SFX_OVER:   flash(150, 0, 110); break;
    case SFX_BEST:   flash(170, 130, 0); break;
  }
  if (blk::g.sound == 0) return;
  switch (id) {
    case SFX_MOVE:   small(1200, 15); break;
    case SFX_ROTATE: small(900, 40, 1400); break;
    case SFX_LAND:   small(160, 60); break;
    case SFX_CLEAR1: case SFX_CLEAR2: case SFX_CLEAR3: jingle(CL, id - SFX_CLEAR1 + 1, 60); break;
    case SFX_CLEAR4: jingle(CL, 4, 70, 200); break;
    case SFX_LEVEL:  jingle(LV, 4, 80); break;
    case SFX_OVER:   jingle(OV, 4, 140); break;
    case SFX_BEST:   jingle(BE, 5, 90); break;
    case SFX_START:  jingle(ST, 2, 60); break;
    case SFX_MENU:   small(1000, 20); break;
    case SFX_PAUSE:  small(700, 40); break;
  }
}

// The Apps screen draws on the display itself and waits for the wheel. When it
// comes back, start the title again from a clean slate.
static void openApps() {
  blk::g.wantApps = false;
  JogDeck.speaker.stop();
  jingleUntil = 0;
  ledK = 0;
  JogDeck.rgb(0, 0, 0);
  JogDeckApps.open();                  // installing restarts JogDeck instead
  JogDeck.speaker.stop();
  blk::lv = blk::Lever();              // the wheel counts again once it is let go
  blk::toTitle();
  JogDeck.stayAwake();
}

// ── Main ────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin("Blocks", APP_VERSION);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("BLOCKS needs the screen buffer (PSRAM).");
    while (true) delay(1000);
  }
  prefs.begin("blocks", false);
  blk::g.best = prefs.getULong("best", 0);
  blk::g.startLevel = constrain(prefs.getUChar("startLv", 1), 1, 15);
  blk::g.sound = constrain(prefs.getUChar("sound", 2), 0, 2);
  JogDeck.speaker.volume(blk::g.sound == 2 ? 35 : 15);
  JogDeck.rgb(0, 0, 0);
  blk::makeRotations();
  blk::toTitle();
}

void loop() {
  static uint32_t last = millis();
  uint32_t now = millis();
  if (now - last < FRAME_MS) {
    delay(FRAME_MS - (now - last));
    now = millis();
  }
  uint32_t dt = now - last;
  if (dt > 100) dt = 100;
  last = now;
  uint32_t t0 = micros();

  bool bu, bd, bc;
  bot::step(bu, bd, bc);
  bool up = JogDeck.held(JOG_UP) || dbgHeld(0) || bu;
  bool down = JogDeck.held(JOG_DOWN) || dbgHeld(1) || bd;
  bool ctr = JogDeck.held(JOG_CENTER) || dbgHeld(2) || bc;
  blk::control(up, down, ctr, dt);
  if (blk::g.wantApps) { openApps(); return; }
  blk::tick(dt);
  blk::render();
  updateLed(dt);
  dbgPoll();

  uint32_t t1 = micros();
  JogDeck.display.flush();
  uint32_t t2 = micros();

  static uint32_t frames = 0, drawUs = 0, sendUs = 0, reportAt = 0;
  frames++;
  drawUs += t1 - t0;
  sendUs += t2 - t1;
  if (now - reportAt >= 5000) {
    dbgFps = frames * 1000 / (now - reportAt);
    dbgDrawUs = drawUs / frames;
    dbgSendUs = sendUs / frames;
    Serial.printf("screen %d  %lu fps  draw %lu us  send %lu us  heap %u  psram %u\n", blk::g.screen,
                  (unsigned long)dbgFps, (unsigned long)dbgDrawUs, (unsigned long)dbgSendUs,
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    frames = drawUs = sendUs = 0;
    reportAt = now;
  }

  if (blk::g.screen != blk::PLAY && !bot::on && JogDeck.idle() > SLEEP_AFTER_MS) {
    JogDeck.rgb(0, 0, 0);
    JogDeck.sleep();
  }
}
