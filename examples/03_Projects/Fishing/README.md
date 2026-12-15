<p align="center"><img src="../../../docs/images/loops/fishing.gif" alt="Fishing: cast, wait for the bite, reel the fish in" width="760"></p>

<h1 align="center">Fishing</h1>

<p align="center"><b>A one-minute fishing game on a long, thin lake.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Hold the wheel in to charge a cast, let go to throw, and watch the float. When it goes under, press fast. Then hold DOWN to reel the fish in, and let go or push UP before the line snaps.
There are eight fish to find, from a 50 g dace to the Lantern King, which only bites at night. The time of day moves on every two rounds: dawn, noon, dusk, night. Your fish book keeps the best weight of each fish when the power is off.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Fishing and pick the port. It takes about a minute.
The first time, check that the ESP32-S3 board's USB-C ports go at the end away from the wheel, with every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Fishing project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Fishing
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Fishing:
- Fishing.ino: the game. FISH[8] (weight range, how often at dawn/noon/dusk/night, strength, surges,
  jumper) and LEGEND, the saved records, pickFish() and newFish(), fightStep() (reel, give line,
  tension, when the line breaks or the fish gets away), the drawing of every screen, the state
  machine in loop(), and the tuning numbers FRAME_MS, BITE_WINDOW_MS, SLEEP_AFTER_MS.
- state.h: the screens (TITLE READY CHARGE CASTING WAIT BITE FIGHT LANDING CARD LOST BOOK) and the
  three control hints.
- gfx.h: drawing into the 284x76 RGB565 screen buffer: sprites, the 5x7 font, the scenery for
  each time of day.
- sound.h: every sound effect: tones from JogDeck.speaker.tone() plus short WAVs from assets.h.
- autoplay.h: the game plays itself, only when built with -DAUTOPLAY (for testing).
- debug.h: serial test commands (u d c h U D C shot info).
- assets.h: made by the script below, never edited by hand.
- Art: art/make_assets.py writes assets.h. It draws the fish in code from the SPECIES list
  (shape, colours, pattern, tail), and takes the sky, palettes and the Moon Carp pictures from
  art/design_*.png. Run `pip install pillow`, then `python3 art/make_assets.py`. It also writes
  art/preview_*.png so the art can be checked without a board. Swimming fish are 18, 30, 46 and
  64 px long, the catch-card fish about 92-112 px.
- Sounds: tones in sound.h; the splash, plop, whoosh, snap, click and drag WAVs are made by
  SOUNDS in art/make_assets.py (16 kHz).
- Saved data: Preferences namespace "fishing": kg0..kg7 (best weight), n0..n7 (how many caught),
  rounds (sets the time of day).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every
changed file in full; if art changes, tell me how to change art/make_assets.py and the command to
rebuild assets.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want to add a great white shark"** — adds a row to FISH in Fishing.ino, a SPECIES entry in art/make_assets.py, and makes the 8-fish arrays and the book 9 long.
- **"Give me more time to strike when the float goes under"** — changes BITE_WINDOW_MS in Fishing.ino.
- **"Change the time of day after every round, not every two"** — changes todNow() in Fishing.ino.
- **"Make the line a bit stronger so big fish are easier"** — changes the tension numbers in fightStep() in Fishing.ino.

## How to use it

| Wheel | Does |
|---|---|
| hold, then let go | charge the cast (the power bar swings up and down while you hold), let go to throw. Far casts find bigger fish |
| press (float under) | strike. You have 0.7 s. Too soon: "TOO SOON" and the fish waits longer. Too late: "TOO LATE" |
| DOWN (waiting) | reel in and cast again |
| hold DOWN (fight) | reel in: the fish comes closer, the line gets tighter |
| let go (fight) | the line slowly eases off |
| hold UP (fight) | give line: it eases off fast, but the fish swims away |
| press (catch card, got away) | next cast |
| UP or DOWN (title) | the fish book: UP and DOWN turn the 8 pages, press goes back |
| press (APPS, the book's last page) | APPS: update this game or install another over Wi-Fi. Hold there to come back to the title |

The fight is lost if the line stays at full tension (SNAP!), stays slack for 3 seconds, or the fish swims off the left edge. The line, the rod and the screen edge turn red when it is too tight: let go.
A catch shows its card with the weight and "NEW RECORD" if it beats your best.

| | |
|---|---|
| Saved when the power is off | best weight and number caught of each fish, and the round count (the time of day) |
| Sleep | after 2 minutes untouched on the title screen. Press the wheel in or push UP to wake it |
| LED | not used |

## Build it yourself

Use Arduino IDE 2 with the esp32 core 3.3.x (tested with 3.3.12). Libraries: [LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) (download the ZIP, then Sketch > Include Library > Add .ZIP Library), and Lonely Binary Display and Lonely Binary GFX (Library Manager or GitHub).

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Fishing
```

- **Art:** `pip install pillow`, then `python3 art/make_assets.py` rewrites assets.h and the preview PNGs in art/.
- **Serial (115200):** `u` `d` `c` a short push UP, DOWN or press in; `h` press and hold 0.8 s (a cast); `U` `D` `C` hold until you type the letter again; `shot` sends the screen as RGB565; `info` prints the screen, fish, tension, distance and free memory. The frame rate is printed every 5 seconds.
- **Self-play:** build with `-DAUTOPLAY` and the game plays itself, printing every change of screen.
