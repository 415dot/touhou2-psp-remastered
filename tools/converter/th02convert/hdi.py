"""Reads files out of a PC-98 hard disk image (.hdi) with a FAT12/16 partition."""

import struct
import zipfile
from pathlib import Path

from . import ConvertError

DELETED = 0xE5
ATTR_VOLUME = 0x08
ATTR_DIRECTORY = 0x10
SECTOR_SIZES = (256, 512, 1024, 2048)


def load_image(path):
    """Returns the raw .hdi bytes from an .hdi file or a .zip that holds one."""
    path = Path(path)
    if not path.is_file():
        raise ConvertError(f"File not found: {path}")
    if not zipfile.is_zipfile(path):
        return path.read_bytes()
    with zipfile.ZipFile(path) as archive:
        images = [n for n in archive.namelist() if n.lower().endswith(".hdi")]
        if len(images) != 1:
            raise ConvertError(
                f"Expected one .hdi file inside {path.name}, found {len(images)}."
            )
        return archive.read(images[0])


class FatVolume:
    def __init__(self, image):
        if len(image) < 4096:
            raise ConvertError("This is not a hard disk image: it is too small.")
        header_size = struct.unpack_from("<I", image, 8)[0]
        self.disk = image[header_size:]
        self._find_partition()

    def _find_partition(self):
        for start in range(0, min(len(self.disk), 2_000_000), 512):
            boot = self.disk[start:start + 24]
            if len(boot) < 24 or boot[0] not in (0xEB, 0xE9):
                continue
            (sector, per_cluster, reserved, fats, root_entries, sectors, _media,
             fat_sectors) = struct.unpack_from("<HBHBHHBH", boot, 11)
            if sector not in SECTOR_SIZES or fats not in (1, 2):
                continue
            if not (per_cluster and sectors and fat_sectors and root_entries):
                continue
            fat_start = start + reserved * sector
            root_start = fat_start + fats * fat_sectors * sector
            self.root = self.disk[root_start:root_start + root_entries * 32]
            self.fat = self.disk[fat_start:fat_start + fat_sectors * sector]
            self.data_start = root_start + root_entries * 32
            self.cluster_size = sector * per_cluster
            self.data_clusters = (
                (start + sectors * sector - self.data_start) // self.cluster_size
            )
            self.fat16 = self.data_clusters >= 4085
            return
        raise ConvertError("No PC-98 DOS partition was found in this disk image.")

    def _next_cluster(self, cluster):
        if self.fat16:
            value = struct.unpack_from("<H", self.fat, cluster * 2)[0]
            return value if value < 0xFFF0 else None
        value = struct.unpack_from("<H", self.fat, cluster * 3 // 2)[0]
        value = value >> 4 if cluster & 1 else value & 0xFFF
        return value if value < 0xFF0 else None

    def _read_chain(self, cluster):
        out = bytearray()
        seen = set()
        while cluster is not None and cluster >= 2:
            if cluster in seen or cluster >= self.data_clusters + 2:
                raise ConvertError("The disk image is damaged (bad cluster chain).")
            seen.add(cluster)
            start = self.data_start + (cluster - 2) * self.cluster_size
            out += self.disk[start:start + self.cluster_size]
            cluster = self._next_cluster(cluster)
        return bytes(out)

    def _walk(self, table, prefix, depth):
        for i in range(0, len(table) - 31, 32):
            entry = table[i:i + 32]
            if entry[0] == 0:
                return
            if entry[0] in (DELETED, ord(".")) or entry[11] & ATTR_VOLUME:
                continue
            name = entry[:8].decode("cp932", "replace").rstrip()
            extension = entry[8:11].decode("cp932", "replace").rstrip()
            if extension:
                name += "." + extension
            cluster, size = struct.unpack_from("<HI", entry, 26)
            if entry[11] & ATTR_DIRECTORY:
                if depth < 8:
                    yield from self._walk(
                        self._read_chain(cluster), f"{prefix}{name}/", depth + 1
                    )
            else:
                yield prefix + name, cluster, size

    def files(self):
        """Returns {path: contents} for every file on the disk."""
        return {
            path: self._read_chain(cluster)[:size]
            for path, cluster, size in self._walk(self.root, "", 0)
        }
