"""Overlay 3, 020A8ED8 and 020A7FDC: the picture book's viewer, from its set-up back to the book."""
from random import Random
from struct import pack

import items_scene_reference as items
from items_scene_reference import A, B, Items, key, rest, tap
from lab_scene_reference import Lab

FROM_LAB, FROM_BOOK = 0x02073DE0, 0x02074470
L, R = 512, 256


class Viewer(Items):
    START, FRAME, SIZE = 0x020A8ED8, 0x020A7FDC, 0x12A14

    def __init__(self, rom):
        Lab.__init__(self, rom, 3)
        self.argument = 0

    def frame(self, down, x, y, keys, new):
        self.write(items.PEN + 40, pack('<2H', x, y))
        super().frame(down, x, y, keys, new)


COLOR = [(32, 112), (104, 112), (176, 112)]
BEFORE, AFTER, ON, BACK, LEAVE = (34, 8), (142, 8), (245, 75), (175, 75), (230, 8)
FORMS = tap(*AFTER) + rest(80) + tap(*AFTER) + rest(80)
# The entry, its page, whether everything is known, and what the player does
VISITS = {
    'everything of a family': (4, 0, 1, FORMS + tap(*COLOR[1]) + rest(20) + tap(*ON) + rest(30) + tap(*ON) + rest(30) + tap(*COLOR[2]) + rest(20) + tap(*BACK) + rest(30)
                               + tap(*BEFORE) + rest(80) + tap(*BEFORE) + rest(80) + tap(*LEAVE)),
    'what the player knows': (9, 0, 0, FORMS + sum((tap(*c) + rest(12) for c in COLOR), []) + tap(*ON) + rest(30) + [(0, 0, 0, L)] * 9 + [(0, 0, 0, R)] * 14 + tap(200, 40) + rest(30) + tap(*BEFORE) + rest(80) + key(B)),
    'nobody is known': (12, 0, 0, FORMS + tap(*COLOR[0]) + tap(*ON) + tap(*LEAVE)),
    'a single family': (23, 0, 1, tap(*COLOR[1]) + rest(20) + tap(*ON) + rest(30) + tap(*AFTER) + rest(60) + tap(*LEAVE)),
    'the last family': (24, 0, 1, tap(*COLOR[2]) + rest(20) + tap(*ON) + rest(20) + key(B)),
    'an Ultimate form': (0, 1, 0, rest(70) + [(0, 0, 0, R)] * 12 + rest(30) + tap(*LEAVE)),
    'the last of them': (6, 1, 1, rest(40) + [(0, 0, 0, L)] * 20 + key(B)),
    'three models': (4, 1, 1, rest(90) + key(B)),
}


def compare_viewer_scene(rom, native, part=slice(None)):
    for name, (entry, page, everything, steps) in list(VISITS.items())[part]:
        random = Random(name)
        state = items.things(1)
        known = [random.getrandbits(32) for _ in range(3)] if name != 'nobody is known' else [0] * 3
        if name == 'what the player knows':
            known = [v | 1 << entry | 1 << entry + 1 for v in known]
        state[0x157C:0x1588] = pack('<3I', *known)
        state[0x1588:0x15F0] = random.randbytes(0x68)
        state[0x1BFC:0x1C00] = bytes((entry, page, 1, everything))
        items.play(rom, native, Viewer(rom), lambda _: native.gameOpenViewer(), {name: (state, steps, FROM_LAB if everything else FROM_BOOK)})
    print("The picture book's viewer: both screens and the 3D commands match")
