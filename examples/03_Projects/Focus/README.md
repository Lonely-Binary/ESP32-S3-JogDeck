# Focus

A pomodoro timer for your desk. Focus for 25 minutes, rest for 5, and after
four rounds take a long break. The colour block is the time that is left: it
recedes like the tide. Red for focus, mint for a break, periwinkle for the long
break. The light on the back glows in the same colour.

## Controls

| Wheel | Start screen | Running | Bell ringing |
|---|---|---|---|
| press in | start | pause / go on | next part |
| UP / DOWN | focus length, 5 to 90 min | nothing (no slips) | nothing |
| hold | today's tally | give up this part | back to start |

On today's tally, hold again for the settings page. Holding the wheel in while
JogDeck starts opens the settings too.

## Settings

A web page, on JogDeck's own Wi-Fi (`JogDeck-XXXX`, scan the code on the
screen) or, once it knows yours, at `http://jogdeck.local`:

- focus, short break and long break lengths, rounds before the long break
- sound on / off and volume, the light on the back on / off
- set the clock from the internet, and the time zone: TODAY then starts at
  midnight and survives a flat battery. Without it, TODAY counts from power on.

The Wi-Fi is on only while the settings screen shows, and for a moment at
power-on when the clock is set from the internet.

## Sleep

A minute untouched on the start screen (five minutes paused) shows SLEEP and
counts down 10 s. Press the wheel in or push it UP to wake it; today's count,
the round and a paused timer are kept.

## Files

- `Focus.ino` - the timer, settings, sound, light, sleep
- `ui.cpp`, `ui.h` - every screen, drawn into the screen buffer
- `assets.h` - the design's fonts and labels, made by `tools/make_assets.py`
- `tools/preview.cpp` - draws every screen on a computer, no board needed
- `tools/deck.py` - drives the serial debug interface and saves screenshots

Fonts: Big Shoulders Display and Space Grotesk, SIL Open Font License.
