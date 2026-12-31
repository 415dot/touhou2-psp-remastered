# Design decisions

Agreed on 2026-12-31. The larger ones have a record in [adr/](adr/). The faithful version that came first is in the Git
history under the tag `build-8`.

| Topic | Decision |
| --- | --- |
| Gameplay source | Translate the remaining assembly by hand ([ADR 1](adr/0001-translate-remaining-assembly.md)) |
| Version | One modern version, which replaced the faithful one ([ADR 4](adr/0004-one-modern-version.md)) |
| Behaviour | Fix bugs, keep quirks, apart from the changes under "Modern version" |
| Speed | The game runs at 56.4 fps ([ADR 2](adr/0002-run-at-original-speed.md)), shown at 60 fps with positions in between ([ADR 4](adr/0004-one-modern-version.md)) |
| Gameplay screen | Playfield at 284x272 with a side panel beside it |
| Menu and ending pictures | Whole picture at 435x272 with side bars |
| Controls | D-pad or stick moves, Circle shoots, Cross bombs, L or R slows down, Start pauses. In menus Circle confirms and Cross goes back, as on Japanese consoles |
| Main target | PSP-2000, 3000 or Go. The user has one for testing |
| PSP-1000 | Stay within 32 MB and check in PPSSPP. Release notes say it is untested on hardware |
| Audience | Public release; players bring their own game ([ADR 3](adr/0003-ship-no-game-data.md)) |
| Setup | A setup window for Windows, or the same converter in Python: reads the `.hdi`, converts music and pictures, writes the PSP folder |
| Music | Converted to audio by that tool |
| Language | English only |
| English text | xJeePx's text. The converter reads it from the player's patched copy, and it is not part of a release |
| ReC98 | Credit it; do not ask for permission first |
| Licence | MIT for our own code. The notes say it does not cover ReC98's code |
| AI notice | State AI help openly in the README and release posts, with a list of what was tested on a real PSP |
| Checking | Compare with the original in an emulator, frame by frame |
| First milestone | Title screen, one character, Stage 1 and Rika on the PSP |

## Modern version

| Topic | Decision |
| --- | --- |
| Hit area | About two thirds of the original, so that a bullet has to touch the dot. Lasers and enemies too |
| Slow movement | Half speed while L or R is held. Shots don't change. The dot is always visible |
| Late bomb | A bomb within 8 frames after a hit cancels the death |
| Difficulty | These changes make the game a bit easier, and that is fine. Patterns and scoring stay as they were |
| Pictures | The original's art, with new effects drawn by code |
| Effects | Glowing bullets, magic circles, a boss health ring, smooth explosions, see-through bombs, gentle shake |
| Effect strength | Clear first: effects stay behind bullets and never hide them |
| Style | The original's title colours everywhere: purple, yellow, white for the chosen line. The main menu keeps the original's layout. This replaced a red shrine style (tag `build-9`) |
| Side panel and boxes | Like Touhou 13 to 16: patterned cloth, no boxes, lines or bars behind text, one lettering style. Top to bottom at equal distances: Hi-Score, Score, Lives, Bombs, Power, difficulty, the unchanged logo. The title screen stays as it was |
| Pause and result screens | Centered text on the darkened game |
| Boss health | A thin white ring around the boss that empties clockwise from the top, between dark red lines. Short yellow lines mark where the boss changes its attack. Identical for every boss |
| Boss emblem | Each boss has a design of its own behind it, only while it attacks: cogwheels for Rika, blades around a flower for Meira. Midbosses have none |
| Button help | Pictures of the console's buttons, never their names |
| Music notice | The original's own note symbol in yellow, with the title in white, at the bottom. Every title, short or long, ends at the right edge of the playfield |
| XMB | Cover art and logo on plain white, like the paper it was drawn on. The icon moves: it visits Reimu, Marisa and Mima in 8 seconds while petals fall behind them, and starts on the still icon. The first 46 seconds of the title theme play and repeat; music and moving icon share about 500 KB |
| Pause | All sound stops with the pause menu and goes on from the same place. A button held while resuming does nothing until it is released |
| Dialogue | The converter breaks the player's text into even lines. Introductions such as "Old Turtle of Wisdom" stand beside the name. Only two wordings are corrected, in `script.py` |
| Stage music | Only the current stage's two songs are in memory, so that all stages fit a PSP-1000 |
| Music | The original's notes and instruments, with gentle stereo and echo added by the converter |
| Saved | The five best scores of each difficulty, and settings, in `TH02.SAV` |
| Slow consoles | If 60 fps can't be held, effects are reduced first. The game's speed never changes |
| Logo, icon and XMB music | Team Shanghai Alice's logo and cover from SteamGridDB, and the title theme made from the player's game. Not in the Git history |
| Credit | "PSP port by 415." on the Settings page. The title screen stays as it was |
| Setup window | The DS Lite look of 415dot.com, light and dark, with a link to it and its chime when converting is done. Only the orb and the name belong to Touhou 2, so other ports can reuse the window |
| Later | Practice mode and replays |

## Consequences to keep in mind

- **The logo, icon, background and XMB music are not ours.** They are inside the released
  `EBOOT.PBP`, which 415. decided for version 1.0. The program also builds without them.

- **ReC98 has no stated licence.** Publishing code based on it without asking carries a risk that the maintainer objects. This was a deliberate choice.
- **GPL code stays out of the PSP program.** That excludes both Touhou 6 ports and psp-pmdvis. The Touhou 7 port (CC0) and the Touhou 8 and 10 ports (MIT) are usable.
- **The converter stays plain Python.** It runs the music driver from the player's own disk image and calculates the sound chip's output itself, in one or two minutes. No GPL code is involved.

## To check during the work

1. Confirm that ReC98's `anniversary` branch is the right base. It fits "fix bugs, keep quirks" best on paper.
2. See how the 0.74 playfield scale looks on the real screen before the HUD is finalised.
3. Compare the volume of melody, square waves and drums with a recording of the original. The music does use the YM2608's
   built-in drums, which are Yamaha's copyright, so the converter makes its own drum sounds.
