<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/lockup-dark.svg">
    <img src="docs/images/lockup-light.svg" alt="Lonely Binary" height="48">
  </picture>
</p>

<h1 align="center">JogDeck</h1>

<p align="center"><b>ESP32-S3 Blueprints No.03</b> · a Lonely Binary series (<a href="#about-esp32-s3-blueprints">about</a>)</p>

<p align="center">
  A long 2.25 inch colour screen, a jog wheel and a speaker output, on the back of an ESP32-S3 board.<br>
  One long screen. One jog switch. Your code.
</p>

<p align="center">Programs use the <b><a href="https://github.com/Lonely-Binary/LonelyBinaryJogDeck">LonelyBinaryJogDeck</a></b> library (Arduino Library Manager, and MicroPython): the screen, wheel, speaker, battery and sleep in one line each.</p>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>Flash from your browser</b></a>: put any example on the board from Chrome or Edge, no Arduino IDE needed.</p>

<p align="center"><img src="docs/images/jogdeck-hero.png" alt="JogDeck, the screen side, with the jog wheel at one end" width="560"></p>

> [!CAUTION]
> **Check the ESP32-S3 board before you power it on. Plugged in wrong, it can burn.**
>
> - **Direction:** the two USB-C ports on the ESP32-S3 board must be at the end **away from the
>   wheel**, next to the SPEAKER and BATTERY connectors, where the board says *"ESP32-S3 TYPE-C"*.
> - **Alignment:** every pin must go into its own socket hole. Make sure the board is not
>   shifted by one pin, and that no pin is left hanging outside the socket.
> - Only plug in USB or a battery **after** you have checked both.
>
> <p align="center"><img src="docs/images/jogdeck-assembly.gif" alt="Animation: the ESP32-S3 board is first shown the wrong way round (USB-C at the wheel end) and shifted by one pin, both crossed out, then the right way: USB-C away from the wheel, every pin in its own socket, pressed in, then USB plugged in" width="720"></p>

<p align="center"><img src="docs/images/jogdeck-plugged-in.png" alt="The ESP32-S3 board plugged into the back of JogDeck: the USB-C ports are at the end away from the wheel" width="480"></p>

## Examples

Open any folder in the Arduino IDE and upload it, or try it first with no setup at all:
[flash it from your browser](https://lonely-binary.github.io/ESP32-S3-JogDeck/). Each one is independent. Start with
[Getting started](examples/01_Basics/README.md).

### 1. Basics: one part at a time

The screen comes first, then the wheel, and after that every example uses both.

| | Example | What it does |
|---|---|---|
| <img src="docs/images/screen-display.png" width="284" alt="Test picture"> | [`01_Display`](examples/01_Basics/01_Display) | Colours, a border and text. Press the wheel to turn the picture round |
| <img src="docs/images/screen-jogswitch.png" width="284" alt="Three boxes, DOWN is lit"> | [`02_JogSwitch`](examples/01_Basics/02_JogSwitch) | UP, CENTER and DOWN light up as you use the wheel |
| <img src="docs/images/screen-backlight.png" width="284" alt="Brightness bar at 80%"> | [`03_Backlight`](examples/01_Basics/03_Backlight) | Set the brightness of the screen with the wheel |
| <img src="docs/images/screen-speaker.png" width="284" alt="Eight bars, one per note"> | [`04_Speaker`](examples/01_Basics/04_Speaker) | Pick a note, press to play the scale |
| <img src="docs/images/screen-battery.png" width="284" alt="Battery level"> | [`05_Battery`](examples/01_Basics/05_Battery) | Battery voltage, level and charging |
| <img src="docs/images/screen-rgbled.png" width="284" alt="Colour strip"> | [`06_RgbLed`](examples/01_Basics/06_RgbLed) | Change the colour of the light on the ESP32-S3 board |
| <img src="docs/images/screen-sleep.png" width="284" alt="Sleeping in 30 s"> | [`07_Sleep`](examples/01_Basics/07_Sleep) | Put everything to sleep on battery, and wake it with the wheel |

### 2. LVGL: 27 widgets, worked with the wheel

[`WidgetGallery`](examples/02_LVGL/WidgetGallery) shows one LVGL widget per page: buttons, sliders,
rollers, charts, a keyboard, a QR code and more. Turn pages with the wheel, press it to try the
widget. Each page is a short function to copy into your own project.

<p align="center"><img src="docs/images/widget-gallery.png" width="868" alt="All 27 pages of the widget gallery"></p>

## Case

A 3D-printed case and desk stand: two shells that snap together, no screws, no supports, one plate
on a Bambu Lab P1S in about 1 h 18 min. Files, print settings and the editable source are in
[case/](case/README.md).

<p align="center"><img src="case/images/jogdeck-case-desk.png" alt="JogDeck in the printed case, on the desk stand" width="420"></p>

## The hardware

- **2.25 inch colour screen**, 284 × 76 pixels, ST7789P3, SPI
- **Jog wheel**: up, down and press
- **Speaker connector** with an I²S amplifier (NS4168)
- **Battery connector** with a charger (TP4054) and battery voltage measurement
- **Sockets for an ESP32-S3 DevKitC board**, 2 × 22 pins

## Pins

The pin numbers are also printed on the back of the board.

| Part | Pins |
|---|---|
| Screen (SPI) | SCK **12**, SDA (MOSI) **11**, CS **10**, DC **9**, RST **13** |
| Screen light | **8**, on when LOW |
| Jog wheel | UP **1**, DOWN **42**, CENTER **2**. HIGH when in use, with pull-down resistors on the board |
| Speaker (I²S) | DIN **41**, BCLK **40**, LRCLK **39** |
| Battery voltage | **6**, through a 100k/100k divider: the pin sees half the voltage |
| Charging | **14**, LOW while charging. Needs `INPUT_PULLUP` |
| RGB light on the ESP32-S3 board | **48** |

<p align="center"><img src="docs/images/jogdeck-back.png" alt="The back of JogDeck, with the pin numbers printed next to each part" width="620"></p>

**Free for your own use:** 4, 5, 7, 15, 16, 17, 18, 21, 38 and 47. They have no connector on
JogDeck. Pins 35, 36 and 37 look free but belong to the PSRAM on an N16R8 board.

## Battery

- Use a **single-cell 3.7 V lithium battery** with a 1.25 mm 2-pin plug.
- **Check + and − before you plug it in.** They are printed next to the connector, and batteries
  with the same plug are sold with the wires either way round. The wrong way can destroy the board.
- The charger is set to about **500 mA**, so use a battery of **500 mAh or more**.
- It charges while the ESP32-S3 board is plugged into USB. JogDeck has no power switch, so on battery
  your program should put it to sleep: see [`07_Sleep`](examples/01_Basics/07_Sleep). Press the wheel
  in, or push it up, to wake it.
- Sleep still uses a little current. **Unplug the battery if you put JogDeck away for long.**

## About ESP32-S3 Blueprints

**ESP32-S3 Blueprints** is a Lonely Binary series: finished things you'd actually want on your
desk, each shipped with the complete blueprint behind it. Every entry is built on the
ESP32-S3, so what you learn on one carries over to the next, and comes with the full source.

| No. | Blueprint | Status |
|---|---|---|
| 01 | **[Word Clock](https://github.com/Lonely-Binary/WordClock)**: an 11×10 word panel with six faces | ✅ Available |
| 02 | **[TinkerPad](https://github.com/Lonely-Binary/TinkerPad)**: 16 lit keys, a microphone and a speaker | ✅ Available |
| **03** | **JogDeck**: a long screen, a jog wheel and a speaker output | 🚧 This repo, in progress |

## License

[MIT](LICENSE) © 2026 Lonely Binary
