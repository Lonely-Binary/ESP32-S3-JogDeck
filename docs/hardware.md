# JogDeck hardware

[← Back to JogDeck](../README.md)

<p align="center"><img src="images/jogdeck-hero.png" alt="JogDeck, the screen side, with the jog wheel at one end" width="560"></p>

## Plug in the ESP32-S3 board the right way

> [!CAUTION]
> **Check the ESP32-S3 board before you power it on. Plugged in wrong, it can burn.**
>
> - **Direction:** the two USB-C ports on the ESP32-S3 board must be at the end **away from the
>   wheel**, next to the SPEAKER and BATTERY connectors, where the board says *"ESP32-S3 TYPE-C"*.
> - **Alignment:** every pin must go into its own socket hole. Make sure the board is not
>   shifted by one pin, and that no pin is left hanging outside the socket.
> - Only plug in USB or a battery **after** you have checked both.

<p align="center"><img src="images/jogdeck-assembly.gif" alt="Animation: the ESP32-S3 board is first shown the wrong way round (USB-C at the wheel end) and shifted by one pin, both crossed out, then the right way: USB-C away from the wheel, every pin in its own socket, pressed in, then USB plugged in" width="720"></p>

<p align="center"><img src="images/jogdeck-plugged-in.png" alt="The ESP32-S3 board plugged into the back of JogDeck: the USB-C ports are at the end away from the wheel" width="480"></p>

## What is on the board

- **2.25 inch colour screen**, 284 × 76 pixels, ST7789P3, SPI
- **Jog wheel**: up, down and press
- **Speaker connector** with an I²S amplifier (NS4168)
- **Battery connector** with a charger (TP4054) and battery voltage measurement
- **Sockets for an ESP32-S3 DevKitC board** (N16R8: 16 MB flash, 8 MB PSRAM), 2 × 22 pins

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

<p align="center"><img src="images/jogdeck-back.png" alt="The back of JogDeck, with the pin numbers printed next to each part" width="620"></p>

**Free for your own use:** 4, 5, 7, 15, 16, 17, 18, 21, 38 and 47. They have no connector on
JogDeck. Pins 35, 36 and 37 look free but belong to the PSRAM on an N16R8 board.

What each pin should do while JogDeck sleeps is in the
[Getting started guide](../examples/01_Basics/README.md#sleeping-what-to-do-with-each-pin).

## Battery

- Use a **single-cell 3.7 V lithium battery** with a 1.25 mm 2-pin plug.
- **Check + and − before you plug it in.** They are printed next to the connector, and batteries
  with the same plug are sold with the wires either way round. The wrong way can destroy the board.
- The charger is set to about **500 mA**, so use a battery of **500 mAh or more**.
- It charges while the ESP32-S3 board is plugged into USB. JogDeck has no power switch, so on battery
  your program should put it to sleep: see [`07_Sleep`](../examples/01_Basics/07_Sleep). Press the wheel
  in, or push it up, to wake it.
- Sleep still uses a little current. **Unplug the battery if you put JogDeck away for long.**

## Speaker

JogDeck has the amplifier (NS4168, I²S), not the speaker. Plug a small speaker into the SPEAKER
connector for the projects that make sound (Radio, LuckyReels, FlipClock's tick, the games).

## Case

A 3D-printed case: one front shell and swappable backs that snap on (desk stand, wedge, or a hook for
the top of a laptop or monitor screen), each standard or 10 mm deeper with room for a battery. No
screws, no supports. Files, print settings and the editable source are in [case/](../case/README.md).

<p align="center"><img src="../case/images/jogdeck-case-desk.png" alt="JogDeck in the printed case, on the desk stand" width="420"></p>
