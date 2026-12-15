// LightPainter - JogDeck as a light-painting stick.
//
// Take a long-exposure photo in the dark (10 s or so) and walk past the camera
// holding JogDeck upright, wheel on top, screen to the camera. The screen
// shows one column of a picture at a time, so the photo gets the whole picture
// written in the air.
//
//   up / down     choose a pattern
//   press         count down 3-2-1 (a beep each second), then paint;
//                 press while painting to stop
//   hold          settings: speed, brightness, repeats, mirror, phone upload,
//                 apps (update this program, or install another, over Wi-Fi)
//
// From a phone (settings -> PHONE): upload your own pictures (PNG, JPEG, BMP;
// any size, JogDeck scales them to 284 pixels tall), type words to paint, and
// set the same speed, brightness, repeats and mirror.
//
// Board: ESP32-S3 DevKitC N16R8. Tools: Flash 16MB, PSRAM OPI, Partition
// "16M Flash (3MB APP/9.9MB FATFS)" (the pictures are kept there).
//
// Serial (921600): a test interface, see dbgCommand() at the end.
//
// MIT License - Lonely Binary
#define APP_VERSION "1.3.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include "Canvas.h"
#include "Patterns.h"
#include "assets.h"
#include "State.h"

JogDeckSettings settings("LightPainter", APP_VERSION);

#ifndef LP_SPI_HZ
#define LP_SPI_HZ 80000000          // the screen's SPI clock: 80 MHz shows ~100 columns/s,
                                    // 40 MHz ~67 (measured); go back to 40 MHz if the picture breaks up
#endif

// ── settings ────────────────────────────────────────────────────────────────
static const int SPEEDS[] = {60, 90, 120, 180, 240};     // columns per second
static const int BRIGHTS[] = {25, 50, 75, 100};           // % while painting
static const int LOOPS[] = {1, 2, 3, 5};
static const int MENU_BRIGHT = 50;                        // easy on the eyes in the dark

struct Values { int speed = 2, bright = 3, loops = 0; bool mirror = false; } val;

static void readValues() {
  val.speed = constrain((int)settings.getInt("speed"), 0, 4);
  val.bright = constrain((int)settings.getInt("bright"), 0, 3);
  val.loops = constrain((int)settings.getInt("repeat"), 0, 3);
  val.mirror = settings.getBool("mirror");
}

// ── state ───────────────────────────────────────────────────────────────────
static State state = SELECT;
static int sel = 0;                 // the pattern chosen
static int page = 0;                // settings page: speed, bright, loop, mirror, phone, apps
static const int PAGE_PHONE = 4, PAGE_APPS = 5, PAGES = 6;
static uint32_t stateAt = 0;        // when the state began
static uint32_t chevAt = 0;         // chevron flash: when, and which
static bool chevUp = false;
static float lastSeconds = 0;       // how long the last painting took
static bool lastStopped = false;
static bool needDraw = true;

static JogEvent input();            // the wheel, or the serial port
static void dbgPoll();
static void dbgRelease();           // forget serial pushes still waiting
static uint32_t dbgShotAtMs = 0;    // a shot this far into the next painting

static void go(State s) {
  state = s;
  stateAt = millis();
  needDraw = true;
  Serial.printf("screen %d\n", s);
}

// ── drawing ─────────────────────────────────────────────────────────────────
using namespace canvas;

static void drawChevrons() {
  // flash the arrow that was pushed: 4 frames of 40 ms
  uint32_t t = millis() - chevAt;
  int f = t < 160 ? t / 40 : 0;
  const uint16_t *strip = chevUp ? CHEV_UP : CHEV_DOWN;
  image(29, 5, 18, 24, strip + (t < 160 ? f * 18 : 0), 72);
}

static void drawSelect() {
  clear();
  drawChevrons();
  char b[24];
  int n = patterns::count();
  snprintf(b, sizeof b, "%02d/%02d", sel + 1, n);
  textCentered(F_SMALL, 37, b, COL_DIM);
  // the viewfinder and its blinking dot
  corners(8, 58, 69, 171, 12, COL_AMBER);
  // the preview: 96 tall, panning slowly across a wide pattern
  uint16_t tw = 0;
  const uint16_t *th = patterns::thumb(sel, &tw);
  if (th) {
    const int X0 = 12, WIN = 52, Y0 = 62;
    int off = 0;
    if (tw > WIN) {
      int range = tw - WIN;
      uint32_t t = millis() - stateAt;
      uint32_t period = 2000 + range * 80;          // 1 s rest at each end, 25 px/s
      uint32_t ph = t % (2 * period);
      int pos;
      if (ph < 1000) pos = 0;
      else if (ph < period) pos = (ph - 1000) * range / (period - 1000);
      else if (ph < period + 1000) pos = range;
      else pos = range - (ph - period - 1000) * range / (period - 1000);
      off = pos;
    }
    int x0 = tw < WIN ? X0 + (WIN - tw) / 2 : X0;
    for (int x = 0; x < min<int>(WIN, tw); x++)
      for (int y = 0; y < THUMB_H; y++) {
        uint16_t c = th[(size_t)(x + off) * THUMB_H + y];
        if (c) px[Y0 + y][x0 + x] = c;
      }
  }
  int blink = ((millis() - stateAt) / 500) & 1;
  image(12, 62, 6, 6, REC_BLINK + blink * 6, 12);
  // name, length, kind
  PatEntry &e = patterns::at(sel);
  const char *name = e.name.c_str();
  if (textWidth(F_NAME, name) <= 70) textCentered(F_NAME, 186, name, COL_CREAM);
  else if (textWidth(F_MED, name) <= 72) textCentered(F_MED, 189, name, COL_CREAM);
  else {                                 // long: smaller, and cut to fit
    String s = e.name;
    while (s.length() > 1 && textWidth(F_LABEL, s.c_str()) > 72) s.remove(s.length() - 1);
    s.trim();
    textCentered(F_LABEL, 190, s.c_str(), COL_CREAM);
  }
  snprintf(b, sizeof b, "%.1fs", (float)e.width * LOOPS[val.loops] / SPEEDS[val.speed]);
  textCentered(F_SMALL, 218, b, COL_DIM);
  textCentered(F_SMALL, 234, e.kind.c_str(), COL_DIM);
  // where in the list
  rect(6, 270, 64, 2, COL_DIMMER);
  int mx = n > 1 ? 6 + sel * (64 - 5) / (n - 1) : 6;
  rect(mx, 270, 5, 2, COL_AMBER);
}

static void drawSettings() {
  static const char *LABEL[PAGES] = {"SPEED", "BRIGHT", "LOOP", "MIRROR", "PHONE", "APPS"};
  static const char *UNIT[PAGES] = {"COL/S", "%", "TIMES", "L<>R", "UPLOAD", "VERSION"};
  clear();
  drawChevrons();
  int x0 = (PW - (PAGES * 10 - 4)) / 2;
  for (int i = 0; i < PAGES; i++) {
    if (i == page) rect(x0 + i * 10, 39, 6, 6, COL_AMBER);
    else rect(x0 + i * 10, 40, 6, 4, COL_DIMMER);
  }
  textCentered(F_LABEL, 72, LABEL[page], COL_AMBER);
  corners(8, 96, 67, 176, 9, COL_AMBER);
  char b[8];
  switch (page) {
    case 0: snprintf(b, sizeof b, "%d", SPEEDS[val.speed]); break;
    case 1: snprintf(b, sizeof b, "%d", BRIGHTS[val.bright]); break;
    case 2: snprintf(b, sizeof b, "%d", LOOPS[val.loops]); break;
    case 3: strcpy(b, val.mirror ? "ON" : "OFF"); break;
    case PAGE_PHONE: strcpy(b, "WEB"); break;
    default:                              // APPS: this version, as 1.3
      snprintf(b, sizeof b, "%s", APP_VERSION);
      if (strrchr(b, '.') > strchr(b, '.')) *strrchr(b, '.') = 0;
      if (textWidth(F_VALUE, b) > 64) strcpy(b, "NEW");
      break;
  }
  textCentered(F_VALUE, 124, b, COL_CREAM);
  textCentered(F_SMALL, 188, UNIT[page], COL_DIM);
  textCentered(F_SMALL, 228, "PRESS", COL_DIM);
  textCentered(F_SMALL, 244, page >= PAGE_PHONE ? "OPEN" : "CHANGE", COL_DIM);
  textCentered(F_SMALL, 266, "HOLD=EXIT", COL_FAINT);
}

// Words that fit 76 pixels, a line at a time
static int wrapText(int y, const char *s, uint16_t c, int maxLines = 4) {
  String rest = s, line;
  int lines = 0;
  while (rest.length() && lines < maxLines) {
    int cut = rest.length();
    if (textWidth(F_SMALL, rest.c_str()) > PW - 4) {
      // the longest piece that fits, ending at a space, or after a . or :
      int fit = 1;
      while (fit < (int)rest.length() && textWidth(F_SMALL, rest.substring(0, fit + 1).c_str()) <= PW - 4) fit++;
      cut = fit;
      for (int i = fit; i > 0; i--) {
        char ch = rest[i];
        if (ch == ' ') { cut = i; break; }
        if (rest[i - 1] == '.' || rest[i - 1] == ':') { cut = i; break; }
      }
    }
    line = rest.substring(0, cut);
    rest = rest.substring(cut);
    rest.trim();
    textCentered(F_SMALL, y, line.c_str(), c);
    y += 14;
    lines++;
  }
  return y;
}

static void drawPhone(const char *status) {
  clear();
  textCentered(F_LABEL, 10, "UPLOAD", COL_AMBER);
  if (status) {
    wrapText(120, status, COL_CREAM);
    present();
    return;
  }
  // the code is drawn straight on the landscape screen; a QR code reads the
  // same turned on its side. Upright (1, 34) is landscape (283 - 34 - 73, 1).
  rect(0, 33, 76, 76, COL_CREAM);
  String m1 = settings.message(1), m2 = settings.message(2);
  m1.toUpperCase();
  m2.toUpperCase();
  int y = wrapText(122, m1.c_str(), COL_CREAM, 3);
  wrapText(y + 4, m2.c_str(), COL_DIM, 4);
  textCentered(F_SMALL, 266, "HOLD=EXIT", COL_FAINT);
  render();
  settings.drawQr(SW - 1 - 34 - 73, 1, 74, LB_BLACK, LB_WHITE);
  JogDeck.display.flush();
}

static void drawCountdown(int digit /* 3, 2, 1 */, int frame) {
  clear();
  corners(5, 5, 70, 278, 12, COL_RED);
  // REC
  rect(22, 38, 4, 8, COL_RED);
  rect(21, 39, 6, 6, COL_RED);
  rect(20, 40, 8, 4, COL_RED);
  text(F_SMALL, 31, 38, "REC", COL_RED);
  imageRle(0, 80, 76, 110, DIGIT_POP[digit - 1][frame]);
  for (int i = 0; i < 3; i++) rect(17 + i * 15, 226, 12, 4, i <= 3 - digit ? COL_RED : COL_REDDIM);
  textCentered(F_SMALL, 248, "STEP OUT", COL_DIM);
}

static void drawDone() {
  clear();
  corners(5, 5, 70, 278, 12, COL_AMBER);
  rect(36, 70, 4, 10, COL_DOT); rect(35, 71, 6, 8, COL_DOT); rect(34, 72, 8, 6, COL_DOT); rect(33, 73, 10, 4, COL_DOT);
  textCentered(F_NAME, 122, lastStopped ? "STOP" : "DONE", COL_CREAM);
  char b[16];
  snprintf(b, sizeof b, "%.1fs", lastSeconds);
  textCentered(F_SMALL, 154, b, COL_DIM);
  textCentered(F_SMALL, 228, "PRESS", COL_AMBER2);
  textCentered(F_SMALL, 244, "AGAIN", COL_AMBER2);
}

static void drawPreparing(int done, int total) {
  clear();
  textCentered(F_LABEL, 110, "PREPARING", COL_AMBER);
  char b[16];
  snprintf(b, sizeof b, "%d/%d", done, total);
  textCentered(F_SMALL, 130, b, COL_DIM);
  rect(6, 150, 64, 2, COL_DIMMER);
  if (total) rect(6, 150, 64 * done / total, 2, COL_AMBER);
  present();
}

// ── painting ────────────────────────────────────────────────────────────────
// Every column is shown at its own time: column k at k / speed seconds after
// the start beep. Sending a whole frame takes longer than a column lasts at
// high speeds, so then a column is left out rather than the picture stretched:
// the photo keeps the picture's shape at any speed.
struct PaintLog { uint32_t cols, shown, frames, us; float rate; uint32_t maxFrameUs; };
static PaintLog plog;

static void showColumn(const uint16_t *col) {
  // column top (pixel 0) is at the wheel end: landscape x = 283
  uint16_t *fb = (uint16_t *)JogDeck.display.framebuffer();
  for (int x = 0; x < SW; x++) fb[x] = col[SW - 1 - x];
  for (int y = 1; y < SH; y++) memcpy(fb + y * SW, fb, SW * 2);
  JogDeck.display.flush();
}

static void blackScreen() {
  uint16_t *fb = (uint16_t *)JogDeck.display.framebuffer();
  memset(fb, 0, SW * SH * 2);
  JogDeck.display.flush();
}

static bool paint() {
  const uint16_t *pat = patterns::load(sel);
  if (!pat) return false;
  int W = patterns::at(sel).width;
  uint32_t speed = SPEEDS[val.speed], total = (uint32_t)W * LOOPS[val.loops];
  JogDeck.rgb(0, 0, 0);
  blackScreen();
  JogDeck.brightness(BRIGHTS[val.bright]);
  JogDeck.speaker.tone(1760, 250);                 // start
  bool stopped = false, shotDone = false;
  uint32_t shown = 0, frames = 0, maxFrame = 0, last = UINT32_MAX;
  uint32_t t0 = micros(), el = 0;
  for (;;) {
    el = micros() - t0;
    uint32_t k = (uint64_t)el * speed / 1000000;
    if (k >= total) break;
    if (k != last) {
      uint32_t c = k % W;
      if (val.mirror) c = W - 1 - c;
      uint32_t f0 = micros();
      showColumn(pat + (size_t)c * PAT_H);
      uint32_t ft = micros() - f0;
      if (ft > maxFrame) maxFrame = ft;
      frames++;
      shown++;
      last = k;
      if (dbgShotAtMs && !shotDone && el / 1000 >= dbgShotAtMs) {
        Serial.printf("SHOT %d %d\n", SW, SH);
        Serial.write((const uint8_t *)JogDeck.display.framebuffer(), SW * SH * 2);
        Serial.printf("\nEND col %u\n", (unsigned)c);
        shotDone = true;
      }
    }
    dbgPoll();
    JogEvent e = input();
    if (e == JOG_CENTER || e == JOG_HOLD) { stopped = true; break; }
  }
  el = micros() - t0;
  blackScreen();
  JogDeck.brightness(0);
  if (stopped) JogDeck.speaker.tone(440, 300);
  else { JogDeck.speaker.tone(1320, 150); JogDeck.speaker.tone(880, 350); }   // the end
  uint32_t done = stopped ? (uint64_t)el * speed / 1000000 : total;
  plog = {done, shown, frames, el, el ? done * 1e6f / el : 0, maxFrame};
  Serial.printf("PAINT %s pattern=%s width=%d loops=%d speed=%u mirror=%d bright=%d | "
                "columns=%u in %.3f s = %.2f col/s | frames=%u (%.1f fps), skipped=%u, max frame %u us\n",
                stopped ? "stopped" : "done", patterns::at(sel).name.c_str(), W, LOOPS[val.loops],
                (unsigned)speed, val.mirror, BRIGHTS[val.bright], (unsigned)done, el / 1e6, plog.rate,
                (unsigned)frames, frames * 1e6f / max<uint32_t>(el, 1), (unsigned)(done - min(done, shown)),
                (unsigned)maxFrame);
  lastSeconds = el / 1e6f;
  lastStopped = stopped;
  dbgShotAtMs = 0;
  return true;
}

// ── settings ────────────────────────────────────────────────────────────────
static void changeValue() {
  switch (page) {
    case 0: val.speed = (val.speed + 1) % 5; settings.set("speed", (long)val.speed); break;
    case 1: val.bright = (val.bright + 1) % 4; settings.set("bright", (long)val.bright); break;
    case 2: val.loops = (val.loops + 1) % 4; settings.set("repeat", (long)val.loops); break;
    case 3: val.mirror = !val.mirror; settings.set("mirror", (long)val.mirror); break;
  }
}

static void rebuildList() {
  drawPreparing(0, 0);
  patterns::rebuild(drawPreparing);
  if (sel >= patterns::count()) sel = 0;
  Serial.printf("patterns: %d\n", patterns::count());
}

static bool wifiStarted = false;

// APPS, the last settings page: the library's Apps screen (update this program, or install
// another JogDeck project, over Wi-Fi). It draws on the screen itself and comes back when the
// wheel is held (an install restarts JogDeck instead); then the APPS page is drawn again.
static void openApps() {
  JogDeck.speaker.stop();
  JogDeck.rgb(0, 0, 0);
  JogDeck.brightness(MENU_BRIGHT);
  dbgRelease();
  JogDeckApps.open();
  JogDeck.brightness(MENU_BRIGHT);
  JogDeck.stayAwake();                    // the 5-minute sleep timer starts again from now
  chevAt = 0;
  page = PAGE_APPS;
  go(SETTINGS);                           // the whole page, drawn again
}

// ── setup and loop ──────────────────────────────────────────────────────────
void setup() {
  Serial.setRxBufferSize(16384);   // room for files sent with "put"
  Serial.begin(921600);
  JogDeck.display.setSpiHz(LP_SPI_HZ);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  JogDeck.brightness(MENU_BRIGHT);
  JogDeck.rgb(0, 0, 0);
  JogDeck.speaker.volume(70);

  settings.files("pictures", "Your pictures", "/paint", ".png,.jpg,.jpeg,.bmp",
                 "Any size: JogDeck makes them 284 pixels tall. Black stays dark.");
  settings.list("words", "Words to paint", "",
                "One per line. A / starts a second line, e.g. HAPPY/BIRTHDAY");
  settings.choice("colors", "Colour of the words", "Sunset|Neon|Ice|Fire|Rainbow|White", 0);
  settings.choice("speed", "Speed (columns per second)", "60|90|120|180|240", 2,
                  "Slower makes the picture wider in the photo: walk slower or faster to match.");
  settings.choice("bright", "Brightness while painting", "25%|50%|75%|100%", 3);
  settings.choice("repeat", "Repeats", "1|2|3|5", 0);
  settings.toggle("mirror", "Mirror left to right", false, "For walking right to left.");
  settings.load();                 // no Wi-Fi until PHONE is opened
  readValues();
  rebuildList();
  go(SELECT);
}

void loop() {
  dbgPoll();
  if (wifiStarted) settings.loop();
  JogEvent e = input();
  uint32_t now = millis();

  switch (state) {
    case SELECT:
      if (e == JOG_UP || e == JOG_DOWN) {
        int n = patterns::count();
        sel = (sel + (e == JOG_UP ? n - 1 : 1)) % n;
        chevAt = now; chevUp = e == JOG_UP;
        go(SELECT);
      } else if (e == JOG_CENTER) go(COUNTDOWN);
      else if (e == JOG_HOLD) { page = 0; go(SETTINGS); }
      break;

    case SETTINGS:
      if (e == JOG_UP || e == JOG_DOWN) {
        page = (page + (e == JOG_UP ? PAGES - 1 : 1)) % PAGES;
        chevAt = now; chevUp = e == JOG_UP;
        needDraw = true;
      } else if (e == JOG_CENTER) {
        if (page == PAGE_PHONE) go(PHONE);
        else if (page == PAGE_APPS) openApps();
        else { changeValue(); needDraw = true; }
      } else if (e == JOG_HOLD) go(SELECT);
      break;

    case PHONE:
      if (needDraw) {
        needDraw = false;
        if (!wifiStarted) {
          drawPhone("JOINING WI-FI...");
          wifiStarted = true;
          settings.begin(8000);    // the saved Wi-Fi, or its own setup network
        }
        drawPhone(nullptr);
      }
      if (settings.screenChanged()) drawPhone(nullptr);
      if (settings.changed()) {
        readValues();
        rebuildList();
        drawPhone(nullptr);
      }
      if (e == JOG_HOLD || e == JOG_CENTER) {
        settings.end();
        wifiStarted = false;
        page = PAGE_PHONE;
        go(SETTINGS);
      }
      break;

    case COUNTDOWN: {
      uint32_t t = now - stateAt;
      static int lastDigit = 0;
      if (needDraw) lastDigit = 0;
      if (e == JOG_CENTER || e == JOG_HOLD) { go(SELECT); break; }
      if (t >= 3000) {
        paint();
        go(AFTER);
        return;                  // the screen stays black: no redraw
      }
      int digit = 3 - t / 1000, frame = min<int>(3, (t % 1000) / 50);
      if (digit != lastDigit) { lastDigit = digit; JogDeck.speaker.tone(880, 120); }
      static int shown = -1;
      if (needDraw || shown != digit * 4 + frame) {
        shown = digit * 4 + frame;
        drawCountdown(digit, frame);
        present();
        needDraw = false;
      }
      return;
    }

    case AFTER:
      // dark until the wheel is touched: the camera may still be open
      if (e != JOG_NONE) {
        JogDeck.brightness(MENU_BRIGHT);
        go(DONE);
      }
      return;

    case DONE:
      if (e == JOG_CENTER) go(COUNTDOWN);
      else if (e == JOG_UP || e == JOG_DOWN) go(SELECT);
      else if (e == JOG_HOLD) { page = 0; go(SETTINGS); }
      break;
  }

  // redraw: on change, and at 20 fps where something moves
  static uint32_t lastFrame = 0;
  bool anim = state == SELECT || ((state == SETTINGS) && now - chevAt < 200);
  if (state == PHONE) return;
  if (needDraw || (anim && now - lastFrame >= 50)) {
    needDraw = false;
    lastFrame = now;
    if (state == SELECT) drawSelect();
    else if (state == SETTINGS) drawSettings();
    else if (state == DONE) drawDone();
    present();
  }

  // asleep after 5 minutes untouched in the menu (pressing or UP wakes it)
  if (JogDeck.idle() > 5 * 60 * 1000UL && !wifiStarted) JogDeck.sleep();
}

// ── test interface over the serial port ─────────────────────────────────────
//   u d c h       a push UP, DOWN, a press, a hold
//   U D           hold UP / DOWN (repeats) until the same letter again
//   shot          the screen: "SHOT 284 76" + 43168 bytes RGB565 + "END"
//   paintshot N   a shot N ms into the next painting
//   dump          the chosen pattern: "DUMP w 284" + its pixels, column after column
//   info          state, pattern, values, heap and PSRAM
//   sel N         choose pattern N (from 0)
//   set K V       a setting by its key (speed bright repeat mirror colors words)
//   put PATH N    store the next N bytes as a file, e.g. put /paint/cat.png 12345
//   rm PATH       delete a file;  ls PATH  list a folder
//   rebuild       make the pattern list again (as after an upload)
static JogEvent dbgQueue[8];
static int dbgN = 0;
static char dbgHoldDir = 0;
static uint32_t dbgHoldNext = 0;

static JogEvent input() {
  JogEvent e = JogDeck.jog();
  if (e != JOG_NONE) return e;
  if (dbgHoldDir && (int32_t)(millis() - dbgHoldNext) >= 0) {
    dbgHoldNext = millis() + 120;
    return dbgHoldDir == 'U' ? JOG_UP : JOG_DOWN;
  }
  if (!dbgN) return JOG_NONE;
  e = dbgQueue[0];
  memmove(dbgQueue, dbgQueue + 1, --dbgN * sizeof(JogEvent));
  return e;
}

static void dbgRelease() {
  dbgHoldDir = 0;
  dbgN = 0;
}

static void dbgPush(JogEvent e) {
  if (dbgN < 8) dbgQueue[dbgN++] = e;
}

static void dbgCommand(String c) {
  c.trim();
  String arg = c.indexOf(' ') > 0 ? c.substring(c.indexOf(' ') + 1) : "";
  if (c == "u") dbgPush(JOG_UP);
  else if (c == "d") dbgPush(JOG_DOWN);
  else if (c == "c") dbgPush(JOG_CENTER);
  else if (c == "h") dbgPush(JOG_HOLD);
  else if (c == "U" || c == "D") {
    dbgHoldDir = dbgHoldDir ? 0 : c[0];
    if (dbgHoldDir) { dbgPush(c == "U" ? JOG_UP : JOG_DOWN); dbgHoldNext = millis() + 400; }
  } else if (c == "shot") {
    Serial.printf("SHOT %d %d\n", SW, SH);
    Serial.write((const uint8_t *)JogDeck.display.framebuffer(), SW * SH * 2);
    Serial.print("\nEND\n");
  } else if (c.startsWith("paintshot ")) dbgShotAtMs = arg.toInt();
  else if (c == "dump") {                 // the chosen pattern: "DUMP w 284" + w*284 RGB565, column after column
    const uint16_t *p = patterns::load(sel);
    int w = p ? patterns::at(sel).width : 0;
    Serial.printf("DUMP %d %d\n", w, PAT_H);
    if (p) Serial.write((const uint8_t *)p, (size_t)w * PAT_H * 2);
    Serial.print("\nEND\n");
  }
  else if (c == "info") {
    PatEntry &e = patterns::at(sel);
    Serial.printf("state %d sel %d/%d %s %s width %u | speed %d bright %d loops %d mirror %d | "
                  "heap %u psram %u | last paint %u cols %.3f s %.2f col/s frames %u\n",
                  state, sel, patterns::count(), e.name.c_str(), e.kind.c_str(), e.width, SPEEDS[val.speed],
                  BRIGHTS[val.bright], LOOPS[val.loops], val.mirror, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getFreePsram(), (unsigned)plog.cols, plog.us / 1e6, plog.rate, (unsigned)plog.frames);
  } else if (c.startsWith("sel ")) {
    sel = constrain((int)arg.toInt(), 0, patterns::count() - 1);
    go(SELECT);
  } else if (c.startsWith("set ")) {
    int sp = arg.indexOf(' ');            // "set words" alone empties it
    String k = sp < 0 ? arg : arg.substring(0, sp), v = sp < 0 ? "" : arg.substring(sp + 1);
    v.replace("\\n", "\n");
    settings.set(k.c_str(), v);
    readValues();
    if (k == "words" || k == "colors") rebuildList();
    go(state == SETTINGS ? SETTINGS : SELECT);
  } else if (c.startsWith("put ")) {
    String path = arg.substring(0, arg.indexOf(' '));
    size_t n = arg.substring(arg.indexOf(' ') + 1).toInt();
    fs::FS &fs = settings.files();
    if (!fs.exists("/paint")) fs.mkdir("/paint");
    File f = fs.open(path, "w", true);
    Serial.printf("ready %u\n", (unsigned)n);
    uint8_t buf[512];
    size_t got = 0;
    uint32_t t = millis();
    while (got < n && millis() - t < 20000) {
      int a = Serial.read(buf, min(sizeof buf, n - got));
      if (a > 0) { if (f) f.write(buf, a); got += a; t = millis(); }
    }
    f.close();
    Serial.printf("stored %s %u of %u\n", path.c_str(), (unsigned)got, (unsigned)n);
  } else if (c.startsWith("rm ")) {
    Serial.printf("removed %d\n", settings.files().remove(arg));
  } else if (c.startsWith("ls")) {
    File d = settings.files().open(arg.length() ? arg : "/");
    for (File e = d.openNextFile(); e; e = d.openNextFile()) Serial.printf("  %s %u\n", e.name(), (unsigned)e.size());
  } else if (c == "rebuild") {
    rebuildList();
    go(SELECT);
  } else return;
  Serial.printf("ok %s\n", c.c_str());
}

static void dbgPoll() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (line.length()) dbgCommand(line);
      line = "";
    } else if (line.length() < 200) {
      line += ch;
    }
  }
}
