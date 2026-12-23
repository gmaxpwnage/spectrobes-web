"""Overlay 6, 02098C0C and 020993A8: the title screen."""
import ctypes as c
from struct import pack

from scene_harness import KEYS, MODELS, SAVE, Chip, settle_boxes, Compared, Machine


TOUCH = 0x02075100
SAMPLES = 0x020E0BA0  # 128 samples of the microphone


class Title(Machine):
    ENTRY = 0x02098C0C

    def __init__(self, rom):
        super().__init__(rom, 6)
        nothing = lambda: 0
        self.stubs.update(dict.fromkeys((0x0204A268, 0x020418B4, 0x020068A0, 0x02011080, 0x02011210,
                                          0x02027630, 0x02027584), nothing))  # the sound at the end
        self.chip = Chip(self)
        self.stubs[0x0209CD04] = lambda work: self.put(work + 0x1D94, b'\4')  # the microphone
        self.stubs.update(dict.fromkeys((0x02048974, 0x02048A28, 0x020492E8), nothing))
        for address in MODELS:
            del self.stubs[address]
        self.install()

    def listens(self, rest):
        """Whether the title waits for the first touch, a menu for a choice or the box for an answer."""
        stage, dialog = self.get(self.work + 0x1C84, 1)[0], self.get(self.work + 0x1C94, 1)[0]
        return rest > 24 and (stage == 2 or dialog in (2, 3)) or rest > 190

    def first_boxes(self):
        """The two Spectrobes that a new file has (020A443C), without starting to write it."""
        self.clean()
        work = self.take(0x2000)
        self.call(0x020A443C, work, count=30000000)
        return self.get(self.word(work + 0x1E18), 0x4000)

    def start(self):
        self.clean()
        self.load_fonts()
        self.call(self.ENTRY, 0, count=30000000)
        self.work = self.word(0x020E0B34)
        self.blank()

    def start_pen(self):
        self.write(TOUCH, pack('<I', 1) + bytes(0x28) + pack('<4i', *[-128] * 4))

    def frame(self, down=0, x=0, y=0, keys=0, new=0):
        """The pen as 02011080 leaves it: whether it touches, now and before, and where."""
        self.write(TOUCH + 0x18, self.read(TOUCH + 0x14, 4)), self.write(TOUCH + 0x34, self.read(TOUCH + 0x2C, 8))
        self.write(TOUCH + 0x14, pack('<I', down))
        if down:
            self.write(TOUCH + 0x2C, pack('<2i', x, y))
        self.write(KEYS + 4, pack('<2H', keys, new))
        self.call(0x020993A8, self.work, count=30000000)
        self.blank()


A, B, START, RIGHT, LEFT = 1, 2, 8, 16, 32


def tap(x, y):
    return [(1, x, y, 0)] * 4


def swipe(x, step, y=96):
    return [(1, x + step * i, y, 0) for i in range(8)]


def key(value):
    return [(0, None, None, value)]


def slide(x, step, count):
    return [(1, x + step * i, 95, 0) for i in range(count)]


# To the page of options and on to that of the microphone
MICROPHONE = [key(A), key(RIGHT), key(A), key(A)]


def gift(state):
    state[0x1636:0x1639] = b'\x03\0\0'
    state[8 + 0xA9 // 8] |= 1 << 0xA9 % 8


def spoil(chip, at):
    for half in 0, 0x8000:
        chip[half + at] ^= 0x55


# What the player does: each step waits until the original takes the pen again. Then the save: its seconds of play, 0 for
# a new file, None for one without the first two Spectrobes, and the room.
VISITS = {
    'nothing': ([], 0, 0),
    'swipes, then a new game': ([tap(128, 96), swipe(60, 14), swipe(200, -14), swipe(60, 20), swipe(60, 20), tap(128, 96)], 0, 0),
    'the page of options and back': ([key(A), key(RIGHT), key(A), key(RIGHT), key(LEFT), key(B), key(RIGHT), key(A), key(A)], 0, 0),
    'the microphone, louder': (MICROPHONE + [key(RIGHT), tap(128, 168), key(RIGHT), key(RIGHT), key(LEFT), tap(128, 168), tap(128, 168), key(A), key(B)], 0, 0),
    'the microphone, as it was': (MICROPHONE + [slide(68, 7, 18), tap(128, 168), slide(188, -9, 14), tap(230, 10), key(B)], 0, 0),
    'a new game after a question': ([key(START), key(A), key(A), key(A), key(LEFT), key(A)], None, 0),
    'a new game over a saved one': ([key(A), key(LEFT), key(A), key(A), key(A), key(LEFT), key(A)], 34567, 0x2102),
    'no after all, then on with it': ([tap(9, 9), key(LEFT), key(A), tap(90, 50), tap(170, 50), tap(170, 50), key(LEFT), key(A), key(LEFT), key(A)],
                                      3700000, 0x4308),
    'on with a saved game': ([key(A), key(A), key(LEFT), key(A)], 200, 0x6102),
    'on with it for a gift': ([key(A), key(A), key(LEFT), key(A), tap(9, 9), tap(9, 9), tap(9, 9)], 200, 0x6102, gift),
    'damaged progress': ([key(A)] * 6, 200, 0x6102, None, lambda chip: spoil(chip, 0x40)),
    'damaged boxes': ([key(A)] * 6, 200, 0x6102, None, lambda chip: spoil(chip, 0x700)),
}


def compare_title_scene(rom, native, frames=1500, names=tuple(VISITS), part=slice(None)):
    scene, app = Title(rom), Compared(rom, native)
    native.gameChip.restype = native.gameState.restype = c.c_void_p
    ways = set()
    for name in names[part]:
        steps, seconds, room, *changes = VISITS[name]
        change, damage = (*changes, None, None)[:2]
        state = bytearray(0x1C6C)
        state[0x874:0x876] = pack('<H', room)
        if change:
            change(state)
        scene.chip.fill(bytes(state), scene.first_boxes() if seconds is not None else bytes(0x4000), seconds or 0)
        if damage:
            damage(scene.chip.data)
        c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
        scene.start(), scene.start_pen()
        c.memset(native.gameState(), 0, 0x1C6C)
        if change:  # The state that the search for other players leaves
            scene.write(SAVE + 0x1636, state[0x1636:0x1638])
            c.memmove(native.gameState() + 0x1636, bytes(state[0x1636:0x1638]), 2)
        app.done(native.gameOpenTitle(0))
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, doing, rest, x, y, before = list(steps), [], 0, 0, 0, 0
        loudness = 0
        for frame in range(frames):
            rest += 1
            if not doing and steps and scene.listens(rest):
                doing = list(steps.pop(0))
            down, new = 0, 0
            if doing:
                down, a, b, new = doing.pop(0)
                x, y, rest = a if down else x, b if down else y, 0
            blow = 'microphone' in name and frame // 50 % 3 > 0
            if scene.get(scene.work + 0x1D94, 1) == b'\2':
                loudness = min(max(loudness + (96 if blow else -160), 0), 5119)
                scene.write(SAMPLES, pack('<h', loudness and 1024 + loudness) * 128)
            scene.frame(down, x, y, new, new)
            settle_boxes(scene, scene.work)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, new | blow << 12, new))
            before = down
            assert bytes((c.c_uint8 * 0x10000).from_address(native.gameChip())) == scene.chip.data, (name, frame, 'chip')
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                app.check_sounds(scene, 'the end')
                mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
                # Not the pointer to the boxes, which the app keeps elsewhere, and a word of both partners that the original
                # leaves as it was on its stack
                wrong = [hex(i) for i in range(0x1C6C) if mine[i] != theirs[i] and not (0x1120 <= i < 0x1124 or 0x1C60 <= i or i & ~3 in (0x117C, 0x11BC))]
                assert not wrong, (name, 'state', wrong)
                break
            app.check(scene, name, frame, textures=True)
            app.check_commands(scene, name, frame)
            if not steps and rest > 400:
                break
        ways.add(scene.left)
        print(f'  {name}: {frame + 1} frames, then', scene.left and hex(scene.left), f'({len(steps)} steps left)')
    print('Title: both screens and the 3D commands match')
