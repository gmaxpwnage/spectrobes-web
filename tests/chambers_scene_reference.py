"""Overlay 2, 020AC798 and 020ABA80: the room with the four chambers of the incubator, from its set-up to the scene after it."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from excavation_scene_reference import Matrices
from scene_harness import KEYS, MODELS, PEN, SAVE, Compared, Machine

PAD = 0x02089B70  # the buttons as 0201D9A8 leaves them
BOXES, KEPT, STATE = 0x1120, 0x021C0000, 0x1C6C
START, FRAME, EXIT = 0x020AC798, 0x020ABA80, 0x020AD32C
INSIDE, LAB = 0x02074164, 0x02074A4C


class IncubatorMachine(Machine):
    """A scene of overlay 2 with the player's Spectrobes in memory"""
    START, FRAME, EXIT = START, FRAME, EXIT
    SILENT = ()  # what else a scene does without

    def __init__(self, rom):
        super().__init__(rom, 2)
        self.stubs.update(dict.fromkeys((0x0204A268, 0x020418B4, 0x020068A0, 0x02011210, 0x02027630, 0x02027584, 0x02040F50,
                                         0x0204A018, 0x0200AD14, 0x0200F0D8, *self.SILENT), lambda: 0))
        self.stubs[0x0204A694] = lambda: 0
        self.stubs[0x0203BE34] = lambda to: self.put(to, pack('<16i', *self.commands.clip()))
        self.stubs[0x0203BDEC] = lambda to: self.put(to, pack('<9i', *self.commands.directions()))
        for address in MODELS:
            del self.stubs[address]
        self.pens = [(0, 0), (0, 0)]
        self.install()

    def start(self, state, boxes):
        self.clean()
        self.commands = Matrices()  # joints that are mixed read them back
        self.write(SAVE, state[:0x1C60] + b'\1')
        self.write(SAVE + BOXES, pack('<I', KEPT)), self.put(KEPT, boxes)
        self.load_fonts()
        self.pens = [(0, 0), (0, 0)]
        before = self.heap
        self.call(self.START, 0, count=30000000)
        self.work = (before + 31) & ~31
        self.blank()

    def frame(self, held, was, x, y, keys, new):
        if held:
            self.pens = [(x, y), self.pens[0]]
        now, last = self.pens
        pressed, released = held and not was, was and not held
        self.write(PEN + 2, pack('<4H', held | was << 1 | pressed << 2 | released << 3, held, was, pressed))
        self.write(PEN + 16, pack('<2H', *now))
        self.write(PEN + 32, pack('<11H', *last, was, 0, *now, held, 0, pressed, released, 0))
        self.write(KEYS + 4, pack('<2H', keys, new))
        self.write(PAD + 10, pack('<3H', keys, 0, new))
        self.call(self.FRAME, self.work, count=30000000)
        self.blank()


def people(seed=7, homes=None):
    """A storage of 256 places: some live in the chambers, two of them friends."""
    rng, boxes = Random(seed), bytearray(0x4000)
    for i in range(256):
        boxes[64 * i + 32:64 * i + 34] = b'\xff\xff'
    homes = homes or {(0, 0): 7, (0, 1): 107, (1, 0): 203, (2, 1): 12, (3, 0): 105, (3, 1): 5}
    for n, ((chamber, side), species) in enumerate(homes.items()):
        name = [c_ for c_ in rng.sample(range(26, 78), rng.randrange(2, 9))] + [0xFFFF]
        hp = rng.randrange(20, 300)
        record = pack('<8H4B2I2H', species, hp, hp, rng.randrange(101), rng.randrange(5, 200), rng.randrange(101), rng.randrange(5, 200),
                      rng.randrange(101), n % 3, (5, 128, 33, 1, 60, 99)[n], 1 | side << 3 | (n % 3 << 1 if species > 100 else 0), 8 + chamber,
                      rng.randrange(1, 4000), 0, 100 + n, (101, 100, 0, 104, 777, 0)[n]) + pack(f'<{len(name)}H', *name)
        at = 64 * (9 * n + 3)
        boxes[at:at + len(record)] = record
    return bytes(boxes)


def state_with(lights=(0, 1, 2, 3), last=(0, 0, 0)):
    state = bytearray(STATE)
    state[0x15C8:0x15CC] = bytes(lights)
    state[0x15CC:0x15FC] = b'\xff' * 48
    state[0x1BE5:0x1BE8] = bytes(last)  # chamber, side and scene
    return state


A, B, RIGHT, LEFT = 1, 2, 16, 32
tap = lambda x, y: [(1, x, y, 0)] * 4 + [(0, x, y, 0)]
key = lambda k: [(0, 0, 0, k)]
wait = lambda n: [(0, 0, 0, 0)] * n
drag = lambda x, y, step: [(1, x + step * i, y, 0) for i in range(8)] + [(0, 0, 0, 0)]
VISITS = {
    'into the first chamber': ((0, 0, 7), wait(150) + key(A), INSIDE),
    'to the right, and back to the lab': ((2, 0, 3), wait(150) + key(RIGHT) + wait(60) + key(B), LAB),
    'twice to the left': ((3, 1, 3), wait(150) + key(LEFT) + wait(5) + key(A) + wait(60) + key(LEFT) + wait(60) + key(A), INSIDE),
    'with the pen': ((1, 2, 2), wait(150) + tap(200, 90) + wait(60) + tap(60, 90) + wait(60) + tap(128, 40) + wait(60) + drag(128, 100, 8)
                     + wait(60) + drag(140, 100, -9) + wait(60) + tap(128, 100), INSIDE),
    'the button': ((0, 0, 1), wait(150) + tap(240, 10), LAB),
}


def follow(app, scene, native, name, open_scene, state, boxes, steps, way, most):
    """One visit on both sides: the set-up, every frame, where it leads, the state and the storage it leaves."""
    native.gameState.restype = native.gameBoxes.restype = c.c_void_p
    scene.start(bytes(state), boxes)
    c.memmove(native.gameState(), bytes(state), STATE)
    c.memmove(native.gameBoxes(), boxes, len(boxes))
    app.done(open_scene())
    app.check(scene, name, 'start', textures=True)
    native.gameCommands(app.sent, 0), scene.commands.done.clear()
    before = 0
    for frame in range(most):
        held, x, y, keys = steps[frame] if frame < len(steps) else (0, 0, 0, 0)
        scene.frame(held, before, x, y, keys, keys)
        running = app.done(native.gameFrame(held and not before, before and not held, held, x, y, keys, keys))
        before = held
        assert running == (not scene.left), (name, frame, running, scene.left)
        if not running:
            break
        app.check_commands(scene, name, frame)
        app.check(scene, name, frame, textures=True)
    assert scene.left == way, (name, frame, scene.left)
    scene.call(scene.EXIT, scene.work)
    app.check_sounds(scene, 'the end')
    mine, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), scene.read(SAVE, STATE)
    wrong = [hex(i) for i in range(0x1C60) if mine[i] != theirs[i] and not BOXES <= i < BOXES + 4]
    assert not wrong, (name, 'state', wrong)
    kept, his = bytes((c.c_uint8 * 0x4000).from_address(native.gameBoxes())), scene.get(KEPT, 0x4000)
    assert kept == his, (name, 'storage', [hex(i) for i in range(0x4000) if kept[i] != his[i]])
    print(f'  {name}: {frame + 1} frames', flush=True)
    return theirs


def compare_chambers_scene(rom, native, part=slice(None), most=900):
    app, scene = Compared(rom, native), IncubatorMachine(rom)
    for name, (last, steps, way) in list(VISITS.items())[part]:
        follow(app, scene, native, name, native.gameOpenChambers, state_with(last=last), people(), steps, way, most)
    print("The incubator's room: both screens and the 3D commands match")
