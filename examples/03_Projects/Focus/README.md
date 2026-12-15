<p align="center"><img src="../../../docs/images/loops/focus.gif" alt="Focus: the tide block shrinks as the minutes run down" width="760"></p>

<h1 align="center">Focus</h1>

<p align="center"><b>A pomodoro timer that drains like a tide.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A pomodoro timer for your desk. Focus for 25 minutes, rest for 5, and after four rounds take a long break.
The colour block is the time that is left: it recedes like the tide, with the giant digits cut out of it.
Red for focus, mint for a break, periwinkle for the long break, and the light on the back glows in the same
colour. It counts the pomodoros you finish today.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer,
plug a USB-C cable into the port marked **UART**, click **Install** on **Focus** and pick the port.
It takes about a minute.

Before the first time: the ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its
own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

Focus works without Wi-Fi. Wi-Fi is only for the [settings page](#settings-page) and, if you turn it on,
for setting the clock at power-on. The first time you open the settings, JogDeck opens its own Wi-Fi
`JogDeck-XXXX`: scan the code on the screen with your phone, join it and pick your home Wi-Fi.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open
links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Focus project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Focus
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Focus:
- Focus.ino: the timer and its screens as a state machine (scr: SCR_READY, SCR_RUN, SCR_DONE,
  SCR_BRKDONE, SCR_TODAY, SCR_SLEEP, SCR_SETUP...), the wheel (onTap / onHold / onFlick), the timings at
  the top (SLEEP_IDLE_MS, PAUSED_IDLE_MS, RING_IDLE_MS, HOLD_MS...), the settings page fields
  (declareSettings / readSettings), the time zones (ZONES), today's count, the sounds (soundStart,
  soundFocusEnd, soundBreakEnd), the light on the back (ledTarget), the battery screen, sleep, serial debug.
- ui.h / ui.cpp: every screen drawn into the 284x76 RGB565 buffer from a View (plain C++). The colours of
  each part are in pal(); layout numbers at the top of ui.cpp.
- assets.h: the two fonts (Big Shoulders Display for the big digits, Space Grotesk Bold 12 px for small
  text) and the fixed labels, as 4-bit masks. Made by tools/make_assets.py; do not edit by hand.
- tools/glyphs.json: every glyph of the two fonts (ASCII 32-126). tools/design/label-*.png: the design's
  fixed words (14 px tall alpha masks, listed in LABELS in make_assets.py). Any other text is drawn with
  the small font by drawSmall(), so a new word needs no picture.
- Art: `python3 tools/make_assets.py` (needs Pillow: pip install pillow) rebuilds assets.h from
  glyphs.json and tools/design/. The colour block, edge, bars, chevrons and battery are drawn in code.
- Sounds: tones from JogDeck.speaker.tone(), no sound files.
- Saved data / settings: JogDeckSettings fields focus, short, long, rounds, sound, volume, light, clock,
  zone. Today's count in Preferences "focus_day" (keys day, n). Through sleep: the Kept struct
  (RTC_DATA_ATTR): length, today, round, a paused timer.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash Size 16MB,
PSRAM OPI PSRAM, Partition Scheme 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me
every changed file in full; if art changes, tell me how to make the PNG and the command to rebuild assets;
then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want UP and DOWN to change the focus length one minute at a time"** — changes the 5-minute step in `onFlick()` in `Focus.ino`.
- **"I want focus to be orange instead of red"** — changes the focus colours in `pal()` in `ui.cpp` and the light colour in `ledTarget()`.
- **"I want a longer tune when a focus ends"** — adds notes to `soundFocusEnd()` in `Focus.ino`.
- **"I want it to wait five minutes on the start screen before it sleeps"** — changes `SLEEP_IDLE_MS` at the top of `Focus.ino`.

## How to use it

| Wheel | Start screen | Running | Bell ringing |
|---|---|---|---|
| press | start | pause / go on | next part (break, long break or focus) |
| UP / DOWN | focus length, 5 to 90 min, in 5-minute steps | nothing (no slips) | nothing |
| hold | today's tally | give up this part | back to the start screen |

- While you hold the wheel in, a bar fills under your thumb; when it is full, the hold counts.
- **Today's tally:** the number and a bar for each pomodoro done. Hold again for the settings page; press,
  UP or DOWN to go back (it goes back by itself after a minute).
- **APPS:** on the settings screen, hold the wheel once more. Press to open the Apps screen: update Focus,
  or install another JogDeck project, over Wi-Fi. Hold there to come back to the start screen (APPS
  itself goes back by itself after a minute).
- **Rounds:** dots show the round you are in. After the set number of rounds the break is a long one.
  Giving up a break still counts its round.
- **The bell** rings when a part ends, again every 5 s for the first minute, then every 30 s, for up to
  10 minutes. In the last minute of a focus the edge of the block pulses amber.
- **Light:** the light on the back glows in the colour of the part, breathes slowly while paused, and
  pulses while the bell rings. It can be turned off on the settings page.
- **Battery:** LOW BATTERY shows for a moment when a part starts or ends below 10 %, and CHARGING when
  you plug in USB. Press to close it.
- **Sleep:** a minute untouched on the start screen (five minutes paused, fifteen with the bell unanswered)
  shows SLEEP and counts down 10 s; any wheel move stops it. Then the screen goes off. Press the wheel in or
  push it UP to wake it; today's count, the round and a paused timer are kept. A running timer never sleeps.
- **Saved:** the settings, including the focus length you set with the wheel, are kept in flash. TODAY
  counts from power-on, or from midnight if the clock is set from the internet; then it is also kept when
  the battery runs flat.

## Settings page

On today's tally, hold the wheel again. JogDeck joins your Wi-Fi (or opens its own `JogDeck-XXXX` the first
time) and shows a code and the address: scan the code with your phone, or open `http://jogdeck.local` or
the IP number shown. Holding the wheel in while JogDeck starts opens the setup Wi-Fi directly. Changes work as
soon as you save (SAVED shows for a moment). Press to go back, or hold for APPS; after five minutes untouched
it goes back by itself. The Wi-Fi is on only while this screen, APPS or the Apps screen shows, and for a
moment at power-on when the clock is set from the internet.

| Field | What it does | Default |
|---|---|---|
| Focus (minutes) | the focus length, 5 to 90; UP / DOWN on the start screen set it too | 25 |
| Short break (minutes) | 1 to 30 | 5 |
| Long break (minutes) | 5 to 60 | 15 |
| Rounds before a long break | 2 to 6 | 4 |
| Sound | a chime when a part starts and ends | on |
| Volume (%) | 5 to 100 | 40 |
| Light on the back | glows in the colour of the part you are in | on |
| Set the clock from the internet | uses your Wi-Fi for a moment at power-on, so TODAY starts at midnight and survives a flat battery | off |
| Time zone | for the midnight of TODAY: 22 zones, from Sydney to Honolulu | Sydney, Melbourne, Canberra |

## Build it yourself

Arduino IDE 2 with **esp32 by Espressif Systems** 3.3.x (tested with 3.3.12). Libraries:
[LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) (download the ZIP, then
**Sketch > Include Library > Add .ZIP Library**), and **Lonely Binary Display** and **Lonely Binary GFX**
(Library Manager, or [GitHub](https://github.com/Lonely-Binary/LonelyBinaryDisplay)).

| Setting in the **Tools** menu | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **16MB (128Mb)** |
| PSRAM | **OPI PSRAM** (Focus needs it) |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| USB CDC On Boot | **Disabled** (port marked UART) |
| USB Mode | **Hardware CDC and JTAG** |

Or from the repository folder with arduino-cli:

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Focus
```

- **Fonts and labels:** `python3 tools/make_assets.py` (needs Pillow) rebuilds `assets.h` from
  `tools/glyphs.json` and `tools/design/label-*.png`.
- **Preview on a computer:** from `tools/`, `c++ -std=c++17 -O2 -o /tmp/focus-preview preview.cpp && /tmp/focus-preview out/`
  draws every screen as a PPM, the same `drawView()` as on the board (the QR code is a grey square).
- **Serial debug** (115200): `u d c h` flick up / down, press, hold; `U D C` hold up / down / in (the same
  letter again lets go); `shot` the screen (RLE); `s` status, frame time, heap, PSRAM; `j [s]` jump to s
  seconds left (default 65); `x n` time runs n times faster; `bat n|-1` pretend battery %; `chg 0|1|-1`
  charging; `today n`; `sleep` the sleep prompt now. `python3 tools/deck.py <port> "c" "wait 1.5" "shot focus.png" "s"`
  sends them and saves screenshots (needs pyserial and Pillow).

Fonts: Big Shoulders Display and Space Grotesk, SIL Open Font License.
