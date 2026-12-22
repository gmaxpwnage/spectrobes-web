"""Overlay 8: the sprite, tile and window callbacks of the scene after a won battle (Seq_BtlRslt)."""
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, STATE, Screen

SAVE, SPECIES, RECORDS, KRAWL, FONT = 0x02240000, 0x02260000, 0x02261000, 0x02262000, 0x06600000
SPRITES = (0x020A3A8C, 0x020A3A90, 0x020A45F8, 0x020A45FC, 0x020A4674, 0x020A4678, 0x020A4798, 0x020A4510, 0x020A41C8,
           0x020A4194, 0x020A428C, 0x020A41EC, 0x020A479C, 0x020A495C, 0x020A48BC, 0x020A4514)
WINDOWS = (0x020A3688, 0x020A368C, 0x020A3760, 0x020A3764, 0x020A3810, 0x020A3814, 0x020A3900, 0x020A3904, 0x020A3CB4,
           0x020A3CB8, 0x020A3F14, 0x020A3F18, 0x020A4F28, 0x020A4F04, 0x020A504C, 0x020A4FDC, 0x020A5174, 0x020A5104,
           0x020A528C, 0x020A522C, 0x020A4CE4, 0x020A4C68, 0x020A5354, 0x020A5358, 0x020A5538, 0x020A553C, 0x020A5644,
           0x020A5648, 0x020A58AC, 0x020A58B0, 0x020A5980, 0x020A5984, 0x020A5A68, 0x020A5A6C)
CASES = 25000


def compare_result_sprites(rom, native, cases=CASES, seed=0x020A1DB8):
    rng = Random(seed)
    screen = Screen(rom, 8)
    log = screen.events.extend

    def palette(row, count, unknown):
        assert count == unknown == 1
        krawl, tile = screen.events[-2:]
        screen.events[-3:] = [21, krawl, tile, screen.stack()]

    def fill(kind, address, value, size):
        assert (kind, value, size) == (3, 0, 512) and screen.events.pop() == 6
        log((22, (address - FONT) // 32))

    screen.install({
        0x02022718: lambda a, number, b, layer: screen.check((a, b) == (0, 1)) or log((20, number, layer, screen.stack())),
        0x02022048: lambda a, number, b, layer: screen.check((a, b, layer) == (0, 1, 12)) or log((21, number, screen.stack())),
        0x02022B60: lambda number: number,
        0x02021FFC: lambda a, row, b, d: screen.check(a == 0) or palette(row, b, d),
        0x02042140: fill,
        0x020A3340: lambda buffer, parts, colors: screen.check(parts == 4) or log((23, buffer, colors & 0xFFFF)),
    })
    screen.write(0x02089AF4, pack('<I', SAVE))
    screen.write(0x02089E40, pack('<I', FONT))
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    few = lambda *values: rng.choice(values)
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        for side in range(2):
            screen.write(SAVE + 0x10CC + 2 * side, pack('<H', side))
            for i in range(3):
                kinds = few(0, 1, 2, 2) if not side else few(0, 1, 2, 3, 3)
                limit = few(1, 80, 999, rng.randrange(1, 1000))
                place = bytearray(112)
                pack_into('<HHHH', place, 44, kinds, rng.randrange(1, 402), few(0, limit, rng.randrange(limit + 1)), limit)
                pack_into('<H', place, 36, rng.randrange(4))
                screen.write(SAVE + 0x990 + 888 * side + 112 * i, bytes(place))
        screen.write(SAVE + 0x10AA, pack('<H', few(0, 0, 1, 2, 3)))
        screen.write(SAVE + 0x10B2, pack('<H', few(32, 33, rng.randrange(60))))
        screen.write(SAVE + 0x1B71, bytes((few(0, 9, 10, rng.randrange(100)),)))
        data = bytearray(rng.randrange(256) for _ in range(156))
        pack_into('<h', data, 0, few(0, 7, 16, 32, rng.randrange(64)))
        for i in range(2):
            screen.write(SPECIES + 80 * i + 28, pack('<H', few(80, 99, 100)))
            screen.write(SPECIES + 80 * i + 78, pack('<H', rng.randrange(1 << 13) << 3 | rng.randrange(4)))
            screen.write(RECORDS + 64 * i, pack('<H', few(0, 1, rng.randrange(402))))
            pack_into('<I', data, 92 + 4 * i, few(0, 1, 1, 1) * (SPECIES + 80 * i))
            pack_into('<I', data, 100 + 4 * i, RECORDS + 64 * i)
            health = few(80, 99, 100, rng.randrange(1, 1000))
            pack_into('<H', data, 8 + 42 * i, few(0, health, rng.randrange(health + 1)))
            pack_into('<H', data, 132 + 2 * i, few(1, 127, 128, rng.randrange(200)))
            for t in range(3):
                shown, need = few(79, 98, 99, 100, 999, rng.randrange(1, 1200)), few(1, 50, 99, 100, 101, rng.randrange(1, 120))
                points = rng.randrange(need + 1)
                at = 8 + 42 * i + 14 * t
                if t:
                    pack_into('<HH', data, at, shown, shown + few(0, 0, 1, 40))
                    pack_into('<H', data, at + 4, shown + few(0, 0, 3))
                pack_into('<HHHH', data, at + 6, points, need, few(points, points + 1, rng.randrange(120)), rng.randrange(9))
            pack_into('<HH', data, 10 + 42 * i, health, health + few(0, 0, 3))
        for i in range(3):
            pack_into('<I', data, 108 + 4 * i, KRAWL + 128 * i)
        pack_into('<h', data, 120, rng.randrange(3))
        money = few(0, 1234567, 9999998, 9999999, (1 << 24) - 1, 1 << 24, -1, rng.randrange(1 << 24))
        pack_into('<ii', data, 124, money, money + few(0, 5, 5000))
        pack_into('<3H', data, 136, *(few(0, 9, 10, 99, 100, rng.randrange(1 << 16)) for _ in range(3)))
        pack_into('<iiI', data, 144, few(0, 5, 70, 100, 9999, 10000, rng.randrange(12000)), few(0, rng.randrange(1, 256)),
                  rng.randrange(6 if callback == 0x020A3A90 else 2 if kind == 0 and callback != 0x020A4514 else 3))
        if kind and callback in (0x020A4F28, 0x020A504C, 0x020A5174, 0x020A528C, 0x020A5984, 0x020A5A6C):
            pack_into('<I', data, 152, rng.randrange(2))
        item = bytearray(rng.randrange(256) for _ in range(68 if kind else 76))
        if kind:
            pack_into('<II', item, 44, BUFFERS, STATE)
            pack_into('<H', item, 60, few(80, 99, 100))
            item[64] = rng.randrange(2)
            rows = (818, 786) if callback == 0x020A3CB8 else (800, 806, 812, 768, 774, 780)
            pack_into('<H', item, 32, few(*rows))
        else:
            pack_into('<ii', item, 0x14, few(34, 194, 100, 244, 12, 156, 256) << 16, few(70, 94, 120, 88, 112, 136) << 16)
            pack_into('<II', item, 0x30, BUFFERS, STATE)
            item[72], item[73] = rng.randrange(2), rng.randrange(3)
        screen.compare(native.resultSpriteRun, kind, callback, item, data, case)
    placed = screen.compare_placements(native.resultPlacementRun, 0, 0x020A1DB8, STATE - 0x11BA4, 152,
                                       (0x11B7C, 0x11B88, 0x11B94))
    unchanged = [hex(a) for _, a in callbacks if not screen.counts[a]]
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite, tile and window callbacks after a won battle: "
          f"{screen.counts['changed']:,} changed the record, {screen.counts['texts']:,} drew a text and "
          f"{screen.counts['sounds']:,} played a sound; {len(unchanged)} callbacks leave it as it is, and {placed} placements")
