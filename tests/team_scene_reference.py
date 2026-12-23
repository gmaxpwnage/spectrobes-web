"""Overlay 8, 02096AA8 and 02095A84: the choice of the team in the lab. The original scene runs with the cartridge's files and
the app beside it, with the same pen and keys. After each frame both screens, the 3D settings and its commands are the same, and
at the end the stored Spectrobes and the state of the game too."""
import ctypes as c
from struct import pack

import map_scene_reference as field
from awakening_scene_reference import BOXES, PAD, AwakeningMachine
from excavation_scene_reference import STATE, FieldMachine
from map_scene_reference import new_game
from scene_harness import SAVE, Compared, Machine

START, FRAME, LEAVE = 0x02096AA8, 0x02095A84, 0x02095850
SIZE = 256 * 64
RUNNING, LAB = 0x02089BA4, 0x0207459C  # what the lab opens; the other visits begin in the start menu


class TeamMachine(AwakeningMachine):
    def __init__(self, rom):
        prepare = Machine.__init__
        machine = self

        def with_overlay(self, rom, overlay):
            prepare(self, rom, 8 if self is machine else overlay)
        Machine.__init__ = with_overlay
        try:
            super().__init__(rom)
        finally:
            Machine.__init__ = prepare


# What the player does: taps, drags from one place to another, keys, frames to wait
CHILDREN, GROWN, ARROW, DONE, UP, DOWN = (158, 8), (114, 8), (189, 8), (230, 10), (249, 72), (249, 188)
YES, NO = (80, 180), (150, 180)
CHILD = (68, 40)
PLACES = [(20, 25), (60, 25), (100, 44), (140, 44), (180, 44), (220, 44)]
LEFT, RIGHT, A, B, L = 32, 16, 1, 2, 512


def cell(column, row=0):
    return 24 + 48 * column, 94 + 48 * row


def frames(acts):
    for act in acts:
        if isinstance(act, int):
            yield from [{}] * act
        elif act[0] == 'key':
            yield from [dict(keys=act[1], new=act[1])] + [{}] * 2
        elif act[0] == 'drag':
            (x, y), (u, v) = act[1:3]
            keys = dict(keys=act[3]) if len(act) > 3 else {}
            yield from [dict(pen=(x + (u - x) * i // 14, y + (v - y) * i // 14), **keys) for i in range(15)] + [dict(pen=(u, v))] * 4 + [{}] * 4
        else:
            yield from [dict(pen=act)] * 2 + [{}] * 3


def stored(*records):
    """(place in the storage, species, health, level, flags, where it is, partner)"""
    boxes = bytearray((bytes(32) + b'\xff\xff' + bytes(30)) * 256)
    for i, (at, species, health, level, flags, where, partner) in enumerate(records):
        record = bytearray(64)
        record[:16] = pack('<8H', species, health, 60 + i, 5, 20 + i, 7, 110 + i, 9)
        record[16:20] = bytes((i % 3, level, flags, where))
        record[28:32] = pack('<2H', 1000 + i, partner)
        record[32:46] = pack('<7H', *(11 + (i + k) % 26 for k in range(6)), 0xFFFF)
        boxes[64 * at:64 * at + 64] = record
    return bytes(boxes)


FIRST = stored((0, 1, 50, 1, 1, 0, 0xFFFF), (1, 101, 50, 3, 0, 2, 0xFFFF))
MANY = stored((0, 1, 50, 1, 0, 1, 0xFFFF), (1, 101, 55, 12, 2, 2, 1002), (2, 102, 40, 100, 4, 3, 1001), (3, 201, 0, 7, 0, 4, 0xFFFF),
              *((4 + i, 103 + i, 0 if i == 5 else 30 + i, 10 + 3 * i, i % 8, 0, 0xFFFF) for i in range(20)),
              *((30 + i, 2 + i, 12 + i, 1 + i, i % 2, 0, 0xFFFF) for i in range(14)), (60, 110, 20, 5, 0, 9, 0xFFFF), (70, 301, 88, 50, 0, 7, 0xFFFF))
# The storage, whether a child is along, whether this is the first visit, and what the player does
PLAYS = {
    'the first visit': (FIRST, 0, 1, [60, (128, 120), 20, CHILDREN, 60, ('drag', cell(1), CHILD), 30, (100, 100), 20, ('drag', cell(1), CHILD), 30, GROWN, 60, DONE, 120]),
    'the team changes': (MANY, 1, 0, [60, ('drag', cell(1), PLACES[2]), 10, ('drag', PLACES[0], PLACES[5]), 10, ('drag', PLACES[1], cell(0)), 10,
                                      ('drag', cell(3), PLACES[0], L), 10, ('drag', cell(2, 1), cell(4)), 10, ('drag', PLACES[2], cell(0)), 20, ('key', B), 5, ('key', B), 120]),
    'the list scrolls': (MANY, 1, 0, [60, *[DOWN, 3] * 3, UP, 5, cell(4, 1), 10, ('drag', cell(1, 1), (30, 190)), 10, ('drag', (249, 90), (249, 180)), 10, ('drag', (249, 175), (249, 60)),
                                      10, ('drag', cell(2, 1), PLACES[3]), 10, ('drag', cell(0, 1), (120, 72)), 10, DONE, 120]),
    'the children': (MANY, 1, 0, [60, ARROW, 60, ('drag', cell(1), CHILD), 10, ('drag', CHILD, cell(0)), 20, (10, 10), 10, ('drag', CHILD, cell(3, 1)), 20, ('key', A), 10,
                                  ('drag', cell(2), CHILD, L), 10, ('drag', cell(4), cell(1)), DOWN, GROWN, 60, CHILDREN, 60, ARROW, 60, DONE, 120]),
    'nobody goes along': (MANY, 1, 0, [60, ('drag', PLACES[0], cell(0)), 10, ('drag', PLACES[1], cell(0)), 10, DONE, 10, ('key', LEFT), ('key', RIGHT), ('key', A), 20, DONE, 10, YES, 5, NO, 5,
                                       NO, 10, ('key', B), 10, YES, 3, YES, 120]),
}


class Pair:
    """The same visit in the original and in the app"""
    START, FRAME, LEAVE = START, FRAME, LEAVE
    ADDRESSES = range(0x1120, 0x1124)  # in the state

    def open(self):
        return self.native.gameOpenTeam()

    def __init__(self, app, machine, state, boxes):
        self.app, self.machine, self.native, self.at, self.count = app, machine, app.native, None, 0
        self.native.gameState.restype = self.native.gameBoxes.restype = c.c_void_p
        (c.c_uint8 * STATE).from_address(self.native.gameState())[:] = bytes(state[:STATE])
        c.memmove(self.native.gameBoxes(), boxes, SIZE)
        app.done(self.open())
        start, write = field.START, machine.write

        def with_boxes(at, data):  # begin() clears the memory before it writes the state
            write(at, data)
            if at == SAVE and len(data) > 4:
                write(BOXES, boxes)
                write(RUNNING, pack('<2I', LAB, LAB))
        field.START, machine.write = self.START, with_boxes
        try:
            FieldMachine.begin(machine, state)
        finally:
            field.START, machine.write = start, write
        machine.pens, self.first = [(0, 0), (0, 0)], machine.step
        self.native.gameCommands(app.sent, len(app.sent))
        self.check('start')

    def check(self, *where):
        app, machine = self.app, self.machine
        app.check(machine, *where, textures=True)
        machine.forget_places()
        app.check_commands(machine, *where)
        space = (c.c_uint32 * 37)()
        self.native.gameSpace(space)
        assert list(space) == machine.space(), (*where, 'space', list(map(hex, space)), list(map(hex, machine.space())))

    def frame(self, pen=None, keys=0, new=0):
        machine, before = self.machine, self.at
        pressed, released = pen is not None and before is None, pen is None and before is not None
        machine.pen(pen, before, pressed, released)
        x, y = pen or before or (0, 0)
        going = self.app.done(self.native.gameFrame(pressed, released, pen is not None, x, y, keys, new))
        machine.write(PAD + 10, pack('<3H', keys, 0, new))
        start, field.FRAME = field.FRAME, self.FRAME
        try:
            FieldMachine.frame(machine, keys, new)
        finally:
            field.FRAME = start
        assert going == (machine.step == self.first), (self.count, going, machine.step)
        self.at, self.count = pen, self.count + 1
        if going:
            self.check(self.count)
            return True
        machine.call(self.LEAVE, machine.work, count=30000000)
        assert machine.left is not None
        self.app.check_sounds(machine, 'the end')
        for name, ours, theirs, skip in (('state', self.native.gameState(), machine.get(SAVE, STATE), self.ADDRESSES),
                                         ('storage', self.native.gameBoxes(), machine.get(BOXES, SIZE), ())):
            mine = bytes((c.c_uint8 * len(theirs)).from_address(ours))
            wrong = [(hex(i), mine[i], theirs[i]) for i in range(len(theirs)) if mine[i] != theirs[i] and i not in skip]
            assert not wrong, (name, wrong[:20])
        return False


def compare_team_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), TeamMachine(rom)
    base = new_game(app, True)
    for name, (boxes, child, first, acts) in list(PLAYS.items())[part]:
        state, pair = bytearray(base), None
        state[0x58], state[0x10F7] = child, first
        try:
            pair = Pair(app, machine, bytes(state), boxes)
            for do in frames(acts):
                if not pair.frame(**do):
                    break
            else:
                raise AssertionError('still there')
        except AssertionError as problem:
            raise AssertionError(name, pair and pair.count, *problem.args) from None
        print(f'  {name}: {pair.count} frames match, and out', flush=True)
