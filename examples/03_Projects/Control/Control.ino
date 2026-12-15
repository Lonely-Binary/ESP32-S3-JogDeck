// Control - a volume knob, media keys, scroll wheel and slide clicker for your computer
// Plugs in by USB or pairs by Bluetooth; nothing to install on the computer.
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../../01_Basics/README.md, with ONE change in Tools:
//     USB Mode: USB-OTG (TinyUSB)        (USB CDC On Boot: Disabled)
// Library: Lonely Binary JogDeck
// Flash options: USBMode=default
//
// BLUETOOTH FIRST. It starts as a Bluetooth keyboard called "JogDeck" (also
// on battery). The first time, add it in the computer's Bluetooth settings;
// after that it finds the same computer again by itself, after sleep too.
// On battery it sleeps when left alone (5 minutes, set on the settings page);
// push the wheel UP or press it to wake it, and it reconnects in a second or two.
//
// OR A CABLE. The ESP32-S3 board has two USB-C ports:
//     UART   uploads and Serial Monitor, as always
//     USB    to a computer: it is then a USB keyboard, mouse and media keys,
//            and USB wins over Bluetooth while it is plugged in.
//
//   UP / DOWN   the mode's action; hold to repeat
//   press in    the mode's key
//   hold        choose a mode: UP / DOWN to pick, press to choose
//               the last card, APPS: update this program, or install another
//               JogDeck project, over Wi-Fi (hold to come back)
//               hold again there: the settings page (a QR code to scan);
//               press to close it
//
//   mode       UP            DOWN           press
//   VOLUME     louder        quieter        mute
//   MEDIA      next track    last track     play / pause
//   SCROLL     scroll up     scroll down    back to the top (Home key)
//   TIMELINE   right arrow   left arrow     space (play / pause)
//   SLIDES     right arrow   left arrow     B (black screen in Keynote and PowerPoint)
//
// It only sends keys and never hears back, so it shows what it did, not the
// volume or the song.

#define APP_VERSION "1.3.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <JogDeckSettings.h>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "USBHIDMouse.h"
#include "ui.h"
#include "ble_hid.h"

#if ARDUINO_USB_MODE
#error "Tools > USB Mode must be USB-OTG (TinyUSB) for the computer to see JogDeck as a keyboard"
#endif

#define SPI_HZ          40000000   // the screen's clock; 8 MHz also works, at a third of the frame rate
#define STANDBY_AFTER   30000      // ms without a touch before the screen dims
#define PICKER_TIMEOUT  8000       // ms before the mode picker gives up
#define CPU_MHZ         80         // plenty for this, and easier on the battery than 240
#define BRIGHT          100
#define DIM             6

USBHIDKeyboard        Keyboard;
USBHIDConsumerControl Media;
USBHIDMouse           Mouse;
Preferences           prefs;
JogDeckSettings       settings("Control", APP_VERSION);

// Set on the settings page; these are the first values
int     scrollStep = 2;            // mouse-wheel notches for each push in SCROLL
bool    clickSound = false;        // a tiny tick from the speaker on each push
bool    useBluetooth = true;       // a Bluetooth keyboard when USB is not in use
uint32_t sleepAfter = 5 * 60000;   // on battery, deep sleep after this long untouched
uint8_t blankKey = 0x05;           // SLIDES press: B (black screen)
const uint8_t BLANK_KEYS[] = {0x05, 0x1A, 0x29};   // B, W, Escape

void applySettings() {
  scrollStep = settings.getInt("scroll");
  clickSound = settings.getBool("sound");
  useBluetooth = settings.getBool("bluetooth");
  blankKey = BLANK_KEYS[settings.getInt("blank") % 3];
  sleepAfter = settings.getInt("sleep") * 60000UL;
  if (settings.getBool("forget")) {     // pair a new computer: forget the old ones, start again
    settings.set("forget", 0L);
    bleForget();
    ESP.restart();
  }
}

// Deep sleep: Bluetooth and screen off. UP or press wakes it; it starts again
// from setup() and the paired computer reconnects by itself.
void goToSleep(uint32_t wakeAfterSeconds = 0) {
  Serial.println("Control: sleeping");
  JogDeck.rgb(0, 0, 0);
  settings.end();
  JogDeck.sleep(wakeAfterSeconds);
}

UiState  ui;
bool     redraw = true, moving = false;
uint32_t lastFrame = 0, lastBattery = 0, rgbOffAt = 0;
bool     lowShown = false, appsWanted = false;
Screen   beforeLow = S_MODE;

volatile bool usbMounted = false;   // set by the USB events

// The mode's colour, for the light on the back of the board
const uint32_t GLOW[MODE_COUNT] = {0xFF5B2E, 0x8B6CFF, 0x2EC4FF, 0xFFC22E, 0x3EDB8A};

void usbEvent(void *, esp_event_base_t base, int32_t id, void *) {
  if (base != ARDUINO_USB_EVENTS) return;
  if (id == ARDUINO_USB_STARTED_EVENT) usbMounted = true;
  if (id == ARDUINO_USB_STOPPED_EVENT) usbMounted = false;
}

// ── Sending keys, over USB if a computer is plugged in, else Bluetooth ──────
void mediaKey(uint16_t key) {
  if (ui.link == L_BLE) { bleMedia(key); return; }
  Media.press(key);
  Media.release();
}

// HID keyboard usage, as in ble_hid.h; the USB library wants its own key codes
void key(uint8_t usage) {
  if (ui.link == L_BLE) { bleKey(usage); return; }
  switch (usage) {
    case HID_KEY_RIGHT: Keyboard.write(KEY_RIGHT_ARROW); break;
    case HID_KEY_LEFT:  Keyboard.write(KEY_LEFT_ARROW); break;
    case HID_KEY_HOME:  Keyboard.write(KEY_HOME); break;
    case HID_KEY_SPACE: Keyboard.write(' '); break;
    case HID_KEY_B:     Keyboard.write('b'); break;
    case 0x1A:          Keyboard.write('w'); break;
    case 0x29:          Keyboard.write(KEY_ESC); break;
  }
}

void wheelNotches(int8_t n) {
  if (ui.link == L_BLE) bleWheel(n);
  else Mouse.move(0, 0, n);
}

void send(Act act) {
  switch (ui.mode) {
    case M_VOLUME:
      mediaKey(act == A_UP ? CONSUMER_CONTROL_VOLUME_INCREMENT
               : act == A_DOWN ? CONSUMER_CONTROL_VOLUME_DECREMENT : CONSUMER_CONTROL_MUTE);
      break;
    case M_MEDIA:
      mediaKey(act == A_UP ? CONSUMER_CONTROL_SCAN_NEXT
               : act == A_DOWN ? CONSUMER_CONTROL_SCAN_PREVIOUS : CONSUMER_CONTROL_PLAY_PAUSE);
      break;
    case M_SCROLL:
      if (act == A_PRESS) key(HID_KEY_HOME);
      else wheelNotches(act == A_UP ? scrollStep : -scrollStep);
      break;
    case M_TIMELINE:
      key(act == A_UP ? HID_KEY_RIGHT : act == A_DOWN ? HID_KEY_LEFT : HID_KEY_SPACE);
      break;
    case M_SLIDES:
      key(act == A_UP ? HID_KEY_RIGHT : act == A_DOWN ? HID_KEY_LEFT : blankKey);
      break;
  }
}

// ── What the wheel does ──────────────────────────────────────────────────────
void glow(uint32_t c, uint32_t ms) {
  JogDeck.rgb((c >> 16) / 6, ((c >> 8) & 0xFF) / 6, (c & 0xFF) / 6);
  rgbOffAt = millis() + ms;
}

void act(Act a) {
  uint32_t now = millis();
  bool again = a == ui.act && (a == A_UP || a == A_DOWN) && now - ui.lastActAt < 600;
  ui.streak = again ? ui.streak + 1 : 1;
  ui.actFrom = uiSlabLeft(ui, now);   // carry on from where the block is
  ui.act = a;
  ui.actAt = ui.lastActAt = now;
  ui.screen = S_MODE;
  if (a != A_ENTER) send(a);
  if (clickSound) JogDeck.speaker.tone(a == A_DOWN ? 1800 : 2400, 4);
  glow(GLOW[ui.mode], 160);
  redraw = true;
}

void show(Screen s) {
  ui.screen = s;
  ui.screenAt = millis();
  redraw = true;
}

// The screen to go back to after a message
Screen home() { return ui.link != L_NONE ? S_MODE : ui.bleMode ? S_PAIRING : S_OFFLINE; }

void openPicker() {
  ui.pick = ui.mode;
  ui.pickFrom = ui.pickTo = ui.mode;
  ui.pickAt = 0;
  show(S_PICKER);
}

void movePicker(int step) {
  uint32_t now = millis();
  ui.pickFrom = uiPickPos(ui, now);
  ui.pickTo += step;
  ui.pickAt = now;
  ui.pick = ((int)lroundf(ui.pickTo) % PICK_COUNT + PICK_COUNT) % PICK_COUNT;
  redraw = true;
}

void choose() {
  if (ui.pick == PICK_APPS) { appsWanted = true; return; }   // loop() opens the Apps screen
  ui.mode = ui.pick;
  prefs.putUChar("mode", ui.mode);
  show(home());
  if (ui.screen == S_MODE) {
    ui.act = A_NONE;
    act(A_ENTER);                       // the block settles in with a small bite
  }
}

void openSettings() {
  settings.openSetup();
  ui.setup1 = settings.message(1);
  ui.setup2 = settings.message(2);
  show(S_SETUP);
}

void closeSettings() {
  settings.closeSetup();
  settings.end();                       // Wi-Fi off again
  show(home());
}

void wheel(JogEvent e) {
  if (ui.screen == S_STANDBY) {         // the first touch only wakes it
    JogDeck.brightness(BRIGHT);
    show(home());
    return;
  }
  if (ui.screen == S_SETUP) {
    if (e == JOG_CENTER || e == JOG_HOLD) closeSettings();
    return;
  }
  if (ui.screen == S_PICKER) {
    if (e == JOG_UP) movePicker(1);
    else if (e == JOG_DOWN) movePicker(-1);
    else if (e == JOG_CENTER) choose();
    else if (e == JOG_HOLD) openSettings();         // hold again: the settings page
    return;
  }
  if (e == JOG_HOLD) { openPicker(); return; }
  if (ui.link == L_NONE) return;                    // nobody to send to
  if (e == JOG_UP) act(A_UP);
  else if (e == JOG_DOWN) act(A_DOWN);
  else if (e == JOG_CENTER) act(A_PRESS);
}

// ── Debug over the Serial Monitor (115200, the UART port) ───────────────────
//   u d c h   push the wheel up, down, press, hold
//   U D       hold UP or DOWN down (repeats) until the next key
//   1 - 5     go straight to a mode
//   L         pretend a computer is connected (to see the screens without one)
//   i         frame time, free memory, link, battery
//   F         forget the paired computers (restarts)
//   S         sleep for 8 s, to test waking and reconnecting
//   shot      the screen, as "SHOT 284 76", 43168 bytes of RGB565, then "END"
bool     fakeLink = false;
JogEvent simHeld = JOG_NONE;
uint32_t simNext = 0, frameUs = 0, frameMaxUs = 0;
String   cmd;

void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}

JogEvent fromSerial() {
  uint32_t now = millis();
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchUD12345LiFS", c)) {
      simHeld = JOG_NONE;
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'U': simHeld = JOG_UP;   simNext = now + 400; return JOG_UP;
        case 'D': simHeld = JOG_DOWN; simNext = now + 400; return JOG_DOWN;
        case 'L': fakeLink = !fakeLink; Serial.printf("fake link %s\n", fakeLink ? "on" : "off"); break;
        case 'F': Serial.println("forgetting paired computers"); bleForget(); ESP.restart(); break;
        case 'S': goToSleep(8); break;          // a test: wakes by itself after 8 s
        case 'i': Serial.printf("frame %lu us (max %lu), heap %u, psram %u, link %d, bonded %d, battery %d%%%s\n",
                                (unsigned long)frameUs, (unsigned long)frameMaxUs, ESP.getFreeHeap(),
                                ESP.getFreePsram(), ui.link, bleBonded(), ui.battery, ui.charging ? " charging" : "");
                  { char b[64]; bleStatus(b, sizeof b); Serial.println(b); }
                  frameMaxUs = 0; break;
        default:  ui.mode = c - '1'; ui.act = A_NONE; show(home()); break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      if (cmd == "shot") shot();
      cmd = "";
    } else if (cmd.length() < 16) {
      cmd += c;
    }
  }
  // a held key repeats like the real wheel: after 400 ms, then every 120 ms
  if (simHeld != JOG_NONE && (int32_t)(now - simNext) >= 0) {
    simNext = now + 120;
    return simHeld;
  }
  return JOG_NONE;
}

// APPS, the picker's last card: the library's Apps screen. It draws on the screen itself, and
// joins Wi-Fi while Bluetooth stays on (the ESP32-S3 shares the radio between them: a paired
// computer stays connected, or finds JogDeck again by itself). It comes back when the wheel is
// held, with Wi-Fi off again; an install restarts JogDeck instead.
void openApps() {
  appsWanted = false;
  simHeld = JOG_NONE;
  JogDeck.speaker.stop();
  JogDeck.rgb(0, 0, 0);
  rgbOffAt = 0;
  JogDeck.brightness(BRIGHT);
  setCpuFrequencyMhz(240);              // checking and writing a download goes faster
  JogDeckApps.open();
  setCpuFrequencyMhz(CPU_MHZ);
  JogDeck.stayAwake();                  // the standby and sleep timers start again from now
  ui.act = A_NONE;
  lastBattery = 0;                      // look at the battery and the pairing again straight away
  show(home());                         // and draw the whole screen again
  lastFrame = 0;
}

void readBattery() {
  int p = JogDeck.batteryPercent();
  bool c = JogDeck.charging();
  if (p != ui.battery || c != ui.charging) redraw = true;
  ui.battery = p;
  ui.charging = c;
  if (useBluetooth) bleBattery(p < 0 ? 0 : p > 100 ? 100 : p);
  if (p < 10 && !c && !lowShown && ui.screen != S_PICKER) {
    lowShown = true;
    beforeLow = ui.screen == S_STANDBY ? home() : ui.screen;
    JogDeck.brightness(BRIGHT);
    show(S_LOWBATT);
  }
  if (p > 15 || c) lowShown = false;
}

// ── Setup and loop ───────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  setCpuFrequencyMhz(CPU_MHZ);
  JogDeck.display.setSpiHz(SPI_HZ);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  JogDeck.brightness(BRIGHT);

  prefs.begin("control", false);
  settings.number("scroll", "Scroll per click (wheel notches)", 2, 1, 10);
  settings.choice("blank", "SLIDES press sends", "B - black screen|W - white screen|Esc - end the show", 0);
  settings.toggle("sound", "Click sound", false, "A tiny tick from the speaker on each push");
  settings.toggle("bluetooth", "Bluetooth", true,
                  "A Bluetooth keyboard called JogDeck when no USB computer is plugged in. Takes effect after a restart.");
  settings.number("sleep", "On battery, sleep after (minutes)", 5, 1, 60,
                  "Push the wheel UP or press it to wake it.");
  settings.toggle("forget", "Pair a new computer", false,
                  "Forget the computers it knows and wait for a new one. It restarts.");
  settings.load();                      // no Wi-Fi until you open the page
  applySettings();
  ui.mode = prefs.getUChar("mode", M_VOLUME) % MODE_COUNT;

  USB.onEvent(usbEvent);
  USB.productName("JogDeck");
  USB.manufacturerName("Lonely Binary");
  Keyboard.begin();
  Media.begin();
  Mouse.begin();
  USB.begin();
  ui.bleMode = useBluetooth;
  if (useBluetooth) bleBegin("JogDeck");

  ui.bonded = useBluetooth && bleBonded();
  readBattery();
  show(home());                         // PAIRING, or SEARCHING for the computer it knows
  Serial.printf("Control: started (%s), u d c h U D 1-5 L i F S shot in the Serial Monitor\n",
                JogDeck.wokeBy() == WOKE_NOT ? "power on" : "woke from sleep");
}

void loop() {
  uint32_t now = millis();

  // Plugged in, or not
  Link link = (usbMounted || fakeLink) ? L_USB : (useBluetooth && bleConnected()) ? L_BLE : L_NONE;
  if (link != ui.link) {
    ui.link = link;
    Serial.printf("Control: %s\n", link == L_USB ? "USB connected" : link == L_BLE ? "Bluetooth connected" : "no computer");
    if (ui.screen == S_STANDBY) JogDeck.brightness(BRIGHT);
    if (ui.screen != S_PICKER) show(link != L_NONE ? S_LINKED : home());
    redraw = true;
  }
  if (ui.screen == S_MODE && ui.link == L_NONE && ui.act == A_NONE) show(home());

  // The wheel
  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  // The settings page
  settings.loop();
  if (settings.changed()) applySettings();
  if (ui.screen == S_SETUP && settings.screenChanged()) {
    ui.setup1 = settings.message(1);
    ui.setup2 = settings.message(2);
    redraw = true;
  }

  if (e != JOG_NONE) {
    JogDeck.stayAwake();
    wheel(e);
  }
  if (appsWanted) { openApps(); return; }

  // Screens that end by themselves
  uint32_t t = now - ui.screenAt;
  if (ui.screen == S_LINKED && t > 1400) show(S_MODE);
  if (ui.screen == S_LOWBATT && t > 2500) show(beforeLow == S_LOWBATT ? home() : beforeLow);
  if (ui.screen == S_PICKER && JogDeck.idle() > PICKER_TIMEOUT) show(home());
  if ((ui.screen == S_MODE || ui.screen == S_OFFLINE || ui.screen == S_PAIRING) && JogDeck.idle() > STANDBY_AFTER) {
    ui.act = A_NONE;
    JogDeck.brightness(DIM);
    show(S_STANDBY);
  }
  if (ui.act != A_NONE && now - ui.lastActAt > 1600 && ui.screen == S_MODE) {
    ui.act = A_NONE;                    // back to the hint
    redraw = true;
  }

  if (rgbOffAt && (int32_t)(now - rgbOffAt) >= 0) { JogDeck.rgb(0, 0, 0); rgbOffAt = 0; }
  if (now - lastBattery > 5000) {
    lastBattery = now;
    readBattery();
    bool b = useBluetooth && bleBonded();
    if (b != ui.bonded) { ui.bonded = b; redraw = true; }
  }

  // On battery and left alone: sleep. Never while a USB computer or a charger is there.
  if (ui.link != L_USB && !ui.charging && ui.screen != S_SETUP && JogDeck.idle() > sleepAfter) goToSleep();

  // Draw when something changed, or while something moves (at most ~60 fps)
  uint32_t gap = ui.screen == S_PAIRING ? 50 : 16;   // the waiting screen breathes at 20 fps
  if ((redraw || moving) && now - lastFrame >= gap) {
    lastFrame = now;
    redraw = false;
    uint32_t t0 = micros();
    moving = uiRender(JogDeck.display.framebuffer(), ui, now);
    if (ui.screen == S_SETUP) settings.drawQr(209, 1, 74, LB_BLACK, LB_WHITE);
    JogDeck.display.flush();
    frameUs = micros() - t0;
    if (frameUs > frameMaxUs) frameMaxUs = frameUs;
  }
}
