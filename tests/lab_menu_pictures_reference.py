"""Overlay 6: the pictures of the lab's and the Mobile's menus, which hold two copies of the same code."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, DATA, MAPS, NAMES, PLACES, ITEMS, SHOWN, SHEET = (0x02240000, 0x02244000, 0x02250000, 0x02260000, 0x02280000, 0x022A0000,
                                                          0x022B0000, 0x20000)
LOWER, UPPER = 0x07000400, 0x07000000
CASES = 1500
# addresses of the two copies, then where their objects keep things
MENUS = (dict(backdrop=0x020B192C, name=0x020B13D8, places=0x020B1270, cut=0x020B1374, arrows=0x020B0734, first=0x020B0C78, second=0x020B0EA8,
              data=172, sprites=152, sheet=36, sways=(134, 135, 132, 128), base=(112, 120), arrow=(56, 60), held=184, names=108, marks=16),
         dict(backdrop=0x020B7188, name=0x020B6D5C, places=0x020B6C0C, cut=0x020B6CF8, arrows=0x020B6278, first=0x020B6778, second=0x020B69B4,
              data=136, sprites=116, sheet=36, sways=(98, 99, 96, 92), base=(76, 84), arrow=(60, 64), held=148, names=72, marks=12))


def compare_lab_menu_pictures(rom, native, cases=CASES, seed=0x020B7188):
    rng = Random(seed)
    screen = Screen(rom, 6, OBJECT)
    items, copies = [], []

    def sprite(owner, on, x, y):
        screen.check(owner == DATA)
        items.append((int(on == LOWER), screen.stack(), c.c_int32(x).value, c.c_int32(y).value))
        return ITEMS + 76 * (len(items) - 1)

    def copy(a, to, n):
        copies.append((to, screen.read(a, n)))

    screen.install({0x0201D068: sprite, 0x02042538: copy, 0x02042568: lambda a, b, n: screen.write(b, screen.read(a, n))})
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    maps = rng.randbytes(12 * 1536)
    sheets = rng.randbytes(SHEET), rng.randbytes(SHEET)
    screen.write(MAPS, maps), screen.write(NAMES, sheets[0]), screen.write(PLACES, sheets[1])
    screen.write(0x02089F0C, words(SHOWN))
    out, tiles, shown = (c.c_int * 128)(), (c.c_uint8 * (7 * 2048))(), (c.c_uint8 * 1536)()
    page_places = lambda mobile, page: unpack('<5I', screen.read((0x020D22CC if mobile else 0x020D19A8) + 20 * page, 20))
    for case in range(cases):
        mobile = case % 2
        menu = MENUS[mobile]
        page = rng.randrange(2 if mobile else 3)
        entry = rng.choice([i for i in range(5) if page_places(mobile, page)[i] != 7])
        screen.write(DATA + 334, pack('<hbbh', page, rng.randrange(5), entry, way := rng.randrange(-1, 2)))

        # The backdrop
        frame = rng.randrange(32)
        state = bytearray(rng.randbytes(1700))
        state[:52] = words(*(MAPS + 1536 * i for i in range(12)), 1536)
        state[60:64], state[65] = words(DATA), frame
        screen.write(OBJECT, state)
        screen.call(menu['backdrop'], OBJECT)
        place = page_places(mobile, page)[entry]
        after = native.menuBackdropRun(place, way, frame, maps, shown, out)
        assert screen.read(OBJECT + 64, 2) == bytes([out[0], after]) and screen.read(SHOWN, 1536) == bytes(shown), (menu, place, way, frame)

        # The labels: the name below the ring, those of the places and the one of the place in front
        state = bytearray(rng.randbytes(1700))
        state[menu['data']:menu['data'] + 4] = words(DATA)
        state[menu['sheet']:menu['sheet'] + 4] = words(PLACES)
        for i in range(5):
            state[menu['sprites'] + 4 * i:menu['sprites'] + 4 * i + 4] = words(ITEMS + 76 * i)
        screen.write(OBJECT, state), screen.write(ITEMS, bytes(76 * 8))
        native.menuLabels(mobile, page, entry, *sheets, tiles, out)
        mine = bytes(tiles)
        copies.clear()
        screen.call(menu['name'], OBJECT, 0x06400000, NAMES, 5)
        assert [at for at, _ in copies] == [0x064000A0 + 256 * i for i in range(8)]
        assert b''.join(data for _, data in copies) == mine[:2048], (mobile, page, entry)
        copies.clear()
        screen.call(menu['places'], OBJECT)
        rest = iter(copies)
        for i in range(5):
            place, x, y = out[3 * i:3 * i + 3]
            assert place == page_places(mobile, page)[i]
            at = unpack('<2i', screen.read(ITEMS + 76 * i + 20, 8))
            if place == 7:
                assert at == (0, 256 << 16)
                continue
            assert at == (x << 16, y << 16)
            assert b''.join(next(rest)[1] for _ in range(8)) == mine[2048 * (i + 1):2048 * (i + 2)], (mobile, page, i)
        assert next(rest, None) is None

        # The arrows, and the signs of the Mobile
        step = rng.randrange(8)
        sway = (c.c_int * 6)(step, rng.choice((-1, 1)), rng.randrange(9), 2 * rng.randrange(8))
        a, b, w, d = menu['sways']
        state[a], state[b], state[w:w + 2], state[d:d + 4] = sway[0], sway[1] & 255, pack('<H', sway[2]), words(sway[3] << 16)
        for at, value in zip(menu['base'], (62, 196)):
            state[at:at + 4] = words(value << 16)
        for i, at in enumerate(menu['arrow']):
            state[at:at + 4] = words(ITEMS + 76 * i)
        state[menu['held']:menu['held'] + 4] = words(ITEMS + 0x1000)
        screen.write(OBJECT, state)
        screen.write(ITEMS + 0x1000, b'\1')
        screen.call(menu['arrows'], OBJECT)
        native.menuArrows(sway)
        half = lambda at: unpack('<H', screen.read(at, 2))[0]
        theirs = [screen.read(OBJECT + a, 1)[0], unpack('<b', screen.read(OBJECT + b, 1))[0], half(OBJECT + w), unpack('<i', screen.read(OBJECT + d, 4))[0] >> 16,
                  screen.word(ITEMS + 20) >> 16, screen.word(ITEMS + 96) >> 16]
        assert list(sway) == theirs, (mobile, list(sway), theirs)
        if mobile:
            sign = (c.c_int * 4)(rng.randrange(46), rng.choice((rng.randrange(6), rng.randrange(62))), -6 * rng.randrange(46))
            state[100:115] = words(ITEMS, ITEMS + 76, sign[2]) + pack('<HB', sign[1], sign[0])
            screen.write(OBJECT, state)
            screen.call(0x020B61D8, OBJECT)
            native.menuSigns(sign)
            theirs = [screen.read(OBJECT + 114, 1)[0], half(OBJECT + 112), *unpack('<i', screen.read(OBJECT + 108, 4)),
                      unpack('<i', screen.read(ITEMS + 20, 4))[0] >> 16]
            assert list(sign) == theirs and screen.word(ITEMS + 20) == screen.word(ITEMS + 96), (list(sign), theirs)

        # The sprites
        if case < 40:
            state[menu['names']:menu['names'] + 4] = words(NAMES)
            state[menu['data']:menu['data'] + 4] = words(DATA)
            screen.write(OBJECT, state), screen.write(DATA + 344, words(0x40))
            items.clear(), copies.clear()
            screen.call(menu['first'], OBJECT)
            drawn = [data for _, data in copies]
            assert b''.join(drawn) == mine[6 * 2048:] + mine[:2048]
            screen.call(menu['second'], OBJECT)
            count = native.menuSprites(mobile, page, out)
            made = [tuple(out[i:i + 4]) for i in range(0, count, 4)]
            first = next(i for i, item in enumerate(made) if item[1] == made[-3][1])
            for i, place in enumerate(page_places(mobile, page)):
                if place == 7:  # no such place: the original reads past its table, then hides the sprite
                    assert screen.word(ITEMS + 76 * (first + i) + 24) == 256 << 16
                    items[first + i] = made[first + i]
            assert made == items, (mobile, made, items)
    print(f'Matched {cases:,} frames of the backdrop, the labels and the arrows of the two menus')
