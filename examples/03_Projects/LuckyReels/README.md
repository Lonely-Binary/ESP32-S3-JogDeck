# Lucky Reels

A desk-top slot machine for JogDeck: three reels, a lever, lights and sound. Play money only
(STARS): no purchase, no top-up, nothing to cash out.

## Controls

| Wheel | Does |
|---|---|
| DOWN | pull the lever: the reels spin (from the attract screen too) |
| press (while spinning) | stop the next reel; they also stop by themselves, one after another |
| UP | show the bet; then UP / DOWN set 1, 2 or 3 stars, press or wait 1.6 s to close |
| hold | menu: STATS, SOUND (press steps OFF / LOW / MID / HIGH / MAX, default HIGH), RESET STARS (press twice), PAY TABLE; hold again to leave |

## Pays (times the bet)

| | |
|---|---|
| three specials (the JogDeck eye) | 500, JACKPOT |
| three 7 | 100 |
| three diamonds | 50 |
| three stars | 25 |
| three bells | 15 |
| three clovers | 10 |
| three lemons | 8 |
| three cherries | 6 |
| two cherries, anywhere | 3 |
| one cherry, anywhere | 1 |

Each reel has 18 stops (3 cherry, 3 lemon, 3 bell, 3 clover, 2 star, 2 diamond, 1 seven,
1 special). Over time about 91-94 % of the stars come back; 44 % of spins win something,
three of a kind comes about once in 46 spins, the jackpot about once in 5800. Three of a kind
paying 10x or more gets the full-screen party (BIG WIN!, or JACKPOT! for the specials).
When reels 1 and 2 match, reel 3 spins on for 1.5 s with a red frame and a rising beat.

Start: 100 stars. Out of stars: 10 free every minute, or press for the daily +50 (once every
20 hours of the deck being on or asleep; time with the power off does not count).
Stars, bet, sound and the records (best stars, biggest win, spins, jackpots) are kept in flash.

## Files

- `lr_game.h` the game (plain C++), `lr_render.h` every screen, `lr_sound.h` the sound task,
  `lr_synth.h` the synth in plain C++ (levels measured by `tools/soundtest.cpp`), `assets.h` symbols and Silkscreen glyphs (made by `tools/make_assets.py` from `art/`).
- `tools/preview.cpp` renders the screens on a computer; `tools/compare.py` checks them against
  the design (`art/design/`); `tools/simtest.cpp` plays 20000 spins; `tools/deck.py` drives the
  board over serial (commands are listed at the top of `LuckyReels.ino`).

Font: Silkscreen (SIL Open Font License).
