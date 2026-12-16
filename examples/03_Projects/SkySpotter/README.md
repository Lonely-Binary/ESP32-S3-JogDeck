<p align="center"><img src="../../../docs/images/project-skyspotter.png" alt="SkySpotter: QFA81, Sydney to Singapore, Qantas A330-300 at 37000 ft, 12 km north-east" width="760"></p>

<h1 align="center">SkySpotter</h1>

<p align="center"><b>The planes over your home, on a glass-cockpit screen on your desk.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Hear a plane and look up: SkySpotter already shows it. The nearest plane fills the screen: its shape turned to where it is flying (a narrow-body, wide-body, A380 or 747, turboprop, business jet, light aircraft, helicopter or freighter), the callsign, the route (`SYD — SIN`), the airline and type, the altitude and how far away it is and in which direction. Push the wheel down for a radar with every plane around you, then a list by distance. Press on a plane for its flight, its speed, heading and climb, what kind of aircraft it is (seats, range, first flight and a line about it), and a code to scan for photos of that very aircraft on your phone.

Today's numbers count every plane that passed: how many, the five most seen types, the classes, the day's records (highest, fastest, closest) and a chart of the 24 hours.

When a plane comes over low (within 3 km and below 20,000 ft) the screen lights up with `OVERHEAD`, a soft whoosh and a magenta glow from the light on the back. A rare visitor gets its own alert: an A380, a 747, a giant freighter, a military or rescue flight, or a plane squawking an emergency.

Positions come from [adsb.lol](https://adsb.lol), an open network of receivers run by volunteers: no key, but 500 requests a day per address. SkySpotter spreads them over the day (about every three minutes), asks every 20 seconds while you use the wheel or a plane comes close, and moves each plane along its track in between. Routes come from [adsbdb.com](https://www.adsbdb.com) and are kept in memory only. No photos are stored on JogDeck: airlines and types are named as text.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on SkySpotter and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code (`SET YOUR SKY`). Scan it with your phone, pick your Wi-Fi, then type where you are: a city (`Sydney`) or a latitude and longitude (`-33.95, 151.18`; long-press a spot in a map app to copy it). JogDeck remembers them (other JogDeck programs use the same Wi-Fi list, up to 5 networks).

**Your location stays on JogDeck.** It is kept in its flash, never shown in logs, and sent only to adsb.lol, rounded to 0.01 degree (about 1 km). A city name is looked up once at Open-Meteo.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the SkySpotter project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/SkySpotter
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in SkySpotter:
- SkySpotter.ino: the settings page fields (setup) and reading them (applySettings, applyWhere: a city or
  "lat, lon"), the request budget for adsb.lol (gapMs: the requests left spread over the time left, every
  20 s while the wheel is used or a plane is close, closeCall), asking (schedule) and taking the answers
  (takeAnswer), moving planes along their track between answers (now, updateSeen), the airliner filter
  (isAirliner), the routes kept in memory (routes, wantRoute, routeOf), today's numbers (Today,
  countPlanes, todaySave, todayLoad), alerts (watchSky, rareOf, startAlert), the sounds (makeWhoosh,
  alertSound), the light on the back (lights), the wheel (onWheel) and the menu (MenuItem, menuPress), the
  texts each screen shows (planeInto, nearestView, radarView, listView, detailView, statsView, alertView,
  menuView, codeView, skyView), the photo code (makeQr), serial debug (fromSerial), setup() and loop()
- Net.h, Net.cpp: the requests in a background task: adsb.lol positions (JOB_PLANES), adsbdb.com routes
  (JOB_ROUTE), Open-Meteo place search (JOB_PLACE)
- Parse.h, Parse.cpp: reading the JSON (ArduinoJson): planes (which are skipped: ground vehicles, towers),
  routes, places, "lat, lon"
- Types.h, Types.cpp: the aircraft types (TYPES: name, class, seats, range, first flight, a line about it,
  rare or not), the class of an unknown type (typeClass), freight airlines (cargoOperator), rescue
  callsigns (rescueCallsign)
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the aircraft shapes turned to any heading,
  the nearest plane, radar, list, details, today, the alerts, empty sky, menu, setup and about
- Assets.h: the fonts and aircraft shapes, made by tools/make_assets.py (do not edit by hand)
- zones.h: the time zones on the settings page
- tools/preview.cpp: draws every screen on a computer into .ppm pictures, to check a change before flashing;
  tools/parse_test.cpp reads saved API answers on a computer
- Saved data / settings: JogDeckSettings fields where, radius, dunit, aunit, tz, face, show, over, overkm,
  rare, sound, light, bright, dim, key. The found place in Preferences "skyspotter"; today's numbers in
  /skyspotter/today.bin on the files partition.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); stay within adsb.lol's daily requests (gapMs);
never print or send the location unrounded; change as little as you can; give me every changed file in
full; if art changes, tell me how to rebuild Assets.h; then tell me how to flash it. No airline logos,
liveries or photos on the screen: airlines and types are named as text.

My change: <describe it here>
```

### Ideas to try

- **"Add the Boeing 737 MAX 10 and the Airbus A321XLR"** — adds two lines to the `TYPES` table in Types.cpp.
- **"Make the overhead alert a short beep instead of the whoosh"** — changes `alertSound()` in SkySpotter.ino.
- **"Alert me for every Qantas flight"** — adds a check on the callsign in `rareOf()` in SkySpotter.ino.
- **"Show the speed in km/h"** — changes `w.speed` in `detailView()` and the label in Ui.cpp.

## How to use it

| Wheel | Nearest | Radar | List | Today (4 pages) | Details (4 pages) | Menu |
|---|---|---|---|---|---|---|
| DOWN | the radar | the list | the next plane; after the last, today | the next page; after the last, the nearest | the next page | move |
| UP | today's chart | the nearest | the plane before; from the first, the radar | the page before; from the first, the list | the page before | move |
| press | its details | the nearest's details | that plane's details | the nearest | back | choose |
| hold | the menu | the menu | the menu | the menu | back | back |

**Nearest.** A dashed ring with the plane's shape turned to its heading (amber for a helicopter or light aircraft flying low), the callsign, the route, and the airline or registration with the type. On the right the altitude with a small arrow when it climbs or descends, and the distance with its direction (`12 KM NE`). A flight without a known route says `ROUTE UNKNOWN`, a helicopter or light aircraft `LOCAL FLIGHT`. `SYNC` spins while new positions load; `OFFLINE · 4 MIN` and grey numbers mean the last answer is getting old.

**Radar.** The half of the sky in front of you (the top faces north; turn it on the settings page to where your window looks), rings at half and full range, a turning sweep. The nearest plane is magenta with its callsign, the others cyan arrows pointing where they fly.

**List.** Three planes at a time, nearest first: callsign, type, altitude (`FL370` above 18,000 ft) and distance.

**Details.** 1 FLIGHT: airline, the route with the cities and how far along it is, and whether it is climbing, cruising or descending. 2 FLIGHT DATA: altitude, ground speed (knots), heading, climb rate and squawk. 3 AIRCRAFT: the type's full name, seats, range, first flight and a line about it. 4 PHOTOS: the registration and a code to scan; your phone opens the photos of that aircraft on planespotters.net.

**Today.** How many planes passed within your range and the five most seen types; the classes; the records (highest, fastest, closest); planes per hour over the 24 hours, the busiest hour lit. Saved to flash every 15 minutes, started afresh at midnight.

**Alerts.** Overhead: within 3 km (1 to 10 on the settings page) and below 20,000 ft, at most once every 30 minutes for the same plane. Rare: an A380, 747, An-124, Beluga, Dreamlifter, military, rescue or emergency, once a day for the same plane. Each shows for 6 seconds; press for its details.

**The menu** (hold the wheel):

| Item | Does |
|---|---|
| PHONE SETUP | the code to scan and the address of the settings page; any move goes back |
| SHOW | ALL or AIRLINERS: hide light aircraft, helicopters and business jets |
| ALERT SOUND | ON or OFF |
| APPS | update SkySpotter, or install another JogDeck project, over Wi-Fi |
| ABOUT | where the data comes from, and the version |

After 2 minutes untouched, JogDeck goes back to the nearest plane (the radar stays, if you left it there).

## Settings page

Menu PHONE SETUP shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Your location | a city, or latitude, longitude | — |
| Range (km) | how far around you, 10 to 50 | 25 |
| Distances in | kilometres, nautical miles or miles | kilometres |
| Altitudes in | feet or metres | feet |
| Time zone | when a new day starts for today's numbers | the first in the list |
| Top of the radar faces | north, north-east … north-west | north |
| Show | all aircraft or airliners only (SHOW in the menu) | all |
| A plane overhead | the overhead alert | on |
| Overhead within (km) | 1 to 10 | 3 |
| Rare types… | the rare alert | on |
| Sound | Off, Low, Mid, High | Mid |
| Light on the back | at alerts | on |
| Brightness (%) | 5 to 100 | 80 |
| Screen off after | minutes untouched, 0 = never; alerts switch it on | 0 |
| adsb.lol API key | optional: a free key from [adsb.lol/mmb](https://www.adsb.lol/mmb) gives more requests a day, so it updates more often | — |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/SkySpotter
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` from the Rajdhani font files (`pip install pillow`): `python3 tools/make_assets.py <folder with rajdhani-latin-500-normal.woff2 and -700-> > Assets.h`. The aircraft shapes are written in the script.

**On a computer.** `c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/sky_preview && /tmp/sky_preview out/` draws every screen into `out/` as .ppm pictures. `c++ -std=c++17 -I. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp Types.cpp Ui.cpp -o /tmp/pt && /tmp/pt planes.json route.json place.json` reads saved API answers.

**Serial debug** (115200): `u` `d` `c` `h` up, down, press, hold; `i` status (Wi-Fi, requests left, the planes; never the location); `f` ask for positions now; `o` / `r` a test overhead / rare alert with the nearest plane; then with Enter: `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`).

Data: positions from [adsb.lol](https://adsb.lol) (Open Database License, ODbL 1.0); routes and airlines from [adsbdb.com](https://www.adsbdb.com) (built on PlaneBase data and the route data of David Taylor and Jim Mason; kept in memory, never stored); place search by [Open-Meteo](https://open-meteo.com) (CC BY 4.0). Photo links go to [planespotters.net](https://www.planespotters.net). Font: Rajdhani by Indian Type Foundry (SIL Open Font License 1.1).
