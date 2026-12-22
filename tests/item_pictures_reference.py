"""Overlay 7: the sprites, the list, the team, the texts, the files and the models of the player's belongings."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

WORK, SAVE, RECORDS, PAPER, FRAMES, TILES, TEXT = 0x02200000, 0x02260000, 0x02250000, 0x02270000, 0x02271000, 0x02272000, 0x02290000
STATE, MORE = WORK + 1256, WORK + 32456
CALLBACKS = (0x02096B54, 0x02096BE8, 0x02096C7C, 0x02096CB4, 0x02097130, 0x02097248, 0x020973A0, 0x02097500, 0x020975F4, 0x02097634, 0x02097678,
             0x020976F0, 0x02097810, 0x02097870, 0x0209789C, 0x020978F4, 0x02097964, 0x02097A68, 0x02097A8C, 0x02097AC0, 0x02097AE4, 0x02097B08,
             0x02097B5C, 0x02097BA4, 0x02097C94, 0x02097DDC, 0x02097E58, 0x02097F34, 0x02098098)
DATA = {0x02096C7C: 4, 0x02096CB4: 2, 0x02096F74: 2, 0x02097500: 20, 0x020976F0: 2, 0x02097964: 2, 0x02097BA4: 3, 0x02097C94: 8, 0x02097DDC: 8,
        0x02097E58: 8, 0x02097F34: 40}
LOOKS = {0x02096B54: (0x020E30CC, 0x020E3090), 0x02096BE8: (0x020E2C7C, 0x020E2CA0), 0x02097130: (0x020E2DCC, 0x020E2B80),
         0x02097248: (0x020E2BA4, 0x020E2E14), 0x020973A0: (0x020E2EB0, 0x020E3108), 0x02097B5C: (0x020E2EC8, 0x020E2F1C)}
signed = lambda v: c.c_int32(v).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def prepare(rom, log):
    screen = Screen(rom, 7, STATE)
    nothing = lambda: 0
    stubs = {a: nothing for a in (0x0209BFEC, 0x02098518, 0x0209A214, 0x0209AE7C, 0x0209C40C, 0x0209860C, 0x0209A290, 0x02099C5C, 0x02098310, 0x0209A0D0,
                                  0x02098404, 0x0209A160, 0x0209ADE0, 0x0201E294, 0x020CAC98)}
    stubs[0x02097054] = lambda: log((51,))
    stubs[0x0209A37C] = lambda: log((50, screen.half(0x02089C9E)))
    return screen, stubs


def compare_item_pictures(rom, native, cases=60000, seed=0x020963EC):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen, stubs = prepare(rom, lambda event: screen.events.extend(event))
    screen.install(stubs)
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9440, words(WORK))
    out = (c.c_int * 1024)()
    placed = 0
    for lists, entry in (((0, 1), 0x020963EC), ((2, 3), 0x02095D50)):
        for kind in lists:
            bar = rng.randrange(111)
            screen.write(WORK + 1256, words(kind)), screen.write(WORK + 2868, words(bar))
            screen.write(0x020E307C, words(0x0201D2F4))  # as in the cartridge
            theirs = []
            count = native.itemSprites(kind, bar, out)
            mine = [tuple(v & 0xFFFFFFFF if i in (3, 4) else v for i, v in enumerate(out[6 * n:6 * n + 6])) for n in range(count)]
            for address, _, x, y, look, _, data in screen.placements(entry, WORK, 1256, {0x0201CFF4: 0x4BC, 0x0201D068: 0x4BC}):
                theirs.append((x, y, look, data))
            # The callbacks are written into the templates just before each sprite; the last one stays.
            last = {r[3]: r[4] for r in mine}
            assert [(r[1], r[2], r[3], r[5]) for r in mine] == theirs, (kind, [p for p in zip(mine, theirs) if p[0][1:4] != p[1][:3]][:3])
            assert all(screen.word(look + 4) == callback for look, callback in last.items()), kind
            placed += count
    shown = [few(*LOOKS.get(a, ())) if a in LOOKS else 0 for a in CALLBACKS]
    digits = [screen.word(0x020E31E4 + 4 * i) for i in range(20)] + [screen.word(0x020E385C + 4 * i) for i in range(81)]
    tabs = [screen.word(0x020E31C4 + 4 * i) for i in range(8)]
    for case in range(cases):
        callback = CALLBACKS[case % len(CALLBACKS)]
        setup = callback == 0x02096CB4 and rng.randrange(3) == 0
        kind, pen, step = rng.randrange(4), rng.randrange(8), rng.randrange(4)
        if callback == 0x02097500 and rng.randrange(3):
            kind = 2
        elif callback >= 0x02097C94 and rng.randrange(3):
            kind = 0
        state = bytearray(1632)
        limit = (136, 328, 808, 472)[kind]
        tab = kind & 1
        state[0:16] = words(kind, step, pen, few(0, 5, 10, 99, 100, rng.randrange(1000)))
        for i in range(99):
            state[16 + 16 * i:32 + 16 * i] = words(i + 1, few(0, 1, 9, 10, 99, 100, 250), rng.randrange(100), rng.randrange(2))
        state[1600:1632] = words(rng.randrange(99), rng.randrange(256), rng.randrange(192), rng.randrange(111), rng.randrange(limit), tab, few(0, 0, 1, 5, 8), 0)
        more = bytearray(304)
        more[28:32], more[272:276] = words(rng.getrandbits(32)), words(rng.randrange(2))
        for i in range(8):
            record = few(0, RECORDS + 64 * i)
            more[144 + 4 * i:148 + 4 * i] = words(record)
            maximum = rng.randrange(1, 1000)
            screen.write(RECORDS + 64 * i, pack('<3H', 1, few(0, 1, maximum, rng.randrange(maximum + 1)), maximum))
            more[176 + 8 * i:184 + 8 * i] = words(few(0, 1, 60, 60, 60, rng.randrange(60)), few(rng.randrange(10), rng.randrange(1000)))
            more[240 + 4 * i:244 + 4 * i] = words(few(0, 1, 2, 2, 3))
        maximum = rng.randrange(1, 1000)
        screen.write(SAVE + 5628, pack('<2H', few(0, maximum, rng.randrange(maximum + 1)), maximum))
        screen.write(MORE, more), screen.write(0x02089BD6, pack('<H', few(0, 4, 1, 5)))
        screen.write(0x02089BE4, pack('<2H', few(rng.randrange(256), rng.randrange(60)), few(rng.randrange(192), rng.randrange(40))))
        look = few(*LOOKS[callback]) if callback in LOOKS else few(*tabs) if callback == 0x02096CB4 else few(*digits)
        script = screen.word(look + 8)
        item = bytearray(rng.randbytes(76))
        item[0:12] = words(look, callback, script + few(0, 104, 8))
        item[24:28] = words(rng.randrange(-20 << 16, 1 << 16))
        item[36:40] = pack('<H2B', rng.randrange(10), few(0, 128), few(1, 2, 20))
        item[52:56] = words(rng.randrange(DATA.get(callback, 1)))
        screen.compare(native.itemPicture, int(setup), 0x02096F74 if setup else callback, bytes(item), bytes(state), 'items', [(MORE, 304)])
    print(f'Matched {placed} sprites of the item screen and {cases:,} updates of its {len(CALLBACKS) + 1} callbacks')


def compare_item_list(rom, native, cases=1200, seed=0x0209A37C):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen, _ = prepare(rom, None)
    log, texts, bones = [], [], []
    layer = lambda number: 0x02089CF0 + 28 * number

    def load(heap, name, table, number):
        log.append(('load', number))
        return 0x02280000 + 16 * number

    icon = lambda heap, number, one, to: screen.check((heap, one) == (0, 1)) or log.append(('icon', number & 0xFFFF, to))
    file = lambda at: (at - 0x02280000) // 16
    text = lambda to, source, mode, columns: texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))
    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        **{a: (lambda heap, first, count, to: log.append(('palettes', first, count, to))) for a in (0x02022234, 0x020220A8, 0x020224B4, 0x02022370)},
        **{a: icon for a in (0x020222B8, 0x02022144, 0x02022540, 0x020223FC)},
        0x02042520: lambda value, to, size: screen.write(to, bytes(size)) or log.append(('clear', to, size)),
        0x020426A4: lambda to, value, size: log.append(('fill', to, value, size)),
        0x02006424: lambda channel, to, source, size: log.append(('queue', to, source, size)),
        0x02020E98: text, 0x02020E08: text,
        0x0201E294: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x0201E3C4: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x020CAC98: lambda owner, number, to: log.append(('file', number, to)),
        0x0201DB2C: load, 0x0201E184: load, 0x0201FB50: lambda: 0, 0x020196C4: lambda: 0, 0x02021C3C: lambda: widths[len(texts) - 1], 0x0201FBD0: lambda: TEXT,
        0x02023588: lambda: 0, 0x02023444: lambda: 0,
        0x0201A594: lambda owner, model, zero, at: log.append(('model', file(at))), 0x0201A3F0: lambda owner, to, at: log.append(('texture', file(at))),
        0x0201A188: lambda owner, model, to, at: log.append(('clip', file(at))), 0x02019DE8: lambda model, to, bone: bones.append(signed(bone)),
        0x02023758: lambda heap, species, one, to: screen.write(to + 78, pack('<H', element)), 0x02021F74: lambda kind, a, b, to: log.append(('player', to)),
        0x020226C0: lambda kind, species, one, to: log.append(('portrait', species, to)), 0x02021EE8: lambda: 0, 0x020225F8: lambda: 0})
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9440, words(WORK)), screen.write(SAVE + 7268, words(1, 2))
    for i in range(22):  # tiles and their size, and the map
        screen.write(layer(i), words(0x06000000 + 0x10000 * i, 32, TILES + 0x800 * i))
    screen.write(layer(20) + 8, words(PAPER)), screen.write(layer(21) + 8, words(FRAMES))
    out = (c.c_int * 512)()
    addresses = {15: TILES + 0x800 * 15, 16: TILES + 0x800 * 16, 17: TILES + 0x800 * 17}

    # The files. The palettes go to the first word of their layer.
    for kind, entry in enumerate((0x0209860C, 0x02098518, 0x02098404, 0x02098310)):
        log.clear()
        screen.write(WORK + 1256, words(kind))
        screen.call(0x020980C8, WORK)
        native.itemFiles(kind, out)
        want = [('file', out[0], TILES), ('file', out[1], 0x06000000 + 0x10000 * 6)] + [('file', out[2 + i], addresses[15 + i]) for i in range(3)]
        got = [entry for entry in log if entry[0] == 'file']
        assert got[:5] == want, (kind, got, want)
        shared = [('file', out[7 + 2 * i], out[8 + 2 * i]) for i in range(7)]
        assert sorted(got[5:]) == sorted([('file', out[5], 1), ('file', out[6], 12), *shared]), (kind, got)

    # The texts
    def panel(which, buffer, lines=True):
        native.itemPanel(which, out)
        number, tile, rows, columns, paper, mode, x, y, size = out[:9]
        assert ('fill', buffer, paper, size) in log, (which, log)
        base = 0x06000000 + 0x10000 * number
        queued = [entry for entry in log if entry[0] == 'queue' and entry[2] >= buffer and entry[2] < buffer + size]
        assert queued == [('queue', base + 32 * (tile + 32 * i), buffer + 32 * columns * i, 32 * columns) for i in range(rows)], (which, queued, out[:9])
        if lines:
            found = [t for t in texts if t[0] == buffer][0]
            assert found[2:] == (mode, columns, rows, x, y, 256, 256), (which, found, out[:9])

    for kind in range(4):
        screen.write(WORK + 1256, words(kind))
        log.clear(), texts.clear()
        screen.call(0x0209ADE0, WORK), panel(0, WORK + 0x7D98)
        assert texts[0][1] == 0x441 + kind
        if kind != 2:
            screen.call(0x0209B748, WORK), panel(2, WORK + 0x5418)
        screen.call(0x0209BA1C, WORK), panel(3, WORK + 0x3C18), panel(4, WORK + 0x3B18)
        log.clear(), screen.call(0x0209B628, WORK), panel(2, WORK + 0x5418, False)
        log.clear(), screen.call(0x0209B978, WORK), panel(3, WORK + 0x3C18, False)
        log.clear(), screen.call(0x0209B114, WORK), panel(1, WORK + 0x4098, False)
        log.clear(), texts.clear()
        widths = [rng.randrange(100) for _ in range(3)]
        screen.call(0x0209B3A8, WORK, 0x500, 1, 2), panel(1, WORK + 0x4098)
        assert [(t[5], t[6]) for t in texts[1:]] == [(native.itemAnswer(i, widths[i]), 28) for i in range(2)], (texts, widths)

    for case in range(cases):
        # The list
        kind = case % 4
        limit, places = (136, 328, 808, 472)[kind], (30, 46, 99, 64)[kind]
        scroll, selected, fossils = rng.randrange(limit), few(-1, rng.randrange(places)), rng.randrange(100)
        first = scroll // 48 * 5
        screen.write(WORK + 1256, words(kind, 0, 0, fossils)), screen.write(WORK + 2856, words(selected, 0, 0, 0, scroll))
        ids = [few(0, 47 + rng.randrange(30) if kind == 0 else rng.randrange(1, 47) if kind == 1 else rng.randrange(1, 64)) for _ in range(places)]
        for i, number in enumerate(ids):
            screen.write(WORK + 1272 + 16 * i, words(number))
        old = rng.randbytes(2048), rng.randbytes(2048)
        screen.write(PAPER, old[0]), screen.write(FRAMES, old[1])
        mine = [(c.c_uint16 * 1024).from_buffer_copy(o) for o in old]
        get = lambda i: ids[i] if i < places else 0
        kinds = [screen.half((0x0206EF74 if kind == 3 else 0x0206F080) + 2 * get(first + i)) for i in range(20)]
        log.clear()
        screen.call(0x0209A37C, WORK)
        native.itemList(kind, scroll, selected, fossils, (c.c_int * 20)(*kinds), screen.ram, *mine, out)
        assert screen.read(FRAMES, 2048) == bytes(mine[1]), (kind, scroll, selected)
        assert screen.read(PAPER, 2048) == bytes(mine[0]), (kind, scroll, fossils)
        expected = []
        for i in range(20):
            entry, tile = out[2 * i:2 * i + 2]
            buffer = WORK + 0x1318 + 512 * i
            expected += [('clear', buffer, 512) if entry == selected else ('icon', get(entry), buffer), ('queue', 0x060A0000 + 32 * tile, buffer, 512)]
        assert [e for e in log if e[0] != 'palettes'] == expected, (kind, scroll, log[:4], expected[:4])

        # Numbers
        value = few(0, 7, 10, 99, 100, 999, rng.randrange(1000))
        numbers = (c.c_uint16 * 3)(), (c.c_uint16 * 4)()
        screen.write(TILES, rng.randbytes(128))
        screen.write(0x023FF000 - 0, words(0))
        native.itemNumbers(value, *numbers)
        screen.write(WORK + 32600, bytes(32)), screen.write(SAVE + 5628, pack('<2H', value, 999))
        log.clear(), texts.clear()
        element = rng.randrange(65536)
        members = [None]
        for i in range(1, 8):
            members.append(few(None, (rng.randrange(1, 200), few(0, rng.randrange(1, 1000)), 999)))
            if members[i]:
                screen.write(RECORDS + 64 * i, pack('<3H', *members[i])), screen.write(WORK + 32600 + 4 * i, words(RECORDS + 64 * i))
        screen.write(addresses[16], bytes(2048))
        screen.call(0x02099C5C, WORK)
        shown = unpack('<1024H', screen.read(addresses[16], 2048))
        queued = [e[1] - 0x06060000 for e in log if e[0] == 'queue']
        for i in range(8):
            member = members[i] if i else (0, value, 999)
            native.itemCard(i, member is not None, member[1] if member else 0, element, out)
            column, line, portrait, name, palette = out[:5]
            assert queued[2 * i:2 * i + 2] == [32 * portrait, 32 * name], (i, queued, out[:5])
            if i:
                assert shown[32 * line + column] == palette << 12, (i, member, element, hex(shown[32 * line + column]))
            low = palette << 12 if i else 0
            for at, health in ((8, member[1] if member else 0), (12, member[2] if member else 0)):
                native.itemNumbers(health, *numbers)
                tiles = shown[32 * line + 96 + column + at:32 * line + 96 + column + at + 3]
                inside = lambda k: i and at + k < 6
                assert all(t == (n & 0xFFF | low if inside(k) else n) for k, (t, n) in enumerate(zip(tiles, numbers[0]))), (i, member, tiles, list(numbers[0]))
        value = few(0x7FFF, 0, value, -value)
        native.itemNumbers(value, *numbers)
        screen.write(WORK + 32576, pack('<6h', *[value] * 6))
        screen.write(addresses[15], bytes(2048))
        screen.call(0x0209AEB4, WORK)
        for line in (6, 9, 12):
            theirs = unpack('<4H', screen.read(addresses[15] + 2 * (32 * line + 3), 8))[::-1]
            assert list(theirs) == (list(numbers[1]) if value != 0x7FFF else [23, 22, 21, 0]), (value, theirs, list(numbers[1]))

        # Models
        number = 47 + rng.randrange(30) if kind == 0 else rng.randrange(501, 523) if kind == 2 else rng.randrange(1, 65)
        flags = rng.getrandbits(32) & ~0x1E00
        look, worn = rng.randrange(3), rng.randrange(4)
        flags = flags & ~0xC0000 | look << 18 | 0x200 << worn
        screen.write(WORK + 2856, words(0)), screen.write(WORK + 1272, words(number)), screen.write(WORK + 3212, words(0))
        screen.write(WORK + 32484, words(flags)), screen.write(WORK + 3956, words(0)), screen.write(WORK + 3536, words(0))
        log.clear(), bones.clear()
        if kind != 1:
            screen.call(0x0209C510, WORK)
            native.itemModel(kind, number, out)
            assert log == [('load', v) for v in out[:3] if v != -1] + [('model', out[0]), ('texture', out[1])] + [('clip', v) for v in out[2:3] if v != -1], (kind, number, log)
        else:
            screen.call(0x0209BFEC, WORK)
            native.itemWorn(worn, look, screen.ram, out)
            clips = [v for v in out[2:6] if v]
            assert log == [('load', v) for v in [*out[:2], *clips]] + [('model', out[0]), ('texture', out[1])] + [('clip', v) for v in clips], (worn, look, log, out[:10])
            assert bones == [b for v, b in zip(out[2:6], out[6:10]) if v and b >= 0], (bones, out[2:10])
            at = WORK + (3956 if worn == 3 else 3536)
            assert screen.word(at) == 1 and unpack('<3i', screen.read(at + 104, 12)) == (0, -0x14000, 0)
    print(f'Matched {cases:,} lists, teams and models of the item screen, with its files and texts')
