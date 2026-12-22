"""Overlay 1: the frame, the tiles and the name plate of the dialogue box."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

SCENE, TEXT, SIZE, MAP = 0x02240000, 0x02230000, 0x1000, 0x06000000
ROWS = 4, 6, 8
CASES = 6000


def compare_dialogue_box(rom, native, cases=CASES, seed=0x020C7B34):
    rng = Random(seed)
    screen = Screen(rom, 1, SCENE)
    log = screen.events.extend
    columns = [0]
    screen.install({
        0x02042598: lambda value, to, n: screen.check(value == 0) or screen.write(to, bytes(n)),
        0x0203B878: lambda: MAP, 0x020C6F00: lambda text: columns[0],
        0x02006424: lambda channel, to, source, n: log((channel, to, source, n)),
    })
    inner = (c.c_uint8 * 27).from_buffer_copy(screen.read(0x020CE674, 27))
    colors = bytes(rng.randrange(4) for _ in range(256))
    screen.write(screen.word(0x020D5730), colors)
    colors = (c.c_uint8 * 256).from_buffer_copy(colors)
    compared = {'frames': 0, 'boxes': 0, 'plates': 0}

    def check(mode, values, entry, *args, name=''):
        mine = (c.c_uint8 * SIZE).from_buffer_copy(screen.read(SCENE, SIZE))
        native.dialogueBoxRun(mode, (c.c_int * 8)(*values), mine, inner, colors)
        screen.events.clear()
        screen.call(entry, *args)
        theirs = screen.read(SCENE, SIZE)
        assert bytes(mine) == theirs, (name, hex(entry), values, [
            (hex(i), a, b) for i, (a, b) in enumerate(zip(mine, theirs)) if a != b][:12])

    for case in range(cases):
        size, style = rng.randrange(1, 4), rng.randrange(4)
        width, rows = rng.randrange(12, 27), ROWS[size - 1]
        screen.write(SCENE, rng.randbytes(SIZE))
        frame = SCENE + 0xBF8
        check(0, (width - 4, rows, style), 0x020C787C, frame, width - 4, rows, style, name=case)
        for _ in range(rng.randrange(1, 120)):
            check(1, (), 0x020C77C4, frame, name=case)
            compared['frames'] += 1
        side, kind, centered = rng.randrange(2), rng.randrange(5), rng.randrange(2)
        x, y = rng.randrange(0, 33 - width), rng.randrange(20)
        screen.write(SCENE + 0xDAC, pack('<4i', side, kind, centered, size))
        screen.write(SCENE + 0xDC4, pack('<3i', width, x, y))
        check(2, (size, side, kind, centered, width, x, y), 0x020C6A8C, SCENE, name=case)
        assert screen.events[-4:] == [7, MAP + 64 * y, SCENE + 868, 64 * (rows + 2)], screen.events
        compared['boxes'] += 1
        columns[0], right = rng.randrange(6, 16), rng.randrange(2)
        shown = rng.randrange(4) != 0
        screen.write(TEXT + 20, pack('<I', 0xC0000 if right else 0x40000))
        check(3, (columns[0] if shown else 0, right), 0x020C6490, SCENE, TEXT, TEXT, int(shown), name=case)
        assert screen.events[-4:] == [7, MAP + 1280, SCENE + 1636, 256], screen.events
        compared['plates'] += 1
    print(f"Matched {compared['frames']:,} updates of the dialogue box's frame, {compared['boxes']:,} boxes "
          f"and {compared['plates']:,} name plates")
