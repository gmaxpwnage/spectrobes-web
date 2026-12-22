"""Overlay 2: the sprite and window callbacks of the screen that moves Spectrobes and the records that show them."""
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, Screen

STATE, RECORDS, TABLE, TEXTS = 0x02211BB4, 0x02240000, 0x02250000, 0x02281000
SPRITES = (0x020B12DC, 0x020B1254, 0x020B2C58, 0x020B2BF8, 0x020B1890, 0x020B1840, 0x020B19E4, 0x020B18C0, 0x020B1B84,
           0x020B1A60, 0x020B1D24, 0x020B1C60, 0x020B20A4, 0x020B1E5C, 0x020B266C, 0x020B2570, 0x020B2354, 0x020B2260,
           0x020B24EC, 0x020B2388, 0x020B2998, 0x020B28E8, 0x020B1654, 0x020B1568, 0x020B1818, 0x020B16F4, 0x020B11B0,
           0x020B28D0, 0x020B2848, 0x020B2BE4, 0x020B2B0C, 0x020B2DA0, 0x020B2CBC, 0x020B2E60, 0x020B2E88, 0x020B2DD4,
           0x020B2F2C, 0x020B2EB8)
WINDOWS = (0x020B0928, 0x020B08D4, 0x020B0EB8, 0x020B0E5C, 0x020B0F54, 0x020B0EF8, 0x020B09D4, 0x020B097C, 0x020B0C10,
           0x020B0B88)
CASES = 40000


def compare_moving_pictures(rom, native, cases=CASES, seed=0x020AE1F8):
    rng = Random(seed)
    screen = Screen(rom, 2, STATE)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)

    def icon(zero, species, one, layer):
        assert (zero, one) == (0, 1)
        log((24, species, layer, screen.stack()))

    def clear(value, at, n):  # right after the allocation it is a part of it
        assert value == 0
        if at in screen.sizes and screen.fresh:
            screen.write(at, bytes(n))
        else:
            log((23, at, n))
        screen.fresh = False

    def allocate(heap, size):
        screen.fresh = True
        return screen.allocate(heap, size)

    def fill(channel, at, value, n):
        assert (channel, value) == (3, 0)
        log((23, at, n))

    def erase(at, value, n):
        assert value == 0
        log((20, at, n))

    def load(zero, a, b, message):
        assert (zero, a, b) == (0, 5, 6)
        return message

    screen.install({
        0x02007020: allocate, 0x02007114: allocate, 0x02042598: clear, 0x02042140: fill, 0x020426A4: erase,
        0x02042738: lambda a, b, n: log((22, a, b, n)), 0x02042568: lambda a, b, n: log((21, a, b, n)),
        0x02022718: icon, 0x02022DE8: lambda species: species % 64, 0x0201E184: load, 0x0201FB50: lambda a, b: None,
        0x02021C3C: lambda text, font: screen.check(font == 0) or text * 7 % 61,
        0x020B0508: lambda at, scroll: screen.check(at == STATE + 64) or log((25, scroll)),
    })
    screen.write(0x02089AF4, pack('<I', 0x02260000))
    screen.write(0x02261C64, pack('<II', 5, 6))
    screen.write(0x02089D60, pack('<I', 0x06000000))
    screen.write(TABLE, rng.randbytes(80 * 64))
    screen.write(STATE, bytes(3200))
    lists = 0x11B8C, 0x11B88, 0x11B98
    placed = sum(screen.compare_placements(native.movingPlacementRun, which, entry, STATE - 0x11BB4, 0, lists, 3 - 3 * which)
                 for which, entry in enumerate((0x020AE580, 0x020AE3C4)))
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        if case % 48 == 0:
            records = b''.join(pack('<HH12xBBB9xHH', few(0, rng.randrange(1, 300)), few(0, 1, 100), few(0, 0, 3), rng.randrange(256),
                                    rng.randrange(256), few(0, rng.randrange(1, 90)), few(0, rng.randrange(1, 90))) +
                               pack('<H', few(0, 0xFFFF, 11)) + bytes(30) for _ in range(300))
            screen.write(RECORDS, records)
        data = bytearray(rng.randbytes(3200))
        scroll = few(0, 48, 96, rng.randrange(2419), rng.randrange(400), 2418)
        placing = {0x020B12DC: 9, 0x020B2C58: 2, 0x020B1654: 2, 0x020B0C10: 4, 0x020B0928: 31, 0x020B0EB8: 2, 0x020B0F54: 2,
                   0x020B19E4: 3}.get(callback, 20)
        pack_into('<IHH', data, 0, rng.randrange(placing), few(0, 1, 1, 2, 3, 4),
                  few(0, 0, 1, 3, 4, 8, 32) if callback != 0x020B2388 else few(0, 1, 1, 1))
        index = rng.randrange(20)
        shown = few((scroll // 48 % 4 * 5 + index) % 20 + 11, 11 + rng.randrange(20))
        entry = rng.randrange(1, 257)
        pack_into('<hhhhH', data, 8, rng.randrange(256), few(rng.randrange(3000), scroll + rng.randrange(300), scroll + few(63, 64, 288, 289)), shown, entry, rng.randrange(10))
        frame = rng.randrange(10) if callback != 0x020B2848 else few(0, 1, 2, 3, 4, 5, 9)
        pack_into('<hhhhH', data, 20, rng.randrange(256), rng.randrange(400), shown, entry, frame)
        pack_into('<hhhhH', data, 32, rng.randrange(256), rng.randrange(400), shown, few(entry, rng.randrange(257), 257), few(0, 1, 2, 5, 6, 9))
        pack_into('<hhh', data, 44, few(300, 300, rng.randrange(9)), few(300, rng.randrange(9)), scroll)
        order = [rng.randrange(300) for _ in range(288)]
        pack_into('<257I', data, 1120, *(RECORDS + 64 * i for i in order[:257]))
        pack_into('<31I', data, 2176, *(RECORDS + 64 * i for i in order[257:]))
        pack_into('<I', data, 2304, TABLE)
        data[3161], data[3162] = few(0, 1, 1, 2), rng.randrange(2)
        number = lambda i, at: screen.half(RECORDS + 64 * order[257 + i] + at)
        if callback == 0x020B2388:  # a friend that is there, often in view
            row = max(1, min(255, scroll // 48 * 5 + rng.randrange(-5, 25)))
            friend = few(0, screen.half(RECORDS + 64 * order[row] + 28))
            screen.write(RECORDS + 64 * order[267] + 30, pack('<H', friend))
        x, y = few((rng.randrange(256), rng.randrange(192)), (rng.randrange(212, 256), rng.randrange(24)),
                   (rng.randrange(238, 256), few(*range(88, 112), *range(172, 192))), (rng.randrange(240, 256), rng.randrange(100, 186)))
        screen.write(0x02089BD6, pack('<H', few(0, 4, 4, 8, 12)))
        screen.write(0x02089BFC, pack('<hh', x, y))
        screen.write(0x02084602, pack('<H', few(0, 0, 1, 2)))
        screen.write(0x02089B7E, pack('<H', few(0, 0, 0x1000, 1)))
        item = bytearray(rng.randbytes(68 if kind else 76))
        if kind:
            pack_into('<I', item, 20, rng.randrange(26))
            pack_into('<H', item, 32, rng.randrange(1000))
            place = rng.randrange(31)
            pack_into('<II', item, 44, BUFFERS, STATE)
            pack_into('<HH', item, 60, place, few(number(place, 0), number(place, 28), rng.randrange(65)))
        else:
            pack_into('<ii', item, 20, *(rng.randrange(256) << 16 for _ in range(2)))
            pack_into('<II', item, 48, BUFFERS, STATE)
            chosen_x, chosen_y = int.from_bytes(data[8:10], 'little'), int.from_bytes(data[10:12], 'little')
            pack_into('<iI', item, 56, few(chosen_x, 5), max(chosen_y - scroll, 0))
            if callback == 0x020B2260:
                pack_into('<i', item, 60, chosen_y - scroll)
                item[39] = few(0, 1, 1, 2, 120)
            if callback == 0x020B28E8:
                pack_into('<I', item, 60, scroll + few(72, 73, 215, 216, rng.randrange(60, 230)))
            down, place = rng.randrange(2), rng.randrange(9)
            corner = (index % 5 * 48 + 28, index // 5 * 48 + 100)
            species = number(shown, 0)
            words = {
                0x020B1254: (0, few(number(place, 0), 12), 0, 0), 0x020B2BF8: (down, few(number(down, 0), 12), 0, 0),
                0x020B1A60: (24, 20, few(number(shown, 28), 3), down), 0x020B1C60: (0, few(species, 13), 0, 0),
                0x020B1E5C: (*corner, 0, rng.randrange(40)), 0x020B2570: (*corner, 0, rng.randrange(40)),
                0x020B2388: (few(0, 1, 1), 0, 0, 0), 0x020B28E8: (0, 0, rng.randrange(56), 0),
                0x020B1568: (242, 176 if down else 92, 16, 18 if down else 16), 0x020B16F4: (250, 104, 0, 0),
                0x020B2B0C: (few(0, 1, 2, 5, 6, 9), 0, 0, 0), 0x020B2CBC: (216, 0, 0, down),
                0x020B2DD4: (3, down, rng.randrange(2), 0), 0x020B18C0: (few(20, 16, 12), 22, 0, 0)}
            if callback == 0x020B2DD4:
                pack_into('<H', data, 4, few(3, 3, 1))
            pack_into('<4H', item, 64, *words.get(callback, (0, 0, 0, 0)))
            small = {0x020B1254: (0, 1, place), 0x020B1568: (1 if down else 255, down, rng.randrange(2)),
                     0x020B18C0: (rng.randrange(3), 0, 0)}
            item[72:75] = bytes(small.get(callback, (index, 0, rng.randrange(4))))
        screen.compare(native.movingPictureRun, kind, callback, item, data, case)
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite and window callbacks of the moving screen, "
          f"{screen.counts['changed']:,} of them changed the record, and {placed} placements")
