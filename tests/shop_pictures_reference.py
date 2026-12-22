"""Overlay 3: the sprite and window callbacks of the four shops and the records that show them."""
from random import Random
from struct import pack, pack_into, unpack_from

from screen_harness import BUFFERS, Screen

STATE = 0x02211BB4
VALUES, TEXTS, LAYERS = 0x02260000, 0x02281000, 0x06000000
PLACES = (0x02099410, 0x02099260, 0x0209B260, 0x0209B0B0, 0x0209D524, 0x0209D1C8, 0x020A0730, 0x020A054C)
SPRITES = (0x02096A2C, 0x02096A3C, 0x02096A4C, 0x02096A5C, 0x0209BE8C, 0x0209E6A8, 0x0209E6B8, 0x0209E6C8, 0x0209E6D8,
           0x0209E6E8, 0x0209E924, 0x0209E934, 0x0209E944, 0x020A1660, 0x020A1670, 0x020A1680, 0x0209A294, 0x0209C06C,
           0x0209EB3C, 0x020A1C30, 0x02096BA4, 0x02096A6C, 0x02096C44, 0x02096BE8, 0x02096D38, 0x02096EDC, 0x02096D78,
           0x02096FA8, 0x02096F48, 0x0209762C, 0x020975BC, 0x02097084, 0x020A1F48, 0x02096FC4, 0x020A1E74, 0x02097864,
           0x02097750, 0x020971E8, 0x0209709C, 0x020974EC, 0x02097434, 0x0209734C, 0x02097248, 0x020976C8, 0x020976F0,
           0x0209763C, 0x02097744, 0x02097720, 0x020A1E1C, 0x020A1CA8, 0x0209EBF8, 0x0209EC14, 0x0209E88C, 0x0209E8BC,
           0x0209E8F0, 0x0209E810)
WINDOWS = (0x02097FDC, 0x020980A0, 0x02098274, 0x02098338, 0x0209850C, 0x020985D0, 0x02098690, 0x0209A4E0, 0x0209A42C,
           0x0209A68C, 0x0209A624, 0x0209C324, 0x0209C284, 0x0209C4F4, 0x0209C48C, 0x0209F4F8, 0x0209F458, 0x0209F6C8,
           0x0209F660, 0x020A2538, 0x020A24D0, 0x0209C0E4, 0x0209EEB8, 0x0209C200, 0x0209EFDC, 0x0209A3EC, 0x020A1FDC,
           0x0209A2F0, 0x020A1F60, 0x02097F60, 0x02097AEC, 0x02097A4C, 0x02097A88, 0x0209F198, 0x0209F444, 0x0209F238,
           0x0209F3BC, 0x0209F3D4, 0x0209F3EC, 0x0209F180, 0x0209F1AC, 0x0209F404, 0x0209F314, 0x020A2380, 0x020A2300,
           0x020A2408, 0x020A2384)
CASES = 33000


def compare_shop_pictures(rom, native, cases=CASES, seed=0x02099410):
    rng = Random(seed)
    screen = Screen(rom, 3, STATE)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)
    screen.write(0x02089CF0, b''.join(pack('<I24x', LAYERS + 0x10000 * i) for i in range(26)))
    screen.write(0x02089AF4, pack('<I', 0x02240000))
    icon = lambda which: lambda a, item, one, layer: (screen.check((a, one) == (0, 1))
                                                      or log((24, which, item, layer, screen.stack())))

    def allocate(heap, size):  # the shops leave a new buffer as it is; both sides start from zeros here
        at = screen.allocate(heap, size)
        screen.write(at, bytes(size))
        return at

    screen.install({
        0x02007020: allocate, 0x02007114: allocate,
        0x02042554: lambda a, to, n: screen.check(a == 0) or log((20, to, n)),
        0x02042568: lambda a, b, n: log((21, a, b, n)), 0x02042738: lambda a, b, n: log((22, a, b, n)),
        0x020426A4: lambda a, zero, n: screen.check(zero == 0) or log((23, a, n)),
        0x02021C3C: lambda text, font: text // 8 % 97 + font,
        0x0201E184: lambda a, b, d, message: 0x02280000 + 8 * message, 0x0201FB50: lambda a, b: 0,
        0x02095974: lambda layer, at, palette: log((25, layer, at, palette)),
        0x02022310: icon(0x02022310), 0x020221B8: icon(0x020221B8), 0x02022454: icon(0x02022454),
    })
    placed = 0
    for which, entry in enumerate(PLACES):
        screen.write(STATE, bytes(9984))
        placed += screen.compare_placements(native.shopPlacementRun, which, entry, STATE - 0x11BB4, 0,
                                            (0x11B8C, 0x11B88, 0x11B98))
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    half = lambda: few(0, 1, -1, 7, 12, 99, 100, -40, rng.randrange(-999, 1000))
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        data = bytearray(rng.randbytes(9216))
        page = rng.randrange(4)
        trait = lambda: half() if callback != 0x020A2300 else few(0x7FFF, half())
        for start in range(44, 44 + 4 * 2184, 2184):
            pack_into('<II', data, start, *(STATE + start + 8 + 32 * rng.randrange(68) for _ in range(2)))
        for at in range(44 + 2184 * page + 8, 44 + 2184 * page + 2184, 32):
            pack_into('<hHi4h', data, at, few(0, 0, rng.randrange(1, 300)), rng.randrange(120), rng.randrange(1 << 20),
                      *(trait() for _ in range(4)))
            data[at + 16], data[at + 17], data[at + 19] = rng.randrange(65), rng.randrange(2), rng.randrange(16)
            pack_into('<III', data, at + 20, *(few(0, TEXTS + 8 * rng.randrange(4000)) for _ in range(3)))
        pointer = VALUES + 2 * rng.randrange(8)
        numbered = {0x02096FA8: 3, 0x020A1E1C: 2, 0x0209A68C: 2, 0x0209C4F4: 2, 0x0209F6C8: 2, 0x020A2538: 2}
        pack_into('<IHHHHH', data, 0, rng.randrange(numbered.get(callback, 20)), rng.randrange(6), few(0, 0, 1),
                  few(0, 0, 0, 1), rng.randrange(2), rng.randrange(64))
        pack_into('<h', data, 16, rng.randrange(3))
        data[18], data[20] = page, rng.randrange(2)
        pack_into('<hh', data, 8780, rng.randrange(256), rng.randrange(-20, 200))
        pack_into('<HH', data, 8804, rng.randrange(256), rng.randrange(192))
        pack_into('<h2xh', data, 8816, rng.randrange(529), few(0, 1, rng.randrange(529)))
        screen.write(VALUES, pack('<8h', *(half() for _ in range(8))) + pack('<4I', *(
            few(0, 5, 100, 9999999, 10000000, rng.randrange(1 << 24)) for _ in range(4))))
        screen.write(0x02089BD6, pack('<H', few(0, 4, 8, 12)))
        item = bytearray(rng.randbytes(68 if kind else 76))
        if kind:
            value = VALUES + 16 + 4 * rng.randrange(4)
            of_money = callback in (0x02097A4C, 0x02097A88)
            shown = callback in (0x0209A624, 0x0209C48C, 0x0209F660, 0x020A24D0)
            pack_into('<I', item, 20, rng.randrange(26))
            pack_into('<H', item, 32, rng.randrange(1000))
            pack_into('<IIII', item, 44, BUFFERS, STATE, value if of_money else pointer, few(0, 5, 100))
            pack_into('<HH', item, 60, rng.randrange(2 if shown or callback in (0x02097F60, 0x02097A88, 0x0209C0E4, 0x0209EEB8) else 20),
                      rng.randrange(300))
            if callback in (0x0209F180, 0x0209F404, 0x020A2408, 0x020A2384):
                pack_into('<I', item, 48, pointer)
            if callback == 0x020A2384 and rng.randrange(3) == 0:
                item[60:62] = screen.read(pointer, 2)
            if rng.randrange(3) == 0 and callback in (0x0209A42C, 0x0209A624, 0x0209C48C, 0x0209F660, 0x020A24D0):
                place = unpack_from('<H', item, 60)[0]
                at = (44 + 2184 * page + 8 + 32 * place if callback == 0x0209A42C
                      else unpack_from('<I', data, 44 + 2184 * page + 4 * place)[0] - STATE)
                item[62:64] = data[at:at + 2]
        else:
            pack_into('<II', item, 48, BUFFERS, STATE)
            pack_into('<I', item, 56, pointer if callback == 0x0209E810 else rng.randrange(3))
            pack_into('<4H', item, 64, *(rng.randrange(4) for _ in range(3)), rng.randrange(2))
            if callback == 0x02096A6C:
                pack_into('<HHHH', item, 64, rng.randrange(3), few(0, 1, 2, 0xFFFF, 0xFFFE), rng.randrange(9), rng.randrange(2))
            elif callback == 0x02097750:
                pack_into('<H', item, 68, few(0, 117, 118, 119))
            elif callback == 0x0209763C:
                pack_into('<HH', item, 64, few(3, unpack_from('<H', data, 4)[0]), rng.randrange(2))
            elif callback == 0x02096D78:
                pack_into('<H', item, 64, rng.randrange(20))
            item[72] = rng.randrange(3 if callback == 0x02096A6C else 2)
        screen.compare(native.shopPictureRun, kind, callback, item, data, case)
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite and window callbacks of the shops, "
          f"{screen.counts['changed']:,} of them changed the record, and {placed} placements")
