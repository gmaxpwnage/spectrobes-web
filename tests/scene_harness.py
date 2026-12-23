"""Runs a whole original scene on the cartridge's files, and compares the memory of both screens with the app's."""
import ctypes as c
import os
from struct import pack, unpack_from

from unicorn import UC_HOOK_MEM_WRITE, UC_PROT_ALL
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_R1, UC_ARM_REG_SP

from screen_harness import Screen

# What a scene without models does without
MODELS = 0x02017A2C, 0x02028A20, 0x02028C5C, 0x02019568, 0x02019B7C, 0x02017E0C, 0x0202E934, 0x0203C060, 0x0203BED0, 0x0201A7DC
SAVE, PATHS, WORK = 0x02180000, 0x0217F000, 0x02200000
SPACES = ((0x05000000, 0x800), (0x06000000, 0x20000), (0x06200000, 0x20000), (0x06400000, 0x20000), (0x06600000, 0x20000),
          (0x07000000, 0x800))
TEXTURES, TEXTURE_COLORS = 0x06800000, 0x06880000
TEXTURE_SPACES = (TEXTURES, 0x80000), (TEXTURE_COLORS, 0x18000)
UPPER, LOWER, PEN, KEYS = 0x02089C10, 0x02089C80, 0x02089BD4, 0x020845FC


class Commands:
    """The commands for the geometry engine, however they are sent: [(number, parameters)]"""
    COUNTS = {**dict.fromkeys(range(0x20, 0x2C), 1), **dict.fromkeys(range(0x30, 0x34), 1), 0x10: 1, 0x12: 1, 0x13: 1, 0x14: 1,
              0x16: 16, 0x17: 12, 0x18: 16, 0x19: 12, 0x1A: 9, 0x1B: 3, 0x1C: 3, 0x23: 2, 0x34: 32, 0x40: 1, 0x50: 1, 0x60: 1,
              0x70: 3, 0x71: 2, 0x72: 1}

    def __init__(self):
        self.done, self.pending, self.values = [], [], []

    def step(self):
        while self.pending and len(self.values) >= self.COUNTS.get(self.pending[0], 0):
            self.done.append((self.pending.pop(0), tuple(self.values)))
            self.values = []

    def queue(self, word):
        if self.pending:
            self.values.append(word)
        else:
            self.pending = [op for op in pack('<I', word) if op]
        self.step()

    def port(self, op, word):
        if not self.pending:
            self.pending = [op]
            if not self.COUNTS.get(op, 0):
                word = None
        assert self.pending[0] == op, (self.pending, op)
        if word is not None:
            self.values.append(word)
        self.step()

    def write(self, at, word):
        if at < 0x04000440:
            self.queue(word)
        elif at < 0x04000600:
            self.port((at - 0x04000400) // 4, word)


class MatrixUnit(Commands):
    """Also keeps the matrices that the console's routines read back. Products are cut to 12 bits after
    the point. A push or pop affects the position and direction matrices together."""
    ONE = [4096 * (i % 5 == 0) for i in range(16)]

    def __init__(self):
        super().__init__()
        self.mode, self.now = 0, [self.ONE, self.ONE, self.ONE, self.ONE]
        self.kept, self.stack, self.top = self.ONE, [self.ONE] * 32, 0

    @staticmethod
    def product(a, b):
        out = [sum(a[4 * i + k] * b[4 * k + j] for k in range(4)) >> 12 for i in range(4) for j in range(4)]
        return [c.c_int32(v).value for v in out]

    def step(self):
        before = len(self.done)
        super().step()
        for op, values in self.done[before:]:
            if 0x10 <= op <= 0x1C:
                self.matrix(op, [c.c_int32(v).value for v in values])

    def matrix(self, op, v):
        mode = self.mode
        at = 1 if mode == 2 else mode
        if op == 0x10:
            self.mode = v[0] & 3
        elif op == 0x11 and mode == 0:
            self.kept = self.now[0]
        elif op == 0x12 and mode == 0:
            self.now[0] = self.kept
        elif op in (0x11, 0x12, 0x13, 0x14) and at == 1:
            if op == 0x11:
                self.stack[self.top & 31] = self.now[1]
                self.top += 1
            elif op == 0x12:
                self.top -= (v[0] & 63 ^ 32) - 32
                self.now[1] = self.stack[self.top & 31]
            elif op == 0x13:
                self.stack[v[0] & 31] = self.now[1]
            else:
                self.now[1] = self.stack[v[0] & 31]
        elif op == 0x15:
            self.now[at] = self.ONE
        elif op in (0x16, 0x18):
            self.now[at] = v if op == 0x16 else self.product(v, self.now[at])
        elif op in (0x17, 0x19, 0x1A):
            wide = 3
            m = list(self.ONE)
            for i in range(len(v)):
                m[i // wide * 4 + i % wide] = v[i]
            self.now[at] = m if op == 0x17 else self.product(m, self.now[at])
        elif op == 0x1B:
            m = [v[i // 4] if i % 5 == 0 and i < 15 else self.ONE[i] for i in range(16)]
            self.now[at] = self.product(m, self.now[at])
        elif op == 0x1C:
            self.now[at] = self.product(self.ONE[:12] + v + [4096], self.now[at])

    def clip(self):
        return self.product(self.now[1], self.now[0])


class Machine(Screen):
    """The library runs as it is, on files, transfers and allocations that are answered here. A scene
    adds its own stubs and calls install()."""

    def __init__(self, rom, overlay):
        super().__init__(rom, overlay)
        self.packs = {name: bytes(rom.getFileByName(f'PackData/{name}')) for name in ('_out.pck', '_out_US.pck')}
        self.arm.mem_map(0x04001000, 0x1000, UC_PROT_ALL)  # the divider has mapped what is before
        self.arm.mem_map(0x027FF000, 0x1000, UC_PROT_ALL)  # what the system shares with the other processor
        self.arm.mem_map(0x027E0000, 0x4000, UC_PROT_ALL)  # the processor's fast memory: table of interrupts
        for at in (0x05000000, 0x06000000, 0x06200000, 0x06400000, 0x06600000, 0x07000000):
            self.arm.mem_map(at, 0x80000 if at == 0x06000000 else 0x40000, UC_PROT_ALL)
        self.arm.mem_map(TEXTURES, 0xA4000, UC_PROT_ALL)
        self.commands, self.heard, self.heard_at, self.asked = MatrixUnit(), [], [], []
        self.arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, at, size, value, user: self.commands.write(at, value & 0xFFFFFFFF),
                          begin=0x04000400, end=0x040005FF)
        self.arm.mem_map(0x01FF8000, 0x8000, UC_PROT_ALL)  # code in the fast memory
        for part in rom.loadArm9().sections[1:]:
            if part.data:
                self.put(part.ramAddress, part.data)
        self.initial = self.read(0x02000000, 0x200000)
        self.heap, self.open, self.left, self.queue = WORK, None, None, []
        nothing = lambda: 0
        self.stubs = {
            **dict.fromkeys((0x0200770C, 0x0201A7DC, 0x02017A2C, 0x02028A20, 0x02028C5C, 0x0201D8D8,
                             0x02010B1C, 0x02010B5C, 0x02040290, 0x0201D9A8, 0x0201D64C, 0x0203C060,
                             0x0203BED0, 0x02017E0C, 0x02019568, 0x02019B7C, 0x0202E934, 0x020275C8, 0x0202752C, 0x02006E08,
                             0x02006E44, 0x0201FB50, 0x02046128, 0x02045D90, 0x02041C90), nothing),
            0x02007114: lambda heap, size: self.take(size), 0x02007020: lambda heap, size: self.take(size),
            0x0201FBD0: lambda place, size: self.take(size), 0x02006E20: lambda heap, at: self.sizes[at],
            0x02042598: self.clear_bytes, 0x02042520: self.clear_halves,
            0x02042538: self.copy, 0x02042568: self.copy_words, 0x02042554: self.fill_words,
            0x020420C4: lambda channel, a, b, n: self.copy(a, b, n), 0x0204204C: lambda channel, a, b, n: self.copy(a, b, n),
            0x02042140: lambda channel, to, value, n: self.put(to, pack('<I', value) * (n // 4)),
            0x02006424: lambda channel, to, a, n: self.queue.append((a, to + {1: TEXTURES, 2: TEXTURE_COLORS}.get(channel, 0), n)),
            0x02041F74: lambda channel, to, value, n: self.put(to, pack('<I', value) * (n // 4)),
            0x02042580: self.send,
            0x0204240C: self.send_later,
            0x02041ECC: lambda channel, a, b, n: self.copy(a, b, n), 0x02041E5C: nothing,
            0x02045DD8: self.open_file, 0x02045BE8: self.seek, 0x02045C54: self.read_file,
            0x020200F4: lambda scene, a: setattr(self, 'left', scene),
            0x020200B8: lambda scene, a: setattr(self, 'left', scene),
        }

    def install(self, stubs=()):
        """Whatever a scene says about them, the requests for sounds are always noted, as game/sound/sound_library.hpp does."""
        self.stubs.update(stubs)
        self.songs, self.native = {}, None
        def song_of(handle):  # what plays is up to the library, which goes on beside the machine
            return self.songs.get(handle, self.native.gameSong(handle) if self.native else -1)
        def hear(*request):
            if request[0] in (2, 3):
                self.songs[request[1]] = request[2] if request[0] == 2 else -1
            self.asked.append((*request, 0, 0, 0)[:4]), self.heard.append(self.asked[-1]), self.heard_at.append(hex(self.arm.reg_read(UC_ARM_REG_LR)))
        sign = lambda v: c.c_int32(v).value
        super().install({
            0x0202752C: lambda handle, bank, number: hear(1, handle, bank, sign(number)) or 1,
            0x020274F8: song_of,
            0x020275C8: lambda handle, song: hear(2, handle, sign(song)),
            0x02027584: lambda handle: hear(3, handle, 1), 0x02027544: lambda handle, frames: hear(3, handle, frames),
            0x0202751C: lambda bank, number: hear(4, bank, number), 0x02027510: lambda bank, number, frames: hear(4, bank, number, frames),
            0x02037E00: lambda handle, number: hear(5, number), 0x02037DD4: lambda handle, frames: hear(6, frames),
            0x02027630: lambda handle, volume: hear(7, handle, volume), 0x02034244: lambda frames: hear(9, frames),
            0x0203415C: lambda handle, volume, frames: hear(8, (handle - 0x0208CEEC) // 8, volume, frames)})

    def send(self, a, port, n):
        for word in unpack_from(f'<{n // 4}I', self.get(a, n)):
            self.commands.write(port, word)

    def send_later(self, channel, a, n, done):
        """The copy ends at once. All that `done` ever does is to clear the word that it gets."""
        assert done == 0x0202E910, hex(done)
        self.send(a, 0x04000400, n)
        self.put(unpack_from('<I', self.get(self.arm.reg_read(UC_ARM_REG_SP), 4))[0], bytes(4))

    def get(self, at, size):
        return bytes(self.arm.mem_read(at, size))

    def put(self, at, data):
        self.arm.mem_write(at, bytes(data))

    def take(self, size):
        at, self.heap = self.heap, self.heap + (size + 31 & ~31)
        self.sizes[at] = size
        assert self.heap < 0x023E0000
        return at

    def copy(self, a, b, n):
        self.put(b, self.get(a, n))

    def clear_bytes(self, value, at, size):
        self.put(at, bytes([value & 255]) * size)

    def clear_halves(self, value, at, size):
        self.put(at, pack('<H', value & 0xFFFF) * (size // 2))

    # Word by word, without the low bits of the address.
    def copy_words(self, a, b, n):
        self.put(b & ~3, self.get(a & ~3, n + 3 & ~3))

    def fill_words(self, value, at, n):
        self.put(at & ~3, pack('<I', value) * ((n + 3) // 4))

    def open_file(self, file, path):
        name = self.get(path, 64).split(b'\0')[0].decode()
        self.open = self.packs[name.split('/')[-1]]
        return 1

    def seek(self, file, start, whence, end):
        assert whence == 0
        self.at = start
        return 1

    def read_file(self, file, to, size):
        self.put(to, self.open[self.at:self.at + size])
        return size

    # An empty console with the program, the paths of the packs and an empty state of the game
    def load_fonts(self):
        """What the start-up leaves of 020206B0: the pages of the four fonts and their widths."""
        for font in range(4):
            for page in range(2):
                for ids, to, load in ((0x0206EEB4, 0x0208A7CC, 0x0201DB2C), (0x0206EEF4, 0x0208A80C, 0x0201E184),
                                      (0x0206EF34, 0x0208A84C, 0x0201E184)):
                    at = 16 * font + 4 * page
                    file = self.word(ids + at)
                    if file != 0xFFFFFFFF:
                        self.write(to + at, pack('<I', self.call(load, 0, 0x020774B4, 0x02069584, file, count=30000000)))

    def clean(self):
        self.write(0x02000000, self.initial)
        for at, size in SPACES:
            self.put(at, bytes(size))
        self.put(0x04000000, bytes(0x280)), self.put(0x04001000, bytes(0x1000))
        self.write(WORK, bytes(0x1E0000))
        self.write(SAVE, bytes(0x4000))
        self.write(PATHS, b'PackData/_out_US.pck\0')
        self.write(0x02089AF4, pack('<I', SAVE))
        self.write(SAVE + 0x1C64, pack('<2I', PATHS, 0x0205F8B8))
        self.heap, self.left = WORK, None
        self.heard, self.heard_at, self.asked, self.songs, self.native = [], [], [], {}, None
        self.queue.clear()
        self.put(TEXTURES, bytes(0xA4000))
        self.commands = MatrixUnit()

    def blank(self):  # 020A2660, 020A4980
        for a, b, n in self.queue:
            self.copy(a, b, n)
        self.queue.clear()
        self.call(0x0201FD5C), self.call(0x0201E51C)
        self.copy(0x02089F58, 0x07000000, 0x800)


def settle_boxes(machine, work):
    """The original leaves bytes of its stack in both partners of a new game: the high bits of the flags and a word."""
    boxes = machine.word(work + 0x1E18)
    if boxes and machine.arm.mem_read(boxes, 1)[0]:
        for record in boxes, boxes + 0x40:
            machine.put(record + 18, bytes([machine.get(record + 18, 1)[0] & 15]))
            machine.put(record + 24, bytes(4))


class Chip:
    """The save chip of the card for a machine, below the library that talks to it."""
    def __init__(self, machine):
        self.machine, self.data, self.now = machine, bytearray(b'\xff' * 0x10000), 0
        nothing = lambda: 0
        machine.stubs.update({
            0x0203E108: lambda: 5, 0x0204A7CC: nothing, 0x0204A7BC: nothing, 0x0204AD5C: nothing, 0x0204A81C: nothing,
            0x0204AEA4: lambda: len(self.data), 0x0204AEB8: lambda: 1, 0x0204AECC: self.transfer, 0x0204AD50: nothing,
            0x0204A018: nothing, 0x0204A694: self.clock, 0x02042738: machine.copy, 0x02041098: nothing, 0x02040F40: nothing})

    def transfer(self, source, to, size, callback):
        kind = self.machine.stack(2)
        assert kind in (6, 8) and not callback
        if kind == 8:
            self.data[to:to + size] = self.machine.get(source, size)
        else:
            self.machine.put(to, self.data[source:source + size])

    def clock(self):
        self.machine.arm.reg_write(UC_ARM_REG_R1, self.now >> 32)
        return self.now & 0xFFFFFFFF

    def fill(self, state, boxes, seconds):
        """A game that was saved after so many seconds, by the original's own routines."""
        machine, at = self.machine, 0x023D0000
        self.data[:] = b'\xff' * len(self.data)
        machine.clean()
        machine.write(SAVE, state), machine.put(at, boxes)
        for job, measure, now in (0x02015258, 4, 0), (0x02015490, 1, seconds):
            if job == 0x02015490 and not seconds:
                continue
            machine.write(SAVE + 0x1118, pack('<q', 0 if seconds and now else -1))
            self.now = now
            machine.call(0x020165B0, at, 0x100, measure)
            for _ in range(3000):
                done = machine.call(job)
                if done:
                    break
            assert done == 1, hex(done)
        self.now = 0


def speak(native, rng, loudness, gain):
    """Gives the app 128 samples of a real microphone, and returns what the console's amplifier makes of them."""
    native.gameEar.restype = c.POINTER(c.c_int16 * 128)
    heard = [rng.randint(-loudness, loudness) for _ in range(128)]
    native.gameEar(1).contents[:] = heard
    return [max(-32768, min(32767, v << gain)) for v in heard]


class Compared:
    """The app beside a Machine."""

    def __init__(self, rom, native):
        self.native = native
        native.gameProblem.restype = c.c_char_p
        dump = bytes(rom.save())
        self.done(native.gameLoad(dump, len(dump)))
        native.gameRepeat(1)  # A Machine starts each scene as if it was just turned on.
        self.buffer, self.registers = (c.c_uint8 * 0x80000)(), (c.c_uint16 * 18)()
        self.sent = (c.c_uint32 * 0x40000)()
        self.asked = (c.c_int32 * 0x20000)()

    def done(self, result):
        assert result >= 0, self.native.gameProblem()
        return result

    def check(self, scene, *where, textures=False):
        self.check_sounds(scene, *where)
        for at, size in (*SPACES, *TEXTURE_SPACES) if textures else SPACES:
            self.done(self.native.gameMemory(at, size, self.buffer))
            mine, theirs = bytes(memoryview(self.buffer)[:size]), scene.get(at, size)
            if mine != theirs:
                wrong = [i for i in range(size) if mine[i] != theirs[i]]
                raise AssertionError((*where, len(wrong), [(hex(at + i), mine[i], theirs[i]) for i in wrong[:12]], hex(at + wrong[-1])))
        for lower, at in enumerate((UPPER, LOWER)):
            self.native.gameRegisters(lower, self.registers)
            state = scene.read(at, 0x70)
            theirs = [*unpack_from('<2H', state), *unpack_from('<4H', state, 8), *unpack_from('<8H', state, 16),
                      *unpack_from('<3H', state, 0x50), *unpack_from('<H', state, 0x6C)]
            assert list(self.registers) == theirs, (*where, lower, list(map(hex, self.registers)), list(map(hex, theirs)))

    def check_sounds(self, scene, *where):
        """Both asked for the same sounds since the last call."""
        count = self.done(self.native.gameAsked(self.asked, len(self.asked)))
        mine = [tuple(self.asked[4 * i:4 * i + 4]) for i in range(count)]
        theirs, places = scene.heard, scene.heard_at
        scene.heard, scene.heard_at, scene.songs, scene.native = [], [], {}, self.native
        if mine != theirs:
            if os.environ.get('SOUNDS') == 'list':
                return print('SOUNDS', where, mine, [*zip(theirs, places)])
            raise AssertionError((*where, 'sounds', mine, [*zip(theirs, places)]))

    def check_commands(self, scene, *where):
        """The geometry engine got the same commands since the last call, and the speakers the same requests."""
        self.check_sounds(scene, *where)
        size = self.native.gameCommands(self.sent, len(self.sent))
        assert size <= len(self.sent), size
        mine = list(self.sent[:size])
        theirs, mode = [], 0
        for op, values in scene.commands.done:
            mode = values[0] & 3 if op == 0x10 else mode
            if op == 0x17 and mode == 2:  # mixed directions have no place, only what was on the stack
                at = len(theirs) + 10
                values = *values[:9], *(0 if v not in mine[at + i:at + i + 1] and (v < 4096 or 0x02000000 <= v < 0x02400000) else v
                                        for i, v in enumerate(values[9:]))
            theirs += (op, *values) if op else ()
        scene.commands.done.clear()
        assert not scene.commands.pending, scene.commands.pending
        if mine != theirs:
            at = next((i for i, (a, b) in enumerate(zip(mine, theirs)) if a != b), min(len(mine), len(theirs)))
            raise AssertionError((*where, 'commands', len(mine), len(theirs), at, [*map(hex, mine[max(0, at - 6):at + 14])],
                                  [*map(hex, theirs[max(0, at - 6):at + 14])]))
