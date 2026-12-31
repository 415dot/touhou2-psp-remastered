"""Finds the text and the small pictures that are part of the game's program."""

import struct

from . import ConvertError
from .images import Picture

DATA_START = b"NULL CHECK"  # 4 bytes into the program's data
TITLES = 0xB0
MUSIC_TITLES, STAGE_TITLES = 12, 6
SMALL = 8


class Program:
    def __init__(self, data):
        start = data.find(DATA_START) - 4
        if start < 0:
            raise ConvertError("MAIN.EXE is not the expected version.")
        self.data = data[start:]

    def _after(self, marker, size):
        position = self.data.find(marker)
        if position < 0:
            raise ConvertError("MAIN.EXE is not the expected version.")
        position += len(marker)
        return self.data[position:position + size]

    def titles(self):
        """Returns the titles of all songs, then of all stages."""
        pointers = struct.unpack_from(
            f"<{MUSIC_TITLES + STAGE_TITLES}H", self.data, TITLES
        )
        titles = [self.data[p:].split(b"\0", 1)[0] for p in pointers]
        if any(not 0 < len(title) < 40 for title in titles):
            raise ConvertError("MAIN.EXE is not the expected version.")
        return titles[:MUSIC_TITLES], titles[MUSIC_TITLES:]

    def small_pictures(self):
        """Returns one-colour 8x8 pictures: the pellet, 8 sparks, 4 particles and
        the circle of a bomb, 10 numerals, a times sign, a division sign, a blank."""
        def rows_of_words(data):
            return data[0::2]

        # Pellets and sparks are stored as words, once for each position within a
        # byte of video memory. The first copy is the unmoved one.
        pictures = [rows_of_words(self._after(b"huuma.cfg\0", 16))]
        bomb = self._after(b"bomb1.bft\0  \0", 5 * 8 + 8 * 16)
        for i in range(8):
            start = 40 + i * 16
            pictures.append(rows_of_words(bomb[start:start + 16]))
        pictures += [bomb[i * 8:(i + 1) * 8] for i in range(5)]
        numerals = self._after(struct.pack("<4H", 1000, 100, 10, 1), 13 * 8)
        pictures += [numerals[i * 8:(i + 1) * 8] for i in range(13)]
        return [
            Picture(SMALL, SMALL, bytes(
                (row >> shift) & 1 for row in rows for shift in range(7, -1, -1)
            ))
            for rows in pictures
        ]
