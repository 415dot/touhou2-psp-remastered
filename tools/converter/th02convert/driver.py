"""Plays songs with PMD, the music driver that comes with the game, and records
what it sends to the sound chip."""

import struct

from . import ConvertError
from .x86 import AX, BX, CARRY, CS, DS, DX, ES, INTERRUPTS, SP, Cpu, CpuError

DRIVER = "PMDB2.COM"  # the version for a YM2608
OPTIONS = b" /M8 /V0 /E2 /K "  # as in GAME.BAT

# Where things are in memory, as segments.
SYSTEM = 0x50
PROGRAM = 0x1000
MEMORY_END = 0x9000
STACK = 0xA000

TIMER, DOS, PMD = 0x08, 0x21, 0x60
PLAY, GET_SONG_ADDRESS, GET_STATUS = 0x00, 0x06, 0x0A
GET_EFFECT_ADDRESS, PLAY_EFFECT = 0x0B, 0x0C

CLOCK = 7_987_200  # of the YM2608, in Hz
STATUS_A, STATUS_B = 1, 2


class Driver:
    def __init__(self, program):
        self.cpu = Cpu(self._on_interrupt, self._read_port, self._write_port)
        self.time = 0.0  # in seconds
        self.writes = []  # (time, register, value); 100h and up is the second half
        self.registers = [0] * 512
        self._selected = [0, 0]
        self._status = 0
        self._due = [None, None]
        self._messages = []
        self._install(program)

    # The parts of DOS and the BIOS that the driver asks for during its start.
    def _on_interrupt(self, number):
        cpu = self.cpu
        r, s, memory = cpu.registers, cpu.segments, cpu.memory
        if number == DOS:
            function = r[AX] >> 8
            if function == 0x09:
                start = (s[DS] << 4) + r[DX]
                end = memory.index(b"$", start)
                self._messages.append(bytes(memory[start:end]))
            elif function == 0x25:
                struct.pack_into("<2H", memory, (r[AX] & 255) * 4, r[DX], s[DS])
            elif function == 0x35:
                r[BX], s[ES] = struct.unpack_from("<2H", memory, (r[AX] & 255) * 4)
            elif function == 0x30:
                r[AX] = 5
            elif function == 0x52:
                r[BX], s[ES] = 0x100, SYSTEM
            elif function in (0x31, 0x4C):
                cpu.stopped = True
                self._exit = function
            else:
                cpu.flags[CARRY] = 0
            return True
        # Everything without a handler points to the system's segment.
        return cpu.read16(number * 4 + 2) == SYSTEM

    def _read_port(self, port):
        if port in (0x188, 0x18C):
            return self._status
        if port == 0x18A:
            register = self._selected[0]
            # FFh asks for the type of chip. 0Eh tells which interrupt it uses.
            return {0x0E: 0xBF, 0xFF: 0x01}.get(register, self.registers[register])
        return 0x40 if port == 0xA460 else 0

    def _write_port(self, port, value):
        if port == 0x188:
            self._selected[0] = value
        elif port == 0x18C:
            self._selected[1] = value | 0x100
        elif port in (0x18A, 0x18E):
            register = self._selected[port == 0x18E]
            before = self.registers[register]
            self.registers[register] = value
            if register == 0x27:
                self._set_timers(before, value)
            elif not 0x24 <= register <= 0x26:
                self.writes.append((self.time, register, value))

    def _set_timers(self, before, value):
        for timer, (start, enable, reset) in enumerate(((1, 4, 16), (2, 8, 32))):
            if value & reset:
                self._status &= ~(STATUS_A << timer)
            if not value & start:
                self._due[timer] = None
            elif not before & start or self._due[timer] is None:
                self._due[timer] = self.time + self._period(timer)

    def _period(self, timer):
        r = self.registers
        if timer == 0:
            return 144 * (1024 - (r[0x24] << 2 | r[0x25] & 3)) / CLOCK
        return 2304 * (256 - r[0x26]) / CLOCK

    def _finish(self, ip):
        """Runs until the current routine ends, with a running system timer."""
        cpu = self.cpu
        try:
            for _ in range(200_000):
                ip = cpu.run(ip, 64)
                if ip is None:
                    return
                if cpu.flags[INTERRUPTS] and cpu.read16(TIMER * 4 + 2) != SYSTEM:
                    ip = cpu.interrupt(TIMER, ip)
        except CpuError as error:
            raise ConvertError(f"The music driver stopped: {error}") from None
        raise ConvertError("The music driver does not answer.")

    def _call(self, number, registers, segment=SYSTEM):
        cpu = self.cpu
        cpu.registers[:] = registers + [0] * (8 - len(registers))
        cpu.registers[SP] = 0xFFFE
        cpu.segments[:] = [segment, 0xFFFF, STACK, segment]
        cpu.flags[INTERRUPTS] = 1
        self._finish(cpu.interrupt(number, 0))
        return cpu.registers, cpu.segments

    def _install(self, program):
        cpu = self.cpu
        memory = cpu.memory
        for number in range(256):
            struct.pack_into("<2H", memory, number * 4, 0, SYSTEM)
        memory[SYSTEM << 4] = 0xCF  # returns from an interrupt
        # DOS's list of open files, which names a single unused one.
        files = (SYSTEM << 4) + 0x100
        struct.pack_into("<2H", memory, files + 4, 0x200, SYSTEM)
        struct.pack_into("<3H", memory, files + 0x100, 0xFFFF, 0xFFFF, 1)

        base = PROGRAM << 4
        # DOS notes the size of a program's memory in front of it.
        struct.pack_into("<H", memory, base - 16 + 3, MEMORY_END - PROGRAM)
        struct.pack_into("<H", memory, base + 2, MEMORY_END)
        struct.pack_into("<H", memory, base + 0x2C, SYSTEM + 0x100)
        memory[base + 0x80] = len(OPTIONS)
        memory[base + 0x81:base + 0x82 + len(OPTIONS)] = OPTIONS + b"\r"
        memory[base + 0x100:base + 0x100 + len(program)] = program
        cpu.segments[:] = [PROGRAM] * 4
        cpu.registers[SP] = 0xFFFE
        self._exit = None
        self._finish(0x100)
        vectors = [
            n for n in range(256)
            if cpu.read16(n * 4 + 2) != SYSTEM and n not in (TIMER, PMD)
        ]
        if self._exit != 0x31 or cpu.read16(PMD * 4 + 2) == SYSTEM or not vectors:
            raise ConvertError("The music driver could not be started.")
        self.vectors = vectors

    def _load(self, function, data):
        r, s = self._call(PMD, [function << 8])
        start = (s[DS] << 4) + r[DX]
        self.cpu.memory[start:start + len(data)] = data

    def play_song(self, data):
        self._load(GET_SONG_ADDRESS, data)
        self._call(PMD, [PLAY << 8])

    def load_effects(self, data):
        self._load(GET_EFFECT_ADDRESS, data)

    def play_effect(self, number):
        self._call(PMD, [PLAY_EFFECT << 8 | number])

    def loops(self):
        """How often the song has started over."""
        registers, _ = self._call(PMD, [GET_STATUS << 8])
        return registers[AX] & 255

    def run_to_next_timer(self, end=float("inf")):
        """Returns False if no timer runs out before [end]."""
        due = [time for time in self._due if time is not None]
        if not due or min(due) > end:
            return False
        self.time = min(due)
        for timer in range(2):
            if self._due[timer] == self.time:
                self._due[timer] += self._period(timer)
                if self.registers[0x27] & 4 << timer:
                    self._status |= STATUS_A << timer
        if self._status:
            self._call(self.vectors[0], [])
        return True

    def run_until(self, end):
        while self.run_to_next_timer(end):
            pass
        self.time = end
