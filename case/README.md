# JogDeck case

One front shell, nine backs. Print the front once, then swap the back to stand JogDeck on the desk,
lean it on a wedge, hang it on top of a laptop or monitor screen, or turn it into a little radio with a
speaker and a battery inside. The desk, wedge and screen backs come in two depths: **standard**, and
**large** with room for a battery.

No screws and no supports. The halves snap together and come apart with a card in the pry notch.

<p align="center"><img src="images/jogdeck-case-laptop.jpg" alt="JogDeck hanging on the top edge of a laptop screen" width="49%"> <img src="images/jogdeck-case-monitor.jpg" alt="JogDeck hanging on the top edge of a monitor" width="49%"></p>
<p align="center"><img src="images/jogdeck-case-laptop-close.jpg" alt="Close-up: the laptop hook on a 6 mm screen" width="49%"> <img src="images/jogdeck-case-monitor-close.jpg" alt="Close-up: the monitor hook on a 19 mm screen" width="49%"></p>

## Pick a back

<p align="center"><img src="images/jogdeck-case-family.png" alt="The eight versions: desk stand, wedge, laptop hook and monitor hook, each in standard and large" width="100%"></p>

| | Standard | Large (battery space) |
|---|---|---|
| **Desk stand**: back + separate stand, screen leans back 25° | [`jogdeck-case-standard-stand.3mf`](print/jogdeck-case-standard-stand.3mf) | [`jogdeck-case-large-stand.3mf`](print/jogdeck-case-large-stand.3mf) |
| **Wedge**: the back has its own foot | [`jogdeck-case-standard-wedge.3mf`](print/jogdeck-case-standard-wedge.3mf) | [`jogdeck-case-large-wedge.3mf`](print/jogdeck-case-large-wedge.3mf) |
| **Laptop**: hangs on a 6 mm screen top | [`jogdeck-case-standard-laptop.3mf`](print/jogdeck-case-standard-laptop.3mf) | [`jogdeck-case-large-laptop.3mf`](print/jogdeck-case-large-laptop.3mf) |
| **Monitor**: hangs on a 19 mm screen top | [`jogdeck-case-standard-monitor.3mf`](print/jogdeck-case-standard-monitor.3mf) | [`jogdeck-case-large-monitor.3mf`](print/jogdeck-case-large-monitor.3mf) |

**The front shell is the same in all eight files.** If you already have one, print only plate 2 (the back).
No battery? Print a standard back. The large backs are 10 mm deeper to make room for one.

### Radio

<p align="center"><img src="images/jogdeck-case-radio.jpg" alt="JogDeck radio: the front shell on a teal body with a black speaker grille, and the grille pulled out to show the speaker and battery" width="100%"></p>

A body with a speaker and battery box underneath, and a grille panel that snaps into it. The front shell is the
same one. Print [`jogdeck-case-radio.3mf`](print/jogdeck-case-radio.3mf): plate 1 (black) is the front shell and
the grille panel, plate 2 (teal) is the body. It stands 73 × 60 × 24 mm on the desk.

- Speaker: 30 × 20 × 7 mm, held by six small crush ribs in the frame on the back of the grille panel.
- Battery: behind the speaker, up to about 64 × 20 × 13.9 mm (an 801350 fits easily).
- Lanyard: a straight 3 mm hole at the bottom corner of the wheel end, from the back to the end face.

### Flat radio

<p align="center"><img src="images/jogdeck-case-radio-flat.jpg" alt="JogDeck flat radio in black, red and white: front with the white grille, and the red back" width="100%"></p>

The same radio on the outside (73 × 60.3 × 24 mm), split front to back instead, so every part lies under
15 mm and it packs flat. It does not use the shared front shell: the front half is its own part.
Print [`jogdeck-case-radio-flat.3mf`](print/jogdeck-case-radio-flat.3mf), shown in classic black and red:

| Plate | Part | Colour | Time | Filament |
|---|---|---|---|---|
| 1 | Front half (screen frame + front of the speaker box), screen side down | Black | 33 min | 14.1 g |
| 2 | Back half (back, walls, rest of the box), back side down | Red | 30 min | 16.7 g |
| 3 | Grille panel (the same part as the radio's), face down | White | 16 min | 3.8 g |

Filament: PLA in black, red and white, about 15 g, 17 g and 4 g. The colours in the file are #1A1A1A,
#C12E1F and #F2F2EF.

- Eight snaps on the long walls hold the halves together; two solid blocks at the wheel end and two
  locating pins keep them lined up. No screws, no supports.
- Speaker 30 × 20 × 7 mm and battery up to about 64 × 20 × 13.9 mm, as in the radio. Same lanyard hole.
- Two earlier versions were test-printed and changed after each print. This version has not been printed yet.

## Print it

Open a `.3mf` in Bambu Studio. Each file has two plates: plate 1 is black (the front shell, plus the
stand in the desk-stand files) and plate 2 is teal (the back). Slice and print each plate.

| | |
|---|---|
| Printer | Bambu Lab P1S (the STL files work on any printer with a 256 mm bed) |
| Nozzle / material | 0.4 mm, PLA |
| Layer height | 0.2 mm |
| Supports | **Off.** No part needs them. |

| Part | Time | Filament |
|---|---|---|
| Front shell | 28 min | 7.6 g |
| Front shell + stand (standard / large) | 1 h 3 min / 1 h 7 min | 27 g / 31 g |
| Back for the stand, standard / large | 22 min / 30 min | 9 g / 15 g |
| Wedge back, standard / large | 42 min / 51 min | 19 g / 27 g |
| Laptop back, standard / large | 48 min / 55 min | 17 g / 24 g |
| Monitor back, standard / large | 49 min / 55 min | 18 g / 26 g |
| Radio: front shell + grille panel / body | 36 min / 40 min | 11 g / 23 g |
| Flat radio: front half / back half / grille panel | 33 min / 30 min / 16 min | 14 g / 17 g / 4 g |

Times are from Bambu Studio's estimate for the P1S.

- Do **not** use auto-orient. The front prints screen side down, the stand back prints back side down,
  and the wedge, laptop and monitor backs print standing on the wheel end. The radio body prints back side
  down and its grille panel face down. The flat radio's front half prints screen side down, its back half
  back side down.
- Two colours, no AMS needed: one colour per plate (shown: black front, teal back). The flat radio has three
  plates, one per colour.

## Put it together

1. Lay the front shell face down and drop JogDeck in, screen down, with the wheel in its slot.
2. Press the back straight down until the six snap bumps click in (three per side).
3. To open it, push a card or thin plastic tool into the pry notch at the wheel end and twist.
   On the desk-stand back the notch is on the bottom edge; on the wedge, laptop and monitor backs it
   is on the top edge.

**Desk stand:** lay the case in the slot with the wheel on the right; the USB cable leaves on the left.

**Laptop and monitor:** slide the hook down over the top of the screen. The front lip covers only
4 mm of the bezel, so it doesn't hide the picture. The slot is 0.4 mm wider than the screen. A strip of
0.5 mm foam tape inside the slot makes it snug and protects the screen. Most laptops have a camera in
the middle of the top bezel, so hang JogDeck to one side.

**Large backs and a battery:** the large backs are 10 mm deeper, with an open space for a battery
behind the ESP32-S3:

| Back | Battery space (L × W × H) |
|---|---|
| Large stand / laptop / monitor | about 57 × 21 × 10 mm, or 51 × 25.7 × 10 mm |
| Large wedge | about 45 × 21 × 10 mm, or 39 × 25.7 × 10 mm |

- Stick the battery to the inside of the back with double-sided foam tape.
- The battery plug is between the two boards at the USB end. Run the wire up through one of the two
  channels in the USB-end corners.
- Check the plug polarity before you buy a battery.
- Two solid ribs in the large backs stop the ESP32-S3 0.3 mm above its shield can, so it doesn't rattle without a battery.
- With a battery fitted, the battery covers the BOOT and RESET pin holes. You don't need them to flash
  over USB.

**Speaker:** slots at both ends line up with the gap between the two boards. A 30 × 20 mm speaker fits
there.

**Radio:**

1. With the front shell off, find the hole at the USB end, in the corner of the box next to the back. Pass the
   speaker's and the battery's MX1.25 plugs up through it, one at a time, and plug them in between the
   boards.
2. Put the front shell back on. It covers the hole; the wires run along the channel in the front shell's
   corner and down through the hole.
3. Press the speaker into the frame on the back of the grille panel (foam on its back helps the battery hold
   it), put the battery in behind it, and push the panel in until both tongues click into the windows in
   the end walls.
4. To take the panel out, push both tongues in through those windows with a toothpick and pull.
   The front shell's bottom pry notch is covered by the box, so use the one on the top edge.

**Flat radio:**

1. Plug the speaker and the battery in between the two boards.
2. Lay the front half screen side down and put JogDeck in, screen down, with the wheel in its gap. Lay the
   speaker and battery wires in the channel at the USB end of the divider.
3. Hold the back half tilted, hook its USB-end openings over the two USB ports, then swing it down about the
   USB-end bottom edge and press the wheel end until the snaps click.
4. Put the speaker in the grille panel's frame, the battery in the box behind it, and push the panel in.
5. To open it, put a card in the pry notch on the top edge at the wheel end, lift that end and swing the back
   half up towards the USB end.

## Change it with AI

Want a deeper back for your battery, a hook for another screen, or tighter snaps? Paste this into ChatGPT, Gemini
or any AI chat, and swap the second line for what you want:

```
Read https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt (the case section)
then change the JogDeck case: make the large desk-stand back deep enough for my 55 x 20 x 14 mm battery
```

Other second lines to try:

- `then change the JogDeck case: add a hook for my 25 mm monitor`
- `then change the JogDeck case: the snaps are too loose, make them a little tighter`
- `then change the JogDeck case: lean the desk stand back 35 degrees`

A coding AI with the repository open (Codex, Cursor, Copilot) changes the parameter and runs the script for you,
and you get new STL files. A chat AI tells you which line to change and the two commands to run. Either way the
front shell stays the same, so it still fits every back. A changed part has not been printed by us: print it
once to check before you print a batch.

## Change it

The sizes are parameters at the top of the scripts in [`source/`](source/). Run them with FreeCAD 1.x;
they write new files into `stl/` and `step/`:

```
cd case/source
freecadcmd build_case_family.py   # front, the stand and wedge backs, the stands
freecadcmd build_screen_hook.py   # the laptop and monitor backs
freecadcmd build_radio.py         # the radio body and grille panel
freecadcmd build_radio_flat.py    # the flat radio's front and back halves (grille panel: build_radio.py)
```

`build_case.py` holds the shared base shapes. The other scripts use it.

| If | Change | Now |
|---|---|---|
| The halves are too tight or come apart | `SNAP_OUT` in `build_case_family.py` | 0.80, −/+0.1 per step |
| They still pull apart too easily | `SNAP_RET` in `build_case_family.py` | 65 (degrees; higher holds harder) |
| Your screen has another thickness | `SCREENS` in `build_screen_hook.py`: add `thickness: leg length` (leg 15 for a laptop, 20 for a monitor) | `{6: 15.0, 19: 20.0}`; writes `jogdeck-case-screen<thickness>-standard/-large.stl` |
| You want more battery depth | `EXTRA` in `build_case_family.py`: battery thickness + 1 mm; changes all four large backs | 10 |
| The board rattles or does not go in | `GAP` in `build_case.py` | 0.35, ±0.1 |
| The wheel rubs | `GAP_WHEEL` in `build_case.py` | 0.60, +0.2 |
| You want another stand angle | `TILT` in `build_case.py` | 25 |
| The radio grille is too tight or falls out | `BUMP` in `build_radio.py` | 0.5, −/+0.1 per step |
| Your speaker is another size | `SPK` in `build_radio.py` | 30 × 20 × 7 mm |
| The flat radio's halves are too tight or come apart | `SNAP_OUT` in `build_case_family.py` (this also changes every other back) | 0.80, −/+0.1 per step |
