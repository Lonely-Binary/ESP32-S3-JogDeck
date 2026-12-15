// Oracle - a decision wheel, tarot and fortune sticks in one little slot machine
// Board: ESP32S3 Dev Module, Flash Size 16MB, PSRAM: OPI PSRAM,
//        Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)
// Library: Lonely Binary JogDeck
//
//   UP / DOWN    spin. Hold it longer for more lamps: a longer, slower landing
//   press in     spin (or, while it slows down, land sooner) / again
//   hold in      the menu: your lists, TAROT, FORTUNE, SETTINGS, APPS
//                (UP / DOWN to choose, press in to take, hold in to go back)
//
// SETTINGS opens a page on your phone (JogDeck's own Wi-Fi the first time,
// http://jogdeck.local after that): your own decision lists, the mode it
// starts in, and the sound. APPS updates Oracle, or installs another JogDeck
// project, over Wi-Fi (hold in to come back).
//
// Serial (115200) for testing: u d c h = UP, DOWN, press, hold.  U / D = hold
// UP / DOWN until sent again.  shot = the screen as raw RGB565.  stat, seed N,
// ts X (time runs X times as fast), mode N (menu entry N).

#define APP_VERSION "1.3.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include "oracle_game.h"
#include "sound.h"

JogDeckSettings settings("Oracle", APP_VERSION);
static uint16_t *fb = nullptr;
RTC_DATA_ATTR static int8_t lastMenu = -1;   // the mode we were in, kept through sleep

// ── Random numbers (xorshift, seeded by the hardware; "seed N" for repeatable tests) ──
static uint32_t rngState = 1;
uint32_t oRandom() {
  rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
  return rngState;
}

// ── Settings ─────────────────────────────────────────────────────────────────
#define USER_LISTS 4
static const char *LKEY[USER_LISTS] = {"list1", "list2", "list3", "list4"};
static const char *NKEY[USER_LISTS] = {"name1", "name2", "name3", "name4"};
static const char *NLABEL[USER_LISTS] = {"List 1 name", "List 2 name", "List 3 name", "List 4 name"};
static const char *LLABEL[USER_LISTS] = {"List 1 choices", "List 2 choices", "List 3 choices", "List 4 choices"};

static void declareSettings() {
  for (int i = 0; i < USER_LISTS; i++) {
    settings.text(NKEY[i], NLABEL[i], i == 0 ? "DINNER" : "", i == 0 ? "Up to 12 letters. Leave empty to skip this list." : nullptr);
    settings.list(LKEY[i], LLABEL[i], i == 0 ? "PIZZA\nRAMEN\nSTEAK\nDUMPLINGS\nPHO" : "",
                  i == 0 ? "One per line, 2 to 12 choices, up to 12 letters each." : nullptr);
  }
  settings.toggle("builtin", "Built-in lists", true, "LUNCH, YES OR NO, DICE, WHO'S UP");
  settings.choice("start", "Start in", "Decide|Tarot|Fortune", 0, "The mode it shows when it starts");
  settings.toggle("sound", "Sound", true);
  settings.number("volume", "Volume", 40, 0, 100, "0 to 100");
}
static void applySettings() {
  g_nLists = 0;
  for (int i = 0; i < USER_LISTS; i++) {
    String name = settings.get(NKEY[i]);
    name.trim();
    if (!name.length()) continue;
    name.toUpperCase();
    String lines;
    int n = settings.lines(LKEY[i]);
    for (int k = 0; k < n && k < MAX_ITEMS; k++) { lines += settings.line(LKEY[i], k); lines += '\n'; }
    addList(name.c_str(), lines.c_str());
  }
  if (settings.getBool("builtin") || g_nLists == 0) addBuiltinLists();
  buildFullMenu();
  soundOn = settings.getBool("sound");
  JogDeck.speaker.volume(settings.getInt("volume"));
  if (G.set >= g_nLists) G.set = 0;
}
// The menu: the modes (every list, TAROT, FORTUNE), then SETTINGS and APPS
static int menuModes() { return g_nLists + 2; }
static void buildFullMenu() {
  buildMenu();
  g_menu[g_nMenu++] = "SETTINGS";
  g_menu[g_nMenu++] = "APPS";
}
static void startMode() {
  int m = lastMenu >= 0 && lastMenu < menuModes() ? lastMenu : -1;   // only ever a mode, never SETTINGS or APPS
  if (m < 0) {
    int s = settings.getInt("start");
    m = s == 0 ? 0 : g_nLists + s - 1;
  }
  if (m < g_nLists) chooseMode(M_DECIDE, m);
  else chooseMode(m == g_nLists ? M_TAROT : M_FORTUNE, 0);
}

// The settings screen, in the machine's style: the code on the left, where to go on the right
static bool settingsScreen = false;
static void drawSettings() {
  memcpy(fb, IMG_shell_bg.px, SCR_W * SCR_H * 2);
  g_fb = fb; clipAll();
  fillRect(0, 0, 78, 76, P_BG);
  // window
  fillRect(84, 10, 192, 56, P_WINE);
  fillRect(86, 12, 188, 52, P_MENU);
  drawText(FONT_J30, "SETTINGS", 92, 16, P_GOLD_HI);
  drawText(FONT_J20, settings.message(1), 92, 37, P_CREAM);
  drawText(FONT_J20, settings.message(2), 92, 50, P_INK_DIM);
  settings.drawQr(1, 1, 74, LB_RGB(0x29, 0x08, 0x08), LB_RGB(0xF7, 0xE7, 0xCE));
  JogDeck.display.flush();
}
static void openSettings() {
  settingsScreen = true;
  memcpy(fb, IMG_shell_bg.px, SCR_W * SCR_H * 2);
  g_fb = fb; clipAll();
  drawText(FONT_J30, "SETTINGS", 158, 18, P_GOLD_HI, 'c');
  drawText(FONT_J20, "Joining Wi-Fi...", 158, 44, P_CREAM, 'c');
  JogDeck.display.flush();
  settings.begin(8000);                     // the home Wi-Fi, or the setup network
  drawSettings();
}
static void closeSettings() {
  settings.end();
  settingsScreen = false;
  setPhase(PH_IDLE);
}

// ── Input: the wheel, and the same from the serial port ──────────────────────
static int8_t dirActive = 0;               // the direction being held, as seen by the game
static int8_t simHeld = 0;                 // U / D from serial
static uint32_t simRepAt = 0;
static float timeScale = 1;

static void openApps();
static void menuPick() {                    // press in, in the menu: SETTINGS and APPS are the last two
  int k = ((G.menuTarget % g_nMenu) + g_nMenu) % g_nMenu;
  if (k == menuModes()) { openSettings(); return; }
  if (k == menuModes() + 1) { openApps(); return; }
  onPress();
  lastMenu = k;
}
static void event(JogEvent e, bool repeat) {
  JogDeck.stayAwake();
  if (settingsScreen) {
    if (e == JOG_CENTER || e == JOG_HOLD) closeSettings();
    return;
  }
  switch (e) {
    case JOG_UP:   onDir(-1, repeat); if (!repeat) dirActive = -1; break;
    case JOG_DOWN: onDir(1, repeat);  if (!repeat) dirActive = 1;  break;
    case JOG_CENTER:
      if (G.phase == PH_MENU) menuPick(); else onPress();
      break;
    case JOG_HOLD: onLong(); break;
    default: break;
  }
}

static void handleWheel() {
  JogEvent e = JogDeck.jog();
  if (e != JOG_NONE) {
    bool repeat = (e == JOG_UP && dirActive == -1) || (e == JOG_DOWN && dirActive == 1);
    event(e, repeat);
  }
  // let go of UP / DOWN
  if (dirActive) {
    bool still = (dirActive < 0 ? JogDeck.held(JOG_UP) : JogDeck.held(JOG_DOWN)) || simHeld == dirActive;
    if (!still) { dirActive = 0; onDirUp(); }
  }
  // serial U / D: repeat like the real wheel (after 400 ms, then every 120 ms)
  if (simHeld && (int32_t)(millis() - simRepAt) >= 0) {
    event(simHeld < 0 ? JOG_UP : JOG_DOWN, true);
    simRepAt = millis() + 120;
  }
}

// ── Serial debug ─────────────────────────────────────────────────────────────
static uint32_t frameUs = 0, frames = 0;
static void dumpShot() {
  Serial.printf("SHOT %d %d\n", SCR_W, SCR_H);
  Serial.write((const uint8_t *)fb, SCR_W * SCR_H * 2);
  Serial.println("\nEND");
}
static void serialCommand(String c) {
  c.trim();
  if (c == "u") { event(JOG_UP, false); dirActive = 0; onDirUp(); }
  else if (c == "d") { event(JOG_DOWN, false); dirActive = 0; onDirUp(); }
  else if (c == "c") event(JOG_CENTER, false);
  else if (c == "h") event(JOG_HOLD, false);
  else if (c == "U" || c == "D") {
    int8_t d = c == "U" ? -1 : 1;
    if (simHeld == d) simHeld = 0;          // let go; handleWheel() sees it
    else { simHeld = d; simRepAt = millis() + 400; event(d < 0 ? JOG_UP : JOG_DOWN, false); }
  } else if (c == "shot") dumpShot();
  else if (c.startsWith("seed ")) rngState = (uint32_t)c.substring(5).toInt() | 1;
  else if (c.startsWith("ts ")) timeScale = c.substring(3).toFloat();
  else if (c.startsWith("mode ")) {
    int k = constrain((int)c.substring(5).toInt(), 0, menuModes() - 1);   // the modes only, not SETTINGS / APPS
    if (k < g_nLists) chooseMode(M_DECIDE, k); else chooseMode(k == g_nLists ? M_TAROT : M_FORTUNE, 0);
  } else if (c == "stat") {
    Serial.printf("phase %s mode %d set %d/%d result %d card %d rev %d fortune %d ticks %lu frame %lu us heap %u psram %u\n",
                  PHASE_NAME[G.phase], G.mode, G.set, g_nLists, G.result, G.card, G.cardRev, G.fortune,
                  (unsigned long)ticks, (unsigned long)frameUs, ESP.getFreeHeap(), ESP.getFreePsram());
  } else if (c.length()) Serial.println("? u d c h U D shot stat seed N ts X mode N");
}
static void handleSerial() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { serialCommand(line); line = ""; }
    else if (line.length() < 40) line += ch;
  }
}

// ── Main ─────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) { Serial.println("Oracle needs the screen buffer (PSRAM)."); for (;;) delay(1000); }
  rngState = esp_random() | 1;
  makeSounds();
  declareSettings();
  settings.load();                          // no Wi-Fi until SETTINGS is chosen
  applySettings();
  startMode();
  Serial.printf("Oracle: %d lists, heap %u, psram %u\n", g_nLists, ESP.getFreeHeap(), ESP.getFreePsram());
}

static uint32_t lastStep = 0;
static double acc = 0;
static uint32_t rgbUntil = 0;
static Phase seenPhase = PH_IDLE;

// APPS in the menu: the library's Apps screen (update Oracle, or install another project, over
// Wi-Fi). It draws on the screen itself and comes back when the wheel is held in (an install
// restarts JogDeck instead); then the menu closes, as after SETTINGS, and the mode is drawn again.
static void openApps() {
  JogDeck.speaker.stop();
  JogDeck.rgb(0, 0, 0);
  rgbUntil = 0;
  simHeld = 0;
  dirActive = 0;
  JogDeckApps.open();
  G.holding = false;
  setPhase(PH_IDLE);
  seenPhase = PH_IDLE;
  lastStep = 0;                             // no catching up on the time the Apps screen was open
  acc = 0;
  JogDeck.stayAwake();
}

// The light on the back: a warm glow when the answer lands
static void ambient(uint32_t now) {
  if (G.phase != seenPhase) {
    seenPhase = G.phase;
    if (G.phase == PH_REVEAL || G.phase == PH_HOLD || G.phase == PH_FRESULT) {
      bool dark = (G.phase == PH_HOLD && G.cardRev) || (G.phase == PH_FRESULT && G.fortune == 4);
      if (dark) JogDeck.rgb(60, 4, 0); else JogDeck.rgb(90, 50, 4);
      rgbUntil = now + 1500;
    }
  }
  if (rgbUntil && (int32_t)(now - rgbUntil) >= 0) { rgbUntil = 0; JogDeck.rgb(0, 0, 0); }
}

void loop() {
  handleSerial();
  handleWheel();
  uint32_t now = millis();

  if (settingsScreen) {
    settings.loop();
    if (settings.changed()) {
      int keep = G.mode == M_DECIDE ? G.set : -1;
      applySettings();
      if (keep >= 0) G.set = keep < g_nLists ? keep : 0;
    }
    if (settings.screenChanged()) drawSettings();
    JogDeck.stayAwake();
    return;
  }

  // Fixed 30 Hz steps, like the design's prototype
  if (!lastStep) lastStep = now;
  acc += (now - lastStep) / 1000.0 * timeScale;
  lastStep = now;
  if (acc < 1.0 / 30) { delay(1); return; }
  int n = 0;
  while (acc >= 1.0 / 30 && n++ < 6) { step(1.0 / 30); acc -= 1.0 / 30; }
  if (acc > 1.0 / 30) acc = 0;
  ambient(now);

  uint32_t t0 = micros();
  Scene S = scene();
  if (G.phase == PH_TMOVE && el() < 0.2) S.left = L_NONE;
  render(fb, S);
  JogDeck.display.flush();
  frameUs = micros() - t0;
  frames++;

  if (busy() || G.phase == PH_MENU) JogDeck.stayAwake();
  if (JogDeck.idle() > 10UL * 60 * 1000 && !Serial.available()) JogDeck.sleep();
}
