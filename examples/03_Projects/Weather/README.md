<p align="center"><img src="../../../docs/images/loops/weather.gif" alt="Weather: rain now, then 24 hours, 7 days and details slide past" width="760"></p>

<h1 align="center">Weather</h1>

<p align="center"><b>Now, 24 hours and 7 days for three cities.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A desk weather screen in black and amber, with cyan only for water. Four pages: the weather now, the next 24 hours, the next 7 days and the details (humidity, wind, sunrise and sunset, UV), for up to three places. The data comes from [Open-Meteo](https://open-meteo.com), which is free and needs no key. It updates itself every 15 minutes and keeps the last weather when an update fails. The light on the back glows in the colour of the weather.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Weather and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code. Scan it with your phone, pick your Wi-Fi on the page that opens, and JogDeck remembers it. Then set your cities on the [settings page](#settings-page) (it starts with Melbourne).

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Weather project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Weather
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Weather:
- Weather.ino: the settings page fields (JogDeckSettings), the wheel and the menu (onWheel), update timing,
  screen brightness day / night and the light on the back (lights), the serial debug commands
- ui.h: the Weather data (now, 24 hours, 7 days), the screens and pages, UiState, UI_MAX_CITIES (3)
- ui.cpp: every screen, drawn pixel by pixel into the 284x76 RGB565 buffer: the DAY / NIGHT colours, the
  weather icons (10x10 letter maps, drawn at 4 px or 2 px a cell), WMO code -> condition and its name
  (uiCondOf, uiCondName), the four pages (drawNow, drawHourly, drawDaily, drawDetails), the menu, the
  colour of the light on the back (uiColorOfWeather)
- net.h, net.cpp: Open-Meteo place lookup (geocoding) and forecast over http, parsed with ArduinoJson,
  in a background task
- fonts.h: the bitmap fonts, made by tools/make_fonts.py (do not edit by hand)
- tools/make_fonts.py: makes fonts.h in one of three styles: `sans` (Noto Sans Condensed Bold, used now),
  `pixel` (the 5x7 pixel font in tools/pixel_font.py), `design` (Pixelify Sans + VT323 TTFs in tools/fonts/)
- tools/preview.cpp: draws every screen on a computer, no board needed
- tools/serial_test.py: drives the board over USB serial and saves screenshots
- Art: no image files. Icons are letter maps in ui.cpp. Fonts: `pip install pillow fonttools`, then from the
  sketch folder `python3 tools/make_fonts.py sans > fonts.h` (sans reads
  ~/Library/Fonts/NotoSans-VariableFont_wdth,wght.ttf; pixel needs no font file). Small text steps down
  16 -> 15 -> 14 -> 13 px when it is too wide; the fonts have ASCII and the degree sign only.
- Sounds: none.
- Saved data / settings: JogDeckSettings fields cities, units, clock, every, bright, night, glow; plus
  "p0".."p2" (each place's name, latitude, longitude once looked up) and "cur" (the city shown).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if art changes, tell me how to make the PNG and the command to rebuild assets; then tell me
how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"I want four cities instead of three"** — raises `UI_MAX_CITIES` in ui.h and the help text of the Cities field in Weather.ino.
- **"Show the wind in knots"** — changes the WIND column in `drawDetails` in ui.cpp.
- **"Make the light on the back pulse blue when rain is likely in the next hour"** — changes `lights()` in Weather.ino, using the hourly rain chances it already has.
- **"Switch to the crisp pixel font"** — rebuilds fonts.h with `python3 tools/make_fonts.py pixel > fonts.h`.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | the previous / next page: now, 24 hours, 7 days, details (it wraps round) |
| press | update now |
| hold | the menu |

**The pages**

| Page | Shows |
|---|---|
| Now | an animated icon, the temperature, the sky in words, the city, feels like, the chance of rain over the next 12 hours (3 rows: 25, 50, 75 %), and when rain is most likely or NO RAIN 12H. SYNC... while it updates; LAST and the time in red when the last update failed. After sunset it changes to the darker night colours. |
| 24 hours | a bar per hour for the temperature, cyan marks for rain, the high, the low, and the hours with rain (or DRY) |
| 7 days | for each day: its name, an icon, the chance of rain, the high and the low |
| Details | humidity, wind speed and where it comes from, sunrise and sunset, today's highest UV |

**The menu** (hold from any page). UP / DOWN to move, press to choose, hold to leave.

| Item | Does |
|---|---|
| each city | shows that city (ON marks the one shown) |
| UNITS °C / °F | switches Celsius and Fahrenheit (wind switches to mph with °F) |
| SETTINGS | shows the code and the address of the settings page; press or hold to go back |
| APPS | update Weather, or install another JogDeck project, over Wi-Fi; hold to come back to the pages |

- Left alone for a minute, the menu closes and the pages go back to Now.
- The light on the back glows in the colour of the weather: amber for sun, dim for cloud and fog, white for snow, cyan for rain, with white flashes in a thunderstorm. It is dimmer after sunset.
- The screen uses Brightness by day and Brightness after sunset at night, from the sunrise and sunset of the place shown.
- Kept across power-off: the cities, the city shown, °C / °F and everything on the settings page. Weather does not sleep.

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the number shown on the screen (hold, SETTINGS, press). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Cities | up to 3 places, one a line. When a name is shared, add the country code, state or country: `Melbourne, AU` | Melbourne |
| Temperature | Celsius (°C) or Fahrenheit (°F) | Celsius |
| Clock | 12 hour (3 PM) or 24 hour (15:00), for the hours and sunrise / sunset | 12 hour |
| Update every (minutes) | 5 to 120. A failed update is tried again after 5 minutes | 15 |
| Brightness (%) | the screen by day | 80 |
| Brightness after sunset (%) | the same as Brightness switches night dimming off | 40 |
| The light on the back shows the weather | on / off | on |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Weather
```

**Fonts.** `fonts.h` is made by `tools/make_fonts.py` (needs `pip install pillow fonttools`). Run it from the sketch folder: `python3 tools/make_fonts.py sans > fonts.h`. `tools/font_options.png` compares the three styles.

**Preview on a computer.** From the sketch folder:
`c++ -std=c++17 -I.. tools/preview.cpp ui.cpp -o /tmp/wx_preview && /tmp/wx_preview out/` writes every screen as a 284 x 76 picture, with sample weather.

**Serial debug** (115200). Letters: `u` `d` `c` `h` up, down, press, hold; `U` `D` hold up / down (any key lets go); `i` frame time, memory, network and the weather; `r` update now. Lines: `shot` (the screen, raw RGB565), `type N` (show weather type 0-8 on the Now page, -1 = real), `night N` (1 / 0 / -1), `fail` (the next update fails). `tools/serial_test.py` sends these and saves screenshots as PNG (needs `pip install pyserial pillow`).

Fonts: Noto Sans (SIL Open Font License 1.1). Weather data: Open-Meteo.
