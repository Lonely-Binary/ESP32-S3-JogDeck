# Radio changelog

What changed in each version of Radio, newest first. The version is also in `Radio.ino` (`APP_VERSION`) and at the foot of the phone settings page.

## 1.5.0 · 2026-12-17

- HLS stations play: a station's address may be an http:// .m3u8 playlist, the way the official stations of mainland China send (CNR 中国之声 and 音乐之声, CRI, Henan, Shanghai and many more). Radio fetches the playlist, starts three pieces from the newest, downloads the pieces in order and loads the playlist again as it grows, every piece once, with no gap. Pieces in MPEG-TS (AAC or MP3 inside) and plain MP3 or AAC pieces both play; a master playlist plays its smallest sound-only stream. A station that stops sending pieces shows NO SIGNAL and skips on, as any other.
- The stream buffer is 1 MB now (in PSRAM), so the pieces of an HLS station, which come in bursts of 3 to 10 seconds, play without breaks.
- A redirect to a relative address is followed now too.
- The top line shows the JogDeck's address on your Wi-Fi and the date in turn, 5 seconds each, while it plays (the genre steps aside for the address, which did not fit beside it before); without Wi-Fi only the date.

## 1.4.0 · 2026-12-17

- The stations on the phone settings page are a list now, one card per station: name, genre and stream address in their own boxes, move a station up or down, switch it off the dial without losing it, delete it, or add one.
- A new box takes many stations at once: paste lines of NAME | GENRE | http://stream and they join the end of the list when you save.
- A new night screen: left alone while it plays, the music fills the screen as tall glowing columns in the station's colour, with peaks that float down, and the time and the date (WED 17 DEC) are shown big on the right. It draws 20 times a second, calmly, at the night brightness.
- While it plays, the top line also shows the date and the JogDeck's address on your Wi-Fi, in turn every 5 seconds.
- Chinese: station names and song titles in Chinese are shown, Simplified and Traditional (every GB2312 character, and the common ones of Hong Kong and Taiwan), in a 12 px pixel font, doubled for station names. Song titles sent in GBK are understood as well as UTF-8, and accented titles sent in Latin-1 now show their letters instead of "?". A station name holds up to 48 bytes now: 16 Chinese characters.

## 1.3.0 · 2026-12-15

- APPS in the menu: update this program, or install another, over Wi-Fi. Hold on the settings address to reach it.

## 1.2.0 · 2026-12-15

- Apps: hold the wheel UP while switching on to update this program, or swap it for another JogDeck project, over Wi-Fi. The phone settings page has a new Software card that does the same.
- A program installed over Wi-Fi that fails to start goes back to the one before by itself.

## 1.1.0 · 2026-12-15
- New look for the phone settings page, in light and dark. Adding a Wi-Fi network there now says straight away if the password is wrong.

## 1.0.0 · 2026-12-13
- First release. A little internet radio with a tuning dial.
