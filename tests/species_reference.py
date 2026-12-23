"""The updates of single species in a battle, overlay 4: 98 functions, with every byte of six fighters and four effects compared."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

CTX, UNITS, EFFECTS, SCENE, ARENA, SAVE = 0x02210000, 0x02211000, 0x02213000, 0x02220000, 0x02214000, 0x02216000
UNIT, EFFECT, CLOCK = 1132, 788, 0x02084558
UPDATES = '''
20B6E78 20B733C 20B7484 20B775C 20B76F4 20B6DC0 20B72C4 20B8AC4 20B6D1C 20BA6DC 20BA454 20B9908 20B85A8 20B84A4 20B80A4 20B7FAC 20BA8B0 20B76DC
20B70FC 20B9BE0 20B9AE8 20B79B4 20B78A8 20B91D8 20B90CC 20B7264 20B7AE0 20B9304 20BB6E8 20BB64C 20BCA50 20BC574 20BC568 20BC55C 20BCC40 20BD058
20BCF40 20BB468 20BC314 20BDFF8 20BDE14 20BE598 20BE5AC 20BE5D8 20BD7A4 20BD8B0 20BE3C8 20BDA4C 20BDA78 20BE498 20BE484 20BE42C 20BE300 20BE264
20BE250 20BE158 20C0C44 20C0BB0 20BEAE8 20BEAA4 20C0B80 20C0AC4 20C0954 20C0694 20C076C 20BEEB8 20BF138 20BEFF8 20BF984 20C0038 20BFFB4 20BFF4C
20BFF34 20BFDEC 20BFD00 20BFCE8 20BF694 20BF5EC 20BF56C 20BF4E8 20BE770 20BE758 20BECDC 20BECB0 20BEC98 20B6C40 20B6F78 20BB474 20BB860 20C0C94
20B74EC 20B73B0 20B8ED4 20BA7B8 20BBE50 20BBF20 20BEB3C 20BFD68'''
CARRIERS = {int(tag, 16) for tag in '20B85A8 20B84A4 20B80A4 20B7FAC 20BA8B0 20B9BE0 20B9AE8 20B79B4 20B78A8 20B91D8 20B90CC 20BA7B8'.split()}


def compare_species_updates(rom, native, runs=250, seed=0x020B6C40):
    rng, screen, events, numbers, launched = Random(seed), Screen(rom, 4), [], [0] * 4, [0]
    tags = [int(tag, 16) for tag in UPDATES.split()]
    assert len(set(tags)) == 98
    screen.stubs.clear()
    drawn = [0]

    def draw():
        drawn[0] += 1
        return numbers[drawn[0] - 1]

    def launch(host, definition, unit, facing):
        angles, distance, argument = (screen.stack(i) for i in range(3))
        assert (host, unit, argument) == (CTX + 0x800, UNITS + UNIT * index, 0)
        events.extend((definition, *unpack('<3i', screen.read(angles, 12)), distance << 12, facing))
        launched[0] += 1
        return EFFECTS + EFFECT * (launched[0] - 1)

    screen.install({0x0209E678: draw, 0x0209F8B0: launch})
    atan, sine = screen.read(0x02075D80, 512), screen.read(0x02075F84, 4096)
    screen.write(0x02089AF4, pack('<I', SAVE))
    screen.write(CTX, pack('<IIII', 1, UNITS, 0, SCENE)), screen.write(CTX + 0x20, pack('<III', ARENA, 0, CTX + 0x800))
    for side in range(2):
        screen.write(SAVE + 2448 + side * 888 + 0x334, pack('<I', UNITS + side * 3 * UNIT))
    out, requests, actions = (c.c_int * 64)(), {}, set()
    word, small = lambda n: rng.randint(-n, n), lambda n: pack('<H', rng.randrange(n))

    def spot():
        return pack('<ii', 291 * 4096 + word(400000), 286 * 4096 + word(400000))

    for tag in tags:
        for run in range(runs):
            index = rng.randrange(6)
            side = index // 3
            if tag in (0x20BB64C, 0x20BB474, 0x20BB860, 0x20B6C40):
                index = side * 3 + rng.choice((1, 2))
            units, effects = bytearray(rng.randbytes(6 * UNIT)), bytearray(rng.randbytes(4 * EFFECT))
            for i in range(6):
                b = memoryview(units)[i * UNIT:(i + 1) * UNIT]
                most = rng.choice((20, 100, 1000))
                b[8:12], b[0x5E:0x60], b[0x67], b[0x68:0x6A] = pack('<I', rng.random() < .9 and 0x20C0000), pack('<H', most), i % 3, pack('<H', i // 3)
                b[0x64:0x66] = pack('<H', rng.choice((0, 1, most // 3, most // 2, most // 2 + 1, most)))
                b[0x70:0x72], b[0x76:0x78], b[0x78:0x7A] = pack('<H', rng.choice((1, 1, 2, 10, 15, 22, 23, 90))), rng.choice((b'\0\0', b'\x08\x01', b'\x02\x0F')), small(20)
                b[0x54:0x56] = small(9)
                for at in (0x24, 0x3C):
                    target = rng.randrange(-1, 6)
                    b[at:at + 24] = pack('<Iii', UNITS + target * UNIT if target >= 0 else 0, rng.choice((rng.randrange(0x90000), 0x30000, 0x50000, 0x60000)), rng.randrange(1 << 28)) + spot() + pack('<i', word(9000))
                b[0x84:0xA0] = pack('<7i', rng.randrange(1 << 28), *(word(20000) for _ in range(6)))
                b[0xC4:0xE8] = pack('<3i', *(word(30000) for _ in range(3))) + spot() + pack('<i', word(30000)) + spot() + pack('<i', 0)
                b[0xE8:0x118] = pack('<12i', *(word(0x4000000) for _ in range(12)))
                b[0x118:0x124] = pack('<3i', *(rng.randrange(1 << 28) for _ in range(3)))
                b[0x330:0x334] = pack('<I', EFFECTS + EFFECT * 3 if rng.random() < .6 or tag in CARRIERS else 0)
                b[0x33C:0x342] = pack('<3H', rng.randrange(300), rng.randrange(0x210, 0x218), rng.randrange(0x210, 0x218))
                b[0x454:0x45C] = spot()
                b[0x45C:0x45E] = pack('<H', rng.choice((rng.randrange(6), rng.randrange(16), rng.randrange(130), 8, 24, 45, 120)))
                b[0x45E:0x460] = pack('<H', rng.choice((rng.randrange(1 << 16), rng.randrange(16))))
                b[0x460:0x462], b[0x462:0x464], b[0x464] = small(3), pack('<H', rng.choice((1, 1, 2, 60))), rng.randrange(6)
                b[0x468:0x46C] = bytes((rng.randrange(2), rng.randrange(256), rng.choice((0, 1, 255)), rng.randrange(256)))
            own = memoryview(units)[index * UNIT:(index + 1) * UNIT]
            if tag == 0x20C0C94 and run % 2:
                own[0x45C:0x45E], own[0x464] = bytes(2), run // 2 % 5
            if run % 3 == 0:
                near = pack('<ii', *(v + word(9000) for v in unpack('<ii', own[0xD0:0xD8])))
                own[0x48:0x50], own[0xDC:0xE4], own[0x454:0x45C] = near, near, near
            for i in range(4):
                effects[i * EFFECT + 0x2E], effects[i * EFFECT + 0x48 + 3] = 0, 0
            numbers[:] = (rng.randrange(1 << 32) for _ in range(4))
            launched[0] = drawn[0] = 0
            fights, clock, flags = rng.random() < .85, rng.randrange(1 << 32), rng.randrange(4)
            size, turn = (rng.randrange(50, 300), rng.randrange(50, 300)), (index % 3 if rng.random() < .8 else rng.randrange(3), int(rng.random() < .8), rng.randrange(300))
            screen.write(UNITS, bytes(units)), screen.write(EFFECTS, bytes(effects)), screen.write(CLOCK, pack('<I', clock))
            screen.write(SCENE + 0x11C8C, pack('<I', rng.randrange(0, 256, 2) + fights)), screen.write(ARENA + 0x20, pack('<ii', *size))
            for which in range(2):
                record = SAVE + 2448 + which * 888
                screen.write(record + 0x312, pack('<H', flags if which != side else rng.randrange(1 << 16)))
                if which == side:
                    screen.write(record + 0x348, pack('<3H', *turn))
            ours, theirs = (c.c_uint8 * len(units)).from_buffer_copy(units), (c.c_uint8 * len(effects)).from_buffer_copy(effects)
            p = (c.c_int * 8)(fights, c.c_int(clock).value, flags, *size, *turn)
            count = native.speciesUpdate(c.c_uint32(tag), index, ours, theirs, c.c_uint32(UNITS), c.c_uint32(EFFECTS), p, (c.c_uint32 * 4)(*numbers), atan, sine, out)
            assert count >= 0, hex(tag)
            events.clear()
            screen.call(tag, CTX, UNITS + index * UNIT)
            for name, size_, mine, base in (('unit', UNIT, bytes(ours), UNITS), ('effect', EFFECT, bytes(theirs), EFFECTS)):
                other = screen.read(base, len(mine))
                assert mine == other, (hex(tag), run, index, name, [(i // size_, hex(i // 4 * 4 % size_), unpack('<i', mine[i // 4 * 4:][:4]), unpack('<i', other[i // 4 * 4:][:4]))
                                                                    for i in range(len(mine)) if mine[i] != other[i]][:6])
            assert out[:count] == [c.c_int(v).value for v in events], (hex(tag), out[:count], events)
            assert tuple(p[5:8]) == unpack('<3H', screen.read(SAVE + 2448 + side * 888 + 0x348, 6)), (hex(tag), p[5:8])
            pending = unpack('<H', bytes(ours)[index * UNIT + 0x76:][:2])[0]
            if pending != unpack('<H', own[0x76:0x78])[0]:
                requests.setdefault(tag, set()).add(pending)
    assert len(requests) == 17, len(requests)
    assert {0x210, 0x211, 0x212, 0x213, 0x214} <= requests[0x20BDA4C] and len(requests[0x20C0C94]) == 7, {hex(k): v for k, v in requests.items()}
    print(f'Matched {runs * len(tags):,} updates of fighters in {len(tags)} functions of single species')
