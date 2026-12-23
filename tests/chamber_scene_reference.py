"""Overlay 2, 0209F820 and 0209F4A4: the inside of a chamber of the incubator, from its set-up to the scene after it."""
from struct import pack

from chambers_scene_reference import B, IncubatorMachine, follow, key, people, state_with, tap, wait
from scene_harness import Compared

MINERALS, ROOM, MOVING, PARTS, LIGHTS, EVOLUTION = 0x02074128, 0x02074038, 0x02073FFC, 0x02074074, 0x02073F0C, 0x02074434
hold = lambda x, y, n: [(1, x, y, 0)] * n + [(0, x, y, 0)]


class ChamberMachine(IncubatorMachine):
    START, FRAME, EXIT = 0x0209F820, 0x0209F4A4, 0x0209F6F8
    # the sound, the lid of the console and the interrupts
    SILENT = (0x02048C80, 0x02048C68, 0x02048CC8, 0x02048C98, 0x0202751C, 0x020075C4, 0x020074AC, 0x020073B0, 0x020075B0, 0x02007498,
              0x0200739C, 0x0209A670, 0x02011074, 0x02010B5C)


FLAGS = 317, 318, 321
drag = lambda *path: [(1, x + (u - x) * i // 12, y + (v - y) * i // 12, 0) for (x, y), (u, v) in zip(path, path[1:]) for i in range(12)] \
    + [(0, *path[-1], 0)]


def ready(boxes):
    """The first in the storage has waited long enough and is strong enough to evolve."""
    boxes = bytearray(boxes)
    at = 64 * 3
    boxes[at + 2:at + 16] = pack('<7H', 500, 500, 10, 300, 20, 300, 30)
    boxes[at + 17] = 90
    boxes[at + 20:at + 24] = bytes(4)
    return bytes(boxes)


# the last scene; the light of each chamber; events; minerals; the storage; the pen and buttons; where it leads
VISITS = {
    'just looking': ((0, 0, 7), (0, 1, 2, 3), (), (), people, wait(700) + tap(220, 10), ROOM),
    'minerals': ((1, 0, 7), (0, 1, 2, 3), FLAGS, (), people, wait(120) + tap(205, 175), MINERALS),
    'the status': ((0, 0, 7), (1, 1, 2, 3), FLAGS, (), people, wait(120) + tap(175, 175) + wait(10) + tap(80, 110) + wait(150) + tap(128, 100)
                   + wait(150) + key(B), ROOM),
    'stroking and other lights': ((3, 0, 1), (0, 1, 2, 3), FLAGS, (), people, wait(60) + hold(180, 100, 90) + wait(30) + hold(80, 100, 90)
                                  + wait(20) + tap(240, 155), LIGHTS),
    'parts': ((0, 1, 5), (2, 1, 2, 3), FLAGS, (), people, wait(60) + tap(240, 110) + wait(20) + tap(178, 110), PARTS),
    'one who evolves': ((0, 0, 7), (0, 1, 2, 3), FLAGS, (), lambda: ready(people()), wait(120) + sum((tap(x, y) + wait(4) for y in (80, 100, 120) for x in range(40, 130, 10)), []), EVOLUTION),
    'a meal': ((0, 0, 2), (2, 1, 2, 3), FLAGS, (5, 12, 0, 33, 32), people, wait(60) + drag((85, 10), (90, 60), (60, 90)) + wait(5)
               + drag((107, 10), (180, 60)) + wait(20) + drag((149, 10), (120, 40), (128, 90)) + wait(300) + drag((171, 10), (190, 90)) + wait(900)
               + tap(220, 10), ROOM),
    'back to the minerals': ((0, 0, 2), (0, 1, 2, 3), (), (7,), people, wait(60) + drag((85, 10), (150, 10)) + wait(20) + tap(220, 10), MINERALS),
    'a mineral that evolves': ((0, 0, 2), (0, 1, 2, 3), FLAGS, (61, 62, 0, 0, 0), people, wait(60) + drag((85, 10), (70, 80)) + wait(20), EVOLUTION),
}


def compare_chamber_scene(rom, native, part=slice(None), most=2500):
    app, scene = Compared(rom, native), ChamberMachine(rom)
    for name, (last, lights, flags, tray, stored, steps, way) in list(VISITS.items())[part]:
        state = state_with(lights, last)
        for flag in flags:
            state[8 + flag // 8] |= 1 << flag % 8
        state[0x1BE0:0x1BE0 + len(tray)] = bytes(tray)
        follow(app, scene, native, name, native.gameOpenChamber, state, stored(), steps, way, most)
    print('Inside a chamber: both screens and the 3D commands match')
