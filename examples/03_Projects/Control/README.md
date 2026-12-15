<p align="center"><img src="../../../docs/images/loops/control.gif" alt="Control: volume up and down, then the mode picker" width="760"></p>

<h1 align="center">Control</h1>

<p align="center"><b>A volume knob, media keys and scroll wheel for your computer.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

JogDeck becomes a keyboard for one hand: a volume knob, media keys, a scroll wheel, a video scrubber and a slide clicker, in five modes.
It works over Bluetooth (also on battery) or a USB cable, and there is nothing to install on the computer.
It only sends keys and never hears back, so the screen shows what it did, not the volume or the song.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked **UART**, click **Install** on **Control** and pick the port. It takes about a minute, and the page sets the special USB mode Control needs by itself.
The first time, check that the ESP32-S3 board's USB-C ports are at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

Then connect it to a computer, one of two ways:

- **Bluetooth**: open the computer's Bluetooth settings and add the keyboard called **JogDeck**. No PIN. After that it finds the same computer again by itself, after sleep too.
- **A cable**: plug the port marked **USB** into the computer. It is then a USB keyboard, mouse and media keys, and USB wins over Bluetooth while it is plugged in.

Control needs no Wi-Fi. Wi-Fi is only on while its settings page is open.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Control project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Control
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Control:
- Control.ino: which key each mode sends (send(), key(), mediaKey()), what the wheel does on each screen
  (wheel()), the mode picker, APPS (openApps()) and the settings page, the timings (STANDBY_AFTER, PICKER_TIMEOUT, sleep),
  the RGB light colour of each mode (GLOW), the settings-page fields, and the serial debug commands.
  Keys go over USB (USBHIDKeyboard, USBHIDConsumerControl, USBHIDMouse) or Bluetooth.
- ui.h / ui.cpp: every screen, drawn into the 284x76 framebuffer: the modes (enum Mode) and their table
  MODES (name, hint line, colours, icons, the word shown for UP / DOWN / press), the colour-block
  animation, the mode picker (its last card is APPS), and the PAIRING, OFFLINE, BATTERY LOW, SETUP and standby screens.
- ble_hid.h / ble_hid.cpp: the Bluetooth keyboard, media keys and mouse wheel (bleKey, bleMedia,
  bleWheel), pairing and reconnecting, and a fix for the ESP32 BLE library.
- assets.h: the fonts and icons as 4-bit bitmaps, made by tools/make_assets.py, do not edit by hand.
- Art: the icons are SVG path strings (32x32 viewBox) in ICON_PATHS and ICONS in tools/make_assets.py;
  the fonts are Archivo Black and Inter from Google Fonts. Rebuild with `pip install pillow fonttools`,
  then from the sketch folder `python3 tools/make_assets.py <folder with archivo.ttf and inter.ttf> > assets.h`.
  tools/preview.cpp builds the screens on a computer and saves each one as a picture.
- Sounds: an optional tiny click from JogDeck.speaker.tone() in act() in Control.ino.
- Saved data / settings: the chosen mode in Preferences ("control", key "mode"); JogDeckSettings fields
  "scroll", "blank", "sound", "bluetooth", "sleep", "forget"; the Bluetooth pairings.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS), USB Mode USB-OTG (TinyUSB), USB CDC On Boot
Disabled); change as little as you can; give me every changed file in full; if an icon or font changes, tell me
how to draw it and the command to rebuild assets.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want a sixth mode, BRIGHTNESS: UP makes my computer's screen brighter, DOWN darker"**: a new entry in enum Mode and MODES in ui.cpp, a GLOW colour and a case in send() in Control.ino (an icon in tools/make_assets.py if you want a new one).
- **"I want press in SCROLL mode to send Page Down instead of Home"**: send() and key() in Control.ino, and the hint and word for SCROLL in MODES in ui.cpp.
- **"I want the VOLUME mode in teal instead of orange"**: the VOLUME colours in MODES in ui.cpp and its GLOW colour in Control.ino.
- **"I want the screen to dim after 10 seconds, not 30"**: STANDBY_AFTER in Control.ino.

## How to use it

| Wheel | Does |
|---|---|
| UP | the mode's UP action; keep it pushed to repeat |
| DOWN | the mode's DOWN action; keep it pushed to repeat |
| press | the mode's key |
| hold | the mode picker |

| Mode | UP | DOWN | press |
|---|---|---|---|
| VOLUME | louder | quieter | mute |
| MEDIA | next track | last track | play / pause |
| SCROLL | scroll up | scroll down | back to the top (Home key) |
| TIMELINE | right arrow | left arrow | space (play / pause) |
| SLIDES | right arrow | left arrow | B (black screen in Keynote and PowerPoint; W or Esc on the settings page) |

- **Each push**: the colour block bites out to the left and shows +1, -1 or what it did (NEXT, MUTE, TOP...), the second line counts the pushes, and the RGB light on the board blinks in the mode's colour.
- **Mode picker** (hold): UP / DOWN move along the row of colour cards, press chooses. Hold again for the settings page. Untouched for 8 seconds, it closes by itself.
- **APPS** (the grey card after SLIDES in the picker): update Control, or install another JogDeck project, over Wi-Fi. The first time, it shows a code to set up Wi-Fi. Hold to come back; Wi-Fi goes off again. Bluetooth stays on meanwhile: a paired computer stays connected, or finds JogDeck again by itself.
- **No computer yet**: the screen says **PAIRING** (look for "JogDeck") or **SEARCHING** (for the computer it knows). UP, DOWN and press do nothing until a computer is there; hold still opens the picker. When one connects, **USB** or **BLUETOOTH CONNECTED** shows for a moment.
- **Standby**: 30 seconds untouched, the screen dims to the mode's name and a thin colour edge. The first touch only wakes it; it sends nothing.
- **Sleep**: on battery and untouched for 5 minutes (set on the settings page), it switches off. Push UP or press to wake it; Bluetooth reconnects in a second or two. It never sleeps while a USB computer or a charger is plugged in.
- **Battery low**: under 10 % and not charging, **BATTERY LOW** shows for a moment.
- **Saved**: the mode you chose, the settings and the paired computers stay after power-off.

## Settings page

Hold the wheel for the mode picker, then hold again: **SETUP** shows a code. JogDeck opens its own Wi-Fi, **JogDeck-XXXX**; scan the code with your phone to join it, then scan again to open the page. Press or hold to close it; Wi-Fi goes off again.

| Field | What it does | Default |
|---|---|---|
| Scroll per click (wheel notches) | how far each push scrolls in SCROLL, 1 to 10 | 2 |
| SLIDES press sends | B (black screen), W (white screen) or Esc (end the show) | B |
| Click sound | a tiny tick from the speaker on each push | off |
| Bluetooth | a Bluetooth keyboard called JogDeck when no USB computer is plugged in; takes effect after a restart | on |
| On battery, sleep after (minutes) | 1 to 60 | 5 |
| Pair a new computer | forgets the computers it knows and waits for a new one; it restarts | off |

## Build it yourself

Arduino IDE 2 with the esp32 core 3.3.x (tested with 3.3.12). Libraries: **LonelyBinaryJogDeck** (from [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch > Include Library > Add .ZIP Library), **Lonely Binary Display** and **Lonely Binary GFX** (Library Manager or GitHub). USB and Bluetooth come with the esp32 core.

| Setting in the **Tools** menu | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (upload on the UART port) |
| USB Mode | **USB-OTG (TinyUSB)**: needed for the computer to see a keyboard. With any other setting the sketch stops with an error. |

Or from the repo folder:

`arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=default examples/03_Projects/Control`

Uploads still go over the port marked UART; the port marked USB is the keyboard.

- **Assets**: `assets.h` is already made. To change a font, a size or an icon, see the command in "Change it with AI".
- **Preview on a computer**: from the sketch folder, `mkdir -p out && c++ -std=c++17 -I. tools/preview.cpp ui.cpp -o /tmp/preview && /tmp/preview out/` saves every screen as a 284 x 76 `.ppm` picture, no board needed.
- **Debug**: the Serial Monitor at **115200** on the UART port. `u` `d` `c` `h` push UP, DOWN, press, hold; `U` / `D` hold UP / DOWN; `1` to `5` go to a mode; `L` pretends a computer is connected; `i` frame time, memory, link, battery; `F` forgets the paired computers; `S` sleeps for 8 s; `shot` sends the screen.
