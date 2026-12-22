"""Resident code 0201890C, 02017FF0, 020181A0 and 0201802C: flat animated pictures as commands for the 3D display."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_MEM_WRITE

from screen_harness import Screen

LIST, NODE, SET = 0x02220000, 0x02220100, 0x02221000
RECORD, SEQUENCES, STEPS, PICTURES, PARTS, FILE, SINES = 0x02230000, 0x02240000, 0x02242000, 0x02246000, 0x02248000, 0x02256000, 0x0206F47C


def compare_billboards(rom, native, sets=150, frames=60, seed=0x020181A0):
    rng, screen, commands, moved = Random(seed), Screen(rom, 1), [], []
    few = lambda *values: rng.choice(values)
    table = [unpack('<2h', screen.read(SINES + 4 * i, 4)) for i in range(4096)]

    def turn(axis):
        # The game passes a sine and a cosine; the angles of all three axes are checked against the table.
        def stub(sine, cosine):
            commands.extend((axis, (sine, cosine)))
        return stub

    given = [0, 0]  # texture memory for pixels and colors, in 8 bytes

    screen.install({0x02018D44: lambda heap, size, tag: RECORD, 0x020179D4: lambda heap, source, size: given[0], 0x0201797C: lambda heap, source, size: given[1],
                    0x0203C2BC: turn(0), 0x0203C280: turn(1), 0x0203C244: turn(2),
                    0x02006424: lambda kind, to, source, size: screen.check(kind == 1) or moved.extend((to, source, size))})
    screen.arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, at, size, value, user: commands.extend((at - 0x04000000, value & 0xFFFFFFFF)),
                        begin=0x04000400, end=0x040005FF)
    made = (c.c_uint8 * 4096)()
    memory = (c.c_uint8 * len(screen.ram)).from_buffer(screen.ram)
    for number in range(400):
        pictures, sequences, streamed, play = rng.randrange(1, 20), rng.randrange(2, 12), rng.randrange(2), rng.choice((-1, 0, 1))
        first = [4 * pictures + rng.randrange(100) * (i > 0) for i in range(pictures)]
        screen.write(PICTURES, b''.join(pack('<4H', at, *(rng.randrange(1 << 16) for _ in range(3))) for at in first) + b'\xff' * 256)
        screen.write(STEPS, pack('<4H', sequences, 0, 0, 0) + b''.join(pack('<H', 4 + sequences + 4 * i) for i in range(sequences)) + bytes(8 * sequences + 8))
        loaded = rng.random() < .5
        given[:] = rng.randrange(1, 0x10000), rng.randrange(1, 0x10000)
        screen.write(SET, pack('<9I', 0, 0, given[1] * loaded, 0x02300000, 64, given[0] * loaded, PICTURES, PICTURES, STEPS))
        screen.write(LIST, pack('<4I', NODE, 0, NODE, 0)), screen.write(NODE, bytes(8)), screen.write(RECORD, bytes(4096))
        if screen.call(0x0201890C, 0, LIST, SET, streamed) != RECORD:
            raise AssertionError(number)
        if play >= 0:
            screen.call(0x02017FF0, RECORD, play)
        size = native.billboardCreate(memory, RECORD, SET, streamed, given[0] * 8, given[1] * 8, play, made)
        assert screen.read(RECORD, size) == bytes(made[:size]), (number, [hex(i) for i, (a, b) in enumerate(zip(screen.read(RECORD, size), made)) if a != b])
        assert unpack('<4I', screen.read(LIST, 16)) == (NODE, NODE, 0, 1)
    drawn = steps = 0
    out, transfers, sent = (c.c_uint32 * 8192)(), (c.c_uint32 * 256)(), c.c_int()
    for number in range(sets):
        parts, places = bytearray(), []
        for _ in range(8):
            places.append(PARTS + len(parts))
            for _ in range(few(0, 1, 1, 2, 5, 12)):
                parts += pack('<4H', rng.randrange(0xFFFF), rng.randrange(0xC000), rng.randrange(1 << 16), rng.randrange(1 << 16))
            parts += b'\xff' * 8
        screen.write(PARTS, bytes(parts)), screen.write(PICTURES, pack('<8I', *places))
        sequences, entries = bytearray(), bytearray()
        for _ in range(4):
            starts, first = [], len(entries)
            for _ in range(rng.randrange(1, 7)):
                if starts and rng.random() < .4:
                    entries += pack('<H2hH', 7, rng.randrange(-300, 300), rng.randrange(-300, 300), 0)
                starts.append((len(entries) - first) // 8)
                entries += pack('<4H', 1, rng.randrange(8), rng.randrange(1, 7), rng.randrange(1 << 16))
            if rng.random() < .2:
                entries += pack('<H2hH', 7, 5, 6, 0)
            entries += bytes(8)
            sequences += pack('<2HI', few(0, 1, 2), few(0, *starts), STEPS + first)
        screen.write(SEQUENCES, bytes(sequences)), screen.write(STEPS, bytes(entries))
        screen.write(FILE + 12, pack('<I', 0x02300000))
        record = bytearray(rng.randbytes(0x74))
        record[0:2] = pack('<H', few(1, 1, 1, 1, 1, 1, 0))
        record[0x50:0x64] = pack('<2I6H', 8 * rng.randrange(0x4000), 8 * rng.randrange(0x3000), 0, rng.randrange(4), 4, rng.randrange(4), 1, 0)[:20]
        record[0x5A:0x64] = pack('<5H', 4, rng.randrange(4), 1, 0, 0)
        record[0x64:0x74] = pack('<4I', few(0, 1), PICTURES, SEQUENCES, FILE)
        mine = (c.c_uint8 * len(record))(*record)
        screen.write(RECORD, bytes(record))
        ram = (c.c_uint8 * len(screen.ram)).from_buffer(screen.ram)
        for frame in range(frames):
            commands.clear(), moved.clear()
            screen.call(0x020181A0, RECORD)
            count = native.billboardDraw(mine, ram, out, transfers, c.byref(sent))
            expected = [table[v] if i % 2 and out[i - 1] < 3 else v for i, v in enumerate(out[:count])]
            got = [(v[0] - (v[0] >> 31 << 32), v[1] - (v[1] >> 31 << 32)) if isinstance(v, tuple) else v for v in commands]
            place = number, frame
            assert got == expected, (place, len(got), len(expected), next(((i // 2, hex(expected[i & ~1]), a, b) for i, (a, b) in enumerate(zip(got, expected)) if a != b), None))
            assert moved == transfers[:3 * sent.value], place
            assert screen.read(RECORD, len(record)) == bytes(mine), (place, screen.read(RECORD + 0x5C, 8).hex(), bytes(mine)[0x5C:0x64].hex())
            drawn += expected.count(0x504)
            steps += len(moved) // 3
    assert drawn > 5000 and steps > 500
    print(f'Billboards: 400 new ones, {drawn:,} rectangles and {steps:,} copies in {sets * frames:,} frames match')
