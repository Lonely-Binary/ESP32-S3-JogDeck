# JogDeck case and desk stand

A two-part snap-together case and a desk stand for JogDeck with the ESP32-S3 board plugged in.
No screws and no supports. Everything prints on one plate.

<p align="center"><img src="images/jogdeck-case-hero.png" alt="JogDeck in the black and teal case, screen on" width="560"></p>
<p align="center"><img src="images/jogdeck-case-desk.png" alt="JogDeck on the desk stand" width="420"> <img src="images/jogdeck-case-exploded.png" alt="Exploded view: front shell, JogDeck, back shell" width="300"></p>

## Print it

Open [`print/jogdeck-case-all.3mf`](print/jogdeck-case-all.3mf) in Bambu Studio, slice and print.
The front shell, back shell and stand are already laid out and oriented on one plate.

| | |
|---|---|
| Printer | Bambu Lab P1S (any printer with a 256 mm bed works with the STL files) |
| Nozzle / material | 0.4 mm, PLA |
| Layer height | 0.2 mm |
| Supports | **Off.** No part needs them. |
| Time / filament | about 1 h 18 min, 36.7 g (all three parts) |

- Do **not** use auto-orient. The front shell prints screen side down, the back shell back side
  down and the stand standing on its end.
- Two colours: print the front and back shells in different colours (shown: black front, teal back,
  black stand). No AMS needed, one colour per part.

<p align="center"><img src="images/jogdeck-case-plate.png" alt="The three parts on the print plate" width="480"></p>

| File | What it is |
|---|---|
| `print/jogdeck-case-all.3mf` | Front + back + stand on one plate |
| `print/jogdeck-case-stand.3mf` | The stand only |
| `print/jogdeck-case-test.3mf` | A short test piece (wheel end of both shells, about 25 min) to check the fit first |
| `stl/` | Each part as STL, in print orientation |
| `step/` | Each part as STEP, plus `jogdeck-case-assembly.step` |
| `source/build_case.py` | The parametric FreeCAD script that makes all of the above |

## Put it together

1. Lay the front shell face down and drop JogDeck in, screen down, with the wheel in its slot.
2. Press the back shell straight down. Four snap bumps on the long sides click in.
3. To open it, pull the back shell off at the wheel slot with a fingernail.
4. Stand: lay the case in the slot with the wheel on the right; the USB cable leaves on the left.
   The screen leans back 25 degrees.

BOOT and RESET are reached with a pin through the two small holes in the back (take the case off the
stand first). A battery up to about 5 × 18 × 40 mm fits between the two boards; check the plug
polarity before you buy one.

## Change it

All sizes are parameters at the top of [`source/build_case.py`](source/build_case.py). Run it with
FreeCAD 1.x (`freecadcmd build_case.py`); it writes new files into `stl/` and `step/`.

| If | Change | Now |
|---|---|---|
| The board does not go in, or rattles | `GAP` | 0.35, ±0.1 per step |
| The halves are too tight or come apart | `SNAP_OUT` | 0.40, −/+0.05 per step |
| The wheel rubs | `GAP_WHEEL` | 0.60, +0.2 |
| You want another stand angle | `TILT` | 25 (higher leans the screen further back) |
