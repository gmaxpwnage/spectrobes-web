"""Overlay 6, 020ABFDC and 020AC890: the menu of the ship's lab, from its set-up to the scene behind an entry."""
import ctypes as c
from struct import pack, unpack_from

from excavation_scene_reference import Matrices
from scene_harness import KEYS, MODELS, SAVE, Chip, Compared, Machine

TOUCH, LEAVING = 0x02075100, 0x020E0AD0
BOXES, STORED = 0x1120, 0x1124  # in the state: the storage in memory, and the team
KEPT = 0x021C0000  # where a scene before this one left the storage


class Lab(Machine):
    START, FRAME, LISTENS = 0x020ABFDC, 0x020AC890, 0x170

    def __init__(self, rom, overlay=6):
        super().__init__(rom, overlay)
        self.overlay, nothing = overlay, lambda: 0
        self.stubs.update(dict.fromkeys((0x0204A268, 0x020418B4, 0x020068A0, 0x02011080, 0x02011210, 0x02027630, 0x02027584,
                                          0x02040F50, 0x02006CDC, 0x02010B30), nothing))
        self.chip = Chip(self)
        if overlay == 6:
            self.stubs[0x02098348] = lambda *a: setattr(self, 'left', True) or 0
        self.stubs[0x0203BE34] = lambda to: self.put(to, pack('<16i', *self.commands.clip()))
        self.stubs[0x0203BDEC] = lambda to: self.put(to, pack('<9i', *self.commands.directions()))
        for address in MODELS:
            del self.stubs[address]
        self.install()

    def clean(self):
        super().clean()
        self.commands = Matrices()  # joints that are mixed read them back

    def start(self, state, boxes=None):
        self.clean()
        self.write(SAVE, state[:0x1C60] + b'\1')  # English; the pack with its texts follows
        self.write(SAVE + BOXES, pack('<I', KEPT if boxes else 0))
        if boxes:
            self.write(KEPT, boxes)
        self.load_fonts()
        self.write(TOUCH, pack('<I', 1) + bytes(0x28) + pack('<4i', *[-128] * 4))
        if self.overlay == 6:
            self.write(LEAVING, bytes(16))
        self.work = self.call(self.START, 0, count=30000000)
        self.blank()

    def frame(self, down, x, y, keys, new):
        self.write(TOUCH + 0x18, self.read(TOUCH + 0x14, 4)), self.write(TOUCH + 0x34, self.read(TOUCH + 0x2C, 8))
        self.write(TOUCH + 0x14, pack('<I', down))
        if down:
            self.write(TOUCH + 0x2C, pack('<2i', x, y))
        self.write(KEYS + 4, pack('<2H', keys, new))
        self.call(self.FRAME, self.work, count=30000000)
        self.blank()

    def listens(self):
        """020ACD94: the control task shows the text of an entry."""
        return self.word(self.work + 0x4B8 + self.LISTENS) == 1


A, B, RIGHT, LEFT = 1, 2, 16, 32


def tap(x, y):
    return [(1, x, y, 0)] * 4


def drag(x, y, step, frames=10):
    return [(1, x + step * i, y, 0) for i in range(frames)]


def key(value):
    return [(0, 0, 0, value)]


NAME, BACK = (128, 172), (230, 8)
# The number of the last entry, and what the player does as soon as the menu takes it
VISITS = {
    'first visit, and out again': (1003, [key(B)]),
    'to the second page': (1003, [key(LEFT), key(LEFT), key(A)], 'stays'),
    'the entry of last time': (1, [key(RIGHT), key(A)]),
    'back from there': (None, [key(LEFT), key(B)]),
    'an entry of the second page': (1006, [key(LEFT), key(A)]),
    'the entry that is not open': (1008, [key(A), key(LEFT), key(A)]),
    'an entry that the third page refuses': (1009, [key(RIGHT), key(A)], 'stays'),
    'the button above': (3, [tap(*BACK)]),
    'the team by its name': (1, [key(RIGHT), tap(*NAME)]),
    'the second page and back': (1003, [key(RIGHT), key(RIGHT), key(A), key(RIGHT), key(B), key(RIGHT), key(B)]),
    'the incubator': (7, [key(RIGHT), key(LEFT), key(A)]),
    'entries under the pen': (2, [tap(60, 90), tap(200, 90), tap(128, 40), drag(128, 120, 8), drag(128, 120, -8), drag(128, 172, 9), tap(128, 120)]),
    'a damaged save': (3, [tap(*NAME), key(A), key(A)], 'broken'),
}


def compare_lab_scene(rom, native, frames=1500, part=slice(None)):
    scene, app = Lab(rom), Compared(rom, native)
    native.gameChip.restype = native.gameState.restype = c.c_void_p
    for name, (last, steps, *stays) in list(VISITS.items())[part]:
        if last is None:  # The visit before goes on: the storage is in memory.
            scene.start(scene.read(SAVE, 0x1C6C), scene.read(scene.word(SAVE + BOXES), 0x4000))
        else:
            boxes = bytearray(0x4000)
            for i in range(256):  # Empty places are blank records.
                boxes[64 * i + 32:64 * i + 34] = b'\xff\xff'
            state = bytearray(0x1C6C)
            for i, species in enumerate((7, 105, 12, 203)):
                boxes[64 * (3 * i + 2):64 * (3 * i + 2) + 2] = pack('<H', species)
                boxes[64 * (3 * i + 2) + 0x13] = (1, 3, 0, 2)[i]
            for i in range(7):
                state[STORED + 64 * i + 32:STORED + 64 * i + 34] = b'\xff\xff'
            for i, species in enumerate((7, 203, 105)):
                state[STORED + 64 * i:STORED + 64 * i + 8] = pack('<4H', species, 30 + i, 60, 5)
                state[STORED + 64 * i + 0x13] = i + 1
            state[0x874:0x876] = pack('<H', 0x2102)
            state[0x1112:0x1114] = pack('<H', last)
            scene.chip.fill(bytes(state), bytes(boxes), 5000)
            if 'broken' in stays:
                for half in 0, 0x8000:
                    scene.chip.data[half + 0x700] ^= 0x55
            app.done(native.gameTurnOn())
            c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
            scene.start(bytes(state))
            state = scene.read(SAVE, 0x1C6C)
            c.memmove(native.gameState(), state, 0x1C6C)
        app.done(native.gameOpenLab())
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, doing, rest, x, y, before = list(steps), [], 0, 0, 0, 0
        for frame in range(frames):
            rest += 1
            if not doing and steps and rest > 3 and (scene.listens() or rest > 250):
                doing = list(steps.pop(0))
            down, new = 0, 0
            if doing:
                down, a, b, new = doing.pop(0)
                x, y, rest = a if down else x, b if down else y, 0
            scene.frame(down, x, y, new, new)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, new, new))
            before = down
            assert bytes((c.c_uint8 * 0x10000).from_address(native.gameChip())) == scene.chip.data, (name, frame, 'chip')
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                app.check_sounds(scene, 'the end')
                mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
                wrong = [hex(i) for i in range(0x1C60) if mine[i] != theirs[i] and not BOXES <= i < STORED]
                assert not wrong, (name, 'state', wrong)
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
            if not steps and rest > 400:
                break
        choice = unpack_from('<h', scene.read(LEAVING, 2))[0]
        assert bool(stays) == bool(running), (name, 'over', running, choice, len(steps))
        print(f'  {name}: {frame + 1} frames, then entry {choice}, number', unpack_from('<h', scene.read(SAVE + 0x1112, 2))[0], flush=True)
    print('Lab menu: both screens and the 3D commands match')
