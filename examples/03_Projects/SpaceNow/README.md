<p align="center"><img src="../../../docs/images/project-spacenow.png" alt="SpaceNow: the ISS over the South Pacific on a world map with its track, 5,365 km away, the next visible pass in 2 hours 40 minutes at 21:14 from the south-west, 68 degrees high" width="760"></p>

<h1 align="center">SpaceNow</h1>

<p align="center"><b>A live window on space for your desk: where the ISS is now, and when to step outside and see it.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Six pages, like the screens of a mission control room:

1. **The space station.** The ISS (or China's Tiangong) moving over a world map, with its track behind and ahead, day and night, and your place. Over which country or sea it is (`ISS OVER SOUTH PACIFIC`), how far it is from you, how high and how fast, in turn. On the right, its next **visible pass** over you: `PASS IN 02:40`, `21:14 SW→NE`, `68° · 5 MIN`.
2. **People in space.** The number, big, and the names on each station, scrolling.
3. **Tonight's sky.** The Moon drawn as it really looks tonight (the right way round in the southern hemisphere too), how much of it is lit, when it rises or sets, when it gets dark, and the bright planets you can see: where and when they are highest.
4. **Space weather.** The Kp index now (0 to 9) and the last 24 hours as bars, what it means for the aurora, and the strongest flare on the Sun today.
5. **Asteroids.** How many pass the Earth today, and the closest: its name, its distance in Earth-Moon distances (`4.2× MOON`), its size compared with something you know (`BUS-SIZE`) and its speed. "PHA" (potentially hazardous) is a class astronomers use for watching, not a warning.
6. **Voyager.** How far Voyager 1 (or 2) is from the Earth, ticking up about 17 km every second, how long its signal takes to reach us and how many years it has been out there.

**Ten minutes before a visible pass** the light on the back slowly glows amber, a soft chime plays and the screen says `ISS PASS · GET OUTSIDE` with a countdown and the direction to face. **During the pass** an arrow on a compass tape and an elevation scale follow the station across the sky, with the time left. When a geomagnetic storm is strong enough for an aurora at your latitude, JogDeck chimes and shows the space weather page.

"Visible" means what you can really see: the station in sunlight, your sky dark (the Sun 6° below the horizon), and at least 10° above the horizon. The passes are worked out on JogDeck itself (SGP4, the model orbit elements are made for), five days ahead, for both stations.

### Where the data comes from

| What | From | How often |
|---|---|---|
| The stations' orbits (elements) | [CelesTrak](https://celestrak.org) | every 6 hours |
| People in space, and their station | [Launch Library 2](https://thespacedevs.com/llapi) by The Space Devs | twice a day (2 requests; its free tier allows 15 an hour) |
| Kp index and solar flares | [NOAA Space Weather Prediction Center](https://www.swpc.noaa.gov) | every 30 minutes |
| Today's asteroids | [NASA NeoWs](https://api.nasa.gov) | once a day |
| The station's position, the passes, day and night, the Moon, the planets, sunset and dark, Voyager | worked out on JogDeck | every second |

Your place is only used on JogDeck: it is never sent to any of these services. Voyager's distance comes from a fit to NASA JPL's Horizons positions for 2026 to 2028 (good to about a thousandth of the distance). No agency logos, patches or photos are used: stations, probes and people are named as text.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on SpaceNow and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code (`SCAN ME · SET CITY & TIME ZONE`). Scan it with your phone, pick your Wi-Fi on the page that opens, then choose your city (or type your latitude and longitude) and your time zone. JogDeck remembers them (other JogDeck programs use the same Wi-Fi list, up to 5 networks). Then it sets its clock and loads the data (`UPDATING`, a few seconds).

Everything is kept in flash. Without Wi-Fi the station keeps moving on the map from the elements it has (`NO WI-FI · ISS POSITION STILL LIVE`); elements older than three days are marked `ORBIT DATA 4 DAYS OLD`, since the position slowly drifts. The clock comes from the internet, so after a power cut JogDeck needs Wi-Fi once to start again.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the SpaceNow project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/SpaceNow
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in SpaceNow:
- SpaceNow.ino: the settings page fields (setup) and reading them (applySettings: the city or typed
  place, the time zone), the saved data (loadAll, keep), how often each source is asked (EVERY, RETRY,
  due, schedule) and taking the answers (takeAnswer), the wheel (onWheel) and the menu (menuItems,
  menuPress), pass alerts and aurora alerts (watch, magLat, kpNeeded), the light on the back (lights)
  and the chime (chime), the texts each page shows (issView, passListView, alertView, peopleView,
  peopleListView, skyView, skyListView, weatherView, weatherListView, rocksView, rocksListView,
  voyagerView, menuView, codeView, updatingView, offlineView), serial debug (fromSerial), setup(), loop()
- Net.h, Net.cpp: the requests in a background task (JOB_ORBIT CelesTrak, JOB_CREW Launch Library 2,
  JOB_WEATHER NOAA SWPC, JOB_ROCKS NASA NeoWs) and the pass search (JOB_PASSES)
- Parse.h, Parse.cpp: reading the answers (ArduinoJson): people and their station, Kp, flares, asteroids
- Orbit.h, Orbit.cpp: SGP4 for the stations, look angles from your place, the Earth's shadow, the
  visible pass search (findPasses), the Sun's position
- Sky.h, Sky.cpp: the Moon (position, phase), the planets, sunset, dark (Sun 12 degrees down), rise and
  set times, which planets are worth looking for tonight, Voyager's distance (a fit to JPL Horizons)
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the world map, day and night, the track,
  the compass tape, the Moon, the Kp bars, the lists, the menu; uiPlaceName (over which country or sea)
- Assets.h: the font (JetBrains Mono) and the small pictures, made by tools/make_assets.py (do not edit)
- Places.h: countries and seas on a 1-degree grid and the map's land dots, made by tools/make_places.py
  from Natural Earth (do not edit)
- cities.h: the cities on the settings page (their place and time zone); zones.h: the time zones
- tools/preview.cpp draws every screen on a computer into .ppm pictures; tools/orbit_test.cpp,
  tools/sky_test.cpp and tools/parse_test.cpp check the sums and the parsing on a computer
- Saved data / settings: JogDeckSettings fields city, place, where, tz, alertmin, alerts, kpalert, sound,
  light, auto, bright, nasakey. The data in Preferences "spacenow" (tle, crew, kp, flares, rocks and
  their times).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); ask CelesTrak at most every 2 hours and Launch
Library 2 only a few times a day; never send the user's place to any service; change as little as you
can; give me every changed file in full; then tell me how to flash it. No agency logos or photos.

My change: <describe it here>
```

### Ideas to try

- **"Add the Hubble Space Telescope as a third station"** — adds its catalogue number (20580) to `JOB_ORBIT` in Net.cpp, a third `Tle` and pass list in SpaceNow.ino, and a third step to the press on the station page.
- **"Count down the last minute of a pass alert with beeps"** — adds a `tone()` each second in the `M_ALERT` part of `watch()`.
- **"Show the distance in miles"** — changes the texts in `issView()` (and `rocksView()`, `voyagerView()`).
- **"Alert me only for passes higher than 40 degrees"** — adds a check on `p->maxEl` in `watch()`.

## How to use it

| Wheel | A page | Its list | Menu |
|---|---|---|---|
| UP / DOWN | the page before / after | move | move |
| press | its list (station page: its passes; Voyager: 1 ↔ 2) | back (station passes: on to the other station) | choose |
| hold | the menu | the menu | back |

On the station page, press once for the ISS's next passes, again for Tiangong, again for Tiangong's passes, and again for the ISS.

**The lists.** Station: the visible passes of the next five days (`TONIGHT 21:14 SW→NE 68° 5M`). People: days in space for each, the longest first. Sky: sunset, dark, the Moon, each planet (where and when it is highest), dawn and sunrise. Space weather: what Kp means for the aurora, by magnetic latitude, and the Kp your place needs (`HERE · NEED KP 7`). Asteroids: all of today's, closest first.

**Alerts.** The alert comes 10 minutes before a visible pass of the ISS (both changeable on the settings page, and in the menu). Any move of the wheel closes it. When the pass starts, the screen turns to the compass tape and the elevation scale until it ends. The aurora alert comes at most once in 6 hours.

**The menu** (hold the wheel):

| Item | Does |
|---|---|
| PHONE SETUP | the code to scan and the address of the settings page; any move goes back |
| ALERT | minutes before a pass: OFF, 5, 10, 15, 20, 30 |
| SOUND | OFF, LOW, MID, HIGH |
| AUTO PAGES | ON: the page changes every 20 seconds when the wheel is left alone |
| UPDATE NOW | asks every source again, with the progress on the screen |
| APPS | update SpaceNow, or install another JogDeck project, over Wi-Fi |
| VERSION | the version of SpaceNow |

After 2 minutes untouched, a list or the menu goes back to its page.

## Settings page

Menu PHONE SETUP shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| City | about 60 cities, or "Other place" to type your own | not set |
| Other place: name, latitude, longitude | for "Other place": a short name, and e.g. `-33.87, 151.21` | |
| Time zone | Automatic (the city's) or one from the list, summer time included | Automatic |
| Alert before a visible pass | minutes, 0 = off | 10 |
| Alerts for | the ISS, or the ISS and Tiangong | the ISS |
| Aurora alert | when the Kp is high enough for your latitude | on |
| Sound | Off, Low, Mid, High | Mid |
| Light on the back | at alerts | on |
| Change the page every 20 seconds | when left alone | off |
| Brightness (%) | 5 to 100 | 80 |
| NASA API key | optional: a free key from api.nasa.gov; without one the shared DEMO_KEY is used | |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/SpaceNow
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` (needs `pip install pillow`, JetBrains Mono from Google Fonts and the design's PNG assets). `Places.h` is made by `tools/make_places.py` from Natural Earth's 50m countries, marine areas and land (GeoJSON; needs `pip install pillow`).

**On a computer.**
`c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp Orbit.cpp -o /tmp/sn_preview && /tmp/sn_preview out/ iss.tle css.tle` draws every screen into `out/` as .ppm pictures (`tools/compare.py` puts them beside the design's).
`c++ -std=c++17 -O2 -I. tools/orbit_test.cpp Orbit.cpp -o /tmp/ot` checks positions and passes against other programs; `tools/sky_test.cpp` (with `Sky.cpp`) the Sun, Moon and planets; `c++ -std=c++17 -I. -I<ArduinoJson>/src tools/parse_test.cpp Parse.cpp -o /tmp/pt && /tmp/pt <folder of saved answers>` the parsing.

**Serial debug** (115200): `u` `d` `c` `h` up, down, press, hold; `i` status (Wi-Fi, the age of each source, both stations' position and next passes); `r` update now; then with Enter: `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`); `t 30` puts a test ISS pass 30 seconds from now (the alert shows at once, then the pass screen for 3 minutes; the arrow follows the real ISS); `k 7` sets a test Kp of 7 (the aurora alert, if your place needs 7 or less); `k off` goes back to the real Kp.

Data: CelesTrak ([celestrak.org](https://celestrak.org)); Launch Library 2 by The Space Devs ([thespacedevs.com](https://thespacedevs.com)); NOAA Space Weather Prediction Center; NASA NeoWs and JPL Horizons. Map: Natural Earth (public domain). Font: JetBrains Mono (SIL Open Font License 1.1).
