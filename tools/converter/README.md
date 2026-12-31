# Converter

Turns your own copy of Touhou 2 into `TH02.DAT`, the data file the PSP port reads. It needs Python 3 and nothing else.
Your game file is only read, never changed.

## Use

On Windows, `Touhou2Setup.exe` from the [releases](https://github.com/Aischii/touhou2-psp-remastered/releases/latest) is
this converter with a window. Elsewhere, start the same window with Python:

```bash
python3 tools/converter/setup.pyw
```

Without a window, from this folder:

```bash
python3 -m th02convert "Touhou 2.hdi" /path/to/memory-stick/PSP/GAME/TH02PSP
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
| `.m`, `.efc` | Music and sound effects | All songs, all 19 effects |
| `.txt` | Text | Dialogue of every stage, broken into even lines by `script.py`, and the endings |
| `MAIN.EXE` | Stage and song titles, small pictures | Done |
| `.rec` | Demo recordings | Unpacked, not converted |

Converting takes one or two minutes on a fast PC, most of it for the music. `TH02.DAT` is about 72 MB.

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

```bash
python3 -m unittest discover -s tools/converter/tests
```

They use made-up data, so no game files are needed.

## The Windows program

GitHub builds `Touhou2Setup.exe` from `setup.pyw` with PyInstaller, as written in
[build-setup.yml](../../.github/workflows/build-setup.yml). Its parts are `window.py` (what you see), `look.py` (the DS Lite style of [415dot.com](https://415dot.com)) and
`install.py` (finding the PSP, copying, checking and updating). `tools/art/make_setup_icon.py` draws the icon, and
`make_setup_font.py` cuts the DotGothic16 font down to the letters needed.
