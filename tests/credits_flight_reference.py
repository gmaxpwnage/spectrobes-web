"""Overlay 6: the flights behind the names in the credits, as 020C1E78 runs them."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1

WORK = 0x02140000
VIEW = WORK + 0x1FAC
FRAME, LOAD, SIN_COS = 0x020C1E78, 0x020C253C, 0x0206F47C
TIMES = (1020000, 1300000, 1580000, 1860000, 2120000, 2420000, 99990000, 99990000)
# Each value's place in the work area and its size, in the probe's order.
LAYOUT = ((0x1812, 'B'), (0x1860, 'H'), (0x5E0, 'i'), (0x1B4, 'H'), (0x1B6, 'H'),
          (0x594, 'i'), (0x598, 'i'), (0x59C, 'i'), (0x78C, 'i'), (0x790, 'i'), (0x794, 'i'),
          (0x984, 'i'), (0x988, 'i'), (0x98C, 'i'))


def compare_credits_flight(arm, call, native):
    rng = Random(0x20C45C0)
    loads = []

    def load(uc, pc, size, user):
        assert uc.reg_read(UC_ARM_REG_R0) == WORK and uc.reg_read(UC_ARM_REG_R1) == WORK + 0x3F0
        loads.append(1)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, load, begin=LOAD, end=LOAD)
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    counts = Counter()
    for case in range(40000):
        state = rng.choice((0, 0, 1, 2, 2, 2, 3))
        index = rng.randrange(-1, 5) if state == 1 else rng.randrange(6)
        values = [state, rng.randrange(8), index, rng.choice((0, rng.randrange(1 << 16))),
                  rng.choice((0, 0x8000, rng.randrange(1 << 16)))]
        values += [rng.choice((rng.randrange(-80000, -70000), rng.randrange(-(1 << 22), 1 << 22),
                               rng.randrange(-(1 << 31), 1 << 31))) for _ in range(9)]
        values.append(rng.randrange(256))
        time = TIMES[values[1]]
        elapsed = rng.choice((time - 1, time, time + rng.randrange(1000), rng.randrange(-(1 << 40), 1 << 40)))
        for (offset, kind), value in zip(LAYOUT, values):
            arm.mem_write(WORK + offset, pack('<' + kind, value & {'B': 0xFF, 'H': 0xFFFF}.get(kind, 0xFFFFFFFF)
                                              if kind != 'i' else value))
        arm.mem_write(WORK + 0x1810, bytes([6]))  # a frame function that does nothing
        arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
        arm.mem_write(VIEW + 0x14C, pack('<I', rng.randrange(1 << 32) & ~4))  # no drawing
        arm.mem_write(VIEW + 0x150, bytes([values[14]]))
        arm.mem_write(VIEW + 0x158, pack('<q', elapsed))
        loads.clear()
        call(FRAME, WORK)
        expected = [unpack('<' + kind, arm.mem_read(WORK + offset, {'B': 1, 'H': 2, 'i': 4}[kind]))[0]
                    for offset, kind in LAYOUT] + [arm.mem_read(VIEW + 0x150, 1)[0]]
        mine = (c.c_int * 15)(*values)
        count = native.creditsFlightRun(mine, c.c_longlong(elapsed), sin_cos)
        if list(mine) != expected or count != len(loads):
            raise AssertionError((case, values, elapsed, list(mine), expected, count, len(loads)))
        counts[expected[0] if state == 0 else state] += 1
        counts['started'] += state == 0 and expected[0] == 1
        counts['ended'] += state == 2 and expected[0] == 0
        counts['copied'] += state == 2 and expected[8:11] != values[8:11]
    arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched {sum(counts[n] for n in range(4)):,} frames of the flights in the credits: "
          f"{counts['started']:,} times reached, {counts[1]:,} flights started, {counts[2]:,} frames of flying "
          f"({counts['copied']:,} carrying model 6's copies, {counts['ended']:,} ending)")


PARTICLES, MOVE, KEEP, INIT_TICK, TIMER = WORK + 0x9D8, 0x020C6428, 0x020C7EB0, 0x02041098, 0x02040F40
# Each particle value's place in its 52-byte record and its size, in the probe's order.
PARTICLE = ((0, 'i'), (4, 'i'), (8, 'i'), (12, 'i'), (16, 'i'), (20, 'i'), (24, 'h'), (26, 'h'), (28, 'h'),
            (0x20, 'i'), (0x24, 'i'), (40, 'H'), (42, 'H'), (44, 'H'), (46, 'H'), (0x30, 'i'))
SIZES = {'i': 4, 'I': 4, 'h': 2, 'H': 2, 'B': 1, 'b': 1}


def compare_credits_particles(arm, call, native):
    """020C6428 moves the credits' particles; 020C7EB0 sends one again once it has gone its range."""
    rng = Random(0x20C6428)
    timer = [0]

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, timer[0])
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER)]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    counts = Counter()

    def coordinate():
        return rng.choice((0, rng.randrange(-4096, 4096), rng.randrange(-(1 << 20), 1 << 20),
                           rng.randrange(-(1 << 26), 1 << 26)))

    for case in range(40000):
        index = rng.randrange(70)
        record = PARTICLES + 52 * index
        operation = rng.randrange(2)
        origin = [coordinate() for _ in range(3)]
        position = [o + rng.choice((0, rng.randrange(-(1 << 16), 1 << 16), coordinate())) for o in origin]
        values = [*origin, *position, *(rng.randrange(-32768, 32768) for _ in range(3)),
                  rng.choice((0, rng.randrange(1 << 17), rng.randrange(1 << 31))),
                  rng.choice((rng.randrange(1 << 14), rng.randrange(-(1 << 31), 1 << 31))),
                  rng.choice((0, 1, 2, 3, 4, rng.randrange(1 << 16))), rng.choice((0, 1, 2, 3, 5)),
                  rng.randrange(1 << 16), rng.randrange(1 << 16),
                  rng.choice((rng.randrange(64), rng.randrange(-(1 << 31), 1 << 31)))]
        scene = [rng.randrange(1 << 16), rng.randrange(1 << 16)] + [coordinate() for _ in range(9)]
        if rng.random() < 0.05:
            scene[5:8] = scene[8:11]  # the eye on the point it looks at
        timer[0] = rng.randrange(1 << 16)
        for (offset, kind), value in zip(PARTICLE, values):
            arm.mem_write(record + offset, pack('<' + kind, value))
        arm.mem_write(WORK + 0x1B4, pack('<2H', *scene[:2]))
        arm.mem_write(WORK + 0x1A4, pack('<3i', *scene[2:5]))
        arm.mem_write(WORK + 0x1818, pack('<3i', *scene[5:8]))
        arm.mem_write(WORK + 0x1824, pack('<3i', *scene[8:11]))
        call(MOVE if operation == 0 else KEEP, WORK, index)
        expected = [unpack('<' + kind, arm.mem_read(record + offset, SIZES[kind]))[0] for offset, kind in PARTICLE]
        mine = (c.c_int * 16)(*values)
        native.creditsParticleRun(mine, (c.c_int * 11)(*scene), operation, timer[0], sin_cos)
        if list(mine) != expected:
            raise AssertionError((case, operation, values, scene, timer[0], list(mine), expected))
        if operation == 0:
            counts[f'mode {values[12]}'] += 1
        else:
            counts['kept'] += 1
            counts['scattered'] += expected[3:6] != values[3:6]
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    moved = sum(counts[f'mode {m}'] for m in (0, 1, 2, 3, 5))
    print(f"Matched {moved:,} moves of the credits' particles (modes 1, 2, 3 and 5: "
          f"{counts['mode 1']:,}, {counts['mode 2']:,}, {counts['mode 3']:,}, {counts['mode 5']:,}) and "
          f"{counts['kept']:,} range checks, {counts['scattered']:,} of them scattering the particle")


SWING = 0x020C4FC4
# The swing's values in the work area, in the probe's order.
SWING_LAYOUT = ((0x1B6, 'H'), (0x1B8, 'H'), (0x1D6, 'H'), (0x1F6, 'H'), (0x1D0, 'i'), (0x1F0, 'i'), (0x1F4, 'B'),
                (0x1F5, 'B'), (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'), (0x1C4, 'i'), (0x1864, 'I'))


def compare_credits_swing(arm, call, native):
    """020C4FC4 swings the anchor that the credits' camera and particles follow."""

    def draw(tick):
        return ((((tick * 0x5D588B656C078965 + 0x269EC3) & ((1 << 64) - 1)) >> 32) * 5010) >> 32

    rng = Random(0x20C4FC4)
    ticks, read = [], [0]

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, ticks[min(read[0], len(ticks) - 1)])
        read[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER)]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    counts = Counter()
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    state = None
    for case in range(60000):
        if state is None or rng.random() < 0.02:
            # A fresh swing; otherwise the last one runs on.
            state = [rng.randrange(1 << 16), rng.choice((0, rng.randrange(1 << 16), rng.randrange(56000, 65536),
                                                         rng.randrange(0, 9000))),
                     rng.choice((0, 1, 2, 1, 2, 3)), rng.randrange(1 << 16),
                     rng.choice((0, 167, 168, rng.randrange(-1000, 1000), rng.randrange(20000))),
                     rng.choice((0, 1, 2, 3, 1, 2, 3, 4)), rng.randrange(2), rng.randrange(2),
                     rng.randrange(-40000, 40000), rng.randrange(0, 60000), rng.randrange(-30000, 30000),
                     rng.randrange(20000, 45000), rng.randrange(5010), rng.randrange(16), rng.randrange(8)]
        values = list(state)
        values[4] = min(values[4], 167) if rng.random() < 0.7 else values[4]  # mostly a step every frame
        ticks[:] = [rng.randrange(1 << 16) for _ in range(rng.choice((1, 2, 3)))]
        if rng.random() < 0.2:
            # The first reading draws the last value again.
            values[12] = draw(ticks[0])
        # End with a reading that draws something new, so that the redraw stops.
        extra = rng.randrange(1 << 16)
        while draw(extra) == values[12]:
            extra = (extra + 1) & 0xFFFF
        ticks.append(extra)
        read[0] = 0
        for (offset, kind), value in zip(SWING_LAYOUT, values):
            arm.mem_write(WORK + offset, pack('<' + kind, value & {'H': 0xFFFF, 'B': 0xFF, 'I': 0xFFFFFFFF}.get(kind, -1)
                                              if kind != 'i' else value))
        arm.mem_write(VIEW + 0x151, bytes([values[13]]))
        arm.mem_write(WORK + 0x1810, bytes([values[14]]))
        call(SWING, WORK)
        expected = [unpack('<' + kind, arm.mem_read(WORK + offset, SIZES[kind]))[0]
                    for offset, kind in SWING_LAYOUT]
        expected += [arm.mem_read(VIEW + 0x151, 1)[0], arm.mem_read(WORK + 0x1810, 1)[0]]
        mine = (c.c_int * 15)(*values)
        count = native.creditsSwingRun(mine, (c.c_uint16 * len(ticks))(*ticks), len(ticks), sin_cos)
        mine = [v & 0xFFFFFFFF if i == 12 else v for i, v in enumerate(mine)]
        if mine != expected or count != read[0]:
            raise AssertionError((case, values, ticks, mine, expected, count, read[0]))
        stepped = values[4] <= 167
        counts['steps'] += stepped
        counts[f'phase {values[5]}'] += stepped
        counts['crossed'] += values[5] == 2 and expected[5] == 0
        counts['redrawn'] += read[0] > 1
        state = expected
        if expected[5] == 0 and rng.random() < 0.5:
            state[5] = 3
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 60,000 frames of the credits' swing: {counts['steps']:,} steps (phases 1, 2 and 3: "
          f"{counts['phase 1']:,}, {counts['phase 2']:,}, {counts['phase 3']:,}), {counts['crossed']:,} crossings "
          f"to the next scene, {counts['redrawn']:,} random draws taken again")


NOD = 0x020C5430
NOD_LAYOUT = ((0x1B4, 'H'), (0x1D4, 'H'), (0x1D0, 'i'), (0x1F0, 'i'), (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'),
              (0x1864, 'I'))


def compare_credits_nod(arm, call, native):
    """020C5430 nods the tilt of the credits' scene and moves the anchor up and down."""
    rng = Random(0x20C5430)
    ticks, read = [], [0]

    def draw(tick):
        return ((((tick * 0x5D588B656C078965 + 0x269EC3) & ((1 << 64) - 1)) >> 32) * 5010) >> 32

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, ticks[min(read[0], len(ticks) - 1)])
        read[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER)]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    counts = Counter()
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    state = None
    for case in range(60000):
        if state is None or rng.random() < 0.02:
            state = [rng.choice((rng.randrange(1 << 16), rng.randrange(57000, 65536), 61152, 58422, 63882)),
                     rng.choice((1, 2, 1, 2, 0, 3)), rng.choice((0, 167, 168, rng.randrange(-1000, 1000))),
                     rng.choice((0, 1, 2, 3, 4, 5)), rng.randrange(-40000, 40000),
                     rng.choice((rng.randrange(20000, 46000), rng.randrange(-(1 << 31), 1 << 31))),
                     rng.randrange(-30000, 30000), rng.randrange(5010), rng.randrange(16), rng.randrange(8),
                     rng.randrange(1 << 16)]
        values = list(state)
        if values[3] in (1, 3) and values[1] not in (1, 2):
            values[1] = rng.choice((1, 2))  # without a side these phases read stray registers
        ticks[:] = [rng.randrange(1 << 16) for _ in range(rng.choice((1, 2)))]
        if rng.random() < 0.2:
            values[7] = draw(ticks[0])
        extra = rng.randrange(1 << 16)
        while draw(extra) == values[7]:
            extra = (extra + 1) & 0xFFFF
        ticks.append(extra)
        read[0] = 0
        for (offset, kind), value in zip(NOD_LAYOUT, values):
            arm.mem_write(WORK + offset, pack('<' + kind, value))
        arm.mem_write(VIEW + 0x151, bytes([values[8]]))
        arm.mem_write(WORK + 0x1810, bytes([values[9]]))
        arm.mem_write(WORK + 0x0A, pack('<H', values[10]))
        call(NOD, WORK)
        expected = [unpack('<' + kind, arm.mem_read(WORK + offset, SIZES[kind]))[0] for offset, kind in NOD_LAYOUT]
        expected += [arm.mem_read(VIEW + 0x151, 1)[0], arm.mem_read(WORK + 0x1810, 1)[0],
                     unpack('<H', arm.mem_read(WORK + 0x0A, 2))[0]]
        mine = (c.c_int * 11)(*values)
        count = native.creditsNodRun(mine, (c.c_uint16 * len(ticks))(*ticks), len(ticks), sin_cos)
        mine = [v & 0xFFFFFFFF if i == 7 else v for i, v in enumerate(mine)]
        if mine != expected or count != read[0]:
            raise AssertionError((case, values, ticks, mine, expected, count, read[0]))
        stepped = values[2] <= 167
        counts['steps'] += stepped
        counts[f'phase {values[3]}'] += stepped
        counts['done'] += values[3] == 3 and expected[3] == 0
        state = expected
        if expected[3] == 0 and rng.random() < 0.5:
            state[3] = 4
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 60,000 frames of the credits' nod: {counts['steps']:,} steps (phases 1 to 4: "
          f"{counts['phase 1']:,}, {counts['phase 2']:,}, {counts['phase 3']:,}, {counts['phase 4']:,}), "
          f"{counts['done']:,} ending in the next scene")


BOB, PATH_FLIGHT, PATH = 0x020C5820, 0x020C59A0, 0x02310000


def compare_credits_bob_and_path(arm, call, native):
    """020C5820 bobs the anchor; 020C59A0 flies it along a path of points."""
    rng = Random(0x20C59A0)
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    counts = Counter()
    for case in range(20000):
        values = [rng.randrange(1 << 16), rng.randrange(2), rng.choice((0, 50, -1, 51, rng.randrange(-128, 128))),
                  rng.randrange(-(1 << 20), 1 << 20), rng.randrange(-(1 << 20), 1 << 20), rng.randrange(-(1 << 20), 1 << 20)]
        arm.mem_write(WORK + 0x1B6, pack('<H', values[0]))
        arm.mem_write(WORK + 0x1D8, pack('<i', values[1]))
        arm.mem_write(WORK + 0x1B3, pack('<b', values[2]))
        arm.mem_write(WORK + 0x1A4, pack('<3i', *values[3:6]))
        call(BOB, WORK)
        expected = [values[0], unpack('<i', arm.mem_read(WORK + 0x1D8, 4))[0],
                    unpack('<b', arm.mem_read(WORK + 0x1B3, 1))[0], *unpack('<3i', arm.mem_read(WORK + 0x1A4, 12))]
        mine = (c.c_int * 6)(*values)
        native.creditsBobRun(mine, sin_cos)
        if list(mine) != expected:
            raise AssertionError(('bob', case, values, list(mine), expected))
        counts['turned'] += expected[1] != values[1]
    bobs = counts['turned']
    counts.clear()
    flight = None
    for case in range(40000):
        if flight is None or rng.random() < 0.05:
            kinds = [rng.choice((1, 1, 1, 2, -1, 0, 3)) for _ in range(64)]
            points = [[rng.randrange(-(1 << 18), 1 << 18) for _ in range(3)] for _ in range(64)]
            path = [w for kind, point in zip(kinds, points) for w in (kind, *point)]
            arm.mem_write(PATH, pack('<256i', *path))
            native_path = (c.c_int * 256)(*path)
            at = rng.randrange(40)
            flight = [rng.randrange(1 << 16), rng.randrange(1 << 16), rng.choice((0, rng.randrange(8192), rng.randrange(1 << 16))),
                      rng.choice((0x60, 0x62, 0x22, 0xE2, rng.randrange(256))),
                      *(rng.randrange(-(1 << 18), 1 << 18) for _ in range(3)), *points[at], at, rng.randrange(2)]
        values = list(flight)
        if values[10] >= 56:
            values[10] = rng.randrange(40)
        if rng.random() < 0.3:
            # Start close to the target, so that it is reached.
            values[4:7] = [t + rng.randrange(-values[2] - 1, values[2] + 2) for t in values[7:10]]
        arm.mem_write(WORK + 0x1B4, pack('<2H', values[0], values[1]))
        arm.mem_write(WORK + 0x1A0, pack('<i', values[2]))
        arm.mem_write(WORK + 0x1CC, pack('<I', values[3]))
        arm.mem_write(WORK + 0x1A4, pack('<3i', *values[4:7]))
        arm.mem_write(WORK + 0x1C0, pack('<3i', *values[7:10]))
        arm.mem_write(WORK + 0x1E8, pack('<I', PATH + 16 * values[10]))
        arm.mem_write(WORK + 0x1862, pack('<H', values[11]))
        call(PATH_FLIGHT, WORK)
        expected = [values[0], values[1], unpack('<i', arm.mem_read(WORK + 0x1A0, 4))[0],
                    unpack('<I', arm.mem_read(WORK + 0x1CC, 4))[0], *unpack('<3i', arm.mem_read(WORK + 0x1A4, 12)),
                    *unpack('<3i', arm.mem_read(WORK + 0x1C0, 12)),
                    (unpack('<I', arm.mem_read(WORK + 0x1E8, 4))[0] - PATH) // 16,
                    unpack('<H', arm.mem_read(WORK + 0x1862, 2))[0]]
        mine = (c.c_int * 12)(*values)
        native.creditsPathRun(mine, native_path, sin_cos)
        mine = [v & 0xFFFFFFFF if i == 3 else v for i, v in enumerate(mine)]
        if mine != expected:
            raise AssertionError(('path', case, values, mine, expected))
        counts['reached'] += expected[10] != values[10] or expected[2] != values[2] or expected[3] != values[3]
        counts['next'] += expected[10] == values[10] + 1
        counts['skipped'] += expected[11] == 1 and values[11] == 0
        counts['stopped'] += expected[2] == 0 and values[2] != 0
        counts['ended'] += (values[3] & 0x20) and not (expected[3] & 0x20)
        flight = expected
    print(f"Matched 20,000 bobs of the credits' anchor ({bobs:,} turning around) and 40,000 steps along a path: "
          f"{counts['reached']:,} reaching a point ({counts['next']:,} taking the next, {counts['skipped']:,} skipping "
          f"ahead, {counts['stopped']:,} stopping, {counts['ended']:,} at the end)")


BRAKE, ACCELERATE, SCENE_SETUPS = 0x020C5C44, 0x020C5D24, 0x020DB2C8


def compare_credits_speed(arm, call, native):
    """020C5C44 brakes the anchor near its target; 020C5D24 speeds it up."""
    rng = Random(0x20C5C44)
    setups = set(unpack('<15I', arm.mem_read(SCENE_SETUPS, 60)))
    started = []

    def setup(uc, pc, size, user):
        if pc in setups:
            assert uc.reg_read(UC_ARM_REG_R0) == WORK
            started.append(pc)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, setup, begin=min(setups), end=max(setups))
    arm.ctl_flush_tb()
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    counts = Counter()
    for case in range(30000):
        operation = rng.randrange(2)
        target = [rng.randrange(-(1 << 20), 1 << 20) for _ in range(3)]
        anchor = [t + rng.choice((rng.randrange(-50000, 50000), rng.randrange(-200000, 200000))) for t in target]
        values = [rng.choice((0, rng.randrange(300), rng.randrange(12000), rng.randrange(-(1 << 31), 1 << 31))),
                  rng.randrange(256), *anchor, *target]
        scene = rng.randrange(15)
        arm.mem_write(VIEW + 0x151, bytes([scene]))
        arm.mem_write(WORK + 0x1A0, pack('<i', values[0]))
        arm.mem_write(WORK + 0x1CC, pack('<I', values[1]))
        arm.mem_write(WORK + 0x1A4, pack('<3i', *anchor))
        arm.mem_write(WORK + 0x1C0, pack('<3i', *target))
        started.clear()
        call(ACCELERATE if operation else BRAKE, WORK)
        expected = [unpack('<i', arm.mem_read(WORK + 0x1A0, 4))[0], unpack('<I', arm.mem_read(WORK + 0x1CC, 4))[0]]
        mine = (c.c_int * 8)(*values)
        count = native.creditsSpeedRun(mine, operation)
        if [mine[0], mine[1] & 0xFFFFFFFF] != expected or count != len(started):
            raise AssertionError((case, operation, values, list(mine)[:2], expected, count, started))
        if started:
            assert started[0] == unpack('<15I', arm.mem_read(SCENE_SETUPS, 60))[scene]
        counts['braked' if operation == 0 and expected[0] != values[0] else 'other'] += 1
        counts['stopped'] += operation == 0 and expected[0] == 0 and values[0] != 0
        counts['started'] += len(started)
        counts['sped'] += operation == 1 and expected[0] != values[0]
    arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 30,000 speed changes of the credits' anchor: {counts['braked']:,} braking "
          f"({counts['stopped']:,} stopping, {counts['started']:,} starting the scene's setup) and "
          f"{counts['sped']:,} speeding up")


STEER, ARCTANGENT = 0x020C5DA0, 0x02073580
STEER_LAYOUT = ((0x1B4, 'H'), (0x1B6, 'H'), (0x1B8, 'H'), (0x1BA, 'H'), (0x1BC, 'H'), (0x1B2, 'b'), (0x1B1, 'b'),
                (0x1A0, 'i'), (0x1CC, 'I'), (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'), (0x1C0, 'i'), (0x1C4, 'i'),
                (0x1C8, 'i'), (0x1C4, 'i'), (0x0A, 'H'), (0x0C, 'H'))
# The rest height (work+0x1C4) is the target's y, so it appears twice.


def compare_credits_steer(arm, call, native):
    """020C5DA0 steers the anchor's turn and tilt toward its target, with software floats."""
    rng = Random(0x20C5DA0)
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arctangent = (c.c_int16 * 129)(*unpack('<129h', arm.mem_read(ARCTANGENT, 258)))
    sizes = {'H': 2, 'b': 1, 'i': 4, 'I': 4}
    counts = Counter()
    state = None
    for case in range(40000):
        if state is None or rng.random() < 0.05:
            target = [rng.randrange(-(1 << 19), 1 << 19) for _ in range(3)]
            state = [rng.randrange(1 << 16) for _ in range(5)] + [rng.randrange(-2, 3), rng.randrange(-2, 3),
                     rng.choice((0, rng.randrange(1, 12000), rng.randrange(-(1 << 31), 1 << 31))),
                     rng.choice((0, 8, rng.randrange(256))),
                     *(t + rng.choice((0, rng.randrange(-300000, 300000))) for t in target), *target,
                     rng.randrange(0, 60000), 0, 0]
            state[15] = state[13]  # the rest height is the target's y (work+0x1C4)
        values = list(state)
        if rng.random() < 0.05:
            values[9], values[11] = values[12], values[14]  # straight above or below the target
        if rng.random() < 0.02:
            values[9:12] = values[12:15]  # on the target
        for (offset, kind), value in zip(STEER_LAYOUT, values):
            arm.mem_write(WORK + offset, pack('<' + kind, value))
        call(STEER, WORK)
        expected = [unpack('<' + kind, arm.mem_read(WORK + offset, sizes[kind]))[0] for offset, kind in STEER_LAYOUT]
        mine = (c.c_int * 18)(*values)
        native.creditsSteerRun(mine, arctangent, sin_cos)
        mine = [v & 0xFFFFFFFF if i == 8 else v for i, v in enumerate(mine)]
        if mine != expected:
            diff = [(i, a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b]
            raise AssertionError((case, values, diff))
        moved = values[7] != 0
        counts['moving'] += moved
        counts['turning'] += moved and expected[6] != 0
        counts['tilting'] += moved and expected[5] != 0
        counts['slowed'] += expected[7] != values[7]
        counts['snapped'] += moved and expected[6] == 0 and expected[5] == 0
        # Run on, with the anchor drifting toward the target.
        state = expected
        state[9:12] = [a + (t - a) // rng.choice((4, 16, 64)) for a, t in zip(state[9:12], state[12:15])]
    print(f"Matched 40,000 steering frames of the credits' anchor: {counts['moving']:,} moving, "
          f"{counts['turning']:,} still turning, {counts['tilting']:,} still tilting, {counts['snapped']:,} on course, "
          f"{counts['slowed']:,} slowed by turning")


SCENE_FRAMES, PAD = 0x020DB304, 0x020845FC
# The scene's values in the work area (or the view, marked by None), in the probe's order.
SCENE_LAYOUT = ((0x1B4, 'H'), (0x1B6, 'H'), (0x1B8, 'H'), (0x1BA, 'H'), (0x1BC, 'H'), (0x1B1, 'b'), (0x1B2, 'b'),
                (0x1B3, 'b'), (0x1A0, 'i'), (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'), (0x1C0, 'i'), (0x1C4, 'i'),
                (0x1C8, 'i'), (0x1CC, 'I'), (0x1D0, 'i'), (0x1D4, 'H'), (0x1D6, 'H'), (0x1D8, 'i'), (0x1E8, 'path'),
                (0x1F0, 'i'), (0x1F4, 'B'), (0x1F5, 'B'), (0x1F6, 'H'), (0x1862, 'H'), (0x1864, 'I'), (0x1814, 'B'),
                (0x1818, 'i'), (0x181C, 'i'), (0x1820, 'i'), (0x1824, 'i'), (0x1828, 'i'), (0x182C, 'i'),
                (0x1811, 'B'), ('view', 0x157), (0x0A, 'H'), (0x0C, 'H'), ('view', 0x151), (0x1810, 'B'))


def compare_credits_scenes(arm, call, native):
    """The frames of the credits' scenes (020DB304) put together, run from the cartridge's own table."""
    rng = Random(0x20DB304)
    frames = unpack('<15I', arm.mem_read(SCENE_FRAMES, 60))
    setups = set(unpack('<15I', arm.mem_read(SCENE_SETUPS, 60)))
    ticks, read, started = [], [0], []

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, ticks[min(read[0], len(ticks) - 1)])
        read[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def setup(uc, pc, size, user):
        if pc in setups:
            started.append(pc)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER),
             arm.hook_add(UC_HOOK_CODE, setup, begin=min(setups), end=max(setups))]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arctangent = (c.c_int16 * 129)(*unpack('<129h', arm.mem_read(ARCTANGENT, 258)))
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    counts = Counter()

    def coordinate(size=19):
        return rng.randrange(-(1 << size), 1 << size)

    def particle(anchor):
        origin = [a + coordinate(16) for a in anchor]
        return [*origin, *(o + coordinate(15) for o in origin), *(rng.randrange(-32768, 32768) for _ in range(3)),
                rng.choice((rng.randrange(1 << 15), rng.randrange(1 << 18))), rng.randrange(1 << 12),
                rng.choice((0, 1, 2, 3)), rng.choice((0, 1, 2, 3, 5)), rng.randrange(1 << 16), rng.randrange(1 << 16),
                rng.randrange(64)]

    state = None
    for case in range(6000):
        if state is None or rng.random() < 0.1:
            kinds = [rng.choice((1, 1, 1, 2, -1)) for _ in range(64)]
            points = [[coordinate() for _ in range(3)] for _ in range(64)]
            path = [w for kind, point in zip(kinds, points) for w in (kind, *point)]
            arm.mem_write(PATH, pack('<256i', *path))
            native_path = (c.c_int * 256)(*path)
            at = rng.randrange(40)
            target = points[at]
            anchor = [t + coordinate(17) for t in target]
            state = [rng.randrange(1 << 16) for _ in range(5)] + [rng.randrange(-1, 2), rng.randrange(-1, 2),
                     rng.randrange(0, 51), rng.choice((0, rng.randrange(1, 9000))),
                     *anchor, *target, rng.choice((0x62, 0x6A, 0x72, 0x7A, 0x22, 0x40, rng.randrange(256))),
                     rng.choice((0, 167, rng.randrange(20000))), rng.choice((1, 2)), rng.choice((1, 2)),
                     rng.randrange(2), at, rng.randrange(5), rng.randrange(2), rng.randrange(2),
                     rng.randrange(1 << 16), rng.choice((0, 0, 1, rng.randrange(1 << 16))), rng.randrange(1 << 16),
                     rng.randrange(2), *(coordinate() for _ in range(6)), rng.choice((0, 0, 1)), rng.randrange(8),
                     rng.randrange(1 << 16), rng.randrange(1 << 16), rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13)),
                     rng.randrange(4)]
            particles = [particle(anchor) for _ in range(70)]
        values = list(state)
        if values[38] == 11 and values[21] in (1, 3):
            values[17] = rng.choice((1, 2))  # the nod needs a side in these phases
        if values[19] not in (0, 1):
            values[19] = rng.randrange(2)  # the bob needs a direction
        ticks[:] = [rng.randrange(1 << 16) for _ in range(rng.choice((4, 16, 70)))]
        extra = rng.randrange(1 << 16)
        ticks.append(extra)
        pressed = rng.choice((0, 4, rng.randrange(1 << 16)))
        for (offset, kind), value in zip(SCENE_LAYOUT, values):
            if offset == 'view':
                arm.mem_write(VIEW + kind, bytes([value & 0xFF]))
            elif kind == 'path':
                arm.mem_write(WORK + offset, pack('<I', PATH + 16 * value))
            else:
                arm.mem_write(WORK + offset, pack('<' + kind, value))
        for i, p in enumerate(particles):
            for (offset, kind), value in zip(PARTICLE, p):
                arm.mem_write(PARTICLES + 52 * i + offset, pack('<' + kind, value))
        arm.mem_write(PAD + 6, pack('<H', pressed))
        read[0] = 0
        started.clear()
        call(frames[values[38]], WORK, count=20000000)
        expected = []
        for offset, kind in SCENE_LAYOUT:
            if offset == 'view':
                expected.append(arm.mem_read(VIEW + kind, 1)[0])
            elif kind == 'path':
                expected.append((unpack('<I', arm.mem_read(WORK + offset, 4))[0] - PATH) // 16)
            else:
                expected.append(unpack('<' + kind, arm.mem_read(WORK + offset, SIZES[kind]))[0])
        expected_particles = [[unpack('<' + kind, arm.mem_read(PARTICLES + 52 * i + offset, SIZES[kind]))[0]
                               for offset, kind in PARTICLE] for i in range(70)]
        mine = (c.c_int * 40)(*values)
        mine_particles = (c.c_int * (70 * 16))(*(w for p in particles for w in p))
        mine_setups = c.c_int()
        count = native.creditsSceneRun(mine, mine_particles, native_path, (c.c_uint16 * len(ticks))(*ticks), len(ticks),
                                       pressed, c.byref(mine_setups), arctangent, sin_cos)
        mine = [v & 0xFFFFFFFF if i in (15, 26) else v for i, v in enumerate(mine)]
        mine_particles = [list(mine_particles[16 * i:16 * i + 16]) for i in range(70)]
        if mine != expected or mine_particles != expected_particles or count != read[0] or mine_setups.value != len(started):
            diff = [(i, a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b]
            pdiff = next(((i, a, b) for i, (a, b) in enumerate(zip(mine_particles, expected_particles)) if a != b), None)
            raise AssertionError((case, values[38], diff, pdiff, count, read[0], mine_setups.value, len(started)))
        counts[values[38]] += 1
        counts['moved on'] += expected[38] != values[38]
        counts['setups'] += len(started)
        counts['readings'] += read[0]
        state, particles = expected, expected_particles
        if expected[38] == 14 or rng.random() < 0.1:
            state[38] = rng.choice((0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13))
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    per_scene = ', '.join(f'{counts[n]:,}' for n in range(14))
    print(f"Matched 6,000 frames of the credits' scenes 0 to 13 ({per_scene}) with 70 particles each: "
          f"{counts['moved on']:,} moving to another scene, {counts['setups']:,} setups started, "
          f"{counts['readings']:,} timer readings")


CAMERA_MODES, BUILD_CAMERA = 0x020DAF90, 0x02019568
RIG = WORK + 0x1814
RIG_LAYOUT = ((0, 'B'), (1, 'B'), (2, 'H'), *((4 + 4 * i, 'i') for i in range(6)), *((0x1C + 4 * i, 'i') for i in range(7)),
              (0x38, 'i'), (0x3C, 'i'), (0x40, 'i'))
# The view's scene camera: type, box, eye, target, up.
CAMERA_LAYOUT = ((0x3C, 'I'), *((0x64 + 4 * i, 'i') for i in range(7)), *((0x80 + 4 * i, 'i') for i in range(9)))


def compare_credits_camera(arm, call, native):
    """The camera modes of the credits (020DAF90): where the view's scene camera looks from."""
    rng = Random(0x20DAF90)
    modes = unpack('<8I', arm.mem_read(CAMERA_MODES, 32))
    built = []

    def read_camera():
        return [unpack('<' + kind, arm.mem_read(VIEW + offset, 4))[0] for offset, kind in CAMERA_LAYOUT]

    def build(uc, pc, size, user):
        assert uc.reg_read(UC_ARM_REG_R0) == VIEW + 12
        built.append(read_camera())
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, build, begin=BUILD_CAMERA, end=BUILD_CAMERA)
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    counts = Counter()

    def coordinate():
        return rng.choice((rng.randrange(-(1 << 20), 1 << 20), rng.randrange(-(1 << 31), 1 << 31)))

    for case in range(16000):
        mode = case % 8
        alternate = rng.randrange(2)
        scene = [rng.randrange(1 << 16), rng.randrange(1 << 16), *(coordinate() for _ in range(3))]
        rig = [rng.randrange(8), rng.randrange(8), rng.randrange(1 << 16), *(coordinate() for _ in range(6)),
               *(rng.choice((rng.randrange(-(1 << 18), 1 << 18), coordinate())) for _ in range(7)),
               *(coordinate() for _ in range(3))]
        camera = [rng.randrange(8), *(coordinate() for _ in range(16))]
        arm.mem_write(WORK + 0x1B4, pack('<2H', *scene[:2]))
        arm.mem_write(WORK + 0x1A4, pack('<3i', *scene[2:]))
        for (offset, kind), value in zip(RIG_LAYOUT, rig):
            arm.mem_write(RIG + offset, pack('<' + kind, value))
        for (offset, kind), value in zip(CAMERA_LAYOUT, camera):
            arm.mem_write(VIEW + offset, pack('<' + kind, value & 0xFFFFFFFF if kind == 'I' else value))
        flags = rng.randrange(1 << 32) & ~1 | alternate
        arm.mem_write(VIEW + 0x14C, pack('<I', flags))
        built.clear()
        call(modes[mode], WORK)
        expected_rig = [unpack('<' + kind, arm.mem_read(RIG + offset, SIZES[kind]))[0] for offset, kind in RIG_LAYOUT]
        expected_camera = read_camera()
        mine_rig = (c.c_int * 19)(*rig)
        mine_camera = (c.c_int * 17)(*camera)
        applied = (c.c_int * 17)()
        count = native.creditsCameraRun(mode, (c.c_int * 5)(*scene), mine_rig, mine_camera, alternate, applied, sin_cos)
        mine_camera = [v & 0xFFFFFFFF if i == 0 else v for i, v in enumerate(mine_camera)]
        applied = [v & 0xFFFFFFFF if i == 0 else v for i, v in enumerate(applied)]
        if (list(mine_rig) != expected_rig or mine_camera != expected_camera or count != len(built)
                or (built and applied != built[0])):
            raise AssertionError((case, mode, alternate, [(i, a, b) for i, (a, b) in enumerate(zip(mine_rig, expected_rig)) if a != b],
                                  [(i, a, b) for i, (a, b) in enumerate(zip(mine_camera, expected_camera)) if a != b],
                                  count, len(built), built and [(i, a, b) for i, (a, b) in enumerate(zip(applied, built[0])) if a != b]))
        counts[mode] += 1
    arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 16,000 frames of the credits' eight camera modes, 2,000 each, half of them with the "
          f"view's alternate reaches")


FOLLOW = 0x020C1F74
FOLLOW_SCENE = ((0x1B4, 'H'), (0x1B6, 'H'), (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'), (0x0A, 'H'), (0x0C, 'H'), (0, 'I'),
                (0x10, 'i'), (0x14, 'i'), (0x18, 'i'), (0x40, 'i'), (0x44, 'i'), (0x48, 'i'), (0x1DC, 'i'), (0x1E0, 'i'))
MODEL = ((0, 'I'), (0x0A, 'H'), (0x0C, 'H'), (0x10, 'i'), (0x14, 'i'), (0x18, 'i'), (0x40, 'i'), (0x44, 'i'), (0x48, 'i'),
         (0x1A4, 'i'), (0x1A8, 'i'), (0x1AC, 'i'), (0x1B4, 'H'), (0x1B6, 'H'), (0x1B8, 'H'))


def compare_credits_follow(arm, call, native):
    """020C1F74: the camera and the models after each frame of the credits' scene."""
    rng = Random(0x20C1F74)
    built = []

    def read_camera():
        return [unpack('<' + kind, arm.mem_read(VIEW + offset, 4))[0] for offset, kind in CAMERA_LAYOUT]

    def build(uc, pc, size, user):
        built.append(read_camera())
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, build, begin=BUILD_CAMERA, end=BUILD_CAMERA)
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    counts = Counter()

    def coordinate():
        return rng.choice((rng.randrange(-(1 << 21), 1 << 21), rng.randrange(-(1 << 31), 1 << 31)))

    def write(base, layout, values):
        for (offset, kind), value in zip(layout, values):
            arm.mem_write(base + offset, pack('<' + kind, value))

    def read(base, layout):
        return [unpack('<' + kind, arm.mem_read(base + offset, SIZES[kind]))[0] for offset, kind in layout]

    for case in range(12000):
        scene = [rng.randrange(1 << 16), rng.randrange(1 << 16), *(coordinate() for _ in range(3)),
                 rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(8), *(coordinate() for _ in range(6)),
                 rng.choice((-82, 82, coordinate())), rng.choice((-82, 82, coordinate()))]
        models = [[rng.randrange(8), rng.randrange(1 << 16), rng.randrange(1 << 16), *(coordinate() for _ in range(9)),
                   rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16)] for _ in range(4)]
        rig = [rng.randrange(8), rng.randrange(8), rng.randrange(1 << 16), *(coordinate() for _ in range(6)),
               *(rng.randrange(-(1 << 20), 1 << 20) for _ in range(7)), *(coordinate() for _ in range(3))]
        camera = [rng.randrange(8), *(coordinate() for _ in range(16))]
        flags = rng.randrange(1 << 32)
        write(WORK, FOLLOW_SCENE, scene)
        for i, m in enumerate(models):
            write(WORK + 504 * (i + 1), MODEL, m)
        for (offset, kind), value in zip(RIG_LAYOUT, rig):
            arm.mem_write(RIG + offset, pack('<' + kind, value))
        for (offset, kind), value in zip(CAMERA_LAYOUT, camera):
            arm.mem_write(VIEW + offset, pack('<' + kind, value))
        arm.mem_write(VIEW + 0x14C, pack('<I', flags))
        built.clear()
        call(FOLLOW, WORK)
        expected = [read(WORK, FOLLOW_SCENE), [read(WORK + 504 * (i + 1), MODEL) for i in range(4)],
                    [unpack('<' + kind, arm.mem_read(RIG + offset, SIZES[kind]))[0] for offset, kind in RIG_LAYOUT],
                    read_camera()]
        mine_scene = (c.c_int * 16)(*scene)
        mine_models = (c.c_int * 60)(*(v for m in models for v in m))
        mine_rig = (c.c_int * 19)(*rig)
        mine_camera = (c.c_int * 17)(*camera)
        applied = (c.c_int * 17)()
        count = native.creditsFollowRun(mine_scene, mine_models, mine_rig, mine_camera, flags, applied, sin_cos)
        u32 = lambda v: v & 0xFFFFFFFF
        mine = [[u32(v) if i == 7 else v for i, v in enumerate(mine_scene)],
                [[u32(v) if j == 0 else v for j, v in enumerate(mine_models[15 * i:15 * i + 15])] for i in range(4)],
                list(mine_rig), [u32(v) if i == 0 else v for i, v in enumerate(mine_camera)]]
        if mine != expected or count != len(built) or (built and [u32(v) if i == 0 else v for i, v in enumerate(applied)] != built[0]):
            raise AssertionError((case, flags & 3, [(n, a, b) for n, (a, b) in enumerate(zip(mine, expected)) if a != b],
                                  count, len(built)))
        counts['alternate'] += flags & 1
        counts['hiding'] += (flags >> 1) & 1
        counts['hidden'] += expected[0][7] == 4
    arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 12,000 frames of the credits' camera and models: {counts['alternate']:,} with the alternate "
          f"reaches, {counts['hiding']:,} checking the models' heights ({counts['hidden']:,} hiding the ship)")


SETUP_EXTRA = ((0x0E, 'H'), (0, 'I'), ('view', 0x14C), (0x1F8, 'I'), (0x1F8 + 0x0A, 'H'), (0x1F8 + 0x0C, 'H'))
# Model 2's head, shown tilt and anchor, the scales of models 0 and 1, the view's model, the opening's phase.
SETUP_MORE = ((0x3F0, 'I'), (0x3F0 + 0x0A, 'H'), (0x594, 'i'), (0x598, 'i'), (0x59C, 'i'), (0x10, 'i'), (0x14, 'i'),
              (0x18, 'i'), (0x208, 'i'), (0x20C, 'i'), (0x210, 'i'), ('view', 0x150), (0x185C, 'I'))
LOAD_MODEL = 0x020C253C


def compare_credits_setups(arm, call, native):
    """The setups of the credits' scenes 0 to 13 (020DB2C8), run from the cartridge's own table."""
    rng = Random(0x20DB2C8)
    setups = unpack('<15I', arm.mem_read(SCENE_SETUPS, 60))
    ticks, read, built = [], [0], [0]

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, ticks[min(read[0], len(ticks) - 1)])
        read[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def build(uc, pc, size, user):
        built[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    loads = [0]

    def load(uc, pc, size, user):
        assert uc.reg_read(UC_ARM_REG_R0) == WORK and uc.reg_read(UC_ARM_REG_R1) == WORK + 0x3F0
        loads[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER),
             arm.hook_add(UC_HOOK_CODE, build, begin=BUILD_CAMERA, end=BUILD_CAMERA),
             arm.hook_add(UC_HOOK_CODE, load, begin=LOAD_MODEL, end=LOAD_MODEL)]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    lens = ((0x4C, 'i'), (0x50, 'i'))
    counts = Counter()

    def coordinate():
        return rng.choice((rng.randrange(-(1 << 20), 1 << 20), rng.randrange(-(1 << 31), 1 << 31)))

    for case in range(3000):
        scene = case % 15
        values = [rng.randrange(1 << 16) for _ in range(5)] + [rng.randrange(-128, 128) for _ in range(3)]
        values += [coordinate() for _ in range(7)] + [rng.randrange(1 << 32), coordinate(), rng.randrange(1 << 16),
                   rng.randrange(1 << 16), rng.randrange(2), rng.randrange(8), coordinate(), rng.randrange(256),
                   rng.randrange(256), rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 32),
                   rng.randrange(256), *(coordinate() for _ in range(6)), rng.randrange(256), rng.randrange(256),
                   rng.randrange(1 << 16), rng.randrange(1 << 16), scene, rng.randrange(256)]
        values[20] = rng.randrange(8)
        if rng.random() < 0.3:
            values[11] = 36864 + rng.randrange(-2, 3)  # the nod's side at its edge
        if rng.random() < 0.3:
            values[9] = rng.randrange(-2, 3)  # the swing's side at its edge
        extra = [rng.randrange(1 << 16), rng.randrange(1 << 32), rng.randrange(1 << 32), rng.randrange(1 << 32),
                 rng.randrange(1 << 16), rng.randrange(1 << 16)]
        more = [rng.randrange(1 << 31), rng.randrange(1 << 16), *(coordinate() for _ in range(9)), rng.randrange(256),
                rng.randrange(8)]
        particles = [[*(coordinate() for _ in range(6)), *(rng.randrange(-32768, 32768) for _ in range(3)),
                      coordinate(), rng.choice((rng.randrange(1 << 15), coordinate())), rng.randrange(1 << 16),
                      rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16), coordinate()]
                     for _ in range(70)]
        rig = [values[27], rng.randrange(8), rng.randrange(1 << 16), *values[28:34],
               *(coordinate() for _ in range(7)), *(coordinate() for _ in range(3))]
        camera = [rng.randrange(8), *(coordinate() for _ in range(16)), coordinate(), coordinate()]
        ticks[:] = [rng.randrange(1 << 16) for _ in range(72)]
        u32 = lambda v: v & 0xFFFFFFFF
        for (offset, kind), value in zip(SCENE_LAYOUT, values):
            if offset == 'view':
                arm.mem_write(VIEW + kind, bytes([value & 0xFF]))
            elif kind == 'path':
                arm.mem_write(WORK + offset, pack('<I', PATH + 16 * value))
            else:
                arm.mem_write(WORK + offset, pack('<' + kind, u32(value) if kind == 'I' else value))
        for (offset, kind), value in zip(SETUP_EXTRA, extra):
            if offset == 'view':
                arm.mem_write(VIEW + kind, pack('<I', value))
            else:
                arm.mem_write(WORK + offset, pack('<' + kind, value))
        for (offset, kind), value in zip(SETUP_MORE, more):
            if offset == 'view':
                arm.mem_write(VIEW + kind, bytes([value]))
            else:
                arm.mem_write(WORK + offset, pack('<' + kind, value))
        for i, p in enumerate(particles):
            for (offset, kind), value in zip(PARTICLE, p):
                arm.mem_write(PARTICLES + 52 * i + offset, pack('<' + kind, value if kind != 'h' else (value + 32768) % 65536 - 32768))
        for (offset, kind), value in zip(RIG_LAYOUT, rig):
            arm.mem_write(RIG + offset, pack('<' + kind, value))
        for (offset, kind), value in zip(CAMERA_LAYOUT + lens, camera):
            arm.mem_write(VIEW + offset, pack('<' + kind, u32(value) if kind == 'I' else value))
        read[0], built[0], loads[0] = 0, 0, 0
        call(setups[scene], WORK, count=20000000)

        def value_at(offset, kind):
            if offset == 'view':
                return unpack('<I', arm.mem_read(VIEW + kind, 4))[0] if kind == 0x14C else arm.mem_read(VIEW + kind, 1)[0]
            if kind == 'path':
                return unpack('<I', arm.mem_read(WORK + offset, 4))[0]
            return unpack('<' + kind, arm.mem_read(WORK + offset, SIZES[kind]))[0]

        expected = [[value_at(o, k) for o, k in SCENE_LAYOUT], [value_at(o, k) for o, k in SETUP_EXTRA],
                    [[unpack('<' + kind, arm.mem_read(PARTICLES + 52 * i + offset, SIZES[kind]))[0]
                      for offset, kind in PARTICLE] for i in range(70)],
                    [unpack('<' + kind, arm.mem_read(RIG + offset, SIZES[kind]))[0] for offset, kind in RIG_LAYOUT],
                    [unpack('<' + kind, arm.mem_read(VIEW + offset, 4))[0] for offset, kind in CAMERA_LAYOUT + lens],
                    [value_at(o, k) for o, k in SETUP_MORE]]
        mine_values = (c.c_int * 40)(*values)
        mine_extra = (c.c_int * 6)(*[(v + (1 << 31)) % (1 << 32) - (1 << 31) for v in extra])
        mine_particles = (c.c_int * (70 * 16))(*(w for p in particles for w in p))
        mine_rig = (c.c_int * 19)(*rig)
        mine_camera = (c.c_int * 19)(*camera)
        mine_built = c.c_int()
        mine_more = (c.c_int * 13)(*more)
        mine_loads = c.c_int()
        mine_values[15] = (values[15] + (1 << 31)) % (1 << 32) - (1 << 31)
        mine_values[26] = (values[26] + (1 << 31)) % (1 << 32) - (1 << 31)
        mine_values[20] = values[20]
        count = native.creditsSetupRun(mine_values, mine_extra, mine_particles, mine_rig, mine_camera, PATH,
                                       (c.c_uint16 * len(ticks))(*ticks), len(ticks), c.byref(mine_built),
                                       mine_more, c.byref(mine_loads), sin_cos)
        mine = [[u32(v) if i in (15, 20, 26) else v for i, v in enumerate(mine_values)],
                [u32(v) if i in (1, 2, 3) else v for i, v in enumerate(mine_extra)],
                [list(mine_particles[16 * i:16 * i + 16]) for i in range(70)], list(mine_rig),
                [u32(v) if i == 0 else v for i, v in enumerate(mine_camera)],
                [u32(v) if i in (0, 12) else v for i, v in enumerate(mine_more)]]
        # The particles' trails are halfwords.
        mine[2] = [[(w + 32768) % 65536 - 32768 if 6 <= j <= 8 else w for j, w in enumerate(p)] for p in mine[2]]
        if mine != expected or count != read[0] or mine_built.value != built[0] or mine_loads.value != loads[0]:
            report = []
            for n, (a, b) in enumerate(zip(mine, expected)):
                if a != b:
                    if n == 2:
                        report.append((n, next((i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y)))
                    else:
                        report.append((n, [(i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]))
            raise AssertionError((case, scene, report, count, read[0], mine_built.value, built[0]))
        counts[scene] += 1
        counts['built'] += built[0]
        counts['readings'] += read[0]
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 3,000 setups of the credits' scenes 0 to 14, 200 each, with the rig, the camera "
          f"({counts['built']:,} builds), the models and 70 particles ({counts['readings']:,} timer readings)")


OPENING, START_TASK, TITLE = 0x020C4718, 0x02010AAC, 0x02330000
OPENING_MORE = ((0x10, 'i'), (0x14, 'i'), (0x18, 'i'), (0x185C, 'I'), ('view', 0x160), (0x91A, 'H'), (0x55C, 'i'),
                ('title', 8), ('title', 0x14), ('title', 0x18), ('title', 36), ('title', 0x26),
                (0x594, 'i'), (0x598, 'i'), (0x59C, 'i'))
TITLE_KINDS = {8: 'I', 0x14: 'i', 0x18: 'i', 36: 'H', 0x26: 'B'}


def compare_credits_opening(arm, call, native):
    """020C4718: the opening of the credits' scene, from the ship's approach to the title."""
    rng = Random(0x20C4718)
    setups = set(unpack('<15I', arm.mem_read(SCENE_SETUPS, 60)))
    ticks, read, started, tasks = [], [0], [], []

    def init_tick(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def read_timer(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, ticks[min(read[0], len(ticks) - 1)])
        read[0] += 1
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def setup(uc, pc, size, user):
        if pc in setups:
            started.append(pc)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def task(uc, pc, size, user):
        tasks.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, init_tick, begin=INIT_TICK, end=INIT_TICK),
             arm.hook_add(UC_HOOK_CODE, read_timer, begin=TIMER, end=TIMER),
             arm.hook_add(UC_HOOK_CODE, setup, begin=min(setups), end=max(setups)),
             arm.hook_add(UC_HOOK_CODE, task, begin=START_TASK, end=START_TASK)]
    arm.ctl_flush_tb()
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    arctangent = (c.c_int16 * 129)(*unpack('<129h', arm.mem_read(ARCTANGENT, 258)))
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    arm.mem_write(WORK + 0x558, pack('<I', TITLE))
    arm.mem_write(0x020E0CA4, pack('<I', WORK))
    counts = Counter()

    def coordinate(size=19):
        return rng.randrange(-(1 << size), 1 << size)

    def where(offset, kind):
        if offset == 'view':
            return VIEW + kind, 'i'
        if offset == 'title':
            return TITLE + kind, TITLE_KINDS[kind]
        return WORK + offset, kind

    state = None
    for case in range(8000):
        if state is None or rng.random() < 0.05:
            kinds = [rng.choice((1, 1, 1, 2, -1)) for _ in range(64)]
            points = [[coordinate() for _ in range(3)] for _ in range(64)]
            path = [w for kind, point in zip(kinds, points) for w in (kind, *point)]
            arm.mem_write(PATH, pack('<256i', *path))
            native_path = (c.c_int * 256)(*path)
            at = rng.randrange(40)
            target = points[at]
            anchor = [t + coordinate(17) for t in target]
            eye = [coordinate(20) for _ in range(3)]
            state = [rng.randrange(1 << 16) for _ in range(5)] + [rng.randrange(-1, 2), rng.randrange(-1, 2),
                     rng.randrange(0, 51), rng.choice((0, rng.randrange(1, 9000))), *anchor, *target,
                     rng.choice((0x62, 0x6A, 0x60, 0x22, rng.randrange(256))), rng.randrange(20000), 1, rng.randrange(3),
                     rng.randrange(2), at, 0, 0, 0, 0, 0, rng.randrange(1 << 16), 0, *eye, *(coordinate() for _ in range(3)),
                     0, 0, rng.randrange(1 << 16), rng.randrange(1 << 16), 14, 0]
            distance = rng.choice((rng.randrange(0, 98304), rng.randrange(98304, 335872), rng.randrange(335872, 1 << 20)))
            flight = [e + d for e, d in zip(eye, (distance, 0, 0))]
            more = [rng.choice((rng.randrange(0, 200), 4096)), 4096, 4096, rng.choice((1, 1, 2, 2, 3, 4, 0)),
                    rng.choice((rng.randrange(-200, 400), 8350)), rng.choice((1, 2, 0, 3)), rng.randrange(1 << 16),
                    0, 0, 0, 0, rng.randrange(256), *flight]
            particles = [[*(coordinate(17) for _ in range(6)), 0, 0, 0, rng.randrange(1 << 18), rng.randrange(1 << 12),
                          rng.choice((0, 1, 3)), 5, rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(64)]
                         for _ in range(70)]
        values, extra = list(state), list(more)
        if values[19] not in (0, 1):
            values[19] = rng.randrange(2)
        ticks[:] = [rng.randrange(1 << 16) for _ in range(71)]
        for (offset, kind), value in zip(SCENE_LAYOUT, values):
            if offset == 'view':
                arm.mem_write(VIEW + kind, bytes([value & 0xFF]))
            elif kind == 'path':
                arm.mem_write(WORK + offset, pack('<I', PATH + 16 * value))
            else:
                arm.mem_write(WORK + offset, pack('<' + kind, value))
        for (offset, kind), value in zip(OPENING_MORE, extra):
            address, size = where(offset, kind)
            arm.mem_write(address, pack('<' + size, value))
        for i, p in enumerate(particles):
            for (offset, kind), value in zip(PARTICLE, p):
                arm.mem_write(PARTICLES + 52 * i + offset, pack('<' + kind, value))
        read[0] = 0
        started.clear()
        tasks.clear()
        call(OPENING, WORK, count=20000000)
        expected = []
        for offset, kind in SCENE_LAYOUT:
            if offset == 'view':
                expected.append(arm.mem_read(VIEW + kind, 1)[0])
            elif kind == 'path':
                expected.append((unpack('<I', arm.mem_read(WORK + offset, 4))[0] - PATH) // 16)
            else:
                expected.append(unpack('<' + kind, arm.mem_read(WORK + offset, SIZES[kind]))[0])
        expected_more = []
        for offset, kind in OPENING_MORE:
            address, size = where(offset, kind)
            expected_more.append(unpack('<' + size, arm.mem_read(address, SIZES[size]))[0])
        expected_particles = [[unpack('<' + kind, arm.mem_read(PARTICLES + 52 * i + offset, SIZES[kind]))[0]
                               for offset, kind in PARTICLE] for i in range(70)]
        mine = (c.c_int * 40)(*values)
        mine_more = (c.c_int * 15)(*extra)
        mine_particles = (c.c_int * (70 * 16))(*(w for p in particles for w in p))
        mine_setups, mine_tasks = c.c_int(), c.c_int()
        count = native.creditsOpeningRun(mine, mine_more, mine_particles, native_path, (c.c_uint16 * len(ticks))(*ticks),
                                         len(ticks), c.byref(mine_setups), c.byref(mine_tasks), arctangent, sin_cos)
        u32 = lambda v: v & 0xFFFFFFFF
        mine = [u32(v) if i in (15, 26) else v for i, v in enumerate(mine)]
        mine_more = [u32(v) if i in (3, 7) else v for i, v in enumerate(mine_more)]
        mine_particles = [list(mine_particles[16 * i:16 * i + 16]) for i in range(70)]
        if (mine != expected or mine_more != expected_more or mine_particles != expected_particles or count != read[0]
                or mine_setups.value != len(started) or mine_tasks.value != len(tasks)
                or any(t != (0x020C1C70, WORK) for t in tasks)):
            raise AssertionError((case, extra[3], [(i, a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b],
                                  [(i, a, b) for i, (a, b) in enumerate(zip(mine_more, expected_more)) if a != b],
                                  next(((i, a, b) for i, (a, b) in enumerate(zip(mine_particles, expected_particles)) if a != b), None),
                                  count, read[0], mine_setups.value, len(started), mine_tasks.value, tasks))
        counts[f'phase {extra[3]}'] += 1
        counts['shrunk'] += extra[3] in (1, 2) and expected_more[3] == 3
        counts['closer'] += extra[3] == 1 and expected_more[3] == 2
        counts['tasks'] += len(tasks)
        state, more, particles = expected, expected_more, expected_particles
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 8,000 frames of the credits' opening (phases 0 to 4: "
          + ', '.join(f"{counts[f'phase {n}']:,}" for n in range(5))
          + f"): {counts['closer']:,} arrivals, {counts['shrunk']:,} ships shrunk away, {counts['tasks']:,} tasks started")


DRAW_PARTICLES = 0x020C2984


def compare_credits_draw(arm, call, native):
    """020C2984: the credits' particles drawn straight into the geometry engine."""
    from unicorn import UC_HOOK_MEM_WRITE
    rng = Random(0x20C2984)
    writes = []
    hook = arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, address, size, value, user:
                        writes.append((address, value & 0xFFFFFFFF)), begin=0x04000400, end=0x040006FF)
    out = (c.c_uint32 * 4000)()
    total = 0
    for case in range(300):
        particles = [[rng.choice((rng.randrange(-(1 << 20), 1 << 20), rng.randrange(-(1 << 31), 1 << 31)))
                      for _ in range(3)] + [rng.randrange(-32768, 32768) for _ in range(3)] for _ in range(70)]
        for i, (x, y, z, a, b, d) in enumerate(particles):
            arm.mem_write(PARTICLES + 52 * i + 12, pack('<3i3h', x, y, z, a, b, d))
        writes.clear()
        call(DRAW_PARTICLES, WORK, count=1000000)
        expected = [list(unpack('<3i3h', arm.mem_read(PARTICLES + 52 * i + 12, 18))) for i in range(70)]
        mine = (c.c_int * 420)(*(w for p in particles for w in p))
        count = native.creditsDrawRun(mine, out, 2000)
        native_writes = [(out[2 * i], out[2 * i + 1]) for i in range(min(count, 2000))]
        mine_particles = [list(mine[6 * i:6 * i + 6]) for i in range(70)]
        if mine_particles != expected or native_writes != writes:
            first = next((i for i, (a, b) in enumerate(zip(native_writes, writes)) if a != b), None)
            raise AssertionError((case, len(native_writes), len(writes), first,
                                  [(hex(a), hex(b)) for a, b in native_writes[first:first + 3]] if first is not None else None,
                                  [(hex(a), hex(b)) for a, b in writes[first:first + 3]] if first is not None else None))
        total += len(writes)
    arm.hook_del(hook)
    print(f"Matched 300 drawings of the credits' 70 particles: {total:,} writes to the geometry engine, every trail cleared")
