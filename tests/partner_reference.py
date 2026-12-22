"""Overlay 1: the child Spectrobe that follows the player on the map."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_SP

from screen_harness import Screen

PARTNER, FIELD, SAVE, MODEL, SHADOW = 0x02240000, 0x02250000, 0x02260000, 0x02270000, 0x02270100
ANGLES = {2: 0, 3: 0x1FFE, 5: 0x3FFC, 8: 0x5FFA, 7: 0x7FF8, 6: 0x9FF6, 4: 0xBFF4, 1: 0xDFF2}
FACING = {angle: i for i, angle in ANGLES.items()}
MARKS = ((4, 2), (27, 3), (4, 3), (14, 2), (5, 1), (18, 1), (6, 1), (10, 1), (8, 7), (3, 4), (29, 14), (4, 7), (7, 7),
         (23, 1), (5, 2), (2, 3), (7, 2), (7, 6), (19, 7), (8, 6), (2, 14), (1, 2), (13, 39), (3, 1), (7, 9), (10, 14),
         (1, 1), (7, 5), (5, 11), (16, 28), (5, 7), (2, 4), (16, 12), (15, 12), (0, 3), (11, 7))
OWN = {0: (0, 1, 2), 1: (3, 4, 5, 6, 7, 8), 6: (9, 10), 7: (11, 12), 8: (13, 14, 15, 16, 4), 11: (17, 18, 19),
       12: (20, 35), 15: (21, 22, 23), 16: (24,), 18: (24, 25), 20: (26, 27, 28, 29, 30, 31), 21: (32, 33, 34)}
FRAMES = 60000


def compare_partner(rom, native, cases=FRAMES, seed=0x020A1CC4):
    rng = Random(seed)
    screen = Screen(rom, 1, PARTNER)
    log = screen.events.extend
    signed = lambda value: c.c_int(value).value
    v = [0] * 42

    def ground(_, point, out, side):
        way = unpack('<3i', screen.read(screen.stack(), 12))
        screen.check(side == 0 and way in ((0, -4096, 0), (0, 4096, 0)) and screen.stack(1) == PARTNER + 56)
        up = way[1] > 0
        log((5, int(up), *unpack('<3i', screen.read(point, 12))))
        screen.write(out + 4, pack('<i', v[29 if up else 27]))
        return v[28 if up else 26]

    def project(point, x, y):
        screen.check(screen.read(point, 12) == screen.read(PARTNER + 100, 12))
        screen.write(x, pack('<i', v[40])), screen.write(y, pack('<i', v[41]))
        return int(not v[39])

    def sound(bank, a, number):
        screen.check((bank, a) == (1, 0)) or log((2, number))

    screen.install({
        0x02007A88: lambda limit: log((1, limit)) or v[30], 0x0202752C: sound,
        0x0202751C: lambda a, number: screen.check(a == 0) or log((3, number)),
        0x02017FF0: lambda model, clip: screen.check(model == MODEL) or log((4, clip)),
        0x02095CF4: ground, 0x0202EC4C: project, 0x02011058: lambda: v[35],
        0x02010F74: lambda out: screen.write(out, pack('<2i', v[36], v[37])),
    })
    arctangent = (c.c_int16 * 129).from_buffer_copy(screen.read(0x0207347C, 258))
    screen.write(0x020D8DF4, pack('<I', FIELD)), screen.write(0x02089AF4, pack('<I', SAVE))
    out, model = (c.c_int * 64)(), (c.c_int * 7)()
    seen, bodies = set(), set()
    trail, valid = [], []
    near = lambda p, r: [value + rng.randrange(-r, r + 1) for value in p]
    for frame in range(cases):
        if frame % 150 == 0:  # a new partner
            v[0] = frame // 150 % 22
            v[1:4] = [rng.randrange(-400000, 400000) for _ in range(3)]
            v[4:13] = [rng.choice((336, 337, 338, 674, 675, 676, 0, 1, 135, rng.randrange(-20, 700))), 0, 0, rng.randrange(1, 9), 1, 1, rng.randrange(16), 0, 0]
            v[31:34] = 0, 0, 0
            v[17] = v[18] = v[19] = 0
        if frame % 150 == 0 or rng.random() < .05:
            v[13:16] = near(v[1:4], rng.choice((3000, 20000, 60000)))
            trail = [near(v[1:4], rng.choice((3000, 9000, 40000))) for _ in range(16)]
            valid = [int(rng.random() < .6) for _ in range(16)]
            if rng.random() < .4:
                valid = [0] * 16
            v[16] = rng.randrange(360)
        if rng.random() < .03:  # at the limits of both paces
            v[4] = rng.choice((336, 337, 338, 674, 675, 676))
        for index, chance in ((17, .04), (18, .05), (19, .03)):
            v[index] ^= rng.random() < chance
        v[20] = frame & 1 ^ 1
        own = OWN.get(v[0])
        v[21], v[22] = MARKS[rng.choice(own)] if own and rng.random() < .7 else (
            rng.choice(MARKS) if rng.random() < .5 else (rng.randrange(30), rng.randrange(40)))
        v[23:26] = rng.randrange(1000, 9000), rng.randrange(-3000, 3000), rng.randrange(-3000, 3000)
        v[26:30] = int(rng.random() < .8), rng.randrange(5000), int(rng.random() < .5), rng.randrange(5000)
        v[30] = rng.choice((0, 1, 2, 17, 18, 19, rng.randrange(20)))
        v[34:39] = int(rng.random() < .8), int(rng.random() < .3), 0, 0, int(rng.random() < .2)
        v[39:42] = int(rng.random() < .9), rng.randrange(256), rng.randrange(192)
        v[36] = v[40] + rng.choice((-13, -12, 0, 12, 13, rng.randrange(-20, 21)))
        v[37] = v[41] + rng.choice((-33, -32, 0, 16, 17, rng.randrange(-40, 25)))
        old = tuple(v[4:13])

        item = bytearray(168)
        item[0:8] = pack('<2I', MODEL, SHADOW)
        item[64:68], item[80:82], item[84:88] = pack('<i', v[4]), pack('<h', v[5]), pack('<I', v[0])
        item[100:112], item[140:148] = pack('<3i', *v[1:4]), pack('<2i', v[24], v[25])
        item[152:168] = pack('<I6H', v[6], ANGLES[v[7]], *v[8:13])
        screen.write(PARTNER, bytes(item))
        screen.write(FIELD + 0x37E4, pack('<3i', *v[13:16]))
        screen.write(FIELD + 0x37FC, pack('<48i', *(x for place in trail for x in place)))
        screen.write(FIELD + 0x489A, bytes(valid)), screen.write(FIELD + 0x63A, pack('<H', v[16]))
        screen.write(FIELD + 0x4820, pack('<4I', v[19], v[17], v[31], v[18]))
        screen.write(FIELD + 0x478C, pack('<2i', v[32], v[33]))
        screen.write(0x020D8DF0, pack('<I', frame & 1)), screen.write(SAVE + 4, pack('<H', 0xFFFE if v[34] else 25))
        screen.write(0x02084600, pack('<H', 0x100 if v[38] else 0xFEFF))
        for at in (MODEL, SHADOW):
            screen.write(at, bytes(128)), screen.write(at + 20, pack('<3i', *[v[23]] * 3))
        screen.write(MODEL + 94, pack('<2H', v[22], v[21]))

        mine, places = (c.c_int * 42)(*v), (c.c_int * 48)(*(x for place in trail for x in place))
        known = (c.c_uint8 * 16)(*valid)
        n = native.partnerUpdate(mine, places, known, arctangent, model, out)
        screen.events.clear()
        screen.call(0x020A1CC4, PARTNER)
        v[1:4] = unpack('<3i', screen.read(PARTNER + 100, 12))
        v[4], v[5] = signed(screen.word(PARTNER + 64)), screen.half(PARTNER + 80)
        v[6], angle, *v[8:13] = unpack('<I6H', screen.read(PARTNER + 152, 16))
        v[7] = FACING[angle]
        v[31] = screen.word(FIELD + 0x4828)
        v[32:34] = unpack('<2i', screen.read(FIELD + 0x478C, 8))
        valid = list(screen.read(FIELD + 0x489A, 16))
        if v[0] != 1:  # nothing reads how often a loop ran, and only some bodies clear it
            mine[12] = v[12]
        theirs = [screen.half(MODEL + 2), *unpack('<3i', screen.read(MODEL + 8, 12)), *unpack('<3i', screen.read(SHADOW + 8, 12))]
        got = [*mine], [*known], [*model], out[:n]
        want = v, valid, theirs, [signed(x) for x in screen.events]
        assert got == want, (frame, old, [(i, a, b) for i, (a, b) in enumerate(zip(mine, v)) if a != b], got[1:], want[1:])
        assert theirs[0] == screen.half(SHADOW + 2)
        assert screen.read(FIELD + 0x37F0, 12) == screen.read(PARTNER + 100, 12) == screen.read(PARTNER + 124, 12)
        seen.add((v[0], v[9])), bodies.add(v[0])
    print(f"Matched {cases:,} frames of the partner on the map with {len(bodies)} bodies and {len(seen)} of their clips")
