# 01_Basics - getting started, one part at a time

Board: **ESP32-S3 N16R8** (16 MB flash, 8 MB PSRAM) plugged into JogDeck.

Each folder is one sketch. Go in order: `01_Display` and `02_JogSwitch` explain the screen and the
wheel line by line. From `03_Backlight` on, that code lives in `jogdeck.h`, which is the same file
in every folder.

| Folder | Part | Use the wheel to |
|---|---|---|
| `01_Display` | Screen | press: turn the picture round |
| `02_JogSwitch` | Wheel | see each contact light up |
| `03_Backlight` | Screen light | up / down: brightness. Press: off and on |
| `04_Speaker` | Speaker | up / down: pick a note. Press: play the scale |
| `05_Battery` | Battery and charger | (just watch) |
| `06_RgbLed` | Light on the ESP32-S3 board | up / down: colour. Press: off and on |
| `07_Sleep` | Everything, switched off | hold: sleep. Press or up: wake |

### Sleeping: what to do with each pin

"Set every pin LOW" is nearly right, but not for the screen: its light is **on** when GPIO8 is LOW.

| Pin | During sleep | Why |
|---|---|---|
| 8 screen light | HIGH | LOW would switch it on |
| 13 screen reset, 10 screen select | HIGH | keeps the screen's chip asleep and deaf |
| 9, 11, 12 screen | LOW | |
| 39, 40, 41 speaker | LOW | no clock, no sound |
| 48 RGB light | send "off", then LOW | it remembers its last colour |
| 6, 14 battery | disconnected | the board drives these |
| 1 UP, 2 CENTER | input | they wake the ESP32-S3 |
| 42 DOWN | | cannot wake it: deep sleep only listens to GPIO0 - GPIO21 |

## 1. Install ESP32-S3 support in the Arduino IDE

1. Install Arduino IDE 2.x from https://www.arduino.cc/en/software
2. Open **Tools > Board > Boards Manager**, search for `esp32`, and install
   **esp32 by Espressif Systems**. (It is a big download. Wait for it to finish.)

## 2. Install the library

Open **Tools > Manage Libraries...**, search for **Lonely Binary Display** and click **Install**.
Say yes when it asks to install **Lonely Binary GFX** too.

Source and documentation: [LonelyBinaryDisplay](https://github.com/Lonely-Binary/LonelyBinaryDisplay).

## 3. Choose the board and the USB port

The ESP32-S3 board has **two USB-C ports**. Use either one, with the matching setting:

| Setting in the **Tools** menu | Value |
|---|---|
| Board | **ESP32S3 Dev Module** |
| Flash Size | **16MB (128Mb)** |
| PSRAM | **OPI PSRAM** |
| Partition Scheme | **16M Flash (3MB APP/9.9MB FATFS)** |
| USB CDC On Boot | **Disabled** on the port marked **UART**, **Enabled** on the port marked **USB** |
| Port | the one that appears when you plug the board in |

Then press **Upload** (the arrow button).

## If something does not work

- **The upload fails:** hold **BOOT**, tap **RESET**, let go of BOOT, and try again.
- **The screen stays dark:** check that the ESP32-S3 board is the right way round and not shifted
  by one pin.
- **The picture is upside down** for the way you hold it: change `JOGDECK_ROTATION` in `jogdeck.h`
  from 1 to 3.
- **The Serial Monitor is empty:** *USB CDC On Boot* does not match the port you used.
- **No sound:** you need a speaker in the SPEAKER connector. JogDeck has the amplifier, not the speaker.
- **The battery voltage jumps about and "charging" flickers:** that is what you see with no battery
  plugged in.
