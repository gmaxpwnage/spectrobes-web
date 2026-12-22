"""Overlay 6: the pictures of the Mobile's status screen."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, DATA, SAVE, MAP, TILES, FILES, ITEMS = (0x02240000, 0x02242000, 0x02260000, 0x02264000, 0x02268000, 0x02280000, 0x02250000)
SHOWN, NAMES, ITEM = 0x02270000, 0x02272000, 76
CASES = 6000
SPECIES = [100 * form + family for form in (0, 1, 2) for family in range(1, 23)] + [223, 224, 225]


def compare_models(rom, native, cases, rng):
    """020B8C88, 020B9754 and 020B8E20"""
    screen = Screen(rom, 6, OBJECT)
    log = []

    def load(heap, pack_, table, number):
        log.append(number)
        return FILES

    def bone(model, clip, number):
        log.extend(((clip - model - 276) // 32, number))

    skip = lambda *a: 0
    screen.install({0x0201E184: load, 0x0201DB2C: load, 0x0201A594: skip, 0x0201A3F0: skip, 0x020196C4: skip, 0x0201A188: skip,
                    0x02019DE8: bone, 0x0201FB50: skip, 0x0201A288: skip, 0x0201A144: skip, 0x0201A2E0: skip})
    screen.write(0x02089AF4, pack('<I', SAVE))
    out = (c.c_int * 64)()
    signed = lambda v: c.c_int32(v).value

    def expect(row, color, texture=-1):
        if not row:
            return []
        return out[:native.mobileModelRun(screen.read(row, 64), color, texture, out)]

    for case in range(cases):
        slot, data = case % 8, bytearray(rng.randbytes(0x800))
        data[332:334] = pack('<h', slot)
        for i in range(8):
            data[340 + 116 * i:344 + 116 * i] = pack('<I', max(i - 1, 0))
        screen.write(DATA, data)
        species, color, flags = SPECIES[case // 8 % len(SPECIES)], rng.randrange(3), rng.randrange(8)
        flags = min(flags, 5)
        screen.write(SAVE + 0x1124 + 64 * max(slot - 1, 0), pack('<8H', species, *[1] * 7) + bytes([color, 5, flags, 0]))
        angle = rng.randrange(65536)
        state = bytearray(1000)
        state[12:14] = state[416:418] = pack('<H', angle)
        state[816:820] = pack('<I', DATA)
        screen.write(OBJECT, state)
        log.clear()
        traits = lambda at: unpack('<i', data[at:at + 4])[0]
        screen.call(0x020B8C88, OBJECT)
        glove = lambda n: screen.word((native.mobileGloves(n) & 0xFFFFFFFF) + 4 * native.mobileModelLook(traits(1344 + 80 * n)))
        if slot:
            row = screen.call(0x02022EAC, species)
            part = screen.word(row + 152 + 16 * (flags >> 1 & 3))
            expected, size = expect(row, color) + expect(part, color), native.mobileModelScale(screen.call(0x02022E44, species))
            scales = [OBJECT + 16] + [OBJECT + 420] * bool(part and screen.half(part))
            for at in scales:
                assert unpack('<3i', screen.read(at, 12)) == (size,) * 3
                assert unpack('<2i', screen.read(at + 52, 8)) == (-32768, -53248)
        else:
            expected = expect(0x020813C0, 0, native.mobileModelLook(traits(1584))) + expect(glove(0), 0)
        assert log == expected, (slot, species, color, flags, log, expected)
        screen.call(0x020B8E20, OBJECT)
        assert screen.half(OBJECT + 12) == angle - 100 & 0xFFFF
        for n in range(3):
            log.clear()
            screen.call(0x020B9754, OBJECT, n)
            assert log == expect(glove(n), 0), n


def compare_mobile_pictures(rom, native, cases=CASES, seed=0x020BA40C):
    rng = Random(seed)
    screen = Screen(rom, 6, OBJECT)
    log, texts, clears, items = [], [], [], []

    def load(heap, pack_, table, number):
        log.append(number)
        return MAP if number in (0x5C3, 0x5BF, 0x5BE) else FILES

    def load_to(heap, pack_, table, number):
        log.append(number)

    def text(to, source, mode, columns):
        screen.check(mode == 2 and [screen.stack(i) for i in range(5)] == [1, 0, 0, 8 * columns, 8])
        texts.append((to - TILES, screen.read(source, 8), columns))

    def part(heap, number, one, to):
        screen.check((heap, one) == (0, 1))
        parts.append(number)
        screen.write(to, NAME)

    def sprite(owner, on, x, y):
        screen.check(owner == DATA)
        at = ITEMS + ITEM * len(items)
        items.append((on, screen.stack(), c.c_int32(x).value, c.c_int32(y).value))
        return at

    skip = lambda *a: 0
    clear = lambda to, value, size: clears.append((value, to - TILES, size))
    screen.install({0x0201E184: load, 0x0201DB2C: load, 0x0201E294: load_to, 0x0201E3C4: load_to, 0x0201DFE0: skip, 0x0201FB50: skip,
                    0x02006424: skip, 0x02020E98: text, 0x02023394: part, 0x020426A4: clear, 0x0201D068: sprite,
                    0x02042738: lambda a, b, n: screen.write(b, screen.read(a, n)),
                    0x02022638: lambda a, i, on, n: log.append((i, screen.stack())), 0x02022718: skip, 0x02021F28: skip,
                    0x02021FB4: skip, 0x02022D14: skip, 0x02022270: skip, 0x02022310: skip, 0x0202752C: skip})
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    screen.write(0x02089AF4, words(SAVE))
    screen.write(OBJECT + 108, words(DATA))
    out = (c.c_int * 512)()
    NAME = rng.randbytes(54)
    parts = []
    few = lambda *v: rng.choice(v)
    bars = {screen.word(0x020DA99C + 4 * i): i for i in range(80)}
    numbers = lambda n: rng.randrange(few(10, 100, 1000, 65536)) if n else 0
    for case in range(cases):
        # The panel of a field: 020BB880
        shown, slot = rng.randrange(8), rng.randrange(8)
        kind = min(slot, 2)
        data = bytearray(rng.randbytes(0x800))
        data[332:336] = pack('<hh', shown, slot)
        for i in range(8):
            data[340 + 116 * i:344 + 116 * i] = pack('<I', max(i - 1, 0))
        ready = rng.randrange(2)
        sixth = rng.randrange(2)
        data[1752:1764] = words(rng.randrange(2), ready, 0)
        equipment = 0x4F4
        if not sixth:
            data[equipment + 402:equipment + 404] = b'\xff\xff'
        for at in (62, 140, 228, 304):
            data[equipment + at:equipment + at + 2] = pack('<H', few(0, numbers(1)))
        screen.write(DATA, data)
        save = bytearray(rng.randbytes(0x1C70))
        experience = few(0, 1499, 1500, 5000, 65535, rng.randrange(65536))
        money = few(0, 5, 12345, 9999999, 10000000, rng.randrange(1 << 31))
        save[4334:4336], save[4836:4840] = pack('<H', experience), words(money)
        for at in range(0x1124, 0x1124 + 7 * 64, 64):
            most = rng.randrange(1, few(10, 100, 999, 1500))
            species = few(rng.randrange(1, 30) + 100 * rng.randrange(1, 3), rng.randrange(223, 230), 225, rng.randrange(1, 30))
            save[at:at + 16] = pack('<8H', species, few(0, most, rng.randrange(most + 1)), most, 0, numbers(1), 0, numbers(1), 0)
        player_most = rng.randrange(1, 1000)
        save[5376 + 252:5376 + 256] = pack('<HH', rng.randrange(player_most + 1), player_most)
        screen.write(SAVE, save)
        half = lambda block, at: unpack('<H', block[at:at + 2])[0]
        map_ = rng.randbytes(0x800)
        screen.write(MAP, map_), screen.write(0x02089CF0, words(*[0x06000000] * 160))
        screen.write(FILES + 0x14A, b'\x00\x00')
        panel = [0] * 16
        panel[5:8] = [TILES] * 3
        screen.write(OBJECT + 20, words(*panel)), screen.write(OBJECT + 108, words(DATA))
        log.clear(), texts.clear(), clears.clear(), parts.clear()
        screen.call(0x020BB880, OBJECT)
        record, species = 0x1124 + 64 * max(slot - 1, 0), 344 + 116 * slot
        if kind == 0:
            rank = screen.call(0x02013A68)
            values = [money, rank, half(save, 5376 + 254), *(half(data, equipment + at) for at in (62, 140, 228, 304)), sixth]
        else:
            values = [half(save, record), half(save, record + 2), half(save, record + 4), half(save, record + 8), half(save, record + 12),
                      save[record + 17], data[species + 68], data[species + 69]]
        mine_map = (c.c_uint16 * 1024).from_buffer_copy(map_)
        count = native.mobilePanelRun(kind, (c.c_int * 8)(*(c.c_int32(v).value for v in values)), mine_map, out)
        mine = list(out[:count])
        assert log == mine[:4], (kind, log, mine[:4])
        assert screen.half(FILES + 0x14A) == (0 if ready else 31)
        assert mine[4] == screen.word(0x020DA390 + 4 * kind) and mine[5] == screen.word(0x020DA3B4 + 4 * kind)
        assert clears == [(mine[6], mine[7], mine[8]), tuple(mine[9:12])], (clears, mine)
        expected = []
        for offset, what, index, columns in zip(*[iter(mine[12:])] * 4):
            if what == 4:
                at = equipment + 80 * index + 2
                letters = bytes(data[at:at + 8])
            elif what == 2:
                letters = NAME[26:34]
                assert parts == [native.mobilePart(values[0], save[record + 18])], (values, parts)
            else:
                letters = bytes({0: save[record + 32:record + 40], 1: data[species + 2:species + 10], 3: data[species + 80:species + 88]}[what])
            expected.append((offset, letters, columns))
        assert texts == expected, (kind, values, texts, expected)
        assert screen.read(MAP, 0x800) == bytes(mine_map), (kind, values)

        # The mark of a field: 020BB7E8
        screen.write(OBJECT + 12, words(MAP, 0x600))
        screen.write(SHOWN, bytes(0x800))
        screen.call(0x020BB7E8, OBJECT, SHOWN, screen.word(0x020DA720 + 4 * slot))
        target = (c.c_uint16 * 1024)()
        native.mobileField(target, mine_map, 0x600, slot)
        assert screen.read(SHOWN, 0x800) == bytes(target)

        # The sprites: 020BA7C4 and 020BA40C
        sprites = bytearray(500)
        sprites[440:444] = words(DATA)
        for what, entry in enumerate((0x020BA7C4, 0x020BA40C)):
            screen.write(OBJECT, sprites)
            items.clear(), log.clear()
            screen.call(entry, OBJECT)
            hp = [half(save, 5628), half(save, 5630)] + [half(save, 0x1124 + 64 * i + at) for i in range(7) for at in (2, 4)]
            elements = [data[344 + 116 * i + 78] & 7 for i in range(8)]
            count = native.mobilePlaces(what, ready, (c.c_int * 16)(*hp), (c.c_int * 8)(*elements), out)
            mine, theirs = [tuple(out[4 * i:4 * i + 4]) for i in range(len(items))], items
            assert mine == theirs, (what, ready, [(a, b) for a, b in zip(mine, theirs) if a != b][:4])
            sprites = bytearray(screen.read(OBJECT, 500))
            pointer = lambda at: unpack('<I', sprites[at:at + 4])[0]
            if what == 0:
                rest = out[4 * len(items):count]
                assert rest[:8] == [bars[screen.word(pointer(156 + 32 * i) + 8)] for i in range(8)]
                assert [v << 12 & 0xFFFF for v in rest[8:]] == [screen.half(pointer(384 + 4 * i) + 46) for i in range(1, 8)], (hp, elements, rest)
            else:
                assert count == 4 * len(items)

        # What the pictures show of a Spectrobe: 020BA0B0, 020B9E80
        if shown:
            at = 344 + 116 * shown
            ratings = [rng.randrange(-2, 3) for _ in range(4)]
            traits = rng.randrange(8) | rng.randrange(10) << 7 | rng.randrange(32) << 11
            screen.write(DATA + at + 70, pack('<4b', *ratings)), screen.write(DATA + at + 78, pack('<H', traits))
            screen.write(OBJECT + 458, pack('<h', shown))
            log.clear()
            screen.call(0x020BA0B0 if shown == 1 else 0x020B9E80, OBJECT)
            native.mobileTraits(min(shown, 2), traits, half(save, 0x1124 + 64 * (shown - 1) + 2), (c.c_int8 * 4)(*ratings), out)
            look = lambda at: screen.word(pointer(at) + 8)
            if shown == 1:
                theirs = [log[0][0], look(24), look(16), *(look(28 + 4 * i) for i in range(4))]
            else:
                theirs = [log[0][0], look(52)]
                for i in range(4):
                    theirs += [look(56 + 4 * i), screen.word(pointer(56 + 4 * i) + 24) >> 16]
            assert out[:len(theirs)] == theirs, (shown, traits, ratings, out[:len(theirs)], theirs)

        # What is left out of the frame: 020B9A84
        pictured = few(shown, slot)
        screen.write(OBJECT + 458, pack('<h', pictured))
        for i in range(120):
            screen.write(ITEMS + ITEM * i + 38, b'\x00')
        screen.call(0x020B9A84, OBJECT)
        hide = (c.c_uint8 * 8)()
        text_up = unpack('<I', data[1752:1756])[0]
        native.mobileHidden(shown, slot, pictured, text_up, sixth, hide)
        off = lambda at: screen.read(pointer(at) + 38, 1)[0]
        theirs = [off(424), off(0), off(4), off(8), off(12), off(44), off(56), screen.read(pointer(56) + 43, 1)[0]]
        assert list(hide) == theirs, (shown, slot, pictured, text_up, sixth, list(hide), theirs)
        assert {off(12 + 4 * i) for i in range(8)} == {theirs[4]} and {off(44 + 4 * i) for i in range(3)} == {theirs[5]}
        assert {off(56 + 4 * i) for i in range(4)} == {theirs[6]}

        # The button to go back: 020B9D14
        blinks = rng.randrange(11)
        screen.write(OBJECT + 460, bytes([blinks])), screen.write(OBJECT + 456, b'\x02')
        screen.write(pointer(416) + 36, b'\x01\x00')
        screen.call(0x020B9D14, OBJECT)
        assert screen.word(pointer(416) + 8) == native.mobileBack(blinks) & 0xFFFFFFFF
        assert screen.read(OBJECT + 460, 1)[0] == (blinks + 1 if blinks < 10 else 0)
    compare_models(rom, native, max(cases, 1000), rng)
    print(f'Matched {cases:,} panels of the status screen with their sprites')
