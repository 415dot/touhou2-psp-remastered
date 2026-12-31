# PSP program

Stage 1 of the original from beginning to end: enemies, items, bombs, the midboss, Rika, dialogue, the clear bonus, music
and sound, on all four difficulties. Reimu has shot type A only. High scores are not saved yet. The program contains no Touhou data: everything comes from `TH02.DAT`, which the
[converter](../tools/converter/README.md) makes from your own copy of the game.

| Part | Where |
| --- | --- |
| Game rules translated from the original, free of PSP code | `src/game/` |
| Drawing, input, sound and timing for the PSP | `src/` |
| Tests that run on the PC | `tests/` |

## Build

In PowerShell:

```powershell
wsl -d Ubuntu -- bash /mnt/f/PSP_PORT/port/build.sh
```

The result is `dist/TH02PSP/EBOOT.PBP`. The script runs the PC tests first. In one of them, a simple bot plays all of
Stage 1 on every difficulty.

## Run on the PSP

1. Copy the `dist/TH02PSP` folder to `PSP/GAME/` on the Memory Stick.
2. Start "TH02 PSP Test" from the Game menu. Custom firmware is required.
3. Choose the difficulty with left and right, then press Start or Cross.
4. Move with the D-pad or the stick. Cross shoots, Circle bombs, Start pauses.
5. During the fight with Rika, note the two small grey numbers at the bottom right.
6. Press HOME to quit.

A good result: the first number stays near 56.42 fps, and the second stays far below 16 ms.

## Run in PPSSPP

```powershell
pwsh -File F:\PSP_PORT\port\run_ppsspp.ps1
```

It saves two screenshots to `build/` and closes the emulator. Two test builds press the buttons by
themselves: `-Eboot F:\PSP_PORT\port\build\scripted\EBOOT.PBP` plays the whole stage at four times the speed, and
`build\menus\EBOOT.PBP` goes through the pause and game over screens. Do not start two emulators in the same moment. This shows whether a build starts and draws correctly.
Speed and memory numbers only count when they come from the real PSP.

## Toolchain on this PC

- PSPDEV release `v20261203` is in `/root/pspdev` inside the Ubuntu WSL distribution. Its checksum was verified.
- Three optional Ubuntu packages (`libusb-0.1-4`, `libgpgme45`, `libarchive-tools`) are not installed, because an earlier
  Ubuntu package install was interrupted. Building works without them. `dpkg --configure -a` in Ubuntu should clear it.
- PPSSPP v2.0.2 is in `tools/ppsspp`, from the official GitHub release with its checksum verified. It keeps its data in that folder.
