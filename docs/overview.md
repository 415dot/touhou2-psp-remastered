# How the code fits together

Read this before changing code for the first time. It follows the game from the player's disk to the screen.

```text
the player's .hdi ──► tools/converter ──► TH02.DAT ──► port/src/data_file ──► drawing, sound, rules
   (PC-98 game)        (Python, on a PC)   (pictures,      (on the PSP)
                                            music, text)
ReC98's assembly ──► translated by hand ──► port/src/game ──► part of EBOOT.PBP
```

The program holds no game data, and the data file holds no program code.

## The two halves of the program

| | `port/src/game/` | `port/src/` |
| --- | --- | --- |
| Holds | The rules: what moves, shoots, hits and scores | Everything that needs the PSP: drawing, sound, buttons, files |
| Knows about the other | Nothing. It includes no PSP header | Reads the state of the rules, and the list of things to draw |
| Runs | 56.423 times per second, as on the PC-98 | 60 times per second |
| Checked by | Tests on the PC, and a bot that plays all stages | Test builds that press buttons by themselves in PPSSPP |

## One picture, step by step

`main.cpp` holds the loop and decides which scene is on: title, stage, ending, or a message about a bad data file.

1. Read the buttons. `ButtonGate` holds back a button that has just closed a menu.
2. Menus and the ending react right here, once per picture.
3. `FramePacer` says how many frames of the game are due: one, or none on about every 17th refresh. Each one calls
   `World::step()`.
4. `World::step()` in `stage.cpp` runs the parts in the original's order. They fill a `DrawList` with positions, and note
   which sounds started.
5. `StageView` draws the background and the `DrawList` at 384x368 into video memory, each thing between its last two
   positions, and then scales the finished playfield to 284x272. `hud` adds the side panel and messages.
6. `audio` runs in a thread of its own and asks `Mixer` for sound.

## Where to change what

| To change | Look at |
| --- | --- |
| A boss or midboss | `game/stageN_<name>.cpp`. Its state is a struct in `world.hpp`, and the switches in `boss.cpp` call it |
| When a boss appears, its health, scroll speed | `STAGE_RULES` in `game/boss.cpp` |
| Bullets and their special motions | `game/bullets.cpp` |
| Shots, homing, the player, bombs | `game/shots.cpp`, `game/player.cpp`, `game/bomb.cpp` |
| Ordinary enemies | `game/enemies.cpp`. Their scripts come from the player's file, through `tools/converter/th02convert/stages.py` |
| Dialogue: order of faces, names | `SCRIPTS` in `game/dialogue.cpp`. The words come from the player's file, and `script.py` breaks the lines |
| Moving backgrounds behind bosses | `game/sky.cpp` |
| Glow, explosions, shake | `game/effects.cpp`, and the shapes in `tools/art/make_assets.py` |
| Menus and settings | `title.cpp`, `save.cpp` |
| Pause, game over, clear screen, side panel | `hud.cpp` |
| Endings, staff credits, verdict | `ending.cpp` |
| What is inside `TH02.DAT` | `tools/converter/th02convert/__main__.py` and `pack.py`, and `data_file.cpp` on the PSP's side |

Stages count from 0 in the code and in entry names, and from 1 in file names of bosses and on the screen. The Extra Stage
is number 5 in the code and `stage6_` in file names.

## Rules that are easy to break

- **Random numbers:** the game and the original call them in the same order. An extra call for a new effect changes every
  pattern after it, so effects use a generator of their own.
- **Positions** are the original's 640x400 screen, and speeds are in sixteenths of a pixel. Scaling happens only in the
  drawing.
- **Quirks:** an odd behaviour of the original that was kept has a comment that starts with `Quirk:`. It is not a bug.
- **The version of `TH02.DAT`** is in `pack.py` and in `data_file.cpp`. Raise both when the layout changes. Players then
  have to convert again, so a release should say so.
- **`TH02.SAV`** has a version, too. Keep reading the older ones.
- **Songs:** only the title song, sound effects and the current stage's two songs are in memory. Loading a stage replaces
  the songs, so nothing may play from them at that moment. `Mixer::song_changed()` tells when that is safe.

## Memory

| Part | Size |
| --- | --- |
| Always loaded: pictures, sprites, text, sounds, title song | 6.25 MB |
| The largest pair of stage songs (Extra Stage) | 10.25 MB |
| Together | 16.5 MB, of about 24 MB that a PSP-1000 gives a program |
