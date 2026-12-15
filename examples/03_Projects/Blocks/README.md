<p align="center"><img src="../../../docs/images/loops/blocks.gif" alt="Blocks: pieces fall sideways and a column clears" width="760"></p>

<h1 align="center">Blocks</h1>

<p align="center"><b>A falling-block puzzle, turned on its side.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Pieces appear at the right, next to the wheel, and fall left onto the cyan floor. Fill a whole column of 10 cells to clear it.
Every 10 columns the level goes up, the pieces fall faster and the neon tube round the board changes colour. Clear four columns at once for a QUAD. Your best score is kept when the power is off.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Blocks and pick the port. It takes about a minute.
The first time, check that the ESP32-S3 board's USB-C ports go at the end away from the wheel, with every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Blocks project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Blocks
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Blocks:
- Blocks.ino: the board side: reads the wheel with JogDeck.held(), saves the best score and options
  (Preferences), the sounds (sfx(): tones and jingles), the RGB light flashes, frame timing, sleep.
- blocks.h: the game and its drawing, no hardware: the board (20 columns x 10 rows of 7 px cells),
  the control timings (MOVE_DELAY, MOVE_REPEAT, TAP_MAX, SOFT_STEP, HARD_AT, PAUSE_AT, LOCK_MS),
  the fall speed per level GRAV, the points PTS, the piece shapes STD, rotation with wall kicks,
  the 7-piece bag, line clears and levels, control() (what the wheel does on each screen), and
  render() for the title, play, pause and game over screens.
- bot.h: an autoplayer for testing, switched on from the serial port.
- debug.h: serial test commands (u d c h H U D C bot bot2 bot0 clearbest shot info).
- assets.h: made by the script below, never edited by hand.
- Art: there are no pictures; every cell is drawn in code. art/make_assets.py writes assets.h:
  the colours (palette(): background, text, the 7 piece colours, the 6 neon tube colours, each
  turned into RGB565 shades) and the text, drawn 1-bit from the Jersey 10 font (Google Fonts,
  SIL OFL) at two sizes. Run `pip install pillow`, then
  `python3 art/make_assets.py /path/to/Jersey10-Regular.ttf`. The font only has
  " !-.:0123456789" and A-Z.
- Sounds: tones from JogDeck.speaker.tone() in sfx() in Blocks.ino.
- Saved data: Preferences namespace "blocks": best, startLv (1-15), sound (0 off, 1 low, 2 high).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every
changed file in full; if colours or text change, tell me what to change in art/make_assets.py and
the command to rebuild assets.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want new piece colours: all pastels"** — changes the pieces list in palette() in art/make_assets.py, then rebuild assets.h.
- **"Make level 1 slower and the speed-up gentler"** — changes the GRAV table in blocks.h.
- **"Make a QUAD worth 2000 points"** — changes PTS in blocks.h.
- **"Flash the light a little every time a piece lands"** — adds a flash() for SFX_LAND in sfx() in Blocks.ino.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN (playing) | move the piece up / down. Hold to repeat |
| press (playing) | rotate (a press shorter than 0.22 s) |
| hold (playing) | soft drop, and at 0.6 s a hard drop. The bar under NEXT shows it filling |
| keep holding (playing) | at 1.5 s: pause |
| press (paused) | play on |
| hold 0.6 s (paused) | back to the title |
| press (title) | start |
| UP / DOWN (title) | start level 1-15 (UP is higher) |
| hold 0.6 s (title) | sound HIGH, LOW, OFF |
| keep holding to 3 s (title) | APPS: update this game or install another over Wi-Fi. HOLD FOR APPS and a bar show from 1.2 s, and the sound stays as it was. Hold there to come back |
| press (game over) | back to the title, after a moment |

Points: 100, 300, 500 or 800 times the level for 1 to 4 columns, plus 1 for each cell of soft drop and 2 for each cell of hard drop.

| | |
|---|---|
| Saved when the power is off | best score, start level, sound |
| Sleep | after 3 minutes untouched on the title, pause or game over screen. Press the wheel in or push UP to wake it |
| LED | glows and fades out on big moments: white for 1-3 columns, cyan for a QUAD, amber for a level up, magenta for game over, gold for a new best. It works with the sound off too |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Blocks
```

- **Colours and text:** download Jersey 10 from Google Fonts, `pip install pillow`, then `python3 art/make_assets.py /path/to/Jersey10-Regular.ttf` rewrites assets.h.
- **Serial (115200):** `u` `d` `c` a short push UP, DOWN or press in (`c` rotates); `h` hold 0.8 s (drop); `H` hold 1.7 s (pause); `U` `D` `C` hold until you type the letter again; `bot` the autoplayer plays well, `bot2` it drops everything, `bot0` stops it; `clearbest` forgets the best score; `shot` sends the screen as RGB565; `info` prints the screen, score, level, frame time and free memory.

Font: Jersey 10 (SIL Open Font License).
