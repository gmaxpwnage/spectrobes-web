"""Overlay 0, 02098FA8 and 02099108: the slides about cleaning fossils. The original scene runs with the cartridge's files and the
app beside it. After each frame both screens are the same."""
import ctypes as c
from struct import pack

from map_scene_reference import new_game
from battle_scene_reference import STATE
from puzzle_scene_reference import PuzzleMachine
from scene_harness import Compared

A, TOUCH = 1, 0x02075100
WAYS = {'with A': lambda count: (None, A * (count % 50 == 49)), 'with the pen': lambda count: ((99, 77) if count % 160 > 150 else None, 0)}


class SlidesMachine(PuzzleMachine):
    START, FRAME = 0x02098FA8, 0x02099108

    def more_stubs(self):
        return {**super().more_stubs(), **dict.fromkeys((0x02041088, 0x02041098, 0x02041530, 0x02041584, 0x0204A268), lambda: 1),
                **dict.fromkeys((0x02011080, 0x02011210), lambda: 0)}


def compare_slides_scene(rom, native):
    app, machine = Compared(rom, native), SlidesMachine(rom)
    state = bytes(new_game(app, True))
    native.gameState.restype = c.c_void_p
    for name, way in WAYS.items():
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state[:STATE]
        app.done(native.gameOpenSlides())
        machine.begin(state)
        before, held, last, count, going = None, 0, (0, 0), 0, True
        while going:
            pen, keys = way(count)
            last = pen or last
            machine.write(TOUCH, pack('<I', 1)), machine.write(TOUCH + 20, pack('<2I', pen is not None, before is not None))
            machine.frame(keys, keys & ~held)
            going = app.done(native.gameFrame(pen is not None and before is None, pen is None and before is not None, pen is not None, *last, keys, keys & ~held))
            before, held, count = pen, keys, count + 1
            assert going == (not machine.left), (name, count, going)
            app.check(machine, name, count)
        print(f'  {name}: {count} frames match, and out', flush=True)
