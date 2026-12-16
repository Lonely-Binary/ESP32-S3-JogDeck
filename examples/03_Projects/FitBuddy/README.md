<p align="center"><img src="../../../docs/images/project-fitbuddy.png" alt="FitBuddy: today's weight 72.4 kg, the change since yesterday and last week, 12 days in a row" width="760"></p>

<h1 align="center">FitBuddy</h1>

<p align="center"><b>A fitness buddy on your desk: 3-second weigh-ins, interval training, stand-up and water reminders.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

JogDeck sits in front of you all day, so it keeps you moving. Weigh in each morning in three seconds (press, a few nudges, press), and see the change since yesterday and last week, the 30-day trend with its 7-day average, how far to your goal and how many days in a row. Run Tabata, HIIT, a plank or your own intervals with a big timer, lime for WORK and blue for REST, and beeps for the last three seconds. Every 45 minutes it asks you to stand up, with a one-minute stretch if you like, and it keeps count of your cups of water.

It is a buddy, not a doctor: it shows numbers and trends, no advice and no labels, and a weight that goes up is shown calmly, never in red. Everything is kept in JogDeck's flash, and the phone settings page shows it as a table to copy into a spreadsheet.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on FitBuddy and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time it says HELLO. If JogDeck does not know your Wi-Fi yet, join `JogDeck-XXXX` (shown on the screen) with your phone; press NEXT for a code to scan. On the [settings page](#settings-page) set your goal weight, kg or lb, your time zone and the reminder hours. Wi-Fi gives FitBuddy the date and time; without it, it still works and counts the days from the last time it knew the date.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the FitBuddy project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/FitBuddy
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in FitBuddy:
- FitBuddy.ino: APP_VERSION; the settings page fields (declareSettings, readSettings, time zones in ZONES);
  the days kept in flash (DayRec, Preferences "fitbuddy" key "days", up to 400 days) and the CSV log on the
  settings page (writeLog, readLog); weight numbers (weightView, streak); milestones every 5 kg / 10 lb and
  the goal (checkMilestone); the weigh-in (openInput, saveWeight, faster steps while held in loop());
  workouts (presets TABATA, HIIT, PLANK, CUSTOM; MOVES; runLoop, runView, finishRun); stand-up and water
  reminders (reminders, remindMinute, standView, the stretch in loop()); the menu (ITEMS, wheelMenu);
  idle dimming and sleep; the light on the back (light); serial debug commands (serialDebug)
- Ui.h: FitView, everything a screen shows, and the screen names (UI_TODAY ... UI_MENU)
- Ui.cpp: every screen, drawn pixel by pixel into the 284x76 RGB565 buffer, with the design's own x, y,
  sizes and colours (C_L lime #C6FF3D, C_CO cobalt #2F5BFF, C_BG ink #0A0D0A, ...); text with kerning and
  letter-spacing (text, label), the right rail with its pill (rail), the page stripe (stripe), the trend
  chart (trend), the four stretch moves (MOVES)
- Fonts.h: Big Shoulders Display 800 (72/56/48/40/32/24/20 px) and Inter 600/700 (12/16 px), made by
  tools/make_fonts.py (do not edit by hand)
- Assets.h: chevrons, pills, cups, the four stretch figures, the sparkle and the last-3-second digits, made
  by tools/make_assets.py (do not edit by hand)
- tools/make_fonts.py, tools/make_assets.py: draw the letters and shapes with Google Chrome and cut them
  out (pip install pillow; Chrome installed; the two fonts from fonts.google.com)
- tools/preview.cpp: draws every screen on a computer, no board needed
- Sounds: tones only (JogDeck.speaker.tone), no sound files.
- Saved data / settings: JogDeckSettings fields unit, goal, start, move, custom, remind, sit, water, from,
  to, weekends, zone, sound, sleep, log; Preferences "fitbuddy": days, hello, epoch, plank (best plank),
  mileKg / mileLb / goalHit (milestones already shown).

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if art changes, tell me how to make the PNG and the command to rebuild assets; then tell me
how to flash it. Keep the tone kind: no medical claims, no labels for a weight, no red for a weight going up.

My change: <describe it here>
```

### Ideas to try

- **"Add a 7-minute workout preset"** — adds a line to `presets` in FitBuddy.ino (work 30, rest 10, rounds 12) and raises its size from 4 to 5 (and `presetSel` wraps with `% 5`).
- **"Remind me to stand every 30 minutes from 8:00"** — no code: set it on the settings page.
- **"Count steps of 0.2 kg from the first push"** — changes `step` in the `MD_INPUT` part of `loop()`.
- **"Use my own exercise names in the NEXT line"** — changes `MOVES` in FitBuddy.ino (keep them under 12 letters).

## How to use it

| Wheel | Does |
|---|---|
| UP / DOWN | the previous / next page: TODAY, WEIGHT, TREND, TRAIN, STAND, WATER (it wraps round) |
| press | the page's action: weigh in (TODAY, WEIGHT, TREND), choose a workout (TRAIN), stand up now (STAND), one more cup (WATER) |
| hold | the menu |

**The pages** (the stripe on the left shows which one)

| Page | Shows |
|---|---|
| TODAY | the latest weight, minutes moved, times stood up and cups of water today |
| WEIGHT | the latest weight, the change since the weigh-in before (1 DAY) and since a week ago (7 DAYS), how far TO GOAL, the days in a row (DAYS), and a bar from your start to your goal |
| TREND | the last 30 days: each weigh-in as a grey dot, the 7-day average as the lime line (that is the real trend; day-to-day ups and downs are normal), the goal dashed; the average and the goal on the right |
| TRAIN | today's workout minutes and the move goal |
| STAND | times stood up today, and when the next reminder comes (or RESUMES at the start of the reminder hours, or OFF) |
| WATER | cups today out of the goal; press adds a cup |

**Weigh in.** Press: it starts at your last weight. UP / DOWN change it by 0.1; hold them and it goes faster (0.2 after a second, 0.5 after two: ×2, FAST ×5). Press to save. Every 5 kg (10 lb) towards your goal, and the goal itself, get a MILESTONE with a sparkle. Hold instead of saving: the menu (nothing saved).

**Train.** On TRAIN press GO, then UP / DOWN to choose and press START:

| Workout | What it is |
|---|---|
| TABATA | 20 s work, 10 s rest, 8 rounds (4:00) |
| HIIT | 40 s work, 20 s rest, 10 rounds (10:00) |
| PLANK | a stopwatch, with your best plank |
| CUSTOM | your own: work / rest / rounds from the settings page |

In a workout the screen is lime for WORK and blue for REST, with the round, what comes next and a bar for the part. The last three seconds turn dark with a big pulsing number and a beep each second. Press pauses, hold stops. At the end: the time, and today's minutes (stopped in the first 10 seconds: nothing counted).

**Stand up.** Every 45 minutes (settings) in the reminder hours the screen turns lime: STAND UP, two beeps, and the light on the back breathes. Press I'M UP, or push DOWN for a one-minute stretch (reach up, lean left, lean right, shoulder rolls; press skips to the next). Hold, or 5 minutes without an answer, lets it go until next time. A reminder never breaks into a weigh-in, a workout or the menu.

**Water.** In the reminder hours, if you are behind for the time of day, the WATER page comes up with a soft beep and a blue glow on the back (at most every 90 minutes).

**The menu** (hold). UP / DOWN to move, press to choose, hold to leave.

| Item | Does |
|---|---|
| PHONE SETUP | shows the code and the address of the settings page; move the wheel to come back (hold: set up another Wi-Fi) |
| UNITS | KG or LB (every weight is shown in the new unit; the goal on the settings page is in the unit you choose) |
| SOUND | ON or OFF |
| APPS | update FitBuddy, or install another JogDeck project, over Wi-Fi |

- After 2 minutes without the wheel the screen dims; it wakes at the next touch. With "Sleep when not used" set, JogDeck goes to sleep and wakes for the next stand-up reminder (press or push UP to wake it sooner).
- A new day starts at midnight in your time zone: moved minutes, stand-ups and cups go back to 0.
- Kept across power-off: every day (weight, minutes moved, stand-ups, cups; up to 400 days), the best plank, the milestones already shown and everything on the settings page.

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the number shown on the screen (menu PHONE SETUP). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Unit | kg or lb (also UNITS in the menu) | kg |
| Goal weight | in that unit, e.g. 70.0. Empty: no goal | empty |
| Start weight | for the milestones and the goal bar. Empty: your first weigh-in | empty |
| Move goal | minutes a day, for the TRAIN bar | 30 |
| Custom workout | seconds of work / seconds of rest / rounds, e.g. 45/15/8 | 30/15/6 |
| Reminders | stand up and water, stand up only, or off | stand up and water |
| Stand up every | minutes, 15 to 120 | 45 |
| Water goal | cups a day, 4 to 12 | 8 |
| From / Until | the reminder hours | 09:00 / 17:30 |
| At weekends too | reminders on Saturday and Sunday | off |
| Time zone | for the date of each weigh-in and the reminder hours | Sydney |
| Sound | beeps for the workout, the reminders and saving | on |
| Sleep when not used | never, after 5 or after 15 minutes (for a battery) | never |
| Weight log (CSV) | the last 120 days, one line a day: `date,kg,move_min,stands,cups`. Select it all and paste it into a spreadsheet. Change or delete a weight here and save: JogDeck takes it | |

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
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/FitBuddy
```

**Fonts and shapes.** `Fonts.h` and `Assets.h` are drawn by Google Chrome from the design, so they look exactly as on the design page (needs Chrome and `pip install pillow`; the fonts from [Big Shoulders Display](https://fonts.google.com/specimen/Big+Shoulders+Display) and [Inter](https://fonts.google.com/specimen/Inter)). From the sketch folder:
`python3 tools/make_fonts.py "BigShouldersDisplay[wght].ttf" "Inter[opsz,wght].ttf" > Fonts.h` and
`python3 tools/make_assets.py "BigShouldersDisplay[wght].ttf" > Assets.h`.

**Preview on a computer.** From the sketch folder:
`c++ -std=c++17 tools/preview.cpp Ui.cpp -o /tmp/fit_preview && /tmp/fit_preview out/` writes every screen as a 284 x 76 picture, with the design's sample numbers.

**Serial debug** (115200). `u` `d` `c` `h` up, down, press, hold; `demo` 29 days of sample weights; `stand` the stand-up reminder now; `water` the water check now; `clear` forget every day; `info` the date, the days kept and the network.

Fonts: Big Shoulders Display and Inter (SIL Open Font License 1.1). Design: JogDeck Fit Buddy, "Direction A - Track".
