<div align="center">

<img src="tools/converter/th02convert/assets/icon.png" alt="Yin-yang orb" width="128">

# Touhou 2 PSP Remastered

An unofficial fan port of **Touhou 2: Story of Eastern Wonderland** (PC-98, 1997) that runs natively on the **PSP**, by **415.**

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP-7a35b8)
![Engine](https://img.shields.io/badge/engine-C%2B%2B17%20%2F%20libgu-00599C)
[![Release](https://img.shields.io/github/v/release/415dot/touhou2-psp-remastered?color=blue)](https://github.com/415dot/touhou2-psp-remastered/releases/latest)
![Game files](https://img.shields.io/badge/game%20files-not%20included-green)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

[![Get it on PSPStore](https://pspstore.baboonlabs.io/badge.svg)](https://pspstore.baboonlabs.io/app/touhou-2-psp-remastered)

</div>

> [!IMPORTANT]
> **You need your own copy of the game.** The setup program reads its PC-98 disk image (`.hdi`) and makes the data file for
> the PSP. It was made for and tested with xJeePx's English version. Other versions may not work.
>
> This project is not made or endorsed by Team Shanghai Alice.

---

## Screenshots

<p align="center">
  <img src="docs/screenshots/title.png" width="48%" alt="Title screen">
  <img src="docs/screenshots/shot_type.png" width="48%" alt="Choosing a shot type">
</p>
<p align="center">
  <img src="docs/screenshots/stage1_rika.png" width="48%" alt="Stage 1, Rika">
  <img src="docs/screenshots/stage2_meira.png" width="48%" alt="Stage 2, Meira">
</p>
<p align="center">
  <img src="docs/screenshots/stage3_stones.png" width="48%" alt="Stage 3, the Five Magic Stones">
  <img src="docs/screenshots/stage4_marisa.png" width="48%" alt="Stage 4, Marisa">
</p>
<p align="center">
  <img src="docs/screenshots/bomb.png" width="48%" alt="A bomb">
  <img src="docs/screenshots/settings.png" width="48%" alt="Settings">
</p>

---

## Features

- **The whole game:** Stages 1 to 5, the Extra Stage, all endings and the staff roll, on every difficulty, with all three shot types
- **60 fps** at the original's speed, and no emulator: the rules were translated to C++ for the PSP
- **Plays like the later Touhou games:** slow movement, a visible dot, smaller hit areas, and a bomb right after a hit saves the life
- **New effects around the original art:** glowing bullets, a health ring around each boss, an emblem for every boss, see-through bombs
- **Widescreen layout** for the PSP's 480x272 screen, with a new side panel and menus
- **The original's music** in stereo, made from the notes of your own copy
- **Saved** high scores and settings

These changes make the game a bit easier than the original. Patterns and scoring stay as they were.

## Quick Setup

You need a PSP with custom firmware, or [PPSSPP](https://www.ppsspp.org), and about 75 MB of space.

1. Download `Touhou2-PSP-Remastered.zip` from the **[latest release](https://github.com/415dot/touhou2-psp-remastered/releases/latest)** and unpack it.
2. Connect the PSP over USB and start **`Touhou2Setup.exe`**.
3. Choose your copy of the game, press **Detect PSP**, then **Convert & Prepare**. This takes a few minutes.
4. Eject the memory stick and start the game from the PSP's Game menu.

<p align="center">
  <img src="docs/screenshots/setup.png" width="75%" alt="The setup program">
</p>

- **Check & Fix** finds missing, damaged or misplaced files on the memory stick.
- **Update PSP** installs the newest version. Scores and settings stay.
- **Check Updates** finds a newer setup program, downloads it and starts it.
- Windows may warn about an unknown publisher, because the program is not signed.
  [GitHub builds it](https://github.com/415dot/touhou2-psp-remastered/actions) from the source here.
- For PPSSPP, choose a normal folder in step 3 and open the `EBOOT.PBP` in it.

### Without Windows, or without the window

Python 3 is enough. Copy `EBOOT.PBP` from the release into the same `TH02PSP` folder afterwards.

```bash
cd tools/converter
python3 -m th02convert "Touhou 2.hdi" /path/to/memory-stick/PSP/GAME/TH02PSP
```

**Please don't share the `TH02.DAT` it makes.** It contains the original game's art and music.

## Controls

| Button | In the game | In menus |
| --- | --- | --- |
| D-pad or stick | Move | Choose |
| Circle | Shoot | Confirm |
| Cross | Bomb | Back |
| L or R | Move slowly | |
| START | Pause | |

## What was tested

| Device | Status |
| --- | --- |
| PSP-2000 | Tested on the real console by 415. |
| PSP-1000 | **Not tested yet.** It is built to fit this model's smaller memory |
| PPSSPP | Passes automatic play tests of every stage |

**Found a problem, or does it run slowly on your PSP?** Please
[open an issue](https://github.com/415dot/touhou2-psp-remastered/issues/new). Say which PSP model and firmware you have, and
the stage where it happens. Reports from a PSP-1000 are very welcome.

The port has not been compared side by side with the original, so small differences are possible.

## Build it yourself

See [port/README.md](port/README.md) for the PSP program, and [tools/converter/README.md](tools/converter/README.md) for the
converter.

---

## License & Credits

- **Original game, characters, art and music:** ZUN (Team Shanghai Alice) and Amusement Makers
- **PSP port:** 415.
- **English text:** xJeePx, read from your own copy
- **Game logic:** translated with the help of [ReC98](https://github.com/nmlgc/ReC98)
- **Logo and cover art files:** uploaded to [SteamGridDB](https://www.steamgriddb.com/game/34915) by Julia
- **Lettering:** [Shippori Mincho](https://github.com/fontdasu/ShipporiMincho) and [Inter](https://github.com/rsms/inter) in the game, [DotGothic16](https://github.com/fontworks-fonts/DotGothic16) in the setup program, all SIL Open Font License 1.1

The port's code was written with the help of AI.

The project's own code is under the [MIT License](LICENSE). The license does not cover anything that comes from ReC98, nor Team Shanghai
Alice's logo, art and music, which appear in the released `EBOOT.PBP` and the screenshots.
