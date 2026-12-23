"""Overlay 1: the field. The original runs from its set-up (020982A0) frame by frame (0209708C) beside the app."""
import ctypes as c
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE, UC_PROT_ALL
from unicorn.arm_const import UC_ARM_REG_R0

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
        self.search = 0  # the object of the search
        self.arm.hook_add(UC_HOOK_CODE, lambda uc, *a: setattr(self, 'search', uc.reg_read(UC_ARM_REG_R0)), begin=0x020A86C4, end=0x020A86C4)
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
# The others of the story, the ones where a boss stands among them.
MORE_ROOMS = (0x0100, 0x1210, 0x2308, 0x2310, 0x2400, 0x2408, 0x3200, 0x3208, 0x3308, 0x3400, 0x4110, 0x4118, 0x4120, 0x4128,
              0x4300, 0x4308, 0x4200, 0x4400, 0x4408, 0x5108, 0x5208, 0x5308, 0x6108, 0x6110, 0x6200, 0x6208, 0x6300, 0x7108, 0x7200,
              0x7208, 0x7210, 0x7218, 0x7300, 0x7308, 0x7310, 0x7400, 0x7408)
# Event, room, the scene before the map, the place in tiles and the number of frames. Rallen walks by himself in the
# first four, in and out of the healing machine among them. The rest come back from a battle with a boss.
WALKS = ((265, 0x0108, 9, (10, 1, -23.9), 420), (267, 0x0108, 9, (10, 1, -23.9), 300), (216, 0x3300, 7, (91, 20, -60), 300),
         (227, 0x4408, 7, (54, 11, -72), 460))
# The other walks of the story, from where their triggers lie
MORE_WALKS = ((96, 0x3100, 14, (125, 4.5, -111), 200), (156, 0x2200, 7, (135.5, 2.2, -98), 760), (189, 0x1218, 7, (70, 1, -32), 420),
              (204, 0x5308, 14, (46.8, 14.4, -82.6), 240), (216, 0x2408, 14, (98.9, 22.6, -66.1), 330), (220, 0x4408, 7, (54.1, 11, -72), 200),
              (249, 0x7400, 14, (104.6, 53.1, -131.3), 240), (267, 0x0108, 7, (10, 1.1, -17.9), 200))
# Here the straight way leaves the ground. The original holds Rallen and lets him jump at the end, up to 12 tiles.
HELD_WALKS = ((96, 0x3100, 14, (116.9, 4.4, -112.9), 200), (189, 0x1218, 14, (43, 1.3, -30.8), 260), (204, 0x5308, 14, (34.9, 14.8, -88.3), 240),
              (216, 0x2408, 14, (100.9, 22.2, -62.7), 330), (220, 0x4400, 14, (62.4, 11, -78), 200))
# Rallen stands nine tiles before the boss, which only shows from near. The last number is the story: every flag from 150
# up to it is set, or only that one if it is negative.
BATTLES = ((191, 0x1218, 16, (69.9, 1.4, -43.9), 200, 187), (206, 0x2408, 16, (89, 24.5, -76.1), 200, 607),
           (218, 0x4408, 16, (54.1, 11, -76), 200), (223, 0x5308, 16, (47, 14, -85.1), 200, -606),
           (251, 0x7400, 16, (103.9, 49.1, -137.3), 200), (253, 0x7400, 16, (103.9, 49.1, -137.3), 200, 609),
           (256, 0x7408, 16, (103.8, 49.1, -141.8), 200), (602, 0x7408, 16, (103.8, 49.1, -141.8), 200, 611),
           (0xFFFE, 0x1218, 4, (70, 1, -50), 120))
WON = 0x10E4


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
            app.check_sounds(machine, frame, 'the end')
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


def compare_field_rooms(rom, native, frames=24, rooms=ROOMS):
    """The first frames of each room, as if the player came through its first entrance."""
    app, machine = Compared(rom, native), FieldMachine(rom)
    landed = new_game(app, True)
    for room in rooms:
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
                app.check_sounds(machine, 'the end', frame)
                break
            app.check_commands(machine, hex(room), frame)
            if frame % 6 == 0:
                check_display(app, machine, hex(room), frame)
    print(f'Field: commands and both screens match in the first {frames} frames of {len(rooms)} rooms')


def compare_more_field_rooms(rom, native):
    compare_field_rooms(rom, native, 12, MORE_ROOMS)


def compare_field_events(rom, native, events=WALKS, name='walks of the story'):
    app, machine = Compared(rom, native), FieldMachine(rom)
    landed, total = new_game(app, True), 0
    for event, room, before, place, frames, *story in events:
        state = bytearray(landed)
        state[4:6], state[0x78:0x7E] = pack('<H', event), pack('<3H', room, before, 2)
        state[0x84:0x90] = pack('<3i', *(int(v * 4096) for v in place))
        state[WON] = before == 16
        x, y, z = place  # after a battle the camera goes on where it was
        state[0x90:0xA8] = pack('<6i', *(int(v * 4096) for v in (x, y + 26.1, z + 16.2, x, y, z - 10)))
        for flag in (range(150, story[0] + 1) if story[0] > 0 else (-story[0],)) if story else ():
            state[8 + flag // 8] |= 1 << flag % 8
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
        machine.begin(bytes(state))
        app.done(native.gameOpenField())
        native.gameCommands(app.sent, len(app.sent))
        for frame in range(frames):
            key = int(frame > 60 and frame % 8 == 0)
            machine.frame(key, key)
            assert app.done(native.gameFrame(0, 0, 0, 0, 0, key, key)) == (not machine.left), (event, frame)
            total += 1
            if machine.left:
                app.check_sounds(machine, 'the end', frame)
                break
            app.check_commands(machine, event, frame)
            if frame % 8 == 0:
                check_display(app, machine, event, frame)
    print(f'Field: commands and both screens match in {total} frames of {len(events)} {name}')


def compare_more_field_walks(rom, native, part=slice(None)):
    compare_field_events(rom, native, MORE_WALKS[part], 'more walks of the story')


def compare_held_walks(rom, native, part=slice(None)):
    compare_field_events(rom, native, HELD_WALKS[part], 'walks past the end of the ground')


def check_steady_walks(rom, native):
    """With steady characters, the held walks go on step by step. They end in the same frame and place as in the original."""
    app, where = Compared(rom, native), (c.c_int * 13)()
    landed, largest = new_game(app, True), 0
    for event, room, before, place, frames in HELD_WALKS:
        ends = []
        for steady in 0, 1:
            state = bytearray(landed)
            state[4:6], state[0x78:0x7E] = pack('<H', event), pack('<3H', room, before, 2)
            state[0x84:0x90] = pack('<3i', *(int(v * 4096) for v in place))
            (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
            native.gameSteady(steady)
            app.done(native.gameOpenField())
            path = []
            for frame in range(frames):
                key = int(frame > 60 and frame % 8 == 0)
                app.done(native.gameFrame(0, 0, 0, 0, 0, key, key))
                native.gameWhere(where)
                path.append((where[0], where[2], where[6]))
            step = max(((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2) ** 0.5 / 4096 for a, b in zip(path, path[1:]))
            assert step < 0.3 if steady else step > 0.7, (event, steady, step)
            largest = max(largest, step if steady else 0)
            ends.append((path[-1], [p[2] for p in path]))
        assert ends[0] == ends[1], (event, 'the end differs')
    native.gameSteady(0)
    print(f'Field: {len(HELD_WALKS)} held walks go on with steps of at most {largest:.2f} tiles')


# Rooms where the Jet Pack was put on, the armor's item and the room it leads to
FLIGHTS = ((0x2300, 31, 0x2200), (0x5208, 34, 0x5100), (0x3308, 32, 0x3100))


def compare_field_flight(rom, native, part=slice(None), after=60):
    """The Jet Pack takes the player out of a room, and down where the planet was entered."""
    app, machine = Compared(rom, native), FieldMachine(rom)
    landed = new_game(app, True)
    for room, armor, to in FLIGHTS[part]:
        state = bytearray(landed)
        state[4:6], state[0x78:0x7E], state[0x874:0x87C] = b'\xFE\xFF', pack('<3H', room, 14, 2), pack('<HHI', to, 0, 1)
        state[0x84:0x90], state[0x1577] = pack('<3i', *(int(v * 4096) for v in (60, 8, -60))), armor
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
        machine.begin(bytes(state))
        app.done(native.gameOpenField())
        native.gameCommands(app.sent, len(app.sent))
        rooms, left = 0, 400
        for frame in range(400):
            machine.frame()
            running = app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0))
            assert running == (not machine.left), (hex(room), frame, running, machine.left)
            if not running:
                app.check_sounds(machine, 'the end')
                ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), machine.get(SAVE, STATE)
                wrong = [hex(i) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
                assert not wrong, (hex(room), frame, 'state', wrong[:20])
                assert app.done(native.gameNext()), frame
                machine.begin(theirs)
                native.gameCommands(app.sent, len(app.sent))
                rooms, left = rooms + 1, frame + after
                continue
            if frame > left:
                break
            app.check_commands(machine, hex(room), frame)
            if frame % 6 == 0:
                check_display(app, machine, hex(room), frame)
        assert rooms == 1, (hex(room), rooms)
    print(f'Field: commands and both screens match in {len(FLIGHTS[part])} flights with the Jet Pack')


def compare_field_battles(rom, native, part=slice(None)):
    compare_field_events(rom, native, BATTLES[part], 'returns from a battle')


# Partner, room and what the player does: hold R, hold the pen on the partner, or R and then tap what was found, the last
# with a full bag.
SEARCHES = tuple((n, (0x2200, 0x7100, 0x6100, 0x4100)[n % 4], 'R') for n in range(1, 23)) + (
    (1, 0x2200, 'pen'), (9, 0x7100, 'pen'), (4, 0x3100, 'tap'), (12, 0x5100, 'tap'), (4, 0x2200, 'full'), (7, 0x6100, 'full'))
TOUCH = 0x02075100


def compare_field_search(rom, native, part=slice(None), frames=130):
    """The search for buried items, from beside the first one of the room."""
    app, machine = Compared(rom, native), FieldMachine(rom)
    landed, digs, found = new_game(app, True), 0, 0
    for partner, room, how in SEARCHES[part]:
        def enter(place):
            state = bytearray(landed)
            state[4:6], state[0x78:0x7E] = b'\xFE\xFF', pack('<3H', room, 7 if place else 3, 2)
            state[0x80:0x84], state[0x1124:0x1126] = b'A\0\0\0', pack('<H', partner)
            if how == 'full':
                state[0x12E8:0x12E8 + 4 * 99] = pack('<HBB', 1, 50, 0) * 99
            if place:
                state[0x68:0x78] = b'\xFF' * 16  # everything dug up, which entering forgets
                state[0x84:0x90], state[0x7A:0x7C] = pack('<3i', *place), pack('<H', 14)
            (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
            machine.begin(bytes(state))
            app.done(native.gameOpenField())
            native.gameCommands(app.sent, len(app.sent))
        enter(None)
        field = machine.word(FIELD)
        items = [unpack('<3i', machine.get(machine.word(field + 0x28) + 20 * i, 12)) for i in range(machine.word(field + 0x83C) & 0xFFFF)]
        enter((items[0][0], 40960 * 3, items[0][2] + 4096))
        field, search = machine.word(FIELD), None
        pen, tapped = None, False
        for frame in range(frames):
            keys = 0x100 if how != 'pen' and 30 <= frame < 100 else 0
            pressed = False
            if how == 'pen':
                pen = (128, 96) if 30 <= frame < 100 else None
                pressed = frame == 30
            elif how != 'R':
                pen = None
                if frame >= 80 and not tapped and machine.word(field + 0x4824):
                    pen = marked(machine, field, len(items))
                    pressed = tapped = pen is not None
            x, y = pen or (-1, -1)
            machine.write(TOUCH, pack('<I', 1)), machine.write(TOUCH + 0x14, pack('<2I', pen is not None, not pressed))
            machine.write(TOUCH + 0x2C, pack('<2i', x, y))
            machine.frame(keys)
            running = app.done(native.gameFrame(pressed, 0, pen is not None, x, y, keys, 0))
            assert running == (not machine.left), (partner, how, frame, running, machine.left)
            found += machine.word(field + 0x4824) != 0
            if not running:
                app.check_sounds(machine, 'the end')
                ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), machine.get(SAVE, STATE)
                wrong = [hex(i) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
                assert not wrong, (partner, how, 'state', wrong[:20])
                digs += 1
                break
            app.check_commands(machine, partner, how, frame)
            if frame % 8 == 0:
                check_display(app, machine, partner, how, frame)
        assert (how == 'tap') == (not running) and tapped == (how in ('tap', 'full')), (partner, how, running, tapped)
    print(f'Field: {len(SEARCHES[part])} searches match, with something found in {found} frames and {digs} digs')


def compare_field_random_numbers(rom, native):
    """Without the switch for tests, the random numbers go on from room to room as in the original, where only the
    power-on routine (02007B0C) sets them."""
    app = Compared(rom, native)
    landed = bytearray(new_game(app, True))
    landed[4:6], landed[0x78:0x7E] = b'\xFE\xFF', pack('<3H', 0x2200, 3, 2)
    seeds = (c.c_uint8 * 8)()

    def numbers():
        app.done(native.gameMemory(0x02075070, 8, seeds))
        return bytes(seeds)

    def enter():
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = landed
        app.done(native.gameOpenField())
        native.gameCommands(app.sent, len(app.sent))
        return numbers()

    assert enter() == enter()
    native.gameRepeat(0)
    seen = {enter() for _ in range(8)}
    assert len(seen) == 8, len(seen)
    print('Field: the random numbers go on through 8 rooms')


def marked(machine, field, count):
    """Where the first thing that was found shows on the screen: +0x71C and +0x8A8 of the search (020A86C4)"""
    search = machine.search
    for i in range(count):
        if unpack('<H', machine.get(machine.word(search + 0x4F0 + 4 * i), 2))[0]:
            return tuple(c.c_int(machine.word(search + at + 4 * i)).value for at in (0x71C, 0x8A8))


def shown(at, data):
    """Sprites below the screen keep places and pictures from earlier frames. Only the ones on show count."""
    if at != 0x07000000:
        return data
    table = bytearray(data)
    for i in range(0, len(table), 8):
        if table[i:i + 2] == b'\xC0\x01':
            table[i + 2:i + 6] = bytes(4)
    return bytes(table)


def check_display(app, machine, *where, space=True):
    for at, size in (*SPACES, *TEXTURE_SPACES):
        app.done(app.native.gameMemory(at, size, app.buffer))
        mine, theirs = shown(at, bytes(memoryview(app.buffer)[:size])), shown(at, machine.get(at, size))
        if mine != theirs:
            wrong = [i for i in range(size) if mine[i] != theirs[i]]
            raise AssertionError((*where, len(wrong), [(hex(at + i), mine[i], theirs[i]) for i in wrong[:12]], hex(at + wrong[-1])))
    if space:
        mine = (c.c_uint32 * 37)()
        app.native.gameSpace(mine)
        assert list(mine) == machine.space(), (*where, 'space', list(map(hex, mine)), list(map(hex, machine.space())))
    for second in range(2):
        app.native.gameRegisters(second, app.registers)
        theirs = machine.display(second)
        assert list(app.registers) == theirs, (*where, second, list(map(hex, app.registers)), list(map(hex, theirs)))
