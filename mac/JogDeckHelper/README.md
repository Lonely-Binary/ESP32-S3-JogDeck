# JogDeck Helper (Mac)

The Mac companion for **MacDeck** (`examples/03_Projects/MacDeck`): a small menu-bar app that sends this
Mac's status to a JogDeck on the same Wi-Fi and runs the few actions allowed from the JogDeck's wheel.
How the two talk: [`examples/03_Projects/MacDeck/PROTOCOL.md`](../../examples/03_Projects/MacDeck/PROTOCOL.md).

People install the signed, notarised `JogDeckHelper.dmg` (open it, drag JogDeck Helper into Applications,
open it). No Terminal, no Python.

## What it does

- Finds JogDecks with Bonjour (`_macdeck._tcp`), pairs with one by a 4-digit code shown on both screens
  (X25519 key exchange, the key kept in the login Keychain), and signs every message (HMAC-SHA256).
- Once a second sends: CPU (total, performance and efficiency cores), memory pressure, used and swap, startup
  disk free and read/write rates, up to two external volumes, network rates, Wi-Fi signal and traffic since
  start, battery (charge, time left, health, cycles), the top three processes by CPU and by memory, Time
  Machine's last backup, and the state of the controls.
- Alerts: startup disk under 10 %, memory pressure red, battery at 15 %, one process at 90 % CPU or more
  for 5 minutes, no Time Machine backup for 7 days.
- Runs only these actions, each with a switch in the menu: keep awake, mute microphone, Focus, lock screen,
  display off, screenshot, dark mode, eject external drives, empty Trash (off until switched on).

Left out of 1.0 because macOS has no public interface for them: CPU and GPU temperatures, fan speeds, GPU
use and power draw. Time Machine and the Trash size are only shown when the Helper has Full Disk Access
(System Settings > Privacy & Security); otherwise they read as unknown.

## Permissions (asked only when needed, explained in the welcome window)

| Permission | For |
|---|---|
| Local Network | finding and talking to JogDeck |
| Accessibility | lock screen (Control-Command-Q) and screenshot (Shift-Command-3) |
| Automation: System Events | dark mode |
| Automation: Finder | empty Trash |
| none | keep awake, microphone mute, display off (`pmset displaysleepnow`), eject |

Focus has no public switch: the person makes two Shortcuts, **JogDeck Focus On** and **JogDeck Focus Off**
(action *Set Focus*: Do Not Disturb, Turn On / Turn Off). The Helper runs them with `/usr/bin/shortcuts`.

## Build

Needs Xcode (Swift 5.9 or newer), Python 3 with Pillow (for the icon) and the Developer ID certificate in
the login keychain.

```bash
./build.sh
```

makes `dist/JogDeck Helper.app` (universal: Apple silicon and Intel, macOS 13 or newer, hardened runtime)
and `dist/JogDeckHelper.dmg`, both signed.

### Notarise

Once, in your own Terminal (it asks for an app-specific password made at appleid.apple.com; type it there,
never into a file):

```bash
xcrun notarytool store-credentials "jogdeck-notary" --apple-id <your Apple ID> --team-id 9H7K4VLG56
```

Then:

```bash
./build.sh --notarize
```

sends the dmg to Apple, waits, staples the ticket and checks it with `spctl`.

### Publish

Upload `dist/JogDeckHelper.dmg` to a GitHub Release of this repository (the download link is
`https://github.com/Lonely-Binary/ESP32-S3-JogDeck/releases/latest/download/JogDeckHelper.dmg`) and set the
version in `docs/helper/latest.json`; the Helper checks that file once a day.

## Testing without a JogDeck

`tools/mock_jogdeck.py` plays the JogDeck's side of the protocol on this Mac (needs `pip install cryptography`):

```bash
tail -f cmds.txt | python3 tools/mock_jogdeck.py
```

and type (or append to `cmds.txt`) `do awake 1`, `do mic 1`, `stats`, `pair`. A debug build can skip Bonjour
and connect straight to it:

```bash
swift build
JOGDECK_TEST_HOST=127.0.0.1 JOGDECK_TEST_ID=0badc0ffee01 JOGDECK_TEST_CONFIRM=1 "$(swift build --show-bin-path)/JogDeckHelper"
```

(`JOGDECK_TEST_CONFIRM=1` pairs and confirms by itself; `JOGDECK_SHOW=dropdown` or `pairing` opens that view
in a window.) These switches exist only in debug builds.

## Code

| Folder | What |
|---|---|
| `App` | the app, the menu-bar item |
| `Deck` | Bonjour, the connection and protocol, pairing, keys, Keychain |
| `Stats` | CPU, memory, disk, network, battery, processes, Time Machine and Trash |
| `Actions` | the fixed list of actions (`ActionRegistry.swift`) and one file per kind, permissions |
| `Alerts` | when to send an alert |
| `UI` | menu panel, pairing and welcome windows |
| `Update`, `LoginItem` | update check, open at login |

New Mac-side features for other JogDeck programs go in their own folder next to these.
