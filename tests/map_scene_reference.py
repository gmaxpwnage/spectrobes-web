"""Overlay 1: the field. The original runs from its set-up (020982A0) frame by frame (0209708C) beside the app."""
import ctypes as c
from struct import pack, unpack, unpack_from

from unicorn import UC_PROT_ALL

from scene_harness import KEYS, MODELS, PATHS, SAVE, SPACES, TEXTURE_SPACES, WORK, Compared, Machine

SMALL, LARGE = 0x020844F4, 0x02084500  # the two heaps
ROOM_WORK, FRAME, START, FIELD = 0x02400000, 0x0209708C, 0x020982A0, 0x020D8DF4
STATE = 0x1C6C


class FieldMachine(Machine):
    """With the game's own heaps, its unpackers and files that stay open side by side."""

    def __init__(self, rom):
        super().__init__(rom, 1)
        self.rom, self.files, self.work = rom, {}, 0
        self.refresh = 0x020077A4
        self.arm.mem_map(ROOM_WORK, 0x300000, UC_PROT_ALL)
        nothing = lambda: 0
        for own in (*MODELS, 0x02007114, 0x02007020, 0x02006E20, 0x0201FBD0, 0x0201FB50, 0x02006E08, 0x02006E44):
            self.stubs.pop(own, None)
        self.stubs.update(dict.fromkeys((0x02011210, 0x02011080, 0x02027630, 0x02027584, 0x02027544, 0x0204A268, 0x02095968,
                                         0x02011074, 0x020402FC, 0x02040290), nothing))
        self.stubs.update({
            0x0203BE34: self.read_clip, 0x0200667C: self.flush, 0x020075C4: lambda routine: setattr(self, 'refresh', routine) or 0,
            0x02010B5C: lambda work: setattr(self, 'work', work), 0x02000790: self.unpack_runs,
            0x02045EFC: self.find_file, 0x02045E28: lambda file, archive, number: self.opened(file, number),
            0x02045DD8: lambda file, path: self.opened(file, self.number(path)),
            0x02045BE8: self.seek_file, 0x02045C54: self.read_open})
        names = {}

        def walk(folder, before=''):
            for i, name in enumerate(folder.files):
                names[(before + name).lower()] = folder.firstID + i
            for name, inner in folder.folders:
                walk(inner, before + name + '/')
        walk(rom.filenames)
        self.names = names
        self.install()

    def read_clip(self, to):
        self.put(to, pack('<16i', *self.commands.clip()))
        return 0

    def unpack_runs(self, source, to):
        """The console's own routine for bytes that repeat."""
        head = self.word(source)
        assert head & 0xF0 == 0x30, hex(head)
        size = head >> 8
        data, out, at = self.get(source + 4, 2 * size + 16), bytearray(), 0
        while len(out) < size:
            mark, at = data[at], at + 1
            if mark & 128:
                out += data[at:at + 1] * ((mark & 127) + 3)
                at += 1
            else:
                out += data[at:at + mark + 1]
                at += mark + 1
        self.put(to, out[:size])

    def number(self, path):
        return self.names[self.get(path, 64).split(b'\0')[0].decode().lower()]

    def find_file(self, out, path):
        self.put(out, pack('<2I', 1, self.number(path)))
        return 1

    def opened(self, file, number):
        self.files[file] = [bytes(self.rom.files[number]), 0]
        self.put(file + 0x24, pack('<2I', 0, len(self.files[file][0])))
        return 1

    def seek_file(self, file, offset, whence, _):
        entry, offset = self.files[file], c.c_int32(offset).value
        entry[1] = offset + (0, entry[1], len(entry[0]))[whence]
        return 1

    def read_open(self, file, to, size):
        data, at = self.files[file]
        part = data[at:at + size]
        self.files[file][1] += len(part)
        self.put(to, part)
        return len(part)

    def begin(self, state):
        """The field with this state of the game, after its set-up."""
        self.clean()
        self.put(ROOM_WORK, bytes(0x300000)), self.put(0x04000006, pack('<H', 200))
        self.call(0x02007200, SMALL, WORK, 0x1C0000), self.call(0x02007200, LARGE, ROOM_WORK, 2850816)
        self.call(0x02006BC8, 0x0208451C, 0x20000, 0x02074FEC), self.call(0x020118AC)
        self.call(0x020045B8, KEYS, 8, 1, 2)
        for start in 0x02010C8C, 0x02010ADC, 0x02010A18, 0x02010A04:
            self.call(start)
        self.call(0x020108B4, 0x02084240, 8), self.call(0x020102C4, 0x020841E0, 32), self.call(0x0200FC54, 0x020842A0, 256)
        self.call(0x0201D638)
        self.load_fonts()
        boxes = 0x021F0000
        self.write(0x02089AF4, pack('<I', SAVE)), self.write(SAVE, state)  # the start-up made a state of its own
        self.write(SAVE + 0x1120, pack('<I', boxes)), self.write(SAVE + 0x1C64, pack('<2I', PATHS, 0x0205F8B8))
        self.call(START, 0, count=200000000)
        self.commands.done.clear()
        self.blank()

    def frame(self, keys=0, new=0):
        for pad in 0x02084540, KEYS + 4:  # the second one repeats keys that are held
            self.write(pad, pack('<2H', keys, new))
        self.call(0x02006B78, 0x0208451C)  # the memory for one frame
        self.call(FRAME, self.work, count=100000000)
        self.blank()

    def blank(self):  # what 020075C4 last set: the field's own routine at 0209A36C counts the frames
        self.flush()
        self.write(0x020844E8, pack('<I', self.word(0x020844E8) | 1))
        self.call(self.refresh)

    def display(self, second):
        """What the hardware shows, in the order of gameRegisters"""
        at = 0x04001000 if second else 0x04000000
        half = lambda i: unpack('<H', self.get(at + i, 2))[0]
        return [half(0), half(2), *(half(8 + 2 * i) for i in range(4)), *(half(16 + 2 * i) for i in range(8)),
                half(0x50), half(0x52), half(0x54), half(0x6C)]

    def space(self):
        """The settings of the 3D, in the order of gameSpace. The top bits of the first only clear errors."""
        return [self.half(0x04000060) & 0xFFF, self.long(0x04000350), self.half(0x04000354), self.long(0x04000358), self.half(0x0400035C),
                *self.get(0x04000360, 32)]

    def half(self, at):
        return unpack('<H', self.get(at, 2))[0]

    def long(self, at):
        return unpack('<I', self.get(at, 4))[0]

    def flush(self):
        for a, b, n in self.queue:
            self.copy(a, b, n)
        self.queue.clear()

    def swapped(self):
        return self.word(0x02084798)


def new_game(app, landed=False):
    """The state after start-up on an empty card, and the new game that the title starts.
    `landed` goes on to what the planet selection leaves, where event 153 comes next."""
    native = app.native
    native.gameState.restype = c.c_void_p
    app.done(native.gameTurnOn())
    for _ in range(900):
        if not app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0)):
            break
    app.done(native.gameNewGame())
    if landed:
        app.done(native.gamePassPlanets())
    return bytes((c.c_uint8 * STATE).from_address(native.gameState()))


ROOMS = (0x0108, 0x1100, 0x1108, 0x1200, 0x1208, 0x1218, 0x1300, 0x2200, 0x2300, 0x3100, 0x3300, 0x4100, 0x4108, 0x4208,
         0x5100, 0x5200, 0x5300, 0x6100, 0x7100, 0x8000)


def compare_field(rom, native, frames=760, every=4):
    """From the landing of a new game: event 153, the flight to the station and the first steps there. The memory of the
    displays is compared in every fourth frame, the commands for the 3D in all of them."""
    app, machine = Compared(rom, native), FieldMachine(rom)
    machine.begin(new_game(app, True))
    app.done(native.gameOpenField())
    native.gameCommands(app.sent, len(app.sent))
    rooms = 1
    for frame in range(frames):
        key = int(frame > 200 and frame % 8 == 0)
        keys = (key, key) if frame < 640 else (16 | 64 * (frame // 30 % 2), 0)
        machine.frame(*keys)
        running = app.done(native.gameFrame(0, 0, 0, 0, 0, *keys))
        assert running == (not machine.left), (frame, running, machine.left)
        if not running:
            ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), machine.get(SAVE, STATE)
            wrong = [hex(i) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
            assert not wrong, (frame, 'state', wrong[:20])
            assert app.done(native.gameNext()), frame
            machine.begin(theirs)
            native.gameCommands(app.sent, len(app.sent))
            rooms += 1
            continue
        app.check_commands(machine, frame)
        if frame % every == 0:
            check_display(app, machine, frame)
    assert rooms == 2
    print(f'Field: commands and both screens match in {frames} frames of the opening and the station')


def compare_field_rooms(rom, native, frames=24):
    """The first frames of each room, as if the player came through its first entrance."""
    app, machine = Compared(rom, native), FieldMachine(rom)
    landed = new_game(app, True)
    for room in ROOMS:
        state = bytearray(landed)
        state[4:6], state[0x78:0x7C], state[0x80:0x84] = b'\xFE\xFF', pack('<2H', room, 3), b'A\0\0\0'
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
        machine.begin(bytes(state))
        app.done(native.gameOpenField())
        native.gameCommands(app.sent, len(app.sent))
        for frame in range(frames):
            keys = 16 << frame // 6 % 4
            machine.frame(keys)
            assert app.done(native.gameFrame(0, 0, 0, 0, 0, keys, 0)) == (not machine.left), (hex(room), frame)
            if machine.left:
                break
            app.check_commands(machine, hex(room), frame)
            if frame % 6 == 0:
                check_display(app, machine, hex(room), frame)
    print(f'Field: commands and both screens match in the first {frames} frames of {len(ROOMS)} rooms')


def shown(at, data):
    """Sprites below the screen keep places and pictures from earlier frames. Only the ones on show count."""
    if at != 0x07000000:
        return data
    table = bytearray(data)
    for i in range(0, len(table), 8):
        if table[i:i + 2] == b'\xC0\x01':
            table[i + 2:i + 6] = bytes(4)
    return bytes(table)


def check_display(app, machine, *where):
    for at, size in (*SPACES, *TEXTURE_SPACES):
        app.done(app.native.gameMemory(at, size, app.buffer))
        mine, theirs = shown(at, bytes(memoryview(app.buffer)[:size])), shown(at, machine.get(at, size))
        if mine != theirs:
            wrong = [i for i in range(size) if mine[i] != theirs[i]]
            raise AssertionError((*where, len(wrong), [(hex(at + i), mine[i], theirs[i]) for i in wrong[:12]], hex(at + wrong[-1])))
    mine = (c.c_uint32 * 37)()
    app.native.gameSpace(mine)
    assert list(mine) == machine.space(), (*where, 'space', list(map(hex, mine)), list(map(hex, machine.space())))
    for second in range(2):
        app.native.gameRegisters(second, app.registers)
        theirs = machine.display(second)
        assert list(app.registers) == theirs, (*where, second, list(map(hex, app.registers)), list(map(hex, theirs)))
