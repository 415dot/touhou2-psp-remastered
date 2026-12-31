# PSP program

| Part | Where |
| --- | --- |
| Game rules translated from the original, free of PSP code | `src/game/` |
| Drawing, input, sound and timing for the PSP | `src/` |
| The port's own textures and lettering | `assets/`, made by `../tools/art/make_assets.py` |
| Logo, icon and background | `art/`, made by `../tools/art/make_art.py` |
| Moving icon | `art/ICON1.PMF`, made by `../tools/art/make_icon_video.py` after the music |
| Music for the console's menu | `art/SND0.AT3`, made by `../tools/art/make_music.py` |
| Tests that run on the PC | `tests/` |

The game's own graphics and music come from `TH02.DAT`, which the [converter](../tools/converter/README.md) makes from
your own copy of the game. The files in `art/` belong to Team Shanghai Alice and are not in this repository. Without
that folder the program builds with a plain title.

## Build

You need Linux (or Ubuntu in WSL) with [PSPDEV](https://github.com/pspdev/pspdev) in `~/pspdev`. Version `v20261203` was
used for the release.

```bash
bash port/build.sh
```

The result is `port/dist/TH02PSP/EBOOT.PBP`. The script runs the PC tests first. In one of them, a simple bot plays all
stages in a row on every difficulty. The tests that play the game need `TH02.DAT` in the same folder.

## Run in PPSSPP

Unpack [PPSSPP](https://www.ppsspp.org) into `tools/ppsspp`, then:

```powershell
pwsh -File port/run_ppsspp.ps1
```

It saves two screenshots to `port/build/` and closes the emulator. Two test builds press the buttons by themselves:
`port/build/scripted/EBOOT.PBP` plays all stages at four times the speed, and `port/build/menus/EBOOT.PBP` goes through
the menus. Choose one with `-Eboot`. Do not start two emulators in the same moment.

## Measure on a PSP

Turn "Speed numbers" on in Settings. A good result is about 59.9 fps, with the second number below 16 ms during boss
fights and bombs. Speed numbers from an emulator say nothing about the console.
