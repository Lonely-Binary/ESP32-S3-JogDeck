<p align="center"><img src="../../../docs/images/project-memento.png" alt="Memento: this decade of your life in weeks, the current week glowing, week 1,873 of your life" width="760"></p>

<h1 align="center">Memento</h1>

<p align="center"><b>A life clock on your desk: your life in weeks, a few warm words each day, and a nudge to call home.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A life has about four thousand weeks. Memento shows yours as small squares: the weeks you have lived glow warm, this week blinks softly, and the ones ahead wait in the dark. Next to it: what is left of today, with the sun's path, and how far through the year you are. Then, gently, the numbers that matter: about 42 more summers, about 2,200 more weekends, and, if you tell it how often you see your parents, about how many more visits home.

It is not meant to frighten. It is a friend on your desk who reminds you, now and then, that time is the one thing you cannot get back, so call your mum, go to bed, take the walk, be kind to yourself on a bad day. Every day it has a few words for you: our own lines about home and family, looking after yourself, hard days (a lost job, a child's bad results, a day you snapped at someone), the journey, kindness and courage, or a quotation from Seneca, Marcus Aurelius, Confucius, Thoreau or Tagore. The words follow the moment: late at night they say go to sleep; at the weekend and before Mother's Day they talk about home; after a low evening they are softer.

In the morning it asks one question (WHAT MATTERS MOST TODAY?), and in the evening WAS TODAY WORTH IT?: your answer, a face, becomes one dot on a map of your year. Birthdays, new year, every 1,000th day and every 500th week get a soft glow, a bell and a warm light on the back.

**Gentle mode** (menu, or the settings page) shows only the time you have lived: no weeks ahead, nothing "left", and YOU HAVE SEEN instead of MORE.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Memento and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time it says hello and asks for your birthday. Press, then scan the code with your phone: it joins `JogDeck-XXXX` and opens the [settings page](#settings-page). Choose your home Wi-Fi, type your birthday and choose your country, and JogDeck lights up your life so far, week by week. Wi-Fi gives Memento the date; without it, it goes on counting from the last date it knew.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Memento project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Memento
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Memento:
- content/lines.txt: our own lines in groups (## home, ## you, ## hard, ## journey, ## kind, ## courage,
  ## evening, morning and evening questions, card captions, milestone wishes), @tags for when they show
  (@night, @weekend, @mothers, @afterlow ...). content/quotes.txt: public-domain quotes as
  "text | Author | source". CONTENT.md explains the groups, tags, tone rules and quotation rules.
  After a change run: python3 tools/make_content.py "Oswald[wght].ttf" (writes Content.h, ContentData.h,
  Life.h and checks every line fits the screen). Never edit those three .h files by hand.
- content/life_expectancy.csv: life expectancy by country and sex, Christmas / Lunar New Year seasons and
  Mother's / Father's Day rules; content/lunar_new_year.csv.
- Memento.ino: APP_VERSION; the settings page (declareSettings, readSettings); time and dates
  (daysFromCivil, refreshTime, logicalDay: the day starts at 05:00); life numbers (lifeNow, yearsAhead,
  a Gompertz curve for the years ahead); special days (nthWeekday, easter, dayOfRule, nearLunar); the
  mood map (2 bits a day, Preferences "memento" keys m<year>); which tags are true now (moment); today's
  words (wordsView, newLine, own lines from the settings page); the MORE cards (cardView); today and the
  year (todayView with sunTimes, yearView); morning and evening (morningDue, answerMorning, eveningDue,
  saveEvening); milestones (milestoneToday, startMilestone, the warm light in loop()); the menu (ITEMS,
  wheelMenu); pages and auto page-turning (wheelPages, autoTurn); dimming and sleep; serial debug.
- Lines.cpp: how a line is chosen (pickLine: group weights by moment, never repeats until a group is used up)
- Sounds.cpp: soft sine-bell sounds made at start-up (SND_MILESTONE, SND_MORNING, SND_EVENING, SND_SOFT, SND_BLIP)
- Ui.h: MemView, everything a screen shows, and the screen names (UI_LIFE ... UI_NOTE)
- Ui.cpp: every screen, drawn pixel by pixel into the 284x76 RGB565 buffer with the design's x, y, sizes
  and colours (C_BG navy #0E1420, C_GOLD #FFC861, C_TEAL #3FC1C6, C_CREAM #F4F1EA ...)
- Fonts.h (Oswald, made by tools/make_fonts.py), Assets.h (faces, house, discs; tools/make_assets.py)
- cities.h, zones.h: cities with time zones and latitude/longitude (for sunrise and the seasons)
- tools/preview.cpp: draws every screen on a computer, no board needed

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; then tell me how to flash it. Keep the tone of a warm friend: short, kind, specific; no fear,
no guilt, no death dates or countdowns in seconds, nothing red. Quotations only if public domain and
checked in the original text.

My change: <describe it here>
```

### Ideas to try

- **"Add my own family reminders"**: no code: type them on the settings page under "Your own lines", one per line ("Call Grandma on Sunday."). They are mixed in as FOR YOU, FROM YOU.
- **"Add ten lines about being a new parent"**: add them under `## home` in `content/lines.txt` (or a new tag), then run `tools/make_content.py`.
- **"Remind me of my sister's birthday every year"**: a fixed date as a new tag in `moment()` in Memento.ino plus a few `@sister` lines.
- **"Ask a different morning question"**: add it under `## morning_q` in `content/lines.txt`.
- **"Show the evening question at 22:30"**: no code: the evening time on the settings page.

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | the previous / next page: LIFE, TODAY, MORE, WORDS, MOOD (it wraps round) |
| press | the page's second view (see below) |
| hold | the menu |

| Page | Shows | Press |
|---|---|---|
| LIFE | this decade of your life in weeks (each row a year of 52 weeks), the line from 0 to the expected years, WEEK OF YOUR LIFE and the days lived | your whole life, one column a year |
| TODAY | what is left of today, the sun's path from sunrise to sunset and where it is now | this year, this month and this week, as bars |
| MORE | about how many more summers, weekends, new years and visits home (gentle mode: how many you have seen) | the next card |
| WORDS | today's words, with what they are about or who said them | another line (a long quote: the next page) |
| MOOD | this year's evenings, one dot a day: gold good, lilac okay, soft blue low | the year before |

**Morning.** From the morning time (settings page) until noon, WHAT MATTERS MOST TODAY? comes up with a soft chime. Think of one thing, then press: the sun lights up and the days in a row are counted. UP or DOWN leave it for later.

**Evening.** From the evening time until 05:00, WAS TODAY WORTH IT? UP / DOWN choose a face (good, okay, low), press to keep it on your map. Push past the first or last face to leave it. A low evening is fine: the next day's words are gentler.

**Milestones.** Your birthday, 1 January, every 1,000th day of your life and every 500th week: from the morning on, a golden glow, a soft bell, and the light on the back glows warm until you touch the wheel.

**The menu** (hold). UP / DOWN to move, press to choose, hold to leave.

| Item | Does |
|---|---|
| GENTLE MODE | ON: only the time lived, no weeks ahead and nothing "left" |
| SOUND | ON or OFF |
| PHONE SETTINGS | shows the code and the address of the settings page; move the wheel to come back |
| APPS | update Memento, or install another JogDeck project, over Wi-Fi |

- After two minutes without the wheel the pages turn by themselves (settings page). After five minutes the screen dims, more at night.
- Kept across power-off: the mood map (every year), the morning streak, which lines have been shown, the milestones already shown and everything on the settings page.

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the address shown with PHONE SETTINGS. Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Birthday | year-month-day, e.g. 1990-04-23. It stays on JogDeck | empty |
| Country, For the average | life expectancy at birth for women, men or everyone (World Bank, 2024) | World average, everyone |
| Or your own number of years | 0: from the table | 0 |
| Visits home a year | how often you see your parents; 0 hides the VISITS HOME card | 0 |
| Your parent's age | the older one, for VISITS HOME; 0: your age + 28 | 0 |
| Gentle mode | only the time lived | off |
| Ask me | morning and evening, morning only, evening only, never | both |
| Morning question / Evening question | the times | 07:30 / 21:00 |
| City | time zone, sunrise and sunset, the seasons | Sydney |
| Turn the pages by itself | no, or every 30 s, 2 or 10 minutes | every 2 minutes |
| Dim at night | 22:00 to 06:00 | on |
| Sound | soft bells | on |
| Sleep when not used | never, after 5 or 15 minutes (for a battery) | never |
| Your own lines | one per line; mixed in with Memento's own | empty |
| Now and then, a line about talking to someone | with a link to a directory of free helplines | on |

**The numbers.** The expected years are an average for a whole country, not a forecast for you; the years still ahead at your age come from that average with the usual curve of adult life (at 35 with an average of 80, about 46 more). Type your own number if you like, or use gentle mode.

**If you're struggling.** You don't have to carry it alone. Befrienders Worldwide lists free, confidential helplines in many countries: https://befrienders.org/find-support-now/. In danger right now, call your local emergency number.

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Memento
```

**The words.** See [CONTENT.md](CONTENT.md): edit `content/lines.txt` or `content/quotes.txt`, then `python3 tools/make_content.py "Oswald[wght].ttf"` from the sketch folder (needs `pip install pillow` and [Oswald](https://fonts.google.com/specimen/Oswald)).

**Fonts and shapes.** `python3 tools/make_fonts.py "Oswald[wght].ttf" > Fonts.h` and `python3 tools/make_assets.py > Assets.h`.

**Preview on a computer.** From the sketch folder:
`c++ -std=c++17 -O2 tools/preview.cpp Ui.cpp -o /tmp/memento_preview && /tmp/memento_preview out/` writes every screen as a 284 x 76 picture with the design's sample numbers. `tools/compare.py` checks them against the design's pictures.

**Serial debug** (115200). `u` `d` `c` `h` up, down, press, hold; `time 2026-12-25 08:00` pretend it is that local time (`time off` the real clock); `birthday 1990-04-23`; `ms` a milestone now; `lightup` the first-use animation; `morning`, `evening` the questions now; `line` another line; `demo` a sample mood map; `clear` forget moods and lines; `info` the date, the life numbers, the tags that are true and the line shown.

Font: Oswald (SIL Open Font License 1.1). Life expectancy: World Bank World Development Indicators, CC BY 4.0. Quotations: public domain, sources in `content/quotes.txt`. Design: JogDeck Memento.
