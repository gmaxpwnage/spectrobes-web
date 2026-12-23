"""Overlay 2, 020AE1F8 and 020ADC98: moving Spectrobes between a chamber, the team and the storage."""
from random import Random
from struct import pack

from chamber_scene_reference import ChamberMachine, drag, hold
from chambers_scene_reference import A, B, INSIDE, LEFT, RIGHT, follow, key, people, state_with, tap, wait
from scene_harness import Compared


class MovingMachine(ChamberMachine):
    START, FRAME, EXIT = 0x020AE1F8, 0x020ADC98, 0x020AF0F0


def crowd(team, listed, seed=3):
    """People in all chambers, some more in the team and the storage."""
    rng, boxes = Random(seed), bytearray(people())
    free = [i for i in range(256) if boxes[64 * i:64 * i + 2] == b'\0\0']
    for n, place in enumerate([*team, *[0] * listed]):
        species = rng.randrange(1, 22) + (0 if place == 1 else rng.choice((100, 200)) if place else rng.choice((0, 100, 200)))
        name = [rng.randrange(26, 78) for _ in range(rng.randrange(1, 9))] + [0xFFFF]
        hp = 0 if n % 7 == 5 else rng.randrange(20, 300)
        at = 64 * free.pop(0 if n % 2 else rng.randrange(len(free)))
        record = pack('<8H4B2I2H', species, hp, max(hp, 50), rng.randrange(101), rng.randrange(5, 200), rng.randrange(101), rng.randrange(5, 200),
                      rng.randrange(101), n % 3, rng.choice((1, 9, 47, 100, 128)), n % 5 == 0 | (n % 4 << 1 if species > 99 else 0), place,
                      rng.randrange(4000), 0, 200 + n, rng.choice((0, 101, 200, 203))) + pack(f'<{len(name)}H', *name)
        boxes[at:at + len(record)] = record
    return bytes(boxes)


CHAMBER, SECOND, TEAM, CHILD, LIST = (98, 18), (150, 18), (51, 62), (230, 62), (24, 120)
# the team, how many are stored, a child has joined, the chamber, the pen and buttons
VISITS = {
    'to the storage and back': ((2, 3, 5), 23, 1, 1, wait(40) + drag(CHAMBER, (40, 120)) + wait(20) + drag((120, 150), SECOND) + wait(40)
                                + drag((72, 120), CHAMBER) + wait(150) + tap(230, 10)),
    'with the team': ((2, 3, 5, 1), 9, 1, 0, wait(40) + drag(SECOND, TEAM) + wait(10) + drag(CHAMBER, TEAM) + wait(20) + tap(100, 150) + wait(10)
                      + drag(CHAMBER, CHILD) + wait(10) + drag((190, 62), CHAMBER) + wait(20) + key(A) + drag((91, 62), CHAMBER) + wait(20) + key(B)),
    'the list': ((2,), 180, 1, 2, wait(40) + hold(250, 184, 4) + wait(10) + tap(250, 184) + wait(10) + tap(250, 100) + drag((250, 110), (250, 150)) + wait(10)
                 + drag((120, 130), CHAMBER) + wait(150) + drag((250, 150), (250, 190), (250, 100)) + wait(10) + tap(100, 180) + wait(130) + key(B)),
    'nobody to fight': ((2,), 5, 1, 3, wait(40) + drag(TEAM, (90, 120)) + drag((22, 62), SECOND) + wait(10) + key(B) + wait(30) + key(RIGHT) + key(LEFT) + wait(10)
                        + tap(180, 178) + wait(5) + tap(180, 178) + wait(30) + key(B) + wait(20) + key(LEFT) + wait(5) + key(A)),
    'too early': ((), 0, 0, 0, wait(40) + drag(CHAMBER, TEAM) + wait(30) + tap(200, 150) + wait(5) + drag(CHAMBER, LIST) + wait(10) + key(B)),
}


def compare_moving_scene(rom, native, part=slice(None), most=1200):
    app, scene = Compared(rom, native), MovingMachine(rom)
    for name, (team, listed, joined, chamber, steps) in list(VISITS.items())[part]:
        state = state_with(last=(chamber, 0, 1))
        state[0x58] = joined
        follow(app, scene, native, name, native.gameOpenMoving, state, crowd(team, listed), steps, INSIDE, most)
    print('Moving Spectrobes: both screens and the 3D commands match')
