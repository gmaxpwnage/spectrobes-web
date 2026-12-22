"""Overlay 1: the things that lie buried in each room, and the models that show them."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from ndspy.lz10 import decompress

from arrival_reference import entry
from screen_harness import Screen

FIELD, SAVE, HEAD, DIRECTORY, GROUND = 0x02250000, 0x02260000, 0x02240000, 0x02200000, 0x02180000
KINDS, PART, MARKS, ITEMS, MODELS = 0x02241000, 0x02244000, 0x02245000, 0x02246000, 0x02248000
CASES = 3


def compare_buried(rom, native, cases=CASES, seed=0x0209BD8C):
    rng = Random(seed)
    screen = Screen(rom, 1, SAVE)
    randoms, used, made = (c.c_uint * 4000)(), [0], []

    def random(limit):
        used[0] += 1
        return randoms[used[0] - 1] % limit

    def part(a, item, b):
        screen.check((a, b) == (0, 1))
        screen.write(PART + 30, pack('<H', bodies[item - 501] | rng.getrandbits(14) << 2))
        return PART

    def model(*a):
        made.append(MODELS + 128 * len(made))
        screen.write(made[-1], bytes(128))
        return made[-1]

    screen.install({
        0x02007A88: random, 0x02023870: part, 0x0201890C: model, 0x0201E184: lambda *a: screen.check(a[3] == 111) or KINDS,
        0x02042598: lambda value, at, size: screen.write(at, bytes(size)), 0x02006E44: lambda *a: 0, 0x02006E08: lambda *a: 0,
        0x02007114: lambda heap, size: screen.write(ITEMS, bytes(size)) or ITEMS,
        **{a: lambda *b: 0 for a in (0x02010424, 0x02017F9C, 0x02017F70, 0x02017F58, 0x02017F40)},
        0x0200F790: lambda *a: HEAD + 64, 0x0200F354: lambda *a: HEAD + 64,
    })
    screen.write(0x020D8DF4, pack('<I', FIELD)), screen.write(0x02089AF4, pack('<I', SAVE))
    screen.write(FIELD + 12, pack('<I', HEAD))
    screen.write(HEAD + 8, pack('<I', DIRECTORY)), screen.write(HEAD + 72, pack('<I', HEAD + 128))
    angles = (c.c_uint8 * 258).from_buffer_copy(screen.read(0x0207347C, 258))
    out, count = (c.c_int * 4000)(), c.c_int()
    rooms = items = standing = 0
    for number, file in enumerate(rom.files):
        name = rom.filenames.filenameOf(number)
        if not name or not name.startswith('Apl_Kan/P'):
            continue
        file = bytes(file)
        grounds = decompress(entry(file, 3))
        for index in range(4, unpack_from('<I', entry(file, 0))[0]):
            raw = entry(file, index)
            if not raw or raw[0] != 16:
                continue
            directory = bytes(decompress(raw))
            header = entry(directory, 1)
            if len(header) != 56 or not header[42] & 2:
                continue
            rooms += 1
            screen.write(DIRECTORY, directory)
            screen.write(FIELD + 1564, header)
            for case in range(cases):
                variant = rng.randrange(unpack_from('<I', entry(grounds, 0))[0] - 1)
                screen.write(GROUND, bytes(entry(grounds, variant + 1)))
                screen.call(0x02096ADC, GROUND, FIELD + 876)
                rows = (c.c_int16 * 4096)()
                for i in range(0, 4096, 2):
                    rows[i] = rng.choice((rng.randrange(1, 70), rng.randrange(501, 756), rng.randrange(1, 756),
                                          rng.choice((40, 41, 60, 61, 64, 65, 500, 501))))
                bodies = bytes(rng.randrange(4) for _ in range(256))
                screen.write(KINDS, pack('<I', 2048) + bytes(rows))
                randoms[:] = [rng.getrandbits(16) for _ in range(4000)]
                used[0] = 0
                size = native.buriedRun(directory, len(directory), file, len(file), variant, angles, randoms, rows,
                                        bodies, out, c.byref(count))
                assert size >= 0, (name, index)
                before = rng.choice((0, 1, 2, 3, 9, 14, 26))
                assert native.buriedSource(before) == 0
                screen.write(SAVE + 122, pack('<H', before)), screen.write(SAVE + 104, b'\xff' * 16)
                screen.call(0x0209BD8C)
                assert size == screen.half(FIELD + 2108) and used[0] == count.value and screen.read(SAVE + 104, 16) == bytes(16)
                made.clear()
                screen.write(MARKS, bytes(4096))
                screen.call(0x020A927C, MARKS, count=20000000)
                assert len(made) == size
                for i in range(size):
                    found = [*unpack('<3iHhI', screen.read(ITEMS + 20 * i, 20)), screen.half(made[i] + 92),
                             c.c_int(screen.word(made[i] + 12)).value]
                    assert out[8 * i:8 * i + 8] == found, (name, index, i, out[8 * i:8 * i + 8], found)
                    standing += found[7] != 0
                items += size
                # What the save keeps comes back, and the rest of the scenes start with nothing.
                kept = rng.randbytes(20 * size)
                screen.write(SAVE + 184, kept), screen.write(FIELD + 1564, header)
                before = rng.randrange(31)
                screen.write(SAVE + 122, pack('<H', before))
                if before not in (0, 1, 2, 3, 9, 14, 26):
                    screen.call(0x0209BD8C)
                    expected = {1: kept, 2: bytes(len(kept))}[native.buriedSource(before)]
                    assert screen.read(ITEMS, 20 * size) == expected, before
    print(f'Matched {items:,} buried items over {rooms} rooms, {standing:,} of them on the ground')
