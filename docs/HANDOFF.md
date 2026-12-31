# Handoff: finish the port

Written on 2026-12-31 at Build 12, for the agent that ports the rest of the game. Another agent (Claude) reviews
afterwards. Stages 1 and 2 are done and are your **reference**: when a question comes up, look at how they solved it.

**The job is finished** when a player can go from Stage 1 to the credits and through the Extra Stage, with all three shot
types, and every line of the checklist at the end is ticked.

## Order of work

One commit and one tag for each row. Finish a row, including its "done" list, before opening the next one.

| Build | Content |
| --- | --- |
| 13 | Stage 3: three midbosses at once, Five Magic Stones |
| 14 | Stage 4: midboss, Mima's appearance, Marisa |
| 15 | Stage 5: no midboss, Mima with all her forms |
| 16 | Endings and staff credits |
| 17 | Shot types B and C with their bombs, and choosing one before the game |
| 18 | Extra Stage: midboss, Evil Eye Sigma, its own clear bonus, its unlocking on the title screen |

## The original's code

It is in `tools/ReC98/`, commit `b6ba5b0a529edbb31efdf8c0e939263804f8ee47` of https://github.com/nmlgc/ReC98 (branch `master`), kept
out of Git. If the folder is missing, ask the user before downloading it again.

Nearly everything left is in `tools/ReC98/th02_main.asm`. Some shared parts are already C++ in `th02/main/`, and the
endings are C++ in `th02/end/`. Lines in `th02_main.asm`:

| What | Lines |
| --- | --- |
| **Setup of all six stages:** progress at which the midboss appears, scroll speed, functions of the midboss, boss and sky | 1146 to 1230 |
| Stage 3: midbosses, Stones (`stones_init`, `stones_update`), sky | 6497 to 7183, 7184 to 9350, 6242 to 6500 |
| Stage 4: midboss, Marisa (`marisa_init`, `marisa_update`), moving background | 21559 to 22150, 22485 to 25420, 21484 |
| Stage 5: Mima (`mima_init`, `mima_update`, `mima_end`) | 17874 to 21480 |
| Extra: midboss, Sigma (`sigma_init`, `sigma_update`, `sigma_end`) | 13368 to 13743, 13744 to 15972 |
| Boss appearing or changing form | 22269 (`sub_1A529`), 22396 (`sub_1A6C5`) |
| Shot types B and C, bombs B and C | 2994, 3479, 5312, 5071 |
| Ported already, for learning the style | midboss 1 10293, Rika 10651, midboss 2 11299, Meira 11600 |

In C++: dialogue and its order of faces `th02/main/dialog/dialog.cpp`, with the numbers in `th02_main.asm` from line 26546;
bullets `th02/main/bullet/bullet.cpp`; clear bonus `th02/main/stage/bonus.cpp`; endings `th02/end/end.cpp` and `staff.cpp`;
unlocking Extra `th02/op_01.cpp`; the skill value shown at the end `th02/main/boss/b5_.cpp`.

Labels such as `loc_B63C` and variables such as `word_20616` have no names yet. Find what one does from every place that
reads or writes it, and name it in our code by its meaning.

The original's globals and ours: `_boss_damage` counts up and is `boss.damage`; `_boss_phase_frame` is `boss.frame`;
`patnum_2064E` is `boss.sprite`; `_stage_frame` is `stage_frame`; coordinates are the original's 640x400 screen, and
speeds are in sixteenths of a pixel. The original keeps two copies of each position, one for each video page. We keep one
and the previous value for smooth movement.

## Steps for one stage

`N` counts from 0, so Stage 3 is `N = 2`. Print what the game's files say first:

```powershell
cd F:\PSP_PORT; python tools/dev/stage_info.py (Get-Item *.zip).FullName 3
```

It lists sprite numbers, enemy scripts and all dialogue boxes.

1. **Converter.** Add the two songs to `SONGS` in `sound.py` and raise `STAGES`. Load the stage's extra sprite files in `__main__.py` as entries of their own (table below). Raise
   `VERSION` in `pack.py` and in `port/src/data_file.*` when the layout of the file changes. Convert again into
   `port/dist/TH02PSP`.
   *Done when* `test_convert.py` passes and `TH02.DAT` has the new entries.
2. **Numbers.** Raise `STAGES` in `world.hpp` and add the row to `STAGE_RULES` in `boss.cpp`: progress of the midboss from the setup code, health from where the original compares
   `_boss_damage`, and the damage at which the boss changes its attack.
   *Done when* each number has been read in the assembly, not guessed.
3. **Sky and scrolling.** Add `stageN_sky_update` to `sky.cpp`, and the scroll speed from the setup code (Stage 4 moves
   2 lines each frame, Stage 5 one line each frame, Extra one line every 2 frames; Stages 1 to 3 one line every 4 frames).
4. **Midboss and boss**, each in its own file, `stageN_midboss.cpp` and `stageN_<name>.cpp`, with its state in a struct in
   `world.hpp`, and one line in each switch of `boss.cpp`. Translate **every** function between the line numbers above, in the
   order they appear.
   *Done when* every attack, every branch on difficulty, every sound and every bullet speed of the original has its counterpart.
5. **Bullets.** `bullets.cpp` has all groups, and the special motions `0x80` (chase) and `0x87` (bounce). Add the others
   from `bullet.cpp` when a boss uses them: `0x81` to `0x85` and `0x88`. A boss sets the values they use (`bullet_special`).
6. **Dialogue.** Faces and the number of boxes go to `SCRIPTS` in `dialogue.cpp`. New portraits go to `Face`, to `FACES` in
   `stage_view.cpp` and to `dialogue_speaker()`.
   *Done when* every box shows the right portrait and name.
7. **The boss's own emblem** (next section).
8. **Tests, then watch it** ("Checking").
9. **Papers.** Bump `BUILD` in `main.cpp`. Update `port/README.md`, the status in `docs/README.md`, and `docs/decisions.md` if the user decided something. Commit, then tag `build-NN`.

### What each stage brings along

| | Songs | Extra sprites | Watch out for |
| --- | --- | --- | --- |
| Stage 3 | `stage2.m`, `boss2.m` | `stage2_b.bbt`, 7 of 64x64 | Several midbosses and five stones have health at the same time. One ring around each target that can be hit |
| Stage 4 | `stage3.m`, `boss3.m` | `mima.bft`, then `stage3_b.bft` (10 of 48x96) and `stage3_b.btt` | Mima talks first, then Marisa. The dialogue before the boss comes in two parts (8 and 11 portraits, see `dialog.cpp`). Afterwards it depends on `continued`: boxes 41 and 42 need the number of continues between "You've continued" and "times already!!" |
| Stage 5 | `stage4.m`, `mima.m` | `mima.bft`, `mima1.bft` (9 of 48x128), `mima2.bft` (3 of 48x128), `stage3_b.btt` | No midboss (`0FFFFh`). Mima is three sprites wide. She changes her form. `mima.bft` is one large picture cut into 64 tiles of 32x32 |
| Extra | `stage5.m`, `boss5.m` | `stage5b1.bft` (8 of 64x96), `stage5b2.bft` (6 of 64x96) | Difficulty `RANK_EXTRA`, which `Rank`, the side panel and `TH02.SAV` don't have yet. The background disappears during the boss (`TM_NONE`) |

The files of all six stages are read correctly by the converter, and all their dialogue fits the box. Stage 4 says it has
270 enemy waves but holds 266. That is handled in `stages.py`.

Sprites of a stage are numbered from 128 on: `.bft`, `.bmt`, `.bbt`. Boss files that are loaded later **replace** them, again
from 128 on. `StageView::set_stage` knows only the first kind, so Stage 4 is where you add the second.

**Memory:** everything but the stage songs is loaded at the start. The two songs of the current stage share one block that
`load_songs` fills when a stage begins. Keep it that way, because all of the game has to fit a PSP-1000 (about 24 MB for a program).
Measure the size of each new pair of songs and note it in the commit.

## How it has to look

The full list is in `decisions.md`. These are the ones that new stages touch, and the user corrected most of them once already:

- **Health ring:** `boss_draw_health`, identical for every boss.
- **Emblem:** every boss has a design of its own that fits who they are, drawn behind them. It appears only while they attack, by setting
  `boss.emblem_frames`, and fades away in between. Midbosses have none. Rika has cogwheels, Meira blades around a flower. Ideas: five linked
  crystals for the Stones, stars for Marisa, a crescent moon for Mima, an open eye for Sigma. Draw it in `effects()` in `make_assets.py`, like
  `cogwheel` and `blades`. Two places of 128x128 are free at (0, 384) and (128, 384); make the texture larger for more.
- **Effects stay behind bullets.** A bullet must be readable at any moment. Replace flicker with one soft flash.
- **Menus and results:** centered plain text on the darkened game. No boxes, bars, lines or badges.
- **Unchanged:** the title screen's picture and layout, the logo, the side panel.
- **Buttons** are pictures from `paint::hints`. Circle confirms, Cross goes back.
- **Lettering** is Shippori Mincho. A dialogue line has at most 36 letters and 232 pixels.
- **Text** comes from the player's file. The converter breaks it into even lines. The only words we change are in `_CORRECTIONS` in `script.py`.
- **Everything new pauses:** sound stops with the pause menu, and a button held while resuming does nothing until released.

## Code

- `port/src/game/` holds rules and compiles on the PC, without any PSP header. `port/src/` holds everything for the PSP.
- Rules run 56.423 times each second, drawing 60 times. Call `draw.moving(dx, dy)` before drawing something that moves, and `draw.still()` after.
- Use the same `random` calls in the same order as the original.
- Fix the original's bugs, keep its quirks. A quirk gets a comment that starts with `Quirk:`.
- Hit areas of anything dangerous are about two thirds of the original's. Copy the way Stages 1 and 2 do it.
- Tabs, at most about 90 columns, short comments in plain English that say why. No comments that name assembly labels.
- Translate by hand and understand each function. Code that mirrors registers and jumps will be sent back.

## Checking

Build, with all PC tests. It has to end without a warning:

```powershell
wsl -d Ubuntu -- bash /mnt/f/PSP_PORT/port/build.sh
```

`play_test` has a bot that plays all stages in a row, on four difficulties. Extend it along with `STAGES`. Add a test to
`game_test.cpp` for each new bullet motion and each rule that differs between stages.

Then watch the program play by itself in PPSSPP. Two stages take about 150 seconds:

```powershell
pwsh -File F:\PSP_PORT\port\run_ppsspp.ps1 -SecondsPerShot 2 -Shots 74 -Eboot F:\PSP_PORT\port\build\scripted\EBOOT.PBP -Name look_
```

```powershell
python F:\PSP_PORT\tools\dev\contact_sheet.py look_ F:\PSP_PORT\port\build\look.png 6 1 74
```

Look at the pictures, and at dialogue, the emblem and each attack in full size (2 columns). `build\menus\EBOOT.PBP` does the same for
menus. Give two emulators a few seconds between their starts.

A stage is done when:

- [ ] Every function in its line range is translated, and each difference on purpose has a comment
- [ ] `build.sh` passes, with the bot finishing the stage on all four difficulties
- [ ] Each attack, each dialogue box and the clear screen were seen in PPSSPP
- [ ] The frame rate shown is 59.9 and the milliseconds stay below 16
- [ ] Going on from the stage before, starting again, continuing after a game over, and pausing work
- [ ] The commit message lists what you could not check

## Known gaps

Tell the user about these when they matter, and leave them open:

- Build 11 was tested on the user's PSP and ran well. Build 12 has only run in PPSSPP. Nothing has run on a PSP-1000.
- No stage was compared with the original side by side. ReC98's code is the only source so far.
- The balance between the instruments was estimated.
- Practice mode and replays come after the whole game.
- "To be continued" after the last ported stage has to go once the endings exist.

## What the review looks at

Claude will compare each boss with the assembly function by function, rebuild, run all tests, watch every stage in PPSSPP, check
the look against `decisions.md`, and check that Git holds no game data. For that, end your work with `docs/REVIEW_NOTES.md`: for each
stage, what was hard, where you guessed, and what you did not test.
