"""Overlay 7: the sprites, files, texts and numbers of the trade offers, and the callbacks of the sprites."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import ITEM, Screen

SCENE, WORK, SAVE, SIGNAL, MAPS, OWN, ENTRY, TEXT = 0x02200000, 0x02210000, 0x02230000, 0x02290000, 0x02270000, 0x020E9BA0, 0x02250000, 0x02280000
RECEIVED = SAVE + 0x1B20
CALLBACKS = (0x020CB018, 0x020B7DB4, 0x020B7E74, 0x020B7F34, 0x020B75F8, 0x020B6D34, 0x020B6E84, 0x020B77E0, 0x020B789C, 0x020B7958, 0x020B7A14, 0x020B7AD0,
             0x020B7B8C, 0x020B7C48, 0x020B7FF4, 0x020B804C, 0x020B7D04, 0x020BC4F0, 0x020B6CA8, 0x020B7078, 0x020B7118, 0x020B724C, 0x020B7388, 0x020B7410,
             0x020B7498, 0x020B755C, 0x020B7740, 0x020BBB34, 0x020BBC80, 0x020BBD5C, 0x020BBDD4, 0x020BBE50, 0x020BC040, 0x020BC178, 0x020BC2F0, 0x020BC47C,
             0x020BC548, 0x020BC718, 0x020BC7A4, 0x020BC824)
DATA = {0x020B75F8: 2, 0x020B6D34: 2, 0x020B6E84: 4, 0x020B77E0: 2, 0x020B789C: 2, 0x020B7958: 2, 0x020B7A14: 2, 0x020B7AD0: 2, 0x020B7B8C: 2, 0x020B7C48: 2,
        0x020B7118: 2, 0x020B724C: 4, 0x020B755C: 32, 0x020BBB34: 20, 0x020BBE50: 3, 0x020BC548: 4}
LOOKS = {0x020BC040: (0x020E3D30, 0x020E3A0C), 0x020BC178: (0x020E3A90, 0x020E3A84), 0x020BC2F0: (0x020E3C10, 0x020E3AB4), 0x020BC47C: (0x020E3A3C, 0x020E3A30)}
PENS = {0x020BC040: (4,), 0x020BC178: (3,), 0x020BC2F0: (0, 1, 2, 2, 2, 3, 4), 0x020BC548: (5,)}
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
layer = lambda number: 0x02089CF0 + 28 * number
tiles = lambda number, tile=0: 0x06000000 + 0x10000 * number + 32 * tile
maps = lambda number: MAPS + 0x800 * number


def layers(screen):
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9A50, words(SCENE)), screen.write(SCENE + 1560, words(WORK))
    for i in range(22):
        screen.write(layer(i), words(tiles(i), 32, maps(i)))


def compare_trade_sprites(rom, native, cases=80000, seed=0x020B52F4):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, WORK)
    placed = []

    def add(kind):
        def place(items, lists, x, y):
            look = screen.stack()
            setup = screen.word(look)
            placed.append((int(lists == 0x07000400), signed(x), signed(y), look, screen.word(look + 4), screen.stack(1) if kind else 0, 0 if setup == 0x0201D2F8 else setup))
            return ITEM
        return place

    screen.install({0x0201CFF4: add(1), 0x0201D068: add(0), 0x0201BFA8: lambda: placed.append(screen.stack()), 0x0204CA74: lambda: screen.word(SIGNAL),
                    0x020BC8C0: lambda: screen.events.extend((51, screen.word(WORK + 8))),
                    0x020BCC54: lambda: turning or screen.events.extend((50, screen.half(0x02089C9E)))})
    layers(screen)
    out = (c.c_int * 1024)()
    total = 0
    for category in range(3):
        for bar in (0, 57, 109):
            screen.write(SAVE + 6936, words(category)), screen.write(WORK + 9628, words(bar))
            placed.clear()
            screen.call(0x020B52F4, SCENE)
            count = native.tradeSprites(category, bar, out)
            mine = [tuple(v & 0xFFFFFFFF if i > 2 else v for i, v in enumerate(out[7 * n:7 * n + 7])) for n in range(count)]
            assert mine == placed, (category, [p for p in zip(mine, placed) if p[0] != p[1]][:3], count, len(placed))
        total += count
    tables = ((0x020E5D90, 4), (0x020E4E50, 2), (0x020E605C, 10), (0x020E6034, 10), (0x020E5E1C, 5), (0x020E600C, 10), (0x020E5D80, 4), (0x020E5FE4, 10), (0x020E4F78, 3))
    others = [look for at, n in tables for i in range(n) if (look := screen.word(at + 4 * i))]
    tabs = [screen.word(0x020E5D30 + 4 * i) for i in range(8)]
    state = bytearray(39216)
    for case in range(cases):
        callback = CALLBACKS[case % len(CALLBACKS)]
        setup = callback == 0x020BC548 and rng.randrange(3) == 0
        if case % len(CALLBACKS) == 0:
            for i in range(256):
                state[2436 + 28 * i:2464 + 28 * i] = words(few(rng.randrange(1, 23), rng.randrange(95, 230)), rng.randrange(1, 4), 0,
                                                           few(0, 5, 10, 99, 100, rng.randrange(256)), few(0, 7, 10, 90, rng.randrange(100)), rng.randrange(2), 0)
        limit, count = few(808, 1192, 2344), rng.randrange(1, 257)
        pen = few(*PENS[callback]) if callback in PENS else few(6, 6, rng.randrange(7))
        state[0:12] = words(rng.randrange(8), pen, rng.randrange(4))
        state[9604:9608] = words(count)
        state[9616:9644] = words(rng.randrange(256), rng.randrange(256), rng.randrange(192), rng.randrange(110), few(rng.randrange(limit), rng.randrange(limit) // 48 * 48),
                                 limit, few(0, 0, 1, 5, 8))
        traits = rng.randrange(1, 4) | few(0, rng.randrange(16)) << 3 | rng.randrange(10) << 7 | rng.randrange(32) << 11
        state[38834:38844] = pack('<4b2HH', *(few(-3, -2, -1, 0, 1, 2, 3) for _ in range(4)), 0, 0, traits)
        for at in (39010, 39178):
            state[at:at + 2] = pack('<H', rng.randrange(1, 4) | rng.randrange(256) << 3)
        category = rng.randrange(3)
        screen.write(SAVE + 6936, words(category)), screen.write(SCENE + 1560, words(WORK if setup else few(0, *[WORK] * 9))), screen.write(SCENE + 1580, words(rng.randrange(2)))
        screen.write(SCENE + 4872, words(few(0, 1))), screen.write(SCENE + 4884, words(few(0, 1))), screen.write(SCENE + 4980, words(rng.randrange(2)))
        screen.write(OWN, rng.randbytes(4)), screen.write(RECEIVED, rng.randbytes(4)), screen.write(SIGNAL, words(rng.randrange(4)))
        screen.write(0x02089BD6, pack('<H', few(0, 1, 4, 5))), screen.write(0x02089B7A, pack('<H', few(0, 256, 512, 1)))
        screen.write(0x02089BE4, pack('<2H', few(rng.randrange(256), rng.randrange(100)), rng.randrange(192)))
        look = few(*LOOKS[callback]) if callback in LOOKS else few(*tabs) if callback == 0x020BC548 else few(*others)
        item = bytearray(rng.randbytes(76))
        item[0:12] = words(look, callback, screen.word(look + 8) + few(0, 8))
        item[24:28] = words(rng.randrange(-20 << 16, 1 << 16))
        item[36:40] = pack('<H2B', rng.randrange(10), few(0, 128), few(1, 2, 10))
        item[52:56] = words(rng.randrange(DATA.get(callback, 1)))
        item[72] = rng.randrange(2)
        turning = callback == 0x020BC548
        screen.compare(native.tradePicture, int(setup), 0x020BC6A0 if setup else callback, bytes(item), bytes(state), 'trade')
    print(f'Matched {total} sprites of the trade offers and {cases:,} updates of their {len(CALLBACKS) + 1} callbacks')


def compare_trade_pictures(rom, native, cases=900, seed=0x020B6148):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, WORK)
    log, texts, models = [], [], []
    text = lambda to, source, mode, columns: texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))
    nothing = lambda: 0
    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        0x020225F8: lambda heap, first, count, to: log.append(('palettes', first, count, to)), 0x020224B4: lambda heap, first, count, to: log.append(('colors', first, count, to)),
        0x020226C0: lambda heap, number, one, to: log.append(('icon', number, to)), 0x02022540: lambda heap, number, one, to: log.append(('fossil', number, to)),
        0x020426A4: lambda to, value, size: log.append(('fill', to, value, size)), 0x02006424: lambda channel, to, source, size: log.append(('queue', to, source, size)),
        0x02020E98: text, 0x02020E08: text,
        0x0201E294: lambda heap, name, table, number: log.append(('file', number, screen.stack())), 0x020CAC98: lambda owner, number, to: log.append(('file', number, to)),
        0x0201E184: lambda heap, name, table, number: 0x02020000 + number, 0x0201FB50: nothing, 0x02021C3C: lambda source: widths[source & 1], 0x0201FBD0: lambda: TEXT,
        0x020236CC: nothing, 0x02023394: lambda heap, number, one, to: screen.write(to, bytes(2) + pack('<H', kind) + bytes(48) + pack('<H', part << 1)), 0x02023758: nothing, 0x02023810: nothing, 0x020121E8: lambda: friend, 0x020CB25C: nothing,
        0x020CB7E0: lambda owner, slot, model, texture: models.append((slot, model, texture, *(screen.stack(i) for i in range(3)))),
        0x020CBA90: lambda owner, slot, model, texture: models.append((slot, model, texture, *(screen.stack(i) for i in range(3)))),
        0x020B982C: nothing})
    layers(screen)
    out = (c.c_int * 512)()

    def files(which, category, flag=0):
        count = native.tradeFiles(which, category, flag, out)
        return [('file', number, tiles(on, tile) if to else maps(on)) for number, to, on, tile in (out[4 * i:4 * i + 4] for i in range(count))]

    def panel(which, buffer, source=0, side=0, column=None, line=None):
        """The text is drawn into `buffer`, which is copied to the layer. None for `source` if there is no text."""
        native.tradePanel(which, side, out)
        number, tile, rows, columns, paper, mode, x, y = out[:8]
        size = 32 * rows * columns
        assert ('fill', buffer, paper, size) in log, (which, side, [e for e in log if e[0] == 'fill'], out[:8])
        step = columns if which == 7 else 32
        queued = [entry for entry in log if entry[0] == 'queue' and buffer <= entry[2] < buffer + size and entry[1] >> 16 == 0x600 + number]
        assert queued == [('queue', tiles(number, tile + step * i), buffer + 32 * columns * i, 32 * columns) for i in range(rows)], (which, side, queued, out[:8])
        found = [t for t in texts if t[0] == buffer]
        if source is None:
            assert not found, (which, found)
        else:
            assert (source, mode, columns, rows, x, y, 256, 256) in [t[1:] for t in found], (which, side, found, source, out[:8])

    def portrait(which, buffer, side=0):
        on = 13 if which == 1 else 12
        expected = [('queue', tiles(on, native.tradePortrait(which, side, i)), buffer + 128 * i, 128) for i in range(4)]
        assert [e for e in log if e[0] == 'queue' and e[2] >= buffer and e[2] < buffer + 512 and e[1] >> 16 == 0x600 + on] == expected, (which, side)

    for case in range(cases):
        category = case % 3
        spectrobes, parts = category == 0, category == 1
        blank = rng.randbytes(2048)
        exchanged = rng.randrange(2)
        species = few(rng.randrange(1, 23), rng.randrange(101, 123), rng.randrange(201, 223))
        kind, part = species, 0
        records = [[few(rng.randrange(1, 23), rng.randrange(101, 123)), rng.randrange(256), *(few(0, 9, 10, 99, rng.randrange(1000)) for _ in range(4))] for _ in range(3)]
        for at, r in zip((OWN, RECEIVED, ENTRY), records):
            screen.write(at, pack('<8H', r[0], r[2], r[3], 0, r[4], 0, r[5], 0) + bytes([0, r[1], few(0, 2, 4), 0]))
        screen.write(SAVE + 6936, words(category, exchanged)), screen.write(MAPS + 0x800 * 15, blank), screen.write(MAPS + 0x800 * 18, bytes(2048))
        made = [rng.randrange(2), rng.randrange(2)]
        screen.write(SCENE + 4872, words(made[0])), screen.write(SCENE + 4884, words(made[1]))
        elements = [rng.randrange(1, 4), rng.randrange(1, 4)]
        for element, r, at in zip(elements, records, (39010, 39178)):
            screen.write(WORK + at - 78, pack('<H', r[0])), screen.write(WORK + at, pack('<H', element))
        widths = [rng.randrange(100), rng.randrange(100)]
        log.clear(), texts.clear()
        screen.call(0x020B6148, SCENE)
        assert [e for e in log if e[0] == 'file'] == files(0, category) + files(1, category, exchanged), (category, log)
        panel(0, WORK + 0x966C, native.tradeMessage(0, category))
        if exchanged:
            panel(1, WORK + 0x7CEC, native.tradeMessage(1, category))
        mine = (c.c_uint16 * 1024).from_buffer_copy(blank)
        rows = (0x9814, 0x98BC), (0x9864, 0x990C), (0x989C, 0x9944)
        for side, (at, there) in enumerate(zip((OWN, RECEIVED), made)):
            species_, piece, fossil = (WORK + r[side] for r in rows)
            given = lambda source: source if there else None
            shown = records[side] if there else [0] * 6
            if spectrobes:
                panel(2, WORK + 0x25AC + 192 * side, given(at + 32), side), panel(3, WORK + 0x272C + 256 * side, given(species_ + 2), side)
                panel(4, WORK + 0x292C + 256 * side, given(piece + 26), side)
                native.tradeNumbers((c.c_int * 6)(*shown), side, 0, 0, 0, mine)
            elif parts:
                panel(5, WORK + 0x44EC + 768 * side, given(piece + 4), side), panel(6, WORK + 0x4AEC + 768 * side, given(species_ + 2), side)
            else:
                panel(5, WORK + 0x44EC + 768 * side, given(fossil + 2), side)
            portrait(0, WORK + 0x50EC + 512 * side, side)
            assert ('fossil' if category == 2 else 'icon', shown[0] if there else 0, WORK + 0x50EC + 512 * side) in log, (category, shown, there, [e for e in log if e[0] in ('icon', 'fossil')])
            to = maps(1) + 32 * native.tradePortrait(3, side, 0)
            assert (('colors', int(not there), 1, to) if category == 2 else ('palettes', elements[side] - 1 if there else 3, 1, to)) in log, (log, to)
        if spectrobes and exchanged:
            native.tradeNumbers((c.c_int * 6)(*(records[1] if made[1] else [0] * 6)), 1, -17, 0, 0, mine)
        assert screen.read(maps(15), 2048) == bytes(mine), (category, exchanged)

        # The question
        log.clear(), texts.clear()
        screen.call(0x020B8CB0, SCENE)
        panel(1, WORK + 0x7CEC, native.tradeMessage(2, 0))
        assert [t[2:] for t in texts[1:]] == [(0, 28, 6, middle - width // 2, 28, 256, 256) for middle, width in zip((56, 168), (widths[0], widths[1]))], (texts, widths)

        # The page of an entry
        r = records[2]
        first, second, friend = rng.randrange(10), rng.randrange(10), few(3, 255, 256, 300)
        screen.write(WORK + 9616, words(0)), screen.write(WORK + 2436, words(r[0], rng.randrange(1, 4), 0, 0, ENTRY if spectrobes else 5, 0, ENTRY))
        screen.write(WORK + 38832, bytes([first, second])), screen.write(SAVE + 4384, words(0x02260000)), screen.write(maps(15), blank)
        log.clear(), texts.clear()
        screen.call((0x020BA044, 0x020B9EA4, 0x020B9CC8)[category], SCENE, 0)
        assert [e for e in log if e[0] == 'file'] == files(2, category, int(r[0] >= 101)), (category, log)
        if spectrobes:
            friends = 0x02260000 + 64 * friend + 32 if friend < 256 else None
            panel(11, WORK + 0x25AC, ENTRY + 32), panel(12, WORK + 0x25AC, ENTRY + 32), panel(13, WORK + 0x272C, WORK + 0x976E), panel(14, WORK + 0x292C, WORK + 0x97D6)
            panel(15, WORK + 0x2B2C, friends)
            mine = (c.c_uint16 * 1024).from_buffer_copy(blank)
            native.tradeNumbers((c.c_int * 6)(*r), 2, 0, first, second, mine)
            assert screen.read(maps(15), 2048) == bytes(mine), r
        elif parts:
            panel(8, WORK + 0x43EC, WORK + 0x97C0), panel(9, WORK + 0x44EC, WORK + 0x97C0), panel(10, WORK + 0x4AEC, WORK + 0x976E)
        else:
            panel(8, WORK + 0x43EC, WORK + 0x97F6), panel(7, WORK + 0x91EC, WORK + 0x97F6)
        log.clear()
        screen.call(0x020BA4B4, SCENE)
        portrait(1, WORK + 0x50EC)
        if category < 2:
            portrait(2, WORK + 0x50EC)

        # Models: of the entry, and of the offer that was received
        kind, part, color = r[0], rng.randrange(3), 0 if parts else rng.randrange(3)
        screen.write(ENTRY + 16, bytes([color, 0, part << 1, 0])), screen.write(RECEIVED, screen.read(ENTRY, 20))
        screen.write(WORK + 9604, words(1)), screen.write(WORK + 2436, words(kind, 0, color, 0, ENTRY, part, 0))
        if category == 2:
            kind = rng.randrange(501, 523)
            screen.write(WORK + 2436, words(kind)), screen.write(RECEIVED, pack('<H', kind))
        for call in (0x020B9A8C, 0x020B987C):
            models.clear()
            screen.call(call, SCENE, RECEIVED)
            if category == 2:
                native.tradeFossil(kind, out)
                assert models == [(WORK + 2112, out[0], out[1], 0xFFFFFFFF, 0xFFFFFFFF, out[2])], (kind, models, out[:3])
                continue
            row, height = screen.call(0x02022EAC, kind), screen.call(0x02022E44, kind)
            count = native.tradeModels(category, row, part, screen.ram, out)
            shown = [k for k in range(4) if screen.word(row + 152 + 16 * part + 4 * k)]
            expected = []
            for i in range(count):
                at, bones, y = out[3 * i:3 * i + 3]
                slot = WORK + 12 if spectrobes and not i else WORK + 432 + 420 * shown[i - spectrobes]
                expected.append((slot, screen.half(at), screen.half(at + 2 + 2 * color), at + 16, bones, height))
                assert signed(screen.word(slot + 108)) == y
            assert models == expected, (hex(call), kind, part, color, models, expected)
    print(f'Matched {cases:,} trade screens with their files, texts, numbers, portraits and models')
