"""Prints what the game's own files hold for one stage.

python stage_info.py GAME.zip NUMBER   (from 1, 6 is Extra)
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "converter"))
sys.stdout.reconfigure(encoding="utf-8")

from th02convert import archive, hdi, images, script, stages  # noqa: E402

files = archive.find_and_unpack(hdi.FatVolume(hdi.load_image(Path(sys.argv[1]))).files())
name = f"stage{int(sys.argv[2]) - 1}"

first = 128
for extension in ("bft", "bmt", "bbt"):
    cells = images.read_bfnt(files[f"{name}.{extension}"])
    size = f"{cells[0].width}x{cells[0].height}"
    print(f"{extension}: sprites {first} to {first + len(cells) - 1}, {size}")
    first += len(cells)

layout = stages.read_dt1(files[f"{name}.dt1"])
print(f"\nMap: {len(layout.order)} sections. Waves: {len(layout.waves)}, "
      f"the last at progress {layout.waves[-1][0]}.")
print("\nEnemies: number, template fields, script")
for number, (fields, commands) in enumerate(layout.templates):
    print(f"{number:2} {fields.hex(' ')} | {commands.hex(' ')}")

print("\nDialogue, as arranged by the converter")
lines = [
    line for pair in script.arrange_all(stages.read_dialogue(files[f"{name}.txt"]))
    for line in ([pair] if isinstance(pair, str) else pair)
]
for box in range(0, len(lines) - 1, 2):
    print(f"{box // 2:2} {lines[box]!r} {lines[box + 1]!r}")
