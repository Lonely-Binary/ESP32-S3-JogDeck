<p align="center"><img src="../../../docs/images/loops/lightpainter.gif" alt="LightPainter: pick a heart, count down, paint it into the air" width="760"></p>

<h1 align="center">LightPainter</h1>

<p align="center"><b>Paint pictures and words into long-exposure photos.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

JogDeck as a light-painting stick. Set a camera to a long exposure (10 s or so) in the dark, hold JogDeck upright with the wheel on top and the screen facing the camera, and walk across the picture.
The screen shows one column of a pattern at a time, so the photo shows the whole pattern hanging in the air.
12 patterns are built in, and from your phone you can add your own pictures and words.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked **UART**, click **Install** on **LightPainter** and pick the port. It takes about a minute.
The first time, check that the ESP32-S3 board's USB-C ports are at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

LightPainter needs no Wi-Fi to paint. It only goes online when you open **PHONE** in its settings: then it joins your saved Wi-Fi, or, if it has none, opens its own setup network **JogDeck-XXXX**. Scan the code on the screen with your phone to join it and give it your Wi-Fi.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the LightPainter project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/LightPainter
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in LightPainter:
- LightPainter.ino: the screens and what the wheel does in each (SELECT, SETTINGS, PHONE, COUNTDOWN,
  AFTER, DONE), drawing the menu, the painting loop paint() (column k shows at k / speed seconds),
  the SPEEDS, BRIGHTS and LOOPS tables, the settings-page fields, the beeps, and the serial test interface.
- State.h: the list of screens.
- Patterns.h / Patterns.cpp: the pattern list (built-ins, then uploaded pictures, then words), loading a
  pattern into PSRAM, painting typed words in big letters, the word colours (PALETTES), the picture cache.
- ImageDecode.cpp: an uploaded PNG, JPEG or BMP scaled to 284 pixels tall (at most 3000 columns wide).
- Canvas.h / Canvas.cpp: the menu is drawn upright (76 wide, 284 tall, wheel on top), the colours
  (COL_AMBER, COL_CREAM ...), rectangles, pictures and text, then turned into the landscape screen.
- builtin.h, assets.h, fonts.h, Fonts.cpp: made by tools/make_assets.py, do not edit by hand.
- Art: the built-in patterns are PNGs in art/patterns/, exactly 284 pixels tall, any width, named
  pattern_NN_name.png in the order of "order" in art/meta.json (each also needs a "kind" there:
  TEXT, NAME, SHAPE or PIXEL). Black is "no light". The menu animations are strips in art/ui/.
  Rebuild with `pip install pillow numpy`, then from the sketch folder
  `python3 tools/make_assets.py <JetBrainsMono-Regular.ttf> <ArchivoExtraBold.ttf>`
  (both fonts are free under the SIL Open Font License). It writes builtin.h, assets.h, fonts.h and Fonts.cpp.
- Sounds: short beeps with JogDeck.speaker.tone() in LightPainter.ino (countdown, start, end, stop).
- Saved data / settings: JogDeckSettings fields "pictures" (files in LittleFS /paint), "words", "colors",
  "speed", "bright", "repeat", "mirror". Ready-to-paint copies of the pictures are kept in /lpcache.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS), USB Mode Hardware CDC and JTAG); change as little
as you can; give me every changed file in full; if art changes, tell me how to make the PNG and the
command to rebuild assets; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want a rocket as a 13th built-in pattern"**: a new 284-pixel-tall PNG in art/patterns/, a line in art/meta.json, then the asset script.
- **"I want a Galaxy colour for the painted words, purple to deep blue"**: a new entry in PALETTES in Patterns.cpp and in the "Colour of the words" choice in LightPainter.ino.
- **"I want a slower speed, 30 columns per second"**: the SPEEDS table, the speed limits and the speed choice in LightPainter.ino.
- **"I want the RGB light to glow red during the countdown"**: one JogDeck.rgb() call in the countdown of LightPainter.ino (painting already turns it off).

## How to use it

Hold JogDeck upright, wheel on top. The menu is drawn that way up.

| Wheel | In the menu | In the settings | While painting |
|---|---|---|---|
| UP / DOWN | choose a pattern | the last / next setting | - |
| press | count down 3-2-1, then paint | change the value (or open PHONE or APPS) | stop |
| hold | settings | back to the menu | stop |

- **Menu**: the pattern's preview (it pans across a wide one), its name, how long it paints at the speed you set, and its kind (TEXT, SHAPE, PIXEL, NAME, PHOTO, WORDS).
- **Countdown**: 3-2-1 with a beep each second. "STEP OUT": get into place. Press or hold to call it off.
- **Painting**: a higher beep starts it, and the screen shows nothing but the pattern. Two falling beeps end it (a low beep if you stopped it).
- **After**: the screen stays dark until you touch the wheel, so a camera that is still open records nothing more. Then **DONE** (or **STOP**) shows how long it took: press to paint again, UP / DOWN for the menu, hold for the settings.
- **Settings** on JogDeck, one page each: **SPEED** (60, 90, 120, 180, 240 columns per second), **BRIGHT** (25, 50, 75, 100 % while painting), **LOOP** (paint it 1, 2, 3 or 5 times), **MIRROR** (left to right, for walking right to left), **PHONE** (the settings page, below), **APPS** (shows this version; press to update LightPainter, or install another JogDeck project, over Wi-Fi; hold to come back, with Wi-Fi off again).
- **Saved**: every setting, your pictures and your words stay after power-off. The pattern you chose does not.
- **Sleep**: after 5 minutes untouched (and the phone page closed) it sleeps. Press or push UP to wake it.
- **Light**: the RGB light stays off, so it never shows in the photo. The menu is at half brightness, easy on the eyes in the dark.

### Patterns

12 built in: HELLO, LOVE, MIA, BDAY, HEART, STAR, BOLT, WAVE, PRISM, BURST, NOTES, GRUB. Your own come from a phone (settings, PHONE, press):

- **Your pictures**: PNG, JPEG or BMP, any size up to 6 MB. JogDeck makes each one 284 pixels tall, keeping its shape (at most 3000 columns wide). Black parts and transparent parts stay dark. A phone photo taken upright stays upright. Each new picture takes a few seconds to get ready ("PREPARING").
- **Words to paint**: one per line; a `/` starts a second line (`HAPPY/BIRTHDAY`). Pick their colours under "Colour of the words".

### Speed

Speed is in columns per second. Column k shows exactly k / speed seconds after the start beep, whatever the speed, so the pattern keeps its shape in the photo: only how wide it comes out depends on how fast you walk. HELLO is 611 columns: 5.1 s at 120 col/s, so walk about 1.5 m in 5 s.

Sending one column to the screen takes about 9 ms (screen clock 80 MHz), so the screen shows about 100 columns a second. Measured on the board, HELLO (611 columns):

| speed | time | columns/s | frames shown | left out |
|---|---|---|---|---|
| 60 | 10.18 s | 60.00 | 611 | 0 |
| 90 (HEART x2) | 7.11 s | 90.00 | 599 of 640 | 41 |
| 120 | 5.10 s | 119.9 | 504 | 107 |
| 240 (BOLT, 300) | 1.26 s | 239.1 | 137 | 163 |

So at 60 every column is shown; faster, some are left out but the picture keeps its shape. For the sharpest pictures use 60 or 90 and walk slower.

## Settings page

Open it on JogDeck: hold the wheel for the settings, go to **PHONE** and press. JogDeck joins your Wi-Fi (or opens its own, **JogDeck-XXXX**) and shows a code: scan it with your phone. Press or hold to close the page; Wi-Fi goes off again. New pictures and words show up in the menu by themselves.

| Field | What it does | Default |
|---|---|---|
| Your pictures | upload PNG, JPEG or BMP files to paint | none |
| Words to paint | one per line; `/` starts a second line | none |
| Colour of the words | Sunset, Neon, Ice, Fire, Rainbow or White | Sunset |
| Speed (columns per second) | 60, 90, 120, 180 or 240 | 120 |
| Brightness while painting | 25 %, 50 %, 75 % or 100 % | 100 % |
| Repeats | paint the pattern 1, 2, 3 or 5 times | 1 |
| Mirror left to right | for walking right to left | off |

## Build it yourself

Arduino IDE 2 with the esp32 core 3.3.x (tested with 3.3.12). Libraries: **LonelyBinaryJogDeck** (from [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch > Include Library > Add .ZIP Library), **Lonely Binary Display** and **Lonely Binary GFX** (Library Manager or GitHub). PNG pictures are unpacked with the inflate in the ESP32-S3's ROM and JPEGs with the decoder in Lonely Binary GFX, so nothing else is needed.

| Setting in the **Tools** menu | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) (your pictures are kept there) |
| USB CDC On Boot | Disabled (upload on the UART port) |
| USB Mode | Hardware CDC and JTAG |

Or from the repo folder:

`arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/LightPainter`

- **Assets**: the built-in patterns, the menu animations and the fonts are made by `tools/make_assets.py` from `art/` and two SIL OFL fonts, JetBrains Mono Regular (menu) and Archivo ExtraBold (painted words). See the command above, in "Change it with AI".
- **Torn lines**: if the screen ever shows torn lines while painting, build with `-DLP_SPI_HZ=40000000` (about 67 columns a second).
- **Test interface**: Serial at **921600**. `u` `d` `c` `h` push UP, DOWN, press, hold; `U` / `D` hold UP / DOWN until sent again; `shot` sends the screen; `paintshot N` sends the screen N ms into the next painting; `dump` sends the chosen pattern; `info`; `sel N`; `set KEY VALUE`; `put PATH N` stores a file; `ls`; `rm`; `rebuild`. Every painting prints a line with the columns shown, the time and the columns per second.
