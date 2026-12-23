"""Overlay 3: the four shops, from their set-up back to the field."""
from random import Random
from struct import pack

import items_scene_reference as items
from items_scene_reference import A, B, FIELD, key, rest, tap
from viewer_scene_reference import Viewer

ITEMS, TOOLS, EQUIPMENT, MINERALS = range(4)
LEFT, RIGHT = 32, 16
SCENES = ((0x02098FFC, 0x02098A54, 0x13FA0), (0x0209AE4C, 0x0209A8E0, 0x13FA0),
          (0x0209CF50, 0x0209C760, 0x14238), (0x020A02E8, 0x0209FA0C, 0x13FF0))


class Shop(Viewer):
    def __init__(self, rom, kind):
        self.START, self.FRAME, self.SIZE = SCENES[kind]
        super().__init__(rom)


def drag(place, x, y=20, scroll=0, hold=0, after=12):
    a, b = place % 5 * 48 + 24, place // 5 * 48 + 72 - scroll
    return ([(1, a, b, 0)] * (3 + hold) + [(1, a + (x - a) * i // 5, b + (y - b) * i // 5, 0) for i in range(1, 6)]
            + [(1, x, y, 0)] * 6 + rest(after))


YES, NO, BACK, AWAY = tap(60, 170), tap(180, 170), tap(230, 10), (200, 100)
FIVE, THREE, ONE, TOOL = 40, 88, 136, 120
TAB = [tap(23 + 25 * i, 17) + rest(12) for i in range(4)]
BUY, UP, DOWN = key(RIGHT) + key(A), tap(248, 50), tap(248, 187)
BAR = [(1, 247, y, 0) for y in (60, 80, 120, 170, 185, 100, 70)] + rest(4)
# The shop, the money, the events, what the player carries, and the steps
VISITS = {
    'battle items': (ITEMS, 20000, 1, 3, drag(0, FIVE) + YES + YES + rest(40) + drag(3, THREE) + NO + NO + drag(9, *AWAY) + drag(2, ONE, hold=130) + BUY + rest(30) + BACK),
    'too expensive, too many': (ITEMS, 700, 0, 97, drag(0, FIVE) + tap(100, 100) + drag(1, ONE) + BUY + drag(1, ONE) + tap(20, 100) + drag(4, FIVE) + key(LEFT) + key(RIGHT) + key(LEFT) + key(A) + tap(200, 185) + key(B)),
    'tools': (TOOLS, 1 << 22, 1, 0, drag(0, TOOL) + BUY + rest(80) + tap(24, 72) + drag(1, *AWAY) + drag(2, TOOL) + YES + YES + rest(30) + tap(120, 72, 4) + drag(3, TOOL) + NO + NO + BACK),
    'the first equipment': (EQUIPMENT, 1 << 22, 0, 1, rest(12) + drag(0, ONE) + BUY + rest(40) + TAB[1] + drag(0, *AWAY) + drag(1, ONE) + BUY + rest(60) + TAB[3] + drag(0, ONE) + NO + NO + key(B)),
    'all equipment': (EQUIPMENT, 500, 2, 0, rest(12) + drag(2, ONE) + key(A) + tap(200, 185) + TAB[2] + drag(1, *AWAY) + TAB[1] + drag(3, *AWAY) + TAB[3] + drag(2, *AWAY, hold=125) + TAB[0] + tap(72, 72) + BACK),
    'minerals': (MINERALS, 90, 0, 0, drag(0, ONE) + BUY + rest(60) + drag(1, FIVE) + YES + YES + rest(40) + DOWN * 3 + drag(12, *AWAY, scroll=144) + UP + BAR + rest(6) + UP * 2 + drag(3, THREE) + NO + NO + key(B)),
    'keepsakes': (MINERALS, (1 << 24) - 20, 0, 1, BAR + tap(248, 187) * 9 + drag(47, ONE, scroll=384) + key(A) + tap(30, 170) + drag(46, ONE, scroll=384) + key(A) + tap(100, 100) + UP * 3 + BACK),
    'nothing to sell': (MINERALS, 0, 0, -1, tap(24, 72) + DOWN + drag(3, ONE) + BACK),
}


def compare_shop_scene(rom, native, part=slice(None)):
    for name, (kind, money, tier, carried, steps) in list(VISITS.items())[part]:
        random = Random(name)
        state = items.things(1)
        state[0x12E4:0x12E8] = pack('<I', money)
        for number, event in enumerate((191, 227)):
            state[8 + event // 8] = state[8 + event // 8] & ~(1 << event % 8) | (tier > number) << event % 8
        if kind == ITEMS:
            state[0x1554:0x1572] = bytes([carried]) * 30
        elif kind == TOOLS:
            state[0x1554 + 62 - 47:0x1554 + 67 - 47] = bytes((0, 1, 0, 0, 0))
        elif kind == EQUIPMENT:
            state[0x154C:0x1554] = pack('<2I', *((0x00100401, 0x40000000) if carried else (random.getrandbits(32), random.getrandbits(14))))
            if not carried:
                state[0x1574:0x1578] = bytes((3, 0, 0, 0))
        else:
            state[0x1504:0x1544] = bytes((carried >= 0) * random.randrange(0 if not carried else 1, 9) for _ in range(64))
        items.play(rom, native, Shop(rom, kind), lambda _: native.gameOpenShop(kind), {name: (state, steps, FIELD)})
    print('The shops: both screens and the 3D commands match')
