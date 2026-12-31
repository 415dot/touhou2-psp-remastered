# Converter

Turns your own copy of Touhou 2 into `TH02.DAT`, the data file the PSP port reads. It needs Python 3 and nothing else.
Your game file is only read, never changed.

```powershell
cd F:\PSP_PORT\tools\converter; python -m th02convert "path\to\your game.hdi" F:\PSP_PORT\port\dist\TH02PSP
```

The first path can be the `.hdi` file or the `.zip` it came in. Add `--previews FOLDER` to save the game's pictures as PNG files.

**Do not share `TH02.DAT` or the previews.** They contain the original game's art.

## What it reads

| Files | Contents | Status |
| --- | --- | --- |
| `.hdi`, `東方封魔.録` | Disk image and game archive | Done, sizes checked for every file |
| `.pi` | Pictures | Done |
| `.bft`, `.bbt`, `.bmt`, `.btt` | Sprites | Done |
| `.mpn`, `.map`, `.dt1` | Stage tiles, map sections and their order | Done, enemies included |
| `.rgb` | Palettes | Done |
| `.m`, `.efc` | Music and sound effects | Songs of the title and Stages 1 and 2, all 19 effects |
| `.txt` | Dialogue | Stages 1 and 2, broken into even lines by `script.py`. The other stages are read correctly, too |
| `MAIN.EXE` | Stage and song titles, small pictures | Done |
| `.rec` | Demo recordings | Unpacked, not converted |

`TH02.DAT` holds the title picture and everything Stages 1 and 2 need. Converting takes about 20 seconds on a fast PC, most
of it for the music.

## How the music is made

1. `driver.py` starts the music driver on your disk image (`PMDB2.COM`) in a small 16-bit processor emulator (`x86.py`).
   The driver plays each song, and everything it sends to the sound chip is written down.
2. `chip.py` calculates what the YM2608 chip would play. The drums are our own sounds, because Yamaha owns the
   recordings inside the chip.
3. `sound.py` places the parts a little to the left and right and adds a soft echo. The original is mono.
4. `adpcm.py` packs the result into 4 bits per sample at 44,100 Hz.

Notes, tempo and loop points come from the original driver itself. The balance between the melody instruments, square
waves and drums is an estimate, and has not been compared with a recording of a real PC-98.

Run the converter again whenever the PSP program says the file is from another version.

## Tests

```powershell
python F:\PSP_PORT\tools\converter\tests\test_convert.py
```

They use made-up data, so no game files are needed.
