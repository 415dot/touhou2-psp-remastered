# PSP program

Stages 1 to 5 and the unlockable Extra Stage of the original from beginning to end: enemies, items, bombs, midbosses, Rika, Meira, the Five Magic Stones, Mima's appearance, Marisa, Mima's forms, Evil Eye Sigma, dialogue, stage and Extra clear bonuses, Good and Bad endings, staff roll, final verdict, music
and sound, on all four difficulties plus Extra, with all three shot types (A, B and C), their bombs, and a shot type selection screen. It plays and looks like the later Touhou games: 60 fps, slow movement, small hit
areas, glowing effects, new menus, saved high scores (including Extra).

The game's own graphics and music come from `TH02.DAT`, which the [converter](../tools/converter/README.md) makes from your
own copy of the game. The logo, icon, background and XMB music in `art/` belong to Team Shanghai Alice and are not in the Git history.
Without that folder the program builds with a plain title.

| Part | Where |
| --- | --- |
| Game rules translated from the original, free of PSP code | `src/game/` |
| Drawing, input, sound and timing for the PSP | `src/` |
| The port's own textures and lettering | `assets/`, made by `../tools/art/make_assets.py` |
| Logo, icon and background | `art/`, made by `../tools/art/make_art.py` |
| Music for the console's menu | `art/SND0.AT3`, made by `../tools/art/make_music.py` |
| Tests that run on the PC | `tests/` |

## Build

In PowerShell:

```powershell
wsl -d Ubuntu -- bash /mnt/f/PSP_PORT/port/build.sh
```

The result is `dist/TH02PSP/EBOOT.PBP`. The script runs the PC tests first. In one of them, a simple bot plays all
stages in a row on every difficulty.

## Run on the PSP

1. Copy the `dist/TH02PSP` folder to `PSP/GAME/` on the Memory Stick.
2. Start "Touhou 2: Story of Eastern Wonderland" from the Game menu. Custom firmware is required.
3. In Settings, turn "Speed numbers" on. Then choose Start and a difficulty.
4. Move with the D-pad or the stick. Circle shoots, Cross bombs, L or R slows down, Start pauses. In
   menus Circle confirms and Cross goes back.
5. During the boss fights and during a bomb, note the small numbers at the bottom right.
6. "Quit" on the title screen or HOME leaves the program.

A good result: about 59.9 fps, and the second number stays below 16 ms. High scores and settings are saved as `TH02.SAV`
in the same folder.

## Run in PPSSPP

```powershell
pwsh -File F:\PSP_PORT\port\run_ppsspp.ps1
```

It saves two screenshots to `build/` and closes the emulator. Two test builds press the buttons by
themselves: `-Eboot F:\PSP_PORT\port\build\scripted\EBOOT.PBP` plays all stages at four times the speed, and
`build\menus\EBOOT.PBP` goes through the menus, the pause and game over screens. Do not start two emulators in the same moment. This shows whether a build starts and draws correctly.
Speed and memory numbers only count when they come from the real PSP.

## Toolchain on this PC

- PSPDEV release `v20261203` is in `/root/pspdev` inside the Ubuntu WSL distribution. Its checksum was verified.
- Three optional Ubuntu packages (`libusb-0.1-4`, `libgpgme45`, `libarchive-tools`) are not installed, because an earlier
  Ubuntu package install was interrupted. Building works without them. `dpkg --configure -a` in Ubuntu should clear it.
- PPSSPP v2.0.2 is in `tools/ppsspp`, from the official GitHub release with its checksum verified. It keeps its data in that folder.
- atracdenc 0.2.3 is in `tools/atracdenc`, also from its official GitHub release with its checksum verified. It only makes the
  XMB music and is not part of the PSP program.

## Credits

- Game, art and music: Team Shanghai Alice (ZUN) and Amusement Makers. English text: xJeePx.
- The game rules were translated with the help of [ReC98](https://github.com/nmlgc/ReC98).
- Logo and cover art files: uploaded to [SteamGridDB](https://www.steamgriddb.com/game/34915) by Julia.
- Lettering: Shippori Mincho, and Inter on the button pictures, both under the SIL Open Font License 1.1 (https://openfontlicense.org).
- The port's code was written with the help of AI.
