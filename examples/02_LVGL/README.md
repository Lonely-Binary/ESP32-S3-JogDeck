# 02_LVGL - widgets on the long screen

[LVGL](https://lvgl.io) is a library of ready-made widgets: buttons, sliders, charts and so on.

## WidgetGallery

<p align="center"><img src="../../docs/images/widget-gallery.png" width="868" alt="All 27 pages"></p>

| Wheel | Turning pages | Trying a widget |
|---|---|---|
| Up / down | previous / next page | work the widget, or move to the next one |
| Press | start trying (pages that say *press to try*) | press it |
| Hold | | back to turning pages |

The *Slider* page is real: it sets the light of the screen.

**To use a widget in your own sketch,** find its page in
[`pages.h`](WidgetGallery/pages.h). Each page is one short function.

**To add a page,** write a function that fills `body`, a box of 284 × 56 pixels, and add a line to
the `pages` table at the end of `pages.h`.

Not in the gallery: LVGL's calendar, which needs a taller screen, and a few containers (menu, tile
view, window) that do the same job as the gallery's own pages.

## Setup

1. Set up the Arduino IDE as in [01_Basics](../01_Basics/README.md). **PSRAM must be OPI PSRAM.**
2. In **Tools > Manage Libraries...**, install **Lonely Binary LVGL**, and say yes to the libraries
   it needs. Source: [LonelyBinaryLVGL](https://github.com/Lonely-Binary/LonelyBinaryLVGL).
3. Do **not** install the separate library called `lvgl`. It is already inside.
