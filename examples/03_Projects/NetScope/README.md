<p align="center"><img src="../../../docs/images/project-netscope.png" alt="NetScope: WHO'S ON, 14 devices on the Wi-Fi, 2 new, a radar with a dot for each" width="760"></p>

<h1 align="center">NetScope</h1>

<p align="center"><b>A pocket network toolbox: the Wi-Fi around you, who is on your network, its health and drops, Bluetooth and tracker checks.</b></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#change-it-with-ai">Change it with AI</a> &nbsp;·&nbsp;
  <a href="#how-to-use-it">How to use it</a> &nbsp;·&nbsp;
  <a href="#build-it-yourself">Build it yourself</a> &nbsp;·&nbsp;
  <a href="../../../README.md">All projects</a>
</p>

## What it is

Twelve small tools on a sonar screen, in four groups:

| Group | Tool | What it does |
|---|---|---|
| WI-FI | WIFI SCAN | every network around you: name, signal, channel and lock (`OPEN`, `WEP`, `WPA2`, `WPA3`). Open and WEP networks get a small red mark and a calm note. Hidden networks are counted. Sort by signal, name or channel. Press on one for its address and a live signal curve |
| | CHANNELS | how crowded channels 1 to 13 are, and the best one for your router (1, 6 or 11) |
| | SIGNAL HUNT | pick a network and walk: a big meter and beeps that get faster as the signal gets stronger. Finds the router, or the best spot for a repeater |
| MY NETWORK | WHO'S ON | every device on your Wi-Fi: its address, the maker (from its MAC), its name when it tells one, and a `NEW` tag for devices never seen before. Phones that hide their real MAC show as `PRIVATE` |
| | NEW DEVICE ALERT | NetScope learns the devices on your network, then looks again every few minutes. When an unknown one joins: a full-screen alert, a tone and an amber light. Press to remember it |
| | HEALTH | pings your router and the internet every second: `NETWORK OK`, `SLOW` or `DOWN`, the last 60 seconds as a graph, the loss, a DNS check and your public address (press) |
| | OUTAGE LOG | NetScope pings in the background all the time. Every drop of 10 seconds or more lands on a 24-hour timeline, with the week's total. Kept across restarts |
| | PORT CHECK | pick one of your devices and see which common ports answer (Telnet, FTP, SSH, web, file sharing, camera streams, remote desktop, VNC). Telnet, FTP and VNC get a plain explanation |
| BLUETOOTH | BLE SCAN | what is sending Bluetooth around you, with a guess at each one (headphones, watch, phone, tracker, beacon) and a rough count of people nearby |
| | TRACKER CHECK | listens for 10, 20 or 30 minutes while you go about your day. An item tracker that is away from its owner (AirTag and Find My, Tile, SmartTag, Chipolo, Google's Find Hub) and stays near you the whole time is shown, with three calm steps for what to do |
| | FIND IT | lost your earbuds? Pick them and walk: `WARMER`, `COLDER` and faster beeps as you get close |
| EXTRAS | GUEST QR | a code your guests scan to join your guest Wi-Fi, typed once on the phone page |

> [!IMPORTANT]
> **Use NetScope only on networks you own or may test.** It only listens, and asks your own devices simple questions (who has this address, a ping, its name, whether a port answers). It never connects to other people's networks, never sends anything to their devices and never records anyone's traffic. Bluetooth counts are only counts: nothing is stored.

The ESP32-S3 has a 2.4 GHz radio only: networks on 5 GHz are not seen, and CHANNELS shows the 2.4 GHz channels.

## Install

Open the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/) in Chrome or Edge on a computer, plug a USB-C cable into the port marked UART, click Install on NetScope and pick the port. It takes about a minute.

> [!CAUTION]
> The ESP32-S3 board's USB-C ports go at the end away from the wheel, every pin in its own socket ([see how](../../../docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way)).

WI-FI and BLUETOOTH tools work at once. For MY NETWORK, NetScope needs your Wi-Fi: hold the wheel, choose PHONE SETUP and scan the code with your phone (the first time JogDeck opens its own Wi-Fi, `JogDeck-XXXX`). Pick your Wi-Fi on the page. JogDeck remembers it (other JogDeck programs use the same Wi-Fi list, up to 5 networks).

NetScope works best plugged in, so it can watch your network day and night.

## Change it with AI

Paste this into ChatGPT, Gemini or any AI chat and put your change on the last line. If your AI cannot open links, also attach the files it names.

```text
I have a JogDeck: an ESP32-S3 N16R8 board on a shield with a 284x76 colour screen, a 3-way jog switch
(UP, DOWN, press in; not a rotary encoder) and a speaker. It runs the NetScope project:
https://github.com/Lonely-Binary/ESP32-S3-JogDeck/tree/main/examples/03_Projects/NetScope
The hardware guide (board settings, library calls, rules) is https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt

Where things are in NetScope:
- NetScope.ino: the settings page fields (setup) and reading them (applySettings), the known devices
  (Known, remember, afterSweep: the first three looks learn quietly, later new ones alert), the outage log
  (Out, watchLink, outAdd), the screens (Scr, go: what starts and stops when a tool opens), the texts
  each screen shows (viewMenu, viewWifi, viewNet, viewChannels, viewHuntPick, viewHunt, viewWhos, viewDev,
  viewWatch, viewAlert, viewHealth, viewOutage, viewPortPick, viewPorts, viewBle, viewTrack, viewTrackRes,
  viewSteps, viewFindPick, viewFind, viewGuest, viewPhone), the tracker rule (trkStaying, trackTick), the
  wheel (onWheel), the sounds (beep), the light (lights), serial debug (fromSerial), setup() and loop()
- Lan.h, Lan.cpp: the own network in two background tasks: the device sweep (arpSweep, names by mDNS and
  NetBIOS in lookUpNames), PORT CHECK (LAN_PORT_LIST, tryPort: own subnet only), pings to the router and
  the internet (ping, pingTask: when a drop counts as an outage), the DNS check, the public address
  (checkPublic), the maker of a MAC (lanVendor)
- Radio.h, Radio.cpp: Wi-Fi scans (wifiLoop, following one network for SIGNAL HUNT) and Bluetooth
  (classify: what kind of device an advertisement is, and which are trackers away from their owner)
- Ui.h, Ui.cpp: every screen drawn pixel by pixel: colours, the sonar menu, lists, radar, meters, graphs
- Assets.h: fonts and icons, made by tools/make_assets.py (do not edit by hand)
- Oui.h: the makers' MAC prefixes, made by tools/make_oui.py from the IEEE list (do not edit by hand)
- zones.h: the time zones on the settings page
- tools/preview.cpp: draws every screen on a computer into .ppm pictures, to check a change before flashing
- Saved data / settings: JogDeckSettings fields gssid, gpass, gsec, names, watch, every, target, tmin, tz,
  sound, light, bright, dim. Known devices and the outage log in Preferences "netscope".

Rules: keep the LonelyBinaryJogDeck library and the board settings (ESP32S3 Dev Module, Flash 16MB,
OPI PSRAM, partition 16M Flash (3MB APP/9.9MB FATFS)); NetScope only checks the user's own network and
only listens to the air: no deauthentication, fake networks, beacon or Bluetooth spam, capturing other
people's traffic or cracking; change as little as you can; give me every changed file in full; if art
changes, tell me how to rebuild Assets.h; then tell me how to flash it.

My change: <describe it here>
```

### Ideas to try

- **"Also check port 1883 (MQTT)"** — adds it to `LAN_PORT_LIST` in Lan.cpp (and raises `LAN_PORTS` in Lan.h).
- **"Ping my NAS too and show it in HEALTH"** — a third ping in `pingTask()` in Lan.cpp, a line in `viewHealth()`.
- **"Make the new-device alert blink the light green"** — changes `lights()` in NetScope.ino.
- **"Count a drop after 5 seconds, not 10"** — changes the outage rule in `pingTask()` in Lan.cpp.

## How to use it

| Wheel | Menu | Inside a tool |
|---|---|---|
| UP / DOWN | the tool before / after | move in the list, or change |
| press | open the tool | choose, start, again |
| hold | the settings menu | back (from a detail to its list, from a tool to the menu) |

**WIFI SCAN.** The first row sorts (press: by signal, name, channel). The card on the left shows the network chosen in the list: signal, channel, lock. Press for its details: the router's address and a live signal curve. The list looks again every 20 seconds.

**SIGNAL HUNT.** Pick a network, press, walk. The meter shows the signal now and its peak, the beeps go from 1 to 10 a second. Press to reset the peak.

**WHO'S ON.** The radar has a dot for each device, brighter for new ones. Press on a device for its address, MAC, maker and when it was first seen; press again on a new one to remember it. Name your devices on the phone page (`MAC | name`, one a line).

**NEW DEVICE ALERT.** Shows how many devices are known. UP or DOWN pauses or resumes watching, press shows a test alert. When an alert comes: press `KNOWN` to remember the device, hold for `LATER` (it stays new in WHO'S ON and does not alert again until NetScope restarts).

**HEALTH.** Opens a ping every second (the background check pings every 5 seconds). `SLOW` means slow answers or a loss over 10 %. GW, DNS and IP: the router answers, names resolve, the public address is known. Press to show your public address for a few seconds.

**OUTAGE LOG.** UP and DOWN pick a drop; its start and length are at the top right. The grey part of the timeline is the time NetScope was watching today. The log needs the time, so it starts once NetScope has been online.

**PORT CHECK.** Pick a device; one port is tried at a time. UP and DOWN scroll the port column. Press to check again, hold to pick another device. Only devices on your own network can be checked.

**BLE SCAN.** Press on one to FIND IT. **TRACKER CHECK** keeps listening while it is open: leave it on the screen and carry JogDeck with you. **FIND IT**: press to reset the peak; a device that changes its address (most phones and earbuds do) is followed by its name.

**The settings menu** (hold the wheel in the tool menu):

| Item | Does |
|---|---|
| PHONE SETUP | the code to scan and the address of the settings page; press or hold goes back |
| SOUND | ON or OFF: beeps and alert tones |
| APPS | update NetScope, or install another JogDeck project, over Wi-Fi |

## Settings page

PHONE SETUP shows the code and the address (also `http://jogdeck.local`). Holding the wheel in while JogDeck starts opens `JogDeck-XXXX` again, to change the Wi-Fi.

| Field | What it does | Default |
|---|---|---|
| Guest network name, password, security | for GUEST QR | — |
| Names for your devices | `MAC | name`, one a line | — |
| Watch for new devices | the background check and its alert | on |
| Look for new devices every | 1 to 60 minutes | 5 |
| Internet ping target | an address or name HEALTH and OUTAGE LOG ping | 1.1.1.1 |
| TRACKER CHECK length | 10, 20 or 30 minutes | 20 |
| Time zone | when a new day starts in the outage log | the first in the list |
| Sound | beeps and alert tones (also in the menu) | on |
| Light on the back at alerts | amber blink | on |
| Brightness (%) | 5 to 100 | 80 |
| Screen off after | minutes untouched, 0 = never; alerts switch it on | 0 |

## Build it yourself

Arduino IDE 2 with the esp32 board package 3.3.x (tested with 3.3.12). Libraries:

- **LonelyBinaryJogDeck**: [GitHub](https://github.com/Lonely-Binary/LonelyBinaryJogDeck), Sketch → Include Library → Add .ZIP Library
- **Lonely Binary Display** and **Lonely Binary GFX**: Library Manager, or GitHub

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| USB CDC On Boot | Disabled (UART port) |
| USB Mode | Hardware CDC and JTAG |

```
arduino-cli compile --upload -p <port> -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=default,USBMode=hwcdc examples/03_Projects/NetScope
```

**Assets.** `Assets.h` is made by `tools/make_assets.py` from the JetBrains Mono font files and the icon PNGs (`pip install pillow`): `python3 tools/make_assets.py <fonts folder> <icons folder> > Assets.h`. `Oui.h` is made by `tools/make_oui.py` from the IEEE MA-L list (`oui.txt`): `python3 tools/make_oui.py oui.txt > Oui.h`.

**On a computer.** `c++ -std=c++17 -O2 -I. tools/preview.cpp Ui.cpp -o /tmp/ns_preview && /tmp/ns_preview out/` draws every screen into `out/` as .ppm pictures, with made-up networks and devices.

**Serial debug** (115200): `u` `d` `c` `h` up, down, press, hold; `i` status; `w` the last Wi-Fi scan (channel, signal, lock, no names); `b` Bluetooth counts; `l` the devices (last number, maker); then with Enter: `t 1`…`t 12` open a tool, `port <n>` checks the device `.n`, `x <s>` switches Wi-Fi off for s seconds (to test the outage log), `tt <s>` a short tracker check (`tt 40 fake` adds a made-up tracker), `alert` a test alert, `forget` forgets the known devices, `shot` sends the screen (`SHOT 284 76`, raw RGB565, `END`).

Makers from the IEEE OUI list. Font: JetBrains Mono (SIL Open Font License 1.1).
