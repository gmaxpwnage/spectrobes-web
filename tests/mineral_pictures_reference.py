"""Overlay 2: the sprite and window callbacks of the mineral tray and the records that show them."""
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, ITEMS, STACK, Screen

STATE, CELLS, ICONS = 0x022121F4, 0x02240000, 0x02240100
SPRITES = (0x020A1864, 0x020A1640, 0x020A14E8, 0x020A1D44, 0x020A1C48, 0x020A1E88, 0x020A1DA8, 0x020A1EC4, 0x020A1E98,
           0x020A19D0, 0x020A191C, 0x020A200C, 0x020A1EF4, 0x020A211C, 0x020A2050, 0x020A21CC, 0x020A2180, 0x020A2400,
           0x020A227C, 0x020A26B8, 0x020A2518, 0x020A2750, 0x020A26C4, 0x020A281C, 0x020A2780)
WINDOWS = 0x020A1438, 0x020A12E8
CASES = 40000


def compare_mineral_pictures(rom, native, cases=CASES, seed=0x020A06A0):
    rng = Random(seed)
    screen = Screen(rom, 2, STATE)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)
    copied = {}

    def erase(at, value, n):
        if 0 <= at - STACK + 0x1000 < 0x1000:
            assert (value, n) == (255, 24)
            copied.clear()
        else:
            assert value == 0
            log((20, at, n))

    def show(source, to, n):
        if 0 <= to - STACK + 0x1000 < 0x1000:
            assert n == 22
            copied['name'] = source
        else:
            log((22, source, to, n))

    def text(buffer, source, mode, columns):
        assert source >= STACK - 0x1000
        rows, x, y, wide, high = (screen.stack(i) for i in range(5))
        assert (wide, high) == (256, 256)
        log((10, buffer, copied.get('name', 0), mode, columns, rows, x, y))

    def icon(zero, mineral, one, layer):
        assert (zero, one) == (0, 1)
        log((24, mineral, layer, screen.stack()))

    screen.install({
        0x020426A4: erase, 0x02042738: show, 0x02020E98: text, 0x02022454: icon,
        0x02022CA0: lambda mineral: mineral % 5, 0x02010A88: lambda: log((23,)),
    })
    lists = 0x11B8C, 0x11B88, 0x11B98
    screen.write(STATE, bytes(128))
    placed = sum(screen.compare_placements(native.mineralPlacementRun, which, entry, STATE - 0x121F4, 0, lists)
                 for which, entry in enumerate((0x020A07B0, 0x020A06A0)))
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        data = bytearray(rng.randbytes(128))
        chosen, scroll = rng.randrange(45), few(0, 48, 96, rng.randrange(351), rng.randrange(351), 350)
        number = few(0, 1, 2, 10, 11, 12, 20, 21, 22)
        pack_into('<I', data, 0, number if callback in (0x020A21CC, 0x020A2400) else rng.randrange(22) if kind else
                  0 if callback == 0x020A19D0 else rng.randrange(2))
        pack_into('<H', data, 4, few(0, 0, 1, 3, 4, 4))
        pack_into('<hh2xh', data, 12, rng.randrange(256), rng.randrange(480), chosen)
        pack_into('<hh', data, 52, scroll, few(scroll, rng.randrange(351)))
        minerals = [few(0, rng.randrange(65), rng.randrange(28, 36), rng.randrange(58, 65)) for _ in range(45)]
        screen.write(CELLS, b''.join(pack('<HH', m, few(0, rng.randrange(12), rng.randrange(200))) for m in minerals))
        screen.write(ICONS, b''.join(pack('<HH', few(0, rng.randrange(65)), rng.randrange(100)) for _ in range(22)))
        for m in set(minerals):
            values = [few(0, 0x7FFF, rng.randrange(-300, 300)) for _ in range(3)]
            screen.write(ITEMS + 80 * m - 20, pack('<3h', *values))
        mode = rng.randrange(3)
        pack_into('<IIhhHhIIi', data, 72, CELLS, ICONS, mode, rng.randrange(5 if mode == 2 else 2),
                  few(0, 0, 1, 0x4000, 0x8000, 0x8001), few(0, 28, 29, 29, 30), BUFFERS, ITEMS, rng.randrange(6))
        for i in range(5):
            pack_into('<I', data, 100 + 4 * i, rng.randrange(1, 65) | few(0, 1 << 28, 1 << 29))
        pack_into('<H', data, 120, few(1, 2, 3, 4, 4, 0x8001, 0x8004, 0) if callback == 0x020A2518 else few(0, 0, 0, 1, 0x100))
        x, y = few((rng.randrange(256), rng.randrange(192)), (rng.randrange(206, 256), rng.randrange(24)),
                   (rng.randrange(238, 256), few(*range(88, 110), *range(170, 192))))
        screen.write(0x02089BD6, pack('<H', few(0, 4, 4, 8, 12)))
        screen.write(0x02089BFC, pack('<hh', x, y))
        screen.write(0x02084602, pack('<H', few(0, 0, 1, 2)))
        item = bytearray(rng.randbytes(68 if kind else 76))
        if kind:
            pack_into('<I', item, 20, rng.randrange(26))
            pack_into('<H', item, 32, rng.randrange(1000))
            place = rng.randrange(22)
            if rng.randrange(2):  # the window that would show the chosen one
                place = chosen % 20 + 2
            pack_into('<II', item, 44, BUFFERS, STATE)
            pack_into('<HH', item, 60, place, few(255, screen.half(ICONS + 4 * place), rng.randrange(65)))
        else:
            pack_into('<ii', item, 20, *(rng.randrange(256) << 16 for _ in range(2)))
            pack_into('<II', item, 48, BUFFERS, STATE)
            arrow = rng.randrange(2)
            words = {0x020A14E8: (208, 0, few(0, 29, 30, 31, 31, 31), 0), 0x020A1C48: (242, few(91, 178), 0, 0),
                     0x020A191C: (0, few(rng.randrange(65), screen.half(ICONS)), 0, 0)}
            pack_into('<4H', item, 64, *words.get(callback, (few(32, 0xFFEC, 0xFFE8), few(20, 21), 0, 0)))
            small = {0x020A14E8: (few(0, 0, 0, 2), 0, 0), 0x020A1C48: (few(255) if not arrow else 1, arrow, rng.randrange(3)),
                     0x020A191C: (0, 1, few(0, 0, 1)), 0x020A1EF4: (few(chosen, 0), few(minerals[chosen], 0), 0),
                     0x020A2050: (arrow, 0, 0), 0x020A26C4: (rng.randrange(5), arrow, 0)}
            item[72:75] = bytes(small.get(callback, (rng.randrange(3), rng.randrange(3), rng.randrange(3))))
        screen.compare(native.mineralPictureRun, kind, callback, item, data, case, ((0x02089C1A, 2),))
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite and window callbacks of the mineral tray, "
          f"{screen.counts['changed']:,} of them changed the record, and {placed} placements")
