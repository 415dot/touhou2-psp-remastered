# Touhou 2: what we have and what is left

Measured on 2026-12-31 from the supplied ZIP and from [ReC98](https://github.com/nmlgc/ReC98) commit `b6ba5b0a`.

## The supplied copy

The ZIP holds a hard-disk image with MS-DOS 3.30 and the game, carrying xJeePx's English translation v1.0. It opens and extracts cleanly.

| File | Bytes | Role |
| --- | ---: | --- |
| `OP.EXE` | 66,940 | Title screen, menus, Music Room |
| `MAIN.EXE` | 133,222 | Gameplay |
| `MAINE.EXE` | 59,442 | Endings, staff roll, high scores |
| `東方封魔.録` | 718,234 | Archive of 135 asset files, 984,924 bytes unpacked |
| `DISK1/HUMAROKU.EXE` | 655,786 | Self-extracting installer |

- The installer contains a separate game set whose file sizes differ (`MAIN.EXE` 134,758, `OP.EXE` 63,736, `MAINE.EXE` 59,106).
  **Inference:** this is the untranslated Japanese release. Not confirmed by hash yet.
- All unpacked assets are under 1 MB, so 32 MB of PSP memory is not a concern for asset data.

ZIP SHA-256: `eb604b20aa28e29c13bdf6ac72448342782a161cd8cad704be3bbce5ad597a7b`

| Asset types | What they are |
| --- | --- |
| `.PI`, `.RGB` | Full-screen pictures and palettes |
| `.BFT`, `.BBT`, `.BMT`, `.BTT`, `.MPN` | Sprites and stage tiles |
| `.MAP`, `.DT1`, `.TXT` | Stage maps, stage data, dialogue and text |
| `.M`, `.MMD`, `.EFC` | FM music, MIDI music, sound effects |
| `.REC` | Demo replays, three of them |

## Source code: partly there

ReC98 is reconstructing the source code of the PC-98 Touhou games. Its [progress page](https://rec98.nmlgc.net/), dated 2026-01-19, shows for Touhou 2:

| Program | Understood | Finalized |
| --- | ---: | ---: |
| `OP.EXE` (menus) | 100% | 96.34% |
| `MAINE.EXE` (endings) | 97.35% | 93.61% |
| `MAIN.EXE` (gameplay) | **28.34%** | **27.47%** |

**This is the main risk.** The gameplay program is still mostly assembly. In `th02_main.asm` I counted 258 functions and
about 18,200 instructions not yet turned into C++. That is a script count of the file, so treat it as approximate.

| Still in assembly | Instructions, approx. |
| --- | ---: |
| Unnamed functions (stages, enemies, other) | 5,200 |
| Mima | 2,700 |
| Marisa | 2,200 |
| Evil Eye Sigma | 1,650 |
| Five Magic Stones | 1,450 |
| Meira | 1,250 |
| Midbosses, five groups | 1,650 |
| Player shots and bombs | 1,300 |
| Rika | 400 |
| Everything else | 350 |

In its favour, this is a complete, labelled disassembly, so nothing is missing. It has to be translated, not guessed.
Bullets, items, the player, dialogue, stage tiles, the HUD, score entry, menus and endings already have C++ code, at least in part.

## Branches

- `debloated`: ReC98's README says ports should start here. It keeps original bugs and quirks. It has the same 258 functions left in assembly.
- `anniversary`: also fixes bugs. The README says it might be an even better start for ports.
- `xJeePx`: the code changes behind the English patch in this ZIP. Last commit 2014, 274 changed lines in the three Touhou 2 programs.

## Licence gap

I found no licence file in ReC98, and GitHub reports none. The code is publicly readable and its README welcomes ports, but no formal terms are stated.
For personal use this changes little. Before publishing a port, ask the maintainer.

## What must be replaced for PSP

| PC-98 part | PSP approach |
| --- | --- |
| 16-bit Borland C++ with far pointers | Rewrite to fixed-size integers and flat pointers |
| master.lib sprite, tile and shape drawing | Textured quads on the Graphics Engine |
| 16-colour planar graphics, palette fades | Palettized textures with a changing palette |
| Text layer and custom glyphs | A glyph texture |
| PMD music driver | Synthesize on PSP, or pre-render on the PC |
| Three programs that launch each other | One program with three modes |
| Archive reader | Small loader: packed files use a run-length scheme and names are XOR-ed with `FF` |

The gameplay code shows few hardware port accesses of its own. Most drawing goes through named library calls, which suits a replacement layer.
The game's bullet cap is 150. **Inference:** sprite count should be easy for the PSP compared with the later Touhou games already ported.

## Two mismatches the design must settle

**Screen shape.** The PC-98 picture is 640x400 with a 384x368 playfield. The PSP screen is 480x272.

| Option | Scale | Result |
| --- | ---: | --- |
| Whole picture, correct shape | 0.68 | 435x272, small side bars, small text |
| Playfield fills the height, HUD redrawn | 0.74 | 284x272 playfield, 196 pixels left for the HUD |
| Stretch to fill | 0.75 x 0.68 | Full screen, about 10% too wide |
| Unscaled with a scrolling view | 1.00 | Sharp, but 96 playfield rows are always off-screen |

**Frame rate.** The original runs at [56.423 fps](https://rec98.nmlgc.net/blog/2025-09-06) and the PSP screen refreshes at about 60 Hz.
Locking to the PSP makes the game about 6% faster. Keeping the original speed means repeating a frame roughly 3 to 4 times a second.

ReC98's author also reports that [the original slows down](https://rec98.nmlgc.net/blog/2025-09-06) on slower machines, including in the Mima fight.
A PSP port would run at full speed unless it copies that slowdown.
