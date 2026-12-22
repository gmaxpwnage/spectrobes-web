"""Overlay 5: the sprites of the fossil carousel."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, SAVE, ITEMS = 0x02240000, 0x02260000, 0x02280000
LIST = OBJECT + 0x3198
CASES = 1000


def compare_fossil_pictures(rom, native, cases=CASES, seed=0x020A7968):
    rng = Random(seed)
    screen = Screen(rom, 5, OBJECT)
    items = []

    def sprite(owner, on, x, y):
        screen.check(owner == OBJECT + 0x4B8 and on == 0x07000400)
        items.append((c.c_int32(screen.stack()).value, c.c_int32(x).value, c.c_int32(y).value))
        at = ITEMS + 76 * (len(items) - 1)
        screen.write(at, bytes(76))
        screen.write(at + 20, pack('<2i', x << 16 if x < 0x8000 else c.c_int32(x << 16).value, c.c_int32(y << 16).value))
        return at

    skip = lambda: 0
    screen.install({0x0201D068: sprite, 0x020224F4: skip, 0x02022540: skip, 0x02006424: skip, 0x0201FBD0: lambda: 0x02300000})
    screen.write(0x02089AF4, pack('<I', SAVE))
    out, moved = (c.c_int * 1024)(), (c.c_int * 18)()
    at = lambda field, *i: screen.word(LIST + field + sum(i))
    place = lambda item: tuple(v >> 16 for v in unpack('<2i', screen.read(item + 20, 8)))
    look = lambda item: screen.word(item + 8)
    small = [screen.word(0x020BBC70 + 4 * i) for i in range(10)]
    plain = [screen.word(0x020BBC24 + 4 * i) for i in range(9)]
    for case in range(cases):
        owned = rng.choice((0, 1, 16, 17, 99, rng.randrange(100)))
        records = b''.join(pack('<HBB', rng.randrange(1, 500) if i < owned else 0, rng.randrange(100), rng.randrange(256)) for i in range(99))
        screen.write(SAVE + 4840, records)
        current = rng.choice((0, 98, rng.randrange(99)))
        screen.write(OBJECT, rng.randbytes(0x3400))
        screen.write(LIST, pack('<h', current))
        items.clear()
        screen.call(0x020A7968, OBJECT)
        count = native.fossilSprites(records, current, out)
        made = [tuple(out[i:i + 3]) for i in range(0, 3 * count, 3)]
        assert made == items, (case, current, owned, [p for p in zip(made, items) if p[0] != p[1]][:3], len(made), len(items))

        rest = out[3 * count:3 * count + 105]
        for i in range(9):
            visible, chosen, fresh, tens, ones, x, y, digits_x, digits_y, sign_x, sign_y = rest[11 * i:11 * i + 11]
            fossil, first, second, dot, sign = at(64, 4 * i), at(100, 12 * i), at(104, 12 * i), at(108, 12 * i), at(208, 4 * i)
            if not visible:
                assert all(place(item)[0] == 384 for item in (fossil, first, second, dot, sign))
                continue
            assert look(fossil) == (0x020B3D7C if chosen else plain[i]) and place(fossil) == (x, y)
            assert (look(first), look(second)) == (small[tens], small[ones])
            assert [place(item) for item in (first, second, dot)] == [(digits_x + 6 * n, digits_y) for n in range(3)], (case, i)
            assert place(sign) == (sign_x, sign_y) if fresh else place(sign)[0] == 384
        x, tens, ones, left, right, total = rest[99:]
        assert screen.half(LIST + 4) == total == owned
        assert (look(at(284)), look(at(288))) == (small[tens], small[ones])
        assert [place(at(field))[0] for field in (272, 276, 280, 284, 288, 292, 296)] == \
            [x, x if left else 384, x if right else 384, x - 13, x - 8, x + 2, x + 7]

        direction = rng.choice((-1, 1))
        screen.write(LIST + 6, pack('<h', direction))
        groups = [[at(64, 4 * i), at(100, 12 * i), at(104, 12 * i), at(108, 12 * i), at(208, 4 * i)] for i in range(9)]
        before = [[place(item) for item in group] for group in groups]
        screen.call(0x020A8F80, LIST)
        native.fossilStep(direction, moved)
        for i, group in enumerate(groups):
            assert look(group[0]) == plain[i]
            assert [place(item) for item in group] == [(a + moved[2 * i], b + moved[2 * i + 1]) for a, b in before[i]], (i, direction)
    print(f'Matched {cases:,} layouts of the fossil carousel with one step each')
