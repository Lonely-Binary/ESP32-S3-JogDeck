<p align="center"><img src="../../../docs/images/project-agentlight.png" alt="AgentLight: NEEDS YOU in an orange lightbox, RUN rm -rf dist under it, CLAUDE 04:12 nebula-api on the right" width="760"></p>

<h1 align="center">AgentLight</h1>

<p align="center"><b>A status light for your AI coding agent: one glance tells you if it needs you.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#set-it-up-with-ai">Set it up with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

You give **Claude Code** or **Codex** a task, turn to something else, and keep looking back at the terminal: is it done? Is it waiting for me? AgentLight sits next to the keyboard and says it from across the desk:

| On the screen | When | Light on the back | Sound |
|---|---|---|---|
| `THINKING` and the task, a blue wave | it is working out what to do | blue, breathing slowly | none |
| `EDIT src/main.cpp`, `RUN npm test`, `READ`, `FIND`, `WEB`, `TASK` | it is using a tool | cyan | none |
| **`NEEDS YOU`** in an orange lightbox, and what it wants to do | it asks for permission, or asks you a question | orange, breathing | two notes, again after a minute |
| `DONE`, the time it took, how many files changed | the turn is finished (3 seconds) | green for 3 seconds | a ding |
| `ERROR` and why (rate limit, ...) | the turn stopped with an API error | red | a low note |
| the clock and date, the last 3 sessions with how they ended (`JogDeck  DONE 3m`), and today's `DONE`, agent time and longest turn | every session idle | off | none |
| `OFFLINE`, waiting dots | nothing heard from the computer for a while | off | none |

Up to 4 sessions at once, from one computer or several. JogDeck picks the screen itself: a session that needs you, then an error, then a fresh `DONE`; with two or more at work, the list (waiting ones first, each row with its state, project, file or prompt, and time); with one, that one big; with none, the idle screen. Prompts in letters the screen has no font for (Chinese, Japanese ...) are not shown. On the right of every screen: the tool (`CLAUDE` or `CODEX`), the time this turn has taken, and the project folder.

Version 1 only shows. It cannot approve or deny from the wheel yet (the screen has room kept for `PRESS ALLOW / DOWN DENY`).

## Install

**1. The program.** Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on AgentLight and pick the port.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

**2. Wi-Fi.** The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code. Scan it with your phone and pick your Wi-Fi (other JogDeck programs share it). JogDeck must be on the same network as the computer the agent runs on.

**3. The computer.** JogDeck now shows `SET UP` with a command like `curl 192.168.1.23:8080|sh`. Type it into a terminal on the computer (macOS or Linux; needs `python3`, on a Mac `xcode-select --install` if it is missing). It:

- downloads the small script `agentlight.py` from JogDeck into `~/.agentlight/`,
- adds AgentLight's hooks to `~/.claude/settings.json` (Claude Code) and/or `~/.codex/config.toml` (Codex), whichever you have, keeping your own settings and a copy of each file as it was (`*.agentlight-backup`),
- sends one test: JogDeck shows `DONE` for a moment.

Then start a new Claude Code or Codex session. In Codex, type `/hooks` once and trust the AgentLight hooks (Codex asks before running any hook).

Undo: `python3 ~/.agentlight/agentlight.py uninstall`. Try it: `python3 ~/.agentlight/agentlight.py test` plays thinking, edit, run, NEEDS YOU and DONE on JogDeck; `... status` prints what JogDeck shows.

**Windows.** Install Python 3, open `http://<JogDeck's address>:8080/agentlight.py` in a browser, save it, then in a terminal: `python agentlight.py install --host <JogDeck's address>:8080`.

### What Claude Code and Codex can show

| | Claude Code | Codex 0.124 or newer | older Codex (`notify`) |
|---|---|---|---|
| THINKING with the task | yes | yes | no |
| EDIT / RUN / READ ... | every tool | shell commands, file patches, MCP tools (not web search) | no |
| NEEDS YOU | permission requests, questions (`AskUserQuestion`), plan approval | permission requests | no |
| DONE | yes, with files changed | yes, with files changed | yes (`--codex-notify`) |
| ERROR | API errors (rate limit, ...) | no (Codex has no hook for it) | no |

The hooks run in the background (`async`): AgentLight never slows the agent down, and if JogDeck is off nothing happens. Things the agents do not tell: when you approve a long command, `NEEDS YOU` stays until that command finishes; when you deny one, it clears at the agent's next step. The context bar under the time is drawn only if a tool sends `ctx`; the hook does not.

**Privacy.** Only short words travel, on your own network: the project folder's name, the first 80 characters of your prompt, the tool and its file or command. Nothing goes to the internet. To keep prompts off the network, set `"text": false` in `~/.agentlight/config.json`.

## Set it up with AI

Paste this into Claude Code or Codex on the computer (with JogDeck showing `SET UP`):

```text
Set up my JogDeck AgentLight for Claude Code on this computer. JogDeck is a desk status light on my
Wi-Fi; its screen shows its address, e.g. 192.168.1.23:8080 (ask me for it). Download
http://<address>/agentlight.py (a Python 3 script, read it first), save it as ~/.agentlight/agentlight.py and
run: python3 ~/.agentlight/agentlight.py install --host <address> --claude
It adds async hooks to ~/.claude/settings.json and keeps a backup. Show me what it changed, then run
python3 ~/.agentlight/agentlight.py test and ask me whether JogDeck showed THINKING, EDIT, RUN, NEEDS YOU and DONE.
The guide: https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/AgentLight
```

For Codex use `--codex` instead of `--claude` (and trust the hooks with `/hooks`).

### Change it with AI

Paste this into any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the AgentLight project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/AgentLight
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in AgentLight:
- AgentLight.ino: the event format (comment at the top), the settings page (declareSettings, readSettings),
  sessions (Session, applyEvent: one event from the computer; tickSessions: DONE turns idle, reminders,
  forgetting old sessions; ordered: the list order), the web server on port 8080 (handleEvent, handleStatus,
  handleInstaller: the curl | sh text, handleScript), sounds (chime), the light on the back (backLight),
  the menu (ITEMS, menuValues, menuPress), the wheel (wheel), what to show (loop), serial test commands
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, icons (IC_*), text and cutting it to fit (fit,
  fitPath), the glow (glow), NEEDS YOU (drawWaiting, also the kept version-2 layout), drawThinking,
  drawWorking, drawDone, drawError, drawIdle (every session idle), drawIdleSession, drawList, drawSetup, drawOffline, drawMenu, the right column (rightCol)
- Assets.h, Companion.h: made by tools/make_assets.py (fonts; and tools/agentlight.py, which JogDeck serves)
- tools/agentlight.py: the computer script: hook events to JogDeck events (event_from_hook, tool_step),
  sending (post), installing into Claude Code and Codex (install_claude, install_codex), test, status
- tools/preview.cpp: draws every screen on a computer, to check a change before flashing

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if tools/agentlight.py changes, rebuild Companion.h with tools/make_assets.py; then tell me
how to flash it.

My change: <describe it here>
```

Ideas: **"Flash the whole screen orange every 10 seconds while it waits"** (drawWaiting in Ui.cpp). **"Play a different chime for Codex"** (chime in AgentLight.ino). **"Show RUN commands in yellow"** (drawWorking in Ui.cpp). **"Report my own build script too"**: POST an event from it (below).

## How to use it

| Wheel | One session | The list | Menu |
|---|---|---|---|
| UP / DOWN | the previous / next session | move | move |
| press | quiet the alert (`NEEDS YOU` becomes an outline, no more chimes; `ERROR` clears); with no alert, the list | show that session | choose |
| hold | the menu | the menu | back |

On the idle screen any move opens the list. What you choose with the wheel stays for a minute after you last touch it; then JogDeck chooses again. A new `NEEDS YOU` always comes to the screen at once.

**The menu** (hold the wheel; it closes by itself after 20 seconds):

| Item | Does |
|---|---|
| PHONE SETTINGS | the `SET UP` screen again: the code for the settings page, and the command for another computer. Move the wheel to go back |
| SOUNDS | ON / OFF |
| QUIET HOURS | on (`22-08`) / OFF: in those hours, light only, no sound |
| BRIGHTNESS | 30, 50, 70, 100 % |
| APPS | update AgentLight, or install another JogDeck project, over Wi-Fi |

Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi. A session the computer has not mentioned for 30 minutes leaves the screen (2 hours for one that waits for you). JogDeck does not sleep: it has to stay on Wi-Fi to hear the computer, so keep it on USB power.

## Settings page

PHONE SETTINGS shows the code (the page is also at `http://jogdeck.local`).

| Field | What it does | Default |
|---|---|---|
| Sound | the chime, the ding and the low note | on |
| Volume | 5 to 80 | 30 |
| Remind after a minute | `NEEDS YOU` chimes once more if nobody answers | on |
| Quiet hours, From, To | light only, no sound, between these times | off, 22:00 to 08:00 |
| Screen brightness (%) | 5 to 100 | 70 |
| Light on the back | Off, Low, High | High |
| Forget a session after (minutes) | 5 to 240 | 30 |

The clock uses the time zone of the computer that last sent an event.

## For other tools: the events

Anything on your network can drive AgentLight, one JSON event per `POST`:

```bash
curl -s -m 2 -H 'Content-Type: application/json' http://192.168.1.23:8080/api/agent \
  -d '{"id":"build-1","agent":"claude","project":"firmware","state":"working","verb":"RUN","target":"make all"}'
```

`state` is `thinking`, `working`, `waiting`, `done`, `error`, `idle` or `end` (the session leaves). Other fields: `verb`, `target`, `text`, `paths` (files changed, counted for DONE), `new` (a new turn: the clock restarts), `ctx` (0 to 100), `t` (your time in ms: older events are dropped), `tz` (minutes east of UTC). The full list is at the top of `AgentLight.ino`. `GET /api/agent` returns, as JSON, the sessions JogDeck shows. JogDeck answers `{"ok":true}`, or `400` with the reason; it keeps no password, so use it on a network you trust.

## Build it yourself

Arduino IDE 2 with the esp32 board package 3.3.x (tested with 3.3.12). Libraries:

- **LonelyBinaryJogDeck**: [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch → Include Library → Add .ZIP Library
- **Lonely Binary Display** and **Lonely Binary GFX**: Library Manager, or GitHub
- **ArduinoJson** 7: Library Manager

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/AgentLight
```

**Assets.** `Assets.h` (the fonts) and `Companion.h` (`tools/agentlight.py`, which JogDeck hands out) are made by `tools/make_assets.py`: `pip install pillow fonttools`, get Oswald and JetBrains Mono from Google Fonts, then from this folder `python3 tools/make_assets.py "Oswald[wght].ttf" "JetBrainsMono[wght].ttf"`. Run it again after changing `agentlight.py`.

**On a computer.** `c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/al_preview && /tmp/al_preview out/` draws every screen into `out/` as .ppm pictures.

**Serial** (115200): `s` status (Wi-Fi, address, sessions); `ev {"id":"a","state":"waiting","verb":"RUN","target":"npm test"}` acts as if the computer had sent that event.

Design: "ON AIR lightbox". Fonts: Oswald and JetBrains Mono (SIL Open Font License 1.1). Claude Code and Codex are named only to say what AgentLight works with; it is not made by or connected with their makers.
