"""Overlay 7, 020CF618 and 020CE264: the player's team on the phone, from its set-up to the scene after it."""
from struct import pack

import items_scene_reference as items
from items_scene_reference import A, B, BUTTONS, MOBILE, PEN, Items, key, rest
from lab_scene_reference import BOXES, STORED

LEFT, RIGHT, L = 32, 16, 512
RUNNING, SELF, BATTLE = 0x02089BA4, 0x020744E8, 0x02074E0C


class Squad(Items):
    START, FRAME, LEAVE, SIZE = 0x020CF618, 0x020CE264, 0x020CDF80, 0x12A7C

    def install(self, stubs=()):
        self.stubs[0x02010B1C] = lambda: setattr(self, 'over', True) or 0
        super().install(stubs)

    def start(self, state):
        super().start(state)
        self.over = False

    def write(self, at, data):
        super().write(at, data)
        if at == items.SAVE:
            super().write(RUNNING, pack('<2I', SELF, SELF))
            super().write(SELF + 0x30, pack('<I', self.argument))

    def frame(self, down, x, y, keys, new):
        self.write(0x02089BA0, pack('<H', down))
        self.write(PEN + 40, pack('<2h', x, y))
        super().frame(down, x, y, keys, new)
        if self.over:
            self.call(self.LEAVE, self.work, count=1000000)


def tap(place, frames=2, after=6):
    return [(1, *place, 0)] * frames + rest(after)


def drag(a, b, keys=0, after=30):
    (x, y), (u, v) = a, b
    return [(1, x + (u - x) * i // 12, y + (v - y) * i // 12, keys) for i in range(13)] + [(1, u, v, keys)] * 3 + rest(after)


PLACES = [(24, 25), (64, 25), (104, 44), (144, 44), (184, 44), (224, 44)]
CHILD, PAGE, TO_CHILD, TO_TEAM, DONE = (72, 44), (194, 8), (150, 8), (100, 8), (230, 6)
YES, NO = (90, 175), (160, 175)
TEAM = [(7, 30, 60, 0, 1002), (106, 40, 40, 2, 1003), (105, 55, 99, 4, 1002), (203, 5, 700, 1, 0xFFFF), (112, 0, 60, 6, 0xFFFF), (221, 12, 80, 5, 1201), (225, 80, 90, 2, 0xFFFF)]
# The kind of visit, the team from the child on as species, health, its limit, look and partner, what the player does
VISITS = {
    'the team changes places': (0, TEAM, rest(40) + tap(PLACES[2]) + drag(PLACES[0], PLACES[1]) + drag(PLACES[3], PLACES[5]) + drag(PLACES[4], (120, 130), L) + drag(PLACES[5], PLACES[0]) + tap(DONE), MOBILE),
    'the child': (0, TEAM, rest(40) + tap(PAGE, after=60) + tap(CHILD) + drag(CHILD, (100, 120), L) + tap(PAGE, after=60) + tap(TO_CHILD, after=60) + tap(TO_TEAM, after=60) + key(B), MOBILE),
    'almost nobody': (0, TEAM[:2], rest(40) + drag(PLACES[0], PLACES[3]) + tap(PLACES[1]) + tap(PAGE, after=60) + tap(CHILD) + key(B), MOBILE),
    'before a course': (1, TEAM, rest(40) + tap(DONE, after=12) + key(RIGHT) + key(LEFT) + tap(NO) + tap(NO) + tap(PLACES[1]) + key(B, 12) + tap(YES) + tap(YES), BATTLE),
}


def compare_squad_scene(rom, native, part=slice(None)):
    for name, (mode, team, steps, place) in list(VISITS.items())[part]:
        state, boxes = items.things(0), bytearray((bytes(32) + b'\xff\xff' + bytes(30)) * 256)
        for i in range(7):
            record = bytearray(32) + b'\xff\xff' + bytes(30)
            if i < len(team):
                species, health, limit, look, partner = team[i]
                record[:14] = pack('<7H', species, health, limit, 5, 20 + i, 7, 110 + i)
                record[16:19] = bytes((i % 3, 4 + 9 * i, look))
                record[28:46] = pack('<9H', 1001 + i, partner, *(0x21 + 3 * i + k for k in range(5)), 0xFFFF, 0)
            state[STORED + 64 * i:STORED + 64 * i + 64] = record
            if i < len(team):  # the storage has them too, but for one
                boxes[64 * (5 * i + 3):64 * (5 * i + 4)] = record if i != 4 else bytes(64)
        items.play(rom, native, Squad(rom, mode), lambda _: native.gameOpenSquad(mode), {name: (state, steps, place)}, 1200, boxes)
    print('The team on the phone: both screens and the 3D commands match')
