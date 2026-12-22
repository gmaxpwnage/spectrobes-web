"""Overlay 0: the pictures of the puzzle with the ball and the ring, and of the slides about fossils."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

OBJECT, SAVE, MODELS, TURNS, SPRITES = 0x02200000, 0x02260000, 0x02270000, 0x02280000, 0x02290000
SETS = 0x12574, 0x1273C, 0x12904
CASES = 2000


def compare_alignment_pictures(rom, native, cases=CASES, seed=0x02095AF0):
    rng = Random(seed)
    screen = Screen(rom, 0, OBJECT)
    items, files, texts, screens = [], [], [], set()
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    skip = lambda: 0

    def sprite(owner, on, x, y):
        screens.add(on)
        items.append((int(owner == OBJECT + 0x12E74), signed(screen.stack()), signed(x), signed(y)))
        return SPRITES

    show = lambda heap, pack_, table, number: files.append((number, screen.stack(), pack_))
    load = lambda heap, pack_, table, number: files.append((number, -1, pack_)) or 0x03000000 + number
    stubs = {address: skip for address in (
        0x0203B770, 0x0203BA30, 0x0203B984, 0x0203B878, 0x0203B650, 0x0203818C, 0x02038188, 0x020381CC, 0x020381B0, 0x020384E4, 0x02018D18, 0x02024364,
        0x0201A594, 0x0201A3F0, 0x020196C4, 0x0201A188, 0x0201D1C8, 0x02017774, 0x0201FD5C, 0x0200667C, 0x02040290, 0x0203D6F8, 0x0203D690, 0x0203D88C,
        0x0203D7BC, 0x02098D14, 0x020074D4, 0x02011B44, 0x02006424, 0x0201FB50, 0x02042598)}
    stubs |= {0x0201D068: sprite, 0x0201E3C4: show, 0x0201E294: lambda heap, pack_, table, number: files.append((number, -2, pack_)), 0x0201E184: load,
              0x02006E20: lambda: 32, 0x02021C3C: lambda: chosen[0],
              0x02020E08: lambda at, text: texts.append((text, screen.stack(1), screen.stack(2)))}
    chosen = [0]
    screen.install(stubs)
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 7268, words(1, 2))
    out, half = (c.c_int * 512)(), (c.c_uint16 * 36)()

    # The files and models at the start
    screen.call(0x02095AF0, OBJECT)
    native.puzzleModels(out)
    models, order = out[:66], [tuple(out[66 + 3 * i:69 + 3 * i]) for i in range(10)]
    expected = [models[6 * (3 * kind + look):6 * (3 * kind + look) + 6] for look in range(3) for kind in range(3)] + [models[54:60], models[60:66]]
    assert [n for n, slot, _ in files if slot == -1] == [n for model in expected for n in model if n != -1], files
    shown = sorted((n, slot, int(source == 1)) for n, slot, source in files if slot >= 0)
    assert shown == sorted(order[:8]) and [n for n, slot, _ in files if slot == -2] == [79, 78, 77, 77], (shown, files)
    for kind, at in enumerate(SETS):
        for look in range(3):
            stored = [screen.word(OBJECT + at + 384 + 12 * part + 4 * look) for part in range(6)]
            assert stored == [0 if n == -1 else 0x03000000 + n for n in models[6 * (3 * kind + look):6 * (3 * kind + look) + 6]], (kind, look)

    # The sprites of the three looks
    for look in range(3):
        screen.write(OBJECT + 3288, words(look)), items.clear()
        screen.call(0x020988CC, OBJECT)
        count = native.puzzleSprites(look, out)
        assert [tuple(out[i:i + 4]) for i in range(0, 4 * count, 4)] == items, (look, items)
    screen.write(0x02089B60, words(SPRITES))
    screen.call(0x02096FE8)
    native.puzzleCaptured(half)
    assert [v for i in range(12) for v in unpack('<3H', screen.read(SPRITES + 8 * i, 6))] == list(half) and screen.word(0x02089B60) == SPRITES + 96

    # The slides
    assert screens == {0x07000000}
    screens.clear()
    for slide, entry in enumerate((0x02099AA0, 0x02099A00, 0x02099960, 0x020998C0, 0x02099820, 0x02099790)):
        screen.write(TURNS, bytes(1600)), items.clear(), texts.clear()
        chosen[0] = rng.randrange(200)
        screen.call(entry, 0, TURNS)
        assert [item[1:] for item in items] == [(native.slideLook(slide), 128, 96)], (slide, items)
        assert texts == ([] if slide in (0, 5) else [(0x510 + slide, native.slideTextX(chosen[0]), 4)]), texts
    assert screens == {0x07000400}

    sines = screen.read(0x0206F47C, 16384)
    curve = screen.read(0x0209AB40, 54)
    lines, state = (c.c_uint8 * 192).from_buffer_copy(screen.read(0x0209B270, 192)), (c.c_uint8 * 3)()
    screen.write(0x0209E8F4, bytes(lines)), screen.write(0x0209E8E8, words(OBJECT))
    for address in (0x0209E9B4, 0x0209E8E0, 0x0209E8E4):
        screen.write(address, b'\0')
    for case in range(cases):
        # The eye
        values = [rng.randrange(-1 << 18, 1 << 18) for _ in range(3)] + [rng.randrange(1 << 18)] + [rng.randrange(65536) for _ in range(3)]
        screen.write(MODELS, rng.randbytes(128))
        screen.write(MODELS + 80, words(*values[:3])), screen.write(MODELS + 6, pack('<3HI', *values[4:], values[3]))
        screen.call(0x02096A04, MODELS)
        native.puzzleOrbit((c.c_int * 7)(*values), sines, out)
        assert list(unpack('<3i', screen.read(MODELS + 68, 12)) + unpack('<3i', screen.read(MODELS + 92, 12))) == out[:6], values

        # The background. It starts at the first picture and goes on for as long as the test does.
        if case < 700:
            screen.write(0x020844E8, words(1))
            screen.call(0x02098210)
            native.puzzleWave(lines, state, curve)
            assert screen.read(0x0209E8F4, 192) == bytes(lines) and [screen.read(a, 1)[0] for a in (0x0209E9B4, 0x0209E8E0, 0x0209E8E4)] == list(state), case

        # The models that take turns
        if case % 10 == 0:
            screen.call(0x02098EAC, TURNS)
            screen.write(MODELS, words(*(0x100 + i for i in range(32))))
            steps, present = [], set()
            for _ in range(rng.randrange(1, 60)):
                kind, which = rng.choice((0, 1, 2, 3)), rng.randrange(32)
                if kind in (1, 2):
                    if which in present or len(present) == 20:
                        continue
                    present.add(which)
                    screen.call(0x02098E58, TURNS, MODELS + 4 * which, kind == 2)
                elif kind == 0:
                    screen.call(0x02098E00, TURNS, MODELS + 4 * which)
                    if which in present:
                        assert screen.word(MODELS + 4 * which) == 0x100 + which  # its own way of drawing is back
                    present.discard(which)
                else:
                    screen.call(0x02098DA4, TURNS, which)
                steps += [kind, which]
            screen.call(0x02098DA4, TURNS, case // 10)
            steps += [3, case // 10]
            c.memset(out, 0xFF, 128)
            native.puzzleTurns(len(steps) // 2, (c.c_int * len(steps))(*steps), out)
            for which in present:
                assert screen.word(MODELS + 4 * which) == (0x100 + which if out[which] else 4), (steps, which)
    print(f'Matched the files and sprites of the puzzle, {cases:,} views and 700 frames of its background')
