"""Runs small 16-bit DOS programs, to use the game's own music driver.

Code is translated to Python functions, one for each run of instructions without
a jump. Registers, flags and memory are plain lists, so this needs no packages.
"""

AX, CX, DX, BX, SP, BP, SI, DI = range(8)
ES, CS, SS, DS = range(4)
# Entries of the flag list. The zero and sign flags are derived from RESULT.
CARRY, RESULT, OVERFLOW, INTERRUPTS, DIRECTION = range(5)
MEMORY_SIZE = 0x110000

_CONDITIONS = [
    "F[2]", "not F[2]", "F[0]", "not F[0]", "F[1]==0", "F[1]", "F[0] or F[1]==0",
    "not F[0] and F[1]", "F[1]&0x8000", "not F[1]&0x8000", None, None,
    "(F[1]>>15)!=F[2]", "(F[1]>>15)==F[2]", "F[1]==0 or (F[1]>>15)!=F[2]",
    "F[1] and (F[1]>>15)==F[2]",
]
_ADDRESSES = [
    ("R[3]+R[6]", DS), ("R[3]+R[7]", DS), ("R[5]+R[6]", SS), ("R[5]+R[7]", SS),
    ("R[6]", DS), ("R[7]", DS), ("R[5]", SS), ("R[3]", DS),
]


class CpuError(Exception):
    pass


class Cpu:
    """[on_interrupt](number) may handle a software interrupt by returning True.
    [read_port](port) and [write_port](port, value) stand in for the hardware."""

    def __init__(self, on_interrupt, read_port, write_port):
        self.memory = bytearray(MEMORY_SIZE)
        self.registers = [0] * 8
        self.segments = [0] * 4
        self.flags = [0, 1, 0, 1, 0]
        self.ip = 0
        self.stopped = False
        self.on_interrupt = on_interrupt
        self.read_port = read_port
        self.write_port = write_port
        self._blocks = {}
        self._code = bytearray(MEMORY_SIZE)
        self._names = {
            "R": self.registers, "S": self.segments, "F": self.flags,
            "M": self.memory, "w8": self._write8, "w16": self._write16,
            "push": self.push, "pop": self.pop, "shift": self._shift,
            "multiply": self._multiply, "divide": self._divide,
            "string": self._string, "interrupt": self._software_interrupt,
            "pack": self._pack_flags, "unpack": self._unpack_flags,
            "read_port": read_port, "write_port": write_port,
        }

    def read16(self, address):
        return self.memory[address] | self.memory[address + 1] << 8

    def _forget(self):
        self._blocks.clear()
        self._code[:] = bytes(MEMORY_SIZE)

    def _write8(self, address, value):
        if self._code[address]:
            self._forget()
        self.memory[address] = value

    def _write16(self, address, value):
        if self._code[address] or self._code[address + 1]:
            self._forget()
        self.memory[address] = value & 255
        self.memory[address + 1] = value >> 8

    def push(self, value):
        registers = self.registers
        registers[SP] = (registers[SP] - 2) & 0xFFFF
        self._write16((self.segments[SS] << 4) + registers[SP], value)

    def pop(self):
        registers = self.registers
        value = self.read16((self.segments[SS] << 4) + registers[SP])
        registers[SP] = (registers[SP] + 2) & 0xFFFF
        return value

    def _pack_flags(self):
        f = self.flags
        return (
            0xF002 | f[CARRY] | (f[RESULT] == 0) << 6 | (f[RESULT] >> 15) << 7
            | f[INTERRUPTS] << 9 | f[DIRECTION] << 10 | f[OVERFLOW] << 11
        )

    def _unpack_flags(self, value):
        self.flags[:] = [
            value & 1, 0 if value & 64 else (0x8000 if value & 128 else 1),
            value >> 11 & 1, value >> 9 & 1, value >> 10 & 1,
        ]

    def _shift(self, kind, value, count, bits):
        f = self.flags
        count &= 31
        if not count:
            return value
        mask = (1 << bits) - 1
        top = bits - 1
        before = value
        carry = f[CARRY]
        for _ in range(count):
            if kind == 0:
                carry = value >> top
                value = (value << 1 | carry) & mask
            elif kind == 1:
                carry = value & 1
                value = value >> 1 | carry << top
            elif kind == 2:
                value = value << 1 | carry
                carry = value >> bits
                value &= mask
            elif kind == 3:
                value |= carry << bits
                carry = value & 1
                value >>= 1
            elif kind in (4, 6):
                carry = value >> top
                value = value << 1 & mask
            elif kind == 5:
                carry = value & 1
                value >>= 1
            else:
                carry = value & 1
                value = value >> 1 | value & 1 << top
        f[CARRY] = carry
        f[OVERFLOW] = (before ^ value) >> top & 1
        if kind >= 4:
            f[RESULT] = value << (16 - bits)
        return value

    def _multiply(self, value, bits, signed):
        r, f = self.registers, self.flags
        other = r[AX] & ((1 << bits) - 1)
        if signed:
            sign = 1 << (bits - 1)
            value = (value ^ sign) - sign
            other = (other ^ sign) - sign
        product = value * other
        if bits == 8:
            r[AX] = product & 0xFFFF
            fits = (
                -128 <= product < 128 if signed else product < 256
            )
        else:
            r[AX] = product & 0xFFFF
            r[DX] = product >> 16 & 0xFFFF
            fits = (
                -32768 <= product < 32768 if signed else product < 65536
            )
        f[CARRY] = f[OVERFLOW] = int(not fits)

    def _divide(self, value, bits, signed):
        r = self.registers
        dividend = r[AX] if bits == 8 else r[DX] << 16 | r[AX]
        if signed:
            sign = 1 << (bits - 1)
            value = (value ^ sign) - sign
            sign = 1 << (bits * 2 - 1)
            dividend = (dividend ^ sign) - sign
        if not value:
            raise CpuError("Division by zero.")
        quotient = abs(dividend) // abs(value)
        if (dividend < 0) != (value < 0):
            quotient = -quotient
        rest = dividend - quotient * value
        if bits == 8:
            r[AX] = (rest & 255) << 8 | quotient & 255
        else:
            r[AX] = quotient & 0xFFFF
            r[DX] = rest & 0xFFFF

    def _string(self, opcode, repeat, segment):
        r, s, f = self.registers, self.segments, self.flags
        wide = opcode & 1
        size = 1 + wide
        step = -size if f[DIRECTION] else size
        kind = opcode & 0xFE
        while not repeat or r[CX]:
            source = (s[segment] << 4) + r[SI]
            target = (s[ES] << 4) + r[DI]
            read = self.read16 if wide else self.memory.__getitem__
            write = self._write16 if wide else self._write8
            mask = 0xFFFF if wide else 0xFF
            if kind in (0xA4, 0xA6, 0xAC):
                r[SI] = (r[SI] + step) & 0xFFFF
            if kind != 0xAC:
                r[DI] = (r[DI] + step) & 0xFFFF
            if repeat:
                r[CX] -= 1
            if kind == 0xA4:
                write(target, read(source))
            elif kind == 0xAA:
                write(target, r[AX] & mask)
            elif kind == 0xAC:
                r[AX] = read(source) if wide else r[AX] & 0xFF00 | read(source)
            else:
                left = read(source) if kind == 0xA6 else r[AX] & mask
                right = read(target)
                result = (left - right) & mask
                f[CARRY] = int(left < right)
                f[OVERFLOW] = (
                    ((left ^ right) & (left ^ result)) >> (15 if wide else 7) & 1
                )
                f[RESULT] = result if wide else result << 8
                if repeat and (result == 0) != (repeat == 0xF3):
                    break
            if not repeat:
                break

    def _software_interrupt(self, number, return_to):
        if self.on_interrupt(number):
            return return_to
        return self.interrupt(number, return_to)

    def interrupt(self, number, return_to):
        """Enters a hardware interrupt's handler. Returns where to go on."""
        self.push(self._pack_flags())
        self.push(self.segments[CS])
        self.push(return_to)
        self.flags[INTERRUPTS] = 0
        self.segments[CS] = self.read16(number * 4 + 2)
        return self.read16(number * 4)

    def run(self, ip, blocks_max):
        """Returns None once the program stops or returns to segment FFFF, or where
        to go on after the given number of blocks."""
        segments, blocks = self.segments, self._blocks
        self.stopped = False
        for _ in range(blocks_max):
            segment = segments[CS]
            if segment == 0xFFFF or self.stopped:
                return None
            key = segment << 16 | ip
            block = blocks.get(key)
            if block is None:
                block = blocks[key] = self._translate(segment, ip)
            ip = block()
        return ip

    def _translate(self, segment, ip):
        translator = _Translator(self.memory, segment, ip)
        source = translator.run()
        for address in range((segment << 4) + ip, (segment << 4) + translator.ip):
            self._code[address] = 1
        names = dict(self._names)
        exec(source, names)  # only ever runs text made by the class below
        return names["block"]


class _Translator:
    def __init__(self, memory, segment, ip):
        self.memory = memory
        self.base = segment << 4
        self.segment = segment
        self.ip = ip
        self.lines = []
        self.ended = False
        self.override = None

    def fetch8(self):
        value = self.memory[self.base + self.ip]
        self.ip = (self.ip + 1) & 0xFFFF
        return value

    def fetch16(self):
        return self.fetch8() | self.fetch8() << 8

    def fetch_signed8(self):
        return (self.fetch8() ^ 0x80) - 0x80

    def emit(self, *lines):
        self.lines += lines

    def end(self, target):
        self.emit(f"return {target}")
        self.ended = True

    def run(self):
        for _ in range(64):
            self.instruction()
            if self.ended:
                break
        else:
            self.end(self.ip)
        return "def block():\n " + "\n ".join(self.lines)

    # An operand is ("r", number) or ("m",), whose address is in the variable a.
    def modrm(self):
        byte = self.fetch8()
        mode, register, rm = byte >> 6, byte >> 3 & 7, byte & 7
        if mode == 3:
            return ("r", rm), register
        text, segment = _ADDRESSES[rm]
        if mode == 0 and rm == 6:
            text, segment = str(self.fetch16()), DS
        elif mode == 1:
            text = f"({text}+{self.fetch_signed8()}&0xFFFF)"
        elif mode == 2:
            text = f"({text}+{self.fetch16()}&0xFFFF)"
        elif "+" in text:
            text = f"({text}&0xFFFF)"
        self.offset = text
        if self.override is not None:
            segment = self.override
        self.emit(f"a=(S[{segment}]<<4)+{text}")
        return ("m",), register

    @staticmethod
    def get(operand, wide):
        if operand[0] == "m":
            return "(M[a]|M[a+1]<<8)" if wide else "M[a]"
        number = operand[1]
        if wide:
            return f"R[{number}]"
        return f"(R[{number}]&255)" if number < 4 else f"(R[{number - 4}]>>8)"

    @staticmethod
    def put(operand, wide, value):
        if operand[0] == "m":
            return f"w{16 if wide else 8}(a,{value})"
        number = operand[1]
        if wide:
            return f"R[{number}]={value}"
        if number < 4:
            return f"R[{number}]=R[{number}]&0xFF00|{value}"
        return f"R[{number - 4}]=R[{number - 4}]&255|{value}<<8"

    def arithmetic(self, kind, target, source, wide):
        mask, top = (0xFFFF, 15) if wide else (0xFF, 7)
        self.emit(f"x={self.get(target, wide)}", f"y={source}")
        if kind in (0, 2):
            carry = "+F[0]" if kind == 2 else ""
            self.emit(
                f"t=x+y{carry}", f"v=t&{mask}", f"F[0]=t>>{top + 1}",
                f"F[2]=((x^v)&(y^v))>>{top}",
            )
        elif kind in (3, 5, 7):
            carry = "-F[0]" if kind == 3 else ""
            self.emit(
                f"t=x-y{carry}", f"v=t&{mask}", "F[0]=1 if t<0 else 0",
                f"F[2]=((x^y)&(x^v))>>{top}",
            )
        else:
            self.emit(f"v=x{ {1: '|', 4: '&', 6: '^'}[kind]}y", "F[0]=F[2]=0")
        self.emit("F[1]=v" if wide else "F[1]=v<<8")
        if kind != 7:
            self.emit(self.put(target, wide, "v"))

    def step(self, target, wide, decrease):
        mask, top = (0xFFFF, 15) if wide else (0xFF, 7)
        self.emit(
            f"x={self.get(target, wide)}",
            f"v=x{'-' if decrease else '+'}1&{mask}",
            f"F[2]=int(v=={(1 << top) - 1 if decrease else 1 << top})",
            "F[1]=v" if wide else "F[1]=v<<8",
            self.put(target, wide, "v"),
        )

    def instruction(self):
        self.override = None
        repeat = 0
        while True:
            op = self.fetch8()
            if op in (0x26, 0x2E, 0x36, 0x3E):
                self.override = op >> 3 & 3
            elif op in (0xF2, 0xF3):
                repeat = op
            elif op != 0xF0:
                break
        wide = op & 1
        emit, get, put = self.emit, self.get, self.put
        accumulator = ("r", 0)

        if op < 0x40 and op & 7 < 6:
            kind = op >> 3
            if op & 7 < 4:
                operand, register = self.modrm()
                register = ("r", register)
                if op & 2:
                    self.arithmetic(kind, register, get(operand, wide), wide)
                else:
                    self.arithmetic(kind, operand, get(register, wide), wide)
            else:
                value = self.fetch16() if wide else self.fetch8()
                self.arithmetic(kind, accumulator, value, wide)
        elif op < 0x40 and op & 7 == 6 and op < 0x20:
            emit(f"push(S[{op >> 3}])")
        elif op < 0x20:
            emit(f"S[{op >> 3}]=pop()")
        elif op in (0x27, 0x2F):
            sign = "-" if op == 0x2F else "+"
            emit(
                "x=R[0]&255", f"v=x{sign}6 if x&15>9 else x",
                f"v,F[0]=(v{sign}0x60,1) if x>0x99 or F[0] else (v,0)",
                "v&=255", "R[0]=R[0]&0xFF00|v", "F[1]=v<<8",
            )
        elif op < 0x50 and op >= 0x40:
            self.step(("r", op & 7), True, op >= 0x48)
        elif op < 0x58 and op >= 0x50:
            emit(f"push(R[{op & 7}])")
        elif op < 0x60 and op >= 0x58:
            emit(f"R[{op & 7}]=pop()")
        elif op == 0x60:
            emit("t=R[4]", *(f"push({'t' if i == 4 else f'R[{i}]'})" for i in range(8)))
        elif op == 0x61:
            emit(*(f"{'t' if i == 4 else f'R[{i}]'}=pop()" for i in range(7, -1, -1)))
        elif op == 0x68:
            emit(f"push({self.fetch16()})")
        elif op == 0x6A:
            emit(f"push({self.fetch_signed8() & 0xFFFF})")
        elif op in (0x69, 0x6B):
            operand, register = self.modrm()
            value = (
                (self.fetch16() ^ 0x8000) - 0x8000 if op == 0x69
                else self.fetch_signed8()
            )
            emit(
                f"t=(({get(operand, 1)}^0x8000)-0x8000)*{value}",
                f"R[{register}]=t&0xFFFF", "F[0]=F[2]=int(not -32768<=t<32768)",
            )
        elif 0x70 <= op < 0x80:
            target = (self.fetch_signed8() + self.ip) & 0xFFFF
            condition = _CONDITIONS[op & 15]
            if not condition:
                raise CpuError("The parity flag is not supported.")
            self.end(f"{target} if {condition} else {self.ip}")
        elif op < 0x84:
            operand, kind = self.modrm()
            if op == 0x81:
                value = self.fetch16()
            elif op == 0x83:
                value = self.fetch_signed8() & 0xFFFF
            else:
                value = self.fetch8()
            self.arithmetic(kind, operand, value, wide)
        elif op in (0x84, 0x85):
            operand, register = self.modrm()
            emit(
                f"v={get(operand, wide)}&{get(('r', register), wide)}",
                "F[0]=F[2]=0", "F[1]=v" if wide else "F[1]=v<<8",
            )
        elif op in (0x86, 0x87):
            operand, register = self.modrm()
            register = ("r", register)
            emit(
                f"x={get(operand, wide)}", f"y={get(register, wide)}",
                put(operand, wide, "y"), put(register, wide, "x"),
            )
        elif op in (0x88, 0x89):
            operand, register = self.modrm()
            emit(put(operand, wide, get(("r", register), wide)))
        elif op in (0x8A, 0x8B):
            operand, register = self.modrm()
            emit(put(("r", register), wide, get(operand, wide)))
        elif op == 0x8C:
            operand, register = self.modrm()
            emit(put(operand, True, f"S[{register & 3}]"))
        elif op == 0x8D:
            operand, register = self.modrm()
            emit(f"R[{register}]={self.offset}")
        elif op == 0x8E:
            operand, register = self.modrm()
            emit(f"S[{register & 3}]={get(operand, True)}")
        elif op == 0x8F:
            operand, _ = self.modrm()
            emit("v=pop()", put(operand, True, "v"))
        elif op == 0x90:
            pass
        elif op < 0x98:
            emit(f"R[0],R[{op & 7}]=R[{op & 7}],R[0]")
        elif op == 0x98:
            emit("R[0]=((R[0]&255)^0x80)-0x80&0xFFFF")
        elif op == 0x99:
            emit("R[2]=0xFFFF if R[0]&0x8000 else 0")
        elif op == 0x9A:
            offset, segment = self.fetch16(), self.fetch16()
            emit("push(S[1])", f"push({self.ip})", f"S[1]={segment}")
            self.end(offset)
        elif op == 0x9B:
            pass
        elif op == 0x9C:
            emit("push(pack())")
        elif op == 0x9D:
            emit("unpack(pop())")
        elif op == 0x9E:
            emit("unpack(pack()&0xFF00|R[0]>>8)")
        elif op == 0x9F:
            emit("R[0]=R[0]&255|(pack()&255)<<8")
        elif op < 0xA4:
            segment = DS if self.override is None else self.override
            emit(f"a=(S[{segment}]<<4)+{self.fetch16()}")
            if op & 2:
                emit(put(("m",), wide, get(accumulator, wide)))
            else:
                emit(put(accumulator, wide, get(("m",), wide)))
        elif op in (0xA8, 0xA9):
            value = self.fetch16() if wide else self.fetch8()
            emit(
                f"v={get(accumulator, wide)}&{value}", "F[0]=F[2]=0",
                "F[1]=v" if wide else "F[1]=v<<8",
            )
        elif op < 0xB0:
            segment = DS if self.override is None else self.override
            emit(f"string({op},{repeat},{segment})")
        elif op < 0xB8:
            emit(put(("r", op & 7), False, self.fetch8()))
        elif op < 0xC0:
            emit(f"R[{op & 7}]={self.fetch16()}")
        elif op in (0xC0, 0xC1, 0xD0, 0xD1, 0xD2, 0xD3):
            operand, kind = self.modrm()
            if op < 0xD0:
                count = self.fetch8()
            else:
                count = "R[1]&255" if op & 2 else 1
            bits = 16 if wide else 8
            emit(
                f"v=shift({kind},{get(operand, wide)},{count},{bits})",
                put(operand, wide, "v"),
            )
        elif op in (0xC2, 0xC3):
            extra = self.fetch16() if op == 0xC2 else 0
            emit("t=pop()", f"R[4]=R[4]+{extra}&0xFFFF")
            self.end("t")
        elif op in (0xC4, 0xC5):
            _, register = self.modrm()
            emit(
                f"R[{register}]=M[a]|M[a+1]<<8",
                f"S[{ES if op == 0xC4 else DS}]=M[a+2]|M[a+3]<<8",
            )
        elif op in (0xC6, 0xC7):
            operand, _ = self.modrm()
            emit(put(operand, wide, self.fetch16() if wide else self.fetch8()))
        elif op == 0xC9:
            emit("R[4]=R[5]", "R[5]=pop()")
        elif op in (0xCA, 0xCB):
            extra = self.fetch16() if op == 0xCA else 0
            emit("t=pop()", "S[1]=pop()", f"R[4]=R[4]+{extra}&0xFFFF")
            self.end("t")
        elif op in (0xCC, 0xCD):
            number = 3 if op == 0xCC else self.fetch8()
            self.end(f"interrupt({number},{self.ip})")
        elif op == 0xCF:
            emit("t=pop()", "S[1]=pop()", "unpack(pop())")
            self.end("t")
        elif op == 0xD4:
            base = self.fetch8()
            emit(
                "x=R[0]&255", f"R[0]=x//{base}<<8|x%{base}", f"F[1]=x%{base}<<8"
            )
        elif op == 0xD5:
            base = self.fetch8()
            emit(f"R[0]=(R[0]>>8)*{base}+(R[0]&255)&255", "F[1]=R[0]<<8")
        elif op == 0xD7:
            segment = DS if self.override is None else self.override
            emit(
                f"R[0]=R[0]&0xFF00|M[(S[{segment}]<<4)+(R[3]+(R[0]&255)&0xFFFF)]"
            )
        elif op in (0xE0, 0xE1, 0xE2):
            target = (self.fetch_signed8() + self.ip) & 0xFFFF
            extra = {0xE0: " and F[1]", 0xE1: " and F[1]==0", 0xE2: ""}[op]
            emit("R[1]=R[1]-1&0xFFFF")
            self.end(f"{target} if R[1]{extra} else {self.ip}")
        elif op == 0xE3:
            target = (self.fetch_signed8() + self.ip) & 0xFFFF
            self.end(f"{self.ip} if R[1] else {target}")
        elif op in (0xE4, 0xE5, 0xEC, 0xED):
            port = self.fetch8() if op < 0xE8 else "R[2]"
            if wide:
                raise CpuError("16-bit ports are not supported.")
            emit(f"R[0]=R[0]&0xFF00|read_port({port})")
        elif op in (0xE6, 0xE7, 0xEE, 0xEF):
            port = self.fetch8() if op < 0xE8 else "R[2]"
            if wide:
                raise CpuError("16-bit ports are not supported.")
            emit(f"write_port({port},R[0]&255)")
        elif op == 0xE8:
            offset = self.fetch16()
            emit(f"push({self.ip})")
            self.end((self.ip + offset) & 0xFFFF)
        elif op == 0xE9:
            offset = self.fetch16()
            self.end((self.ip + offset) & 0xFFFF)
        elif op == 0xEA:
            offset, segment = self.fetch16(), self.fetch16()
            emit(f"S[1]={segment}")
            self.end(offset)
        elif op == 0xEB:
            offset = self.fetch_signed8()
            self.end((self.ip + offset) & 0xFFFF)
        elif op == 0xF5:
            emit("F[0]^=1")
        elif op in (0xF6, 0xF7):
            operand, kind = self.modrm()
            bits = 16 if wide else 8
            value = get(operand, wide)
            if kind < 2:
                number = self.fetch16() if wide else self.fetch8()
                emit(
                    f"v={value}&{number}", "F[0]=F[2]=0",
                    "F[1]=v" if wide else "F[1]=v<<8",
                )
            elif kind == 2:
                emit(f"v={value}^{(1 << bits) - 1}", put(operand, wide, "v"))
            elif kind == 3:
                emit(
                    f"x={value}", f"v=-x&{(1 << bits) - 1}", "F[0]=int(x!=0)",
                    f"F[2]=int(x=={1 << (bits - 1)})",
                    "F[1]=v" if wide else "F[1]=v<<8", put(operand, wide, "v"),
                )
            elif kind < 6:
                emit(f"multiply({value},{bits},{kind == 5})")
            else:
                emit(f"divide({value},{bits},{kind == 7})")
        elif op in (0xF8, 0xF9):
            emit(f"F[0]={op & 1}")
        elif op in (0xFA, 0xFB):
            emit(f"F[3]={op & 1}")
        elif op in (0xFC, 0xFD):
            emit(f"F[4]={op & 1}")
        elif op in (0xFE, 0xFF):
            operand, kind = self.modrm()
            if kind < 2:
                self.step(operand, wide, kind == 1)
            elif kind == 2:
                emit(f"t={get(operand, True)}", f"push({self.ip})")
                self.end("t")
            elif kind == 3:
                emit(
                    "t=M[a]|M[a+1]<<8", "u=M[a+2]|M[a+3]<<8", "push(S[1])",
                    f"push({self.ip})", "S[1]=u",
                )
                self.end("t")
            elif kind == 4:
                self.end(get(operand, True))
            elif kind == 5:
                emit("t=M[a]|M[a+1]<<8", "S[1]=M[a+2]|M[a+3]<<8")
                self.end("t")
            else:
                emit(f"push({get(operand, True)})")
        else:
            raise CpuError(
                f"Unknown instruction {op:02X} at {self.segment:04X}:{self.ip:04X}."
            )
