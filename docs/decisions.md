# Design decisions

Agreed in the 2026-12-31 session. The larger ones have a record in [adr/](adr/).

| Topic | Decision |
| --- | --- |
| Gameplay source | Translate the remaining assembly by hand ([ADR 1](adr/0001-translate-remaining-assembly.md)) |
| Behaviour | Fix bugs, keep quirks |
| Speed | 56.4 fps ([ADR 2](adr/0002-run-at-original-speed.md)) |
| Gameplay screen | Playfield at 284x272 with a redrawn HUD beside it |
| Menu and ending pictures | Whole picture at 435x272 with side bars |
| Controls | D-pad or stick moves, Cross shoots, Circle bombs, Start pauses |
| Main target | PSP-2000, 3000 or Go. The user has one for testing |
| PSP-1000 | Stay within 32 MB and check in PPSSPP. Release notes say it is untested on hardware |
| Audience | Public release; players bring their own game ([ADR 3](adr/0003-ship-no-game-data.md)) |
| Setup | Required Python tool: reads the `.hdi`, converts music and pictures, writes the PSP folder |
| Music | Converted to audio by that tool |
| Language | English only |
| English text | Ship xJeePx's text if they agree. Until then, or if they never reply, the tool reads it from the player's patched copy |
| ReC98 | Credit it; do not ask for permission first |
| Licence | MIT for our own code. The notes say it does not cover ReC98's code |
| AI notice | State AI help openly in the README and release posts, with a list of what was tested on a real PSP |
| Checking | Compare with the original in an emulator, frame by frame |
| First milestone | Title screen, one character, Stage 1 and Rika on the PSP |

## Consequences to keep in mind

- **ReC98 has no stated licence.** Publishing code based on it without asking carries a risk that the maintainer objects. This was a deliberate choice.
- **GPL code stays out of the PSP program.** That excludes both Touhou 6 ports and psp-pmdvis. The Touhou 7 port (CC0) and the Touhou 8 and 10 ports (MIT) are usable.
- **The converter stays plain Python.** It runs the music driver from the player's own disk image and calculates the sound chip's output itself, in about 15 seconds. No GPL code is involved.

## To check during the work

1. Confirm that ReC98's `anniversary` branch is the right base. It fits "fix bugs, keep quirks" best on paper.
2. See how the 0.74 playfield scale looks on the real screen before the HUD is finalised.
3. Compare the volume of melody, square waves and drums with a recording of the original. The music does use the YM2608's
   built-in drums, which are Yamaha's copyright, so the converter makes its own drum sounds.
