"""Finds the PSP, and puts the port's folder in the right place on it."""

import hashlib
import json
import os
import shutil
import string
import struct
import sys
import urllib.request
from pathlib import Path

from . import ConvertError, pack

VERSION = "1.0"
REPOSITORY = "Aischii/touhou2-psp-remastered"
FOLDER = "TH02PSP"
DATA_FILE = "TH02.DAT"
PROGRAM_FILE = "EBOOT.PBP"
PROGRAM_MAGIC = b"\0PBP"
CHUNK = 1 << 20


def is_folder(path):
    try:
        return path.is_dir()
    except OSError:  # For example an empty card reader.
        return False


def memory_stick_places():
    if sys.platform == "win32":
        return [Path(f"{letter}:/") for letter in string.ascii_uppercase[3:]]
    parents = [Path("/Volumes"), Path("/media"), Path("/run/media")]
    places = []
    for parent in parents:
        if is_folder(parent):
            for place in parent.iterdir():
                places.append(place)
                if parent.name == "media" and is_folder(place) and os.access(place, os.R_OK):
                    places += place.iterdir()
    return places


def find_psp(places=None):
    """Returns the first memory stick with a PSP/GAME folder, or None."""
    for place in memory_stick_places() if places is None else places:
        if is_folder(place / "PSP" / "GAME"):
            return place
    return None


def target_folder(chosen):
    """Whatever the player picks on the memory stick leads to the right folder."""
    chosen = Path(chosen)
    if chosen.name.upper() == FOLDER:
        return chosen
    if is_folder(chosen / "PSP" / "GAME"):
        return chosen / "PSP" / "GAME" / FOLDER
    if chosen.name.upper() == "PSP" and is_folder(chosen / "GAME"):
        return chosen / "GAME" / FOLDER
    return chosen / FOLDER


def write_file(target, data, progress=lambda done: None):
    """The old file stays until the new one is complete."""
    target.parent.mkdir(parents=True, exist_ok=True)
    free = shutil.disk_usage(target.parent).free
    if free < len(data):
        raise ConvertError(
            f"Not enough space: {len(data) >> 20} MB are needed, {free >> 20} MB are free."
        )
    unfinished = target.with_name(target.name + ".new")
    try:
        with unfinished.open("wb") as file:
            for at in range(0, len(data), CHUNK):
                file.write(data[at:at + CHUNK])
                progress(min(1.0, (at + CHUNK) / len(data)))
            file.flush()
            os.fsync(file.fileno())
        os.replace(unfinished, target)
    finally:
        try:
            unfinished.unlink(missing_ok=True)
        except OSError:  # The memory stick was pulled out.
            pass


def own_program():
    """The EBOOT.PBP that came with this tool, or None."""
    if getattr(sys, "frozen", False):
        place = Path(sys.executable).parent
    else:
        place = Path(__file__).resolve().parents[3] / "port" / "dist" / FOLDER
    for path in (place / PROGRAM_FILE, place / FOLDER / PROGRAM_FILE):
        if path.is_file():
            return path
    return None


def is_program(data):
    return data[:4] == PROGRAM_MAGIC


def data_problem(path):
    """Explains what is wrong with a TH02.DAT, or returns None."""
    if not path.is_file():
        return f"{DATA_FILE} is missing."
    with path.open("rb") as file:
        header = file.read(16)
        if len(header) < 16 or header[:8] != pack.MAGIC:
            return f"{DATA_FILE} is damaged."
        version, count = struct.unpack_from("<II", header, 8)
        if version != pack.VERSION:
            return f"{DATA_FILE} is from another version of this tool."
        table = file.read(24 * count)
    if len(table) < 24 * count:
        return f"{DATA_FILE} is damaged."
    end = max(
        (sum(struct.unpack_from("<II", table, at + 16)) for at in range(0, len(table), 24)),
        default=0,
    )
    if path.stat().st_size < end:
        return f"{DATA_FILE} is incomplete."
    return None


def program_problem(path):
    if not path.is_file():
        return f"{PROGRAM_FILE} is missing."
    with path.open("rb") as file:
        if not is_program(file.read(4)):
            return f"{PROGRAM_FILE} is damaged."
    return None


def check_and_fix(folder, program=None):
    """Repairs what it can. Returns [(is good, text)]."""
    results = []
    for name, find_problem in (
        (PROGRAM_FILE, program_problem), (DATA_FILE, data_problem),
    ):
        problem = find_problem(folder / name)
        if problem is None:
            results.append((True, f"{name} is good."))
            continue
        source = program if name == PROGRAM_FILE else misplaced_data(folder)
        if source and find_problem(source) is None:
            write_file(folder / name, source.read_bytes())
            results.append((True, f"{problem} Fixed with a copy of {source}."))
        elif name == DATA_FILE:
            results.append((False, f"{problem} Press Convert & Prepare to make it."))
        else:
            results.append((False, f"{problem} Press Update PSP to download it."))
    return results


def misplaced_data(folder):
    """Looks where a TH02PSP folder lands when it is copied to the wrong place."""
    if folder.parent.name.upper() != "GAME":
        return None
    psp = folder.parent.parent
    for place in (psp.parent, psp, folder.parent, folder / FOLDER):
        for path in (place / DATA_FILE, place / FOLDER / DATA_FILE):
            if path != folder / DATA_FILE and path.is_file():
                return path
    return None


def fetch(url, progress=lambda done: None):
    request = urllib.request.Request(url, headers={"User-Agent": "Touhou2Setup"})
    with urllib.request.urlopen(request, timeout=20) as response:
        size = int(response.headers.get("Content-Length") or 0)
        data = bytearray()
        while part := response.read(1 << 16):
            data += part
            if size:
                progress(min(1.0, len(data) / size))
    return bytes(data)


def latest_release():
    return json.loads(fetch(f"https://api.github.com/repos/{REPOSITORY}/releases/latest"))


def version_number(text):
    return tuple(int(part) for part in text.lstrip("v").split(".") if part.isdigit())


def download_program(release, progress=lambda done: None):
    for asset in release["assets"]:
        if asset["name"] == PROGRAM_FILE:
            break
    else:
        raise ConvertError(f"The newest release has no {PROGRAM_FILE}.")
    data = fetch(asset["browser_download_url"], progress)
    digest = asset.get("digest") or ""
    if not is_program(data) or (
        digest.startswith("sha256:") and hashlib.sha256(data).hexdigest() != digest[7:]
    ):
        raise ConvertError("The download was damaged. Please try again.")
    return data
