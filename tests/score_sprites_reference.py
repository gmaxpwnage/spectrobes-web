"""Overlay 8: the sprite, tile and window callbacks of the course score (Seq_BtlScore) and the two model viewers."""
import ctypes as c
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, STATE, Screen

SAVE, MAP = 0x02240000, 0x02250000
SPRITES = (0x020A7674, 0x020A765C, 0x020A7554, 0x020A753C, 0x020A6A24, 0x020A6A08, 0x020A7418, 0x020A7414, 0x020A7500,
           0x020A729C, 0x020A7268, 0x020A6BB0, 0x020A6BD4, 0x020A722C, 0x020A71E8, 0x020A6FAC, 0x020A6F8C, 0x020A6EB8,
           0x020A6E9C, 0x020A6E30, 0x020A6E18, 0x020A6DC0, 0x020A6DA4, 0x020A7504)
WINDOWS = (0x020A686C, 0x020A6850, 0x020A6688, 0x020A6668, 0x020A64BC, 0x020A64A0, 0x020A6370, 0x020A6358, 0x020A61B0,
           0x020A6194, 0x020A604C, 0x020A6030, 0x020A5EF4, 0x020A5EDC, 0x020A6CB8, 0x020A6BF8, 0x020A5CA4, 0x020A5B54,
           0x020A5BFC, 0x020A6CBC, 0x020A6BFC, 0x020A5B58, 0x020A5C00, 0x020A5CA8)
VIEWER = 0x020AB7CC, 0x020AB7B4, 0x020AB70C, 0x020AB6F4, 0x020ABC14, 0x020ABBC8, 0x020ABB10
LINEUP = 0x020ADADC, 0x020ADAB8, 0x020AE174, 0x020AE11C, 0x020AD9B0, 0x020AD99C
CASES = 24000


def compare_score_sprites(rom, native, cases=CASES, seed=0x020A8A4C):
    rng = Random(seed)
    screen = Screen(rom, 8)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)
    screen.write(0x02089AF4, pack('<I', SAVE))

    def reward():
        """What 020A5CA8 changed in the save, before the transfer."""
        item = next((i for i in range(120) if screen.read(SAVE + 0x1554 + i, 1)[0] != flags[i]), None)
        if item is not None:
            log((30, item))
        else:
            log((31, int(screen.read(SAVE + 0x1504 + 14, 1)[0] != held)))

    def queue(a, to, b, n):
        if n == 6144:
            reward()
        screen.check(a == 7) or log((8, b, to, n))

    screen.install({
        0x0201E184: lambda a, b, d, e: screen.check((a, b, d, e) == (0, 1, 2, 0x753)) or log((32,)) or 0x02280000,
        0x02013AC0: lambda item: item, 0x02022D04: lambda item: screen.check(item == 61) or 14,
        0x02006424: queue,
    })
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    flags, held = bytes(120), 0
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        if callback == 0x020A5CA8:
            flags, held = bytes(few(0, 0, 1) for _ in range(120)), few(0, 98, 99, 100)
            screen.write(SAVE + 0x1504, bytes(96))
            screen.write(SAVE + 0x1554, flags)
            screen.write(SAVE + 0x1504 + 14, bytes((held,)))
            screen.write(SAVE + 0x1C64, pack('<II', 1, 2))
        elif callback == 0x020A6CBC:
            screen.write(SAVE + 0x1C64, pack('<II', 1, 2))
        data = bytearray(rng.randrange(256) for _ in range(104))
        pack_into('<HH', data, 0, few(0, 0x1FF, rng.randrange(512)), rng.randrange(12))
        data[10] = rng.randrange(7)
        for at in (11, 12, 30, 32, 34, 52):
            data[at] = few(0, 5, 9, 10, 99, 100, rng.randrange(256))
        for at in (14, 56, 60, 80, 84, 88):
            pack_into('<H', data, at, few(0, 9, 500, 9999, 10000, rng.randrange(1 << 16)))
        for at in (16, 36, 44, 64, 72, 92):
            pack_into('<I', data, at, few(0, 7, 99999, 100000, 999999, 1000000, rng.randrange(1 << 20), rng.randrange(1 << 32)))
        pack_into('<H', data, 24, rng.randrange(90))
        pack_into('<I', data, 100, rng.randrange(55 if callback == 0x020A6BFC else 12))
        item = bytearray(rng.randrange(256) for _ in range(68 if kind else 76))
        if kind:
            pack_into('<II', item, 44, BUFFERS, STATE)
        else:
            pack_into('<II', item, 0x30, BUFFERS, STATE)
            item[72], item[73], item[74] = rng.randrange(12), rng.randrange(8), rng.randrange(4)
        screen.compare(native.scoreSpriteRun, kind, callback, item, data, case)
    updated = cases
    lists = 0x11B7C, 0x11B88, 0x11B94
    work = STATE - 0x11BA4
    placed = screen.compare_placements(native.scorePlacementRun, 0, 0x020A8A4C, work, 100, lists)

    for case in range(cases // 4):
        kind, callback = [(0, a) for a in VIEWER + VIEWER[:0]][case % 7] if case % 2 else (1, LINEUP[case // 2 % 6])
        data = bytearray(rng.randrange(256) for _ in range(32 if not kind else 16064))
        settings = lambda: (sheet := rng.randrange(2), rng.randrange(67 if sheet else 69), rng.randrange(16),
                            few(0, 2, rng.randrange(1200)), few(0, 2, rng.randrange(1200)))
        if kind:
            pack_into('<3I', data, 4, *(few(0, 0xFFFFE, 0xFFFFF, 1 << 20, rng.randrange(1 << 20)) for _ in range(3)))
            for i in range(6):
                pack_into('<5H', data, 16 + 2672 * i, *settings())
            pack_into('<I', data, 16048, rng.randrange(4))
        else:
            pack_into('<6H', data, 0, rng.randrange(5), *settings())
        item = bytearray(rng.randrange(256) for _ in range(68))
        pack_into('<II', item, 44, BUFFERS, STATE)
        item[64] = rng.randrange(4)
        screen.compare(native.viewerTileRun, kind, callback, item, data, case)
        updated += 1
    placed += screen.compare_placements(native.scorePlacementRun, 1, 0x020AB160, work, 100, lists)
    screen.write(0x02089EF0, pack('<I', MAP))
    placed += screen.compare_placements(native.scorePlacementRun, 2, 0x020AD320, work, 16048, lists)
    for cell in range(30):
        for shown, entry in enumerate((0x020AE098, 0x020AE014)):
            before = bytes(rng.randrange(256) for _ in range(1024))
            screen.write(MAP, before)
            mine = (c.c_uint8 * 1024).from_buffer_copy(before)
            screen.call(entry, cell)
            native.viewerCursorRun(cell, shown, mine)
            assert bytes(mine) == screen.read(MAP, 1024), (cell, shown)
    print(f"Matched {updated:,} updates of {len(callbacks) + 13} sprite, tile and window callbacks of the course score and "
          f"the model viewers, {screen.counts['changed']:,} of them changed the record, and {placed} placements")
