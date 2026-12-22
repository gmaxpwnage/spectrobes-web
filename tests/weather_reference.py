"""Overlay 1: the weather on the map, and how its actors fade, stand on the rolling floor and turn."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

FIELD, EFFECT, MODELS, ACTOR = 0x02250000, 0x02240000, 0x02260000, 0x02270000
MATRIX = 0x02268000
START = 0x020ABA74, 0x020ABF4C, 0x020AC440, 0x020AC8C0
UPDATE = 0x020AB96C, 0x020ABD3C, 0x020AC208, 0x020AC714
FILES = 0x020C8D7C, 0x020C8DAC, 0x020C8DDC, 0x020C8E0C
CASES = 400


def compare_weather(rom, native, cases=CASES, seed=0x020AB96C):
    rng = Random(seed)
    screen = Screen(rom, 1, EFFECT)
    signed = lambda value: c.c_int(value).value
    randoms, limits, sounds, clips = (c.c_uint * 2000)(), [], [], []
    offset, many, made = [0, 0], [0], [0]

    def random(limit):
        limits.append(limit)
        return randoms[len(limits) - 1] % limit if limit else 0

    def create(a, b, data, layer):
        screen.check((a, b, data, layer) == (FIELD + 88, FIELD + 404, EFFECT + 604, 0))
        made[0] += 1
        return MODELS + 128 * (made[0] - 1)

    def floor(place, y, z):
        screen.check(place == ACTOR + 20)
        screen.write(y, pack('<i', offset[0])), screen.write(z, pack('<i', offset[1]))

    alphas = []
    screen.install({
        0x02007A88: random, 0x0201890C: create, 0x02017344: lambda event: screen.check(event == 0x261) or many[0],
        0x0202752C: lambda bank, a, number: sounds.append((bank, a, number)), 0x02027584: lambda a: sounds.append(a),
        0x02017FF0: lambda model, clip: clips.append((model, clip)), 0x020AB770: floor,
        0x0202EF04: lambda materials, alpha: alphas.append((materials, alpha)),
        **{a: lambda: 0 for a in (0x02010424, 0x02017F9C, 0x02017F70, 0x02017F58, 0x02017F40)},
        0x0200F790: lambda heap, a, b, file: files.append(file) or MATRIX,
        0x0200F354: lambda heap, file: files.append(file) or MATRIX,
    })
    files = []
    screen.write(0x020D8DF4, pack('<I', FIELD))
    screen.write(MATRIX + 8, pack('<I', MATRIX + 64))
    asked, flakes, count = (c.c_int * 2000)(), (c.c_int * 900)(), c.c_int()
    updates = restarts = 0
    for case in range(cases):
        kind = case % 4
        view = [rng.randrange(-400000, 400000) for _ in range(9)]
        view[1], view[7] = rng.randrange(0, 300000), rng.randrange(0, 60000)
        view[3:6] = [a + rng.randrange(-20000, 20000) for a in view[6:9]]
        if case % 5:
            view[0], view[2] = view[6] + rng.randrange(-9000, 9000), view[8] + rng.randrange(20000, 90000)
        screen.write(EFFECT, bytes(0x98C)), screen.write(MODELS, bytes(128 * 150))
        many[0], made[0] = rng.randrange(2), 0
        files.clear(), sounds.clear()
        for step in range(rng.randrange(2, 12)):
            screen.write(FIELD + 204, pack('<6i', *view[:6])), screen.write(FIELD + 0x37E4, pack('<3i', *view[6:]))
            for i in range(len(randoms)):
                randoms[i] = rng.getrandbits(16)
            limits.clear()
            if step and case % 3 == 0:  # put some at the borders
                for i in range(0, count.value, 7):
                    center = view[3:6] if kind == 2 else view[6:9]
                    place = [center[0] + rng.choice((-40960, 40960, 0)) + rng.randrange(-2, 3),
                             rng.choice((view[7], view[7] + 8192, 4096)) + rng.randrange(-2, 300),
                             center[2] + rng.choice((-49152, 32768, 73728, 98304, 0)) + rng.randrange(-2, 3)]
                    flakes[6 * i:6 * i + 3] = place
                    screen.write(EFFECT + 644 + 12 * i, pack('<3i', *place))
            used = native.weatherRun(kind, step, (c.c_int * 9)(*view), many[0], randoms, asked, flakes, c.byref(count))
            screen.call((UPDATE if step else START)[kind], EFFECT, count=2000000)
            assert asked[:used] == limits, (kind, step)
            for i in range(count.value):
                place = screen.read(EFFECT + 644 + 12 * i, 12)
                model = MODELS + 128 * i
                if not step:  # the library makes models opaque
                    screen.write(model + 72, pack('<I', 31 << 8 | 0x80000000))
                word = screen.word(model + 72)
                assert word & ~0x1F00 == 0x80000000 and place == screen.read(model + 8, 12)
                row = [*unpack('<3i', place), screen.half(model + 6), screen.half(model + 92), word >> 8 & 31]
                assert flakes[6 * i:6 * i + 6] == row, (kind, step, i, flakes[6 * i:6 * i + 6], row)
                restarts += step and kind and screen.half(model + 92) and row[5] < 3
            if not step:
                assert made[0] == count.value and files == [FILES[kind]] and sounds == [[0, (1, 0, 52)], [], [], []][kind]
            updates += bool(step)
            view[0:9] = [a + rng.randrange(-900, 900) for a in view]

    arctangent = (c.c_int16 * 129).from_buffer_copy(screen.read(0x0207347C, 258))
    out, frames = (c.c_int * 8)(), 60 * cases
    v = [0] * 18
    for case in range(frames):
        special = case // 40 & 1
        if case % 40 == 0:
            v[:6] = rng.randrange(32), rng.randrange(2), rng.randrange(2), rng.randrange(2), rng.randrange(1, 17), rng.randrange(65536)
            v[9:12] = [rng.randrange(-500000, 500000) for _ in range(3)]
            v[12], gap = rng.randrange(2), rng.choice((0x19000, 57344, rng.randrange(0x30000)))
        v[6:9] = [a + rng.randrange(-90000, 90000) for a in v[9:12]]
        v[8] = v[11] + rng.choice((-1, 1, -1)) * (gap + rng.choice((-1, 0, 1)))
        v[13:16] = rng.randrange(-50000, 50000), rng.randrange(-50000, 50000), rng.randrange(20000)
        v[16], v[17] = rng.choice((v[4], rng.randrange(1, 17))), rng.randrange(2)
        turned, kind = rng.randrange(360), rng.choice((24, 5))
        offset[:] = v[13:15]
        model, shade, words = ACTOR + 0x400, ACTOR + 0x500, 0x80000000
        old = tuple(v[:6])
        screen.write(ACTOR, bytes(0x400)), screen.write(model, bytes(512))
        screen.write(FIELD + 0x37E4, pack('<3i', *v[9:12])), screen.write(FIELD + 0x63A, pack('<H', turned))
        screen.write(0x020D8DF0, pack('<I', 1 - v[17]))
        screen.write(ACTOR + 20, pack('<3i', *v[6:9]))
        clips.clear(), alphas.clear()
        if special:
            hidden = 0 if v[1] else 4
            screen.write(ACTOR + 132, pack('<I', hidden)), screen.write(ACTOR + 384, pack('<I', hidden))
            screen.write(ACTOR + 396, pack('<H', v[5])), screen.write(ACTOR + 748, pack('<h2xII', v[0], 0x1230, 0x4560))
            screen.write(ACTOR + 88, pack('<I', v[3]))
        else:
            screen.write(ACTOR + 84, pack('<2I', 0, v[3])), screen.write(ACTOR + 100, pack('<2I', 2, v[12]))
            screen.write(ACTOR + 120, pack('<2H', v[4], v[16])), screen.write(ACTOR + 132, pack('<2I', model, shade))
            screen.write(FIELD + 0x1058 + 2 * 96 + 20, pack('<I', 3)), screen.write(FIELD + 4104 + 12, pack('<I', kind))
            screen.write(model, pack('<H', v[1])), screen.write(shade, pack('<H', v[2]))
            screen.write(model + 24, pack('<i', v[15])), screen.write(model + 72, pack('<I', words | v[0] << 8))
        mine = (c.c_int * 18)(*v)
        native.actorView(special, mine, arctangent, out)
        for entry in (0x020AB264, 0x020AB17C) if special else (0x020AA210, 0x020AA128):
            screen.call(entry, ACTOR)
        if special:
            v[0], v[3], v[5] = c.c_int16(screen.half(ACTOR + 748)).value, screen.word(ACTOR + 88), screen.half(ACTOR + 396)
            assert screen.word(ACTOR + 132) == screen.word(ACTOR + 384) and alphas == [(0x1230, v[0]), (0x4560, v[0])]
            v[1] = int(not screen.word(ACTOR + 132))
            places = [*unpack('<3i', screen.read(ACTOR + 196, 12)), *unpack('<3i', screen.read(ACTOR + 448, 12)), 0]
        else:
            v[0], v[1], v[2] = screen.word(model + 72) >> 8 & 31, screen.half(model), screen.half(shade)
            v[3], v[4] = screen.word(ACTOR + 88), screen.half(ACTOR + 120)
            assert clips in ([], [(model, v[16])])
            heading = 0 if kind == 24 else 0xFFFF - turned * 182 & 0xFFFF
            assert screen.half(model + 2) == screen.half(shade + 2) == heading
            places = [*unpack('<3i', screen.read(model + 8, 12)), *unpack('<3i', screen.read(shade + 8, 12)), len(clips)]
        assert mine[:] == v and out[:7] == places, (special, old, mine[:], v, out[:7], places)
        screen.call(0x020AAB48, ACTOR)
        assert (screen.half(ACTOR + 124), screen.half(ACTOR + 122)) == (out[7], out[7] + 1)
    print(f'Matched {updates:,} updates of the four kinds of weather, {cases:,} starts and {frames:,} frames of actors')
