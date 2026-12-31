# Making and porting games natively to PSP

Researched 2026-12-31. Facts link to their source. Lines marked **Inference** are my own reasoning.

## What "native" means here

The game's own logic is compiled for the PSP's MIPS CPU and draws with the PSP's graphics chip. No PC-98 is emulated.
The result is an `EBOOT.PBP` that runs from `ms0:/PSP/GAME/<name>/` on a PSP with custom firmware, or in the PPSSPP emulator.

## Toolchain

- [PSPDEV](https://github.com/pspdev/pspdev) is the open-source SDK and compiler. The repository was updated on 2026-12-30.
- On Windows it [runs inside Ubuntu on WSL](https://pspdev.github.io/installation/windows.html): install the listed apt packages,
  unpack the release archive into the home folder, then set `PSPDEV` and `PATH`.
- Projects [build with `psp-cmake` and `make`](https://pspdev.github.io/basic_programs.html). `create_pbp_file` produces the EBOOT.
- PPSSPP keeps a [list of development resources](https://www.ppsspp.org/docs/development/resources).

On this PC: WSL has Ubuntu 26.04.1 and it starts. PSPDEV was not found in the two usual folders (`~/pspdev`, `/usr/local/pspdev`).
PPSSPP was not found in the two places checked (Program Files, Scoop).

## Existing ports worth copying from

| Project | What it is | Licence | Why it matters |
| --- | --- | --- | --- |
| [th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native) | Touhou 6, native | GPL-3.0 | Has a written decision log and hardware logs |
| [th07-psp-native](https://github.com/kan8223-dotcom/th07-psp-native) | Touhou 7, native | CC0-1.0 | One EBOOT for the 32 MB and 64 MB models |
| [th08-psp-native](https://github.com/kan8223-dotcom/th08-psp-native) | Touhou 8, native | MIT | Audio mixing on the second CPU |
| [th10-psp-native](https://github.com/kan8223-dotcom/th10-psp-native) | Touhou 10, native | MIT | Notes on real-hardware graphics bugs |
| [PSP_TH06](https://github.com/jeong-jimin-github/PSP_TH06) | A second Touhou 6 port, using SDL2 | GPL-3.0 | Has a PowerShell and WSL build script |
| [psp-pmdvis](https://github.com/kan8223-dotcom/psp-pmdvis) | Plays PC-98 PMD music on PSP | GPL-3.0 | Same music format as Touhou 2; author lists PSP-1000 and PSP Go as confirmed |
| [neko-project-2-psp](https://github.com/PSP-Archive/neko-project-2-psp) | PC-98 emulator for PSP | GPL-3.0 | The non-native alternative. Its readme gives no speed figures |

My GitHub searches found no PSP port of any PC-98 Touhou game. That is not proof that none exists.

The Touhou ports share one pattern: start from decompiled source, replace only the platform layer, and make players supply their own game data.

## Lessons from those ports

1. **Draw with the graphics chip, not the CPU.** The Touhou 6 port's software renderer reached about 5 fps at the title screen, so its author
   [switched to the Graphics Engine](https://github.com/kan8223-dotcom/th06-psp-native/blob/HEAD/DECISIONS.md) (D-006).
2. **Cache still images as textures.** Re-uploading an unchanged picture each frame held the same port to 30 fps. Caching it gave 59.88 fps in PPSSPP (D-007).
3. **PPSSPP is not proof.** The Touhou 10 port documents [two graphics bugs seen only on hardware](https://github.com/kan8223-dotcom/th10-psp-native/blob/HEAD/docs/GE_NOTES.md),
   and the Touhou 6 port crashed on hardware after passing in PPSSPP (D-010).
4. **Build diagnostics early.** On-screen boot messages, a log file and a watchdog timer told hangs apart from crashes (D-005).
5. **Drive audio from how full the buffer is, not from the clock.** The clock-based version logged about 22 seconds of silence in 192 seconds of play (D-012).
6. **Find files relative to the EBOOT that was launched** (D-009).

## PSP features that matter

- Screen: 480x272. The existing ports run the CPU at 333 MHz, and Touhou 8 was tested at 423 MHz.
- Memory: the ports treat PSP-1000 as a 32 MB target and later models as 64 MB.
- Second CPU: the Media Engine can run audio work through the MIT-licensed
  [Media Engine Custom Core](https://github.com/mcidclan/psp-media-engine-custom-core). PPSSPP cannot exercise it, so a main-CPU fallback is needed.

## Rules and licensing

- The [Touhou fan-creator guidelines](https://touhou-project.news/guidelines_en/) (last updated 2020-11-10) ask for a clear note that a work is fan-made.
  They forbid using material extracted from official games, and they limit where fan works may be distributed.
- They do not address source ports directly. **Inference:** a public release should contain no game data and should read the player's own copy.
- GPL code, such as psp-pmdvis, makes a distributed program that includes it GPL as well. MIT and CC0 code does not.

## Reddit

Covered separately in [reddit-findings.md](reddit-findings.md).
