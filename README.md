<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/lockup-dark.svg">
    <img src="docs/images/lockup-light.svg" alt="Lonely Binary" height="40">
  </picture>
</p>

<h1 align="center">JogDeck</h1>

<p align="center"><b>One long screen. One jog wheel. Twelve little machines.</b><br>
A 2.25″ screen, a wheel and a speaker for the ESP32-S3: turn it into a clock, a slot machine, a radio, a game, in one click.</p>

<p align="center"><a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><img src="docs/images/loops/hero.gif" alt="JogDeck in its case, the screen playing FlipClock, LuckyReels and Fishing" width="760"></a></p>

<p align="center">
  <a href="https://lonely-binary.github.io/ESP32-S3-JogDeck/"><b>⚡ Install from your browser</b></a> &nbsp;·&nbsp;
  <a href="#projects">Projects</a> &nbsp;·&nbsp;
  <a href="examples/01_Basics/README.md">Getting started</a> &nbsp;·&nbsp;
  <a href="docs/hardware.md">Hardware</a> &nbsp;·&nbsp;
  <a href="https://github.com/Lonely-Binary/LonelyBinaryJogDeck">Library</a>
</p>

## Projects

Every one is a finished program with its full source. Install it from Chrome or Edge in about a minute, no Arduino IDE needed.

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
- **[3D-printed case](case/README.md)**: two snap-together shells and a desk stand, no supports
- **ESP32-S3 Blueprints** is a Lonely Binary series of finished desk things with the full blueprint behind them: [01 Word Clock](https://github.com/Lonely-Binary/WordClock) · [02 TinkerPad](https://github.com/Lonely-Binary/TinkerPad) · **03 JogDeck**

[MIT](LICENSE) © 2026 Lonely Binary
