<p align="center"><img src="../../../docs/images/loops/radio.gif" alt="Radio: the dial slides from a jazz station to a disco station" width="760"></p>

<h1 align="center">Radio</h1>

<p align="center"><b>Internet radio with a tuning dial.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

A little internet radio. Push the wheel and a pointer slides along the dial to the next station, with static between stations that fades into the music. The station name glows like a valve display, and the whole screen takes the colour of the station's genre. It comes with 12 free stations; change them on your phone. HLS links (`.m3u8`), the way the stations of mainland China send, play too. Ready-to-paste lists of Chinese stations are in [STATIONS-CN.md](STATIONS-CN.md). Station names and song titles in Chinese are shown too. Left alone at night, the music fills the screen as big glowing columns under the time and the date. You need a small speaker in the SPEAKER connector.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on Radio and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

The first time, JogDeck opens its own Wi-Fi, `JogDeck-XXXX`, and shows a code. Scan it with your phone, pick your Wi-Fi on the page that opens, and JogDeck remembers it. Each time it joins at start, it shows the settings page's address for 5 seconds, then plays.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the Radio project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/Radio
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in Radio:
- Radio.ino: the timing numbers (TUNE_MS, FAIL_MS, VOLUME_MS, NIGHT_BRIGHT ...), the settings page fields
  and reading them (applySettings), the wheel (handleWheel), what happens by itself (update: Wi-Fi, night
  clock, sleep, static, saving the station and volume), filling the View for the screen (draw), the serial
  test commands
- Stations.h: the 12 default stations (DEFAULT_STATIONS), MAX_STATIONS 30, the genre colours (genreColor)
- RadioStream.h, RadioStream.cpp: playing a station: an http:// stream read into PSRAM in one task, decoded
  in another (Helix MP3 from the ESP32 core, Helix AAC from ESP8266Audio) and sent to JogDeck.speaker.write();
  song titles (ICY metadata), the static between stations, the 12-band spectrum; HLS stations (playHls)
- Hls.h, Hls.cpp: HLS (.m3u8): the playlist, which piece comes next, links made whole, and the MPEG-TS
  demuxer that takes the AAC or MP3 out of each piece. Plain C++, no Arduino; tools/hls_test.cpp tests it
- Screen.h, Screen.cpp: every screen in the "Phosphor" look: the glow, the dial and pointer slide, the
  spectrum, the status bar, volume, setup and the night screen (24-band spectrum, time, date). Plain C++,
  no Arduino
- Chinese.h, Chinese.cpp: UTF-8 helpers, GBK / Latin-1 song titles to UTF-8, the Chinese font lookup
- ChineseData.h: the Chinese 12 px bitmap font (~9600 characters) and the GBK table, made by
  tools/make_chinese.py (do not edit by hand)
- Fonts.h: the bitmap fonts, made by tools/make_fonts.py (do not edit by hand)
- tools/make_fonts.py: makes Fonts.h from VT323 (32, 56, 72 px) and Silkscreen (12 px)
- Art: no image files; everything is drawn in Screen.cpp. Fonts: `pip install pillow`, then
  `python3 tools/make_fonts.py VT323.ttf Silkscreen.ttf > Fonts.h` (both from fonts.google.com). The big
  56 / 72 px fonts hold only "0123456789:%"; Latin names and titles are shown in capitals. Chinese comes
  from ChineseData.h, 1:1 in the small font and doubled in the big one. tools/preview.cpp draws the
  screens on a computer.
- Sounds: the radio stream itself, and the static (RadioStream.cpp).
- Saved data / settings: JogDeckSettings fields stations (a rows field: name, genre, stream, on), add (a paste box merged into stations by tidyStations()), channel, volume, bright, night, sleep, tz.
  The wheel writes "channel" and "volume" 3 s after the last change.

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); change as little as you can; give me every changed
file in full; if art changes, tell me how to make the PNG and the command to rebuild assets; then tell me
how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"Add a ROCK genre with its own colour"** — adds a line to the `known` table in `genreColor()` in Stations.h and the genre list in the Stations help text.
- **"Make the light on the board glow in the colour of the station's genre"** — adds a `JogDeck.rgb()` call in Radio.ino, using the station's colour.
- **"Add a sleep timer that pauses the radio after 30 minutes"** — adds a number field and a check in `update()` in Radio.ino; the pause then leads to the existing sleep.
- **"Make the volume go in steps of 2"** — changes the `step * 5` in `handleWheel()` in Radio.ino.

## How to use it

| Wheel | Playing | Volume screen | Settings address |
|---|---|---|---|
| UP | the next station: the pointer slides along the dial | louder (5 a step) | back |
| DOWN | the previous station | softer | back |
| press | pause / play | back | back |
| hold | the volume screen | the settings page's code and address | APPS |

- A station plays once the pointer has landed, so you can flick past a few without waiting. CH 05/12 and the genre show at the top, the song title (if the station sends one; not for NEWS) under the name.
- A station that does not answer shows NO SIGNAL; it skips to the next one after 3 seconds, or at once when you press.
- The volume screen closes by itself after 3 seconds.
- The settings address screen shows the code, the address as a number and `jogdeck.local`. The radio keeps playing. UP, DOWN or press goes back; it closes by itself after 3 minutes.
- **APPS** (hold on the settings address): press to open the Apps screen, to update Radio or install another JogDeck project over Wi-Fi. The radio stops while it is open and starts the station again when you hold the wheel to leave. On APPS itself, UP, DOWN or hold goes back; it closes by itself after 30 seconds.
- **Night screen.** Left alone while it plays (2 minutes by default), the screen dims and the music takes it over: tall glowing columns in the station's colour, with peaks that float down, and the time and the date (WED 17 DEC) on the right, in the time zone set on the page. The first touch only wakes it.
- **Chinese.** Station names and song titles in Chinese are shown, Simplified and Traditional (every GB2312 character, and the common ones of Hong Kong and Taiwan). Titles may come in UTF-8 or GBK. A name holds up to 16 Chinese characters.
- **Sleep.** Paused and left alone (10 minutes by default), JogDeck goes to sleep. Press or push UP to start it again; it plays the station it was on.
- **Wi-Fi.** If the Wi-Fi is gone for 15 seconds, it opens `JogDeck-XXXX` and shows the code, and goes back to playing when the Wi-Fi returns.
- At the top right: Wi-Fi bars, the battery and the clock. With 10 % battery or less, the top line says LOW BATTERY.
- Kept across power-off: the station and the volume (saved 3 seconds after the last change) and everything on the settings page.
- Radio does not use the light on the back.

## Settings page

On your home Wi-Fi the page is at `http://jogdeck.local`, or at the number shown on the screen (hold, hold again). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Stations | a list, one card per station: name (Chinese works too, up to 16 characters), genre and a stream over http:// (not https), up to 30; move, switch off, delete or add. MP3 or AAC; 64 kbit/s AAC plays best. http:// HLS links (`.m3u8`) work too. Genres with their own colour: JAZZ, ELECTRONIC, LOFI, AMBIENT, SOUL, CLASSICAL, DISCO, COUNTRY, NEWS; any other genre gets one of these colours | 12 stations |
| Add many stations at once | paste lines `NAME \| GENRE \| http://stream` (or `NAME \| http://stream`); they join the end of the list when you save | empty |
| Station to start with | 1 to 30. The wheel changes it as you tune | 6 |
| Volume | 0 to 100. Small speakers sound best well below 100. The wheel changes it too | 40 |
| Screen brightness (%) | 10 to 100 | 100 |
| Dim to the night clock after (minutes, 0 = never) | 0 to 60; the night screen shows the music, the time and the date | 2 |
| Sleep when paused for (minutes, 0 = never) | 0 to 120 | 10 |
| Time zone | a POSIX TZ string for the clock and the date: `CST-8` (China), `HKT-8` (Hong Kong), `GMT0BST,M3.5.0/1,M10.5.0` (UK), `EST5EDT,M3.2.0,M11.1.0` (US East) | `UTC0` |

**HLS stations.** A stream address may be an http:// `.m3u8` playlist: the official stations of mainland China send only this way. For example, on the page's "Add many stations at once":

```text
中国之声 | NEWS | http://ngcdn001.cnr.cn/live/zgzs/index.m3u8
音乐之声 | MUSIC | http://ngcdn001.cnr.cn/live/yyzs/index.m3u8
```

How it works: the playlist lists the newest few pieces of the programme, 3 to 10 seconds each, and grows as the station goes on. Radio starts three pieces from the newest, downloads the pieces one after another into the same 1 MB buffer as any stream, and loads the playlist again every half piece, so each piece is played once, in order, with no gap; if a piece does not come it tries once more, then goes on to the next one. A piece in MPEG-TS has its AAC or MP3 taken out (the demuxer in `Hls.cpp`); plain MP3 or AAC pieces go straight in. A master playlist (a list of streams) plays its smallest sound-only stream. Most of them send no song titles (a title in the playlist is shown). Many send 200 to 320 kbit/s, so they want good Wi-Fi and a server not too far away; a station that stops sending pieces shows NO SIGNAL and skips on. Encrypted and fMP4 (`.m4s`) streams are not supported.

## Build it yourself

Arduino IDE 2 with the esp32 board package 3.3.x (tested with 3.3.12). Libraries:

- **LonelyBinaryJogDeck**: [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch → Include Library → Add .ZIP Library
- **Lonely Binary Display** and **Lonely Binary GFX**: Library Manager, or GitHub
- **ESP8266Audio** (2.4.3): Library Manager. Only its AAC decoder is used; MP3 uses the decoder in the ESP32 board package

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/Radio
```

A build flag `-DTIME_ZONE=\"CST-8\"` sets the time zone the page starts with.

**Fonts.** `Fonts.h` is made by `tools/make_fonts.py` (needs `pip install pillow`): `python3 tools/make_fonts.py VT323.ttf Silkscreen.ttf > Fonts.h`. `ChineseData.h` is made by `tools/make_chinese.py` from [Fusion Pixel](https://github.com/TakWolf/fusion-pixel-font) 12px (the "12px proportional bdf" release) and, for a few rare characters, Noto Sans SC (fonts.google.com): `python3 tools/make_chinese.py fusion-pixel-12px-proportional-zh_hans.bdf fusion-pixel-12px-proportional-zh_hk.bdf NotoSansSC.ttf > ChineseData.h`. It adds about 280 KB to the program.

**Testing the HLS code on a computer.** `c++ -std=c++17 -O2 tools/hls_test.cpp Hls.cpp -o /tmp/hls_test`, then `/tmp/hls_test unit` (made-up playlists and data), or `/tmp/hls_test live 120 /tmp/hls http://ngcdn001.cnr.cn/live/yyzs/index.m3u8` (plays the real station for 2 minutes, like JogDeck, and writes the sound to `/tmp/hls-1.aac`; check it with `ffmpeg -v error -i /tmp/hls-1.aac -f null -`). With `-DHELIX` and the Helix sources of ESP8266Audio it also decodes the sound with the radio's own decoders (see the top of the file).

**Pictures of the screens on a computer.** `c++ -std=c++17 -O2 tools/preview.cpp Screen.cpp Chinese.cpp -o /tmp/radio_preview && /tmp/radio_preview /tmp/` writes each screen as a .ppm, drawn by the same code as on JogDeck.

**Serial test** (115200, a command and Enter): `u` `d` `c` `h` up, down, press, hold; `U` / `D` hold up / down (again: let go); `t 7` go to station 7; `stat` how it is going (it also prints this every 10 seconds); `shot` the screen (`SHOT 284 76` then raw RGB565).

Fonts: VT323 and Silkscreen (SIL Open Font License 1.1). Chinese: Fusion Pixel 12px, with glyphs from Ark Pixel and Cubic 11, and a few from Noto Sans SC (all SIL Open Font License 1.1; notices in [ChineseFont-LICENSE.txt](ChineseFont-LICENSE.txt)).
