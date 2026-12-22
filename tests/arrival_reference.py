"""Overlay 1: where the player and the partner stand when the map begins, after each scene."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from ndspy.lz10 import decompress
from unicorn.arm_const import UC_ARM_REG_SP

from screen_harness import Screen

FIELD, SAVE, PLAYER, PARTNER, MODELS = 0x02250000, 0x02260000, 0x02240000, 0x02241000, 0x02242000
GROUND, RECORD = 0x02180000, 0x02243000
STORY = (161, 162, 167, 168, 181, 182, 187, 188, 196, 197, 207, 208, 226, 228, 229, 230, 257, 622, 621, 240, 604)
CASES = 6000


def entry(data, index):
    offset, length = unpack_from('<2I', data, 32 + 8 * index)
    return data[32 + offset:32 + offset + length]


def compare_arrival(rom, native, cases=CASES, seed=0x020A0094):
    rng = Random(seed)
    screen = Screen(rom, 1, PLAYER)
    flags = (c.c_uint8 * 1024)()
    walks = []
    pointer = lambda at: pack('<2I', at, at + 256)
    screen.install({
        0x02042598: lambda value, at, size: screen.write(at, bytes(size)), 0x02017344: lambda event: flags[event],
        0x020A118C: lambda *a: 0, 0x020A6DF8: lambda *a: 0,
        0x0209DF44: lambda *a: walks.append((*a, *unpack('<2I', screen.read(screen.arm.reg_read(UC_ARM_REG_SP), 8)))),
    })
    screen.write(0x020D8DF4, pack('<I', FIELD)), screen.write(0x02089AF4, pack('<I', SAVE))
    angles = (c.c_uint8 * 258).from_buffer_copy(screen.read(0x0207347C, 258))
    grounds = []
    for number, file in enumerate(rom.files):
        name = rom.filenames.filenameOf(number)
        if name and name.startswith('Apl_Kan/P'):
            file = bytes(file)
            directory = decompress(entry(file, 3))
            grounds += [(file, variant, bytes(entry(directory, variant + 1)))
                        for variant in range(unpack_from('<I', entry(directory, 0))[0] - 1)]
    vector = lambda span=300000: [rng.randrange(-span, span) for _ in range(3)]
    read = lambda at: unpack('<3i', screen.read(at, 12))
    out, lost, doors = (c.c_int * 25)(), 0, 0
    order = list(range(len(grounds)))
    for case in range(cases):
        if case % 50 == 0:
            file, variant, raw = grounds[order[(case // 50 + seed) % len(order)]]
            screen.write(GROUND, raw)
            screen.call(0x02096ADC, GROUND, FIELD + 876)
            count, = unpack_from('<H', raw, 8)
            materials = [screen.word(screen.word(FIELD + 876 + 584 + 4 * i)) for i in range(count)]
            start, vertices = unpack_from('<I', raw, 12)[0], unpack_from('<H', raw, 4)[0]
        before = rng.choice((3, 26, 9, 12, rng.randrange(32)))
        spot = list(unpack_from('<3i', raw, start + 12 * rng.randrange(vertices)))
        spot = [a + rng.randrange(-9000, 9000) for a in spot]
        event = rng.choice((0xFFFE, 267, 618, rng.randrange(627)))
        door = rng.choice(materials + [rng.randrange(100000)])
        v = [before, event, door, *spot, rng.randrange(65536), *vector(), *vector(), *vector(), rng.randrange(-10, 40),
             rng.randrange(1000, 30000), *vector(), rng.randrange(65536)]
        flags[:] = [0] * 1024
        chance = rng.random()
        for story in STORY:
            flags[story] = rng.random() < chance
        found = native.arrivalRun(file, len(file), variant, angles, (c.c_int * 22)(*v), flags, out)
        assert found
        lost += found == 2
        screen.write(FIELD + 88, bytes(200)), screen.write(FIELD + 0x3700, bytes(0x300)), screen.write(FIELD + 0x4800, bytes(256))
        screen.write(SAVE, bytes(0x1800)), screen.write(PLAYER, bytes(1024)), screen.write(PARTNER, bytes(1024))
        screen.write(MODELS, bytes(1024))
        screen.write(SAVE + 4, pack('<H', event)), screen.write(SAVE + 122, pack('<H', before))
        screen.write(SAVE + 128, pack('<I3i3i3i3i', door, *spot, *v[7:16]))
        screen.write(SAVE + 2172, pack('<H', v[6])), screen.write(SAVE + 2175, b'\1')
        screen.write(FIELD + 1568, pack('<i', v[16])), screen.write(PLAYER, pointer(MODELS))
        screen.write(PLAYER + 100, pack('<3i', *v[18:21])), screen.write(PLAYER + 156, pack('<H', v[21]))
        for i in range(4):
            screen.write(MODELS + 256 * i, pack('<H22xi', 1, v[17]))
        walks.clear()
        screen.call(0x020A0094, PLAYER)
        place = read(PLAYER + 100)
        views = [read(FIELD + 0x37B0), read(FIELD + 204), read(FIELD + 0x38BC)]
        pan, = unpack('<I', screen.read(FIELD + 0x37AC, 4))
        assert pan or views[0] == (0, 0, 0)
        row = [*place, screen.half(PLAYER + 156), screen.ram[FIELD + 18621 - 0x02000000],
               1 - screen.ram[SAVE + 2175 - 0x02000000], screen.half(MODELS), *read(SAVE + 132), pan, screen.half(FIELD + 0x37BC),
               *views[0], screen.word(FIELD + 18484), *views[1], *views[2]]
        if found == 1:
            assert out[:22] == row, (case, before, v, out[:22], row)
            assert read(PLAYER + 124) == read(FIELD + 0x37E4) == place
            assert read(FIELD + 216) == (place[0], place[1], place[2] - 40960)
            assert screen.half(FIELD + 18584) == row[3] and screen.half(MODELS) == screen.half(MODELS + 256)
            low = screen.word(MODELS + 24) >> 4
            assert read(MODELS + 8) == (place[0], place[1] - low, place[2])
            assert read(MODELS + 256 + 8) == (place[0], place[1] - low - 409, place[2] - 409)
        assert walks == ([(423116, 79052, -327680 & 0xFFFFFFFF, 240, 1, 8)] if event == 618 else []), walks
        doors += before in (3, 26) and door in materials
        screen.write(PARTNER, pointer(MODELS + 512)), screen.write(RECORD, bytes(64))
        screen.call(0x020A6B34, PARTNER, RECORD)
        if found == 1:
            assert read(PARTNER + 100) == read(FIELD + 0x37F0) == read(MODELS + 520) == tuple(out[22:25]), (case, v)
            assert screen.half(MODELS + 512) == row[6]
    print(f'Matched {cases - lost:,} arrivals on {len(grounds)} grounds ({doors:,} through an entrance); '
          f'{lost:,} have no ground')
