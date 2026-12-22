"""Overlay 6: what the title shows of the saved game."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

SAVE, SCENE, SPRITE, RECORD, PACKED = 0x02260000, 0x02240000, 0x02250000, 0x02270000, 0x02280000
HEADINGS = {0: ('Play Time', 'Planet'), 1: ('Play Time', 'Planet')}
ROOMS = [(planet << 12) | (part << 8) | room for planet in range(1, 8) for part in range(0, 6) for room in (1, 8)]
CASES = 3000


def compare_save_summary(rom, native, cases=CASES, seed=0x020A0870):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    lines, loaded, planets, parts, widths = [], [], [], [], []

    def text_of(at):
        letters = []
        while screen.half(at + 2 * len(letters)) != 0xFFFF:
            letters.append(screen.half(at + 2 * len(letters)))
        return letters

    def draw(buffer, text, width, height):
        screen.check((buffer, width, height, screen.stack(1)) == (PACKED, 32, 2, 0))
        lines.append((text_of(text) if text != RECORD + 22 else 'place', screen.stack(0), screen.stack(2)))

    def width(text, font):
        widths.append(rng.randrange(20, 48))
        return widths[-1]

    def planet(heap, number, one):
        planets.append(number)
        return RECORD

    def load(heap, pack_, table, number):
        loaded.append(number)
        return PACKED

    skip = lambda *a: 0
    screen.install({0x0201E184: load, 0x0201DB2C: load, 0x02006424: skip, 0x0203BA10: lambda: 0x06200000, 0x020232B4: planet,
                    0x02023270: lambda heap, number, one: parts.append(number) or RECORD + 0x100, 0x02021C3C: width,
                    0x0209DDB8: skip, 0x0209DCC4: draw, 0x0209DD30: skip, 0x0209DC60: skip, 0x0209DC78: skip, 0x0201FBD0: lambda *a: PACKED,
                    0x0201D068: lambda *a: SPRITE})
    screen.write(0x02089AF4, pack('<I', SAVE))
    out, seen = (c.c_int * 20)(), set()
    for case in range(cases):
        room, seconds = ROOMS[case % len(ROOMS)] | rng.randrange(16) << 4, rng.choice((rng.getrandbits(32), rng.randrange(4000000)))
        language = rng.randrange(6)
        screen.write(SAVE + 5684, pack('<H', room)), screen.write(SAVE + 7264, pack('<I', language))
        screen.write(SCENE + 7724, pack('<I', seconds))
        screen.write(RECORD + 48, bytes(range(4)))
        for made in (lines, loaded, planets, parts, widths):
            made.clear()
        screen.call(0x020A0870, SCENE)
        native.saveSummaryRun(room, c.c_uint32(seconds), (c.c_int * 4)(*widths, 0, 0), out)
        mine = list(out)
        assert (mine[0], mine[1]) == (planets[0], parts[0]), (hex(room), mine[:2], planets, parts)
        assert mine[6:12] == lines[2][0] and lines[3][0] == 'place', (seconds, mine[6:12], lines)
        assert [(mine[13 + 2 * i], mine[12 + 2 * i]) for i in range(4)] == [(x, at) for _, x, at in lines], (mine[12:], lines)
        headings = tuple(''.join(chr(v + 32) for v in text) for text, _, _ in lines[:2])
        assert language > 1 or headings == HEADINGS[language], headings
        seen.add((language, headings))
        if mine[1] == 3:
            continue  # no planet has a fourth part: the original reads the next row
        # The picture
        loaded.clear()
        screen.write(SPRITE + 20, pack('<II', 128 << 16, 96 << 16))
        screen.call(0x020A1D5C, SCENE)
        assert loaded == mine[2:3] + [number for number in mine[3:4] if number != 0xC53], (hex(room), mine, loaded)
        assert screen.read(SPRITE + 20, 8) == pack('<ii', 128 + mine[4] << 16, 96 + mine[5] << 16), hex(room)
    assert len(seen) == 6
    print(f'Matched {cases:,} summaries of the saved game over {len(ROOMS)} rooms in six languages')
