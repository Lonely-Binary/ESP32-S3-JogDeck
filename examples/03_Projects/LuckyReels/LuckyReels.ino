// LuckyReels - a pocket slot machine: pull the lever, three reels, free stars, no money
//
// Lucky Reels for JogDeck (ESP32-S3 Blueprints No.03).
//   DOWN        pull the lever: the reels spin
//   press       while they spin: stop the next reel (they also stop by themselves)
//   UP          bet 1, 2 or 3 stars (then UP / DOWN change it, press or wait to close)
//   hold        menu: STATS, SOUND OFF/LOW/MID/HIGH/MAX, RESET STARS, PAY TABLE, APPS (hold to leave)
//               APPS: update this program, or install another JogDeck project, over Wi-Fi
// Stars are play money only. Out of stars: 10 free every minute, or press for the daily 50.
// Records (stars, best, biggest win, spins, jackpots) stay in flash.
//
// Board: ESP32-S3 DevKitC N16R8.  FlashSize=16M, PSRAM=opi, PartitionScheme=app3M_fat9M_16MB
//
// Serial (115200) for testing: u d c h (wheel), U / D (hold up / down), shot (screen dump),
// stat, force A B C (stop index per reel, -1 = random), win SYM (0-7: next spin pays that
// three of a kind), stars N, free (skip the minute), daily (daily bonus ready), sound 0-4,
// clear (records), sleep.

#define APP_VERSION "1.2.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include "lr_game.h"
#include "lr_render.h"
#include "lr_sound.h"

static Game G;
static Renderer R;
static uint16_t *fb = nullptr;
static Preferences prefs;

// ── The clock for the daily bonus: seconds the deck has been on or asleep ─────
#define DAILY_EVERY (20UL * 3600)          // a "day": 20 hours of on + sleep time
static uint32_t clkBase = 0, lastDaily = 0;
static bool hadDaily = false;
static uint32_t clockNow() { return clkBase + millis() / 1000; }

static void save() {
  prefs.putInt("stars", G.stars);
  prefs.putUChar("bet", G.bet);
  prefs.putInt("best", G.rec.best);
  prefs.putInt("bigwin", G.rec.bigWin);
  prefs.putInt("spins", G.rec.spins);
  prefs.putInt("jackpots", G.rec.jackpots);
  prefs.putUChar("vol", G.volume);
  prefs.putULong("clk", clockNow());
  prefs.putULong("daily", lastDaily);
  prefs.putBool("hadDaily", hadDaily);
  G.dirty = false;
}

static void load() {
  prefs.begin("luckyreels", false);
  G.stars = prefs.getInt("stars", START_STARS);
  G.bet = prefs.getUChar("bet", 1);
  if (G.bet < 1 || G.bet > 3) G.bet = 1;
  G.rec.best = prefs.getInt("best", START_STARS);
  G.rec.bigWin = prefs.getInt("bigwin", 0);
  G.rec.spins = prefs.getInt("spins", 0);
  G.rec.jackpots = prefs.getInt("jackpots", 0);
  G.volume = prefs.getUChar("vol", prefs.getBool("sound", true) ? 3 : 0);
  if (G.volume > 4) G.volume = 3;
  G.soundOn = G.volume > 0;
  clkBase = prefs.getULong("clk", 0) + JogDeck.sleptSeconds();
  lastDaily = prefs.getULong("daily", 0);
  hadDaily = prefs.getBool("hadDaily", false);
}

static void updateDaily() {
  uint32_t c = clockNow();
  bool ready = !hadDaily || c - lastDaily >= DAILY_EVERY;
  static bool wasReady = false;
  // the game just paid the daily bonus
  if (wasReady && !G.dailyReady) { lastDaily = c; hadDaily = true; G.dirty = true; ready = false; }
  G.dailyReady = ready;
  G.dailyHours = ready ? 0 : (DAILY_EVERY - (c - lastDaily) + 3599) / 3600;
  wasReady = G.dailyReady;
}

// ── Wheel, real or from serial ───────────────────────────────────────────────
static int simHold = 0;                     // 1 up, 2 down
static uint32_t simNext = 0;

static void key(Key k) { G.press(k); }

static void handleWheel() {
  // While the reels spin, a press stops one the moment it goes in (jog() only reports the
  // press when it is let go), and that release is then not a second press.
  static bool wasIn = false, swallow = false;
  bool in = JogDeck.held(JOG_CENTER);
  if (in && !wasIn && G.spinning) { key(KEY_PRESS); swallow = true; }
  wasIn = in;
  JogEvent e = JogDeck.jog();
  if (e == JOG_CENTER && swallow) { swallow = false; return; }
  if (e == JOG_HOLD) swallow = false;
  switch (e) {
    case JOG_UP: key(KEY_UP); break;
    case JOG_DOWN: key(KEY_DOWN); break;
    case JOG_CENTER: key(KEY_PRESS); break;
    case JOG_HOLD: key(KEY_HOLD); break;
    default: break;
  }
  if (simHold && (int32_t)(millis() - simNext) >= 0) {
    key(simHold == 1 ? KEY_UP : KEY_DOWN);
    simNext = millis() + 120;
  }
}

// ── Serial test interface ────────────────────────────────────────────────────
static uint32_t frameUs = 0, drawUs = 0, frames = 0, fpsT0 = 0;
static float fps = 0;

static void shot() {
  Serial.print("SHOT 284 76\n");
  Serial.write((const uint8_t *)fb, LW * LH * 2);
  Serial.print("\nEND\n");
}

static void serialCommand(String c) {
  c.trim();
  if (c == "u") key(KEY_UP);
  else if (c == "d") key(KEY_DOWN);
  else if (c == "c") key(KEY_PRESS);
  else if (c == "h") key(KEY_HOLD);
  else if (c == "U") { simHold = simHold == 1 ? 0 : 1; if (simHold) { key(KEY_UP); simNext = millis() + 400; } }
  else if (c == "D") { simHold = simHold == 2 ? 0 : 2; if (simHold) { key(KEY_DOWN); simNext = millis() + 400; } }
  else if (c == "shot") shot();
  else if (c.startsWith("force")) {
    int a = -1, b = -1, d = -1;
    sscanf(c.c_str() + 5, "%d %d %d", &a, &b, &d);
    G.force[0] = a; G.force[1] = b; G.force[2] = d;
    Serial.printf("force %d %d %d\n", a, b, d);
  } else if (c.startsWith("win ")) {
    int s = c.substring(4).toInt() & 7;
    for (int r = 0; r < 3; r++)
      for (int i = 0; i < STRIP_LEN; i++) if (STRIPS[r][i] == s) { G.force[r] = i; break; }
    Serial.printf("next spin: three of %d (then random again)\n", s);
  } else if (c.startsWith("stars ")) { G.stars = G.shownStars = c.substring(6).toInt(); G.dirty = true; }
  else if (c == "free") { if (G.freeT0) G.freeT0 = millis() - T_FREE_WAIT + 1500; }
  else if (c == "daily") { hadDaily = false; }
  else if (c.startsWith("sound ")) { G.volume = constrain(c.substring(6).toInt(), 0, 4); G.soundOn = G.volume > 0; G.dirty = true; }
  else if (c == "clear") { G.rec = {G.stars, 0, 0, 0}; G.dirty = true; }
  else if (c == "sleep") { save(); JogDeck.sleep(); }
  else if (c == "stat") {
    Serial.printf("scr %d stars %d shown %d bet %d spinning %d result %d win %d tension %d | fps %.1f draw %lu us frame %lu us | heap %u psram %u | daily %d (%luh) clk %lu\n",
                  G.scr, (int)G.stars, (int)G.shownStars, G.bet, G.spinning, G.result, G.win, G.tension, fps,
                  (unsigned long)drawUs, (unsigned long)frameUs, ESP.getFreeHeap(), ESP.getFreePsram(),
                  G.dailyReady, (unsigned long)G.dailyHours, (unsigned long)clockNow());
    Serial.printf("records best %d bigwin %d spins %d jackpots %d volume %d\n",
                  (int)G.rec.best, (int)G.rec.bigWin, (int)G.rec.spins, (int)G.rec.jackpots, G.volume);
  } else if (c.length()) Serial.println("? u d c h U D shot stat force A B C | win S | stars N | free daily sound 0-4 clear sleep");
}

static void handleSerial() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { serialCommand(line); line = ""; }
    else if (line.length() < 40) line += ch;
  }
}

// ── The light on the back ────────────────────────────────────────────────────
static void light() {
  static int16_t lr = -1, lg = -1, lb = -1;
  uint8_t r, g, b;
  G.lightRGB(r, g, b);
  if (r != lr || g != lg || b != lb) { JogDeck.rgb(r, g, b); lr = r; lg = g; lb = b; }
}

// Animate at 40 fps when something moves, else 10 fps
static bool animating() {
  if (G.busy() || G.leverAnim) return true;
  switch (G.scr) {
    case SC_ATTRACT: case SC_CELEB: return true;
    case SC_PAYS: return G.pageT0 && millis() - G.pageT0 < 300;
    case SC_GAME: return G.betUntil && (int32_t)(G.betUntil + 100 - millis()) > 0;
    default: return false;
  }
}

// ── APPS in the menu ─────────────────────────────────────────────────────────
// The library's Apps screen: update this program, or install another, over Wi-Fi. It draws on
// the screen itself and comes back when the wheel is held (an install restarts JogDeck instead).
static void openApps() {
  G.appsWanted = false;
  simHold = 0;
  save();                                   // an install restarts JogDeck: keep the stars first
  if (sfxQ) xQueueReset(sfxQ);              // no game sounds over the Apps screen
  JogDeck.rgb(0, 0, 0);
  JogDeckApps.open();
  // back in the menu, with APPS still chosen: the idle timer starts again from now, and the
  // next frame draws the whole menu over what the Apps screen left
  uint32_t now = millis();
  G.now = G.scrT0 = G.lastInput = now;
  G.confirmUntil = 0;
  JogDeck.stayAwake();
}

// ── Main ─────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin("LuckyReels", APP_VERSION);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) { Serial.println("Lucky Reels needs the screen buffer (PSRAM)."); for (;;) delay(1000); }
  load();
  G.rng = esp_random() | 1;
  G.sfx = sfxPost;
  soundBegin();
  G.begin(millis());
  updateDaily();
  Serial.printf("Lucky Reels: stars %d, heap %u, psram %u\n", (int)G.stars, ESP.getFreeHeap(), ESP.getFreePsram());
}

void loop() {
  handleSerial();
  handleWheel();
  if (G.appsWanted) openApps();
  uint32_t now = millis();
  // a forced "win S" lasts one spin
  static bool wasSpinning = false;
  if (wasSpinning && !G.spinning) { G.force[0] = G.force[1] = G.force[2] = -1; }
  wasSpinning = G.spinning;

  G.update(now);
  static int volSet = -1;
  if (G.volume != volSet) { volSet = G.volume; JogDeck.speaker.volume(VOLUME_PCT[volSet]); }
  updateDaily();
  light();

  static uint32_t lastFrame = 0;
  uint32_t every = animating() ? 25 : 100;
  if (now - lastFrame >= every) {
    lastFrame = now;
    uint32_t t0 = micros();
    R.draw(G, fb);
    drawUs = micros() - t0;
    JogDeck.display.flush();
    frameUs = micros() - t0;
    frames++;
    if (now - fpsT0 >= 1000) { fps = frames * 1000.0f / (now - fpsT0); frames = 0; fpsT0 = now; }
  }

  // save a little after things settle (never while the reels turn)
  static uint32_t dirtySince = 0;
  if (G.dirty && !G.busy()) {
    if (!dirtySince) dirtySince = now;
    if (now - dirtySince > 1500) { save(); dirtySince = 0; }
  } else if (!G.dirty) dirtySince = 0;
  static uint32_t clkSaved = 0;
  if (now - clkSaved > 300000) { clkSaved = now; prefs.putULong("clk", clockNow()); }

  // sleep after 3 minutes of attract with nobody around
  if (G.scr == SC_ATTRACT && now - G.lastInput > 180000 && !simHold) {
    save();
    JogDeck.rgb(0, 0, 0);
    JogDeck.sleep();
  }
  delay(1);
}
