import argparse
import sys
from pathlib import Path

from . import ConvertError, archive, driver, hdi, images, pack, program, sound, stages

DATA_FILE = "TH02.DAT"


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


def convert(source, output, previews=None):
    disk = hdi.FatVolume(hdi.load_image(source)).files()
    files = archive.find_and_unpack(disk)
    main_program = program.Program(find_on_disk(disk, "MAIN.EXE"))
    music_driver = find_on_disk(disk, driver.DRIVER)
    print(f"Read {len(files)} game files.")
    try:
        # The original counts its stages from 0.
        tiles = images.read_mpn(files["stage0.mpn"])
        layout = stages.read_dt1(files["stage0.dt1"])
        music_titles, stage_titles = main_program.titles()
        entries = {
            "title": pack.picture_entry(
                images.read_pi(files["op2.pi"]), images.read_rgb(files["op.rgb"])
            ),
            # Named after the number of their first sprite in the original.
            "sprites0": pack.sheet_entry(images.read_bfnt(files["miko.bft"])),
            "sprites10": pack.sheet_entry(images.read_bfnt(files["miko32.bft"])),
            "sprites48": pack.sheet_entry(images.read_bfnt(files["miko16.bft"])),
            "small": pack.sheet_entry(main_program.small_pictures()),
            "font": pack.sheet_entry(images.read_bfnt(files["mikoft.bft"])),
            "faces": pack.sheet_entry(images.read_mpn(files["miko_k.mpn"])),
            "bomb.picture": pack.wide_picture_entry(images.read_pi(files["bomb1.pi"])),
            "bomb.blocks": pack.bomb_blocks_entry(files["bombs.bft"]),
            "stage0.tiles": pack.sheet_entry(tiles),
            "stage0.spr128": pack.sheet_entry(images.read_bfnt(files["stage0.bft"])),
            "stage0.spr148": pack.sheet_entry(
                images.read_bfnt(files["stage0.bmt"])
                + images.read_bfnt(files["stage0.bbt"])
            ),
            "stage0.map": pack.map_entry(
                tiles[0].palette, images.read_map(files["stage0.map"]), layout.order
            ),
            "stage0.enemies": pack.enemies_entry(layout),
            "stage0.text": pack.text_entry(
                pack.plain_text(stage_titles[0]),
                [pack.plain_text(title) for title in music_titles[:2]],
                [pack.plain_text(line)
                 for line in stages.read_dialogue(files["stage0.txt"])],
            ),
        }
    except KeyError as missing:
        raise ConvertError(f"The game file {missing} is missing.") from None
    print("Converting the music. This can take a minute.")
    songs, effects = sound.convert(music_driver, files)
    entries.update((f"song.{name}", song) for name, song in songs.items())
    entries.update((f"effect{i}", effect) for i, effect in enumerate(effects))
    output.mkdir(parents=True, exist_ok=True)
    target = output / DATA_FILE
    target.write_bytes(pack.build(entries))
    print(f"Wrote {target} ({target.stat().st_size:,} bytes).")
    if previews:
        print(f"Wrote {write_previews(files, previews)} preview pictures to {previews}.")


def main():
    parser = argparse.ArgumentParser(
        prog="python -m th02convert",
        description="Converts your own copy of Touhou 2 for the PSP port.",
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
