"""Overlay 5: the pictures of the naming screen."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, SAVE, ITEMS, NOTHING = 0x02240000, 0x02260000, 0x02280000, 0x02300000
MAPS, SHEETS, TILES = 0x02290000, 0x022A0000, 0x022F0000
KEYS, SLOTS, SHEET = OBJECT + 0x339C, 0x02089CF0, 0x4000
LOWER, UPPER = 0x07000400, 0x07000000
TABLES = [(0xB9390, 600), (0xB8B00, 60), (0xB95E8, 624), (0xB9258, 312), (0xB9168, 240), (0xB9858, 636), (0xB9AD4, 672), (0xB8C2C, 84), (0xB8AD0, 48),
          (0xB83BC, 24), (0xB8ED8, 208), (0xB8D98, 104), (0xB8B8C, 80), (0xB8E00, 106), (0xB9088, 224), (0xB8FA8, 224), (0xB8B3C, 80), (0xB8E6C, 108)]
CASES = 2000


def compare_name_pictures(rom, native, cases=CASES, seed=0x020AA858):
    rng = Random(seed)
    screen = Screen(rom, 5, OBJECT)
    items, files, uploads, flag = [], [], [], [0]
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))

    def sprite(owner, on, x, y):
        screen.check(owner == OBJECT + 0x4B8)
        items.append((on, signed(screen.stack()), signed(x), signed(y)))
        at = ITEMS + 76 * (len(items) - 1)
        screen.write(at, bytes(76))
        screen.write(at + 8, words(screen.stack()))
        screen.write(at + 20, words(x << 16, y << 16))
        return at

    skip = lambda: 0
    show = lambda heap, pack_, table, number: files.append((number, screen.stack()))
    load = lambda heap, pack_, table, number: files.append((number, -1)) or NOTHING
    screen.install({0x0201D068: sprite, 0x0201E3C4: show, 0x0201DFE0: show, 0x0201E184: load, 0x0201DB2C: load, 0x0201E56C: skip, 0x02020E98: skip,
                    0x02020E08: skip, 0x02021828: skip, 0x0201FBD0: lambda: NOTHING, 0x0201FB50: skip, 0x02042598: skip, 0x02042554: skip, 0x02042568: skip,
                    0x020420C4: skip, 0x02022778: lambda: NOTHING, 0x02022684: lambda: NOTHING, 0x0201FD5C: skip, 0x020A4390: lambda: flag[0],
                    0x02040290: skip, 0x020215E4: skip, 0x0202752C: skip, 0x02006424: lambda how, to, at, n: uploads.append((to, at, n)),
                    0x0203B6B0: lambda: TILES})
    screen.write(0x02089AF4, words(SAVE))
    screen.write(SHEETS, rng.randbytes(11 * SHEET))
    data = b''.join(screen.read(0x02000000 + at, n) for at, n in TABLES)
    letters = screen.read(0x020B9D74, 4 * 400)
    grid = unpack('<300h', data[:600])
    out, tiles, map_ = (c.c_int * 512)(), (c.c_uint8 * 2048)(), (c.c_uint16 * 1024)()
    triples = lambda n: [tuple(out[i:i + 3]) for i in range(0, 3 * n, 3)]
    place = lambda item: tuple(v >> 16 for v in unpack('<2i', screen.read(item + 20, 8)))

    for case in range(cases):
        # The card
        renamed = case % 2
        effect = rng.choice((0, rng.randrange(1, 16)))
        traits = rng.randrange(1, 5) | effect << 3 | rng.randrange(10) << 7 | rng.randrange(32) << 11
        changes = [rng.randrange(-2, 3) for _ in range(4)]
        stats = [v for _ in range(3) for v in (rng.randrange(1000), rng.choice((0, 1, 100, rng.randrange(101))), rng.choice((11, 100, rng.randrange(15, 101))))]
        state = bytearray(rng.randbytes(0x3700))
        put = lambda at, how, *v: state.__setitem__(slice(at, at + len(pack('<' + how, *v))), pack('<' + how, *v))
        put(13630, 'H', traits), put(13622, '4b', *changes)
        for i in range(3):
            put((13638, 13642, 13646)[i], 'H', stats[3 * i + 1]), put((13584, 13592, 13600)[i], 'H', stats[3 * i + 2])
        screen.write(OBJECT, state)
        items.clear()
        screen.call(0x020AAAF4 if renamed else 0x020AAE48, OBJECT)
        count = native.nameCard(renamed, traits, pack('4b', *changes), pack('<9H', *stats), out)
        assert [(UPPER, *s) for s in triples(count)] == items, (renamed, hex(traits), stats, triples(count), items)

        # Its numbers and files
        number = lambda: rng.choice((0, 5, 10, 100, 105, 999, rng.randrange(1000)))
        level, digits = rng.randrange(100), [rng.randrange(10), rng.randrange(10)]
        most, health, attack, defense = (number() for _ in range(4))
        grown = rng.randrange(2)
        put(13214, 'H', rng.choice((101, 225)) if grown else rng.choice((1, 100)))
        state[13649], state[13620], state[13621] = level, *digits
        put(13634, 'H', most), put(13636, 'H', health), put(13640, 'H', attack), put(13644, 'H', defense)
        screen.write(OBJECT, state)
        before = rng.randbytes(2048)
        screen.write(MAPS, before)
        slot = 17 if renamed else 15
        for i in range(22):
            screen.write(SLOTS + 28 * i, words(MAPS if i == slot else 0x02310000 + 0x400 * i))
        files.clear()
        screen.call(0x020AB990 if renamed else 0x020ABF8C, OBJECT)
        c.memmove(map_, before, 2048)
        values = [level, health, most, attack, defense, *digits] if renamed else [level, health, attack, defense]
        native.nameNumbers(renamed, (c.c_int * 7)(*values), map_)
        assert screen.read(MAPS, 2048) == bytes(map_), (renamed, values, [(i, a, b) for i, (a, b) in enumerate(zip(unpack('<1024H', screen.read(MAPS, 2048)), map_)) if a != b])
        count = native.nameFiles(0, renamed, grown, out)
        mine = [tuple(out[2 * i:2 * i + 2]) for i in range(count)]
        # The first screen copies four of its files by itself.
        assert mine == files if renamed else ([n for n, _ in mine] == [n for n, _ in files] and
                                              [mine[0], *mine[-2:]] == [f for f in files if f[1] >= 0]), (mine, files)

        # The keyboard
        page = rng.randrange(5)
        shift = rng.randrange((2, 3, 1, 1, 1)[page])
        kind, limit = rng.randrange(3), rng.choice((6, 8, 11))
        length = rng.choice((0, limit, rng.randrange(limit + 1)))
        text = [rng.randrange(1, 300) for _ in range(length)] + [0xFFFF] * (12 - length)
        text = [t if t == 0xFFFF or unpack('<H', letters[4 * t:4 * t + 2])[0] < 11 else 1 for t in text]
        column, row = rng.choice([(i, j) for j in range(5) for i in range(12) if grid[60 * page + 12 * j + i] != -1])
        first = rng.randrange(1000)
        keys = bytearray(400)
        keys[:12] = pack('<6H', kind, 0, 0, page, length, limit)
        keys[12:36], keys[36:42], keys[48:50] = pack('<12H', *text), pack('<3H', shift, column, row), pack('<H', first)
        for i in range(4):
            keys[72 + 4 * i:76 + 4 * i], keys[88 + 4 * i:92 + 4 * i] = words(i), words(16 + i)
        keys[104:148] = words(*(SHEETS + SHEET * i for i in range(11)))
        for i in range(148, 212, 4):
            keys[i:i + 4] = words(ITEMS + 76 * ((i - 148) // 4))
        screen.write(KEYS, keys), screen.write(ITEMS, bytes(76 * 16))
        for i, at in ((10, 0x100000), (19, 0x200000), (20, 0x300000)):
            screen.write(SLOTS + 28 * i, words(at, 0, at))
        item = lambda at: ITEMS + 76 * ((at - 148) // 4)
        uploads.clear()
        for entry in (0x020AEA68, 0x020AEA24, 0x020AE83C, 0x020AE340):
            screen.call(entry, KEYS)
        screen.call(0x020AE20C, OBJECT)
        old = rng.randbytes(2048)
        screen.write(TILES, old), c.memmove(tiles, old, 2048)
        screen.call(0x020ADFE0, KEYS)
        native.nameKeyboard(data, (c.c_int * 8)(page, shift, column, row, length, limit, kind, first), pack('<12H', *text), letters,
                            screen.read(SHEETS, 11 * SHEET) + bytes(5 * SHEET), SHEET, tiles, out)
        assert screen.read(TILES, 2048) == bytes(tiles), (text, limit)
        cursor, caret, tab, lit = triples(4)
        look = lambda at: screen.word(item(at) + 8)
        assert place(item(148)) == cursor[1:], (page, column, row, cursor)
        assert look(148) == cursor[0], (hex(look(148)), hex(cursor[0]))
        assert place(item(208))[0] == caret[1]
        assert place(item(156)) == tab[1:] and look(156) == screen.word(tab[0] + 4 * kind)
        assert place(item(160)) == lit[1:] and look(160) == lit[0]
        if kind != 2:
            assert [place(item(168 + 4 * i))[0] for i in range(10)] == out[12:22], (first, out[12:22])
            assert screen.half(KEYS + 48) == first + 1
        parts = [(0x100000 + out[25 + 3 * i], out[24 + 3 * i], out[26 + 3 * i]) for i in range(out[23])]
        assert [(to, (at - SHEETS) // SHEET, n) for to, at, n in uploads[:-2]] == [(to, 7 + (s - 7) % 2 + 2 if s >= 7 else s, n) for to, s, n in parts]
        assert uploads[-2:] == [(0x200000, out[22], 2048), (0x300000, 16 + out[22], 2048)], (uploads, out[22])

    # What a screen starts with
    for kind in range(3):
        for option in range(2):
            flag[0] = OBJECT if option else 0
            state = bytearray(0x3700)
            state[13212:13214], state[13222:13224], state[13224:13226] = pack('<H', kind), pack('<H', 8), pack('<H', 0xFFFF)
            for i in range(4):
                state[13212 + 104 + 4 * i:13212 + 108 + 4 * i] = words(SHEETS)
            screen.write(OBJECT, state)
            if kind == 2:
                files.clear()
                screen.call(0x020AB264, OBJECT)
                count = native.nameFiles(0, kind, 0, out)
                assert files == [tuple(out[2 * i:2 * i + 2]) for i in range(count)]
            if kind == 2 or option:  # the screen object has to come from the flag's function here
                files.clear(), uploads.clear()
                screen.call(0x020AB450 if kind == 2 else 0x020AB6E8, OBJECT)
                count = native.nameFiles(1, kind, option, out)
                assert [f for f in files if f[1] >= 0] == [tuple(out[2 * i:2 * i + 2]) for i in range(count)], files
                assert [n for n, at in files if at < 0] == out[2 * count:2 * count + 17], files
        items.clear()
        screen.write(OBJECT + 0x339C + 104, words(*[SHEETS] * 11))
        screen.call(0x020AA858, OBJECT)
        count = native.nameSprites(0, kind, out)
        assert [(LOWER, *s) for s in triples(count)] == items, (kind, triples(count), items)
        if kind < 2:
            items.clear()
            screen.call(0x020AC718, OBJECT)
            count = native.nameSprites(1, kind, out)
            assert sorted((UPPER, *s) for s in triples(count)) == sorted(items), (kind, items)
    print(f'Matched {cases:,} cards and keyboards of the naming screen')
