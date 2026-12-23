"""Overlay 7, 0209CB8C and 0209EEF8: the stored Spectrobes and the custom parts, from the set-up to the scene after it."""
import ctypes as c
from random import Random
from struct import pack

import items_scene_reference as items
from items_scene_reference import A, B, BACK, BAR, DOWN, NO, UP, YES, Items, drag, key, rest, tap
from lab_scene_reference import STORED
from scene_harness import SAVE

LAB, VIEWER, L = 0x02074A4C, 0x02074B78, 512
CIRCLE = (129, 17)
TABS = [(12 + 24 * i, 10) for i in range(4)]


class Stock(Items):
    START, FRAME, SIZE = 0x0209CB8C, 0x0209EEF8, 0x8CD4


def read(entry, scroll=0):
    """Holds L before the pen goes up."""
    steps = drag(entry, 100, 100, scroll, 0)
    return steps[:-1] + [(*steps[-1][:3], L)] + [(0, 0, 0, L)] * 12 + rest(8)


# What to do with them, how many there are, the progress of the story, and what the player does
VISITS = {
    'looking': (0, 60, 0, drag(0, 60, 100) + read(7) + sum((tap(*TABS[i], after=16) for i in (1, 2, 3, 0)), []) + tap(*DOWN) + tap(*DOWN) + drag(11, 100, 100, 96)
                + tap(*UP) + BAR + BACK, LAB),
    'opening one': (0, 9, 0, drag(20, 100, 100) + read(4) + drag(5, *CIRCLE), VIEWER),
    'back from the viewer': (3, 3, 0, drag(2, 100, 100) + key(B), LAB),
    'releasing': (1, 12, 1, drag(1, *CIRCLE) + tap(*NO) + tap(*YES) + tap(*YES) + rest(10) + drag(1, *CIRCLE) + key(16) + key(32) + key(A) + rest(10) + tap(*TABS[3], after=16)
                  + drag(0, *CIRCLE) + tap(*NO) + tap(*NO) + drag(3, 60, 60) + key(B), LAB),
    'too early': (1, 6, 0, drag(1, *CIRCLE) + rest(6) + tap(120, 90) + drag(0, *CIRCLE) + key(A) + BACK, LAB),
    'parts': (2, 0, 0, drag(0, 60, 100) + drag(6, *CIRCLE) + tap(*TABS[1]) + tap(*DOWN) + tap(*DOWN) + drag(12, 100, 100, 96) + BAR + tap(*UP) + BACK, LAB),
    'nothing': (0, 0, 0, tap(24, 62) + tap(*TABS[2], after=16) + BACK, LAB),
}
KINDS = [n for n in range(1, 23)] + [n for f in range(1, 23) for n in (100 + f, 200 + f)] + [301, 302, 303]


def stored(count, random):
    boxes = bytearray((bytes(32) + b'\xff\xff' + bytes(30)) * 256)
    for i in range(count):
        species = random.choice([n for n in KINDS if n < 23 or 101 <= n < 223])
        r = bytearray(64)
        r[:14] = pack('<7H', species, random.randrange(300), random.randrange(1, 300), 0, random.randrange(200), 0, random.randrange(200))
        r[16:20] = bytes((random.randrange(3), random.randrange(1, 100), 1 | random.randrange(3) << 1, i % 5 == 4))
        r[28:32] = pack('<2H', 30001 + i, 30001 + (i + 3) % (count + 2) if i % 3 else 0)
        r[32:46] = pack('<7H', *(0x21 + random.randrange(40) for _ in range(5)), 0xFFFF, 0)
        boxes[64 * (2 * i + 1):64 * (2 * i + 2)] = r
    return bytes(boxes)


def compare_stock_scene(rom, native, part=slice(None)):
    for name, (purpose, count, story, steps, place) in list(VISITS.items())[part]:
        random, state = Random(name), items.things(story)
        state[0x1478:0x1478 + 138] = bytes(random.choice((0, 1, 5, 23, 99)) for _ in range(138))
        for i in range(6):
            state[STORED + 64 * i + 28:STORED + 64 * i + 32] = pack('<2H', 20001 + i, 30001 + i)
        scene = Stock(rom, purpose)
        scene.boxes = stored(count, random)
        items.play(rom, native, scene, lambda _: native.gameOpenStock(4 if purpose == 3 else purpose), {name: (state, steps, place)}, 1200, scene.boxes)
        if place == VIEWER:
            assert (scene.word(SAVE + items.CHOSEN) - scene.word(SAVE + 0x1120)) // 64 == native.gameChosen(), name
        ours = bytes((c.c_uint8 * 0x4000).from_address(native.gameBoxes()))
        theirs = scene.read(scene.word(SAVE + 0x1120), 0x4000)
        assert ours == theirs, (name, 'storage', [i // 64 for i in range(0x4000) if ours[i] != theirs[i]][:8])
    print('The stored Spectrobes and parts: both screens and the 3D commands match')
