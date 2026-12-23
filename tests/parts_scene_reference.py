"""Overlay 2, 020A9C54 and 020A9118: another custom part for a grown Spectrobe."""
from chamber_scene_reference import ChamberMachine
from chambers_scene_reference import A, B, INSIDE, LEFT, RIGHT, follow, key, people, state_with, tap, wait
from scene_harness import Compared


class PartsMachine(ChamberMachine):
    START, FRAME, EXIT = 0x020A9C54, 0x020A9118, 0x020AAD8C


CHANGE = 0x02074434
swipe = lambda x, y, by: [(1, x + by * i, y, 0) for i in range(6)] + [(0, 0, 0, 0)]
# how many there are of each part, the chamber and the side, the pen and buttons, and what follows
VISITS = {
    'all three': ((3, 1, 99), (0, 2), wait(60) + key(RIGHT) + wait(20) + key(LEFT) + wait(20) + tap(192, 72) + wait(20) + tap(64, 72) + wait(30)
                  + swipe(120, 130, 3) + wait(5) + swipe(130, 136, -9) + wait(30) + tap(128, 136) + wait(5) + tap(20, 180) + wait(5) + key(A) + wait(3)
                  + key(A), CHANGE),
    'two of them': ((0, 12, 1), (1, 1), wait(50) + tap(128, 64) + wait(20) + [(0, 0, 0, RIGHT)] * 30 + wait(20) + tap(100, 180) + tap(128, 130) + wait(3)
                    + key(B) + wait(10) + key(A) + wait(5) + tap(220, 130), CHANGE),
    'only one': ((7, 0, 0), (3, 1), wait(50) + key(RIGHT) + wait(20) + key(A) + wait(20) + tap(230, 10) + wait(3) + tap(230, 10), INSIDE),
    'none': ((0, 0, 0), (0, 2), wait(45) + key(A) + tap(128, 136) + wait(10) + key(B), INSIDE),
}


def compare_parts_scene(rom, native, part=slice(None), most=700):
    app, scene = Compared(rom, native), PartsMachine(rom)
    for name, (counts, (chamber, side), steps, way) in list(VISITS.items())[part]:
        state = state_with(last=(chamber, side, 1))
        state[0x1478:0x1478 + 140] = bytes(counts[i % 3] for i in range(140))
        follow(app, scene, native, name, native.gameOpenParts, state, people(), steps, way, most)
    print('Custom parts: both screens and the 3D commands match')
