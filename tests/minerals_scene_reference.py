"""Overlay 2, 020A0404 and 0209FEB0: choosing minerals for a chamber, from the set-up to the way back."""
from random import Random

from chamber_scene_reference import ChamberMachine, drag, hold
from chambers_scene_reference import B, INSIDE, follow, key, people, state_with, tap, wait
from scene_harness import Compared


class MineralsMachine(ChamberMachine):
    START, FRAME, EXIT = 0x020A0404, 0x0209FEB0, 0x020A1180


def stock(every, seed=5):
    rng = Random(seed)
    return bytes(rng.choice((1, 1, 2, 3, 12, 99)) if i % every == 0 else 0 for i in range(64))


CLEAR, TAKE, BACK, TRAY = (170, 60), (220, 60), (230, 10), (90, 20)
# the stock, the tray before, the pen and buttons
VISITS = {
    'three minerals': (stock(1), (), wait(40) + drag((40, 120), TRAY) + wait(5) + drag((100, 120), TRAY) + wait(3) + drag((150, 170), (130, 60))
                       + wait(60) + drag((33, 22), (100, 140)) + wait(20) + drag((60, 22), (90, 20)) + wait(20) + tap(*TAKE)),
    'the list': (stock(2), (3, 7, 7, 0, 0), wait(40) + hold(248, 184, 4) + wait(6) + tap(248, 184) + wait(6) + tap(248, 97) + wait(6)
                 + drag((248, 110), (248, 165)) + wait(20) + tap(100, 150) + wait(5) + tap(20, 100) + wait(5) + drag((248, 160), (248, 100))
                 + wait(10) + tap(*CLEAR) + wait(20) + tap(*TAKE) + wait(30) + tap(128, 100) + wait(20) + key(B)),
    'too many': (stock(1), (1, 2, 3, 4), wait(40) + drag((40, 120), TRAY) + wait(5) + drag((40, 120), TRAY) + wait(20) + tap(128, 100) + wait(10)
                 + drag((97, 22), (170, 60)) + wait(10) + drag((33, 22), (170, 150)) + wait(20) + tap(*TAKE)),
    'the ones eaten alone': (bytes(38) + b'\3' + bytes(21) + b'\2\2\1\1', (), wait(40) + drag((40, 120), TRAY) + wait(20) + tap(128, 100) + wait(10)
                             + drag((90, 120), TRAY) + wait(20) + drag((130, 120), TRAY) + wait(20) + tap(128, 100) + wait(10) + tap(*BACK)),
    'nothing there': (bytes(64), (), wait(40) + drag((40, 120), TRAY) + wait(5) + tap(*TAKE) + wait(20) + tap(100, 100) + wait(5) + key(B)),
}


def compare_minerals_scene(rom, native, part=slice(None), most=900):
    app, scene = Compared(rom, native), MineralsMachine(rom)
    for name, (own, tray, steps) in list(VISITS.items())[part]:
        state = state_with(last=(1, 0, 1))
        state[0x1504:0x1544] = own
        state[0x1BE0:0x1BE0 + len(tray)] = bytes(tray)
        follow(app, scene, native, name, native.gameOpenMinerals, state, people(), steps, INSIDE, most)
    print('The minerals for a chamber: both screens and the 3D commands match')
