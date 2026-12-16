<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/lockup-dark.svg">
    <img src="docs/images/lockup-light.svg" alt="Lonely Binary" height="40">
  </picture>
</p>

<h1 align="center">JogDeck</h1>

<p align="center"><b>One long screen. One jog wheel. Thirteen little machines.</b><br>
A 2.25″ screen, a wheel and a speaker for the ESP32-S3: turn it into a clock, a slot machine, a radio, a game, in one click.</p>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><img src="docs/images/loops/hero.gif" alt="JogDeck in its case, the screen playing FlipClock, LuckyReels and Fishing" width="760"></a></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#projects">Projects</a> &nbsp;·&nbsp;
  <a href="#build-your-own-idea-with-ai">Build with AI</a> &nbsp;·&nbsp;
  <a href="examples/01_Basics/README.md">Getting started</a> &nbsp;·&nbsp;
  <a href="docs/hardware.md">Hardware</a> &nbsp;·&nbsp;
  <a href="https://github.com/Lonely-Binary/LonelyBinaryJogDeck">Library</a>
</p>

<!-- ai-box:start -->
## Build your own idea with AI

Paste this into ChatGPT, Gemini or any AI chat, and swap the second line for your own idea:

```text
Read https://lonely-binary.github.io/ESP32-S3-JogDeck/llms.txt
then write a JogDeck Arduino program: snake, UP/DOWN turn, press pauses.
```

<table>
<tr>
<td width="50%">🐍 <b>Snake</b>: UP/DOWN turn, best score kept</td>
<td width="50%">🎲 <b>Dice</b>: press to roll, with a rattle</td>
</tr>
<tr>
<td width="50%">🌡️ <b>City temperature</b>: live, in big numbers</td>
<td width="50%">⏳ <b>Countdown timer</b>: beeps and flashes at zero</td>
</tr>
<tr>
<td width="50%">⚡ <b>Reaction game</b>: press when it turns green</td>
<td width="50%">🥁 <b>Metronome</b>: UP/DOWN set the tempo</td>
</tr>
<tr>
<td width="50%">🎹 <b>Tiny piano</b>: pick a note, press to play</td>
<td width="50%">🐣 <b>Pocket pet</b>: feed it, it sleeps when you do</td>
</tr>
</table>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/#ai"><img src="docs/images/ai-prompt-builder.svg" alt="Open the AI prompt builder" width="460"></a></p>

<p align="center">AI can't open links? The builder copies your idea <b>with the whole guide</b>, ready to paste.<br>
<b>New to Arduino?</b> <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/#ai-start-from-zero">Start from zero</a>: an AI walks you through setup, one step at a time.<br>
<sub>Codex, Cursor and Copilot read <a href="AGENTS.md">AGENTS.md</a> by themselves.</sub></p>

<!-- ai-box:end -->

## Projects

Every one is a finished program with its full source. Install it from Chrome or Edge in about a minute, no Arduino IDE needed. Each keeps a `CHANGELOG.md` of what changed in every version, and the [install page](https://lonely-binary.github.io/ESP32-S3-JogDeck/#updates) shows what's new. Once one is on your JogDeck, the rest come over Wi-Fi: hold the wheel UP while switching on to update it or swap it for another.

<table>
<tr>
<td width="50%"><a href="examples/03_Projects/FlipClock"><img src="docs/images/loops/flipclock.gif" alt="FlipClock: the split-flap cards cascade from 10:59 to 11:00" width="100%"></a><br><b><a href="examples/03_Projects/FlipClock">FlipClock</a></b>: a split-flap clock that really flips, with world time zones.</td>
<td width="50%"><a href="examples/03_Projects/LuckyReels"><img src="docs/images/loops/luckyreels.gif" alt="LuckyReels: three reels spin and land on 777 for a big win" width="100%"></a><br><b><a href="examples/03_Projects/LuckyReels">LuckyReels</a></b>: pull the lever, three reels, free stars, no money.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Fishing"><img src="docs/images/loops/fishing.gif" alt="Fishing: cast, wait for the bite, reel the fish in" width="100%"></a><br><b><a href="examples/03_Projects/Fishing">Fishing</a></b>: a one-minute fishing game on a long, thin lake.</td>
<td><a href="examples/03_Projects/Oracle"><img src="docs/images/loops/oracle.gif" alt="Oracle: tarot cards shuffle past, one flips to The Star" width="100%"></a><br><b><a href="examples/03_Projects/Oracle">Oracle</a></b>: a decision wheel, tarot and fortune sticks.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Weather"><img src="docs/images/loops/weather.gif" alt="Weather: rain now, then 24 hours, 7 days and details slide past" width="100%"></a><br><b><a href="examples/03_Projects/Weather">Weather</a></b>: now, 24 hours and 7 days for three cities.</td>
<td><a href="examples/03_Projects/Blocks"><img src="docs/images/loops/blocks.gif" alt="Blocks: pieces fall sideways and a column clears" width="100%"></a><br><b><a href="examples/03_Projects/Blocks">Blocks</a></b>: a falling-block puzzle, turned on its side.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Ticker"><img src="docs/images/loops/ticker.gif" alt="Ticker: prices scroll across, then a chart" width="100%"></a><br><b><a href="examples/03_Projects/Ticker">Ticker</a></b>: stock and crypto prices scrolling across your desk.</td>
<td><a href="examples/03_Projects/Radio"><img src="docs/images/loops/radio.gif" alt="Radio: the dial slides from a jazz station to a disco station" width="100%"></a><br><b><a href="examples/03_Projects/Radio">Radio</a></b>: internet radio with a tuning dial.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Focus"><img src="docs/images/loops/focus.gif" alt="Focus: the tide block shrinks as the minutes run down" width="100%"></a><br><b><a href="examples/03_Projects/Focus">Focus</a></b>: a pomodoro timer that drains like a tide.</td>
<td><a href="examples/03_Projects/LightPainter"><img src="docs/images/loops/lightpainter.gif" alt="LightPainter: pick a heart, count down, paint it into the air" width="100%"></a><br><b><a href="examples/03_Projects/LightPainter">LightPainter</a></b>: paint pictures and words into long-exposure photos.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Control"><img src="docs/images/loops/control.gif" alt="Control: volume up and down, then the mode picker" width="100%"></a><br><b><a href="examples/03_Projects/Control">Control</a></b>: a volume knob, media keys and scroll wheel for your computer.</td>
<td><a href="examples/03_Projects/Timer"><img src="docs/images/loops/timer.gif" alt="Timer: set three minutes, count down, the bell" width="100%"></a><br><b><a href="examples/03_Projects/Timer">Timer</a></b>: a desk timer for tea, work and breaks.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/RateDesk"><img src="docs/images/project-ratedesk.png" alt="RateDesk: AUD to CNY with today's change and the 5-year range" width="100%"></a><br><b><a href="examples/03_Projects/RateDesk">RateDesk</a></b>: your exchange rate, and where it sits in 1 to 10 years.</td>
<td><a href="examples/03_Projects/AgentLight"><img src="docs/images/project-agentlight.png" alt="AgentLight: NEEDS YOU in an orange lightbox, the command it wants to run under it" width="100%"></a><br><b><a href="examples/03_Projects/AgentLight">AgentLight</a></b>: a status light for Claude Code and Codex: it tells you when the agent needs you.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/FitBuddy"><img src="docs/images/project-fitbuddy.png" alt="FitBuddy: today's weight 72.4 kg, the change since yesterday and last week, 12 days in a row" width="100%"></a><br><b><a href="examples/03_Projects/FitBuddy">FitBuddy</a></b>: a fitness buddy: 3-second weigh-ins, interval training, stand-up and water reminders.</td>
<td><a href="examples/03_Projects/LaunchTracker"><img src="docs/images/project-launchtracker.png" alt="LaunchTracker: Starship Flight 12 counting down on flip tiles, GO, 20 December 07:30 from Starbase" width="100%"></a><br><b><a href="examples/03_Projects/LaunchTracker">LaunchTracker</a></b>: the next SpaceX launch counting down, with alerts and a liftoff.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/SkySpotter"><img src="docs/images/project-skyspotter.png" alt="SkySpotter: QFA81, Sydney to Singapore, Qantas A330-300 at 37000 ft, 12 km north-east" width="100%"></a><br><b><a href="examples/03_Projects/SkySpotter">SkySpotter</a></b>: the planes over your home: the nearest one, a radar, today's numbers, alerts.</td>
<td><a href="examples/03_Projects/SpaceNow"><img src="docs/images/project-spacenow.png" alt="SpaceNow: the ISS over the South Pacific on a world map, 5,365 km away, the next visible pass in 2 hours 40 minutes" width="100%"></a><br><b><a href="examples/03_Projects/SpaceNow">SpaceNow</a></b>: where the ISS is now and when to see it pass, people in space, tonight's sky, aurora, asteroids, Voyager.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/NetScope"><img src="docs/images/project-netscope.png" alt="NetScope: WHO'S ON, 14 devices on the Wi-Fi, 2 new, a radar with a dot for each" width="100%"></a><br><b><a href="examples/03_Projects/NetScope">NetScope</a></b>: a pocket network toolbox: Wi-Fi around you, who is on your network, health and drops, Bluetooth and tracker checks.</td>
<td><a href="examples/03_Projects/MacDeck"><img src="docs/images/project-macdeck.png" alt="MacDeck: CPU 37 %, memory 68 %, 312 GB free, 12 MB/s down, battery 84 %, with a minute of history under each" width="100%"></a><br><b><a href="examples/03_Projects/MacDeck">MacDeck</a></b>: your Mac at a glance, CPU, memory, disk, network and battery, and a lever for it: mute, keep awake, lock and more. With the JogDeck Helper Mac app.</td>
</tr>
<tr>
<td><a href="examples/03_Projects/Cosmos"><img src="docs/images/project-cosmos.png" alt="Cosmos: half of the Sun on the left edge, Jupiter coming round its orbit towards the eye, and the time 14:19:48.36 with the date" width="100%"></a><br><b><a href="examples/03_Projects/Cosmos">Cosmos</a></b>: a solar-system clock in 3D, the stars above you, planet cards and a quiz, eclipses and meteor showers. All offline.</td>
<td><a href="examples/03_Projects/Memento"><img src="docs/images/project-memento.png" alt="Memento: this decade of your life in weeks, the current week glowing, week 1,873 of your life" width="100%"></a><br><b><a href="examples/03_Projects/Memento">Memento</a></b>: a life clock: your life in weeks, a few warm words each day, and a nudge to call home.</td>
</tr>
</table>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Pick one and install it from your browser →</b></a></p>

## Make your own

The [LonelyBinaryJogDeck](https://github.com/Lonely-Binary/LonelyBinaryJogDeck) library (Arduino Library Manager and MicroPython) gives you the screen, the wheel, the speaker, the battery and sleep in one line each.
Start with **[Getting started](examples/01_Basics/README.md)**, then the [basic examples and 27 LVGL widgets](docs/examples.md).

## Before you plug it in

> [!CAUTION]
> The ESP32-S3 board's **USB-C ports go at the end away from the wheel**, and **every pin in its own socket**. Plugged in wrong, it can burn.
> [See how, with the animation](docs/hardware.md#plug-in-the-esp32-s3-board-the-right-way).

## More

- **[Hardware](docs/hardware.md)**: pins, battery, speaker and the safe way to plug in the board
- **[Examples](docs/examples.md)**: the basics, one part at a time, and the LVGL widget gallery
- **[3D-printed case](case/README.md)**: one front shell and eight swappable backs: desk stand, wedge, laptop and monitor hooks, each standard or with battery space; no supports
- **ESP32-S3 Blueprints** is a Lonely Binary series of finished desk things with the full blueprint behind them: [01 Word Clock](https://github.com/Lonely-Binary/WordClock) · [02 TinkerPad](https://github.com/Lonely-Binary/TinkerPad) · **03 JogDeck**

[MIT](LICENSE) © 2026 Lonely Binary
