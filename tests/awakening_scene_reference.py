"""Overlay 5, 020A231C and 020A1CE4: the awakening of a fossil. The original scene runs with the cartridge's files and the app
beside it, with the same pen, keys and voice. After each frame both screens, the 3D settings and its commands are the same,
and at the end the state of the game too."""
import ctypes as c
import random
from struct import iter_unpack, pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R1, UC_ARM_REG_R4

import map_scene_reference as field
from excavation_scene_reference import STATE, ExcavationMachine
from map_scene_reference import new_game
from scene_harness import SAVE, TEXTURES, Compared, speak

START, FRAME = 0x020A231C, 0x020A1CE4
SAMPLES = 0x020BC840  # 128 samples of the microphone
LEVEL = 0x3310  # in the memory of the scene: the meter, up to 192
BOXES, NOTHING = 0x021F0000, 0x021F8000
SLOTS = 0x02089CF0
PAD = 0x02089B70  # the buttons as 0201D9A8 leaves them
EMPTY = (bytes(32) + b'\xff\xff' + bytes(30)) * 256  # the storage with blank records


class AwakeningMachine(ExcavationMachine):
    def install(self):
        for sound in 0x02033774, 0x020336E8, 0x020336D0, 0x020AF178, 0x020AF210:
            self.stubs[sound] = lambda: 0
        self.stubs[0x020AF194] = lambda: self.put(SAMPLES, bytes(256)) or 0
        send = self.stubs[0x02006424]

        def send_sheet(channel, to, a, n):
            """The naming screen sends more than some of its sheets hold. Nothing shows the rest: zeros here."""
            size = self.taken.get(a, n) if n in (4096, 12288) else n
            send(channel, to, a, min(size, n))
            if size < n:
                send(channel, to + size, NOTHING, n - size)
        self.stubs[0x02006424] = send_sheet
        super().install()
        # 0201FBD0 gives out memory as it is. The scene shows some of it: colors that a file leaves out, pictures of empty places.
        self.wanted, self.taken = 0, {}
        self.arm.hook_add(UC_HOOK_CODE, lambda uc, *a: setattr(self, 'wanted', uc.reg_read(UC_ARM_REG_R1)), begin=0x0201FBD0, end=0x0201FBD0)
        self.arm.hook_add(UC_HOOK_CODE, lambda *a: self.clear_taken(), begin=0x0201FC84, end=0x0201FC84)
        self.arm.hook_add(UC_HOOK_CODE, lambda *a: self.clear_copies(), begin=0x0201E778, end=0x0201E778)  # those of 0201E56C

    def clear_copies(self):
        for slot in range(22):
            at, size = self.long(SLOTS + 28 * slot + 8), self.long(SLOTS + 28 * slot + 12)
            if at:
                self.put(at, bytes(size))

    def clear_taken(self):
        at = self.arm.reg_read(UC_ARM_REG_R4)
        if at:
            self.put(at, bytes(self.wanted))
            self.taken[at] = self.wanted

    def forget_places(self):
        """Blended normals go out with old stack values as their place, which the next matrix replaces, see render_reference."""
        done = self.commands.done
        for i, (a, b, d) in enumerate(zip(done, done[1:], done[2:])):
            if a[0] == d[0] == 0x17 and b == (0x10, (1,)):
                done[i] = 0x17, (*a[1][:9], 0, 0, 0)

    def begin(self, state, boxes=EMPTY):
        start, frame = field.START, field.FRAME
        field.START, field.FRAME = START, FRAME
        write = self.write

        def with_boxes(at, data):  # begin() clears the memory before it writes the state
            write(at, data)
            if at == SAVE and len(data) > 4:
                write(BOXES, boxes)
        self.write = with_boxes
        try:
            field.FieldMachine.begin(self, state)
        finally:
            field.START, field.FRAME = start, frame
            self.write = write
        self.pens = [(0, 0), (0, 0)]

    def frame(self, keys=0, new=0):
        self.write(PAD + 10, pack('<3H', keys, 0, new))
        frame = field.FRAME
        field.FRAME = FRAME
        try:
            field.FieldMachine.frame(self, keys, new)
        finally:
            field.FRAME = frame

    def blank(self):  # without the soil of an excavation
        # 0200685C ends the transfer of textures with 0203AD54, which turns them on: the set-up of this scene has them off
        if any(TEXTURES <= to < TEXTURES + 0x80000 for _, to, _ in self.queue):
            self.put(0x04000060, pack('<H', self.half(0x04000060) | 1))
        field.FieldMachine.blank(self)


def state_for(base, fossils, both=False, successes=0):
    """The first places of the list hold (number of the fossil, value, flags)."""
    state = bytearray(base)
    state[0x12E8:0x12E8 + 4 * 99] = bytes(4 * 99)
    for i, fossil in fossils.items():
        state[0x12E8 + 4 * i:0x12EC + 4 * i] = pack('<H2B', *fossil)
    state[0x58], state[0x10F7] = both is not None, successes
    for flag, on in ((626, 1), (BOTH, both)):
        place, bit = 8 + flag // 8, 1 << flag % 8
        state[place] = state[place] & ~bit | bit * bool(on)
    return state


class Pair:
    """An awakening in the original and in the app"""
    def __init__(self, app, machine, state, boxes=EMPTY, ear=None):
        self.ear = ear  # random numbers for the voice, if there is a real microphone
        self.app, self.machine, self.native = app, machine, app.native
        self.at, self.count, self.loudness = None, 0, 0
        self.native.gameState.restype = self.native.gameBoxes.restype = c.c_void_p
        (c.c_uint8 * STATE).from_address(self.native.gameState())[:] = bytes(state[:STATE])
        c.memmove(self.native.gameBoxes(), boxes, len(boxes))
        app.done(self.native.gameOpenAwakening())
        machine.begin(bytes(state), boxes)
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

    def frame(self, pen=None, keys=0, new=0, blow=False, voice=None):
        """False once the scene is over"""
        machine, before = self.machine, self.at
        pressed, released = pen is not None and before is None, pen is None and before is not None
        machine.pen(pen, before, pressed, released)
        self.loudness = min(max(self.loudness + (96 if blow else -160), 0), 5119)
        machine.write(SAMPLES, pack('<h', self.loudness and 1024 + self.loudness) * 128)
        if self.ear:
            machine.write(SAMPLES, pack('<128h', *speak(self.native, self.ear, voice or 0, 1)))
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
            ours, theirs = bytes((c.c_uint8 * len(EMPTY)).from_address(self.native.gameBoxes())), machine.get(BOXES, len(EMPTY))
            wrong = [(hex(i), ours[i], theirs[i]) for i in range(len(EMPTY)) if ours[i] != theirs[i]]
            assert not wrong, ('storage', wrong[:20])
        return going


BOTH = 329  # the flag that opens the second way to call
RIGHT, LEFT, BACK = (dict(keys=key, new=key) for key in (0x10, 0x20, 2))
EXIT, TALK, SUSTAIN, TIMED = (238, 18), (128, 170), (12, 168), (46, 168)
# The keys of the naming screen: 12 bytes each, with their place and size first
LETTERS, PUNCTUATION, SYMBOLS, EXTRA, CONTROLS, FEWER, PAGES = (0x020B9258, 0x020B9168, 0x020B9858, 0x020B9AD4, 0x020B8AD0, 0x020B83BC, 0x020B8B00)
LETTER_GLYPHS, WORDS = 0x020B8D98, 0x7C6
ACCEPT, ERASE, SHIFT, CAPITALS = ((CONTROLS, i) for i in range(4))
A, UP, DOWN, NEXT = (dict(keys=key, new=key) for key in (1, 0x40, 0x80, 0x800))
NAME = ['named', 40]
WAKE = [('drag', (128, 120), (128, 60)), 330]


def refused_name(rom, letters):
    """The first name of small letters in the game's own list that fits"""
    begin, end = unpack_from('<2I', rom.loadArm9().sections[0].data, 0x5F8B8 + 4 * WORDS)
    word = []
    for glyph, in iter_unpack('<H', rom.getFileByName('PackData/_out_US.pck')[begin:end]):
        if glyph < 0xFFFE:
            word.append(glyph)
        elif 0 < len(word) <= 6 and set(word) <= set(letters):
            return word
        else:
            word = []
    raise ValueError('no such name')


KEYS = LETTERS, PUNCTUATION, SYMBOLS, EXTRA, CONTROLS, FEWER, PAGES


def play(acts, machine):
    """What the player does in each frame: waits, taps a place, presses a key, drags, or calls so loudly for some time."""
    for act in acts:
        if isinstance(act, int):
            yield from [{}] * act
        elif act == 'named':
            while machine.step != 3:
                yield {}
        elif act == 'refused':  # erases the name and writes one that the game does not accept
            for _ in range(6):
                yield from play([(CONTROLS, 1)], machine)
            glyphs = unpack('<26H', machine.get(LETTER_GLYPHS, 52))
            yield from play([(LETTERS, glyphs.index(glyph)) for glyph in refused_name(machine.rom, glyphs)], machine)
        elif isinstance(act, dict):
            yield act
            yield from [{}] * 3
        elif act[0] in KEYS:
            x, y, width, height = unpack('<4h', machine.get(act[0] + 12 * act[1], 8))
            yield from [dict(pen=(x + width // 2, y + height // 2))] * 2 + [{}] * 2
        elif act[0] == 'hold':
            yield from [dict(keys=act[1]['keys'])] * act[2]
        elif act[0] == 'call':
            for _ in range(act[1]):
                yield dict(blow=machine.half(machine.work + LEVEL) // 12 < act[2])
        elif act[0] == 'speak':  # as a real microphone hears it, at the second gain
            yield from [dict(voice=act[2])] * act[1]
        elif act[0] == 'drag':
            (x, y), (u, v) = act[1:]
            yield from [dict(pen=(x + (u - x) * i // 12, y + (v - y) * i // 12)) for i in range(13)] + [{}]
        else:
            yield from [dict(pen=act)] * 3 + [{}] * 3


# The fossils, whether both ways to call are open, how many have woken up, what the player does
SOME = {0: (501, 80, 0), 1: (502, 60, 0), 2: (510, 97, 1), 5: (503, 40, 0), 98: (521, 99, 0)}
PLAYS = {
    'through the list': (SOME, False, 0, [45, RIGHT, 30, LEFT, 30, LEFT, 30, (30, 120), 40, (210, 120), 40, ('hold', RIGHT, 40), 30,
                                          (150, 170), 30, ('drag', (40, 184), (150, 184)), 80, BACK, 90]),
    'called, and back': (SOME, False, 0, [45, *WAKE, 90, TALK, ('call', 40, 9), TALK, 30, EXIT, 150, RIGHT, 40, EXIT, 90]),
    'woken up': (SOME, False, 0, [45, *WAKE, 90, TALK, ('call', 30, 9), ('call', 160, 4), *NAME, (CONTROLS, 1), (LETTERS, 3), (LETTERS, 20), 40, A, 10, ACCEPT, 200, RIGHT, 40, EXIT, 90]),
    'one with a custom part': ({0: (510, 97, 5)}, False, 2, [45, *WAKE, TALK, ('call', 170, 14), 700, (100, 100), *NAME, *[ERASE] * 7, ACCEPT, 20,
                                                             (PUNCTUATION, 17), (PAGES, 2), (SYMBOLS, 7), (SYMBOLS, 40), (FEWER, 1), (PAGES, 3), (EXTRA, 12), NEXT,
                                                             (EXTRA, 30), NEXT, *[key for key in (RIGHT, DOWN, LEFT, UP) for _ in range(7)], A, DOWN, A, BACK,
                                                             ('hold', RIGHT, 20), (PAGES, 1), (100, 180), ACCEPT, 200, BACK, 90]),
    'by its color': ({0: (503, 97, 0)}, True, 3, [45, *WAKE, 20, SUSTAIN, 40, TALK, ('call', 60, 14), 20, TALK, 30, TIMED, 40, SUSTAIN, 40, TALK,
                                                  ('call', 40, 3), ('call', 270, 8), *NAME, *[BACK] * 6, *[UP, RIGHT] * 6, A, *[DOWN, LEFT] * 6, A, ACCEPT, 200, BACK, 90]),
    'too quiet, then in another color': ({0: (504, 97, 3)}, True, 3, [45, *WAKE, 20, SUSTAIN, 40, TALK, 320, TALK, ('call', 310, 14), 760, (100, 100), *NAME,
                                          (LETTERS, 5), ERASE, 'refused', ACCEPT, 60, (100, 100), 30, ACCEPT, 30, A, 20, ERASE, SHIFT, (LETTERS, 9), (LETTERS, 1), CAPITALS,
                                          (LETTERS, 22), (PUNCTUATION, 4), CAPITALS, 20, ACCEPT, 200, BACK, 90]),
    'only one mark': ({0: (522, 97, 0)}, True, 0, [45, *WAKE, 70, SUSTAIN, 40, TIMED, 40, TALK, ('call', 100, 17), 10, BACK, TALK, 30, BACK, 150, BACK, 90]),
    'no fossils': ({}, False, 0, [100, ('drag', (128, 120), (128, 60)), 30, RIGHT, 40, BACK, 90]),
    'the storage is full': (SOME, False, 0, [70, RIGHT, 40, EXIT, 90], bytes(64 * 256)),
    'not yet': (SOME, None, 0, [50, BACK, 60, BACK, 90]),
    'with a real voice': (SOME, False, 0, [45, *WAKE, 90, TALK, ('speak', 30, 1800), ('speak', 30, 900), 20, ('speak', 20, 9000), ('speak', 160, 1300), 60]),
}


def compare_awakening_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), AwakeningMachine(rom)
    base = new_game(app, True)
    for name, (fossils, both, successes, acts, *boxes) in list(PLAYS.items())[part]:
        pair = None
        try:
            state = state_for(base, fossils, both, successes)
            ear = random.Random(5) if name == 'with a real voice' else None
            state[0x1594] = ear is not None
            pair = Pair(app, machine, state, *boxes, ear=ear)
            for do in play(acts, machine):
                if not pair.frame(**do):
                    break
        except AssertionError as problem:
            raise AssertionError(name, pair and pair.count, *problem.args) from None
        print(f'  {name}: {pair.count} frames match, step {machine.step}', 'and out' * (machine.left is not None), flush=True)
    native.gameEar(0)
