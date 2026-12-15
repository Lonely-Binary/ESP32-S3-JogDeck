<p align="center"><img src="../../../docs/images/loops/timer.gif" alt="Timer: set three minutes, count down, the bell" width="760"></p>

<h1 align="center">Timer</h1>

<p align="center"><b>A desk timer for tea, work and breaks.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A countdown timer from 1 to 99 minutes. Big minutes and seconds on the left, what it is doing on the right,
and a bar the full width of the long screen that runs down with the time. When the time is up it rings and
the light on the board turns red until you touch the wheel. It is one short file, a good first project to
read and change.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer,
plug a USB-C cable into the port marked **UART**, click **Install** on **Timer** and pick the port.
It takes about a minute.

Before the first time: the ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its
own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open
links, also attach the file it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Timer project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Timer
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Timer:
- Timer.ino: everything, in one file. The four states (READY, RUNNING, PAUSED, RINGING), the wheel in
  loop(), the 1 to 99 minute limit (constrain in loop()), the screen in show() (text and the bar), the
  sounds (JogDeck.speaker.tone() in startTimer(), pauseTimer() and ring()), the red light (JogDeck.rgb()),
  and sleep after SLEEP_AFTER_MS (60 s) untouched.
- Art: none. Everything is drawn with the library's text and rectangles.
- Sounds: tones from JogDeck.speaker.tone(Hz, ms), no sound files.
- Saved data: minutesSet is an RTC_DATA_ATTR variable, so it is kept through sleep but not when the power
  is off. Nothing is written to flash.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash Size 16MB,
PSRAM OPI PSRAM, Partition Scheme 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me
every changed file in full; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want UP and DOWN to change the time five minutes at a time"** — changes the `minutesSet + 1 / - 1` step in `loop()`.
- **"I want to set up to 3 hours"** — raises the 99 in `constrain()` in `loop()`; the minutes-and-seconds text still fits.
- **"I want it to remember my time when the power is off"** — saves `minutesSet` with `Preferences` in `Timer.ino`.
- **"I want a longer tune when the time is up"** — rewrites the notes in `ring()`.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | on the start screen: one minute more or less, 1 to 99 (not while it runs or is paused) |
| press | start; while it runs: pause (a low beep); while paused: go on |
| hold | back to the time you set |
| hold 3 s (on `press to start`) | APPS: update this program or install another over Wi-Fi. `hold for APPS` and a little bar show from 1.2 s; hold there to come back |
| any move while it rings | stop the bell, back to the time you set |

- The screen shows the time left (minutes:seconds), the state (`press to start`, `running`, `paused`,
  `time is up`), `of N min`, and a bar that shrinks as the time runs. White when ready, green running,
  orange paused, red and blinking when the time is up.
- The bell (two notes, then a pause) rings until you touch the wheel, and the light on the ESP32-S3 board
  glows red with it.
- **Sleep:** after a minute untouched while ready or paused, the screen goes off. Press the wheel in or
  push it UP to wake it (DOWN cannot); it comes back ready with the time you set (a paused countdown is
  not kept). While it runs or rings it never sleeps.
- **Saved:** the time you set is kept through sleep. After the power was off it starts at 25 minutes.

## Build it yourself

Arduino IDE 2 with **esp32 by Espressif Systems** 3.3.x (tested with 3.3.12). Libraries:
[LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) (download the ZIP, then
**Sketch > Include Library > Add .ZIP Library**), and **Lonely Binary Display** and **Lonely Binary GFX**
(Library Manager, or [GitHub](https://github.com/Lonely-Binary/LonelyBinaryDisplay)).

| Setting in the **Tools** menu | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **16MB (128Mb)** |
| PSRAM | **OPI PSRAM** |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| USB CDC On Boot | **Disabled** (port marked UART) |
| USB Mode | **Hardware CDC and JTAG** |

Or from the repository folder with arduino-cli:

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Timer
```
