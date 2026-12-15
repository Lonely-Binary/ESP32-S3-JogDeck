<p align="center"><img src="../../../docs/images/project-ratedesk.png" alt="RateDesk: 1 AUD = 4.7312 CNY on split-flap cards, today's change and the 1-year range" width="760"></p>

<h1 align="center">RateDesk</h1>

<p align="center"><b>Your exchange rates on your desk, and where each sits in ten years.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Pick your own currency, say Chinese yuan, and up to 8 you care about, say Australian dollars, US dollars, euros and yen. JogDeck shows each rate on split-flap cards like an airport board, `1 AUD = 4.7312 CNY`, and UP / DOWN goes from one to the next. Under it, the change since the day before; on the right, where today's rate sits between the lowest and the highest of the last 1, 3, 5 or 10 years, and how many of those days were lower (`ABOVE 78%`). Push the wheel for that currency's ten-year line, then a converter for any amount, either way round. Set an alert rate for each currency and JogDeck rings when one gets there; a new 1-year (or 3, 5, 10-year) high or low gets its own moment, in gold or ice blue.

The rates are the European Central Bank's reference rates, one a working day, from [Frankfurter](https://frankfurter.dev) (free, no key). The screen shows the date of the rate (`ECB · 14 DEC`). It only shows the rate: no buying, no selling, no advice.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on RateDesk and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code. Scan it with your phone, pick your Wi-Fi on the page that opens, and JogDeck remembers it (other JogDeck programs use the same list, up to 5 networks). Then it shows each step, `WI-FI › RATES › HOME`: it fetches ten years of days for your pair (about 70 KB, a few seconds), the cards roll and lock one by one, and a soft chord plays. It shows the settings page's address for 10 seconds the first time it is on a network. It starts with AUD and CNY; pick your own on the [settings page](#settings-page).

The rates stay in flash. Wi-Fi is on only while it fetches (at the start, and once a working day after the ECB publishes, around 16:00 Frankfurt time); the rest of the time it is off. With no Wi-Fi it shows the last rate it has, dimmed and marked `OFFLINE · ECB 11 DEC`, and tries again every half hour.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the RateDesk project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/RateDesk
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in RateDesk:
- RateDesk.ino: the currencies (CODES, CURRENCIES), the settings page fields (declareSettings) and reading
  them (readSettings), the sounds made at the start (makeSound: click, tick, chord, high, low, alert) and
  their volumes (VOLUME), the shown rate, ranges and trend from the saved days (derive; RANGE_DAYS), a new
  high or low (recordYears, onNewDays, nextCelebration), the watched currencies (parseWatch, selectPair,
  configurePairs, takeRates; each keeps its period, amount and way round: savePair), Wi-Fi only while
  fetching (wifiUp, wifiDown, startUpdate, updateLoop, expectedDay, msToNextRates), the alerts (parseAlerts,
  alertsText, checkAlert, stopAlert), the pages RATE > TREND > CONVERT (Page, wheelHome), the convert steps
  (makeLadder, stepAmount, convertView), the menu (ITEMS, menuValues, wheelMenu), the option boxes
  (openOptions, wheelOptions), digit by digit editing with the way round first (openEdit, wheelEdit), starting up (bootLoop, goHome), the light on the back (backLight),
  serial debug (serialDebug), setup() and loop()
- Rates.h, Rates.cpp: up to 8 pairs, fetched one by one from api.frankfurter.dev in a background task (ten
  years the first time, then only the new days), reading the JSON, keeping each pair's days in LittleFS
  (/ratedesk/AUDCNY.bin), dates
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the flap cards (tileBuf, flapTile, drawRow),
  the scramble-and-lock roll (uiSync, rateCards), the range bar (rangeBlock), which currency (pairMarker),
  RATE (drawRate, offline too),
  CONVERT, TREND, the new high / low (drawCelebrate), the alert (drawAlert), the menu drum (drawMenu), the
  option boxes (drawOptions), EXACT AMOUNT (drawEdit), start-up (drawBoot), setup / phone (drawSetup)
- Assets.h: fonts and the 31 flags (24 x 16), made by tools/make_assets.py (do not edit by hand)
- tools/make_assets.py: the fonts from Big Shoulders Display and Barlow Condensed, and the flags, drawn
  rectangle by rectangle (add a flag there with add('XYZ', background, ...))
- tools/preview.cpp: draws every screen on a computer into .ppm pictures, to check a change before flashing
- Art: to change a flag or the fonts, edit tools/make_assets.py, then `pip install pillow` and
  `cd tools && python3 make_assets.py BigShouldersDisplay[wght].ttf BarlowCondensed-SemiBold.ttf
  BarlowCondensed-Bold.ttf > ../Assets.h` (the font files from fonts.google.com). F_TILE (the flap digits)
  holds only " 0123456789.,-+".
- Saved data / settings: JogDeckSettings fields mine, watch, swap, rotate, upcolor, alerts, sound, bright,
  glow (16 at most). In Preferences "ratedesk", by currency code: p (period), m (amount), r (way round),
  a (alert pressed away), c (last record day shown); and cur (the currency on the screen). Rates in LittleFS.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if art changes, tell me how to rebuild Assets.h; then tell me how to flash it. It must never
show buy or sell advice.

My change: <describe it here>
```

### Ideas to try

- **"Show the rate in big type when nobody has touched the wheel for 10 minutes"** — adds a check on `lastInput` in `loop()` in RateDesk.ino and a screen in Ui.cpp.
- **"Add a 6-month range"** — adds a value to `RANGE_DAYS` in RateDesk.ino and a name to the range lists in Ui.cpp.
- **"Make the alert chime three notes"** — changes the `S_ALERT` case in `makeSound()` in RateDesk.ino.
- **"Glow brighter on the back"** — changes the colours in `backLight()` in RateDesk.ino.

## How to use it

RATE picks the currency; TREND and CONVERT are about that currency.

| Wheel | RATE | TREND | CONVERT | Menu |
|---|---|---|---|---|
| UP / DOWN | the next currency (with only one: the period) | the period: 1Y, 3Y, 5Y, 10Y | the amount: 1, 5, 10, 20, 50, 100, 200, 500, 1K, 2K, 5K, 10K, then 10K steps (hold: faster and faster) | move |
| press | to TREND | to CONVERT | to RATE | choose |
| hold | the menu | the menu | type the amount | back |

Each currency keeps its own period, amount and way round: AUD can be on 10Y with 5,312 AUD → CNY while USD is on 1Y with 10,000 CNY → USD.

**RATE.** The flags and codes on the left (`1 AUD` over `CNY`); with several currencies, an amber piece of the rule next to them shows which one of them this is (the top piece is the first). The rate on flap cards: a new day's rate rolls in, digit by digit, with a soft chord. Under it, the change since the working day before, as an arrow and `+0.0213 +0.45%`, in the up or down colour; the arrow breathes three times. The rate's date, `ECB · 14 DEC`; a small amber dot while it fetches. On the right, the range bar: the lowest and the highest of this currency's period (1, 3, 5 or 10 years, set on TREND), the amber marker where today's rate is (it springs to its new place when the period changes), and `ABOVE 78%`: today's rate is higher than 78 % of the days in that range. Very small rates are shown for 100 or 1000 of the top currency (`1K KRW = 0.6812 USD`).

**TREND.** `AUD TREND`: the line of every day of the period, drawn left to right, with the highest (H) and the lowest (L) marked and today's rate as a breathing dot. UP / DOWN changes the period (the boxes on the right); RATE's range bar uses the same one.

**CONVERT.** The amount in amber at the top, the result on cards under it (up to `999,999.99`; bigger results drop the cents). UP / DOWN go up and down the steps; the box on the right says how big a step is here. Hold the wheel to type an amount: the first place is the way round (`AUD ↓ CNY`, or `CNY ↓ AUD` for "how many AUD do I get for 10,000 CNY"), then each digit. UP / DOWN change the place in amber, press goes to the next place, hold is done.

**A new high or low.** When a new day's rate is higher (or lower) than every day of the last year, 3, 5 or 10 years, the cards turn gold (or ice blue), a band of light sweeps over them three times, `NEW 1-YEAR HIGH` shows with sparks at the end of the bar, and five bells go up (or down). After 2.5 seconds it is back on RATE. Once per day.

**Alert.** One for each currency. On RATE, pick the currency, then menu ALERT: ABOVE or BELOW, press, then set the rate digit by digit (press: the next digit, UP / DOWN: change it, hold: done). Or type them all on the settings page. When a rate gets there, JogDeck goes to that currency, an amber frame breathes around the screen, the bell swings, a ding-dong plays every 2 seconds and the light on the back glows amber, until you press the wheel. It rings again only after the rate has gone back past the alert rate. SWAP turns the alerts round with the rates (≥ 4.80 becomes ≤ 0.2083). A new high or low plays first, then the alert.

**The menu** (hold the wheel):

| Item | Does |
|---|---|
| SWAP | turns the rate round: 1 AUD = ? CNY, or 1 CNY = ? AUD. Saved |
| ALERT | for the currency on the screen: OFF, ABOVE or BELOW, then the rate |
| SOUND | OFF, LOW, MID, HIGH; each step plays a tick at that volume. OFF is silent: no clicks, no chimes, no alert sound |
| BRIGHTNESS | 10, 25, 50, 75, 100 %; you see it as you move. Press keeps it, hold goes back unchanged |
| UP COLOR | RED UP (red is up, green is down, as in China) or GREEN UP |
| UPDATE NOW | fetch the newest rate now (it shows the date it has) |
| PHONE SETTINGS | Wi-Fi on, the code to scan and the address of the settings page. Hold goes back (and Wi-Fi off). With no Wi-Fi, hold opens `JogDeck-XXXX` to add one |
| APPS | update RateDesk, or install another JogDeck project, over Wi-Fi (joins Wi-Fi if needed, off again after). UP / DOWN to look, press to install, hold to come back |

- The light on the back, very dim: the up colour on an up day, the down colour on a down day; amber, breathing, while an alert rings. Switch it off on the settings page.
- After a minute untouched, a thin highlight drifts across the flags every 8 seconds.
- Kept across power-off: everything on the settings page (with what you changed on JogDeck: direction, alerts, sound, brightness, colours), each currency's period, amount and way round, the currency on the screen, and the rates.

## Settings page

Menu PHONE SETTINGS shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| My currency | the money you count in: any of the 30 the ECB publishes (USD, EUR, CNY, JPY, GBP, AUD, NZD, CAD, CHF, HKD, SGD, KRW, THB, INR, MYR, IDR, PHP, ILS, TRY, ZAR, BRL, MXN, SEK, NOK, DKK, ISK, PLN, CZK, HUF, RON) | CNY |
| Currencies to watch | up to 8 codes, in the order UP / DOWN goes: `AUD USD EUR JPY`. A new one fetches its ten years at once | AUD USD EUR JPY |
| Direction | 1 other = ? mine, or 1 mine = ? other (SWAP in the menu) | 1 other = ? mine |
| Auto rotate | off, every 10 or every 30 seconds: while nobody touches the wheel, RATE goes on to the next currency | off |
| UP COLOR | red is up, or green is up | red is up |
| Alerts | one for each currency, in the direction JogDeck shows, for 1 of the top currency: `AUD<4.30 USD>7.25` (`<` at or below, `>` at or above). Menu ALERT writes here too | empty |
| Sound | Off, Low, Mid, High | Mid |
| Brightness (%) | 5 to 100 | 80 |
| Light on the back | the dim up / down colour on the back | on |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/RateDesk
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` (needs `pip install pillow` and the fonts from Google Fonts): `cd tools && python3 make_assets.py BigShouldersDisplay[wght].ttf BarlowCondensed-SemiBold.ttf BarlowCondensed-Bold.ttf > ../Assets.h`.

**On a computer.** `c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/rate_preview && /tmp/rate_preview out/` draws every screen (and frames of the motion) into `out/` as .ppm pictures.

**Serial debug** (115200, type a command and Enter): `u` `d` `c` `h` up, down, press, hold; `U` / `D` / `C` keep holding until typed again; `shot` sends the screen (`SHOT 284 76`, RLE RGB565, `END`); `s` status (pair, days, rate, Wi-Fi, next update, memory); `off` / `on` act as if the Wi-Fi were gone / back; `update` fetch now; `fake 4.95` a made-up next day for the currency on the screen (try a new high, or the alert; it goes when JogDeck restarts); `alert` ring the alert; `high` / `low` the record moment; `nocel` forget which records were shown; `set <key> <value>` change a setting as the page would.

Rates: European Central Bank reference rates via Frankfurter (frankfurter.dev). Fonts: Big Shoulders Display and Barlow Condensed (SIL Open Font License 1.1).
