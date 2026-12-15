<p align="center"><img src="../../../docs/images/loops/ticker.gif" alt="Ticker: prices scroll across, then a chart" width="760"></p>

<h1 align="center">Ticker</h1>

<p align="center"><b>Stock and crypto prices scrolling across your desk.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Up to 10 symbols scroll past like the board outside an exchange: the code, the change in percent and the price, which flashes when it moves. Push the wheel to stop on one and see its chart for a day, a week or a month. Or let one price fill the whole screen, or each in turn. A press of the wheel sets the brightness, and a night light dims it (or turns it off) at the hours you choose. Crypto needs no key; stocks need a free key from Twelve Data. It only shows prices: no trading, no advice.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Ticker and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code. Scan it with your phone, pick your Wi-Fi on the page that opens, and JogDeck remembers it. Once it joins, it shows the settings page's address for 8 seconds. It starts with BTC, ETH and SOL; add your own on the [settings page](#settings-page).

Starting up, the screen shows each step, WI-FI then PRICES: which network it is joining and for how long, and if it can't, why and what the wheel can do. **Taken somewhere new?** Hold the wheel in to add that place's Wi-Fi: the watchlist, settings and the other networks (up to 5) stay. With no Wi-Fi at all, push DOWN (or wait a minute) to see the last prices it saved, marked OFFLINE with their time.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Ticker project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Ticker
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Ticker:
- Ticker.ino: the settings page fields (declareSettings) and reading them (applySettings), the time zones
  (TZ_NAMES / TZ_RULES), the currencies, the scroll speeds, the big-move beep (takePrices), which screen
  shows (pickScreen), starting up step by step (startStep, startWheel), the prices kept for a start with
  no Wi-Fi (savePrices, useSavedPrices), brightness and the night light (isNight, applyLight,
  brightStep), the wheel (handle), the main loop
- Model.h: Item (one symbol), Chart, the screens, View (what the screen shows), MAX_ITEMS 10, CHART_PTS 48
- Market.h, Market.cpp: fetching in a background task. Crypto from Binance's public data
  (data-api.binance.vision, converted with Frankfurter / ExchangeRate-API rates) or CoinGecko when Binance
  fails, every minute. Stocks from Twelve Data with the user's key, spread over the daily call budget,
  none while the market is closed. Charts on request.
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the ticker cells, the detail view and chart,
  one price filling the screen (drawBig), the start steps (drawStart), the brightness panel, the setup /
  menu / settings-address screens, price formatting (formatPrice), time until a market opens (untilOpen)
- Debug.h: serial commands for testing (u d c h U D shot info log net off on night)
- Assets.h: fonts and icons, made by tools/make_assets.py (do not edit by hand)
- tools/make_assets.py: makes Assets.h from JetBrains Mono and the icons in tools/art/
- tools/art/*.png: icons (wifi 12x10, wifi_off 12x10, battery 14x8 x4 frames, spinner 12x12 x4 frames,
  arrows 8x6); tools/art/SPEC.md: the design's colours, positions and motion
- Art: draw an icon as a PNG with transparency at its exact pixel size (frames side by side), add it to the
  icons list in make_assets.py, then `pip install pillow` and
  `cd tools && python3 make_assets.py JetBrainsMono-VariableFont_wght.ttf > ../Assets.h`
  (the font file from fonts.google.com). Price fonts (FONT_26, FONT_28, FONT_54) hold only
  " 0123456789.,-+%KMBe?".
- Sounds: two short tones from JogDeck.speaker.tone() on a big move (takePrices in Ticker.ino).
- Saved data / settings: JogDeckSettings fields symbols (rows), view, turn, bright, nightpct, nightfrom,
  nightto, currency, colors, speed, apikey, budget, bigmove, beep, tz (16 at most). The last prices and the
  symbol shown big are kept in Preferences "ticker-saved".

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if art changes, tell me how to make the PNG and the command to rebuild assets; then tell me
how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"Make the light on the back glow green when most of my watchlist is up, and red when most is down"** — adds a `JogDeck.rgb()` call after `takePrices()` in Ticker.ino, following the red-up / green-up setting.
- **"Add Dubai and Mumbai to the time zones"** — adds two names to `TZ_NAMES` and two rules to `TZ_RULES` in Ticker.ino.
- **"Add a Very slow scroll speed"** — adds a speed to the `speeds` table and the Scroll speed choice in Ticker.ino.
- **"Make the big-move beep a three-note chime"** — changes the `JogDeck.speaker.tone()` calls in `takePrices()` in Ticker.ino.

## How to use it

| Wheel | In the ticker | One big / take turns | In the detail view | In the menu |
|---|---|---|---|---|
| UP / DOWN | stop, and show the symbol in view in detail | the previous / next symbol | the previous / next symbol | move |
| press | brightness | brightness | back to the ticker | choose |
| hold | the menu | the menu | chart range: D, W, M (day, week, month) | back to the ticker |

**Brightness.** Press the wheel in: a panel shows the level; UP / DOWN change it by 10 %, down to OFF. It closes after 3 seconds and keeps the level. At night (the hours on the settings page) the panel sets the night light instead. When the screen is off, any touch of the wheel lights it: by day it comes back at the level before, at night for 30 seconds. No beep at night.

**One big / take turns.** One price fills the screen with its code, the change and, for a closed market, the time left until it opens and when (OPENS IN 3H 12M, MON 22:30). Take turns moves to the next one every few seconds; a thin line at the bottom shows how long until it does. The symbol you picked is kept for the next start.

**The ticker.** Each symbol shows its code, the change in percent, the price and a colour bar. A price flashes when it changes. A move of at least the Big move percent gets its own background and colours. A closed stock market shows CLOSED with the last price, and under it the time left until it opens (OPENS 3H 12M). On the right: Wi-Fi, the clock (read top to bottom) and the battery. When an update fails, an amber STALE block shows the time of the last good prices and a retry countdown; with no Wi-Fi it says OFFLINE.

**The detail view.** On the left the code, the price, the change in percent and in money (or, for a closed US stock, when it opens again). On the right the chart, with its high and low. The tag at the top says the range, the currency, CLOSED, BIG MOVE or STALE; for stocks, how many minutes apart they update. Without a key a stock says NO KEY / NEEDS API KEY; other words you may see are BAD KEY, LIMIT (out of calls) and UNKNOWN (no such symbol).

**The menu** (hold in the ticker):

| Item | Does |
|---|---|
| SETTINGS PAGE | the code to scan, the address (as a number and `jogdeck.local`) and the Wi-Fi it is on. Any wheel move goes back; it closes by itself after 3 minutes |
| APPS | update Ticker, or install another JogDeck project, over Wi-Fi. UP / DOWN to look, press to install, hold to come back to the menu |
| VIEW | Scroll, One big or Take turns; press again for the next. Saved |
| COLORS: GREEN UP / RED UP | swaps the up and down colours, saves it and shows which is which for 1.5 s |
| UPDATE NOW | asks for new prices now |
| ADD WI-FI | opens `JogDeck-XXXX` and the code, to add a network (the others stay). Press to go back |
| BACK | back to the ticker |

- The detail view goes back to the ticker after a minute untouched, the menu after 20 seconds.
- Kept across power-off: everything on the settings page, including the view, colours and brightness chosen on JogDeck, and the last prices (saved every 10 minutes).
- The beep on a big move is off unless you switch it on. Ticker does not use the light on the back and does not sleep.

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the number shown on the screen (hold, SETTINGS PAGE, press). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Watchlist | up to 10 rows: symbol (up to 7 capitals), Crypto or Stock, on / off. Shown in this order; switch one off to hide it and keep it. One-tap suggestions for common coins | BTC, ETH, SOL (crypto) |
| Display | Scroll all, One at a time big, or Take turns big | Scroll all |
| Take turns every (seconds) | 3 to 60 | 8 |
| Brightness (%) | 0 to 100; 0 turns the screen off | 80 |
| Night light (%) | the brightness at night; 0 = off at night | 10 |
| Night from / until | the night hours (the same time in both: no night light) | 22:00 / 07:00 |
| Currency | for crypto: USD, EUR, GBP, AUD, CAD, JPY, CNY, HKD, SGD, CHF, NZD, KRW, INR. Stocks show in their own market's currency | USD |
| Up and down colours | green is up, or red is up | green is up |
| Scroll speed | Slow, Normal, Fast (20, 40, 60 pixels a second) | Normal |
| Stock data key | your free key: sign up at [twelvedata.com/register](https://twelvedata.com/register) (the page links there). Never shown on the page again. Crypto needs no key | empty |
| Stock data calls a day | the daily budget for Twelve Data (free plan: 800). Its help line says how often your stocks will update | 800 |
| Big move (%) | a move at least this big gets its own colours | 5 |
| Beep on a big move | two short tones, rising for up, falling for down | off |
| Time zone | for the clock: UTC, London, Berlin, New York, Chicago, Denver, Los Angeles, Tokyo, Shanghai, Hong Kong, Singapore, Sydney, Auckland | UTC |

Stock prices can be delayed. A tenth of the daily budget is kept for charts, and while a market is closed no calls are used.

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Ticker
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` (needs `pip install pillow` and the JetBrains Mono variable font from Google Fonts): `cd tools && python3 make_assets.py JetBrainsMono-VariableFont_wght.ttf > ../Assets.h`.

**Serial debug** (115200, type a command and Enter): `u` `d` `c` `h` up, down, press, hold; `U` / `D` keep pushing up / down until typed again; `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`); `info` the screen, every symbol, frame time and memory; `log` network log on / off; `net` which price servers can be reached from your network; `off` / `on` act as if the Wi-Fi were gone / back; `night` night light now / by the clock again.

Font: JetBrains Mono (SIL Open Font License 1.1).
