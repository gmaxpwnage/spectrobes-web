"""Overlay 6: the sprites over the title's menu."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, pack_into, unpack

from screen_harness import Screen

SCENE, ITEMS, PICTURES = 0x02240000, 0x02250000, 0xA78
SIZE, COUNT = 0x2000, 18
LAYOUT = (0, 4, 0x20, 0x24, 0x28, 0x64, 0x68, 0x6C, 0xA4, 0x80, 0x84, -0x28, -0x24, -0x20, -0x1C, -0x18)
CASES = 40000
SCRIPTS = (0x020D8C90, 0x020D8D20, 0x020D8D44, 0x020D8D68)


def compare_menu_pictures(rom, native, cases=CASES, seed=0x020A10A8):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    asked, counts = [], Counter()
    screen.install({a: (lambda s: lambda *r: asked.append(s))(s) for a, s in ((0x020A18D4, 1), (0x020A1720, 4), (0x020A11EC, 9))})
    few = lambda *values: rng.choice(values)
    signed = lambda bound: rng.randrange(-bound, bound)
    for case in range(cases):
        # A new scene, or the next frame of the last one
        if case % 8 == 0:
            what = few(0, 0, 0, 0, 1, 2, 3, 4)
            page, count = rng.randrange(3), rng.randrange(1, 4)
            data = bytearray(rng.randbytes(SIZE))
            items = bytearray(rng.randbytes(76 * COUNT))
            for i in range(COUNT):
                pack_into('<ii', items, 76 * i + 20, signed(400) << 16, signed(300) << 16)
                pack_into('<H', items, 76 * i + 36, few(1, 17, 18, 19, 20))
            for i, at in enumerate(LAYOUT):
                absent = i in (0, 9) and rng.randrange(3) == 0 or i >= 11 and what in (0, 2) and rng.randrange(3) == 0
                pack_into('<I', data, PICTURES + at, 0 if absent else ITEMS + 76 * i)
            stage = few(*range(9))
            if data[PICTURES:PICTURES + 4] == bytes(4) and stage in (1, 5, 6):
                stage = 2
            base = PICTURES
            data[base + 9] = sway = rng.randrange(8)
            data[base + 8] = few(1, 255) if 0 < sway < 7 else 0
            pack_into('<Hi', data, base + 10, rng.randrange(8), 2 * sway << 16)
            pack_into('<i', data, base + 16, signed(300) << 16), pack_into('<i', data, base + 24, signed(300) << 16)
            for i in range(3):
                data[base + 0x70 + i], data[base + 0x74 + i] = few(0, 0, 1, 2), rng.randrange(4)
                pack_into('<h', data, 0xB54 + 752 * i + 626, rng.randrange(-1, 4))
            pack_into('<I', data, base + 0x78, rng.randrange(2))
            data[base + 0x7C], data[base + 0x7D], data[base + 0x7E], data[base + 0xA0] = rng.randrange(3), rng.randrange(3), few(0, 4, 5, 6, 255), stage
            data[0x1E14], data[0x1C86] = page, few(0, 1, 1, 2)
            pack_into('<I', data, 0x1E1C, count)
            pack_into('<h', data, 0x1C60, signed(5)), pack_into('<h', data, 0x1C68, few(-1, 1))
            cursor = rng.randrange(3)
            screen.write(0x020E0AD0, pack('<H', cursor))
        else:
            data, items = bytearray(screen.read(SCENE, SIZE)), bytearray(screen.read(ITEMS, 76 * COUNT))
            if what in (3,):
                what = 0
            for i in (5, 6, 7):  # the scripts run on
                pack_into('<H', items, 76 * i + 36, unpack('<H', items[76 * i + 36:76 * i + 38])[0] + rng.randrange(6) & 63)
        screen.write(SCENE, data), screen.write(ITEMS, items)
        asked.clear()
        mine, mine_items = (c.c_uint8 * SIZE).from_buffer(data), (c.c_uint8 * len(items)).from_buffer(items)
        other = native.menuPicturesRun(what, mine, mine_items, ITEMS, cursor)
        screen.call((0x020A10A8, 0x020A1420, 0x020A2388, 0x020A23B4, 0x020A23E4)[what], SCENE)
        for name, a, b in (('scene', bytes(mine), screen.read(SCENE, SIZE)), ('items', bytes(mine_items), screen.read(ITEMS, len(items)))):
            assert a == b, (case, what, name, page, count, stage, [(hex(i), x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y][:12])
        assert ([other] if other else []) == asked
        counts[what] += 1
    print(f'Matched {cases:,} updates of the title menu\'s arrows, labels, icons and letters, {counts[0]:,} of them whole frames')
