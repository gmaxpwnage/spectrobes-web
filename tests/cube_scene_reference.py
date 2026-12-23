"""Overlay 6, 020BCA4C and 020BCE8C: the list of cubes in the ship's lab."""
import ctypes as c
from struct import pack

import items_scene_reference as items
from items_scene_reference import B, drag, key, rest, tap
from lab_scene_reference import Lab
from scene_harness import SAVE, Compared

FLAGS = (*range(313, 333), 238, 333)
UNREAD = 0x1600


class Cubes(Lab):
    START, FRAME, SIZE = 0x020BCA4C, 0x020BCE8C, 0x1048

    def install(self, stubs=()):
        self.stubs[0x0201FB50] = lambda place, at: 0
        self.stubs[0x02098444] = lambda *a: 0
        self.stubs[0x02020054] = lambda *a: setattr(self, 'left', True) or 0
        super().install(stubs)

    def take(self, size):
        at = super().take(size)
        if size == self.SIZE:  # the scene's own
            self.scene = at
        return at

    def start(self, state):
        super().start(state)
        self.work = self.scene


READ, NEXT, LEAVE = (24, 16), (136, 16), (236, 16)
DOWN, UP = (249, 184), (251, 42)
BAR = [(1, 250, y, 0) for y in (110, 120, 140, 178, 150, 100, 50, 60)] + rest(4)
# The cubes that the player has and has not read, and what they do
VISITS = {
    'reads one': (0x3FFFFF, 0x2A5A5A, drag(1, 120, 100, after=50) + drag(6, *READ, after=130) + (tap(*NEXT) + rest(70)) * 7 + drag(4, 90, 90, after=60) + tap(*LEAVE)),
    'down the list': (0x3FFFFF, 0x3FFFFF, tap(*DOWN) + tap(*DOWN) + drag(20, 100, 100, 106, after=60) + drag(21, *READ, 106, after=130) + (tap(*NEXT) + rest(70)) * 7
                      + tap(*UP) + BAR + key(B)),
    'some are missing': (0x0A5B3, 0x00593, drag(1, 60, 90) + drag(2, 60, 60) + tap(*DOWN) + tap(*DOWN) + drag(15, 100, 60, 38, after=4) + drag(7, 100, 100, 38, after=70) + tap(*UP) + tap(*LEAVE)),
}


def compare_cube_scene(rom, native, part=slice(None), frames=2500):
    app, scene = Compared(rom, native), Cubes(rom)
    native.gameState.restype = c.c_void_p
    for name, (owned, unread, steps) in list(VISITS.items())[part]:
        state = bytearray(0x1C6C)
        for i, flag in enumerate(FLAGS):
            state[8 + flag // 8] |= (owned >> i & 1) << flag % 8
        state[UNREAD:UNREAD + 4] = pack('<I', unread)
        app.done(native.gameTurnOn())
        scene.start(bytes(state))
        c.memmove(native.gameState(), scene.read(SAVE, 0x1C6C), 0x1C6C)
        app.done(native.gameOpenCubes())
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, x, y, before, keys, bright, old = list(steps), 0, 0, 0, 0, 0, None
        for frame in range(frames):
            bright += not scene.read(0x02089C7C, 1)[0] & 31
            down, now = 0, 0
            if bright > 90 and steps:
                down, a, b, now = steps.pop(0)
                x, y = (a, b) if down else (x, y)
            new = now & ~keys
            scene.frame(down, x, y, now, new)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, now, new))
            before, keys = down, now
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
        assert not running and not steps, (name, 'over', running, len(steps))
        ours = bytes((c.c_uint8 * 4).from_address(native.gameState() + UNREAD))
        assert ours == scene.read(SAVE + UNREAD, 4), (name, ours, scene.read(SAVE + UNREAD, 4))
        print(f'  {name}: {frame + 1} frames', flush=True)
    print('The list of cubes: both screens and the 3D commands match')
