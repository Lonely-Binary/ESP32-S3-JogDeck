<p align="center"><img src="../../../docs/images/project-cosmos.png" alt="Cosmos: half of the Sun on the left edge, Jupiter coming round its orbit towards the eye, and the time 14:19:48.36 with the date WED 16 DEC 2026" width="760"></p>

<h1 align="center">Cosmos</h1>

<p align="center"><b>A small planetarium for your desk: a solar-system clock, the stars above you, and what to look up for next.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Four modes, like the rooms of a planetarium:

1. **Clock.** The solar system in 3D, as if you were floating just above it: half of the Sun glows on the left edge and the orbits sweep out towards you. The planets start where they really are around the Sun today and then race round, the inner ones fastest, each with a trail in its colour; a planet coming round the near side grows big and passes right in front of you, one going round the far side shrinks and slips behind the Sun. The asteroid belt turns and the Moon circles the Earth. Over it, the time in big digits with hundredths of a second (`14:19:48.36`), a line running with the seconds, and the date (`WED 16 DEC 2026`). UP and DOWN set how fast the planets run (4 speeds); a press stops them at today's real places, another press lets them run again. (Sizes and distances are squeezed to fit, and the outer planets run faster than they really would, so you see them move.)
2. **Sky.** The sky above your city right now, as a panorama along the horizon (about 100° of it on the screen): 1,630 stars as bright as they look, the planets and the Moon where they are, a faint Milky Way, the hills and the compass. Hold UP or DOWN to turn round. Press to choose what is drawn: the stars alone, the constellations' figures and names, or the bright stars' names too. The bottom line says what is in the middle: `LEPUS · THE HARE · HIDING AT ORION'S FEET`, `SIRIUS · BRIGHTEST STAR IN THE NIGHT SKY · 8.6 LY`. By day the sky turns blue and says so, but the stars are still drawn where they are.
3. **Planets.** A card for the Sun, each planet, Pluto and the Moon. The facts turn by themselves: its size next to the Earth's, its distance, its day and year, its moons, its temperature, what you would weigh there, how long a car at 100 km/h would take to get there today and how long its sunlight takes. Press for a **quiz**: UP and DOWN choose an answer, press to answer, and keep a streak.
4. **Events.** What is coming in the sky, soonest first, with a countdown: solar and lunar eclipses (whether and how much you will see from your place), meteor showers (when to look and about how many an hour, less in moonlight), full and new Moons, supermoons, planets at opposition and planets close together. Press for the details: when, where to look, how much.

The menu also has **Birthday**: the planets as they stood on the day you were born, and how many days ago that was.

**Reminders.** The day before and an hour before an eclipse, a meteor shower, a supermoon or a meeting of planets that you can see from your place, a soft chime plays, the light on the back breathes blue and the screen says `IN 1 HOUR · Quadrantids · BEST 03:00 · LOOK NORTHEAST`. Any move of the wheel closes it; a press opens the event.

### Worked out on JogDeck, offline

Cosmos needs no internet service at all. Everything is worked out on JogDeck from the time and your place:

| What | How |
|---|---|
| The planets | Keplerian elements and their rates from NASA JPL (E. M. Standish), good from 3000 BC to AD 3000 |
| The Sun and the Moon | the formulas in Jean Meeus' *Astronomical Algorithms* (the Moon with its 50 main terms) |
| 1,630 stars to magnitude 5, their colours | the Yale Bright Star Catalogue, 5th edition (public domain, from NASA HEASARC) |
| Constellation figures, names and notes | drawn for Cosmos (the 88 IAU constellations, IAU star names) |
| The Milky Way | dots along the galactic plane, by galactic latitude |
| Eclipses 2026 to 2046 | worked out with Skyfield from JPL's DE421 ephemeris and checked against NASA's eclipse catalogue (Espenak and Meeus); JogDeck works out how much you see from your place |
| Meteor showers | the International Meteor Organization's calendar of the major showers (peak, radiant, ZHR) |
| Places on the eclipse paths | Natural Earth (public domain) |
| Planet facts | NASA's planetary fact sheets (moons as counted in 2025) |

The clock's view is drawn for looks; the sky, the events and the planet cards use the real sums. Checked against Skyfield and DE421 on a computer: the planets within 0.2°, the Sun and Moon within 0.01°, the Moon's phases within a minute (`tools/validate.py`). Wi-Fi is only used to set the clock. Without Wi-Fi, set the clock once on the phone page ("Use this phone's time"); JogDeck keeps it and saves it every 10 minutes, so a short power cut only loses a little. Your place stays on JogDeck.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Cosmos and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows `WELCOME TO COSMOS · Scan to begin`. Scan the code with your phone, pick your Wi-Fi on the page that opens, then choose your city (or type your latitude and longitude) and your time zone. No Wi-Fi to give it? Skip the Wi-Fi, choose your city, and tap "Use this phone's time" under Clock. A press of the wheel skips the welcome screen; the clock and the planet cards work without a city.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Cosmos project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Cosmos
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Cosmos:
- Cosmos.ino: the settings page fields (setup) and reading them (applySettings: the city or typed place,
  the time zone, the birthday, reminders, sound), setting the time (applyTypedTime, keepTime), the modes
  and the wheel (onWheel, menuPress), the clock's texts and speed (clockView, setSpin), turning the sky
  (skyPan), the cards and the quiz (planetsView), the event list (worked out in a background task:
  eventTask, buildList, eventsView), reminders (remindable, nextReminder, watchReminders), the light
  (lights), sounds (play), sleep, serial debug (fromSerial), setup(), loop()
- Astro.h, Astro.cpp: the planets (JPL elements), the Sun and the Moon (Meeus), precession, altitude and
  azimuth from a place, the Moon's phases, rising and setting
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the 3D solar system of the clock (the camera
  CAM, AIM, FOCAL; orbit sizes ORBIT_R, planet sizes BODY_R, speeds SPIN; solarSystem, clockScreen), the
  sky (projection SKY_PX / SKY_PY, star sizes, which constellations are named, the hills), the cards,
  the quiz, the events, the menu
- Facts.h, Facts.cpp: the card facts of each body and the quiz questions
- Events.h, Events.cpp: eclipses here (from Eclipses.h), meteor showers (SHOWERS), full and new Moons,
  oppositions and close planets, and the texts of the list, the details and the reminders
- Stars.h: stars, constellation figures, star names, the Milky Way, made by tools/make_stars.py from the
  Yale Bright Star Catalogue and tools/constellations.txt, tools/star_names.txt (do not edit)
- Eclipses.h: the eclipses 2026 to 2046, made by tools/make_events.py (do not edit)
- Assets.h: the font (Space Grotesk; F36B is the clock's digits) and the pictures, made by
  tools/make_assets.py (do not edit)
- Sounds.h, Sounds.cpp: the chimes, made from soft sine bell notes
- cities.h: the cities on the settings page; zones.h: the time zones
- Settings: city, place, where, tz, clock, birthday, remind, light, sound, bright, sleep.
  Preferences "cosmos": t (the last known time), rem (the last reminder), best (the best quiz streak),
  spin (the clock's speed).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); keep it working without internet; never send
the user's place anywhere; keep sounds soft (sine notes, no beeps); change as little as you can; give
me every changed file in full; raise APP_VERSION and add a line to CHANGELOG.md; then tell me how to
flash it.

My change: <describe it here>
```

### Ideas to try

- **"Add the Lyrids' and Perseids' best nights to the reminders only, not every shower"** — changes `remindable()` in Cosmos.ino.
- **"Make the planets run slower, and the view a little higher"** — changes `SPIN` and `CAM` in Ui.cpp.
- **"Show the time in 12-hour format with AM and PM"** — changes `clockView()` in Cosmos.ino (`F36B` only has digits, `:` and `.`, so AM/PM goes in the date line).
- **"Add a quiz question about Saturn's rings"** — adds a line to the questions in Facts.cpp.
- **"Name more constellations at once in the sky"** — changes `maxLab` in `sky()` in Ui.cpp.

## How to use it

| Wheel | Clock | Sky | Planets | Events | Menu |
|---|---|---|---|---|---|
| hold UP / DOWN | | turn right / left | | | |
| UP / DOWN | the planets faster / slower | | the card before / after; in the quiz: the answer | the event before / after | move |
| press | stop at today's real places / run again | stars → + constellations → + star names | the quiz; in the quiz: answer, then the next question | the details; press again: the next page, then back | choose |
| hold IN | the menu | the menu | the menu | the menu | back |

**The menu:** Clock, Sky, Planets, Events, Birthday (the planets on your birthday; set it on the phone page), Phone (the code and address of the settings page; any move goes back), Sound (OFF, LOW, MID, HIGH), Apps (update Cosmos, or install another JogDeck project, over Wi-Fi). After 2 minutes untouched the menu closes.

## Settings page

Menu Phone shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| City | about 60 cities, or "Other place" to type your own | not set |
| Other place: name, latitude, longitude | for "Other place": a short name, and e.g. `-33.87, 151.21` | |
| Time zone | Automatic (the city's) or one from the list, summer time included | Automatic |
| Set the clock | only without Wi-Fi: a date and time, or "Use this phone's time" | |
| Your birthday | `YYYY-MM-DD`, for the menu's Birthday | |
| Remind me | never, the day before, an hour before, or both | both |
| Light on the back at reminders | | on |
| Sound | Off, Low, Mid, High | Mid |
| Brightness (%) | 5 to 100 | 80 |
| Sleep when left alone | minutes, 0 = never (for a battery). JogDeck wakes by itself for the next reminder; press the wheel to wake it | 0 |

## Build it yourself

Arduino IDE 2 with the esp32 board package 3.3.x (tested with 3.3.12). Libraries:

- **LonelyBinaryJogDeck**: [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch → Include Library → Add .ZIP Library
- **Lonely Binary Display** and **Lonely Binary GFX**: Library Manager, or GitHub

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Cosmos
```

**The data files** (made on a computer; `pip install pillow numpy skyfield`):

- `Assets.h`: `python3 tools/make_assets.py SpaceGrotesk.ttf <design assets folder> > Assets.h` (Space Grotesk from Google Fonts).
- `Stars.h`: `python3 tools/make_stars.py heasarc_bsc5p.tdat > Stars.h` (the Yale Bright Star Catalogue from NASA HEASARC).
- `Eclipses.h`: `python3 tools/make_events.py de421.bsp ../SpaceNow/Places.h > Eclipses.h` (DE421 from NASA JPL; about 2 minutes).

**On a computer.**
`c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp Astro.cpp Facts.cpp Events.cpp -o /tmp/cosmos_preview && /tmp/cosmos_preview out/` draws every screen into `out/` as .ppm pictures (`tools/compare.py` puts them beside the design's).
`c++ -std=c++17 -O2 -I. tools/astro_test.cpp Astro.cpp -o /tmp/astro && /tmp/astro > astro.txt && python3 tools/validate.py astro.txt de421.bsp` checks the planets, the Sun, the Moon, the phases and the stars against Skyfield.
`c++ -std=c++17 -I. tools/sounds_test.cpp Sounds.cpp -o /tmp/cs && /tmp/cs out/` writes the sounds as .wav files.

**Serial debug** (115200): `u` `d` `c` `h` up, down, press, hold; `U` / `D` start or stop holding up / down (turning the sky); `i` status (clock, place, the next events and reminder); `r` shows the next reminder now (`i` also prints the frame rate and the slowest frame, and how long each part of the clock took); then with Enter: `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`); `time 1798000000` sets the clock (Unix time); `place 32` picks city 32 of the settings list (Cairo), for testing.

## Credits

- Stars: the Yale Bright Star Catalogue, 5th revised edition (Hoffleit and Warren), public domain, via NASA HEASARC.
- Planets: "Keplerian Elements for Approximate Positions of the Major Planets" by E. M. Standish, NASA JPL.
- Sun, Moon, precession, phases: Jean Meeus, *Astronomical Algorithms* (the formulas, written anew here).
- Eclipses: worked out with Skyfield (MIT) and JPL's DE421 ephemeris; dates and kinds checked against NASA's eclipse catalogue by Fred Espenak and Jean Meeus (public domain).
- Meteor showers: the International Meteor Organization's meteor shower calendar (peaks, radiants, rates).
- Constellation figures, star notes and quiz: written for Cosmos. Star names: the IAU Working Group on Star Names.
- Places: Natural Earth (public domain). Planet facts: NASA planetary fact sheets.
- Font: Space Grotesk by Florian Karsten (SIL Open Font License 1.1). All pictures are original.
