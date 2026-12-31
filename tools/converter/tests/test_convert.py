"""Uses made-up data only, so no game files are needed to run it."""

import hashlib
import io
import math
import struct
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).parents[1]))

from th02convert import (
    ConvertError, adpcm, archive, chip, hdi, images, install, pack, script, sound, stages, x86,
)


def archive_with(name, packed, unpacked_size, kind):
    hidden = bytes(b ^ 0xFF for b in name.encode()).ljust(13, b"\0")
    header = struct.pack("<HB13sIII4x", kind, 0, hidden, len(packed), unpacked_size, 64)
    return header + bytes(32) + bytes(b ^ archive.KEY for b in packed)


class BitWriter:
    def __init__(self):
        self.text = ""

    def bytes(self):
        text = self.text + "0" * 64
        text = text[:len(text) // 8 * 8]
        return bytes(int(text[i:i + 8], 2) for i in range(0, len(text), 8))


def pi_file(width, height, bits):
    writer = BitWriter()
    writer.text = bits
    return (
        b"Pi\x1a\0" + bytes([0, 0, 0, 4]) + b"TEST" + struct.pack(">H", 0)
        + struct.pack(">HH", width, height) + bytes(range(48)) + writer.bytes()
    )


class ArchiveTest(unittest.TestCase):
    def test_rle_repeats(self):
        self.assertEqual(archive.rle_decode(b"ab"), b"ab")
        self.assertEqual(archive.rle_decode(b"aa\x03b"), b"aaaaab")
        self.assertEqual(archive.rle_decode(b"aa\x00a\x01"), b"aaaa")

    def test_unpack_both_kinds(self):
        self.assertEqual(
            archive.unpack(archive_with("A.PI", b"zz\x02", 4, archive.TYPE_RLE)),
            {"a.pi": b"zzzz"},
        )
        self.assertEqual(
            archive.unpack(archive_with("B.M", b"zz\x02", 3, archive.TYPE_RAW)),
            {"b.m": b"zz\x02"},
        )

    def test_wrong_size_is_reported(self):
        with self.assertRaises(ConvertError):
            archive.unpack(archive_with("A.PI", b"zz\x02", 5, archive.TYPE_RLE))


class DiskTest(unittest.TestCase):
    def test_reads_a_file_over_two_clusters(self):
        boot = bytearray(512)
        boot[0] = 0xEB
        struct.pack_into("<HBHBHHBH", boot, 11, 512, 1, 1, 1, 16, 64, 0xF8, 1)
        fat = bytearray(512)
        # FAT12 entries 2 -> 4 -> end: the file skips cluster 3.
        fat[3:6] = bytes([0x04, 0x00, 0x00])
        fat[6:8] = bytes([0xFF, 0x0F])
        root = bytearray(512)
        root[0:11] = b"HELLO   TXT"
        struct.pack_into("<HI", root, 26, 2, 600)
        disk = bytes(boot + fat + root) + b"A" * 512 + b"x" * 512 + b"B" * 512
        image = struct.pack("<8I", 0, 0, 32, 0, 0, 0, 0, 0) + disk + bytes(512 * 64)
        self.assertEqual(
            hdi.FatVolume(image).files(), {"HELLO.TXT": b"A" * 512 + b"B" * 88}
        )

    def test_rejects_other_files(self):
        with self.assertRaises(ConvertError):
            hdi.FatVolume(bytes(100_000))
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ConvertError):
                hdi.load_image(Path(folder) / "missing.hdi")


class ImageTest(unittest.TestCase):
    def test_pi_copy_and_colour_run(self):
        # First pair: colour 0, colour 0 (both the most recent: bits 1,0).
        # Then "same as previous pair" (00) with length 1, then a repeated
        # position code (00), meaning new colours: index 1 of row 0 is 15,
        # then index 0 of row 15 is 15, then stop.
        picture = images.read_pi(pi_file(2, 2, "1010" "00" "0" "00" "11" "10" "0"))
        self.assertEqual(picture.pixels, bytes([0, 0, 15, 15]))
        self.assertEqual(picture.palette[1], (0, 0, 0))

    def test_pi_cut_short(self):
        data = pi_file(640, 400, "1010")
        with self.assertRaises(ConvertError):
            images.read_pi(data)

    def test_bfnt_pixels_and_palette_order(self):
        header = struct.pack("<5sBBB4H8sIHH", b"BFNT\x1a", 0x83, 0, 0, 8, 1, 0, 1,
                             b"TEST", 0, 0, 0)
        palette = bytes([0x10, 0x20, 0x30]) + bytes(45)
        sprites = images.read_bfnt(
            header + palette + bytes.fromhex("12345678" "9abcdef0")
        )
        self.assertEqual(sprites[0].pixels, bytes(range(1, 9)))
        self.assertEqual(sprites[1].pixels, bytes([9, 10, 11, 12, 13, 14, 15, 0]))
        self.assertEqual(sprites[0].palette[0], (2 * 17, 3 * 17, 1 * 17))

    def test_mpn_planes(self):
        planes = bytearray(128)
        planes[0] = 0x80          # plane 0, first pixel
        planes[96] = 0xC0         # plane 3, first two pixels
        tile = images.read_mpn(b"MPTN\0\0" + bytes(48) + bytes(planes))[0]
        self.assertEqual(tile.pixels[:3], bytes([9, 8, 0]))


class PackTest(unittest.TestCase):
    def test_swizzle_order(self):
        data = bytes(range(256))  # 32 bytes wide, 8 rows
        out = pack.swizzle(data, 32)
        self.assertEqual(out[:32], bytes(range(16)) + bytes(range(32, 48)))
        self.assertEqual(out[128:144], bytes(range(16, 32)))

    def test_layout(self):
        data = pack.build({"one": b"abc", "two": b"d" * 65})
        name, offset, size = struct.unpack_from("<16sII", data, 16 + 24)
        self.assertEqual((name.rstrip(b"\0"), offset % 64, size), (b"two", 0, 65))
        self.assertEqual(data[offset:offset + size], b"d" * 65)

    def test_picture_pieces(self):
        pixels = bytes(x * 16 // 640 for _ in range(400) for x in range(640))
        entry = pack.picture_entry(images.Picture(640, 400, pixels), [(1, 2, 3)] * 16)
        self.assertEqual(len(entry), 128 + 2 * 352 // 2 * 400)
        self.assertEqual(entry[64:68], bytes([1, 2, 3, 255]))
        self.assertEqual(entry[-1], 0xFF)

    def test_sheet(self):
        cells = [images.Picture(32, 8, bytes([i]) * 256) for i in (3, 5)]
        entry = pack.sheet_entry(cells)
        self.assertEqual(struct.unpack_from("<4H", entry), (32, 8, 2, 8))
        self.assertEqual(len(entry), 64 + 128 * 8)
        # Each 32-pixel cell is exactly one 16-byte wide texture block.
        self.assertEqual(entry[64:192], b"\x33" * 128)
        self.assertEqual(entry[192:320], b"\x55" * 128)

    def test_map(self):
        sections = [bytes([i]) * 192 for i in range(16)]
        entry = pack.map_entry([(1, 2, 3)] * 16, sections, bytes([4, 7]))
        self.assertEqual(len(entry), 64 + 3072 + 4 + 320)
        self.assertEqual(entry[64 + 192], 1)
        self.assertEqual(entry[64 + 3072:64 + 3072 + 7], bytes([2, 0, 0, 0, 4, 7, 0]))

    def test_text(self):
        self.assertEqual(pack.plain_text("Ａ～ｂ　".encode("cp932")), "A-b")
        entry = pack.text_entry("Title", ["One", "Two"], ["x" * 60])
        self.assertEqual(len(entry), 40 * 131)
        self.assertEqual(entry[40:44], b"One\0")
        self.assertEqual(entry[120:160], b"x" * 39 + b"\0")


class TestScript(unittest.TestCase):
    def test_lines_are_broken_evenly(self):
        self.assertEqual(
            script.arrange(b"A sinister individual approaches,       ", b"mistress.   "),
            ("A sinister individual", "approaches, mistress."),
        )
        self.assertEqual(
            script.arrange(b"All of it fits on", b"one line"),
            ("All of it fits on one line", ""),
        )

    def test_sentences_stay_on_their_lines(self):
        lines = script.arrange(b"I am Meira. ", b"I'm here for the Hakurei. ")
        self.assertEqual(lines, ("I am Meira.", "I'm here for the Hakurei."))

    def test_introduction(self):
        name = "\uff2d\uff45\uff49\uff52\uff41".encode("cp932")
        lines = script.arrange(b"Hello. ", b"   Samurai of Darkness   " + name + b"  ")
        self.assertEqual(lines, ("Hello.", "@Samurai of Darkness"))


def stage_file(waves=1, column=1):
    body = struct.pack("<HH", 0, 2) + bytes([3, 5])
    body += struct.pack("<H", 2)
    body += b"a" * 28 + bytes([1, 2, 0xFF])
    body += b"b" * 28 + bytes([0xFE, 0, 0xFF])
    body += struct.pack("<H", waves)
    body += struct.pack("<H", 7) + bytes([column]) + bytes([0xFF]) * 47
    return struct.pack("<H", len(body) - 2) + body


class StageTest(unittest.TestCase):
    def test_layout(self):
        layout = stages.read_dt1(stage_file())
        self.assertEqual(layout.order, bytes([3, 5]))
        self.assertEqual(layout.templates[0], (b"a" * 28, bytes([1, 2])))
        self.assertEqual(layout.templates[1], (b"b" * 28, bytes([1, 2])))
        self.assertEqual(layout.waves[0][0], 7)
        entry = pack.enemies_entry(layout)
        self.assertEqual(len(entry), 8 + 48 * 92 + 320 * 52)

    def test_waves_that_are_not_there(self):
        # As in Stage 4.
        self.assertEqual(len(stages.read_dt1(stage_file(waves=5)).waves), 1)

    def test_damaged_layouts(self):
        for data in (stage_file(waves=9), stage_file(column=2), b"", b"abc"):
            with self.assertRaises(ConvertError):
                stages.read_dt1(data)

    def test_dialogue(self):
        line = b"Hello".ljust(38) + b"\r\n"
        self.assertEqual(
            stages.read_dialogue(line * 2 + b"\x1a"), [b"Hello".ljust(38)] * 2
        )

    def test_ending_pack_and_ellipsis(self):
        self.assertEqual(pack.plain_text("・・・Hey!".encode("cp932")), "...Hey!")
        self.assertEqual(len(pack.palette_entry([(0, 0, 0)] * 16)), 64)
        entry = pack.end_text_entry(
            ["a"] * pack.END_BAD_LINES,
            ["b"] * pack.END_GOOD_LINES,
            ["c"] * pack.END_VERDICT_LINES,
        )
        self.assertEqual(
            len(entry),
            (pack.END_BAD_LINES + pack.END_GOOD_LINES + pack.END_VERDICT_LINES)
            * pack.END_LINE_SIZE,
        )

    def test_bomb_picture_entry(self):
        small = pack.bomb_picture_entry(images.Picture(224, 216, bytes(224 * 216)))
        self.assertEqual(len(small), 64 + (256 // 2) * 216)
        wide = pack.bomb_picture_entry(images.Picture(384, 232, bytes(384 * 232)))
        self.assertEqual(len(wide), 64 + (512 // 2) * 232)


class InstallTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.stick = Path(temporary.name)
        (self.stick / "PSP" / "GAME").mkdir(parents=True)
        self.folder = self.stick / "PSP" / "GAME" / "TH02PSP"

    def test_finds_the_memory_stick(self):
        other = self.stick / "PSP"
        self.assertEqual(install.find_psp([other, self.stick]), self.stick)
        self.assertIsNone(install.find_psp([other]))

    def test_every_choice_on_the_stick_leads_to_one_folder(self):
        for chosen in (
            self.stick, self.stick / "PSP", self.stick / "PSP" / "GAME", self.folder,
        ):
            self.assertEqual(install.target_folder(chosen), self.folder)

    def test_check_explains_and_repairs(self):
        program = self.stick / "download.pbp"
        program.write_bytes(b"\0PBP and the rest")
        results = install.check_and_fix(self.folder, program)
        self.assertEqual([good for good, _ in results], [True, False])
        self.assertEqual((self.folder / "EBOOT.PBP").read_bytes(), program.read_bytes())

        # Copied to the top of the stick instead of PSP/GAME.
        wrong = self.stick / "TH02PSP" / "TH02.DAT"
        install.write_file(wrong, pack.build({"title": b"abc" * 50}))
        results = install.check_and_fix(self.folder)
        self.assertEqual([good for good, _ in results], [True, True])

    def test_finds_bad_data_files(self):
        path = self.stick / "TH02.DAT"
        good = pack.build({"title": b"abc" * 50})
        old = good[:8] + bytes([pack.VERSION - 1]) + good[9:]
        for data, word in (
            (b"", "damaged"), (b"x" * 99, "damaged"), (good[:20], "damaged"),
            (good[:-70], "incomplete"), (old, "another version"),
        ):
            path.write_bytes(data)
            self.assertIn(word, install.data_problem(path))
        path.write_bytes(good)
        self.assertIsNone(install.data_problem(path))

    def test_a_stopped_copy_keeps_the_old_file(self):
        path = self.stick / "TH02.DAT"
        path.write_bytes(b"old")

        def stop(_done):
            raise ConvertError("stop")

        with self.assertRaises(ConvertError):
            install.write_file(path, b"new", stop)
        self.assertEqual(path.read_bytes(), b"old")
        self.assertEqual([p.name for p in self.stick.iterdir() if p.is_file()], ["TH02.DAT"])

    def test_compares_versions(self):
        number = install.version_number
        self.assertLess(number("v1.0"), number("v1.0.1"))
        self.assertLess(number("v1.9"), number("v1.10"))

    def test_only_accepts_complete_downloads(self):
        good = hashlib.sha256(b"data").hexdigest()
        for digest, accepted in ((f"sha256:{good}", True), ("sha256:0", False), (None, False)):
            asset = {"name": "a.zip", "browser_download_url": "", "digest": digest}
            with mock.patch.object(install, "fetch", return_value=b"data"):
                if accepted:
                    self.assertEqual(install.download({"assets": [asset]}, "a.zip"), b"data")
                else:
                    with self.assertRaises(ConvertError):
                        install.download({"assets": [asset]}, "a.zip")

    def package(self, **files):
        data = io.BytesIO()
        with zipfile.ZipFile(data, "w") as package:
            for name, content in files.items():
                package.writestr("Folder/" + name.replace("_", "."), content)
        return data.getvalue()

    def test_replaces_itself(self):
        running = self.stick / "My setup.exe"
        running.write_bytes(b"MZ old")
        programs = install.read_package(
            self.package(Touhou2Setup_exe=b"MZ new", EBOOT_PBP=b"\0PBP new")
        )
        install.replace_itself(running, *programs)
        self.assertEqual(running.read_bytes(), b"MZ new")
        self.assertEqual((self.stick / "EBOOT.PBP").read_bytes(), b"\0PBP new")
        install.remove_old(running)
        self.assertEqual(
            sorted(p.name for p in self.stick.iterdir() if p.is_file()),
            ["EBOOT.PBP", "My setup.exe"],
        )

    def test_a_failed_update_keeps_the_old_program(self):
        running = self.stick / "setup.exe"
        running.write_bytes(b"MZ old")
        replace = install.os.replace

        def fail(source, target):
            if source.name.endswith(".update"):
                raise PermissionError
            replace(source, target)

        with mock.patch.object(install.os, "replace", fail), self.assertRaises(ConvertError):
            install.replace_itself(running, b"MZ new", b"\0PBP")
        self.assertEqual(running.read_bytes(), b"MZ old")

    def test_refuses_damaged_packages(self):
        for data in (
            b"no zip", self.package(EBOOT_PBP=b"\0PBP"),
            self.package(Touhou2Setup_exe=b"<html>", EBOOT_PBP=b"\0PBP"),
        ):
            with self.assertRaises(ConvertError):
                install.read_package(data)


class CpuTest(unittest.TestCase):
    def run_code(self, code):
        def on_interrupt(number):
            self.cpu.stopped = True
            return True

        self.cpu = x86.Cpu(on_interrupt, lambda port: 0, lambda port, value: None)
        self.cpu.memory[0x1000:0x1000 + len(code)] = code
        self.cpu.registers[x86.SP] = 0x800
        self.assertIsNone(self.cpu.run(0x1000, 1000))
        return self.cpu.registers

    def test_loop_and_arithmetic(self):
        # mov cx,5; xor ax,ax; add ax,cx; loop -4; sub ax,16; sbb bx,bx; int 20h
        r = self.run_code(bytes.fromhex("b90500" "31c0" "01c8" "e2fc" "2d1000" "19db" "cd20"))
        self.assertEqual((r[x86.AX], r[x86.BX], r[x86.CX]), (0xFFFF, 0xFFFF, 0))

    def test_code_that_changes_itself(self):
        # mov al,1; inc byte [1001h]; cmp al,3; jne back to the start; int 20h
        r = self.run_code(bytes.fromhex("b001" "fe060110" "3c03" "75f6" "cd20"))
        self.assertEqual(r[x86.AX] & 255, 3)

    def test_multiply_and_divide(self):
        # mov ax,1234h; mov bx,100h; mul bx; mov cx,300h; div cx; int 20h
        r = self.run_code(bytes.fromhex("b83412" "bb0001" "f7e3" "b90003" "f7f1" "cd20"))
        self.assertEqual((r[x86.AX], r[x86.DX]), divmod(0x123400, 0x300))


class SoundTest(unittest.TestCase):
    def test_adpcm_follows_a_wave(self):
        wave = [round(9000 * math.sin(i / 20)) for i in range(3000)]
        data = adpcm.encode(wave)
        self.assertEqual(len(data), 3 * adpcm.BLOCK_BYTES)
        decoded = adpcm.decode(data)
        errors = [abs(a - b) for a, b in zip(wave[200:], decoded[200:])]
        self.assertLess(max(errors), 400)
        # The last block gives the same alone.
        self.assertEqual(adpcm.decode(data[-adpcm.BLOCK_BYTES:]), decoded[2048:])

    @staticmethod
    def pitch(samples):
        crossings = sum(a < 0 <= b for a, b in zip(samples, samples[1:]))
        return crossings * chip.RATE / len(samples)

    def test_fm_pitch_and_release(self):
        writes = [(0, 0xB0, 7), (0, 0xA4, 0x24), (0, 0xA0, 0x0E)]
        for wave in range(0, 16, 4):
            quiet = 0 if wave == 0 else 127
            writes += [(0, 0x30 + wave, 1), (0, 0x40 + wave, quiet),
                       (0, 0x50 + wave, 31), (0, 0x80 + wave, 15)]
        writes += [(0, 0x28, 0x10), (0.5, 0x28, 0)]
        samples = chip.render_fm(writes, 0, chip.RATE)
        self.assertAlmostEqual(self.pitch(samples[:chip.RATE // 2]), 439.3, delta=3)
        self.assertAlmostEqual(max(samples[:20000]), 4095, delta=20)
        self.assertEqual(max(samples[-4410:]), 0)
        self.assertIsNone(chip.render_fm(writes, 1, 100))

    def test_square_pitch(self):
        writes = [(0, 7, 0x3E), (0, 0, 28), (0, 1, 1), (0, 8, 15)]
        samples = [s - 2700 for s in chip.render_square(writes, 0, chip.RATE)]
        self.assertAlmostEqual(self.pitch(samples), 439.4, delta=2)
        self.assertIsNone(chip.render_square(writes, 1, 100))

    def test_stereo_keeps_the_sound(self):
        wave = [round(3000 * math.sin(i / 9)) for i in range(30000)]
        drums = [round(2000 * math.sin(i / 40)) for i in range(30000)]
        left, right = sound.mix_stereo([(-0.3, wave), (None, drums)], 0)
        mono = sound.mix([wave, drums], 0)
        self.assertEqual(len(left), 30000)
        # Before the first echo, both sides together are the original.
        for i in range(1000, sound.ECHO_LEFT):
            self.assertAlmostEqual((left[i] + right[i]) / 2, mono[i], delta=2)
        peak = max(map(abs, left[:8000])), max(map(abs, right[:8000]))
        self.assertGreater(peak[0], peak[1] * 1.2)

    def test_echo_fades_and_segments_fit_together(self):
        size = sound.WARM_UP + 20000
        wave = [round(8000 * math.sin(i / 9 + i * i / 9e8)) for i in range(size)]
        whole = sound.mix_stereo([(0.3, wave)], 0)
        part = sound.mix_stereo([(0.3, wave[10000:])], sound.WARM_UP)
        for side in range(2):
            rest = whole[side][10000 + sound.WARM_UP:]
            self.assertEqual(len(rest), len(part[side]))
            self.assertLess(max(abs(a - b) for a, b in zip(rest, part[side])), 12)

    def test_bass_goes_to_the_middle(self):
        low = [round(5000 * math.sin(i / 90)) for i in range(20000)]
        high = [round(5000 * math.sin(i / 9)) for i in range(20000)]
        parts = [high, low, high] + [None] * 7
        self.assertEqual(sound.places(parts)[1], -0.05)


if __name__ == "__main__":
    unittest.main()
