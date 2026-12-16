<p align="center"><img src="../../../docs/images/project-macdeck.png" alt="MacDeck: CPU 37 %, memory 68 %, 312 GB free, 12 MB/s down, battery 84 %, with a minute of history under each" width="760"></p>

<h1 align="center">MacDeck</h1>

<p align="center"><b>Your Mac at a glance, and a lever for it: CPU, memory, disk, network and battery, live, plus mute, keep awake, lock and more on the wheel.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#the-mac-app-jogdeck-helper">Get the Mac app</a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

JogDeck sits next to your Mac like the instrument panel of a quiet machine: green phosphor numbers on a
dot grid, a minute of history under each one. Every second it shows CPU (every core), memory pressure in
the same green, yellow and red as Activity Monitor, disk space and speed, network up and down with Wi-Fi
signal, and the battery's charge, health and cycles. Press on CPU or MEMORY for the three programs using the
most.

The CONTROLS page turns the wheel into a lever for the Mac: **mute the microphone** (the light on the back
glows red and a red microphone stays in the corner, handy in meetings), keep the Mac awake, Focus, lock the
screen, turn the display off, take a screenshot, switch dark mode, eject external drives and empty the
Trash (it asks twice, with the size). It also warns you, with a soft chime: disk nearly full, memory
pressure red, battery low, one program at 100 % CPU for five minutes, or no Time Machine backup for a week.
When the Mac sleeps, JogDeck shows a quiet clock: MAC ASLEEP.

## The Mac app: JogDeck Helper

MacDeck needs a small menu-bar app on the Mac, **JogDeck Helper**. It reads the numbers and runs the
actions. It is signed and notarised by Apple: download it, open the disk image, drag it into
Applications and open it. No Terminal, no Python.

**Download: [JogDeckHelper.dmg](https://github.com/Lonely-Binary/ESP32-S3-JogDeck/releases/latest/download/JogDeckHelper.dmg)**
from the [latest release](https://github.com/Lonely-Binary/ESP32-S3-JogDeck/releases/latest) (the JogDeck shows a QR code
for the release page the first time). macOS 13 or newer, Apple silicon or Intel.

The first time, the Helper's welcome window says what it needs and why:

| Permission | Only for |
|---|---|
| Local Network | finding and talking to your JogDeck on the Wi-Fi |
| Accessibility | lock screen and screenshot |
| Automation (System Events, Finder) | dark mode, and emptying the Trash |

Keep awake, microphone mute, display off and eject need nothing. Every action has its own switch in the
Helper's menu; Empty Trash starts switched off. Focus has no switch macOS lets apps use, so you make two
Shortcuts once: **JogDeck Focus On** and **JogDeck Focus Off** (action *Set Focus*, Do Not Disturb, Turn
On / Turn Off). Without them the FOCUS control says NO SHORTCUTS.

Left out of 1.0 because macOS has no public way to read them: CPU and GPU temperatures, fans, GPU use and
power draw. Trash size and Time Machine need Full Disk Access for the Helper; without it they show as
unknown.

**Pairing.** JogDeck and the Helper find each other by themselves (both on the same Wi-Fi). The first
time, both show the same 4-digit code: press the wheel on JogDeck and click Confirm on the Mac. From then
on every message is signed with the key they made together, JogDeck accepts actions only from its own Mac,
and the Helper runs only its fixed list of actions, never anything else. How it works:
[PROTOCOL.md](PROTOCOL.md). The Helper's source is in [`mac/JogDeckHelper`](../../../mac/JogDeckHelper).

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer,
plug a USB-C cable into the port marked UART, click Install on MacDeck and pick the port. It takes about a
minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

If JogDeck does not know your Wi-Fi yet, it shows `JogDeck-XXXX` and a QR code: join it with your phone
and choose your home Wi-Fi. Then it shows GET THE HELPER: install JogDeck Helper on the Mac and pair.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open
links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the MacDeck project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/MacDeck
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in MacDeck:
- MacDeck.ino: APP_VERSION; settings page fields (declareSettings, readSettings); what the Mac sends
  (struct Mac, onMessage: stats, alert, done); the 60-second history (pushHistory); the pages and the
  wheel (wheel, nextPage, the CONTROLS actions in runAction, the trash question M_CONFIRM); the menu
  (ITEMS, menuPress); what each screen shows (fillPages, loop); the light on the back (backLight);
  sounds (play); serial test commands (serialCommands)
- Link.cpp / Link.h: the connection to the Mac app: TCP port 8091, Bonjour _macdeck._tcp, pairing with a
  4-digit code, signed lines. Follows PROTOCOL.md exactly; change both sides together or not at all
- Crypto.cpp: SHA-256, HMAC and X25519 for the pairing (do not change)
- Ui.h: UiView, everything a screen shows, and the screen names (UI_OVERVIEW ... UI_MESSAGE)
- Ui.cpp: every screen drawn pixel by pixel into the 284x76 RGB565 buffer with the design's x, y, sizes
  and colours (TEAL #4CF5CF, DIM #2C9C84, TRACK #0E2B25, AMBER #FFB547, RED #FF4D5E); text is Share Tech
  Mono with a dim "8" behind big digits; bright things glow (the glow layer, K_TEXT, K_BAR)
- Sounds.cpp: the soft chimes, made as WAVs at start-up (sine notes, no beeps)
- Assets.h: background, font bitmaps, icons, the QR code: made by tools/make_assets.py (do not edit)
- tools/preview.cpp draws every screen on a computer; tools/fake_mac.py stands in for the Mac app
- The Mac app (Swift) is in mac/JogDeckHelper of the same repository.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; keep sounds soft; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"Start on the CONTROLS page with MIC selected"** — sets `page` to `UI_CONTROLS` and `action` to `A_MIC` at the top of MacDeck.ino.
- **"Make the microphone light on the back brighter"** — changes `r = 40` in `backLight()`.
- **"Leave out the battery temperature"** — in `fillPages()`, always set `v.temp[0] = 0`.
- **"Turn the screen down while the Mac sleeps"** — in `loop()`, call `JogDeck.brightness(10)` on the `UI_ASLEEP` branch and `cfg.bright` again on the others.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | the previous / next page: OVERVIEW, CPU, MEMORY, DISK, NETWORK, BATTERY (only on a Mac with a battery), CONTROLS. On CONTROLS they move between the actions, and past the last one back to OVERVIEW |
| press | CPU or MEMORY: the top 3 programs (any move goes back); CONTROLS: run the action; an alert: dismiss it |
| hold | the menu |

**The pages** (the ticks on the right show which one)

| Page | Shows |
|---|---|
| OVERVIEW | CPU %, memory used % (green, yellow or red with the memory pressure), GB free on the startup disk, download speed and battery, each with the last minute as 16 bars |
| CPU | the total, the last minute as a curve, and a bar per core: performance cores (P) and efficiency cores (E) |
| MEMORY | memory pressure (NORMAL, ELEVATED, CRITICAL) and its bar, GB used of the total, swap |
| DISK | GB free with a bar, read and write speed, the first external drive |
| NETWORK | download and upload with a minute of curves, Wi-Fi signal, traffic since the Mac started |
| BATTERY | charge, charging or not, time to full or left, health (maximum capacity), cycles, temperature |
| CONTROLS | AWAKE, MIC, FOCUS, LOCK, SCREEN, SNAP, THEME, EJECT, TRASH. A short check animation when done; if the Mac could not, the reason in amber (OFF IN HELPER, NEEDS ACCESS, ...) |

**Alerts** come up by themselves with a soft chime (amber, or red for memory) and a slow glow on the back;
press to dismiss. Each comes once and again only after it has cleared. Switch them off with ALERTS in the
menu.

**The menu** (hold). UP / DOWN to move, press to choose, hold to leave.

| Item | Does |
|---|---|
| BRIGHTNESS | 30, 50, 70, 100 % |
| SOUND | the chimes on or off |
| ALERTS | on or off |
| PAIRING | pair a new Mac: the next Helper that asks shows a code (hold to go back; the old Mac stays paired until a new one is confirmed) |
| PHONE SETTINGS | the address and QR code of the settings page; move the wheel to come back |
| APPS | update MacDeck, or install another JogDeck project, over Wi-Fi |

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the address shown with PHONE SETTINGS.
Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Name | what JogDeck Helper calls this JogDeck, e.g. Desk JogDeck | JogDeck |
| Sound | the soft chimes | on |
| Volume | 5 to 80 | 30 |
| Alerts | disk, memory, battery, CPU and backup alerts | on |
| Screen brightness | percent | 70 |

## Build it yourself

Arduino IDE 2 with the esp32 board package 3.3.x (tested with 3.3.12). Libraries:

- **LonelyBinaryJogDeck**: [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch → Include Library → Add .ZIP Library
- **Lonely Binary Display**, **Lonely Binary GFX** and **ArduinoJson** (7.x): Library Manager

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/MacDeck
```

**Assets.** `Assets.h` is made from the design folder (background, icons, the done animation) and the font
in `tools/fonts` by `python3 tools/make_assets.py <design folder> > Assets.h` (needs
`pip install pillow qrcode`; `HELPER_URL=... ` before it changes the QR code's address).

**Preview on a computer.** From the sketch folder:
`c++ -std=c++17 -I. tools/preview.cpp Ui.cpp -o /tmp/md_preview && /tmp/md_preview out/` writes every screen
with the design's sample numbers; `python3 tools/compare.py out/ <design>/screens/1x sheet.png` compares them
with the design. `tools/crypto_test.cpp` checks the cryptography against the RFC test vectors.

**Without the Mac app.** `python3 tools/fake_mac.py <jogdeck ip>` (needs `pip install cryptography`) pairs like
the Helper (press the wheel when the codes match), sends made-up numbers every second and answers every action.

**Serial debug** (115200). `s` status; `u` `d` `c` `h` up, down, press, hold; `a` a test alert; `forget`
forget the paired Mac; `shot` the screen as raw RGB565.

Font: Share Tech Mono (SIL Open Font License 1.1, in `tools/fonts`). Design: JogDeck MacDeck, "Direction B -
Phosphor VFD".
