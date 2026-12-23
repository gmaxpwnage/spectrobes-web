"""Overlay 7, 02095AC4 and 020989A8: the screen with the player's things, from its set-up to the scene after it."""
import ctypes as c
from struct import pack, unpack_from

from lab_scene_reference import A, B, BOXES, STORED, Lab
from scene_harness import SAVE, Compared

CHOSEN = 0x10F0  # in the state: the address of the Spectrobe to look at, which the app keeps by its place
ARGUMENT, PEN, BUTTONS, FIELD, MOBILE = 0x02089BC4, 0x02089BD4, 0x02089B70, 0x02074F38, 0x020748A8


class Items(Lab):
    START, FRAME, SIZE = 0x02095AC4, 0x020989A8, 0x8004

    def __init__(self, rom, argument=0):
        super().__init__(rom, 7)
        self.argument = argument

    def install(self, stubs=()):
        self.stubs[0x0201FB50] = lambda place, at: self.free(at)
        super().install(stubs)

    def free(self, at):
        if at + (self.sizes.get(at, 0) + 31 & ~31) == self.heap:  # only the last can go
            self.heap = at

    def take(self, size):
        at = super().take(size)
        if size == self.SIZE:  # the scene's own
            self.scene = at
        return at

    def write(self, at, data):
        super().write(at, data)
        if at == SAVE:
            super().write(ARGUMENT, pack('<I', self.argument))

    boxes = None  # the storage, for a screen that finds it in memory

    def start(self, state):
        super().start(state, self.boxes)
        self.work, self.pen = self.scene, (0, 0, 0)

    def frame(self, down, x, y, keys, new):
        before, *place = self.pen
        self.write(PEN + 2, pack('<H', down | before << 1 | (down & ~before) << 2 | (before & ~down) << 3))
        self.write(PEN + 16, pack('<4H', x, y, *place))
        self.write(BUTTONS + 10, pack('<H', keys)), self.write(BUTTONS + 14, pack('<H', new))
        self.pen = down, x, y
        super().frame(down, x, y, keys, new)

    def lit(self):
        return not self.read(0x02089C7C, 1)[0] & 31


def rest(frames):
    return [(0, 0, 0, 0)] * frames


def tap(x, y, frames=3, after=8):
    return [(1, x, y, 0)] * frames + rest(after)


def key(value, after=6):
    return [(0, 0, 0, value)] + rest(after)


def drag(entry, x, y, scroll=0, after=8):
    """An entry of the list to a place on the screen"""
    a, b = entry % 5 * 48 + 24, entry // 5 * 48 + 62 - scroll
    return [(1, a, b, 0)] * 3 + [(1, a + (x - a) * i // 6, b + (y - b) * i // 6, 0) for i in range(1, 7)] + [(1, x, y, 0)] * 2 + rest(after)


USE, THROW = (82, 16), (146, 16)
TABS, UP, DOWN, BACK = [(10, 10), (34, 10), (58, 10)], (248, 38), (248, 188), tap(230, 8)
BAR = [(1, 248, y, 0) for y in (60, 70, 90, 130, 178, 190, 120, 50, 40)] + rest(4)
YES, NO = (70, 178), (180, 178)
GEAR = (3, 13, 22, 34, 56, 63)
# The argument, the map, which numbers of the inventory are full, the flags, and what the player does
VISITS = {
    'medicine': (0, 0x2000, 0, sum((drag(i, *USE) for i in (3, 4, 5, 6, 7, 8, 9)), []) + drag(1, 200, 100) + drag(2, *USE) + rest(20) + tap(120, 90) + BACK),
    'the equipment': (0, 0x2000, 0, tap(*TABS[1]) + rest(8) + tap(24, 62) + drag(0, 150, 120) + drag(7, 60, 60) + tap(*DOWN) + tap(*DOWN) + tap(*UP)
                      + BAR + tap(*DOWN) + drag(9, 60, 60, 48) + tap(*TABS[0]) + rest(8) + drag(0, 20, 20) + key(B)),
    'out of the field': (0, 0x2000, 0, drag(0, *USE) + tap(*NO) + tap(*NO) + drag(0, *USE) + key(32) + key(16) + key(32) + key(A)),
    'no way out of the field': (0, 0x1200, 0, drag(0, *USE) + tap(120, 90) + drag(0, *USE) + key(A) + BACK),
    'fossils': (1, 0x2000, 1, drag(0, 60, 100) + drag(3, *THROW) + key(16) + key(A) + drag(2, *THROW) + tap(*YES) + tap(*YES) + tap(*DOWN) * 2 + BAR + tap(*UP)
                + drag(4, 100, 100) + BACK),
    'minerals': (1, 0x2000, 0, drag(1, *THROW) + key(A) + tap(*TABS[1]) + rest(8) + drag(0, 60, 100) + tap(*DOWN) + drag(8, 100, 100, 48) + drag(13, 100, 100, 48) + BAR
                 + tap(*TABS[0]) + rest(8) + drag(5, 90, 90) + key(B)),
}


def things(story):
    """A state with something of everything"""
    state = bytearray(0x1C6C)
    for i in range(7):
        state[STORED + 64 * i + 32:STORED + 64 * i + 34] = b'\xff\xff'
    for i, (species, health, limit) in enumerate(((7, 30, 60), (106, 0, 240), (105, 90, 299), (203, 5, 700), (0, 0, 0), (221, 12, 80))):
        r = bytearray(64)
        r[:6] = pack('<3H', species, health, limit)
        r[32:46] = pack('<7H', *(0x21 + 3 * i + k for k in range(5)), 0xFFFF, 0)
        if species:
            state[STORED + 64 * i:STORED + 64 * i + 64] = r
    for i in range(30):
        state[0x1554 + i] = 0 if i in (3, 6, 7) else 1 + i * 7 % 60
    state[0x1574:0x157A] = bytes(GEAR)
    state[0x154C:0x1554] = pack('<2I', 0x35B7DDEB, 0x3FED)
    state[0x15FC:0x1600], state[0x12E4:0x12E8], state[0x10EE:0x10F0] = pack('<2H', 27, 200), pack('<I', 45210), pack('<H', 900)
    for i in range(34):
        state[0x12E8 + 4 * i:0x12EC + 4 * i] = pack('<H2B', 501 + i * 5 % 22, 30 + 2 * i, i % 3 == 0)
    for i in range(64):
        state[0x1504 + i] = 0 if i % 4 == 1 else 1 + i
    if story:
        state[8 + 20] |= 1 << 2  # event 162
    return state


def play(rom, native, scene, open_it, visits, frames=1500, boxes=bytes(0x4000)):
    """Runs both sides through each visit: its state, its steps and where it leads."""
    app = Compared(rom, native)
    native.gameChip.restype = native.gameState.restype = c.c_void_p
    for name, (state, steps, place) in visits.items():
        scene.chip.fill(bytes(state), bytes(boxes), 5000)
        app.done(native.gameTurnOn())
        c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
        scene.start(bytes(state))
        c.memmove(native.gameState(), scene.read(SAVE, 0x1C6C), 0x1C6C)
        if scene.boxes:
            native.gameBoxes.restype = c.c_void_p
            c.memmove(native.gameBoxes(), scene.boxes, len(scene.boxes))
        app.done(open_it(name))
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, x, y, before, keys, bright = list(steps), 0, 0, 0, 0, 0
        for frame in range(frames):
            bright += scene.lit()
            down, now = 0, 0
            if bright > 5 and steps:
                down, a, b, now = steps.pop(0)
                x, y = (a, b) if down else (x, y)
            new = now & ~keys
            scene.frame(down, x, y, now, new)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, now, new))
            before, keys = down, now
            app.check_sounds(scene, 'the end')
            mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
            wrong = [(hex(i), mine[i], theirs[i]) for i in range(0x1C60) if mine[i] != theirs[i] and not BOXES <= i < STORED and i // 4 != CHOSEN // 4]
            assert not wrong, (name, frame, 'state', wrong[:20])
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
        assert not running and scene.left == place and not steps, (name, 'over', running, scene.left and hex(scene.left), len(steps))
        print(f'  {name}: {frame + 1} frames', flush=True)


class Gear(Items):
    START, FRAME, SIZE = 0x020A26A0, 0x020A419C, 0x5734


CIRCLE = (159, 16)
SLOTS = [(12 + 24 * i, 10) for i in range(6)]
# The Ultimate forms that the player owns, what they wear, and what they do
WEAR = {
    'attacks': (1, GEAR, drag(1, *CIRCLE) + rest(70) + tap(*SLOTS[1]) + rest(8) + drag(0, 100, 100) + drag(0, *CIRCLE) + tap(*SLOTS[2]) + rest(8) + drag(1, *CIRCLE) + tap(200, 150) + key(B)),
    'armor': (1, GEAR, tap(*SLOTS[3]) + rest(8) + drag(5, *CIRCLE) + tap(*DOWN) + tap(*UP) + BAR + tap(*DOWN) + drag(7, 150, 150, 40) + BACK),
    'items': (1, GEAR, tap(*SLOTS[4]) + rest(8) + drag(1, *CIRCLE) + drag(0, 60, 60) + tap(*SLOTS[5]) + rest(8) + drag(0, *CIRCLE) + rest(70) + tap(*SLOTS[0]) + rest(8) + BACK),
    'nothing yet': (0, (1, 0, 0, 31, 0, 0), tap(*SLOTS[5]) + tap(*SLOTS[4]) + rest(8) + tap(*SLOTS[2]) + rest(8) + BACK),
}


def compare_gear_scene(rom, native, part=slice(None)):
    for name, (ultimates, gear, steps) in list(WEAR.items())[part]:
        state = things(1)
        state[0x1574:0x157A] = bytes(gear)
        if not ultimates:
            state[0x1554:0x1572] = bytes(1 if 15 <= i < 19 else 0 for i in range(30))
        play(rom, native, Gear(rom), lambda _: native.gameOpenGear(), {name: (state, steps, MOBILE)})
    print('The equipment: both screens and the 3D commands match')


def compare_items_scene(rom, native, part=slice(None)):
    for name, (argument, at, story, steps) in list(VISITS.items())[part]:
        state = things(story)
        state[0x78:0x7A] = pack('<H', at)
        place = FIELD if name == 'out of the field' else MOBILE
        play(rom, native, Items(rom, argument), lambda _: native.gameOpenItems(argument), {name: (state, steps, place)})
    print('The things of the player: both screens and the 3D commands match')
