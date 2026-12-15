<p align="center"><img src="../../../docs/images/loops/oracle.gif" alt="Oracle: tarot cards shuffle past, one flips to The Star" width="760"></p>

<h1 align="center">Oracle</h1>

<p align="center"><b>A decision wheel, tarot and fortune sticks in one little slot machine.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Can't decide? Spin it. Oracle has three modes in one machine: **Decide** spins your list (dinner, who goes
first, yes or no) and lands on one choice, **Tarot** shuffles the 22 major arcana and turns one over with a
short reading, and **Fortune** shakes a cylinder of sticks until one falls out with your luck for the day.
Lamps, ticks and a chord go with every spin. You write your own lists on your phone.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer,
plug a USB-C cable into the port marked **UART**, click **Install** on **Oracle** and pick the port.
It takes about a minute.

Before the first time: the ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its
own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

Oracle works without Wi-Fi. It only goes online when you open **SETTINGS** in the menu: the first time,
JogDeck opens its own Wi-Fi `JogDeck-XXXX`; scan the code on the screen with your phone, join it and pick
your home Wi-Fi.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open
links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Oracle project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Oracle
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Oracle:
- Oracle.ino: setup and loop, the settings page fields (declareSettings / applySettings), the SETTINGS
  screen, APPS (openApps), the wheel (handleWheel / event), the light on the back (ambient), sleep after 10 minutes,
  serial debug commands.
- oracle_game.h: the state machine (plain C++). Lists (MAX_LISTS 12, MAX_ITEMS 12, ITEM_LEN 12 letters),
  the menu, the phases, the spin speed (VMAX_ITEMS) and how long it takes to land (release():
  T = 1.7 + 0.85 x lamps seconds), the fortune draw, scene() = what to draw, the input handlers
  onDir / onDirUp / onPress / onLong.
- oracle_render.h: draws a Scene into the 284x76 RGB565 buffer (plain C++): the shell, windows, cards,
  sticks, paper, text with word wrap.
- sound.h: the sounds, synthesized at start into small WAVs in PSRAM (tick, clack, major/minor chord,
  whoosh) and queued with JogDeck.speaker.playWav().
- content.h: built-in lists, the 22 tarot cards (name, upright and reversed reading) and the 5 fortunes
  (label, odds in %, lamps, colour, three lines each). Made from art/content.json; do not edit by hand.
- assets.h: every picture and the three Jersey 10 bitmap fonts (J20, J30, J40) as RGB565 / 1-bit arrays.
  Made from art/; do not edit by hand.
- art/: the PNGs (shell_bg, skins 172x52, tarot_00..21 cards 32x48, card_back, stick, cylinder, lamps,
  icons_mode, font_J20/J30/J40), font_metrics_and_palette.json (font metrics and the P_ colours) and
  content.json (the words).
- tools/make_assets.py: art/ -> assets.h and content.h. Needs Pillow (pip install pillow). Run it with
  `python3 -I tools/make_assets.py` from the Oracle folder. Transparent pixels must have alpha 0 or 255;
  the colour #FF00FF (0xF81F) is reserved for transparency. The fonts only have ASCII 32-126.
- tools/preview.cpp: draws the design's screens on a computer; tools/serial_test.py: drives the board
  over serial and saves screenshots.
- Sounds: synthesized in sound.h, no sound files.
- Saved data / settings: JogDeckSettings fields name1-4 (text), list1-4 (list), builtin (toggle), start
  (choice Decide|Tarot|Fortune), sound (toggle), volume (number 0-100). The last mode picked is kept
  through sleep (RTC_DATA_ATTR lastMenu).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash Size 16MB,
PSRAM OPI PSRAM, Partition Scheme 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me
every changed file in full; if art or words in art/ change, tell me how to make the PNG or edit content.json
and the command to rebuild assets.h and content.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want a built-in list called MOVIE NIGHT with six films"** — adds a set to `art/content.json` (up to 12 choices of up to 12 letters) and rebuilds `content.h`.
- **"I want the tarot readings to sound like a pirate"** — rewrites the `up` and `rev` lines in `art/content.json`; they wrap to three lines on the screen.
- **"I want bad luck to be rarer: 5 % bad luck, 15 % great fortune"** — changes the `p` odds of the fortunes in `art/content.json` (they must add up to 100 %).
- **"I want the wheel to spin longer before it lands"** — changes the landing time in `release()` in `oracle_game.h`.

## How to use it

| Wheel | Does |
|---|---|
| UP or DOWN | spin. Hold it longer for more lamps (up to three): a longer, slower landing |
| press | spin; while it slows down: land sooner. After the answer: spin again |
| hold | the menu: your lists, the built-in lists, TAROT, FORTUNE, SETTINGS, APPS |
| in the menu | UP / DOWN choose, press takes it, hold goes back |
| on the SETTINGS screen | press or hold: back (Wi-Fi off again) |
| APPS | update Oracle, or install another JogDeck project, over Wi-Fi. Hold to come back (Wi-Fi off again) |

- **Decide** shows the list's name and how many choices it has. It spins the words past the pointer and
  lands on one at random: PICKED.
- **Tarot** spins a row of card backs, lifts one and turns it over: the card's picture, its name and a
  one-line reading. About one card in three comes upside down (reversed), with its own reading.
- **Fortune** shakes the sticks while you hold UP or DOWN, and a little longer after (more lamps, longer
  shake). One stick rises with its number
  (No.1 to No.64) and the paper unrolls: GREAT FORTUNE 10 %, GOOD FORTUNE 25 %, FAIR 30 %, SMALL LUCK 25 %,
  BAD LUCK 10 %, each with one of three lines.
- **Light:** the light on the ESP32-S3 board glows warm for a moment when the answer lands, dark red for a
  reversed card or BAD LUCK.
- **Sleep:** after 10 minutes untouched the screen goes off. Press the wheel in or push it UP to wake it;
  it comes back in the mode you picked last.
- **Saved:** everything on the settings page is kept in flash. At power-on it starts in the mode set in
  *Start in*.

## Settings page

Hold the wheel, pick **SETTINGS** and press. JogDeck joins your Wi-Fi (or opens its own `JogDeck-XXXX`
the first time) and shows a code and the address: scan the code with your phone, or open
`http://jogdeck.local` or the IP number shown. Changes work as soon as you save. Press the wheel to go back.

| Field | What it does | Default |
|---|---|---|
| List 1 name ... List 4 name | the name of your own list, up to 12 letters; empty skips that list | DINNER, then empty |
| List 1 choices ... List 4 choices | one choice per line, 2 to 12 choices, up to 12 letters each | PIZZA, RAMEN, STEAK, DUMPLINGS, PHO for list 1 |
| Built-in lists | also show LUNCH, YES OR NO, DICE and WHO'S UP (they come back anyway if you have no list of your own) | on |
| Start in | Decide, Tarot or Fortune at power-on | Decide |
| Sound | ticks, clacks and chords | on |
| Volume | 0 to 100 | 40 |

## Build it yourself

Arduino IDE 2 with **esp32 by Espressif Systems** 3.3.x (tested with 3.3.12). Libraries:
[LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) (download the ZIP, then
**Sketch > Include Library > Add .ZIP Library**), and **Lonely Binary Display** and **Lonely Binary GFX**
(Library Manager, or [GitHub](https://github.com/Lonely-Binary/LonelyBinaryDisplay)).

| Setting in the **Tools** menu | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **16MB (128Mb)** |
| PSRAM | **OPI PSRAM** (Oracle needs it) |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| USB CDC On Boot | **Disabled** (port marked UART) |
| USB Mode | **Hardware CDC and JTAG** |

Or from the repository folder with arduino-cli:

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Oracle
```

- **Pictures and words:** edit the PNGs or `content.json` in `art/`, then `python3 -I tools/make_assets.py`
  (needs Pillow) rewrites `assets.h` and `content.h`.
- **Preview on a computer:** from `tools/`, `c++ -std=c++17 -O2 -I.. preview.cpp -o /tmp/preview && /tmp/preview out`
  writes the design's screens as PPM images.
- **Serial debug** (115200): `u d c h` = UP, DOWN, press, hold; `U` / `D` hold UP / DOWN until sent again;
  `shot` the screen as raw RGB565; `stat`; `seed N`; `ts X` (time runs X times as fast); `mode N` (menu entry N).
  `tools/serial_test.py PORT ...` sends them and saves `shot:NAME` screenshots (needs pyserial and Pillow).

Font: Jersey 10 (SIL Open Font License).
