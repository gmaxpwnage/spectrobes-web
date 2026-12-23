"""Overlay 4, 020959CC and 02095C50: a battle in the field. The original scene runs with the cartridge's files and the app beside
it, with the same keys. After each frame the settings of the 3D and all its commands are the same, and so are the fighters."""
import ctypes as c
from struct import pack

import map_scene_reference as field
from map_scene_reference import FieldMachine, new_game
from excavation_scene_reference import Matrices
from scene_harness import SAVE, Compared, Machine

START, FRAME, BLANK = 0x020959CC, 0x02095C50, 0x02096E98
STATE = 0x1C64


class BattleMachine(FieldMachine):
    START, FRAME, OVERLAY = START, FRAME, 4

    def __init__(self, rom):
        prepare, install, machine = Machine.__init__, FieldMachine.install, self
        self.at = 0, 0, 0  # the pen

        def with_stubs(self):
            for own in 0x02095968, 0x02010B1C:
                self.stubs.pop(own, None)
            # the sound, and the set-up of the pen by the other processor
            self.stubs.update({**dict.fromkeys((0x020418B4, 0x02037F8C, 0x02037EB0, 0x02037D80, 0x02037E00, 0x0204835C, 0x020482B0, 0x02048168), lambda: 0),
                               0x0203BDEC: self.read_directions, 0x020075EC: lambda routine, on: setattr(self, 'refresh', routine) or 0 if on and routine else 0, 0x0201D674: lambda to: self.put(to, pack('<4H', *self.at, 0))})
            self.stubs.update(self.more_stubs())
            install(self)
        Machine.__init__ = lambda self, rom, overlay: prepare(self, rom, self.OVERLAY if self is machine else overlay)
        FieldMachine.install = with_stubs
        try:
            super().__init__(rom)
        finally:
            Machine.__init__, FieldMachine.install = prepare, install

    def more_stubs(self):
        return {}

    def clean(self):
        super().clean()
        self.write(0x02089BC8, pack('<I', self.argument))
        self.commands, self.refresh = Matrices(), BLANK

    def keys(self, keys):
        """The registers of the keys: a bit is off while its key is held. X and Y come from the other processor."""
        self.put(0x04000130, pack('<H', 0x3FF & ~keys)), self.put(0x027FFFA8, pack('<H', 0x2C00 & ~keys))

    argument = 0  # of the scene; 2 after an Ultimate

    def begin(self, state):
        self.keys(0)
        self.clock = 0
        start, field.START = field.START, self.START
        try:
            super().begin(state)
        finally:
            field.START = start

    def frame(self, keys=0):
        self.keys(keys)
        self.write(0x02084558, pack('<I', self.clock))  # the screen's frames; the app counts them from the start of the battle
        self.clock += 2
        start, field.FRAME = field.FRAME, self.FRAME
        try:
            super().frame(keys, 0)
        finally:
            field.FRAME = start

    def blank(self):
        if self.OVERLAY == 4:
            self.write(self.work + 0x6E4, pack('<I', 1))  # the second of the two blanks
        super().blank()

    def read_directions(self, to):
        self.put(to, pack('<9i', *self.commands.directions()))
        return 0

    def settle(self):
        """0202C778 loads the nine numbers of a direction matrix as twelve. The last three are leftovers of its stack, which the
        matrix for places replaces at once."""
        done = self.commands.done = [c for c in self.commands.done if c[0]]
        for i in range(len(done) - 2):
            if (done[i][0], done[i + 1], done[i + 2][0]) == (0x17, (0x10, (1,)), 0x17):
                done[i] = 0x17, done[i][1][:9] + (0, 0, 0)

    @property
    def step(self):
        return self.call(0x02010B48)


def state_for(base, group, formation, enemies, partners=((101, 600), (102, 600)), gear=(1, 12, 21, 34, 55, 67), hp=900):
    state = bytearray(base)
    state[0x15FC:0x1600], state[0x1574:0x157A] = pack('<2H', hp, hp), bytes(gear)
    for i in range(6):
        species, health = partners[i] if i < len(partners) else (0, 0)
        record = bytearray(64)
        record[:16] = pack('<8H', species, health, 600, 5, 200, 7, 180, 9)
        record[16:19], record[32:46] = bytes((i % 3, 5, 2 * (i % 3))), pack('<7H', 11, 12, 13, 0xFFFF, 0, 0, 0)
        state[0x1164 + 64 * i:0x11A4 + 64 * i] = record
    for i in range(7):
        state[0x1080 + 4 * i:0x1082 + 4 * i] = pack('<H', enemies[i] if i < len(enemies) else 0)
    state[0x109C:0x10A0], state[0x10A4:0x10A6], state[0x10A8:0x10AC] = pack("<2H", group, formation), bytes(2), bytes(4)
    return bytes(state)


UP, DOWN, LEFT, RIGHT, A, B, X, Y, L, R = 64, 128, 32, 16, 1, 2, 1024, 2048, 512, 256
# The room's group, the formation, the enemies, the keys with their frames, and what the team has
def beat(key, count):
    return [(key, 3), (0, 27)] * count


FIGHTS = {
    'nobody moves': (0, 0, (1, 1, 1), [(0, 300)], {}),
    'walking and commands': (0, 0, (1, 2, 1), [(0, 90), (UP, 30), (UP | RIGHT, 20), (A, 3), (0, 30), (L, 3), (0, 40), (R, 3), (0, 40), (LEFT, 20), (B, 3), (0, 40), (DOWN, 20), (Y, 3), (0, 60)], {}),
    'partners attack': (0, 0, (1, 1, 1), [(0, 124)] + [(L, 4), (0, 30), (R, 4), (0, 30)] * 4, {}),
    'all commands': (9, 0, (5, 6, 7), [(0, 124), (L | R, 60), (0, 60), (L, 3), (0, 50), (R, 3), (0, 50), (L | 4, 60)], dict(partners=((210, 600), (118, 600)))),
    'nobody helps': (5, 3, (20, 21, 22), [(0, 124), (UP, 60)] + beat(A, 8), dict(partners=(), hp=40)),
    'a boss': (17, 0, (33, 0, 0), [(0, 124), (L | R, 40), (0, 40)] + beat(A, 8), dict(partners=((112, 600), (110, 600)))),
    'a sword': (3, 1, (10, 12, 0), [(0, 124), (UP, 80)] + beat(A, 8), dict(gear=(3, 13, 24, 35, 56, 68), partners=((103, 500), (204, 400)))),
    'to the end': (9, 0, (20, 21, 22), [(0, 900)], dict(hp=12)),
    'a victory': (0, 0, (1, 1, 0), [(0, 124)] + [(L, 4), (0, 30), (R, 4), (0, 30)] * 20, {}),
    'a protected boss': (21, 4, (501, 502, 503), [(0, 124), (UP, 60)] + beat(A, 6), {}),
    'a course goes on': (7, 0, (1, 1, 0), [(0, 124)] + [(L, 4), (0, 30), (R, 4), (0, 30)] * 20, {}),
    'a course is lost': (11, 0, (20, 21, 22), [(0, 900)], dict(hp=12)),
}


def kept(app, machine, name, course=False):
    """02096C58: what the end of a battle leaves in the state for the field, or for the scene of a victory. 02096D20 is for a course."""
    native = app.native
    machine.call(0x02096D20 if course else 0x02096C58, machine.work, count=30000000)
    app.done(native.gameNext())
    ours = bytes((c.c_uint8 * STATE).from_address(native.gameState()))
    theirs = machine.get(SAVE, STATE)
    parts = {'health': (0x15FC, 2), 'team': (0x1164, 6 * 64), 'items': (0x1554, 35), 'item in use': (0x1579, 1), 'sides': (0x10CC, 4), 'won': (0x10E4, 2)}
    won = theirs[0x10E4]
    if course:
        parts['clock'] = 0x10D4, 4
        parts.update({(side, 'damage'): (0x990 + 888 * side + 860, 8) for side in range(2)})
    for side in range(2 if won or course else 0):
        record = 0x990 + 888 * side
        parts[side, 'item used'] = record + 0x312, 2
        for place in range(3):
            at = record + 112 * place
            parts[side, place, 'category'], parts[side, place] = (at + 36, 2), (at + 44, 8)
        mine, last = (int.from_bytes(state[record + 0x358:record + 0x35C], 'little') for state in (ours, theirs))
        assert mine == (last and last - SAVE), (name, side, 'the last one to fall', hex(mine), hex(last))
    for part, (at, size) in parts.items():
        assert ours[at:at + size] == theirs[at:at + size], (name, part, ours[at:at + size].hex(), theirs[at:at + size].hex())


def compare_battle_scene(rom, native, part=slice(None), whole=True):
    app, machine = Compared(rom, native), BattleMachine(rom)
    base = new_game(app, True)
    native.gameState.restype = c.c_void_p
    for name, (group, formation, enemies, keys, team) in list(FIGHTS.items())[part]:
        state, count, course = bytearray(state_for(base, group, formation, enemies, **team)), 0, name.startswith('a course')
        state[0x10AA], state[0x1B70:0x1B7D] = course, bytes((2, 4, 1, 2, *bytes(8), 1)) if course else state[0x1B70:0x1B7D]
        state = bytes(state)
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state[:STATE]
        app.done(native.gameOpenBattle(int(course)))
        machine.START = 0x02095968 if course else START
        machine.begin(state)
        native.gameCommands(app.sent, len(app.sent))
        first = machine.step

        def check():
            if whole:
                app.check(machine, name, count, textures=True)
            machine.settle()
            app.check_commands(machine, name, count)
            space = (c.c_uint32 * 37)()
            native.gameSpace(space)
            assert list(space) == machine.space(), (name, count, list(map(hex, space)), list(map(hex, machine.space())))
        going = True
        for held in (held for held, frames in keys for _ in range(frames)):
            going = [app.done(native.gameFrame(0, 0, 0, 0, 0, held, 0)) for _ in range(2)][-1]
            machine.frame(held)
            count += 1
            assert going == (machine.step == first), (name, count, going, machine.step)
            if not going:
                kept(app, machine, name, course)
                break
            check()
        print(f'  {name}: {count} frames match' + ('' if going else ', to the end'), flush=True)


INTERRUPTED = {
    'the leader alone': (0, 0, (1, 2, 1), [(0, 125), (A, 500), (0, 3), (Y, 1), (0, 1), (X, 1), (0, 200)], {}, 0x100),
    'both partners': (0, 0, (1, 2, 1), [(0, 125), (A, 500), (0, 3), (Y, 1), (0, 1), (L | R, 3), (0, 200)], dict(partners=((101, 600), (210, 600))), 0x200),
}


def compare_interrupted_battle(rom, native, part=slice(None), after=200):
    """A battle up to an Ultimate, what it leaves for that scene, and how it goes on"""
    app, machine = Compared(rom, native), BattleMachine(rom)
    base = new_game(app, True)
    native.gameState.restype = c.c_void_p
    ours = lambda: bytes((c.c_uint8 * STATE).from_address(native.gameState()))

    def same(name, count):
        machine.settle()
        app.check(machine, name, count, textures=True)
        app.check_commands(machine, name, count)
    for name, (group, formation, enemies, keys, team, kind) in list(INTERRUPTED.items())[part]:
        state = state_for(base, group, formation, enemies, **team)
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state[:STATE]
        app.done(native.gameOpenBattle(0))
        machine.argument = 0
        machine.begin(state)
        native.gameCommands(app.sent, len(app.sent))
        first, count = machine.step, 0
        for held in (held for held, frames in keys for _ in range(frames)):
            going = [app.done(native.gameFrame(0, 0, 0, 0, 0, held, 0)) for _ in range(2)][-1]
            machine.frame(held)
            count += 1
            assert going == (machine.step == first), (name, count, going, machine.step)
            if not going:
                break
            same(name, count)
        assert not going, (name, 'no Ultimate')
        machine.left = None
        machine.call(0x02096C58, machine.work, count=30000000)
        assert machine.left == 0x0207468C, (name, machine.left)
        app.done(native.gameNext())
        mine, theirs = ours(), machine.get(SAVE, STATE)
        assert theirs[0x10DF] == kind >> 8, (name, theirs[0x10DE:0x10E0])
        compared = [(0x10A8, 0x10AC), (0x10B0, 0x10B4), (0x10CC, 0x10E0), (0x15FC, 0x1600), (0x1164, 0x1164 + 6 * 64), (0x1574, 0x157A)]
        for side in range(2):
            record = 0x990 + 888 * side
            compared += [(record + 112 * i + 36, record + 112 * i + 112) for i in range(7)]
            compared += [(record + a, record + b) for a, b in ((784, 800), (802, 804), (810, 812), (814, 816), (818, 820), (860, 868))]
        wrong = [(hex(i), mine[i], theirs[i]) for a, b in compared for i in range(a, b) if mine[i] != theirs[i]]
        assert not wrong, (name, 'left', wrong)
        while app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0)):
            pass
        app.done(native.gameNext())
        machine.argument = 2
        machine.begin(theirs)
        native.gameCommands(app.sent, len(app.sent))
        for again in range(after):
            held = A if again % 40 == 20 else UP if again % 60 > 40 else 0
            going = [app.done(native.gameFrame(0, 0, 0, 0, 0, held, 0)) for _ in range(2)][-1]
            machine.frame(held)
            assert going == (machine.step == first), (name, 'again', again, going, machine.step)
            if not going:
                kept(app, machine, name)
                break
            same(name + ', again', again)
        print(f'  {name}: {count} frames match, and {again + 1} after the Ultimate', flush=True)
