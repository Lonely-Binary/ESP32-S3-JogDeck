<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/lockup-dark.svg">
    <img src="docs/images/lockup-light.svg" alt="Lonely Binary" height="40">
  </picture>
</p>

<h1 align="center">JogDeck</h1>

<p align="center"><b>One long screen. One jog wheel. Twelve little machines.</b><br>
A 2.25″ screen, a wheel and a speaker for the ESP32-S3: turn it into a clock, a slot machine, a radio, a game, in one click.</p>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><img src="docs/images/loops/hero.gif" alt="JogDeck in its case, the screen playing FlipClock, LuckyReels and Fishing" width="760"></a></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#projects">Projects</a> &nbsp;·&nbsp;
  <a href="#build-your-own-idea-with-ai">Build with AI</a> &nbsp;·&nbsp;
  <a href="examples/01_Basics/README.md">Getting started</a> &nbsp;·&nbsp;
  <a href="docs/hardware.md">Hardware</a> &nbsp;·&nbsp;
  <a href="https://github.com/Lonely-Binary/LonelyBinaryJogDeck">Library</a>
</p>

<!-- ai-box:start -->
## Build your own idea with AI

Say what you want in plain words and let ChatGPT, Gemini or any other AI write the program.
Open an idea below and click the **copy button** at the top right of its box: it copies the idea
**and the JogDeck guide** the AI needs. Paste that into the chat. Coding assistants such as Codex,
Cursor or Copilot read [AGENTS.md](AGENTS.md) by themselves.

<details>
<summary><b>Start from zero (new to Arduino? start here)</b></summary>

Nothing to install at all: the ready-made projects install straight from
[your browser](https://lonely-binary.github.io/ESP32-S3-JogDeck/).

````text
Help me make a program for my JogDeck.

## My request

I have never used Arduino. Help me set up my computer for JogDeck, one step at a time: ask me which operating system I use (Windows, macOS or Linux), then walk me through installing Arduino IDE 2, the esp32 board package, the libraries and the USB driver, plugging in the board safely, choosing the board settings and the port, and uploading a first example. After each step, wait until I tell you it worked before you give me the next one.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>Snake</b></summary>

````text
Help me make a program for my JogDeck.

## My request

Make a snake game. UP turns the snake left, DOWN turns it right, press to pause, hold to restart. Beep when it eats, play a short tune at game over, and keep the best score after power-off.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>Dice</b></summary>

````text
Help me make a program for my JogDeck.

## My request

Make a dice roller. Press to roll two dice with a short rattling sound and a tumbling animation. UP and DOWN choose 1 to 4 dice. Sleep after 2 minutes without use.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>My city's temperature</b></summary>

````text
Help me make a program for my JogDeck.

## My request

Show the temperature and the weather in my city in big numbers, updated every 15 minutes from Open-Meteo. Let me type the city and my Wi-Fi on the phone settings page, not in the code.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>Countdown timer</b></summary>

````text
Help me make a program for my JogDeck.

## My request

Make a countdown timer. UP and DOWN set the minutes, press to start or pause, hold to reset. When it ends, beep and flash the RGB light red until I press.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>Reaction game</b></summary>

````text
Help me make a program for my JogDeck.

## My request

Make a reaction-time game. After a random wait the screen turns green; press as fast as you can. Show the time in milliseconds and the best of the day, and flash the LED red if I press too early.

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<details>
<summary><b>Your own idea: change the first lines to your idea</b></summary>

````text
Help me make a program for my JogDeck.

## My request

<describe your idea here>

## The JogDeck hardware guide (follow it exactly)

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
  if (e == JOG_HOLD)   { /* pressed in and held 0.6 s (no JOG_CENTER follows) */ }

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
   back. Say in the answer what each one does.
6. Wi-Fi only through JogDeckSettings, never a password in the code. Save scores and settings with `Preferences`.
7. If it runs on battery, sleep after a few idle minutes.
8. After the code, tell the person how to flash it: the libraries, the board settings table above, plug a
   USB-C cable into the port marked **UART**, choose the port, Upload. If the upload does not start: hold BOOT,
   tap RESET, let go of BOOT, upload again.
````

</details>

<!-- ai-box:end -->

## Projects

Every one is a finished program with its full source. Install it from Chrome or Edge in about a minute, no Arduino IDE needed.

<table>
<tr>
<td width="50%"><a href="examples/03_Projects/FlipClock"><img src="docs/images/loops/flipclock.gif" alt="FlipClock: the split-flap cards cascade from 10:59 to 11:00" width="100%"></a><br><b><a href="examples/03_Projects/FlipClock">FlipClock</a></b>: a split-flap clock that really flips, with world time zones.</td>
<td width="50%"><a href="examples/03_Projects/LuckyReels"><img src="docs/images/loops/luckyreels.gif" alt="LuckyReels: three reels spin and land on 777 for a big win" width="100%"></a><br><b><a href="examples/03_Projects/LuckyReels">LuckyReels</a></b>: pull the lever, three reels, free stars, no money.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Fishing"><img src="docs/images/loops/fishing.gif" alt="Fishing: cast, wait for the bite, reel the fish in" width="100%"></a><br><b><a href="examples/03_Projects/Fishing">Fishing</a></b>: a one-minute fishing game on a long, thin lake.</td>
<td><a href="examples/03_Projects/Oracle"><img src="docs/images/loops/oracle.gif" alt="Oracle: tarot cards shuffle past, one flips to The Star" width="100%"></a><br><b><a href="examples/03_Projects/Oracle">Oracle</a></b>: a decision wheel, tarot and fortune sticks.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Weather"><img src="docs/images/loops/weather.gif" alt="Weather: rain now, then 24 hours, 7 days and details slide past" width="100%"></a><br><b><a href="examples/03_Projects/Weather">Weather</a></b>: now, 24 hours and 7 days for three cities.</td>
<td><a href="examples/03_Projects/Blocks"><img src="docs/images/loops/blocks.gif" alt="Blocks: pieces fall sideways and a column clears" width="100%"></a><br><b><a href="examples/03_Projects/Blocks">Blocks</a></b>: a falling-block puzzle, turned on its side.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Ticker"><img src="docs/images/loops/ticker.gif" alt="Ticker: prices scroll across, then a chart" width="100%"></a><br><b><a href="examples/03_Projects/Ticker">Ticker</a></b>: stock and crypto prices scrolling across your desk.</td>
<td><a href="examples/03_Projects/Radio"><img src="docs/images/loops/radio.gif" alt="Radio: the dial slides from a jazz station to a disco station" width="100%"></a><br><b><a href="examples/03_Projects/Radio">Radio</a></b>: internet radio with a tuning dial.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Focus"><img src="docs/images/loops/focus.gif" alt="Focus: the tide block shrinks as the minutes run down" width="100%"></a><br><b><a href="examples/03_Projects/Focus">Focus</a></b>: a pomodoro timer that drains like a tide.</td>
<td><a href="examples/03_Projects/LightPainter"><img src="docs/images/loops/lightpainter.gif" alt="LightPainter: pick a heart, count down, paint it into the air" width="100%"></a><br><b><a href="examples/03_Projects/LightPainter">LightPainter</a></b>: paint pictures and words into long-exposure photos.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Control"><img src="docs/images/loops/control.gif" alt="Control: volume up and down, then the mode picker" width="100%"></a><br><b><a href="examples/03_Projects/Control">Control</a></b>: a volume knob, media keys and scroll wheel for your computer.</td>
<td><a href="examples/03_Projects/Timer"><img src="docs/images/loops/timer.gif" alt="Timer: set three minutes, count down, the bell" width="100%"></a><br><b><a href="examples/03_Projects/Timer">Timer</a></b>: a desk timer for tea, work and breaks.</td>
</tr>
</table>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Pick one and install it from your browser →</b></a></p>

## Make your own

The [LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) library (Arduino Library Manager and MicroPython) gives you the screen, the wheel, the speaker, the battery and sleep in one line each.
Start with **[Getting started](examples/01_Basics/README.md)**, then the [basic examples and 27 LVGL widgets](docs/examples.md).

## Before you plug it in

> [!CAUTION]
> The ESP32-S3 board's **USB-C ports go at the end away from the wheel**, and **every pin in its own socket**. Plugged in wrong, it can burn.
> [See how, with the animation](docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way).

## More

- **[Hardware](docs/hardware.md)**: pins, battery, speaker and the safe way to plug in the board
- **[Examples](docs/examples.md)**: the basics, one part at a time, and the LVGL widget gallery
- **[3D-printed case](case/README.md)**: two snap-together shells and a desk stand, no supports
- **ESP32-S3 Blueprints** is a Lonely Binary series of finished desk things with the full blueprint behind them: [01 Word Clock](https://github.com/Lonely-Binary/WordClock) · [02 TinkerPad](https://github.com/Lonely-Binary/TinkerPad) · **03 JogDeck**

[MIT](LICENSE) © 2026 Lonely Binary
