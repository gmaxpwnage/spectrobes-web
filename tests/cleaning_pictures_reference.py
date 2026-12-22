"""Overlay 5: the sprites and files of the screen where a fossil is cleaned, and the tools at its start."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, SAVE, ITEMS, NOTHING, TILES = 0x02240000, 0x02260000, 0x02270000, 0x02300000, 0x02280000
FIELD = OBJECT + 0x16000
CASES = 1000


def compare_cleaning_pictures(rom, native, cases=CASES, seed=0x0209DCB8):
    rng = Random(seed)
    screen = Screen(rom, 5, OBJECT)
    items, files, copies, chance = [], [], [], [0]
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))

    def sprite(owner, on, x, y):
        screen.check(owner == OBJECT + 0x4B8)
        items.append((on, signed(screen.stack()), signed(x), signed(y)))
        return ITEMS + 76 * (len(items) - 1)

    skip = lambda: 0
    screen.install({0x0201D068: sprite, 0x0201E3C4: lambda heap, pack_, table, number: files.append((number, screen.stack())),
                    0x0201E184: lambda heap, pack_, table, number: files.append((number, -1)) or NOTHING, 0x02042568: lambda a, b, n: copies.append((a, b, n)),
                    0x0201FBD0: lambda: NOTHING, 0x0201FB50: skip, 0x02042598: skip, 0x020425E4: skip, 0x02021828: skip, 0x02020E98: skip,
                    0x02023870: lambda: NOTHING, 0x02023530: lambda: NOTHING, 0x020A185C: skip, 0x0209F65C: skip, 0x02007A88: lambda n: chance[0]})
    screen.write(0x02089AF4, words(SAVE))
    out = (c.c_int * 512)()
    ints = lambda *v: (c.c_int * len(v))(*v)
    screen.write(0x02089CF0 + 28 * 15, words(TILES, 0, TILES + 0x800)), screen.write(0x02089CF0 + 28 * 13, words(0x06600000))

    def same(kind, on, entry, *values):
        items.clear()
        screen.call(entry, OBJECT)
        n = native.cleaningSprites(kind, ints(*values), out)
        mine = [(on, *out[i:i + 3]) for i in range(0, 3 * n, 3)]
        assert mine == items, (hex(entry), values, [p for p in zip(mine, items) if p[0] != p[1]][:4], len(mine), len(items))

    for case in range(cases):
        # The start
        counts = bytes(rng.choice((0, 0, 1, rng.randrange(256))) for _ in range(32))
        experience = rng.choice((0, 1499, 1500, 4999, 5000, 50000, 65534, rng.randrange(65535)))
        hand = [rng.randrange(9) for _ in range(3)]
        chance[0] = rng.randrange(32)
        screen.write(SAVE + 4096 + 1364, counts)
        screen.write(SAVE + 4334, pack('<H', experience)), screen.write(SAVE + 4340, bytes(hand))
        screen.call(0x02095A00, OBJECT)
        native.cleaningStart(counts, experience, out)
        kit, rank, slabs = list(unpack('<9h', screen.read(FIELD + 0x928, 18))), screen.half(FIELD + 0x880), screen.half(FIELD + 0x93A)
        assert (kit, rank) == (out[:9], out[9]), (experience, chance[0], out[:11])
        assert unpack('<3H', screen.read(FIELD + 0xA22, 6)) == tuple(hand) and screen.half(FIELD + 0xA80) == hand[0]

        # The sprites
        same(0, 0x07000000, 0x0209DA7C, *hand, *kit)
        language, mineral = rng.randrange(6), rng.randrange(2)
        screen.write(SAVE + 7264, words(language)), screen.write(FIELD + 0x850, pack('<H', mineral))
        same(1, 0x07000400, 0x0209DCB8, hand[0], rank, slabs)
        assert screen.half(FIELD + 0xA7C) == native.cleaningLanguage(language)
        if language:  # the first has no words of its own: the original takes what is in its registers
            other, number = rng.randrange(2), rng.choice((0, 7, 10, 100, 105, 999, rng.randrange(1000)))
            screen.write(FIELD + 0x852, pack('<h', other)), screen.write(FIELD + 0x85A, pack('<h', number))
            same(2, 0x07000000, 0x0209ED28, language, number, other)

        x = rng.choice((-8, -7, 256, rng.randrange(-8, 257)))
        screen.write(ITEMS + 20, pack('<i', x << 16))
        screen.call(0x020A1AE0, 0, ITEMS)
        assert unpack('<i', screen.read(ITEMS + 20, 4))[0] >> 16 == native.cleaningRun(x), x

        # The files
        if case < 40:
            traits, before = rng.randrange(1 << 32), rng.randbytes(4096)
            screen.write(OBJECT, bytes(4)), screen.write(FIELD + 0x878, words(SAVE + 0x3000)), screen.write(SAVE + 0x3000 + 76, words(traits))
            screen.write(TILES, before), files.clear(), copies.clear()
            screen.call(0x0209E300, OBJECT)
            count = native.cleaningFiles(out)
            assert [f for f in files if f[1] >= 0] == [tuple(out[2 * i:2 * i + 2]) for i in range(count)], files
            cleared = bytearray(before)
            for half in (0, 2048):
                for row in range(18, 24):
                    cleared[half + 64 * row:half + 64 * row + 56] = bytes(56)
            assert screen.read(TILES, 4096) == bytes(cleared)
            native.cleaningMinerals(c.c_int(traits - (1 << 32) if traits >> 31 else traits), out)
            assert copies == ([(NOTHING + out[2 * i], 0x06600000 + out[2 * i + 1], 512) for i in range(6)] if mineral else []), (hex(traits), copies)
    print(f'Matched {cases:,} starts of the cleaning screen with their sprites')
