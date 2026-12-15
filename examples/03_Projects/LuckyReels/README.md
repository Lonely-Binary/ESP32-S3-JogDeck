<p align="center"><img src="../../../docs/images/loops/luckyreels.gif" alt="LuckyReels: three reels spin and land on 777 for a big win" width="760"></p>

<h1 align="center">LuckyReels</h1>

<p align="center"><b>Pull the lever, three reels, free stars, no money.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A desk-top slot machine: three reels, a lever, lights and sound. Push the wheel DOWN to pull the lever, press to stop the reels one by one.
It plays for STARS only: no purchase, no top-up, nothing to cash out. You start with 100, and when they run out you get 10 free every minute or a daily bonus of 50.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on LuckyReels and pick the port. It takes about a minute.
The first time, check that the ESP32-S3 board's USB-C ports go at the end away from the wheel, with every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the LuckyReels project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/LuckyReels
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in LuckyReels:
- LuckyReels.ino: the board side: the wheel (jog() and held()), saving and loading (Preferences),
  the daily-bonus clock, the RGB light, frame timing, sleep, and the serial test commands.
- lr_game.h: the game in plain C++ (no Arduino): the symbols (enum Sym), the pay table PAY3 and the
  cherry pays, the three reel strips STRIPS (18 stops each), all timings (T_...), START_STARS,
  FREE_STARS, DAILY_STARS, VOLUME_PCT, the screens (attract, game, menu, stats, pays, out of stars,
  party), the menu items, and lightRGB() for the light on the back.
- lr_render.h: drawing every screen into the 284x76 RGB565 buffer, including the pay table pages
  (payPage(), which has its own copy of the pay numbers) and the menu labels.
- lr_synth.h: the synth in plain C++: the sound of every game event and the mixer.
- lr_sound.h: runs the synth in its own task and feeds JogDeck.speaker.write().
- lr_sfxgain.h: the level of each sound, written by tools/soundtest.cpp --gains.
- assets.h: made by tools/make_assets.py, never edited by hand.
- Art: art/symbols.json holds the 8 symbols (cherry, lemon, bell, clover, star, diamond, seven,
  special) as 10x10 grids of 4 px cells, each cell [x, y, "#RRGGBB"], so each symbol is 40x40 px.
  The strong motion blur is cut from art/design/12_symbols.png; the light blur and the small
  sizes are made from the grids. The text is Silkscreen, from art/atlas4x.png and
  art/metrics.json. Run `pip install pillow`, then from the LuckyReels folder
  `python3 -I tools/make_assets.py`.
- Sounds: synthesized in lr_synth.h, nothing recorded.
- Saved data: Preferences namespace "luckyreels": stars, bet, best, bigwin, spins, jackpots, vol,
  clk, daily, hadDaily.
- tools/: preview.cpp (draws the screens on a computer), simtest.cpp (plays 20000 spins and prints
  the return), soundtest.cpp (renders the sounds to WAV), compare.py (preview vs the design),
  deck.py (drives the board over serial).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every
changed file in full; if art changes, tell me how to change art/symbols.json and the command to
rebuild assets.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want to change the symbols to planets: Mercury, Venus, Earth, Mars, Jupiter, Saturn, a comet and the Sun"** — new 10x10 grids in art/symbols.json; tools/make_assets.py then has to make the strong blur from the grids too, since the old one is cut from the design picture of the fruit.
- **"I want to start with 500 stars and get 100 as the daily bonus"** — changes START_STARS and DAILY_STARS in lr_game.h (a board that already has saved stars gets 500 after RESET STARS).
- **"Make three 7s pay 200 instead of 100"** — changes PAY3 in lr_game.h and the same number in payPage() in lr_render.h; tools/simtest.cpp shows the new return.
- **"Make the light on the back breathe green while it waits"** — changes the attract colour in lightRGB() in lr_game.h.

## How to use it

| Wheel | Does |
|---|---|
| DOWN | pull the lever: the reels spin (from the attract screen too) |
| press (while spinning) | stop the next reel. They also stop by themselves, one after another |
| press (after a win) | skip the count-up |
| UP | show the bet. Then UP / DOWN set 1, 2 or 3 stars (never more than you have), press or wait 1.6 s to close |
| hold | the menu. Hold again to leave |
| press (party screen) | end the BIG WIN or JACKPOT party early |
| press (out of stars) | take the daily +50 when it is ready |

**Menu** (UP / DOWN choose, press picks):

| Item | Does |
|---|---|
| STATS | best stars, biggest win, spins, jackpots. Press or hold to go back |
| SOUND | press steps OFF / LOW / MID / HIGH / MAX (default HIGH) |
| RESET STARS | press, then press again within 3 s: back to 100 stars and a bet of 1. The records stay |
| PAY TABLE | 4 pages, UP / DOWN turn them, press or hold to go back |
| APPS | update this program, or install another JogDeck project, over Wi-Fi. The first time it shows a QR code to set up Wi-Fi. Hold to come back |

**Pays** (times the bet):

| | |
|---|---|
| three specials (the JogDeck eye) | 500, JACKPOT |
| three 7 | 100 |
| three diamonds | 50 |
| three stars | 25 |
| three bells | 15 |
| three clovers | 10 |
| three lemons | 8 |
| three cherries | 6 |
| two cherries, anywhere | 3 |
| one cherry, anywhere | 1 |

Each reel has 18 stops (3 cherry, 3 lemon, 3 bell, 3 clover, 2 star, 2 diamond, 1 seven, 1 special). Over time about 91-94 % of the stars come back; 44 % of spins win something, three of a kind comes about once in 46 spins, the jackpot about once in 5800. Three of a kind paying 10x or more gets the full-screen party (BIG WIN!, or JACKPOT! for the specials). When reels 1 and 2 match, reel 3 spins on for 1.5 s with a red frame and a rising beat.

Out of stars: 10 free every minute, or press for the daily +50 (once every 20 hours of the deck being on or asleep; time with the power off does not count).

| | |
|---|---|
| Saved when the power is off | stars, bet, sound level, the records (best stars, biggest win, spins, jackpots) and the daily-bonus clock |
| Back to attract | after 25 s untouched on the game, menu, stats or pay table screen |
| Sleep | after 3 minutes untouched on the attract screen. Press the wheel in or push UP to wake it |
| LED | breathes amber on the attract screen, chases amber while the reels spin, flashes red during the 1.5 s extra spin, flashes green while a win counts up, a rainbow during the party, dim red when out of stars |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/LuckyReels
```

- **Art:** `pip install pillow`, then from the LuckyReels folder `python3 -I tools/make_assets.py`.
- **On a computer:** lr_game.h, lr_render.h and lr_synth.h have no Arduino in them, so the tools run the same code as the board. From the LuckyReels folder:
  - `c++ -std=c++17 -O2 -I.. tools/preview.cpp -o /tmp/lr_preview && /tmp/lr_preview OUTDIR` draws the screens as PPM files; `python3 -I tools/compare.py OUTDIR` checks them against art/design/.
  - `c++ -std=c++17 -O2 -I.. tools/simtest.cpp -o /tmp/lr_sim && /tmp/lr_sim` plays 20000 spins and prints the money flow.
  - `c++ -std=c++17 -O2 -I.. tools/soundtest.cpp -o /tmp/lr_snd && /tmp/lr_snd OUTDIR` writes every sound as WAV; `--gains` rewrites lr_sfxgain.h.
- **Serial (115200):** `u d c h` (wheel), `U` / `D` (hold up / down), `shot` (screen dump), `stat`, `force A B C` (stop index per reel, -1 = random), `win S` (0-7: the next spin pays that three of a kind), `stars N`, `free` (skip the minute), `daily` (daily bonus ready), `sound 0-4`, `clear` (records), `sleep`. `python3 -I tools/deck.py PORT OUTDIR cmd ...` sends these and saves shots as PNG (needs pyserial).

Font: Silkscreen (SIL Open Font License).
