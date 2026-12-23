"""Overlay 2: the list of the moving screen (020AF4F0), a pixel under the brush (020A6FC0) and the first places of the lights (020A4D3C)."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

STATE, RECORDS, TABLE, ROWS, MAPS = 0x02211BB4, 0x02240000, 0x02250000, 0x02260000, 0x02270000
DISPLAY, LAYERS = 0x02089C10, 0x02089CF0
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def prepare(rom):
    screen = Screen(rom, 2, STATE)
    screen.install({0x020426A4: lambda to, value, size: screen.write(to, bytes([value]) * size),
                    0x02042568: lambda source, to, size: screen.write(to, screen.read(source, size)), 0x02022DE8: lambda species: species % 64})
    for i in range(22):
        screen.write(LAYERS + 28 * i, words(MAPS + 0x8000 * i, 0x8000, MAPS + 0x8000 * i))
    return screen


def compare_incubator_details(rom, native, cases=1500, pixels=40000, seed=0x020AF4F0):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = prepare(rom)
    frames, papers = MAPS + 0x8000 * 17, MAPS + 0x8000 * 16
    screen.write(TABLE, rng.randbytes(80 * 64))
    drawings = 0
    for case in range(cases):
        scroll = few(-7, 0, 1, 95, 96, 104, rng.randrange(2419), rng.randrange(2419))
        drawn, again = few(scroll, 0, rng.randrange(2419)), rng.randrange(2)
        cards = [v for _ in range(31) for v in (few(0, rng.randrange(1, 300)), few(0, 1, 100))]
        for i in range(31):
            screen.write(RECORDS + 64 * i, pack('<2H', *cards[2 * i:2 * i + 2])), screen.write(STATE + 2176 + 4 * i, words(RECORDS + 64 * i))
        screen.write(STATE + 2304, words(TABLE)), screen.write(STATE + 0x3C, words(ROWS)), screen.write(ROWS, rng.randbytes(384))
        screen.write(STATE + 0x30, pack('<2h2xhH', scroll, drawn, 96, again))
        screen.write(frames, rng.randbytes(2048)), screen.write(papers, rng.randbytes(2048)), screen.write(DISPLAY + 26, pack('<HHH', 7, 0, 9))
        mine = [(c.c_uint16 * 1024).from_buffer_copy(screen.read(at, 2048)) for at in (frames, papers)]
        state = (c.c_int * 3)(scroll, drawn, again)
        offset = native.movingListPicture(state, (c.c_uint16 * 62)(*cards), TABLE, screen.ram, mine[0], (c.c_uint16 * 192).from_buffer_copy(screen.read(ROWS, 384)), mine[1])
        screen.call(0x020AF4F0, STATE)
        assert screen.read(frames, 2048) == bytes(mine[0]) and screen.read(papers, 2048) == bytes(mine[1]), (case, scroll, drawn, again)
        got = unpack('<2h4xH', screen.read(STATE + 0x30, 10))
        assert got == tuple(state), (case, got, tuple(state))
        moved = scroll != drawn or again
        drawings += moved
        assert unpack('<h2xh', screen.read(DISPLAY + 26, 6)) == ((offset, offset) if moved else (7, 9)), case

    shown, hidden, tiles, under = (MAPS + 0x8000 * i for i in (15, 17, 5, 7))
    for at, size in ((shown, 2048), (hidden, 2048), (tiles, 32768), (under, 32768)):
        screen.write(at, rng.randbytes(size))
    buffers = [(c.c_uint16 * 1024).from_buffer_copy(screen.read(at, 2048)) for at in (shown, hidden)]
    buffers += [(c.c_uint8 * 32768).from_buffer_copy(screen.read(at, 32768)) for at in (tiles, under)]
    for case in range(pixels):
        x, y = rng.randrange(256), rng.randrange(192)
        native.revealPixel(x, y, *buffers)
        screen.call(0x020A6FC0, x, y)
        at = tiles + (screen.half(shown + 2 * (x // 8 + y // 8 * 32)) & 1023) * 32
        assert screen.read(at, 32) == bytes(buffers[2])[at - tiles:at - tiles + 32], (x, y)
    assert screen.read(tiles, 32768) == bytes(buffers[2])

    # The ring of the lights begins at the places of RingMenu.
    work = 0x02200000
    screen.call(0x020A4D3C, work)
    native.ringCreate.restype = c.c_void_p
    ring, out = c.c_void_p(native.ringCreate(0, 4)), (c.c_int * 18)()
    native.ringRead(ring, 4, (c.c_int16 * 8192).from_buffer_copy(screen.read(0x0206F47C, 16384)), out)
    native.ringDestroy(ring)
    for i in range(4):
        piece = work + 0x11F20 + 60 * i
        tilt, zero, angle, number, *arm = unpack('<4H3i', screen.read(piece, 20))
        assert (angle, *unpack('<3i', screen.read(piece + 32, 12))) == tuple(out[2 + 4 * i:6 + 4 * i]), (i, angle, list(out))
        assert (tilt, zero, number, arm, unpack('<3i', screen.read(piece + 20, 12))) == (280 * 182 & 0xFFFF, 0, i, [0x14C0, 0x14C0, -0x3000], (60, 60, 60)), i
    print(f'Matched {drawings:,} drawings of the list of the moving screen, {pixels:,} uncovered pixels and the first ring of lights')
