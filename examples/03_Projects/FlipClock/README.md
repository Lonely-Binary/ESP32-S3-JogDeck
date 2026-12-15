<p align="center"><img src="../../../docs/images/loops/flipclock.gif" alt="FlipClock: the split-flap cards cascade from 10:59 to 11:00" width="760"></p>

<h1 align="center">FlipClock</h1>

<p align="center"><b>A split-flap clock that really flips, with world time zones.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Six white flap cards (HH MM SS) flip like a real flip clock: the top half falls over the hinge, the new
bottom half comes down and bounces a little as it lands. Under the cards: the date, the city and
its UTC offset. The time comes from the internet, with each city's summer-time rules, and there is an alarm.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer,
plug a USB-C cable into the port marked **UART**, click **Install** on **FlipClock** and pick the port.
It takes about a minute.

Before the first time: the ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its
own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

At power-on JogDeck shows each step: **WI-FI** (the network it is joining, with a bar), **TIME** (asking the
internet), then the cards flip to the time. With no Wi-Fi saved yet, press the wheel: it opens its own Wi-Fi
`JogDeck-XXXX` and shows a code; scan it with your phone, join it and pick your Wi-Fi. If a step does not
work, the screen says why (can't find the network, wrong password?, no answer from the time server) and what
the wheel does: **press** retry, **hold** give it a new Wi-Fi, **DOWN** go on without Wi-Fi and set the time
by hand. Once the time is set, Wi-Fi goes off: it comes on again only for **Sync now** and **Phone
settings** in the menu, and for a few seconds once a day to keep the time right.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open
links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the FlipClock project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/FlipClock
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in FlipClock:
- FlipClock.ino: the settings page fields (declareSettings / readSettings, all 16 of the library's 16),
  the start screen (startLoop: Wi-Fi, then the time), time from the internet (startNtp) or by hand
  (applyTypedTime), the info row text (updateClock), the alarm (checkAlarm, ring, snooze), the flip sounds
  (makeSounds, playFlipSound), brightness and night dimming (applyBrightness), the wheel, serial debug.
- menu.ino: the settings menu on the screen (hold the wheel): its rows (mainRows, cityRows), changing a
  value (startEdit, stepEdit, keepEdit).
- clock_ui.h / clock_ui.cpp: the cards and the flip, in plain C++. Flip timing in FlipTiming (clock_ui.h),
  card themes (THEMES: white and black cards) and text colours (C_ACCENT...) and card positions at the top of
  clock_ui.cpp. The cards are built at start into PSRAM from the digit masks. Also the menu (uiMenu) and
  the start screen (uiStart).
- zones.h: the time zones, one entry per zone, with their POSIX rules (ZONES). A city is saved as
  "Name | zone number", so new zones go at the end only.
- assets.h: the card digits (two sizes, 40x56 and 60x56), the small info-row font and the menu font,
  as 8-bit masks.
  Made by tools/make_assets.py; do not edit by hand.
- Art: `python3 tools/make_assets.py [path/to/NotoSans-VariableFont_wdth,wght.ttf]` (needs Pillow:
  pip install pillow, and the Noto Sans variable font; default path ~/Library/Fonts/). Card sizes in
  make_assets.py must match clock_ui.cpp.
- tools/preview.cpp: draws frames on a computer; tools/deck.py: drives the board over serial.
- Sounds: the alarm beeps are tones from JogDeck.speaker.tone() in ring(). The four flip sounds are made
  at start in makeSounds() (short WAVs in RAM) and played with playWav(); off at first.
- Saved data / settings: JogDeckSettings fields cities (picks), clock (choice), cards (choice), source
  (choice), settime (dateTime), alarm (toggle), alarmat (time), alarmdays (choice), alarmvol, bright,
  night, nfrom (time), nto (time), nbright, flipsound (choice), flipvol; plus the key "cur" (the city on
  screen) and "seconds" (pressing the wheel on the clock) written with settings.set().

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash Size 16MB,
PSRAM OPI PSRAM, Partition Scheme 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me
every changed file in full; if art changes, tell me the command to rebuild assets; then tell me how to
flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want Fiji and Newfoundland in the time-zone list"** — adds two lines at the end of `ZONES` in `zones.h`.
- **"I want the flips slower, with a bigger bounce"** — changes `flipMs` and `bounceDeg` in `FlipTiming` in `clock_ui.h`.
- **"I want amber digits on the black cards"** — changes `ink` of the second card theme in `THEMES` at the top of `clock_ui.cpp`.
- **"I want the alarm to be a gentle rising chime instead of beeps"** — rewrites the tones in `ring()` in `FlipClock.ino`.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | the previous / next city: the cards riffle to its time |
| press | seconds on / off (six cards, or four bigger ones) |
| hold | the settings menu (below) |
| while the alarm rings | press or hold: stop. UP / DOWN: snooze 9 minutes |

- **Info row:** the day and date (and the year when there is room), AM / PM in 12-hour mode, `ALARM 07:00`
  while an alarm is set or `SNOOZE`, then the city and its UTC offset. Dots in the middle show which city.
- **Alarm:** it rings in the first city's time, beep-beep-beep-beep once a second, for up to 10 minutes,
  and the light on the back flashes with it.
- **Before the time is known** the start screen shows the steps (WI-FI, TIME, CLOCK), what it is doing, and
  what the wheel can do when a step does not work.
- **Settings menu:** hold the wheel on the clock. UP / DOWN move, press changes the value in the bar (press
  again for its next part: hours, then minutes; day, month, year), hold goes back. Everything is there:
  the alarm, cities (pick each one's time zone, add, remove, make one the first), time from the internet or
  by hand, **Sync now** (joins Wi-Fi, gets the time, Wi-Fi off again), date, time, 12 / 24 hour, seconds,
  cards (white with black digits, or black with white digits), flip sound and its volume, brightness, night
  dimming, **Phone settings** (joins Wi-Fi, then shows the page's code and address; Wi-Fi off again when
  you leave), and **Apps** (update FlipClock, or install another JogDeck project, over Wi-Fi). It closes by
  itself after 30 seconds.
- **Sleep:** it never sleeps; it is a clock. Night dimming turns the screen down instead.
- **Wi-Fi:** off except at power-on (until the time is set), Sync now, Phone settings, Apps, and a few seconds
  once a day.
- **Saved:** all settings, the seconds on / off and the city on screen are kept in flash. The time comes
  back from the internet after power-on. Set by hand, it keeps running while JogDeck has power (USB or
  battery); after the power was off, type it again.

## Settings page

Hold the wheel, go to **Phone settings** and press: the screen shows a code and the address. Scan the code
with your phone, or open `http://jogdeck.local` or the IP number shown. Hold the wheel in while JogDeck starts to open the setup Wi-Fi
`JogDeck-XXXX` (to change the Wi-Fi). Changes work as soon as you save.

| Field | What it does | Default |
|---|---|---|
| Cities | a time zone for each (one entry per zone, summer time included) and your own name for it if you like; add, move, remove. UP and DOWN on the wheel go through them. Up to 12 | Sydney, London, New York, Tokyo |
| Clock | 24 hour (15:00) or 12 hour (3:00 PM) | 24 hour |
| Cards | white cards with black digits, or black cards with white digits | white |
| Time | from the internet, or set by hand | from the internet |
| Set the date and time | date and time pickers, filled with your phone's time; "Use this phone's time" copies it. Saving one sets Time to by hand | - |
| Alarm | on / off; rings in the first city's time | off |
| Alarm time | a time picker | 07:00 |
| Alarm days | every day, Monday to Friday, Saturday and Sunday, or once (then off) | every day |
| Alarm volume (%) | 1 to 100 | 70 |
| Brightness (%) | 5 to 100 | 80 |
| Dim at night | night hours are in the first city's time | on |
| Night starts at | a time picker | 22:00 |
| Night ends at | a time picker | 07:00 |
| Night brightness (%) | 1 to 100 | 15 |
| Flip sound | off, soft, paper, tick or wood: a sound each time a card lands | off |
| Flip sound volume (%) | 5 to 100 | 20 |

## Build it yourself

Arduino IDE 2 with **esp32 by Espressif Systems** 3.3.x (tested with 3.3.12). Libraries:
[LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) (download the ZIP, then
**Sketch > Include Library > Add .ZIP Library**), and **Lonely Binary Display** and **Lonely Binary GFX**
(Library Manager, or [GitHub](https://github.com/Lonely-Binary/LonelyBinaryDisplay)).

| Setting in the **Tools** menu | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **16MB (128Mb)** |
| PSRAM | **OPI PSRAM** (FlipClock needs it) |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| USB CDC On Boot | **Disabled** (port marked UART) |
| USB Mode | **Hardware CDC and JTAG** |

Or from the repository folder with arduino-cli:

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/FlipClock
```

- **Digits and font:** `python3 tools/make_assets.py [font.ttf]` (needs Pillow and Noto Sans, variable
  weight and width) rewrites `assets.h`.
- **Preview on a computer:** from the FlipClock folder,
  `c++ -std=c++17 -O2 -I.. tools/preview.cpp clock_ui.cpp -o /tmp/flip_preview && /tmp/flip_preview out/ [stepMs]`
  writes still frames and a 10:08:59 to 10:09:00 flip, one frame every stepMs (default 20).
- **Serial debug** (115200): `u d c h` wheel, `U D C` hold / let go, `shot` the screen (RLE), `s` status
  with frame time, heap and PSRAM, `fz <ms>` freeze the flip `<ms>` after it started (`fz` alone runs
  again), `time <unix>` set the clock by hand, `flip` flip now, `alarm` ring now, `set <key> <value>` change
  a setting as the page would, `start [off] [s]` the start screen `s` seconds into its step (`off`: pretend
  there is no Wi-Fi), `online` stop pretending. `python3 tools/deck.py <port> "flip" "fz 150" "shot mid.png" "fz" "s"` sends
  them and saves screenshots (needs pyserial and Pillow).

Font: Noto Sans, by Google, SIL Open Font License 1.1 (https://openfontlicense.org).
