# JogDeck: hardware guide for AI assistants

This file tells an AI assistant everything it needs to write a working Arduino program for **JogDeck**
(Lonely Binary, ESP32-S3 Blueprints No.03), and how to change its 3D-printed case. Read all of it before writing code. "JogDeck in short" is the short version that people paste into a
chat; "Details" after it says more about each part.

<!-- ai-prompt:start -->
## JogDeck in short

JogDeck is a shield for an **ESP32-S3 DevKitC N16R8** board (16 MB flash, 8 MB OPI PSRAM). It has:

- a **2.25 inch colour screen**, 284 x 76 pixels, landscape, RGB565 (ST7789, SPI)
- a **spring-return 3-way jog switch**: push UP, push DOWN, press IN. It springs back to the middle.
  It is **not a rotary encoder**: there are no steps or counts, only the three contacts.
- a **speaker output** (NS4168 I2S amplifier; the customer plugs in a small speaker)
- a **battery charger** with voltage measurement, and the **RGB LED** on the ESP32-S3 board
- no power switch: on battery, programs should go to sleep when idle

### Libraries (Arduino)

- **Lonely Binary JogDeck** (`#include <LonelyBinaryJogDeck.h>`): every part in one line. Not in the Library
  Manager: install it from GitHub (Code > Download ZIP of github.com/Lonely-Binary/LonelyBinaryJogDeck, then
  Sketch > Include Library > Add .ZIP Library).
- It needs **Lonely Binary Display** and **Lonely Binary GFX** (Library Manager, or the same ZIP way from
  github.com/Lonely-Binary/LonelyBinaryDisplay and .../LonelyBinaryGFX).
- Board package: **esp32 by Espressif Systems, version 3.x** (tested 3.3.12). Version 2.x does not work.
- Only if needed: ArduinoJson (JSON from web APIs), ESP8266Audio (MP3 streams).

### Board settings (Arduino IDE, Tools menu)

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (upload and Serial through the USB-C port marked UART) |
| USB Mode | Hardware CDC and JTAG. Use **USB-OTG (TinyUSB)** only for USB keyboard/mouse/media keys |

arduino-cli board name (FQBN):
`esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc`

### The API

```cpp
#include <LonelyBinaryJogDeck.h>

void setup() {
  Serial.begin(115200);
  JogDeck.begin();                      // first: screen (with a PSRAM frame buffer), wheel, pins
}

void loop() {
  JogEvent e = JogDeck.jog();           // call ONCE per loop and keep the result: each call uses the event up
  if (e == JOG_UP)     { /* pushed up (repeats while held) */ }
  if (e == JOG_DOWN)   { /* pushed down (repeats while held) */ }
  if (e == JOG_CENTER) { /* pressed in and let go */ }
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows); see rule 5 */ }

  JogDeck.display.fillScreen(LB_BLACK);  // draw into memory...
  JogDeck.display.setTextColor(LB_WHITE);
  JogDeck.display.setTextSize(2);        // 8x16 font: size 2 = 16x32 pixels per letter
  JogDeck.display.drawString("Hello", 10, 20);   // x, y = top-left of the text
  JogDeck.display.flush();               // ...then show it. Nothing appears without flush()
  delay(16);
}
```

- **Screen** `JogDeck.display` (284 x 76, origin top-left): `fillScreen(c)`, `drawPixel(x,y,c)`,
  `drawLine(x0,y0,x1,y1,c)`, `drawFastHLine(x,y,w,c)`, `drawFastVLine(x,y,h,c)`, `drawRect/fillRect(x,y,w,h,c)`,
  `drawRoundRect/fillRoundRect(x,y,w,h,r,c)`, `drawCircle/fillCircle(x,y,r,c)`,
  `drawTriangle/fillTriangle(x0,y0,x1,y1,x2,y2,c)`, `setTextColor(fg)` or `(fg,bg)`, `setTextSize(1..4)`,
  `setFont(&LB_Font5x8)` or `(&LB_Font8x16)` (the default), `drawString(text,x,y)` (returns the x after the text),
  `textWidth(text)`, `fontHeight()`, `drawRGB565(x,y,w,h,pixels)`, `width()`, `height()`, `flush()`.
  Colours are `LB_RGB(r,g,b)` or `LB_BLACK, LB_WHITE, LB_RED, LB_GREEN, LB_BLUE, LB_YELLOW, LB_CYAN, LB_MAGENTA,
  LB_ORANGE, LB_GRAY, LB_DARKGRAY, LB_LIGHTGRAY`. Text is ASCII only with these fonts.
- **Fast animation**: call `JogDeck.display.setSpiHz(40000000);` **before** `JogDeck.begin()`, then write pixels
  straight into `uint16_t *fb = JogDeck.display.framebuffer();` as `fb[y * 284 + x] = rgb565;` (plain RGB565,
  `((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)`), and `flush()` once per frame (about 60 fps is possible).
- **Wheel**: `JogDeck.held(JOG_UP / JOG_DOWN / JOG_CENTER)` is true while it is held there (for "hold to keep
  doing"); it does not use up `jog()` events. `JogDeck.idle()` = milliseconds since the wheel was last touched.
- **Speaker** (plays in the background, never blocks): `JogDeck.speaker.volume(0..100)` (starts at 30),
  `JogDeck.speaker.tone(hz, ms)` (queued, up to 32; hz 0 = a rest, so several calls make a melody),
  `JogDeck.speaker.playWav(array, sizeof(array))` (16-bit PCM WAV), `playing()`, `wait()`, `stop()`.
  Never call `tone()` on every loop: only when something happens.
- **Lights**: `JogDeck.brightness(0..100)` (screen backlight), `JogDeck.rgb(r, g, b)` (RGB LED, 0..255 each;
  keep it low, e.g. 0..60, it is bright).
- **Battery**: `JogDeck.batteryVolts()`, `JogDeck.batteryPercent()`, `JogDeck.charging()`. Without a battery
  these values are meaningless.
- **Sleep**: `JogDeck.sleep()` or `JogDeck.sleep(seconds)`: deep sleep; pressing IN or pushing UP wakes it
  (DOWN cannot). Waking **restarts the sketch from setup()**; keep values in `RTC_DATA_ATTR` variables or
  `Preferences`. `JogDeck.wokeBy()` says why: `WOKE_NOT`, `WOKE_UP`, `WOKE_CENTER`, `WOKE_TIMER`.
  Typical: `if (JogDeck.idle() > 120000) JogDeck.sleep();`
- **Power off**: `JogDeck.powerOff()` (a goodbye, then off until IN is pressed, which restarts the sketch;
  UP does not wake it) or `JogDeck.autoOff(minutes)` once in `setup()` (off after that long untouched).

### Wi-Fi: always through JogDeckSettings

Never put a Wi-Fi name or password (or an API key) in the code. Use the settings page that comes with the library:

```cpp
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>

JogDeckSettings settings("Weather");                        // the page title
void setup() {
  JogDeck.begin();
  settings.text("city", "City", "Sydney", "Which city");    // fields: before begin()
  settings.number("every", "Update every (minutes)", 15, 5, 120);
  settings.begin();   // joins saved Wi-Fi (up to 10 s); if none, opens the "JogDeck-XXXX" setup network
                      // and shows a QR code on the screen to scan with a phone
}
void loop() {
  settings.loop();                                          // every loop, never blocks
  if (settings.setupOpen() || !settings.online()) {         // waiting for Wi-Fi: show the QR code screen
    if (settings.screenChanged()) settings.drawScreen();
    return;
  }
  if (settings.changed()) { /* the page saved new values: settings.get("city"), settings.getInt("every") */ }
}
```

Fields: `text(key,label,default,help)`, `secret(key,label,help)` (passwords, API keys),
`number(key,label,default,min,max,help)`, `toggle(key,label,default,help)`, `choice(key,label,"A|B|C",defaultIndex,help)`,
`list(key,label,"line1\nline2",help)`. Read with `get(key)` (String), `getInt(key)`, `getBool(key)`, `lines(key)`,
`line(key,i)`. Keys: up to 15 letters, digits or `_`. A menu item "Settings" should call `settings.showAddress();`
(shows the page address and QR code until the wheel moves). Programs that need no Wi-Fi do not use this at all.

### Rules for the program you write

1. Use the LonelyBinaryJogDeck library for every part. Never write your own screen driver, pin code, I2S setup or
   button debouncing, and do not use Adafruit_GFX, TFT_eSPI or LovyanGFX for this screen.
2. Give one complete sketch that compiles as it is (all `#include`s, no "..." gaps), in one `.ino` file unless
   it is really big. Say which libraries it needs. `drawString()` and `textWidth()` take a `const char*`:
   pass `myString.c_str()` or a `char` buffer filled with `snprintf`. Give your own enums and constants
   distinct names (`ST_WAIT`, `RES_EARLY`): short ones like `R_OK`, `OK`, `IDLE` or `DEFAULT` already exist
   in the ESP32 core and break the build.
3. `loop()` must never wait: no long `delay()`, no `while` loops waiting for the wheel. Use `millis()` timers and
   a small state machine. Call `JogDeck.jog()` exactly once per loop.
4. Design for 284 x 76: one line of big text, or two or three lines of small text. Measure with `textWidth()`.
5. Use all three wheel actions sensibly: UP/DOWN to change or move, press to choose or start, hold for a menu or
   back. Say in the answer what each one does. With JogDeckSettings or JogDeckApps in the program, holding IN for
   3 s opens the library's settings menu (Wi-Fi, settings, Apps) and `JOG_HOLD` comes when the wheel is let go;
   the menu draws over the program and puts its screen back by itself, so add no code for it and no 3 s hold of
   your own.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
<!-- ai-prompt:end -->

## Details

### The board and its two USB ports

The ESP32-S3 DevKitC has two USB-C ports. **UART** goes through a WCH CH34x USB-serial chip (the port shows up as
`/dev/cu.wchusbserial*` or `/dev/cu.usbserial-*` on a Mac, `COMx` "USB-SERIAL CH340/CH343" on Windows,
`/dev/ttyUSB*` or `/dev/ttyACM*` on Linux). **USB** is the ESP32-S3's own USB. Use **UART** for uploading and
`Serial`, with USB CDC On Boot **Disabled**. If you use the **USB** port instead, set USB CDC On Boot
**Enabled**, or `Serial` prints nothing.

Before power is applied the board must sit the right way: its USB-C ports at the end **away from the wheel**, every
pin in its own socket. Wrong, it can burn. Picture:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/blob/main/docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way

### Board settings, and when they change

| arduino-cli option | IDE menu value | Notes |
|---|---|---|
| `FlashSize=16M` | 16MB (128Mb) | |
| `PSRAM=opi` | OPI PSRAM | the frame buffer lives in PSRAM: without it nothing is drawn |
| `PartitionScheme=app3M_fat9M_16MB` | 16M Flash (3MB APP/9.9MB FATFS) | 3 MB program, 9.9 MB files partition named `ffat` |
| `CDCOnBoot=default` | Disabled | `cdc` (Enabled) only when using the port marked USB |
| `USBMode=hwcdc` | Hardware CDC and JTAG | `default` = USB-OTG (TinyUSB): needed for USB HID (keyboard, mouse, consumer/media keys, `USB.h`, `USBHIDKeyboard.h`, `USBHIDConsumerControl.h`). With TinyUSB, upload through the UART port |

### Pins (the library already knows them; for reference only)

| Part | GPIO |
|---|---|
| Screen SPI | SCLK 12, MOSI 11, CS 10, DC 9, RST 13 |
| Screen backlight | 8 (on when LOW) |
| Jog switch | UP 1, DOWN 42, CENTER 2 (HIGH when active, pull-downs on the board) |
| Speaker I2S | DIN 41, BCLK 40, LRCLK 39 |
| Battery voltage | 6 (half the battery voltage) |
| Charging | 14 (LOW while charging) |
| RGB LED (WS2812 on the ESP32-S3 board) | 48 |
| Free for your own parts | 4, 5, 7, 15, 16, 17, 18, 21, 38, 47 (35, 36, 37 belong to the PSRAM) |

### Screen

- `JogDeck.begin()` starts the screen in landscape (rotation 1: 284 wide, 76 tall). `JogDeck.begin(3)` turns the
  picture round for holding the board the other way. `JogDeck.display` is an `LB_Display` from Lonely Binary
  Display; all drawing goes into a full-screen frame buffer in PSRAM and appears on `flush()`, so there is no
  flicker if you redraw everything each frame.
- `drawString(text, x, y)`: (x, y) is the top-left corner of the text. `LB_Font8x16` (default) is 8 x 16 pixels
  per character at size 1; `LB_Font5x8` is small. `setTextSize(n)` scales by whole numbers (size 4 = 64 px tall,
  the most that fits). `setTextColor(fg, bg)` also fills the box behind each letter. `textWidth(text)` and
  `fontHeight()` measure (they include the text size). Centre text with
  `x = (284 - JogDeck.display.textWidth(t)) / 2`.
- `setSpiHz(hz)` must come **before** `JogDeck.begin()`. The default is 8 MHz (a full frame takes about 45 ms);
  the projects use 40 MHz (about 9 ms a frame).
- `framebuffer()` returns `uint16_t*`, 284 x 76, row-major, `fb[y * 284 + x]`, plain RGB565 in CPU byte order. Use
  it for sprites, scrolling and effects; call `flush()` after. Pictures are usually stored as `const uint16_t`
  RGB565 arrays in a header, made from PNGs by a Python script (see the projects' `tools/make_assets.py`), and
  drawn with `drawRGB565(x, y, w, h, data)` or copied into the frame buffer (skip a key colour for transparency).
- `JogDeck.display.drawJpg(data, len, x, y)` draws a baseline JPEG from memory.
- LVGL 9 also works: `#include <LonelyBinaryJogDeckLVGL.h>`, `JogDeckLVGL.begin()` after `JogDeck.begin()`,
  `JogDeckLVGL.loop()` every loop (needs the Lonely Binary LVGL library). UP/DOWN move between widgets, press clicks.
  For most programs plain drawing is simpler and faster.

### Jog switch

`JogDeck.jog()` never waits and returns one event per call:

| Event | When |
|---|---|
| `JOG_UP`, `JOG_DOWN` | pushed. While held: again after 400 ms, then every 120 ms |
| `JOG_CENTER` | pressed in and let go before 600 ms |
| `JOG_HOLD` | pressed in for 600 ms (once; the release after it gives no `JOG_CENTER`). With the settings menu (below): when it is let go, between 0.6 and 3 s |
| `JOG_NONE` | nothing new |

Debounced (20 ms). After `begin()` (and after waking) the wheel is ignored until it has been let go once, so the
press that woke the board is not taken as a command. `held(JOG_UP / JOG_DOWN / JOG_CENTER)` is the debounced
"is it held right now", for continuous actions (reeling in, fast scrolling, charging a shot); it works alongside
`jog()`. `idle()` is milliseconds since any contact was touched; `stayAwake()` restarts that count (e.g. while
music plays). For a quick "press to confirm, hold for menu" use `JOG_CENTER` and `JOG_HOLD`; for a held-down
action use `held(JOG_CENTER)`.

**Settings menu.** In a program with `JogDeckSettings` or `JogDeckApps`, holding IN for 3 s opens the library's
settings menu: from 0.6 s a ring fills on the right of the screen; let go before it is full and the program gets
`JOG_HOLD` (so `JOG_HOLD` comes on release there). The menu has Wi-Fi (switch, join nearby, type a password with
the wheel, forget), Brightness / Volume / Time zone when the program has fields with the key `bright`, `volume`,
`tz` or `zone`, the program's own settings (number, toggle, choice and time are set on JogDeck; the other kinds
show the page's QR code), Apps, About, Power off and Reset. While it is open `jog()` does not return; when it closes the
program's screen, font and text colours are put back and `settings.changed()` / `onChange` report what was
saved. So a program needs no code for it. `settings.openMenu()` opens it from a menu item;
`JogDeck.menuPause()` / `menuResume()` keep a long press for the program (a game); `JogDeck.menuClosed()` is true
once after it closed. On Serial, `~menu` opens it and `~u` `~d` `~c` `~h` move the wheel (for testing);
`~off` powers off.

### Speaker

`JogDeck.speaker` is a queue played by a background task: `tone(hz, ms)` and `playWav(...)` return at once.
`tone()` returns false when 32 sounds are already waiting. `playWav(LittleFS, "/a.wav")` plays a file,
`playWav(array, bytes)` an array that must stay in memory (`const uint8_t` in flash is fine). WAVs: 16-bit PCM, mono
or stereo, 8000 to 48000 Hz. `write(samples, count, rate)` plays raw 16-bit mono samples and waits.
`stop()` silences at once and empties the queue; `wait()` blocks until quiet (avoid in `loop()`);
`end()` frees the I2S pins. Volume 30 (the default) is loud enough on a small speaker; small speakers distort above 60.

### Lights, battery and sleep

- `brightness(percent)` dims the screen backlight; `brightness(0)` switches it off.
- `rgb(r, g, b)` sets the WS2812 LED on GPIO48; `rgb(0, 0, 0)` is off. Low values (10 to 60) are plenty.
- `batteryVolts()` (about 3.3 to 4.2 V on a battery), `batteryPercent()` (a rough guess), `charging()`. With USB and no
  battery the numbers jump about.
- `sleep(seconds = 0)` switches everything off and enters deep sleep. Wake: press IN or push UP, or the timer. The
  sketch restarts at `setup()`; `JogDeck.wokeBy()` and `JogDeck.sleptSeconds()` tell what happened. Use
  `RTC_DATA_ATTR int x;` for values that survive sleep, `Preferences` for values that survive power-off.
  The board has no power switch, so a program meant for battery use should sleep after 1 to 5 idle minutes.
- `powerOff()` is the "switch off": a short goodbye on the screen, the light fades, sound, LED, Wi-Fi and the
  screen go off, it waits until the wheel is let go, then deep sleep until IN is pressed (UP and DOWN do not wake
  it). The press restarts the sketch; `JogDeck.wokeFromPowerOff()` is then true. It does not return.
  `autoOff(minutes)` powers off after that many minutes without a touch (checked in `jog()`; 0, the default, never);
  `onPowerOff(fn)` runs `fn` first (save state there). Programs with the settings menu have it as "Power off".
  The speaker is silenced first, even if a task keeps calling `speaker.write()` (`speaker.silence()`).
- Plugging in a charger while it is off or asleep shows the library's charging view (not the program): a
  battery filling, the RGB light breathing; a press IN starts the program. A program needs no code for it.
- The press that wakes the board (from `sleep()` or `powerOff()`) is ignored by `jog()` and `held()` until it is
  let go.

### JogDeckSettings: Wi-Fi and the settings page

`#include <JogDeckSettings.h>` (part of the JogDeck library). One `JogDeckSettings settings("Name");` per program.
Declare fields in `setup()` before `begin()` (or `load()`), at most 16.

| Field | Call |
|---|---|
| one line of text | `text(key, label, default, help)` |
| password or API key (never shown again) | `secret(key, label, help)` |
| whole number | `number(key, label, default, min, max, help)` |
| on/off | `toggle(key, label, default, help)` |
| one of a list | `choice(key, label, "A|B|C", defaultIndex, help)` |
| many lines | `list(key, label, "a\nb", help)`; lines like `"BBC | http://..."` split with `line(key, i, part)` |
| uploaded files | `files(key, label, "/folder", ".png,.wav", help)`; read with `fileCount(key)`, `file(key, i)`, `settings.files().open(path)` |
| editable table | `rows(key, label, "symbol:upper:7|on:toggle", default, maxRows, help)`, `rowOn(key, i)` |

- `begin()` loads the values and joins a saved Wi-Fi (waits up to 10 s). None saved or none reachable: it opens the
  open setup network **JogDeck-XXXX** with a captive page; `drawScreen()` shows a QR code to join it from a phone.
  On the home Wi-Fi the page is at `http://jogdeck.local` and at the IP address (`settings.address()`).
- `load()` instead of `begin()`: values only, no Wi-Fi (for offline programs); `openSetup()` later opens the page.
- `loop()` every loop. `changed()` is true once after the page saved; or `onChange(fn)`.
- `online()`, `setupOpen()`, `wifiName()`, `address()`, `apName()`, `end()` (Wi-Fi off), `forgetWifi()`.
- `showAddress()`: a whole "Settings" menu item in one call (shows the address and QR code until the wheel moves).
  `openMenu()`: the settings menu on JogDeck (also opened by holding the wheel IN for 3 s, see Jog switch).
- `screenChanged()` / `drawScreen()`: the ready-made setup screen; or `drawQr(x, y)` and `message(1..3)` to draw
  your own.
- Holding the wheel IN while JogDeck starts also opens setup. Up to 5 Wi-Fi networks are kept and shared by all
  programs, so the customer types the Wi-Fi only once.
- Build flags `-DWIFI_SSID=\"name\" -DWIFI_PASSWORD=\"pass\"` add a network for testing; never write them into
  the sketch.
- For the time: after `online()`, `configTzTime("AEST-10AEDT,M10.1.0,M4.1.0/3", "pool.ntp.org");` then
  `getLocalTime(&tm)`. For HTTPS APIs: `NetworkClientSecure` with `setInsecure()` and `HTTPClient`, parse with
  ArduinoJson 7 (`JsonDocument doc; deserializeJson(doc, http.getStream());`). Do network calls at most every
  few minutes, and not while an animation must stay smooth.

### Files

The files partition is labelled `ffat`. JogDeckSettings formats it as LittleFS the first time a `files()` field is
used, so use LittleFS on it too: `LittleFS.begin(true, "/littlefs", 10, "ffat")`. Do not also use FFat.

### Flashing

- **Arduino IDE 2**: install the libraries and the esp32 package, choose the board settings above, plug a USB-C
  cable into the port marked **UART**, pick the port (Tools > Port), click Upload.
- **arduino-cli**:
  `arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc <sketch folder>`
- **Upload does not start**: hold BOOT, tap RESET, let go of BOOT, upload again, then press RESET once.
- **Screen stays dark**: the ESP32-S3 board is the wrong way round or shifted by one pin; or PSRAM is not set to OPI.
- **Serial Monitor empty**: 115200 baud, and USB CDC On Boot must match the port (Disabled for UART).
- **No sound**: a speaker must be plugged into the SPEAKER connector.
- No-install path for the ready-made projects: https://lonely-binary.github.io/ESP32-S3-JogDeck/ (Chrome or Edge).

### Installing everything from zero

When the person has never used Arduino, walk them through it one step at a time and wait for them to confirm each:

1. Arduino IDE 2 from https://www.arduino.cc/en/software (Windows installer, macOS .dmg, Linux AppImage; on Linux add
   the user to the `dialout` group, or `uucp` on Arch, then log out and in).
2. Boards Manager: search `esp32`, install **esp32 by Espressif Systems** 3.x (3.3.12 is tested). It is large.
3. Libraries: Library Manager **Lonely Binary Display** (accept **Lonely Binary GFX** with it). Then the JogDeck
   library: on github.com/Lonely-Binary/LonelyBinaryJogDeck click Code > Download ZIP, and in the IDE
   Sketch > Include Library > Add .ZIP Library. If a project needs them: **ArduinoJson**, **ESP8266Audio**.
4. USB driver for the UART port (WCH CH34x): Windows usually installs it by itself; if no COM port appears,
   install WCH's CH343 / CH341 driver from wch-ic.com. macOS 11+ and Linux have it built in (on a Mac the port is
   `/dev/cu.usbserial-*` or, with WCH's own driver, `/dev/cu.wchusbserial*`). Use a data cable, not a charge-only one.
5. Check the ESP32-S3 board sits right (USB-C ports away from the wheel, no pin shifted), then plug the cable into
   the port marked UART.
6. Tools: the board settings above, and the new port.
7. First upload: File > Examples > Lonely Binary JogDeck > 01_Hello. Upload, and the screen shows it.

### Worked examples

Complete programs in https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples :

| Example | Shows how to |
|---|---|
| `01_Basics/*` | each part on its own, without the library |
| `02_LVGL/WidgetGallery` | LVGL widgets driven by the wheel |
| `03_Projects/Timer` | the smallest project: one file, `jog()` state machine, `tone()` alarm, RGB LED |
| `03_Projects/Fishing` | a game: frame buffer sprites at 60 fps, `held()` for reeling, `Preferences` scores |
| `03_Projects/Blocks` | a falling-block game turned sideways, menus, sound effects |
| `03_Projects/LuckyReels` | a slot machine: reel animation, synthesized sound, saved stars |
| `03_Projects/Oracle` | three modes in one program, card art from PNGs |
| `03_Projects/FlipClock` | NTP time and time zones, JogDeckSettings, flap animation |
| `03_Projects/Focus` | a pomodoro timer, settings page, sleep between sessions |
| `03_Projects/Weather` | HTTPS + ArduinoJson (Open-Meteo), settings for cities |
| `03_Projects/Ticker` | prices from web APIs, `rows()` settings, several Wi-Fi networks |
| `03_Projects/RateDesk` | ten years of exchange rates cached in flash, range and percentile, alerts |
| `03_Projects/FitBuddy` | daily records in `Preferences`, a CSV log on the settings page, interval timer, reminders in set hours, fonts baked from the design with Chrome |
| `03_Projects/LaunchTracker` | a rate-limited web API (15 requests an hour) with a request budget, saved lists, alerts at set times, a full-screen countdown and liftoff, a QR code for a link |
| `03_Projects/SkySpotter` | live positions from a web API with a daily request budget spread over the day, dead reckoning between answers, an aircraft type table, shapes turned to any heading, daily statistics saved to LittleFS, alerts |
| `03_Projects/SpaceNow` | orbits worked out on the board (SGP4 from TLEs) and visible passes over the user's place, the Sun, Moon and planets computed offline, several web APIs on their own schedules in a background task, pass and aurora alerts |
| `03_Projects/NetScope` | twelve network tools in one program: Wi-Fi and Bluetooth scans, an ARP sweep of the own subnet with makers from the OUI list, pings and outage log in background tasks, port check, tracker check, a Wi-Fi QR code |
| `03_Projects/Cosmos` | a planetarium worked out offline: planets from JPL elements, the Sun and Moon from Meeus, 1,630 stars and own constellation figures, a sky panorama for the user's place, a 3D solar-system clock (perspective projection, mipmapped sprites at 30 fps), eclipses and meteor showers with reminders, WAV chimes made at start-up |
| `03_Projects/Memento` | a life clock: weeks lived drawn as a grid, life expectancy by country (World Bank, CC BY 4.0) with the years ahead from a Gompertz curve, a large library of lines in plain text files turned into a header by a script and chosen by the moment (night, weekend, Mother's Day, a low evening) without repeats, a morning question, an evening mood map in `Preferences`, sunrise and sunset, gentle mode |
| `03_Projects/MacDeck` | a companion for a Mac app (JogDeck Helper, Swift, in `mac/JogDeckHelper`): a TCP server found by Bonjour (`_macdeck._tcp`), pairing by X25519 with a 4-digit code on both screens, HMAC-signed lines (PROTOCOL.md), live stats with a minute of history, Mac actions from the wheel, alerts, a glow layer blurred under bright parts (VFD look) |
| `03_Projects/Radio` | MP3 streams with ESP8266Audio through the speaker |
| `03_Projects/AgentLight` | a status light for Claude Code and Codex: a small HTTP server (port 8080) for JSON events, hook script for the computer |
| `03_Projects/LightPainter` | uploaded pictures (`files()`), LittleFS, JPEG/PNG decoding |
| `03_Projects/Control` | USB HID (TinyUSB, `USBMode=default`) and Bluetooth HID |

Each project folder has a README with its controls and a "Change it with AI" prompt that says which file holds what.
Each project has a version, `#define APP_VERSION "1.2.0"` near the top of its `.ino`, and a `CHANGELOG.md`. When you change a project, raise the version (a new feature raises the middle number, a fix the last one) and add a line at the top of `CHANGELOG.md` saying what changed, in plain words.

Every project also calls `JogDeckApps.begin(...)` right after `JogDeck.begin()` (`#include <JogDeckApps.h>`): `JogDeckApps.begin(settings)` when it has a `JogDeckSettings` page, otherwise `JogDeckApps.begin("FolderName", APP_VERSION)`. Then holding the wheel UP at power-on opens the Apps screen, which updates the program or installs another JogDeck project over Wi-Fi. Keep that line in programs you write, so the board can always be updated without a computer.

### Changing the 3D-printed case

The case is made by FreeCAD scripts, so a change means editing a parameter and running a script, never editing
an STL. Files: https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/case (README explains the versions).

- One **front shell** fits every version. Only the **back** changes: desk stand (with a separate stand), wedge,
  laptop hook, monitor hook; each **standard** (no battery) or **large** (10 mm deeper, room for a battery).
  There is also a **radio**: a body with a speaker and battery box underneath plus a snap-in grille panel, and a
  **flat radio**: the same radio split front to back into two halves under 15 mm (its own front half, not the shared
  front shell) plus the same grille panel. The flat radio's halves are held by two M2 x 12 socket head screws in
  M2 x 4 x 3.5 heat-set brass inserts; its snaps only line the halves up.
- STL names: `front`, `back-*` (the desk-stand back), `stand-*`, `wedge-*`, `laptop-*`, `monitor-*`, with `*` =
  `standard` or `large`; and `radio-body`, `radio-panel`, `radio-flat-front`, `radio-flat-back`.
- Scripts in `case/source/`, all parameters at the top of each file:
  - `build_case.py`: board size, clearances, walls, the stand. Shared by the other two.
  - `build_case_family.py`: front shell, stand and wedge backs. Writes `case/stl/*.stl` and `case/step/*.step`.
  - `build_screen_hook.py`: laptop and monitor backs. Run it after `build_case_family.py`.
  - `build_radio.py`: radio body and grille panel (`freecadcmd build_radio.py`).
  - `build_radio_flat.py`: the flat radio's two halves (screws, inserts, the marks and logo inside the back half);
    uses the grille panel from `build_radio.py` and the logo outline in `lonely-binary-lockup.svg` (the brand file:
    never redraw or edit the logo).
  - `build_screen_jig.py`: the screen-fitting jig (a tray that places the display on the screen board), not a case part.
- Run with FreeCAD 1.x from `case/source/`: `freecadcmd build_case_family.py` then `freecadcmd build_screen_hook.py`
  (on a Mac `freecadcmd` is `/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd`; on Windows
  `FreeCADCmd.exe` in FreeCAD's `bin` folder). Then open the new STL files in the slicer; the `.3mf` files in
  `case/print/` are not rebuilt.

| To change | Parameter | Now |
|---|---|---|
| battery space depth (large backs) | `EXTRA` in `build_case_family.py`: battery thickness + 1 mm (foam tape) | 10.0 mm (space about 10 mm high) |
| another screen-top thickness | `SCREENS` in `build_screen_hook.py`: add `thickness: leg length` (back leg: 15 mm for a laptop lid, 20 mm for a monitor) | `{6: 15.0, 19: 20.0}`; a new size is written as `jogdeck-case-screen<thickness>-standard/-large.stl` |
| snaps too tight / too loose | `SNAP_OUT` in `build_case_family.py`, 0.1 per step | 0.80 |
| snaps pull apart too easily | `SNAP_RET` in `build_case_family.py` (angle of the pull-out face) | 65 |
| stand angle | `TILT` in `build_case.py` | 25 degrees from vertical |
| board loose or tight in the case | `GAP` in `build_case.py`, 0.1 per step | 0.35 |
| wheel rubs | `GAP_WHEEL` in `build_case.py` | 0.60 |
| speaker slots | `SND_W`, `SND_P`, `SND_USB`, `SND_WHL` in `build_case_family.py` | 1.4 mm slots |
| radio speaker size | `SPK` in `build_radio.py` (length, height, thickness); also used by the flat radio | 30 x 20 x 7 mm |
| radio grille too tight / falls out | `BUMP` in `build_radio.py`, 0.1 per step | 0.5 |
| radio battery space | `IN_H` (box inside height) in `build_radio.py`; battery up to about 64 x 20 x 13 mm in the flat radio | 25.0 |
| flat radio brass insert hole | `INS_D` / `INS_L` in `build_radio_flat.py` | 3.2 / 5.0 mm (M2 x 4 x 3.5 insert) |
| flat radio snaps | `SNAP_OUT` / `SNAP_RET` in `build_radio_flat.py` (own values; the screws hold the halves) | 0.5 / 50 |

Battery space in the large backs: height = about `EXTRA`. Length and width are fixed by the board and cannot be
changed with a parameter: about 57 x 21 mm or 51 x 25.7 mm in the stand, laptop and monitor backs, only about
45 x 21 mm or 39 x 25.7 mm in the wedge (two braces). Check the battery's length and width against these first.
`EXTRA` changes all four large backs at once; the standard backs and the front do not change.

Rules for a case change:

- Do not change the front shell or the seam (`SEAM_*`, `LIP_*`, `SNAPS`) unless asked: every back must still fit
  every front, including fronts already printed.
- Change one thing at a time and keep the other parameters as they are.
- The parts print without supports on a Bambu Lab P1S (0.4 mm nozzle, PLA, 0.2 mm layers): keep overhangs at 45
  degrees or steeper and bridges under 10 mm. Do not turn supports on.
- Print orientation: the front screen side down, the stand back back side down, the wedge and hook backs standing
  on the wheel end, the radio body back side down and its grille panel face down, the flat radio's front half
  screen side down and its back half back side down. Do not auto-orient.
- When the person cannot run FreeCAD (a chat without file access), tell them exactly which line to change, the new
  value and the two commands to run, and say the change has not been printed.
- A snap or fit change is a guess until it is printed: suggest printing only the front shell and the back first.

### Example requests

- **Start from zero**: I have never used Arduino. Help me set up my computer for JogDeck, one step at a time: ask me which operating system I use (Windows, macOS or Linux), then walk me through installing Arduino IDE 2, the esp32 board package, the libraries and the USB driver, plugging in the board safely, choosing the board settings and the port, and uploading a first example. After each step, wait until I tell you it worked before you give me the next one.
- **Snake**: Make a snake game. UP turns the snake left, DOWN turns it right, press to pause, hold to restart. Beep when it eats, play a short tune at game over, and keep the best score after power-off.
- **Dice**: Make a dice roller. Press to roll two dice with a short rattling sound and a tumbling animation. UP and DOWN choose 1 to 4 dice. Sleep after 2 minutes without use.
- **My city's temperature**: Show the temperature and the weather in my city in big numbers, updated every 15 minutes from Open-Meteo. Let me type the city and my Wi-Fi on the phone settings page, not in the code.
- **Countdown timer**: Make a countdown timer. UP and DOWN set the minutes, press to start or pause, hold to reset. When it ends, beep and flash the RGB light red until I press.
- **Reaction game**: Make a reaction-time game. After a random wait the screen turns green; press as fast as you can. Show the time in milliseconds and the best of the day, and flash the LED red if I press too early.
- **Case for my battery**: My battery is 55 x 20 x 14 mm. Make the large back of the JogDeck case for the desk stand deep enough for it, keep the front shell as it is, and tell me which STL files to print.
