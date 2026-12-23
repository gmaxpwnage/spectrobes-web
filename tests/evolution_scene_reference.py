"""Overlay 2, 020A7588 and 020A5E04: a Spectrobe grows up, or takes on another color or part."""
from chamber_scene_reference import ChamberMachine
from chambers_scene_reference import A, INSIDE, follow, key, people, state_with, tap, wait
from scene_harness import Compared


class EvolutionMachine(ChamberMachine):
    START, FRAME, EXIT = 0x020A7588, 0x020A5E04, 0x020A86B0


GROWS, COLOR, PART = range(3)
rub = lambda *points: [(1, x, y, 0) for x, y in points] + [(0, 0, 0, 0)]
FAST = rub(*[(100 + 6 * (i % 10 if i // 10 % 2 == 0 else 9 - i % 10), 50 + 3 * i, 0)[:2] for i in range(30)])
SHORT = rub((120, 80), (124, 84), (126, 90))
END = wait(100) + key(A) + wait(60) + tap(100, 100)
# the kind and the value of the change, the chamber and the side, the pen and buttons
VISITS = {
    'a child grows up': (GROWS, 0, (0, 1), wait(50) + tap(20, 20) + wait(3) + FAST + END),
    'a grown one evolves': (GROWS, 0, (0, 2), wait(50) + key(A) + SHORT + wait(30) + SHORT + wait(4) + FAST + END),
    'another color': (COLOR, 2, (2, 2), wait(800) + rub(*[(95 + i, 150 - 3 * i) for i in range(35)]) + END),
    'another part': (PART, 2, (1, 1), wait(50) + key(A) + rub((10, 10), (100, 60), (160, 120), (100, 130)) + wait(5)
                     + rub(*[(130, 45 + 5 * i) for i in range(23)]) + wait(150) + tap(9, 9) + wait(20) + key(A)),
    'the last form': (PART, 1, (0, 2), wait(50) + key(A) + rub(*[(130 + i % 3, 60 + i) for i in range(40)]) + END),
}


def compare_evolution_scene(rom, native, part=slice(None), most=1300):
    app, scene = Compared(rom, native), EvolutionMachine(rom)
    for name, (kind, value, (chamber, side), steps) in list(VISITS.items())[part]:
        state = state_with(last=(chamber, side, 1))
        state[0x1BF8], state[0x1BF9] = kind, value
        state[0x1478:0x1478 + 140] = bytes(i % 4 for i in range(140))
        follow(app, scene, native, name, native.gameOpenEvolution, state, people(), steps, INSIDE, most)
    print('A Spectrobe changes: both screens and the 3D commands match')
