import argparse
import sys
from pathlib import Path

from . import (
    ConvertError, archive, driver, hdi, images, install, pack, program, script, sound, stages,
)


def write_previews(files, folder):
    folder.mkdir(parents=True, exist_ok=True)

    def save(name, picture, palette=None):
        (folder / f"{name}.png").write_bytes(images.to_png(picture, palette))

    count = 0
    for name, data in files.items():
        extension = name.rsplit(".", 1)[-1]
        if extension == "pi":
            save(name, images.read_pi(data))
        elif extension in ("bft", "bbt", "bmt", "btt"):
            sprites = images.read_bfnt(data)
            # One-colour sprites have no palette: show them white on black.
            mono = None
            if max(max(s.pixels) for s in sprites) <= 1:
                mono = [(0, 0, 0)] + [(255, 255, 255)] * 15
            save(name, images.sheet(sprites, 8), mono)
        elif extension == "mpn":
            save(name, images.sheet(images.read_mpn(data), 16))
        elif extension == "dt1":
            stage = name.rsplit(".", 1)[0]
            save(f"{stage}.background", images.stage_picture(
                images.read_mpn(files[f"{stage}.mpn"]),
                images.read_map(files[f"{stage}.map"]),
                stages.read_dt1(data).order,
            ))
        else:
            continue
        count += 1
    return count


def find_on_disk(disk, wanted):
    for name, data in disk.items():
        if name.upper().rsplit("/", 1)[-1] == wanted:
            return data
    raise ConvertError(f"The game's {wanted} is missing.")


def stage_entries(number, files, title, music_titles):
    """The original counts its stages from 0."""
    name = f"stage{number}"
    tiles = images.read_mpn(files[f"{name}.mpn"])
    layout = stages.read_dt1(files[f"{name}.dt1"])
    # Sprites are numbered from 128 on. Each file has a size of its own.
    enemies = images.read_bfnt(files[f"{name}.bft"])
    midboss = images.read_bfnt(files[f"{name}.bmt"])
    boss = images.read_bfnt(files[f"{name}.bbt"])
    return {
        f"{name}.tiles": pack.sheet_entry(tiles),
        f"{name}.enemy": pack.sheet_entry(enemies),
        f"{name}.midboss": pack.sheet_entry(midboss),
        f"{name}.boss": pack.sheet_entry(boss),
        f"{name}.map": pack.map_entry(
            tiles[0].palette, images.read_map(files[f"{name}.map"]), layout.order
        ),
        f"{name}.enemies": pack.enemies_entry(layout),
        f"{name}.text": pack.text_entry(
            pack.plain_text(title),
            [pack.plain_text(music_title) for music_title in music_titles],
            script.arrange_all(stages.read_dialogue(files[f"{name}.txt"])),
        ),
    }


def print_progress():
    last = None

    def report(_fraction, text):
        nonlocal last
        if text != last:
            print(text)
        last = text

    return report


def convert(source, output, previews=None, report=None):
    """Tells [report] how far it is, from 0 to 1, and what it is doing."""
    report = report or print_progress()
    report(0, "Reading the disk image")
    disk = hdi.FatVolume(hdi.load_image(source)).files()
    files = archive.find_and_unpack(disk)
    main_program = program.Program(find_on_disk(disk, "MAIN.EXE"))
    music_driver = find_on_disk(disk, driver.DRIVER)
    report(0.02, f"Converting the pictures and text of {len(files)} game files")
    try:
        music_titles, stage_titles = main_program.titles()
        entries = {
            "title": pack.picture_entry(
                images.read_pi(files["op.pi"]), images.read_rgb(files["op.rgb"])
            ),
            # Named after the number of their first sprite in the original.
            "sprites0": pack.sheet_entry(images.read_bfnt(files["miko.bft"])),
            "sprites10": pack.sheet_entry(images.read_bfnt(files["miko32.bft"])),
            "sprites48": pack.sheet_entry(images.read_bfnt(files["miko16.bft"])),
            "small": pack.sheet_entry(main_program.small_pictures()),
            "font": pack.sheet_entry(images.read_bfnt(files["mikoft.bft"])),
            "faces": pack.sheet_entry(images.read_mpn(files["miko_k.mpn"])),
            "bomb0": pack.bomb_picture_entry(images.read_pi(files["bomb1.pi"])),
            "bomb1": pack.bomb_picture_entry(images.read_pi(files["bomb2.pi"])),
            "bomb2": pack.bomb_picture_entry(images.read_pi(files["bomb3.pi"])),
            "mima": pack.sheet_entry(images.read_bfnt(files["mima.bft"])),
            "marisa": pack.sheet_entry(images.read_bfnt(files["stage3_b.bft"])),
            "orbs": pack.sheet_entry(images.read_bfnt(files["stage3_b.btt"])),
            "mima1": pack.sheet_entry(images.read_bfnt(files["mima1.bft"])),
            "mima2": pack.sheet_entry(images.read_bfnt(files["mima2.bft"])),
            "sigma1": pack.sheet_entry(images.read_bfnt(files["stage5b1.bft"])),
            "sigma2": pack.sheet_entry(images.read_bfnt(files["stage5b2.bft"])),
            "endft": pack.sheet_entry(images.read_bfnt(files["endft.bft"])),
            "end.text": pack.end_text_entry(
                *[
                    [pack.plain_text(line).strip() for line in files[name].splitlines()]
                    for name in ("end1.txt", "end2.txt", "end3.txt")
                ]
            ),
        }
        for i in range(1, 10):
            pic = images.read_pi(files[f"ed0{i}.pi"])
            entries[f"ed0{i}"] = pack.picture_entry(pic, pic.palette)
        for name in (
            "ed03a", "ed06b", "ed06c", "ed07a", "ed07b", "ed08a", "ed08b", "ed08c",
        ):
            entries[name] = pack.palette_entry(images.read_rgb(files[f"{name}.rgb"]))
        for number in range(sound.STAGES):
            entries.update(stage_entries(
                number, files, stage_titles[number],
                music_titles[number * 2:number * 2 + 2],
            ))
    except KeyError as missing:
        raise ConvertError(f"The game file {missing} is missing.") from None
    text = "Converting the music. This can take a few minutes"
    songs, effects = sound.convert(
        music_driver, files, lambda done: report(0.05 + done * 0.8, text)
    )
    entries["song.title"] = songs.pop("title")
    entries.update((f"effect{i}", effect) for i, effect in enumerate(effects))
    # Last, because the PSP program only loads those of the current stage.
    entries.update(songs)
    data = pack.build(entries)
    target = output / install.DATA_FILE
    text = f"Writing {target} ({len(data):,} bytes)"
    install.write_file(target, data, lambda done: report(0.85 + done * 0.14, text))
    if previews:
        print(f"Wrote {write_previews(files, previews)} preview pictures to {previews}.")


def main():
    if len(sys.argv) == 1:
        from . import window
        window.open_window(convert)
        return 0
    parser = argparse.ArgumentParser(
        prog="python -m th02convert",
        description="Converts your own copy of Touhou 2 for the PSP port. "
        "Without anything behind it, a window opens.",
    )
    parser.add_argument("game", type=Path, help="your .hdi file, or the .zip it came in")
    parser.add_argument("folder", type=Path, help="the TH02PSP folder for the PSP")
    parser.add_argument(
        "--previews", type=Path, metavar="FOLDER",
        help="also save the game's pictures as PNG files",
    )
    options = parser.parse_args()
    try:
        convert(options.game, options.folder, options.previews)
    except (ConvertError, OSError) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1
    return 0


# Processes that help with the music load this file, too.
if __name__ == "__main__":
    sys.exit(main())
