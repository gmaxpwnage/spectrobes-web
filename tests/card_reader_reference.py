"""Overlay 6, 020A4CA8 and 020A5A6C: the reader of the cards that were sold with the game, from the save to the way out."""
import ctypes as c
from struct import pack

from items_scene_reference import B, key, rest, tap
from lab_scene_reference import Lab
from scene_harness import SAVE, Compared

A, RIGHT, LEFT = 1, 16, 32
BOXES = 0x1120
PLACES = [(10, 10), (246, 10), (246, 182), (10, 182)] + [(53 + 50 * (i % 4), 46 + 50 * (i // 4)) for i in range(12)]
SIDES, HOLES, SIDE = 0x020CE2A4, 0x020D03C8, 0x020CE91C


class Cards(Lab):
    START, FRAME, SIZE = 0x020A4CA8, 0x020A5A6C, 0x1974

    def install(self, stubs=()):
        self.stubs[0x02020054] = lambda *a: setattr(self, 'left', True) or 0
        super().install({0x020341C4: self.plays, 0x0202751C: lambda *a: 0, **dict(stubs)})

    def plays(self, song):
        """Whether the last request for the music handle was this song."""
        last = [r for r in self.asked if r[0] in (2, 3) and r[1] == 0][-1:]
        return int(bool(last) and last[0][0] == 2 and last[0][2] == song)

    def take(self, size):
        at = super().take(size)
        if size == self.SIZE:
            self.scene = at
        return at

    def start(self, state):
        super().start(state)
        self.work = self.scene


def card(number):
    """The taps through the seven holes of a card."""
    return ('card', number)


FIRST = rest(10)
SHOWN = rest(125) + tap(120, 100) + rest(60) + rest(80)
YES, NO = key(A) + rest(12), key(RIGHT) + rest(4) + key(A) + rest(12)
# The cards, and what the player does between them. `full`: how many places of the storage are taken.
VISITS = {
    'two Spectrobes': dict(steps=[card(17), SHOWN, key(A), rest(20), YES, card(9), SHOWN, key(B), rest(20), NO]),
    'one with a part, and a part': dict(steps=[card(15), rest(420), key(A), rest(20), YES, card(39), SHOWN, key(A), rest(20), NO]),
    'an Ultimate form': dict(ultimate=True, steps=[card(26), SHOWN, key(A), rest(20), YES, card(26), rest(60), key(A), rest(30), key(A), rest(20), key(B)]),
    'too early, and minerals': dict(steps=[card(28), rest(60), tap(100, 90), rest(30), tap(100, 90), rest(20), card(36), SHOWN, key(A), rest(20), YES, card(33), SHOWN, key(A), rest(20), NO]),
    'wrong holes': dict(steps=[tap(130, 20), tap(10, 10), tap(10, 10), tap(246, 182), tap(246, 10), tap(10, 182), rest(160), key(A), rest(20),
                               *(tap(*PLACES[i]) for i in (0, 1, 2, 3, 4, 5, 6)), rest(160), key(A), rest(20), key(B)]),
    'no room': dict(full=256, steps=[key(A), rest(20), key(LEFT), rest(5), key(LEFT), rest(5), YES, card(0), rest(60), key(A), rest(30), key(A), rest(20), card(39), SHOWN, key(A), rest(20), NO]),
    'no room, and out': dict(full=256, steps=[key(A), rest(20), key(RIGHT), rest(5), key(A)]),
    'the last place': dict(full=255, steps=[card(13), SHOWN, key(A), rest(20), YES, card(0), rest(60), key(A), rest(30), key(A), rest(20), key(B)]),
    'a damaged save': dict(broken=True, stays=True, steps=[key(A), rest(20), key(A), rest(20)]),
    'four more forms': dict(ultimate=True, steps=[step for i in (27, 28, 29, 30, 31) for step in (card(i), SHOWN, key(A), rest(20), YES)] + [key(B)]),
}


def flat(scene, steps):
    out = list(FIRST)
    for step in steps:
        if step[:1] == ('card',):
            number = step[1]
            side = scene.read(SIDE + number, 1)[0]
            for place in (*scene.read(SIDES + 4 * side, 4), *scene.read(HOLES + 3 * number, 3)):
                out += tap(*PLACES[place]) + rest(3)
        else:
            out += step
    return out


def compare_card_reader_scene(rom, native, part=slice(None), frames=6000):
    app, scene = Compared(rom, native), Cards(rom)
    native.gameChip.restype = native.gameState.restype = c.c_void_p
    for name, visit in list(VISITS.items())[part]:
        boxes, state = bytearray(0x4000), bytearray(0x1C6C)
        for i in range(256):
            boxes[64 * i + 32:64 * i + 34] = b'\xff\xff'
            if i < visit.get('full', 3):
                boxes[64 * i:64 * i + 2], boxes[64 * i + 18] = pack('<H', 7), 1
        for i in range(7):
            state[0x1124 + 64 * i + 32:0x1124 + 64 * i + 34] = b'\xff\xff'
        if visit.get('ultimate'):
            state[8 + 622 // 8] |= 1 << 622 % 8
        scene.chip.fill(bytes(state), bytes(boxes), 5000)
        if visit.get('broken'):
            for half in 0, 0x8000:
                scene.chip.data[half + 0x700] ^= 0x55
        app.done(native.gameTurnOn())
        c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
        scene.start(bytes(state))
        c.memmove(native.gameState(), scene.read(SAVE, 0x1C6C), 0x1C6C)
        app.done(native.gameOpenCard())
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, x, y, before, keys, bright, still = flat(scene, visit['steps']), 0, 0, 0, 0, 0, 0
        for frame in range(frames):
            bright += not scene.read(0x02089C7C, 1)[0] & 31
            down, now = 0, 0
            if bright and steps:
                down, a, b, now = steps.pop(0)
                x, y = (a, b) if down else (x, y)
            still += not steps
            new = now & ~keys
            scene.frame(down, x, y, now, new)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, now, new))
            before, keys = down, now
            assert bytes((c.c_uint8 * 0x10000).from_address(native.gameChip())) == scene.chip.data, (name, frame, 'chip')
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
            if visit.get('stays') and still > 60:
                break
        assert running == bool(visit.get('stays')) and not steps, (name, 'over', running, len(steps))
        mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
        wrong = [hex(i) for i in range(0x1C60) if mine[i] != theirs[i] and not BOXES <= i < BOXES + 4]
        assert not wrong, (name, 'state', wrong)
        print(f'  {name}: {frame + 1} frames', flush=True)
    print('The card reader: both screens, the 3D commands and the save match')
