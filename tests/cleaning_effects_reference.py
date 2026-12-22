"""Overlay 5: what the cleaning screen draws in space, read from the writes to the geometry engine."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_MEM_WRITE

from screen_harness import Screen

OBJECT, FIELD = 0x02240000, 0x02256000
CASES = 200


class Engine:
    """The shapes of a stream of commands: every start of polygons takes the place, size and turn set before it."""

    def __init__(self, screen):
        self.shapes, self.values, self.turn, self.corners, self.half = [], {}, {}, None, []
        screen.arm.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=0x04000400, end=0x040005FF)
        turn = lambda axis: lambda sine, cosine: self.turn.__setitem__(axis, (c.c_int32(sine).value, c.c_int32(cosine).value))
        screen.install({0x0203C244: turn(2), 0x0203C280: turn(1), 0x0203C2BC: turn(0), 0x0202E748: lambda: 0})

    def write(self, uc, kind, address, size, value, user):
        value &= 0xFFFFFFFF
        register = address & 0xFFF
        if register == 0x500:
            assert value in (0, 1)
            self.corners, self.half = [], []
        elif register == 0x488:
            self.values[register] = unpack('<2h', pack('<I', value))
        elif register == 0x48C:
            self.half.append(value)
            if len(self.half) == 2:
                x, y, z = unpack('<3h2x', pack('<2I', *self.half))
                self.corners.append((*self.values[0x488], x, y, z))
                self.half = []
        elif register == 0x504:
            at, size = (tuple(c.c_int32(v).value for v in self.values[r][-3:]) for r in (0x470, 0x46C))
            self.shapes.append((self.values[0x4A8], self.values[0x4AC], self.values[0x4A4], at, size, tuple(self.turn[i] for i in range(3)), tuple(self.corners)))
        elif register in (0x470, 0x46C):
            self.values.setdefault(register, []).append(value)
        else:
            self.values[register] = value


def compare_cleaning_effects(rom, native, cases=CASES, seed=0x0209C048):
    rng = Random(seed)
    screen = Screen(rom, 5, OBJECT)
    engine = Engine(screen)
    table = lambda index: unpack('<2h', screen.read(0x0206F47C + 4 * index, 4))
    out = (c.c_int * 60000)()
    wide = lambda: rng.randrange(-60000, 60000)
    put = lambda at, how, *v: screen.write(OBJECT + at, pack('<' + how, *v))
    int32 = lambda v: c.c_int32(v).value

    def same(kind, entry, *values, state=None, extra=()):
        engine.shapes.clear()
        screen.call(entry, OBJECT, *extra)
        buffer = (c.c_int * len(state))(*state) if isinstance(state, list) else state
        # A texture with 4 colors, as the haze has, counts its palette in 8 bytes, the others in 16.
        count, at, mine = native.cleaningShapes(kind, buffer, *[int32(v) for v in (*values, 0, 0, 0, 0)[:4]], out), 0, []
        for _ in range(count):
            texture, attributes, *rest = out[at:at + 12]
            corners = rest[9]
            offset = 10064 + 16 * texture
            image, palette = screen.word(OBJECT + offset) & 0xFFFF, screen.word(OBJECT + offset + 8) & 0xFFFF
            mine.append((image, palette >> (texture != 10), attributes & 0xFFFFFFFF, tuple(rest[:3]), tuple(rest[3:6]), tuple(table(i) for i in rest[6:9]),
                         tuple(tuple(out[at + 12 + 5 * i:at + 17 + 5 * i]) for i in range(corners))))
            at += 12 + 5 * corners
        theirs = [(shape[0] & 0xFFFF, *shape[1:]) for shape in engine.shapes]
        assert len(mine) == len(theirs), (hex(entry), values, len(mine), len(theirs))
        for a, b in zip(mine, theirs):
            assert a == b, (hex(entry), values, a, b)
        kinds.setdefault(kind, set()).update(shape[0] >> 16 for shape in engine.shapes)
        return buffer

    kinds = {}
    for case in range(cases):
        screen.write(OBJECT, rng.randbytes(0x17000))
        for i in range(16):
            put(10064 + 16 * i, 'I', rng.randrange(0x2000) * 8)
        # The soil, the haze and the breath
        depth, opacity = rng.randrange(65536), rng.choice((24, 31, rng.randrange(32)))
        put(10696, 'H', 1), put(0x16C28, 'I', depth)
        same(0, 0x0209BC3C, depth, opacity, extra=(opacity,))
        same(1, 0x0209ABDC)
        size, frame = rng.randrange(17), rng.randrange(1 << rng.randrange(1, 32))
        put(0x16918, 'H', size), put(0x1691C, 'I', frame)
        same(2, 0x0209BA30, size, frame)
        # The tools
        state = []
        for i in range(20):
            state += [rng.randrange(21), wide(), wide()]
            put(0x16B3C + 2 * i, 'H', state[-3]), put(0x16B68 + 8 * i, 'ii', *state[-2:])
        after = same(3, 0x0209AD7C, state=state)
        assert list(unpack('<20H', screen.read(OBJECT + 0x16B3C, 40))) == after[::3]
        sizes = [rng.choice((0, rng.randrange(192))) for _ in range(4)]
        put(0x16A8C, '4I', *sizes), put(0x16A80, 'H', 7)
        same(4, 0x0209B0F8, *sizes)
        age = rng.randrange(1, 256)
        put(0x16A8A, 'H', age), put(0x16A80, 'H', 8)
        assert same(5, 0x0209B434, age, state=[0])[0] == screen.half(OBJECT + 0x16A8A)
        age, turn, x, y = rng.randrange(1, 65536 if case % 4 == 0 else 40), rng.randrange(65536), wide(), wide()
        put(0x16C08, 'HH', age, turn), put(0x16C0C, 'ii', x, y), put(0x16A80, 'H', 6)
        same(6, 0x0209B720, age, x, y, turn)
        # The crumbs
        if case % 10 == 0:
            pool = b''.join(pack('<6i6HI', *(wide() for _ in range(6)), *(rng.randrange(65536) for _ in range(6)), rng.randrange(3)) for _ in range(256))
            screen.write(OBJECT + 0x983C, pool)
            same(7, 0x0209BE00, state=c.create_string_buffer(pool, len(pool)))
        # The layers of rock
        if case % 20 == 0:
            state = []
            for layer in range(8):
                remaining, depth = rng.choice((0, rng.randrange(1, 41))), wide()
                put(10700 + 2 * layer, 'H', remaining), put(26076 + 12 * layer, '3i', 0, 0, depth)
                state += [remaining, depth]
                for i in range(40):
                    small = lambda n: [rng.randrange(-3300, 2500) for _ in range(n)]
                    corners, middle, places = small(9), small(3), [rng.randrange(1 << 20) for _ in range(6)]
                    position, turn, how = [wide() for _ in range(3)], [rng.randrange(65536) for _ in range(3)], rng.randrange(3)
                    put(10716 + 720 * layer + 18 * i, '9h', *corners), put(16476 + 240 * layer + 6 * i, '3h', *middle)
                    put(18396 + 960 * layer + 24 * i, '6i', *places)
                    put(26172 + 1600 * layer + 40 * i, '3i', *position), put(26202 + 1600 * layer + 40 * i, '3H', *turn), put(26208 + 1600 * layer + 40 * i, 'I', how)
                    state += corners + middle + places + position + turn + [how]
            same(8, 0x0209C048, state=state)
    print(f'Matched {cases:,} frames of the effects of the cleaning screen')
    return kinds
