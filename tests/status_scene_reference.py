"""Overlay 6, 020B7B48 and 020B83D8: the status screen of the Mobile, from its set-up to the scene after it."""
import ctypes as c
from struct import pack, unpack_from

from lab_scene_reference import A, B, BOXES, STORED, Lab
from scene_harness import SAVE, Compared

L, R = 512, 256


class Status(Lab):
    START, FRAME = 0x020B7B48, 0x020B83D8

    def take(self, size):
        at = super().take(size)
        if size == 0x1120:  # the scene's own
            self.scene = at
        return at

    def start(self, state):
        super().start(state)
        self.work = self.scene

    def lit(self):
        return not self.read(0x02089C7C, 1)[0] & 31


def rest(frames):
    return [(0, 0, 0, 0)] * frames


def tap(slot):
    return [(1, 192 if slot % 2 else 64, 44 + slot // 2 * 40, 0)] * 2 + rest(12)


def hold(key, frames=12):
    return [(0, 0, 0, key)] * frames + rest(4)


BACK = [(1, 230, 8, 0)] * 3
EQUIPMENT = (3, 13, 22, 34, 56, 63)
# The equipment, the team as species, health, its limit, color, part and friend, and what the player does
VISITS = {
    'the whole team and out again': (EQUIPMENT, [(7, 30, 60, 0, 0, 0), (106, 40, 40, 1, 1, 0), (105, 0, 99, 2, 2, 1), (203, 5, 700, 0, 0, 3),
                                                  (112, 60, 60, 1, 0, 0), (221, 12, 80, 2, 1, 2), (225, 80, 90, 0, 0, 0)],
                                      sum((tap(i) for i in range(1, 8)), []) + tap(0) + BACK),
    'the gloves': (EQUIPMENT, [(7, 30, 60, 0, 0, 0)], hold(R) + hold(L) + hold(R) + tap(3) + tap(1) + hold(R) + tap(0) + [(0, 0, 0, B)]),
    'texts about Spectrobes': (EQUIPMENT, [(7, 30, 60, 0, 0, 0), (106, 40, 40, 0, 0, 0), (111, 40, 45, 0, 1, 1)],
                               tap(2) + hold(L, 20) + hold(R, 3) + tap(3) + hold(L, 5) + tap(2) + hold(L | R, 6) + BACK),
    'almost nothing': ((1, 0, 0, 0, 0, 0), [], tap(1) + tap(4) + hold(R) + rest(30) + [(0, 0, 0, B)]),
    'from the field': (EQUIPMENT, [(7, 30, 60, 0, 0, 0)], [(0, 0, 0, B)], 30),
    'a damaged save': (EQUIPMENT, [(7, 30, 60, 0, 0, 0)], tap(1) + tap(1) + [(0, 0, 0, A)] + rest(40), 'broken'),
}


def compare_status_scene(rom, native, frames=700, part=slice(None)):
    scene, app = Status(rom), Compared(rom, native)
    native.gameChip.restype = native.gameState.restype = c.c_void_p
    for name, (equipment, team, steps, *more) in list(VISITS.items())[part]:
        boxes, state = bytearray(0x4000), bytearray(0x1C6C)
        for i in range(256):
            boxes[64 * i + 32:64 * i + 34] = b'\xff\xff'
        for i in range(7):
            state[STORED + 64 * i + 32:STORED + 64 * i + 34] = b'\xff\xff'
        for i, (species, health, limit, color, custom, friend) in enumerate(team):
            r = bytearray(64)
            r[:14] = pack('<7H', species, health, limit, 0, 21 + i, 0, 34 + i)
            r[16:20] = bytes((color, 7 + 11 * i, custom << 1, i + 1))
            r[28:32] = pack('<2H', i + 1, friend)
            r[32:46] = pack('<7H', *(0x21 + 3 * i + k for k in range(5)), 0xFFFF, 0)
            state[STORED + 64 * i:STORED + 64 * i + 64] = boxes[64 * (3 * i + 2):64 * (3 * i + 2) + 64] = r
        state[0x1574:0x157A] = bytes(equipment)
        state[0x15FC:0x1600] = pack('<2H', 77, 120)
        state[0x12E4:0x12E8], state[0x10EE:0x10F0] = pack('<I', 45210), pack('<H', 900)
        if 30 in more:
            state[0x7A] = 30
        scene.chip.fill(bytes(state), bytes(boxes), 5000)
        if 'broken' in more:
            for half in 0, 0x8000:
                scene.chip.data[half + 0x700] ^= 0x55
        app.done(native.gameTurnOn())
        c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
        scene.start(bytes(state))
        c.memmove(native.gameState(), scene.read(SAVE, 0x1C6C), 0x1C6C)
        app.done(native.gameOpenStatus())
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, x, y, before, keys = list(steps), 0, 0, 0, 0
        bright = 0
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
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                app.check_sounds(scene, 'the end')
                mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
                wrong = [hex(i) for i in range(0x1C60) if mine[i] != theirs[i] and not BOXES <= i < STORED]
                assert not wrong, (name, 'state', wrong)
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
            if not steps and 'broken' in more:
                break
        assert running == ('broken' in more), (name, 'over', running, len(steps))
        print(f'  {name}: {frame + 1} frames', flush=True)
    print('The status screen: both screens and the 3D commands match')
