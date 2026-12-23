"""Overlay 5, 020958E8 and 020958A8: an excavation as a whole. The original scene runs with the cartridge's files and the app
beside it, with the same pen and keys. After each frame the colors, tiles, maps, sprites, textures and display registers are
the same, and so are the commands for the geometry engine. At the end the state of the game is the same."""
import ctypes as c
import math
import random
from struct import pack, unpack

import map_scene_reference as field
from map_scene_reference import TOUCH, FieldMachine, new_game
from scene_harness import PEN, SAVE, TEXTURES, Compared, MatrixUnit, Machine, speak


class Matrices(MatrixUnit):
    """With the matrix for directions, which reflections read back. It turns with the other one and has no scale or place."""
    def __init__(self):
        super().__init__()
        self.turn, self.turns = self.ONE, [self.ONE] * 32

    def matrix(self, op, v):
        if self.mode in (1, 2):
            top = self.top
            if op == 0x11:
                self.turns[top & 31] = self.turn
            elif op == 0x12:
                self.turn = self.turns[top - ((v[0] & 63 ^ 32) - 32) & 31]
            elif op == 0x13:
                self.turns[v[0] & 31] = self.turn
            elif op == 0x14:
                self.turn = self.turns[v[0] & 31]
            elif self.mode == 2 and op in (0x15, 0x16, 0x17):
                self.turn = self.ONE if op == 0x15 else self.wide(v, 4 if op == 0x16 else 3)
            elif self.mode == 2 and op in (0x18, 0x19, 0x1A):
                self.turn = self.product(self.wide(v, 4 if op == 0x18 else 3), self.turn)
        super().matrix(op, v)

    def wide(self, v, width):
        out = list(self.ONE)
        for i in range(3):
            out[4 * i:4 * i + 3] = v[width * i:width * i + 3]
        return out

    def directions(self):
        return [self.turn[4 * i + j] for i in range(3) for j in range(3)]


COUNT, COLORS, PLACES = 0x020BC760, 0x020BC764, 0x020BC774  # the pixels of the soil to change
SOUND = 0x020BC7C0  # 64 samples of the microphone
STATE = 0x1C64


class ExcavationMachine(FieldMachine):
    MICROPHONE = 0x020A1BDC, 0x020A1BC0  # in overlay 5

    def __init__(self, rom):
        machine_init, install = Machine.__init__, FieldMachine.install

        def with_overlay(machine, rom, overlay):
            machine_init(machine, rom, 5)

        def with_stubs(machine):
            for own in 0x02095968, 0x02010B1C:
                machine.stubs.pop(own, None)
            # the display is on, and the test itself fills what the microphone records
            machine.stubs.update(dict.fromkeys((0x020418B4, *machine.MICROPHONE), lambda: 0))
            later = machine.stubs[0x02006424]

            def place(channel, to, a, n):  # the solvent also goes to 0x06820000, see blank()
                later(channel, to - 0x20000 if channel == 0 and 0x06820000 <= to < 0x06860000 else to, a, n)
            machine.stubs[0x02006424] = place
            machine.stubs[0x0203BDEC] = machine.read_directions
            install(machine)

        Machine.__init__, FieldMachine.install = with_overlay, with_stubs
        try:
            super().__init__(rom)
        finally:
            Machine.__init__, FieldMachine.install = machine_init, install
        self.pens = [(0, 0), (0, 0)]

    def read_directions(self, to):
        self.put(to, pack('<9i', *self.commands.directions()))
        return 0

    def clean(self):
        super().clean()
        self.commands = Matrices()

    def begin(self, state):
        start, frame = field.START, field.FRAME
        field.START, field.FRAME = 0x020958E8, 0x020958A8
        try:
            super().begin(state)
        finally:
            field.START, field.FRAME = start, frame
        self.pens = [(0, 0), (0, 0)]

    def frame(self, keys=0, new=0):
        start = field.FRAME
        field.FRAME = 0x020958A8
        try:
            super().frame(keys, new)
        finally:
            field.FRAME = start

    def pen(self, at, before, pressed, released):
        self.pens = [at or (0, 0), self.pens[0]]
        held, was = at is not None, before is not None
        now, last = self.pens
        self.write(PEN + 2, pack('<4H', held | was << 1 | pressed << 2 | released << 3, held, was, pressed))
        self.write(PEN + 16, pack('<4H', *now, *last))
        self.write(PEN + 32, pack('<11H', *last, was, 0, *now, held, 0, pressed, released, 0))
        self.write(TOUCH, pack('<I', 1)), self.write(TOUCH + 0x14, pack('<2I', held, not pressed))
        self.write(TOUCH + 0x2C, pack('<2i', *(at or (-1, -1))))

    def blank(self):
        """02096A88 gives the processor the texture memory at 0x06820000 for a moment."""
        self.flush()  # what the set-up sent comes first
        count = self.half(COUNT)
        colors, places = self.get(self.long(COLORS), 2 * count), unpack(f'<{count}I', self.get(self.long(PLACES), 4 * count))
        for i, place in enumerate(places):
            if place >= 0x06820000:  # the light of tool 3 begins left of the field
                self.put(TEXTURES + place - 0x06820000, colors[2 * i:2 * i + 2])
        self.put(COUNT, pack('<H', 0))
        super().blank()

    @property
    def step(self):
        return self.call(0x02010B48)


def state_for(base, find, tools=(0, 1, 2), place=0x2200, owned=3, seen=6):
    state = bytearray(base)
    state[4:6], state[0x78:0x7E] = b'\xFE\xFF', pack('<3H', place, seen, 2)
    state[0x10EC:0x10EE], state[0x10F4:0x10F7] = pack('<H', find), bytes(tools)
    state[0x1554:0x1574] = bytes(max(n, owned) for n in state[0x1554:0x1574])
    return state


class Pair:
    """An excavation in the original and in the app"""
    def __init__(self, app, machine, state, ear=None):
        self.ear = ear  # random numbers for the sound, if there is a real microphone
        self.app, self.machine, self.native, self.at, self.count = app, machine, app.native, None, 0
        self.native.gameState.restype = c.c_void_p
        (c.c_uint8 * STATE).from_address(self.native.gameState())[:] = bytes(state[:STATE])
        app.done(self.native.gameOpenExcavation())
        machine.begin(bytes(state))
        self.native.gameCommands(app.sent, len(app.sent))
        self.check('start')

    def check(self, *where):
        app, machine = self.app, self.machine
        app.check(machine, *where, textures=True)
        app.check_commands(machine, *where)
        turn, space = (c.c_int * 6)(), (c.c_uint32 * 37)()
        self.native.gameTurned(turn), self.native.gameSpace(space)
        theirs = unpack('<4h2i', machine.get(0x04001030, 16))
        assert (*turn,) == theirs, (*where, 'turn', *turn, theirs)
        assert list(space) == machine.space(), (*where, 'space', list(map(hex, space)), list(map(hex, machine.space())))

    def frame(self, pen=None, keys=0, new=0, blow=False, voice=None):
        """False once the scene is over"""
        machine, before = self.machine, self.at
        pressed, released = pen is not None and before is None, pen is None and before is not None
        machine.pen(pen, before, pressed, released)
        machine.write(SOUND, (b'\xFF' if blow else b'\0') * 64)
        if self.ear:
            samples = speak(self.native, self.ear, voice or 0, 1)
            machine.write(SOUND, bytes((v >> 8) + 128 for v in samples[64:]))
        x, y = pen or before or (0, 0)
        going = self.app.done(self.native.gameFrame(pressed, released, pen is not None, x, y, keys | blow << 12, new))
        machine.frame(keys, new)
        assert going == (machine.left is None), (self.count, going, machine.left)
        self.at, self.count = pen, self.count + 1
        if going:
            self.check(self.count)
        else:
            self.app.check_sounds(machine, 'the end')
            ours, theirs = bytes((c.c_uint8 * STATE).from_address(self.native.gameState())), machine.get(SAVE, STATE)
            wrong = [(hex(i), ours[i], theirs[i]) for i in range(STATE) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
            assert not wrong, ('state', wrong[:20])
        return going


PANEL, FINISH, EXIT, NO, YES = (240, 10), (240, 155), (240, 182), (150, 125), (80, 125)  # where to tap
FIRST, SECOND, THIRD = (240, 40), (240, 80), (240, 120)
RIGHT, LEFT, ACCEPT, BACK = ({'keys': key, 'new': key} for key in (0x10, 0x20, 1, 2))


def place_of(tool):
    return 64 + 48 * (tool % 3), 44 + 40 * (tool // 3)


def play(pair, acts):
    """What the player does in each frame. First the rock breaks, with a tap every 14 frames.
    An act is a place to tap, a number of frames to wait, keys, or a tuple with a name."""
    machine = pair.machine
    yield from [{}] * 42
    while machine.step != 2:
        yield from [dict(pen=(110, 90))] * 3 + [{}] * 11
    for act in acts:
        if isinstance(act, int):
            yield from [{}] * act
        elif isinstance(act, dict):
            yield act
            yield from [dict(keys=act['keys'])] * 2 + [{}]
        elif act[0] == 'scan':
            yield from [dict(keys=0x100)] * act[1]
        elif act[0] == 'blow':
            yield from [dict(blow=True)] * act[1] + [{}] * 6
        elif act[0] == 'breathe':  # as a real microphone hears it, at the second gain
            yield from [dict(voice=act[2])] * act[1] + [{}] * 6
        elif act[0] == 'hold':
            yield from [dict(pen=act[1])] * act[2] + [{}] * 6
        elif act[0] == 'circle':
            for i in range(act[1]):
                yield dict(pen=(int(112 + (20 + i * .15) * math.cos(i / 9)), int(96 + (20 + i * .15) * math.sin(i / 9))))
            yield from [{}] * 6
        elif act[0] == 'drag':
            (x, y), (u, v) = act[1:]
            for i in range(-2, 10):
                yield dict(pen=(x + (u - x) * max(i, 0) // 9, y + (v - y) * max(i, 0) // 9))
            yield from [{}] * 6
        elif act[0] == 'clear':
            yield from clear(machine, *act[1:])
        else:
            yield from [dict(pen=act)] * 3 + [{}] * 8


def clear(machine, frames, goal=101):
    """Rubs where the most soil is left over the find, and lifts the pen before the pressure does damage."""
    work = machine.work
    mask = machine.get(machine.long(work + 0x1683C), 256 * 192)
    for _ in range(frames // 9):
        if machine.step != 2 or machine.half(work + 0x16912) >= goal:
            return
        soil = machine.get(work + 0xC03C, 224 * 192)
        for step in 3, 1:
            left = [(soil[224 * y + x] - mask[256 * y + x], x, y) for y in range(0, 192, step) for x in range(0, 224, step)
                    if 0 < mask[256 * y + x] < soil[224 * y + x]]
            if left:
                break
        else:
            return
        _, x, y = max(left)
        yield from [dict(pen=(min(223, max(0, x + (i % 3 - 1) * 2)), y)) for i in range(6)] + [{}] * 3


# What is found, the tools at hand, the room, what the player does, and how many frames at most
CIRCLE = 'circle', 60
PLAYS = (
    (501, (0, 1, 2), 0x2200, (('scan', 40), CIRCLE, SECOND, CIRCLE, ('scan', 12), 5, THIRD, CIRCLE, FIRST, ('circle', 300)), 800),
    (0x2000 | 503, (7, 8, 4), 0x3100, (CIRCLE, SECOND, CIRCLE, THIRD, CIRCLE, 160, ('hold', (110, 90), 60)), 500),
    (502, (1, 0, 6), 0x4100, (THIRD, CIRCLE, 30, ('hold', (60, 60), 30), FIRST, CIRCLE), 420),
    (504, (0, 1, 3), 0x5100, (CIRCLE, THIRD, ('hold', (110, 90), 40), 160, ACCEPT, 60, ACCEPT, 120), 600),
    (505, (0, 1, 5), 0x7100, (CIRCLE, THIRD, ('hold', (110, 90), 40), 300, ACCEPT, 60, ACCEPT, 120), 700),
    (506, (0, 1, 2), 0x2200, (CIRCLE, PANEL, 30, ('drag', place_of(5), SECOND), 10, ('drag', place_of(3), THIRD), 5,
                              ('drag', place_of(7), (100, 185)), place_of(1), 5, PANEL, 30, CIRCLE, SECOND, CIRCLE), 600),
    (507, (0, 1, 2), 0x2200, (CIRCLE, EXIT, 5, NO, 10, CIRCLE, EXIT, LEFT, RIGHT, BACK, 10, EXIT, YES, YES, 60), 500),
    (508, (0, 1, 2), 0x2200, (PANEL, 30, EXIT, 10, NO, 20, CIRCLE, BACK, LEFT, ACCEPT, 60), 500),
    (0xC000 | 39, (0, 1, 2), 0x2200, (CIRCLE, ('scan', 30), CIRCLE), 300),
    (0x4000 | 3, (8, 4, 7), 0x6200, (CIRCLE, SECOND, CIRCLE, THIRD, CIRCLE), 380),
    (0x4000 | 2, (5, 8, 3), 0x6100, (('hold', (110, 90), 40), 300, ACCEPT, 60, ACCEPT, 120), 600),
    (0x2800 | 501, (2, 1, 0), 0x2200, (('clear', 2600, 96), FINISH, 5, NO, 5, ('clear', 90), FINISH, YES, YES, 250, ACCEPT, 200, ACCEPT, 60), 3600),
    (501, (2, 1, 0), 0x2200, (('clear', 3000), 300, ACCEPT, 200, ACCEPT, 60), 3600),
    # into the microphone: first the crumbs fly away, then tool 7 works, too short a breath does nothing
    (501, (0, 7, 1), 0x2200, (CIRCLE, ('blow', 40), CIRCLE, ('blow', 3), SECOND, ('blow', 4), 10, ('blow', 90), 20, ('blow', 60), THIRD, CIRCLE,
                              ('blow', 30)), 700),
    (0x4000 | 1, (0, 1, 2), 0x2200, (('clear', 1700), 200, ACCEPT, 60), 2400),
    # the same through a real microphone: strong enough for the crumbs, only for tool 7, and for neither
    (501, (0, 7, 1), 0x2200, (CIRCLE, ('breathe', 40, 14000), CIRCLE, ('breathe', 40, 6000), SECOND, ('breathe', 90, 4000), 20, ('breathe', 60, 900), 20,
                              ('breathe', 60, 1100)), 700),
)


def compare_excavation(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), ExcavationMachine(rom)
    base, frames, over = new_game(app, True), 0, 0
    for find, tools, room, acts, limit in PLAYS[part]:
        try:
            state = state_for(base, find, tools, room)
            ear = random.Random(5) if any(act[0] == 'breathe' for act in acts if isinstance(act, tuple)) else None
            state[0x1594] = ear is not None
            pair = Pair(app, machine, state, ear)
            for do in play(pair, acts):
                if pair.count == limit or not pair.frame(**do):
                    break
        except AssertionError as problem:
            raise AssertionError(hex(find), tools, hex(room), pair.count, *problem.args) from None
        frames, over = frames + pair.count, over + (machine.left is not None)
    native.gameEar(0)
    print(f'Excavation: {len(PLAYS[part])} finds match in {frames} frames, {over} of them until the player is back')
