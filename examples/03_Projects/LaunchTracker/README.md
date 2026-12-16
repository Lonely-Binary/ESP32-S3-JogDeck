<p align="center"><img src="../../../docs/images/project-launchtracker.png" alt="LaunchTracker: Starship Flight 12, T-14:05:33 on flip tiles, GO, Saturday 20 December 07:30 from Starbase" width="760"></p>

<h1 align="center">LaunchTracker</h1>

<p align="center"><b>The next SpaceX launch counting down on your desk, like a departures board.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

The next Falcon 9, Falcon Heavy or Starship launch, counting down to the second on amber flip tiles: `T- 14:05:33`, the day and time in your own time zone, the launch site, and whether it is GO, on HOLD or still TBD. Push the wheel down for the next ten launches, the last ten with their results, and this year's numbers: launches per rocket, per month, and all time. Press on any launch for its mission, its booster (`B1093 · FLIGHT 18`, `B23 · S43`) and where it lands, what it is about, and a code to scan for the webcast.

An hour and ten minutes before a launch JogDeck chimes and shows `LAUNCH ALERT`. The last ten seconds fill the screen with big tiles, and at zero `LIFTOFF` flips in letter by letter while the rocket climbs off the screen, with a low rumble from the speaker and a flicker of the light on the back.

When a launch only has a day, a month or a quarter (`NET DEC 20`, `NET Q4`), it says so instead of counting down to a made-up second.

The launch data is [Launch Library 2](https://thespacedevs.com/llapi) by The Space Devs, free and without a key. Its free tier answers 15 requests an hour per address, so JogDeck asks for the list about every 10 minutes (every 5 near a launch), the year's numbers once a day, and a launch's details when you open them. The corner of the screen says how old the list is (`UPD 3M`). SpaceX, Falcon and Starship are named as text only; this project is not made by or with SpaceX.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on LaunchTracker and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code (`WELCOME TO LAUNCH TRACKER`). Scan it with your phone, pick your Wi-Fi and your time zone on the page that opens, and JogDeck remembers them (other JogDeck programs use the same Wi-Fi list, up to 5 networks). Then it sets its clock and loads the launches; that takes a few seconds.

The lists are kept in flash. With no Wi-Fi it shows what it has, marked `NO WI-FI`; a list older than an hour is marked `DATA 2H OLD`.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the LaunchTracker project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/LaunchTracker
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in LaunchTracker:
- LaunchTracker.ino: the settings page fields (setup) and reading them (applySettings), the saved lists
  (Saved, Stats, saveAll, loadAll), the request budget for the free tier (usedLastHour, mayAsk, waitMinutes;
  11 an hour for the program, 14 with what you ask for, a 429 answer stops it until the server says),
  when each list is asked for (schedule, upInterval) and taking the answers (takeAnswer), the details cache
  (cache, detailFresh), which launch is "next" (gone, listUpcoming, homeLaunch), the wheel (onWheel) and the
  menu (MenuItem, menuPress), alerts, the last ten seconds and the liftoff (watchLaunch), which sound plays
  when (play, makeSounds), the light on the back (lights), the texts each screen shows (homeView,
  listView, detailView, statsView, menuView, codeView, waitView, badgeOf, inText, dateText), the webcast
  code (makeQr), serial debug (fromSerial), setup() and loop()
- Net.h, Net.cpp: the requests to ll.thespacedevs.com in a background task (JOB_UPCOMING, JOB_PAST,
  JOB_YEAR, JOB_SSCOUNT, JOB_DETAIL), with the filter for Starship or Falcon
- Parse.h, Parse.cpp: reading the JSON (ArduinoJson): launches, a launch's details (booster, landing,
  webcast link, the first sentences of the description), the year's numbers, how precise the time is
  (Precision), shorter names for sites and pads (siteShort, padShort)
- Sounds.h, Sounds.cpp: every sound, made at start-up from sine waves and filtered noise with soft
  envelopes (the alerts' bell notes, the ticks, the liftoff rumble) and how loud each one peaks (SPEC)
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the split-flap cards (tile, drawFlap,
  FlipTiming: the same flip as the FlipClock project), the rockets (rocket) and the exhaust (plume), the home screen, the lists, details, stats, alert, the final ten (finalScreen), the liftoff
  (liftoffScreen, UI_LIFTOFF_MS), the menu, setup and about
- Assets.h: the fonts and the rockets, made by tools/make_assets.py (do not edit by hand)
- zones.h: the time zones on the settings page
- tools/preview.cpp: draws every screen on a computer into .ppm pictures, to check a change before flashing;
  tools/parse_test.cpp reads saved answers from the API on a computer
- Art: the rockets are drawn in tools/make_assets.py from their real proportions in metres (falcon_core,
  starship); to change them or the fonts, edit it, then `pip install pillow numpy matplotlib` and
  `python3 tools/make_assets.py BigShouldersDisplay[wght].ttf > Assets.h`.
  F66B (the big tiles) holds only digits; F26B only " -+:0123456789" and capitals.
- Saved data / settings: JogDeckSettings fields tz, show, alert1, alert2, final, sound, light, bright.
  The lists in Preferences "launchtrk" (up, past, stats).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); keep within 15 requests an hour to Launch Library 2;
change as little as you can; give me every changed file in full; if art changes, tell me how to rebuild
Assets.h; then tell me how to flash it. No SpaceX logos or mission patches: rockets are named as text.

My change: <describe it here>
```

### Ideas to try

- **"Alert me 24 hours before a Starship launch too"** — adds a third alert time in `watchLaunch()` in LaunchTracker.ino (and a field in `setup()`).
- **"Make the alert chime a little louder"** — changes the peak of `SND_ALERT_NEAR` in `SPEC` in Sounds.cpp.
- **"Make the liftoff light blue instead of orange"** — changes the `M_LIFTOFF` colours in `lights()`.
- **"Show only launches from Florida"** — adds a check on `site` in `listUpcoming()` in LaunchTracker.ino.

## How to use it

| Wheel | Next launch | Upcoming / past list | This year (3 pages) | Details (4 pages) | Menu |
|---|---|---|---|---|---|
| DOWN | the upcoming list | the next row; after the last, on | the next page; after the last, back to the next launch | the next page | move |
| UP | — | the row before; from the first, back | the page before | the page before | move |
| press | that launch's details | that launch's details | the next launch | back | choose |
| hold | the menu | the menu | the menu | back | back |

**Next launch.** The rocket (Starship in an amber tag, with an amber line along the bottom), the mission, and on the right how old the list is. The countdown on flip tiles (`T- 2D14:05:33` when it is more than a day away), its status (GO in green, HOLD in red, TBC, TBD), the day and time in your time zone and the site. A launch whose day is not fixed shows `NET DEC 20`, `NET DEC`, `NET Q4` with `TIME TBD` or `DATE TBD`. On HOLD the clock stops and the line says `WAS 07:30 · NEW TIME TBD`. After liftoff it counts up, `T+00:02:31`, until half an hour after.

**Upcoming, past.** Three rows at a time, the selected one lit (in warm amber for Starship). Upcoming shows `IN 14H` or `IN 2D 14H` and the date; past shows the date and the result: a tick for success, a cross for failure, a half for partial failure.

**Details.** 1 MISSION: the name, its type and orbit. 2 LAUNCH VEHICLE: the booster and its flight, or `B23 · S43` for Starship, and the landing (`DRONE SHIP LANDING`, `TOWER CATCH`, `LANDED: ASDS`). 3 ABOUT: the first sentences of the mission description, moving up a line every 3 seconds. 4 WATCH LIVE: a code to scan for the webcast with your phone, and `LIVE` while it is on. The details are asked for when you open them, then kept (6 hours, 20 minutes when the launch is close), so the next look costs no request.

**This year.** Launches this year with Falcon 9 / Falcon Heavy / Starship each and the success rate; a bar for each month (this month in amber); and all time: SpaceX launches and Starship flights.

**Alerts.** An hour and ten minutes before a launch with an exact time (both changeable, or off), JogDeck plays a soft bell (the 1-hour one quieter than the 10-minute one), the light on the back breathes amber, and `LAUNCH ALERT` shows with `T-09:58` and `IN 10 MIN` for a minute. Press for the next launch, or UP / DOWN to go back to where you were.

**The last ten seconds.** Big cards flip down, with a quiet tick each second (a little stronger in the last three) and a red pulse from the light. At zero `LIFTOFF` flips in, the rocket climbs off the screen on its plume and a low rumble swells and fades, then the next launch counts up from `T+`. A launch on HOLD or moved later stops it. Switch it off on the settings page.

**The menu** (hold the wheel):

| Item | Does |
|---|---|
| PHONE SETTINGS | the code to scan and the address of the settings page; any move goes back |
| SHOW | ALL, STARSHIP or FALCON: which launches are listed (asks for the list again) |
| ALERT SOUND | ON or OFF |
| APPS | update LaunchTracker, or install another JogDeck project, over Wi-Fi |
| UPDATE NOW | ask for the list now; says `WAIT 12M` when this hour's requests are used up |
| ABOUT | where the data comes from, and the version |

After 2 minutes untouched, JogDeck goes back to the next launch.

## Settings page

Menu PHONE SETTINGS shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Time zone | launch times are shown in this zone, summer time included | the first in the list |
| Launches | all SpaceX launches, Starship only, or Falcon 9 and Falcon Heavy only (SHOW in the menu) | all |
| First alert | minutes before, 0 = off | 60 |
| Second alert | minutes before, 0 = off | 10 |
| Last 10 seconds | the countdown and the liftoff on the full screen | on |
| Sound | Off, Low, Mid, High | Mid |
| Light on the back | at alerts and liftoff | on |
| Brightness (%) | 5 to 100 | 80 |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/LaunchTracker
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` (needs `pip install pillow numpy matplotlib` and Big Shoulders Display from Google Fonts): `python3 tools/make_assets.py BigShouldersDisplay[wght].ttf > Assets.h`. The rockets are drawn there from their real proportions.

**On a computer.** `c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/lt_preview && /tmp/lt_preview out/` draws every screen (and frames of the liftoff) into `out/` as .ppm pictures. `c++ -std=c++17 -I. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp -o /tmp/pt && /tmp/pt up.json past.json year.json detail.json` reads saved API answers. `c++ -std=c++17 -I. tools/sounds_test.cpp Sounds.cpp -o /tmp/lt_sounds && /tmp/lt_sounds out/` writes every sound as a .wav to listen to.

**Serial debug** (115200): `u` `d` `c` `h` up, down, press, hold; `i` status (Wi-Fi, requests this hour, the list); `r` update now; then with Enter: `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`); `t 70` makes the next launch 70 seconds away, to see the last ten and the liftoff (`t 615` shows the 10-minute alert first); `t off` ends it.

Data: Launch Library 2 by The Space Devs ([thespacedevs.com](https://thespacedevs.com)), free tier. Font: Big Shoulders Display (SIL Open Font License 1.1).
