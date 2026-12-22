"""Resident code 0202044C and 020202B8: characters, colours and cleared rectangles of the field's text window."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

FONTS, INKS, WINDOWS, COLUMNS, TILES = 0x0208A764, 0x0208A798, 0x0208A7A8, 0x0206EE40, 0x02250000


def compare_text_window(rom, native, codes=20000, rectangles=300, seed=0x0202044C):
    rng, screen, seen = Random(seed), Screen(rom, 1), []
    few = lambda *values: rng.choice(values)
    chosen = {}
    screen.install({0x02021B58: lambda font, code: chosen.update(bank=code // 400) or 0x1000 + font,
                    0x02021A30: lambda font, sheet, place, to: chosen.update(place=place) or screen.check(sheet == 0x1000 + font),
                    0x02021840: lambda font, ink, to, x: seen.append((font, ink, chosen['bank'] * 400 + chosen['place'], x, screen.stack(0), to))})
    colours = 0
    for case in range(codes):
        slot, font, ink, code = rng.randrange(4), rng.randrange(4), rng.randrange(16), few(rng.randrange(1600), 0xFF00 | rng.randrange(256))
        x, y, offset, buffer = rng.randrange(256), rng.randrange(192), rng.randrange(1024), few(0, 0x02260000)
        screen.write(FONTS + 2 * slot, pack('<H', font)), screen.write(INKS + 4 * slot, pack('<I', ink)), screen.write(WINDOWS + 4 * slot, pack('<I', TILES))
        seen.clear()
        screen.write(0x023FF000, pack('<6I', 256, 192, buffer, offset, 0, 0))
        screen.call(0x0202044C, slot, code, x, y)
        out, now = (c.c_int * 5)(), c.c_int(ink)
        drawn = native.textWindowPut(font, c.byref(now), code, x, y, out)
        base = (buffer + 32 if buffer else TILES) + 32 * offset
        assert seen == ([(*out, base)] if drawn else []) and screen.word(INKS + 4 * slot) == now.value, (case, hex(code), seen, list(out))
        colours += now.value != ink
    for case in range(rectangles):
        slot, font = rng.randrange(4), rng.randrange(4)
        columns = screen.half(COLUMNS + 2 * font) // 8
        left = few(0, 0, rng.randrange(8 * columns - 8))
        right, top = few(left, rng.randrange(left, 8 * columns)), rng.randrange(60)
        bottom = top + rng.randrange(20)
        tiles = rng.randbytes(32 * columns * 10)
        mine = (c.c_uint8 * len(tiles))(*tiles)
        screen.write(TILES, tiles), screen.write(FONTS + 2 * slot, pack('<H', font)), screen.write(WINDOWS + 4 * slot, pack('<I', TILES))
        screen.write(0x023FF000, pack('<I', bottom))
        screen.call(0x020202B8, slot, left, top, right)
        native.textWindowClear(mine, columns, left, top, right, bottom)
        assert screen.read(TILES, len(tiles)) == bytes(mine), (case, left, top, right, bottom)
    assert colours > 100
    print(f'Text window: {codes:,} characters and {rectangles} rectangles match')
