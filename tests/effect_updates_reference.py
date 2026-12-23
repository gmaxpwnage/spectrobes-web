"""The updates of single effects in a battle, overlay 4: each of the 151 functions over random effects, owners and targets."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from screen_harness import Screen

CTX, ACTOR, OWNER, TARGET, CAMERA, DEFINITION, PARENT = (0x02210000 + 0x1000 * i for i in range(7))
SIZE = 0x314
WORDS = 0x48, 0x54, 0x58, 0x70, 0x78, 0x7C, 0x80, 0x84, 0x88, 0x8C, 0xA4, 0xCC, 0xD0, 0xD4, 0xDC, 0xE0, 0xE4, 0xF4, 0x2FC
UPDATES = '''
20AC288 20AD1B8 20AF544 20B202C 20AF694 20B04C8 20AB930 20ABB3C 20ABBCC 20ABC4C 20ABCC4 20AC8F0 20AC9D4 20AD8FC 20AD9BC 20B1298 20B20E0
20B3274 20B3340 20B33F0 20B34A0 20B3A80 20B3CA8 20B3F54 20B4044 20B0898 20B0D28 20AE4DC 20AF248 20AF8CC 20B0E38 20B1B64 20B26B4 20B2B8C
20ABA28 20ADCB4 20AC72C 20B07A4 20B5548 20AC8B4 20ADC04 20B25C4 20B2990 20B2FD0 20B39D4 20B413C 20B19D8 20B1A04 20AF7C4 20B0698 20B28A0
20AD6D4 20AEDD8 20ABA94 20ABCF8 20AD5D0 20AD68C 20AECC0 20AED7C 20ADA34 20ADA74 20B2154 20AF974 20B07C8 20B149C 20B4298 20B433C 20B5A04
20AD354 20AD3AC 20B2DFC 20ADB3C 20ADB94 20AE674 20AE6CC 20AF404 20B1A88 20AC5E0 20AD0D8 20AD148 20AE354 20AE4FC 20AE7CC 20AE8DC 20B29C4
20AEE80 20AEEF8 20B2194 20B5C00 20B5D44 20B5DB0 20B5E1C 20AC768 20AF640 20B0474 20B0BA0 20B230C 20B2A48 20AF12C 20B3DB4 20B3E4C 20AB78C
20B3150 20B37FC 20B356C 20B3718 20ACB80 20ACC94 20ADFE4 20B2738 20B5F54 20B6020 20B60EC 20B61B8 20B6284 20B6350 20B641C 20B64E8 20B65B4
20B6680 20B2D50 20AE09C 20AE158 20B1158 20A8320 20B5A6C 20B5B40 20B23AC 20B1898 20AFD04 20AFDEC 20B0010 20B17AC 20ABD88 20AFECC 20AE3C4
20B220C 20B5C6C 20B5CD8 20AB94C 20AC080 20B1C20 20ADED0 20ACA94 20ADDC4 20AF2C0 20AC1EC 20ABD40 20AE604 20AE5E4 20B1E04'''


def compare_effect_updates(rom, native, runs=200, seed=0x020A8320):
    rng, screen, log = Random(seed), Screen(rom, 4), [0, 0, 0]
    tags = [int(tag, 16) for tag in UPDATES.split()]
    assert len(set(tags)) == 151
    screen.stubs.clear()

    def sound(bank, zero, number):
        assert zero == 0
        log[:2] = bank, number

    def burst(ctx, side, facing, x):
        y, altitude, owner, zero, definition = (screen.stack(i) for i in range(5))
        assert (ctx, side, facing, owner, zero) == (CTX, 1, screen.word(ACTOR + 0xCC), OWNER, 0)
        for value, at in ((x, 0x84), (y, 0x88), (altitude, 0x8C)):
            assert value << 12 & 0xFFFFFFFF == screen.word(ACTOR + at) & 0xFFFFF000
        log[2] = definition

    screen.install({0x0202752C: sound, 0x020A0558: burst})
    atan, sine = screen.read(0x02075D80, 512), screen.read(0x02075F84, 4096)
    screen.write(CTX + 0x10, pack('<I', CAMERA))
    screen.write(DEFINITION, pack('<I', DEFINITION))
    values, events, seen = (c.c_int * 23)(), (c.c_int * 3)(), set()

    def place(center=291 * 4096):
        return center + rng.randint(-300000, 300000)

    for tag in tags:
        for run in range(runs):
            around = [rng.randint(-20000, 20000) for _ in range(3)] + [place(), place(), rng.randint(0, 90000)]
            turns = [rng.randrange(-1 << 27, 1 << 28) for _ in range(3)]
            action, first, second = rng.choice((0, 3, 4, 15, 16, 17, 19)), rng.randrange(2), rng.randrange(2)
            present, alive, parent, target = (rng.random() < .8 for _ in range(4))
            goal, target_hp = (place(), place()), rng.choice((0, 50, 100))
            pitch, yaw, radius = rng.randrange(-32768, 32768), rng.randrange(-32768, 32768), rng.randint(0, 100000)
            count = rng.choice((rng.randrange(24), rng.randrange(24), 255, rng.randrange(1 << 16)))
            size = [rng.choice((0, 0x400, rng.randrange(0x6000)))] * 3 if run % 2 else [rng.randrange(0x6000) for _ in range(3)]
            fields = [rng.randrange(1 << 28), 1, 2, rng.randint(-2000, 2000), 3, 4, 5, place(), place(), rng.randint(-9000, 90000), 6,
                      *(rng.randrange(1 << 28) for _ in range(3)), *size, rng.randint(0, 200000), count]
            halves = rng.randrange(16), rng.randrange(8), rng.choice((0, 0x101, 0x102, 0x301))
            actor, owner = bytearray(SIZE), bytearray(0x46C)
            actor[:4] = pack('<I', DEFINITION)
            actor[0x14:0x18], actor[0x30:0x32] = pack('<I', TARGET if target else 0), pack('<H', 1)
            for at, value in zip(WORDS, fields):
                actor[at:at + 4] = pack('<i', value)
            actor[0x34:0x36], actor[0x32:0x34], actor[0x42:0x44] = (pack('<H', v) for v in halves)
            actor[0x2E8:0x2F0] = pack('<II', PARENT, OWNER)
            owner[8:12], owner[0x64:0x66], owner[0x78:0x7A] = pack('<I', present), pack('<H', 100 * alive), pack('<H', action)
            owner[0x80:0x84], owner[0xC4:0xDC], owner[0x118:0x124] = pack('<HH', first, second), pack('<6i', *around), pack('<3i', *turns)
            screen.write(ACTOR, bytes(actor)), screen.write(OWNER, bytes(owner)), screen.write(PARENT, pack('<I', parent))
            screen.write(TARGET + 0x64, pack('<H', target_hp)), screen.write(TARGET + 0xD0, pack('<ii', *goal))
            screen.write(CAMERA + 54, pack('<hh', pitch, yaw)), screen.write(DEFINITION + 0x70, pack('<i', radius))
            values[:] = *fields, *halves, 0
            q = (c.c_int * 22)(*around, *turns, action, first, second, present, alive, parent, *goal, target_hp, pitch, yaw, target, radius)
            assert native.effectUpdate(c.c_uint32(tag), values, q, atan, sine, events) == 23, hex(tag)
            log[:] = 0, 0, 0
            screen.call(tag, CTX, ACTOR)
            after = screen.read(ACTOR, SIZE)
            expected = [unpack_from('<i', after, at)[0] for at in WORDS] + [unpack_from('<H', after, at)[0] for at in (0x34, 0x32, 0x42)]
            expected.append(after[0x2E] >> 1)
            wrong = [(hex((*WORDS, 0x34, 0x32, 0x42, 0x2E)[i]), a, b) for i, (a, b) in enumerate(zip(values, expected)) if a != b]
            assert not wrong and events[:] == log, (hex(tag), run, wrong, events[:], log)
            known = {at + i for at in WORDS for i in range(4)} | {0x2E, 0x32, 0x33, 0x34, 0x35, 0x42, 0x43}
            assert all(a == b for i, (a, b) in enumerate(zip(actor, after)) if i not in known), hex(tag)
            if values[22]:
                seen.add(tag)
    assert len(seen) >= 18, len(seen)
    print(f'Matched {runs * len(tags):,} updates of effects in {len(tags)} functions')
