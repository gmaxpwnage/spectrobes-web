"""Resident code 0201A8A8 to 0201B880: the two sprite lists of the field's scenes."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

LIST, RECORDS, PICTURES, OAM = 0x02230000, 0x02240000, 0x02250000, 0x02089F58
CURSORS, NEXT, TILES = (0x02089B68, 0x02089B60), (0x02089B3C, 0x02089B48), (0x02089E40, 0x02089E5C)


def compare_field_sprites(rom, native, cases=4000, seed=0x0201A8A8):
    rng, screen, moved = Random(seed), Screen(rom, 1), []
    few = lambda *values: rng.choice(values)
    screen.install({0x020420C4: lambda a, source, to, size: screen.check(a == 3) or moved.extend((source, to, size))})
    written = 0
    for case in range(cases):
        kind, starts, pictures = case % 2, [], bytearray()
        for _ in range(12):
            starts.append(PICTURES + len(pictures))
            parts = few(0, 1, 1, 2, 4, 9, 20)
            pictures += pack('<H', parts) + (pack('<2H', rng.randrange(1 << 16), few(0, 1, 32, 512, rng.randrange(1 << 16))) if kind else b'')
            for _ in range(parts):
                pictures += pack('<3H', rng.randrange(0xC000), rng.randrange(1 << 16), few(rng.randrange(1 << 16), 0x3F4 + rng.randrange(12)))
        screen.write(PICTURES, bytes(pictures))
        count, size = rng.randrange(12), (92, 104)[kind]
        records = bytearray(rng.randbytes(size * count))
        for at in range(0, size * count, size):
            def put(offset, form, *values):
                records[at + offset:at + offset + len(pack('<' + form, *values))] = pack('<' + form, *values)
            place = rng.randrange(-60, 300) << 16 | rng.randrange(1 << 16), rng.randrange(-60, 230) << 16 | rng.randrange(1 << 16)
            put(0, 'I', few(0, 1, 1, 1, 1, 0x02070000)), put(0x10, 'I', few(0, *starts))
            if kind:
                scale = lambda: few(4096, 4096, 0, 2048, 8192, -4096, rng.randrange(-20000, 20000))
                put(0x20, 'I', few(0, 1)), put(0x28, '2i', scale(), scale()), put(0x30, 'I', few(0, 1, 1, 2)), put(0x34, '2i', *place)
                put(0x46, 'B', few(0, 128, 1, 2, 130, rng.randrange(256))), put(0x4B, 'B', few(rng.randrange(16), rng.randrange(256)))
            else:
                block = few(8, 16, 32, 64)
                put(0x14, '2i', *place), put(0x24, 'I', few(0, 0, 1)), put(0x28, '3H', block * rng.randrange(1, 9), block, few(8, 16, 32, 64))
                put(0x30, '2i', few(4096, -4096, 2048, rng.randrange(-9000, 9000)), few(4096, -4096, 2048, rng.randrange(-9000, 9000)))
                put(0x3E, 'B', few(0, 128, 1, 2, 130, rng.randrange(256)))
        scroll = few(0, rng.randrange(-300, 300)), few(0, rng.randrange(-300, 300))
        first = few(0, rng.randrange(20))
        values = [OAM + 1024 * i + 8 * few(0, 0, rng.randrange(128), 125, 128) for i in range(2)]
        values += [rng.randrange(1024), rng.randrange(1024), 0x06400000, 0x06600000, few(32, 64, 128), few(32, 64, 128)]
        for i in range(2):
            screen.write(CURSORS[i], pack('<I', values[i])), screen.write(NEXT[i], pack('<H', values[2 + i]))
            screen.write(TILES[i], pack('<2I', values[4 + i], values[6 + i]))
        screen.write(LIST, pack('<3I2h', count, RECORDS, first, *scroll)), screen.write(RECORDS, bytes(records)), screen.write(OAM, rng.randbytes(2048))
        ram = (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram) if case == 0 else ram
        for at, length in ((PICTURES, len(pictures)), (OAM, 2048)):
            c.memmove(c.byref(ram, at - 0x02000000), screen.read(at, length), length)
        mine, v, transfers = (c.c_uint8 * (len(records) + 1))(*records), (c.c_uint32 * 8)(*values), (c.c_uint32 * 64)()
        sent = native.fieldSpritesDraw(kind, count, mine, first, *scroll, ram, v, transfers)
        moved.clear()
        screen.call((0x0201A8A8, 0x0201B1B8)[kind], LIST)
        if kind:
            screen.call(0x0201B10C, LIST)
        screen.call((0x0201AD64, 0x0201B814)[kind], LIST)
        assert moved == list(transfers[:3 * sent]), (case, moved[:6], transfers[:6])
        theirs, own = screen.read(OAM, 2048), bytes(memoryview(ram)[OAM - 0x02000000:OAM - 0x02000000 + 2048])
        assert theirs == own, (case, kind, next((hex(i), theirs[i & ~1:][:2].hex(), own[i & ~1:][:2].hex()) for i in range(2048) if theirs[i] != own[i]))
        assert [screen.word(a) for a in CURSORS] + [screen.half(a) for a in NEXT] == v[:4], case
        assert screen.read(RECORDS, len(records)) == bytes(mine)[:-1], case
        written += sum(v[:2]) - sum(values[:2]) >> 3
        if kind:
            across = few(4096, rng.randrange(1 << 14)), few(4096, rng.randrange(1 << 14))
            mirror, out = few(0, 1, 1, 2), (c.c_int * 4)()
            screen.call(0x0201B728, RECORDS, mirror, *across)
            native.fieldSpritesTransform(mirror, *across, out)
            assert [screen.word(RECORDS + a) for a in (0x20, 0x30, 0x28, 0x2C)] == list(out), case
    assert written > cases
    print(f'Field sprites: {written:,} entries of {cases:,} lists match')
