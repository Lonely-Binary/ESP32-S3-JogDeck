# FlipClock

A split-flap clock for JogDeck. Six white flap cards (HH MM SS) flip like a
real flip clock: the top half falls over the hinge, the new bottom half comes
down and bounces a little as it lands, silently. Under the cards:
the date, the city and its UTC offset.

## Use

| Wheel | What it does |
|---|---|
| UP / DOWN | the previous / next city: the cards riffle to its time |
| press | seconds on / off (six cards or four bigger ones) |
| hold | the settings page: its QR code and address. Press to go back |
| while the alarm rings | press: stop. UP / DOWN: snooze 9 minutes |

The first time, JogDeck opens its own Wi-Fi `JogDeck-XXXX`: join it with a phone,
pick your Wi-Fi, and the clock sets itself from the internet. After that the
settings are at http://jogdeck.local. Hold the wheel in while JogDeck starts to
open the setup Wi-Fi again.

## Settings

- **Cities**: one per line. Known names (Sydney, Melbourne, London, New York,
  Tokyo, Beijing and about 50 more, see `zones.h`) bring their own summer-time
  rules. Your own time zone by hand: `Name | UTC offset`, e.g. `Home | +10` or
  `Kathmandu | +5:45` (no summer time), or `Name | POSIX rule`.
- 12 or 24 hour, seconds on or off
- Time: from the internet, or set by hand. By hand: type the date and time
  (`2026-12-13 14:05`, in the city on screen) and save; the box empties itself.
  The clock keeps running while JogDeck has power (USB or battery); after the
  power was off, type it again.
- Alarm: on / off, time (`07:00`), every day, Monday to Friday, weekends or once,
  its own volume. It rings in the first city's time for up to 10 minutes, and
  the light on the back flashes. The info row shows `ALARM 07:00` while it is set.
- brightness, and dimming at night (hours in the first city's time)

## Files

- `FlipClock.ino`: settings, time, wheel, sound, serial debug
- `clock_ui.h/.cpp`: the cards and the flip, in plain C++
- `zones.h`: cities and their time-zone rules
- `assets.h`: digits and the small font, made by `tools/make_assets.py`
- `tools/preview.cpp`: draws frames on a computer; `tools/deck.py`: talks to the board

Board: ESP32-S3 DevKitC N16R8 (needs PSRAM). Flash Size 16MB, PSRAM OPI PSRAM,
Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".

## Serial debug (115200)

`u d c h` wheel, `U D C` hold/let go, `shot` the screen (RLE), `s` status with
frame time, heap and PSRAM, `fz <ms>` freeze the flip `<ms>` after it started
(`fz` alone runs again), `time <unix>` set the clock by hand, `flip` flip now,
`alarm` ring now, `set <key> <value>` change a setting as the page would.

## Font

Noto Sans, by Google, SIL Open Font License 1.1 (https://openfontlicense.org).
