# MacDeck protocol (JogDeck <-> JogDeck Helper), version 1

JogDeck runs the server; the Mac app (JogDeck Helper) connects to it.

## Finding JogDeck

- TCP port **8091** on the JogDeck's IP.
- Bonjour / mDNS service **`_macdeck._tcp`**, instance name `JogDeck-XXXX` (last 4 hex of the
  board's MAC address), TXT record:
  - `id` = the board's id, 12 lowercase hex (its Wi-Fi MAC address)
  - `name` = the name set on the JogDeck's phone settings page (default `JogDeck`)
  - `ver` = MacDeck version, e.g. `1.0.0`
  - `paired` = `1` when JogDeck is paired with a Mac, else `0`
  - `pairing` = `1` when JogDeck accepts a new Mac now (not paired yet, or PAIR WITH MAC chosen in its menu)

## Lines

Every message is one line of UTF-8 ending in `\n`, at most 1500 bytes. Hex is always lowercase.
Strings meant for the screen are upper-case ASCII; the only other characters allowed are
`·` (U+00B7) and `°` (U+00B0).

Before authentication lines are plain JSON objects (they start with `{`). After authentication
every line is **signed**:

    <seq> <tag> <json>

- `seq`: decimal, 1 for the first signed line in each direction, then +1 each line.
- `tag`: the first 16 bytes (32 hex) of `HMAC-SHA256(SK, dir + "|" + seq + "|" + json)` where
  `dir` is `D` for JogDeck -> Helper and `H` for Helper -> JogDeck, and `json` is the exact bytes sent.
- A line with a wrong tag, or a `seq` that is not exactly the last one + 1, closes the connection.

## Keys

- **K** (32 bytes): the pairing key, made once when pairing, kept by JogDeck (NVS) and by the
  Helper (Keychain, with JogDeck's `id`).
- **SK** (32 bytes): the session key, `HMAC-SHA256(K, "session|" + dnonce + "|" + hnonce)`.

All HMACs are HMAC-SHA256 with the key as raw bytes and the message as the ASCII text shown.

## Connect

1. JogDeck sends (plain) as soon as the connection opens:
   `{"t":"hello","v":1,"id":"a1b2c3d4e5f6","name":"DESK JOGDECK","nonce":"<32 hex, 16 random bytes>","paired":1,"pairing":0}`
2. A paired Helper answers (plain):
   `{"t":"auth","hid":"<16 hex, the Helper's id>","nonce":"<32 hex>","mac":"<64 hex>"}`
   with `mac = HMAC-SHA256(K, "auth|" + dnonce + "|" + hnonce + "|" + hid)`.
3. JogDeck checks that `hid` is its paired Helper and the `mac`, then sends the first signed line
   `{"t":"welcome","name":"DESK JOGDECK","ver":"1.0.0"}`. Otherwise it sends (plain)
   `{"t":"error","e":"auth"}` (wrong key or another Mac) or `{"t":"error","e":"unpaired"}`
   (JogDeck is not paired) and closes.
4. One Helper at a time: a newly authenticated connection replaces the old one. A connection
   that is not authenticated (or pairing) within 10 s is closed. JogDeck closes a session it has
   not heard from for 15 s; the Helper reconnects every 3 s while it can see the board.

## Pair (numeric comparison, like Bluetooth)

1. After `hello` with `pairing:1`, the Helper sends (plain):
   `{"t":"pair","hid":"<16 hex>","hname":"STUDIO MAC","pub":"<64 hex X25519 public key>"}`
   If JogDeck is not accepting a new Mac: `{"t":"error","e":"locked"}` and close.
2. JogDeck makes its own X25519 key pair and answers `{"t":"pairkey","pub":"<64 hex>"}`.
3. Both compute `Z = X25519(own private, other public)` (32 bytes, RFC 7748; all-zero Z is refused), then
   - `K    = HMAC-SHA256(Z, "macdeck-key|"  + devPub + "|" + helperPub)`
   - `code = big-endian uint32 of the first 4 bytes of HMAC-SHA256(Z, "macdeck-code|" + devPub + "|" + helperPub)`, mod 10000,
     shown as 4 digits with leading zeros.
     (`devPub`, `helperPub` are the 64-hex strings as sent.)
4. Both show the code. When the person confirms on the Mac, the Helper sends
   `{"t":"pairok","mac":"<hex HMAC-SHA256(K, "confirm-H|" + dnonce)>"}`; when they press the
   wheel on JogDeck, JogDeck sends `{"t":"pairok","mac":"<hex HMAC-SHA256(K, "confirm-D|" + dnonce)>"}`.
   Each side checks the other's `mac`.
5. A side that has sent its own `pairok` and received a valid one from the other side keeps K
   (JogDeck also keeps `hid` and `hname`). JogDeck then sends `{"t":"paired"}` and closes the
   connection; the Helper connects again and authenticates (Connect, step 2).
6. Either side may send `{"t":"paircancel"}` (Cancel on the Mac, hold on JogDeck) and close.
   Pairing gives up after 120 s.

## After authentication (all signed)

### Helper -> JogDeck

**stats**, once a second (and at once after an action):

| key | meaning |
|---|---|
| `t` | `"stats"` |
| `name` | the Mac's name, upper case, at most 20 characters (`"STUDIO MAC"`) |
| `now`, `tz` | Unix time in seconds, and the Mac's offset from UTC in seconds (for the MAC ASLEEP clock) |
| `cpu` | total CPU use, 0..100 |
| `p`, `e` | per-core use 0..100: performance cores, efficiency cores (Intel: all in `p`, `e` empty). At most 16 and 8 |
| `mp` | memory pressure as in Activity Monitor: 0 normal (green), 1 elevated (yellow), 2 critical (red) |
| `mpct` | memory used, percent of total |
| `mpp` | memory pressure as a percent for the pressure bar: 100 - `kern.memorystatus_level` (-1 unknown) |
| `mu`, `mt`, `sw` | memory used GB (1 decimal), total GB (integer), swap used GB (1 decimal) |
| `df`, `dt`, `dn` | startup disk free GB, total GB, its name (`"MACINTOSH HD"`) |
| `dr`, `dw` | disk read / write MB/s (all disks) |
| `x` | up to 2 external volumes: `[["FIELD SSD", freeGB, totalGB], ...]` |
| `nd`, `nu` | network down / up MB/s |
| `rssi` | Wi-Fi signal dBm, 0 when not on Wi-Fi |
| `nb` | GB received + sent since the Mac started |
| `b` | `null` on a Mac without a battery, else `{"p":84,"c":1,"ac":1,"m":48,"h":92,"cy":318,"tc":31}`: percent, charging, on power, minutes left (to full when charging, to empty otherwise; -1 unknown), health % (max capacity), cycle count, battery temperature °C (-99 unknown) |
| `tc` | top 3 by CPU: `[["RENDERKIT",61],["CODEBENCH",24],["TUNEHALL",9]]` (percent of one core, as in Activity Monitor) |
| `tm` | top 3 by memory: `[["RENDERKIT",8.2],...]` GB |
| `bk`, `bkd` | whole days since the last Time Machine backup (-1: not set up or unknown), and its date `"9 DEC"` |
| `aw`, `mic`, `foc`, `dark` | keep awake on, microphone muted, Focus on (-1: no Focus shortcuts set up), dark mode on: 0 / 1 |
| `tr` | Trash size GB (-1 unknown) |
| `nx` | external drives that can be ejected |
| `al` | the actions the person allows in the Helper, a bit each: 1 awake, 2 mic, 4 focus, 8 lock, 16 screen, 32 snap, 64 theme, 128 eject, 256 trash |

**alert**, when the Helper sees one (each kind once, again only after it has cleared):
`{"t":"alert","k":"disk","big":"DISK NEARLY FULL","sub":"MACINTOSH HD · 23 GB LEFT (7%)"}`

| `k` | when | example `big` / `sub` |
|---|---|---|
| `disk` | startup disk free < 10 % (again after > 12 %) | `DISK NEARLY FULL` / `MACINTOSH HD · 23 GB LEFT (7%)` |
| `mem` | memory pressure critical for 10 s (again after 60 s normal) | `MEMORY CRITICAL` / `PRESSURE RED · SWAP 6.4 GB` |
| `bat` | on battery at 15 % or less (again after charging or > 20 %) | `BATTERY LOW` / `15% · ABOUT 0:38 LEFT` |
| `cpu` | one process at 90 % or more for 5 minutes (again after < 50 % for a minute) | `CPU AT 100%` / `RENDERKIT · FOR 5 MIN` |
| `bk` | Time Machine set up and last backup over 7 days ago (again a day later) | `NO BACKUP 7D` / `LAST TIME MACHINE: 9 DEC` |

**done**, the answer to a `do`: `{"t":"done","n":7,"a":"mic","ok":1,"msg":""}`; when `ok` is 0, `msg` says why in at most
16 characters: `NOT ALLOWED` (switched off in the Helper), `NEEDS ACCESS` (a macOS permission is missing),
`SET UP FOCUS` (no Focus shortcuts), `NO DRIVES`, `TRASH EMPTY`, `FAILED`.

### JogDeck -> Helper

**do**, an action chosen on the wheel: `{"t":"do","n":7,"a":"mic","on":1}`

| `a` | `on` | does |
|---|---|---|
| `awake` | 1 / 0 | keep the Mac awake (no idle sleep) / allow sleep |
| `mic` | 1 / 0 | mute / unmute the default input device |
| `focus` | 1 / 0 | run the Shortcut "JogDeck Focus On" / "JogDeck Focus Off" |
| `lock` | - | lock the screen |
| `screen` | - | put the displays to sleep |
| `snap` | - | take a screenshot (as Shift-Command-3) |
| `theme` | 1 / 0 | dark mode on / off |
| `eject` | - | eject every external drive |
| `trash` | - | empty the Trash (JogDeck has already asked twice) |

The Helper runs only these, only the ones switched on, and only for its authenticated JogDeck.
`n` is JogDeck's command counter; the Helper repeats it in `done`.
