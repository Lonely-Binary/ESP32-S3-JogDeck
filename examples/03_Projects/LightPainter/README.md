# LightPainter

JogDeck as a light-painting stick. Set a camera to a long exposure (10 s or
so) in the dark, hold JogDeck upright with the wheel on top and the screen
facing the camera, and walk across the picture. The screen shows one column of
a pattern at a time, so the photo shows the whole pattern hanging in the air.

| Wheel | In the menu | While painting |
|---|---|---|
| up / down | choose a pattern | - |
| press | count down 3-2-1, then paint | stop |
| hold | settings (speed, brightness, repeats, mirror, phone) | stop |

The countdown beeps once a second, a higher beep starts the painting and two
falling beeps end it. During the painting the screen shows nothing but the
pattern; afterwards it stays dark until you touch the wheel, so a camera that
is still open records nothing more.

## Patterns

12 built in: HELLO, LOVE, MIA, BDAY, HEART, STAR, BOLT, WAVE, PRISM, BURST,
NOTES, GRUB. Your own come from a phone: settings, PHONE, press. JogDeck joins
your Wi-Fi (or opens its own, JogDeck-XXXX) and shows a QR code for the page.

- **Your pictures**: PNG, JPEG or BMP, any size. JogDeck makes each one 284
  pixels tall, keeping its shape (at most 3000 columns wide). Black parts and
  transparent parts stay dark. A phone photo taken upright stays upright.
- **Words to paint**: one per line; a `/` starts a second line
  (`HAPPY/BIRTHDAY`). Pick their colours under "Colour of the words".

## Speed

Speed is in columns per second. Column k shows exactly k / speed seconds after
the start beep, whatever the speed, so the pattern keeps its shape in the
photo: only how wide it comes out depends on how fast you walk. HELLO is 611
columns: 5.1 s at 120 col/s, so walk about 1.5 m in 5 s.

Sending one column to the screen takes about 9 ms (screen clock 80 MHz), so
the screen shows about 100 columns a second. Measured on the board, HELLO
(611 columns):

| speed | time | columns/s | frames shown | left out |
|---|---|---|---|---|
| 60 | 10.18 s | 60.00 | 611 | 0 |
| 90 (HEART x2) | 7.11 s | 90.00 | 599 of 640 | 41 |
| 120 | 5.10 s | 119.9 | 504 | 107 |
| 240 (BOLT, 300) | 1.26 s | 239.1 | 137 | 163 |

So at 60 every column is shown; faster, some are left out but the picture
keeps its shape. For the sharpest pictures use 60 or 90 and walk slower.
If the screen ever shows torn lines, build with `-DLP_SPI_HZ=40000000`
(about 67 columns a second).

## Building

Board ESP32-S3 Dev Module (DevKitC N16R8): Flash 16MB, PSRAM OPI, Partition
"16M Flash (3MB APP/9.9MB FATFS)". Libraries: LonelyBinaryJogDeck (with
JogDeckSettings), LonelyBinaryDisplay, LonelyBinaryGFX.

The built-in patterns, the animation strips and the fonts are made by
`tools/make_assets.py` from `art/` (the design export) and two SIL OFL
fonts: JetBrains Mono (menu) and Archivo ExtraBold (painted words).

## Test interface

Serial at 921600: `u` `d` `c` `h` press the wheel, `shot` sends the screen,
`paintshot N` sends the screen N ms into the next painting, `info`, `sel N`,
`set KEY VALUE`, `put PATH N` stores a file, `ls`, `rm`, `rebuild`. Every
painting prints a line with the columns shown, the time and the columns per
second.
