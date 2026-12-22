"""Overlay 2: the lower screen of a chamber in the incubator."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import ITEM, Screen

PANEL, DATA, SAVE, SPECTROBES, TEXT = 0x02200000, 0x02250000, 0x02260000, 0x02240000, 0x02280000
CASES = 3000


def compare_partner_panel(rom, native, cases=CASES, seed=0x02096C7C):
    rng = Random(seed)
    screen = Screen(rom, 2, PANEL)
    few = lambda *values: rng.choice(values)
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    log = []

    def make(owner, on, x, y):
        screen.check(on == 0x07000400)
        log.append((screen.stack(0), signed(x), signed(y), screen.stack(1), owner))

    def icon(owner, on, x, y):
        screen.check(on == 0x07000400 and screen.stack(0) == 2)
        log.append((screen.stack(2), signed(x), signed(y), 0, owner))

    screen.install({
        0x0201CFF4: make, 0x0201CF70: icon,
        0x0201E3C4: lambda heap, name, table, number: log.append((number, screen.stack())),
        0x0201E294: lambda heap, name, table, number: log.append((number, screen.stack())),
        0x02022718: lambda zero, species, one, layer: log.append((species, screen.stack())), 0x02022638: lambda zero, sign, one, kind: log.append(('sign', sign, screen.stack())),
        0x02023394: lambda zero, row: log.append(('row', row)), 0x020426A4: lambda: 0,
        0x02042738: lambda source, to, n: log.append(('from', source, n)),
        0x02020E98: lambda at, text, mode, columns: log.append(('at', at, mode, columns, screen.stack(0))),
        0x020121E8: lambda table, person: found.get(person, 256)})
    found = {}
    out, half = (c.c_int * 256)(), (c.c_uint16 * 32)()
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 4384, words(SPECTROBES)), screen.write(SAVE + 7268, words(1, 2))

    def picture(size):
        at = screen.word(ITEM + 16)
        return list(unpack(f'<{1 + 3 * size}H', screen.read(at, 2 + 6 * size)))

    pictures = 0
    for value in range(256):  # percent for the bars, up to 100 in the game
        for right in range(2):
            for full in range(2):
                for kind, (update, setup) in enumerate(((0x02095844, 0x02095898), (0x020958C8, 0x02095904))):
                    entry = rng.choice((update, setup))
                    screen.write(DATA, pack('<BBbbI', 0, 0, right, full, DATA + 64)), screen.write(DATA + 64, bytes([value]))
                    screen.write(ITEM, rng.randbytes(76)), screen.write(ITEM + 48, words(DATA, DATA if entry == setup else value + 1))
                    screen.call(entry, 0, ITEM)
                    size = native.panelPicture(kind, value, right | full << 1, half)
                    assert picture(size) == half[:1 + 3 * size], (hex(entry), value, right, full, picture(size), half[:16])
                    pictures += 1
            screen.write(ITEM, rng.randbytes(76))
            screen.call(0x0209592C, ITEM, DATA)
            size = native.panelPicture(2, value, right, half)
            assert picture(size) == half[:1 + 3 * size], (value, right)
    for value in range(1000):
        for small, (update, setup) in ((0, (0x02095DB0, 0x02095DF4)), (1, (0x02095D38, 0x02095D7C))):
            if small and value > 255:
                continue
            entry = rng.choice((update, setup))
            screen.write(DATA, pack('<H', value) if not small else bytes([value]))
            screen.write(ITEM, rng.randbytes(76)), screen.write(ITEM + 48, words(DATA, DATA if entry == setup else value + 1))
            screen.call(entry, 0, ITEM)
            size = native.panelPicture(3, value, small << 1, half)
            assert picture(size) == half[:1 + 3 * size], (value, small, picture(size), half[:10])
            pictures += 1

    # The sprites and files
    for level in (0, 1, 127, 128, 129):
        log.clear()
        screen.write(PANEL + 77, bytes([level])), screen.write(PANEL + 77 + 64, bytes([level]))
        screen.write(PANEL + 336, bytes([1, 2]))
        screen.call(0x02097170, PANEL)
        mine = []
        for side in range(3):
            count = native.panelSprites(side, level, out)
            mine += [(*out[i:i + 3], out[i + 3] and PANEL + out[i + 3], PANEL + (12, 24, 0)[side]) for i in range(0, 4 * count, 4)]
        assert [(*item[:3], 0 if item[3] == PANEL else item[3], item[4]) for item in log] == mine, (level, log, mine)
        assert screen.read(PANEL + 337, 1) == b'\2' and screen.read(PANEL + 848, 2) == b'\xff\xff'
    log.clear()
    screen.call(0x020972B4, PANEL)
    count = native.panelFiles(out)
    assert log == [tuple(v & 0xFFFFFFFF for v in out[2 * i:2 * i + 2]) for i in range(count)], log
    lines = out[2 * count:2 * count + 8]

    shown = (c.c_uint8 * 2)(255, 255)
    for case in range(cases):
        # Who is there
        present = [rng.randrange(3) > 0 for _ in range(2)]
        species = [few(rng.randrange(256), rng.randrange(95, 230)) for _ in range(2)]
        elements, people, friends = [rng.randrange(4) for _ in range(2)], [7, 9], [few(7, 9, 11, 0) for _ in range(2)]
        levels = [few(1, 127, 128, 200) for _ in range(2)]
        found.clear()
        found.update({person: rng.randrange(256) for person in (7, 9, 11) if rng.randrange(4)})
        screen.write(PANEL + 332, pack('<2H', *(5 + i if present[i] else 0xFFFF for i in range(2))))
        for i in range(2):
            screen.write(PANEL + 60 + 64 * i, rng.randbytes(64))
            screen.write(PANEL + 60 + 64 * i, pack('<H', species[i])), screen.write(PANEL + 88 + 64 * i, pack('<2H', people[i], friends[i]))
            screen.write(PANEL + 77 + 64 * i, bytes([levels[i], elements[i] << 1 | rng.randrange(32) << 3]))
            screen.write(PANEL + 188 + 58 * i, rng.randbytes(56))
            if rng.randrange(2):  # a value at its limit
                screen.write(PANEL + 224 + 58 * i, screen.read(PANEL + 64 + 64 * i, 2))
        screen.call(0x02096064, PANEL)
        for i in range(2):
            for k in range(3):
                value, limit = screen.half(PANEL + 64 + 64 * i + 4 * k), screen.half(PANEL + 224 + 58 * i + 2 * k)
                assert screen.read(PANEL + 356 + 160 * k + 80 * i + 43, 1)[0] == native.panelFull(value, limit, levels[i]), (value, limit, levels)
        screen.call(0x0209675C, PANEL, 3)
        states = [native.panelFriend(present[i], friends[i] in found, present[1 - i], friends[i] == people[1 - i]) for i in range(2)]
        assert list(unpack('<2I', screen.read(PANEL + 348, 8))) == states, (present, friends, found)
        screen.call(0x0209659C, PANEL)
        assert screen.word(PANEL + 340) == native.panelHidden(*present) and screen.read(PANEL + 850, 1) == b'\2'
        log.clear()
        screen.write(PANEL + 36, words(TEXT))
        screen.call(0x020961F0, PANEL)
        names = []
        for i in range(2):
            if present[i]:
                names.append(('row', native.panelAttack(species[i], elements[i])))
        for i in range(2):
            if not present[i]:
                continue
            sources = [(PANEL + 92 + 64 * i, 30), (PANEL + 188 + 58 * i, 24), (None, 22)]
            if friends[i] in found:
                sources.append((SPECTROBES + 64 * found[friends[i]] + 32, 30))
            for (source, size), line in zip(sources, lines[4 * i:]):
                names += [('from', source, size), ('at', TEXT + 32 * line, 2, 32, 3)]
        names.append(('from', TEXT, 3072))
        assert [(('from', None, 22) if item[0] == 'from' and item[2] == 22 else item) for item in log] == names, (log, names)

        now = (c.c_uint16 * 2)(*(few(shown[i], species[i]) for i in range(2)))
        screen.write(PANEL + 848, bytes(shown))
        for i in range(2):
            screen.write(PANEL + 60 + 64 * i, pack('<H', now[i]))
        log.clear()
        screen.call(0x020966A4, PANEL)
        count = native.panelIcons(shown, now, out)
        assert screen.read(PANEL + 848, 2) == bytes(shown)
        assert [item for item in log if item[0] != 'sign'] == [(out[3 * k + 1], out[3 * k + 2]) for k in range(count)], log
        assert [item[2] for item in log if item[0] == 'sign'] == [14 + out[3 * k] for k in range(count)]

        kind = rng.randrange(9)
        screen.write(PANEL + 40, words(kind)), screen.write(PANEL + 88, pack('<2H', 7, 1)), screen.write(PANEL + 152, pack('<2H', 9, 2))
        screen.write(PANEL + 312, words(100))
        elapsed = few(50, 100, 150)
        screen.call(0x0209699C, PANEL, elapsed)
        together = native.panelBefriends(kind) and elapsed >= 100
        assert [screen.half(PANEL + 90), screen.half(PANEL + 154)] == ([9, 7] if together else [1, 2]), (kind, elapsed)
        assert screen.word(PANEL + 312) == max(0, 100 - elapsed)
    print(f'Matched {pictures:,} pictures of the partners\' panel and {cases:,} pairs of partners on it')
