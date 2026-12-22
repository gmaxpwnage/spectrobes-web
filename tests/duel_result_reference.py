"""Overlay 7: the score board of a one-on-one wireless game, its steps and its pictures."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import ITEM, Screen

SCENE, WORK, SAVE, MAPS = 0x02200000, 0x02210000, 0x02230000, 0x02270000
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
layer = lambda number: 0x02089CF0 + 28 * number
tiles = lambda number, tile=0: 0x06000000 + 0x10000 * number + 32 * tile
maps = lambda number: MAPS + 0x800 * number
TEAMS = SAVE + 0x990
RESTORED = (SAVE + 5628, SAVE + 5630), (SAVE + 4454, SAVE + 4456), (SAVE + 4518, SAVE + 4520)


def compare_duel_result(rom, native, cases=3000, seed=0x020C01D4):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, SCENE)
    log, texts, pictures = [], [], []
    own, drawn = 0, [True]

    def add(kind):
        def place(items, lists, x, y):
            look = screen.stack()
            pictures.append((int(lists == 0x07000400), signed(x), signed(y), look, screen.word(look + 4), screen.stack(1) if kind else 0))
            log.extend(((1, signed(x), signed(y)), (2, look, screen.word(look + 4))))
            return ITEM
        return place

    text = lambda to, source, mode, columns: texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))
    panel = lambda source, mode, columns, lines: (texts.append((source, mode, columns, lines, *(screen.stack(i) for i in range(5)))), log.append((4, source, 0)))[0]
    nothing = lambda: 0
    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        0x0201CFF4: add(1), 0x0201D068: add(0), 0x0202752C: lambda bank, zero, sound: log.append((3, sound, 0)), 0x020CBE64: lambda: log.append((9, 0, 0)),
        0x020CBE7C: lambda owner, program: log.append((7, program, 0)), 0x020CB614: panel, 0x020CB44C: panel, 0x02020E98: text, 0x02020E08: text, 0x02024FB8: lambda: own,
        0x0201E294: lambda heap, name, table, number: pictures.append(('file', number, screen.stack())), 0x020CAC98: lambda owner, number, to: pictures.append(('file', number, to)),
        0x0201E184: lambda heap, name, table, number: 0x02020000 + number, 0x02021C3C: lambda source: widths[source & 1], 0x0201FB50: nothing, 0x020252C4: nothing,
        0x02021F74: lambda a, b, one, to: pictures.append(('partner', to)), 0x02021EE8: lambda a, b, one, to: pictures.append(('color', to)),
        0x020226C0: lambda heap, species, one, to: pictures.append(('icon', species, to)), 0x020225F8: lambda heap, first, one, to: pictures.append(('colors', first, to)),
        0x02006424: lambda channel, to, source, size: pictures.append(('queue', to, source, size)), 0x020426A4: nothing,
        0x02019590: nothing, 0x02019568: nothing, 0x02025D74: lambda: SCENE, 0x020BF3B8: nothing})
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9A50, words(SCENE)), screen.write(SCENE + 1560, words(WORK))
    for i in range(22):
        screen.write(layer(i), words(tiles(i), 32, maps(i)))
    out = (c.c_int * 1024)()
    entries = lambda count: [(out[i], out[i + 1], out[i + 2]) for i in range(0, count, 3)]
    sprites = lambda count: [tuple(v & 0xFFFFFFFF if i > 2 else v for i, v in enumerate(out[6 * n:6 * n + 6])) for n in range(count)]

    def team_values():
        values = []
        for player in range(2):
            for i in range(3):
                full = few(1, 10, 99, 100, rng.randrange(1, 1000))
                values += [rng.randrange(3), rng.randrange(1, 23), few(0, full, rng.randrange(full + 1)), full, rng.randrange(1, 4)]
        return values

    def write_teams(values):
        for i in range(6):
            kind, species, health, full, element = values[5 * i:5 * i + 5]
            at = TEAMS + 888 * (i // 3) + 112 * (i % 3)
            screen.write(at + 44, pack('<4H', kind, species, health, full)), screen.write(at + 36, pack('<H', element))

    for case in range(cases):
        own = rng.randrange(2)
        values = [rng.randrange(4), rng.randrange(4), rng.randrange(1, 4), rng.randrange(6), few(0, 2), few(0, 1, 0xFFFF), few(-1, 0, 1), rng.randrange(2),
                  few(1, 1, 2, 60, 90, 90, 91, 180), *team_values()]

        def write():
            screen.write(SAVE + 5755, bytes(values[:2])), screen.write(SAVE + 5752, bytes([values[2]])), screen.write(SAVE + 5757, bytes([values[3]]))
            screen.write(SAVE + 6472, words(values[4])), screen.write(SAVE + 4324, pack('<2H', values[5], values[6] & 0xFFFF))
            screen.write(SAVE + 5706, pack('<H', values[7])), screen.write(WORK + 11392, words(values[8]))
            write_teams(values[9:])

        for step, entry in enumerate((0x020C01D4, 0x020C00DC, 0x020BFFC8, 0x020BF900)):
            write()
            hosting = rng.randrange(2) if step == 3 else 0
            touched, shown = rng.randrange(2), (few(25, 26, 27, 27, 28), few(25, 26, 27, 27, 28))
            screen.write(0x02089BD6, pack('<H', few(4, 5) if touched else few(0, 1)))
            screen.write(SCENE + 4770, pack('<H', shown[0])), screen.write(SCENE + 4774, pack('<H', shown[1]))
            restored = [rng.randrange(1000) for _ in RESTORED]
            for (to, source), value in zip(RESTORED, restored):
                screen.write(to, pack('<2H', 0xAAAA, value))
            screen.write(0x02089CF0 + 8, words(maps(0)))
            log.clear()
            screen.call(0x020BFC44 if step == 3 and hosting else entry, SCENE)
            mine = (c.c_int * len(values))(*values)
            flag = {1: shown[0], 3: hosting}.get(step, 0)
            theirs = [(9, 0, 0) if e[0] == 9 else e for e in log if not (step == 3 and e[0] == 9)]
            got = [e for e in entries(native.duelResultStep(step, mine, flag, shown[1], out)) if e[0] not in (5, 6)]
            assert [tuple(v & 0xFFFFFFFF for v in e) for e in got] == [tuple(v & 0xFFFFFFFF for v in e) for e in theirs], (step, values, got, theirs)
            assert screen.read(SAVE + 5755, 2) == bytes(mine[:2]) and screen.read(SAVE + 5757, 1)[0] == mine[3], (step, values)
            assert step == 3 or screen.word(WORK + 11392) == mine[8], (step, values)
            if step == 1:
                native.duelResultStep(4, mine, touched, 0, out)
                assert screen.half(SCENE + 4840) == out[1], (values, touched)
            if step == 2:
                for i in range(6):
                    assert screen.half(TEAMS + 888 * (i // 3) + 112 * (i % 3) + 48) == mine[11 + 5 * i], (values, i)
                done = mine[8] == 0
                assert [screen.half(to) for to, _ in RESTORED] == (restored if done else [0xAAAA] * 3)

        # The question whether to play again
        yes, answer = rng.randrange(2), -1
        pressed, x, y, keys = rng.randrange(2), rng.randrange(40, 216), rng.randrange(156, 180), few(0, 1, 16, 32, 33)
        shown, waits = few(28, 29, 30), rng.randrange(2)
        screen.write(SCENE + 4980, words(yes)), screen.write(SCENE + 1580, words(answer)), screen.write(0x02089BD6, pack('<H', 4 * pressed))
        screen.write(0x02089BE4, pack('<2H', x, y)), screen.write(0x02089B7E, pack('<H', keys)), screen.write(SCENE + 4840, pack('<2H', 0, 0))
        screen.write(SCENE + 4770, pack('<4H', shown, 2, 28 if waits else 27, 0)), log.clear()
        screen.call(0x020BF030, SCENE)
        theirs = list(log)
        chosen = screen.half(SCENE + 4840)
        mine = c.c_int(yes), c.c_int(answer)
        got = entries(native.duelResultAgain(pressed, x, y, keys, c.byref(mine[0]), shown, waits, c.byref(mine[1]), out))
        assert [e for e in got if e[0] != 8] == theirs and sum(e[1] for e in got if e[0] == 8) == chosen, (pressed, x, y, keys, yes, got, theirs, chosen)
        assert (screen.word(SCENE + 4980), signed(screen.word(SCENE + 1580))) == (mine[0].value, mine[1].value)
        hosting = rng.randrange(2)
        timer = few(1, 2, 180)
        screen.write(WORK + 4608, words(timer)), screen.write(SAVE + 5706, pack('<H', hosting)), log.clear(), pictures.clear()
        screen.call(0x020BF2D8, SCENE)
        assert pictures == (sprites(native.duelResultSprites(3, mine[0], 0, out)) if timer == 1 and hosting else []) and ((9, 0, 0) in log) == (timer == 1)

        # The board
        native_values = (c.c_int * len(values))(*values)
        write(), pictures.clear()
        screen.call(0x020C0A60, SCENE)
        assert pictures == sprites(native.duelResultSprites(0, native_values, own, out)), (values, pictures)
        blank = rng.randbytes(2048)
        screen.write(maps(15), blank), pictures.clear(), texts.clear()
        screen.call(0x020C03C0, SCENE)
        assert [p for p in pictures if isinstance(p[0], int)] == sprites(native.duelResultSprites(1, native_values, own, out)), (values, own, pictures)
        rest, expected, names = [p for p in pictures if not isinstance(p[0], int)], [], []
        for place in range(6):
            half, i = place // 3, place % 3
            player = 0 if half == own else 1
            kind, species, health, full, element = values[9 + 15 * player + 5 * i:14 + 15 * player + 5 * i]
            native.duelResultPlace(place, out)
            name, palette, partner, portrait = out[0], out[1], out[2], out[3:7]
            buffer = WORK + 3712 + 512 * place
            names.append(((0, partner, TEAMS + 888 * player + 112 * i + 68)[kind], 2, 6, 1, 0, 0, WORK + 2560 + 192 * place, tiles(5, name), 192))
            if kind:
                expected += [('partner', buffer), ('color', maps(1) + 32 * palette)] if kind == 1 else [('icon', species, buffer), ('colors', element - 1, maps(1) + 32 * palette)]
                expected += [('queue', tiles(12, tile), buffer + 128 * n, 128) for n, tile in enumerate(portrait)]
        assert rest == expected and texts == names, (values, rest, expected, texts, names)
        map_ = (c.c_uint16 * 1024).from_buffer_copy(blank)
        native.duelResultHealth((c.c_int * 30)(*values[9:]), own, screen.ram, map_)
        assert screen.read(maps(15), 2048) == bytes(map_), values
        pictures.clear()
        screen.call(0x020BF590, SCENE)
        assert pictures == sprites(native.duelResultSprites(2, native_values, 0, out)), pictures

        for what, callback in enumerate((0x020C0BE4, 0x020BF898)):
            opened = few(0, 1, 1, 1)
            item = bytearray(rng.randbytes(76))
            item[52:56] = words(rng.randrange(6))
            item[72] = rng.randrange(2)
            screen.write(ITEM, item), screen.write(SCENE + 1560, words(WORK if opened else 0)), screen.write(SCENE + 4980, words(yes))
            screen.call(callback, 0, ITEM)
            mine = (c.c_uint8 * 76).from_buffer_copy(item)
            native.duelResultUpdate(what, mine, opened, yes, (c.c_int * 30)(*values[9:]))
            assert screen.read(ITEM, 76) == bytes(mine), (what, opened, values)
        screen.write(SCENE + 1560, words(WORK))

        if case % 20 == 0:
            files = lambda which: [('file', out[3 * i], tiles(out[3 * i + 2]) if out[3 * i + 1] else maps(out[3 * i + 2])) for i in range(native.duelResultFiles(which, out))]
            pictures.clear(), texts.clear()
            screen.call(0x020C0C9C, SCENE)
            assert [p for p in pictures if p[0] == 'file'] == files(0), pictures
            expected = []
            for n, (which, name) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1), (2, 0))):
                native.duelResultPanel(which, name, own, out)
                on, tile, lines, columns, paper, mode, tx, ty = out[:8]
                source = 0x45E if which == 2 else SAVE + 0x164C + 22 * name
                buffer = WORK + (320 * name, 640 + 960 * name, 6784)[which]
                expected.append((source, mode, columns, lines, ty, tx, buffer, tiles(on, tile), 32 * lines * columns))
            assert texts == expected, (texts, expected)
            widths = [rng.randrange(80), rng.randrange(80)]
            pictures.clear(), texts.clear()
            screen.call(0x020BF654, SCENE)
            assert [p for p in pictures if p[0] == 'file'] == files(1) and [p for p in pictures if p[0] == 'queue'] == [('queue', tiles(8, 828), WORK, 4608)]
            middle = lambda i: (48, 144)[i] - widths[1 - i] // 2
            assert texts == [(WORK, 0x46C, 0, 24, 6, 0, 4, 256, 256), (WORK, 0x0202046D, 0, 24, 6, middle(0), 18, 256, 256),
                             (WORK, 0x0202046E, 0, 24, 6, middle(1), 18, 256, 256)], (texts, widths)
    print(f'Matched {cases:,} score boards of one-on-one wireless games, their steps and their pictures')


def compare_duel_prize(rom, native):
    from struct import unpack
    s = Screen(rom, 7, SCENE)
    start, end = unpack('<2I', s.read(0x0205F8B8 + 4*0x7CB, 8))
    table = bytes(rom.getFileByName('PackData/_out_US.pck')[start:end])
    worn = lambda mask: [i//80+1 for i in range(0, len(table), 80) if table[i+77] & mask]
    events = []
    out = (c.c_int*64)()

    def item(heap, number, one, to):
        events.append(number)
        s.write(to, table[80*(number-1):80*number])

    def model(owner, dest, number, texture):
        assert dest == WORK + (4612 if len(events) == 1 else 5032)
        events.extend((number, texture, s.stack(2), 0, *unpack('<4H', s.read(s.stack(), 8)),
                       *unpack('<4h', s.read(s.stack(1), 8))))

    s.install({0x02019590: lambda: 0, 0x02019568: lambda: 0, 0x02023614: item, 0x020CB7E0: model})
    s.write(SCENE+1560, words(WORK))
    s.write(0x02089AF4, words(SAVE))
    cases = 0
    for guard in worn(2):
        for armor in worn(16):
            for result in range(3):
                events.clear()
                s.write(SAVE+0x10E4, words(result))
                s.write(SAVE+0x1574, bytes((armor, 0, 0, guard)))
                s.call(0x020BF3B8, SCENE)
                if events:
                    events[4] = signed(s.word(WORK+0x1270))
                    events[17] = signed(s.word(WORK+0x1414))
                camera = [s.word(SCENE+0x504+i) for i in (0, *range(16,40,4), *range(68,104,4))]
                n = native.duelPrize(result, guard, armor, table, out)
                assert camera + events == out[:n], (camera + events, out[:n])
                cases += 1
    assert cases
    print(f'Matched {cases} duel prize cameras and equipment setups')


def compare_duel_result_link(rom, native, cases=20000, seed=0x020BFD68):
    """The steps that link the stations after a battle and take the link down after the last game."""
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen, log, state = Screen(rom, 7, SCENE), [], {}
    SIGN, ENGINE, LINKED = 0x02240000, 0x02089C80, SAVE + 0x1956

    def request(number, *expected):
        def stub(a, b, d):
            assert (a, b, d)[:len(expected)] == expected, (number, a, b, d)
            log.append(number)
        return stub

    def constant(value):
        def stub(a):
            assert a == value
            state['settings'] += 1
        return stub

    def drops(callback):
        assert callback == 0x02024BDC
        log.append(8)

    def host(a, b, d):
        assert (a, b, d) == (4, 0x5678, 0x1234)
        log.append(3)

    def reports(callback):
        assert callback == 0x02024B4C
        state['settings'] += 1

    screen.install({
        0x02024520: request(0), 0x02025C7C: request(1), 0x02025D84: request(2, 0, 0), 0x020254F4: host,
        0x02026960: request(4, 5, SAVE + 0x1644, 0), 0x0202514C: request(5), 0x02024FC8: request(6), 0x02025058: request(7),
        0x020252C4: drops, 0x020252D4: reports, 0x02024C80: lambda a, b, kind: request(200 + kind, 0, 0)(a, b, kind),
        0x02024D28: lambda limit: log.append(300 + limit), 0x02024D08: constant(4), 0x02024CF8: constant(32),
        0x02024CE8: constant(2), 0x02024CD8: constant(0), 0x02024CC8: constant(1), 0x02025AAC: lambda: 0x1234,
        0x0204C748: lambda: 0x5678, 0x02025D64: lambda: state['wireless'], 0x02025D74: lambda: 1 if state['alone'] else 3,
        0x020CB6F0: lambda scene, model: state['models'].append(model)})
    screen.write(0x02089AF4, words(SAVE))
    out, seen = (c.c_int * 16)(), set()
    for case in range(cases):
        step, hosting = rng.randrange(2), rng.randrange(2)
        values = [few(0, 1, 2, 1800, rng.randrange(1801)), rng.randrange(31), few(0, 2), rng.randrange(65536), rng.randrange(2),
                  rng.randrange(3), few(-1, 0, 1, 1), few(0, 1, 1, 2, 3, 5, 5, 5, 7, 8), rng.randrange(2), few(25, 25, 26, 0), few(25, 25, 26, 0)]
        state.update(wireless=values[7], alone=values[8], models=[], settings=0)
        flags, display = rng.randrange(256), rng.getrandbits(32)
        screen.write(SCENE, words(0, 0)), screen.write(SCENE + 0x614, words(0x020E5590, WORK, 3, 0, 0, 0, values[6]))
        screen.write(SCENE + 0x638, words(values[0])), screen.write(SCENE + 0x12E8, pack('<H', values[1]))
        screen.write(SCENE + 0x12A2, pack('<H', values[9])), screen.write(SCENE + 0x12A6, pack('<H', values[10]))
        screen.write(SAVE + 0x1948, words(values[2])), screen.write(LINKED, pack('<H', values[3]))
        screen.write(SAVE + 0x1B60, words(values[4], values[5])), screen.write(SAVE + 0x163C, words(0, 0))
        screen.write(WORK + 0x2C84, words(SIGN)), screen.write(SIGN + 0x26, bytes([flags])), screen.write(ENGINE, words(display))
        log.clear()
        screen.call(((0x020BFA24, 0x020BFD68), (0x020BEC84, 0x020BEE88))[step][hosting], SCENE)
        mine = (c.c_int * len(values))(*values)
        events = out[:native.duelResultLink(step, hosting, mine, out)]
        assert events == log + [400] * (step == 0 and screen.word(SCENE + 0x628)), (step, hosting, values, events, log)
        gone = 400 in events
        assert screen.read(SIGN + 0x26, 1)[0] == (flags | 2 * gone) and screen.word(ENGINE) == (display & ~(768 * gone))
        scene, back = {(0, 0, 0): (0, 0), (1, 0x02074614, 0): (1, 1), (0, 0x0207495C, 0): (2, 2)}[
            screen.word(SCENE), screen.word(SCENE + 4), 0]
        assert (screen.word(SAVE + 0x163C), screen.word(SAVE + 0x1640)) == [(0, 0), (0, 0x020E57E8), (0x020E57E8, 0)][back]
        theirs = [screen.word(SCENE + 0x638), screen.half(SCENE + 0x12E8), values[2], screen.half(LINKED), screen.word(SAVE + 0x1B60),
                  screen.word(SAVE + 0x1B64), scene, screen.word(SCENE + 0x628), screen.word(SCENE + 0x620)]
        assert mine[:9] == theirs, (step, hosting, values, mine[:9], theirs)
        assert state['models'] == ([WORK + 0x1204, WORK + 0x13A8] if step else [])
        assert state['settings'] == (5 + hosting if 300 < max([0, *(e for e in events if e < 400)]) else 0)
        seen.add((step, hosting, *events, scene))
    assert len(seen) == 21, sorted(seen)
    print(f'Matched {cases:,} link steps after one-on-one battles, {len(seen)} different ones')
