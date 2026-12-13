# JogDeck examples

[← Back to JogDeck](../README.md) · [Install any of them from your browser](https://lonely-binary.github.io/ESP32-S3-JogDeck/)

Open any folder in the Arduino IDE and upload it. Each one is independent. New to Arduino and the
ESP32-S3? Start with [Getting started](../examples/01_Basics/README.md).

## 1. Basics: one part at a time

The screen comes first, then the wheel, and after that every example uses both.

| | Example | What it does |
|---|---|---|
| <img src="images/screen-display.png" width="284" alt="Test picture"> | [`01_Display`](../examples/01_Basics/01_Display) | Colours, a border and text. Press the wheel to turn the picture round |
| <img src="images/screen-jogswitch.png" width="284" alt="Three boxes, DOWN is lit"> | [`02_JogSwitch`](../examples/01_Basics/02_JogSwitch) | UP, CENTER and DOWN light up as you use the wheel |
| <img src="images/screen-backlight.png" width="284" alt="Brightness bar at 80%"> | [`03_Backlight`](../examples/01_Basics/03_Backlight) | Set the brightness of the screen with the wheel |
| <img src="images/screen-speaker.png" width="284" alt="Eight bars, one per note"> | [`04_Speaker`](../examples/01_Basics/04_Speaker) | Pick a note, press to play the scale |
| <img src="images/screen-battery.png" width="284" alt="Battery level"> | [`05_Battery`](../examples/01_Basics/05_Battery) | Battery voltage, level and charging |
| <img src="images/screen-rgbled.png" width="284" alt="Colour strip"> | [`06_RgbLed`](../examples/01_Basics/06_RgbLed) | Change the colour of the light on the ESP32-S3 board |
| <img src="images/screen-sleep.png" width="284" alt="Sleeping in 30 s"> | [`07_Sleep`](../examples/01_Basics/07_Sleep) | Put everything to sleep on battery, and wake it with the wheel |

## 2. LVGL: 27 widgets, worked with the wheel

[`WidgetGallery`](../examples/02_LVGL/WidgetGallery) shows one LVGL widget per page: buttons, sliders,
rollers, charts, a keyboard, a QR code and more. Turn pages with the wheel, press it to try the
widget. Each page is a short function to copy into your own project.

<p align="center"><img src="images/widget-gallery.png" width="868" alt="All 27 pages of the widget gallery"></p>

## 3. Projects: finished things for your desk

Twelve complete programs in [`examples/03_Projects`](../examples/03_Projects), each with its full
source. See them moving on the [project gallery](../README.md#projects).
