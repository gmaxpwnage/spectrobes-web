"""Overlay 6: the sprites of the credits (020C2A80) and the pictures behind them (020C39B4)."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

WORK, VIEW, NAMES, SAVE, ROOT = 0x02200000, 0x02201000, 0x02202000, 0x02230000, 0x02204000
LAYERS, SHADOW, SPRITES = 0x02089CF0, 0x02089C10, 0x02210000
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def compare_credits_backdrop(rom, native, cases=24000, seed=0x020C39B4):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 6, WORK)
    log = []

    def load(shared):
        def run(heap, name, table, number):
            language = (name, table) == (1, 2)
            screen.check(heap == 0 and (language or (name, table) == (0x020DB46C, 0x02069584)))
            screen.write(shared, words(number + 5))
            log.append(('load', number, language))
            return 0x02280000 + 16 * number
        return run

    screen.install({0x0201DB2C: load(0x02089B6C), 0x0201E184: load(0x02089B64), 0x0201FB50: lambda heap, at: log.append(('free', at)),
                    0x02006424: lambda channel, to, at, size: screen.check(channel == 7) or log.append(('send', to, at, size)),
                    0x020426A4: lambda to, value, size: log.append(('fill', to, value, size)),
                    0x02042538: lambda source, to, size: screen.check(size == 2) or log.append(('color', screen.half(source), to)),
                    0x0201DFE0: lambda heap, name, table, number: screen.check(name == 0x020DB46C) or log.append(('direct', number, screen.stack())),
                    0x02010AAC: lambda task, root, zero: screen.check((root, zero) == (ROOT, 0)) or log.append(('start', task))})
    layer = lambda number: 0x06000000 + 0x10000 * number
    for i in range(22):
        screen.write(LAYERS + 28 * i, words(layer(i), 0, layer(i) + 0x8000, 0x800 + i))
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 0x1C64, words(1, 2)), screen.write(0x020E0CA4, words(ROOT))
    out, events, seen = (c.c_int * 14)(), (c.c_int * 400)(), set()
    for case in range(cases):
        mode, step = case % 10, rng.randrange(6)
        if case % 3 == 0:
            mode = 1
        view, pointers = rng.randrange(32), {}
        for page in range(2):
            for slot in range(6):
                there = rng.random() < .7
                at, size = (0x02260000 + 0x100 * page + 16 * slot, rng.randrange(1, 9999)) if there else (0, rng.randrange(99))
                screen.write(WORK + 48 * page + 8 * slot, words(at, size))
                if there:
                    pointers[8 * page + slot] = at, size
        if mode == 1 and step == 0:
            pointers.setdefault(3, (0x02260030, 32)), screen.write(WORK + 24, words(*pointers[3]))
        color, last = rng.randrange(65536), rng.randrange(2)
        story, stories, shades = rng.randrange(2) if mode == 4 else rng.randrange(4), rng.randrange(4), few(24, 24, rng.randrange(1, 64))
        shade = rng.randrange(shades)
        timer = few(0, 1, 2, 3, rng.randrange(200), rng.randrange(19700, 20100), rng.randrange(29700, 30100))
        scene, blend, alpha, bright = rng.randrange(16), rng.randrange(65536), few(16 + 255 * rng.randrange(17), rng.randrange(65536)), few(rng.randrange(20), 0, 1, 15, 16)
        screen.write(WORK + 0x60, pack('<H', color)), screen.write(WORK + 0x64, words(0x02270000 * last, 77))
        screen.write(WORK + 0x6C, pack('<3BxI2Bxx', mode, story, stories, step, shade, shades)), screen.write(WORK + 0x78, words(VIEW))
        screen.write(VIEW + 0x14C, words(view)), screen.write(VIEW + 0x157, bytes([scene])), screen.write(VIEW + 0x160, words(timer))
        screen.write(SHADOW, bytes(224)), screen.write(SHADOW + 80, pack('<3H', blend, alpha, bright)), screen.write(ROOT + 0x73C, b'\xEE')
        many = rng.randrange(2)
        screen.write(SHADOW + 10, pack('<H', 128 * many))
        out[:] = [sum(1 << (6 * (k // 8) + k % 8) for k in pointers), color, last, mode, story, stories, step, shade, shades, timer, scene, blend, alpha, bright]
        count = native.creditsBackdrop(view, out, events)
        log.clear()
        screen.call(0x020C39B4, WORK)
        want, names, black, table = [], 0xEE, 0, 128 * many
        palette = lambda number: layer(number) + 0x8000
        for i in range(count):
            code, a, b, x = events[4 * i:4 * i + 4]
            if code == 1:
                pointers[a] = 0x02280000 + 16 * b, b + 5
                want.append(('load', b, bool(x)))
            elif code == 2:
                want.append(('free', pointers.pop(a)[0]))
            elif code == 3:
                want.append(('send', palette(0) if a % 8 == 3 else palette(b) if b >= 15 else layer(b), *pointers[a]))
            elif code == 4:
                want.append(('fill', palette(a), 0, 0x800 + a))
            elif code == 5:
                want.append(('color', a, palette(0)))
            elif code == 6:
                want.append(('color', a, pointers[3][0]))
            elif code == 7:
                screen.check(log[len(want)][0] == 'color' and log[len(want)][2] == pointers[3][0]), want.append(log[len(want)])
            elif code == 8:
                want.append(('color', color, palette(2)))
            elif code == 9:
                want.append(('direct', a, b))
            elif code == 10:
                want += [('load', a, False), ('send', layer(b), 0x02280000 + 16 * a, a + 5)]
            elif code == 11:
                want.append(('free', 0x02270000))
            elif code == 12:
                black = 0x8000
            elif code == 13:
                want.append(('start', a))
            elif code == 14:
                table = 128
            elif code == 15:
                names = a
        assert log == want, (case, mode, step, log, want)
        left = {8 * p + s: (at, size) for p in range(2) for s in range(6) for at, size in [unpack('<2I', screen.read(WORK + 48 * p + 8 * s, 8))] if at}
        assert left == pointers, (case, mode, step)
        state = (screen.half(WORK + 0x60), int(screen.word(WORK + 0x64) != 0), *unpack('<3BxI2B', screen.read(WORK + 0x6C, 10)),
                 signed(screen.word(VIEW + 0x160)), screen.read(VIEW + 0x157, 1)[0], *unpack('<3H', screen.read(SHADOW + 80, 6)))
        mine = tuple(out)[1:]
        assert state == mine, (case, mode, step, state, mine)
        assert (screen.half(SHADOW + 108), screen.half(SHADOW + 220), screen.half(SHADOW + 10), screen.read(ROOT + 0x73C, 1)[0]) == (black, black, table, names), (case, mode)
        if mode == 1:
            seen.add((step, out[6], out[3]))
    assert len(seen) >= 11, seen
    print(f'Matched {cases:,} frames of the pictures behind the credits')


def compare_credits_names(rom, native, cases=6000, seed=0x020C2A80):
    rng = Random(seed)
    screen = Screen(rom, 6, NAMES)
    screen.install({0x0201FB50: lambda heap, at: freed.append(at)})
    rows, sprites = (c.c_int * 48)(), (c.c_int * 156)()
    at = lambda i: SPRITES + 0x4C * i
    for case in range(cases):
        mode, view, has, freed = (1, 6, 9)[case % 3], rng.randrange(32), rng.randrange(8), []
        for i in range(52):
            sprites[3 * i:3 * i + 3] = [rng.randrange(-2**31, 2**31), rng.randrange(-2**31, 2**31), rng.choice((0, 0, 1, 2, 128, 130))]
            screen.write(at(i) + 0x14, words(*sprites[3 * i:3 * i + 2])), screen.write(at(i) + 0x26, bytes([sprites[3 * i + 2]]))
        screen.write(NAMES, words(VIEW)), screen.write(VIEW + 0x14C, words(view))
        screen.write(NAMES + 4, words(0x02270000))
        for i in range(12):
            rows[4 * i:4 * i + 4] = [rng.randrange(-300, 600), rng.randrange(-64, 256), rng.randrange(8), 1 if rng.random() < .9 else rng.choice((0, 2, 3))]
            screen.write(NAMES + 0x2C + 36 * i, words(at(3 * i), at(3 * i + 1), at(3 * i + 2), *rows[4 * i:4 * i + 3], 0, rows[4 * i + 3], 0))
        screen.write(NAMES + 0xC, words(*(at(36 + i) for i in range(5)), has & 1, at(41), has >> 1 & 1))
        screen.write(NAMES + 0x1DC, words(*(at(42 + i) * (has >> 2) for i in range(10))))
        screen.write(NAMES + 0x208, bytes([mode]))
        after = native.creditsNames(view, mode, rows, sprites, has)
        screen.call(0x020C2A80, NAMES)
        got = [v for i in range(52) for v in (*unpack('<2i', screen.read(at(i) + 0x14, 8)), screen.read(at(i) + 0x26, 1)[0])]
        assert got == list(sprites), (case, mode, view, has, [(i // 3, i % 3, g, s) for i, (g, s) in enumerate(zip(got, sprites)) if g != s][:5])
        for i in range(12):
            row = unpack('<4iI', screen.read(NAMES + 0x2C + 36 * i + 12, 20))
            assert (row[2], row[4]) == tuple(rows[4 * i + 2:4 * i + 4]), (case, i)
        assert (screen.read(NAMES + 0x208, 1)[0], freed) == (after, [0x02270000] if mode == 6 else []), case
    print(f'Matched {cases:,} frames of the sprites of the credits')
