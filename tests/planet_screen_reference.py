"""Overlay 1: the animated screen of Seq_SelPlanet, one function at a time."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

OBJECT, SPRITES = 0x02200000, 0x02210000
KEYS, PRESSED, POSITION, HELD, FLAG = 0x020845FC, 0x0201101C, 0x02010F74, 0x02011058, 0x02017344
ARCTANGENT, SIN_COS = 0x02073580, 0x0206F47C
SOUND, POP, PLAN, CLOSE, RESET = 0x0202752C, 0x02010A88, 0x020BA258, 0x020B38E0, 0x020B3B54
EVENTS = {POP: 100, PLAN: 101, CLOSE: 102, RESET: 103, 0x020B35F8: 104, 0x020B3408: 105, 0x020B3F30: 107,
          0x020BDE90: 110, 0x020B387C: 116, 0x020B3EA8: 117, 0x020B39BC: 118, 0x020B36F0: 119,
          0x020B3E0C: 120}
PROJECT = 0x0202EC4C
STATES = {14: 0x020B8ED4, 15: 0x020B8E34, 16: 0x020B8E1C, 17: 0x020B8D84, 18: 0x020B8CA0, 19: 0x020B919C,
          20: 0x020B9174, 21: 0x020B8AC0, 22: 0x020B8A0C, 23: 0x020B89C8, 24: 0x020B89B0, 25: 0x020B8998,
          26: 0x020B8960, 27: 0x020B893C, 28: 0x020B863C, 29: 0x020B843C, 30: 0x020B825C, 31: 0x020B8054,
          32: 0x020B7F18, 33: 0x020B7D98, 34: 0x020B7D88, 35: 0x020B7D28, 36: 0x020B7BB8, 37: 0x020B7B78,
          38: 0x020B7A34, 39: 0x020B7980, 40: 0x020B7954, 41: 0x020B7904, 42: 0x020B769C, 43: 0x020B7628,
          44: 0x020B7450, 45: 0x020B741C, 46: 0x020B72D4, 47: 0x020B70B0, 48: 0x020B7014, 49: 0x020B6E14,
          50: 0x020B68D4, 51: 0x020B62AC, 52: 0x020B6C48, 53: 0x020B6AA4, 54: 0x020B66C0, 55: 0x020B64AC,
          56: 0x020B60E0, 57: 0x020B5F3C}
STATE_NUMBER = {14: 2, 15: 3, 16: 4, 17: 5, 18: 6, 19: 0, 20: 1, 21: 7, 22: 8, 23: 9, 24: 10, 25: 11, 26: 12, 27: 13,
                28: 14, 29: 15, 30: 16, 31: 17, 32: 18, 33: 19, 34: 20, 35: 21, 36: 22, 37: 23, 38: 24, 39: 25,
                40: 26, 41: 27, 42: 28, 43: 29, 44: 30, 45: 31, 46: 32, 47: 33, 48: 34, 49: 35, 50: 36, 51: 37,
                52: 38, 53: 39, 54: 40, 55: 41, 56: 42, 57: 43}
EVENT = 0x0201715C
PLANET_OBJECT = 0x020D8F0C
FADE, RESOURCES = 0x0202EF04, 0x02230000
RANDOM, ALIGN, TEXT_COLOR, STOP = 0x02007A88, 0x020B5968, 0x020B46BC, 0x0202751C
MODELS, MODEL = 0x998, 252
BRIGHTNESS, OTHER_BRIGHTNESS = 0x02084798 + 0x60, 0x02084798 + 0x30
PLACE, SLIDE, QUESTION, TURN, SPIN = 0x020B5C6C, 0x020B92F4, 0x020B97C4, 0x020BAD8C, 0x020BAB04
ZOOM, BLINK, TURN_WITH, MOONS = 0x020BB224, 0x020BDCB4, 0x020BA9F8, 0x020BAA7C
PLACE_TAP, PLANET_TAP, PLAN_FLIGHT, FLY = 0x020BA8D0, 0x020BBB00, 0x020BA264, 0x020B9CDC
PATH, POINTS = 0x47C, 65
PANEL = 0x020BB520
ENGINES = (0x020847FC, 0x02084A1C)
SPRITE_COUNT, FIELDS, SPRITE_VALUES, BODY_VALUES, BODY_COUNT = 40, 75, 3, 18, 15
EXTRA_MODELS = (0, 1, 2, 3, 14)
PLACE_FLAGS = [(172, 238, 0xFFFF), (0, 0xFFFF, 0xFFFF), (0, 0xFFFF, 0xFFFF), (182, 184, 184), (194, 200, 200),
               (230, 0xFFFF, 0xFFFF), (228, 0xFFFF, 0xFFFF)]
STORY_FLAGS = (172, 238, 182, 184, 194, 200, 206, 230, 228, 196, 229, 617)
VIEWS, VIEW = 0x998 + 0x3FA, 252
# The fields of the probe: offset in the object, size and signedness.
LAYOUT = [(0x1F96, 'H'), (0x1F94, 'H'), (0x1F98, 'H'), (0x1F9A, 'H'), (0x1F9C, 'H'), (0x1F9E, 'H'),
          (0x1FB4, 'H'), (0x1FB6, 'H'), (0x1FAE, 'H'), (0x1FB0, 'H'), (0x1FC3, 'B'), (0x1F74, 'i'),
          (0x1F78, 'i'), (0x1F6C, 'i'), (0x1F50, 'i'), (0x1FA8, 'H'), (0x1FAC, 'H'), (0x1F68, 'i'),
          (0x0AA0, 'H'), (0x1EA0, 'i'), (0x1EA4, 'i'), (0x1EA8, 'i'), (0x1EAC, 'i'),
          (0x1FA4, 'H'), (0x1FC5, 'B'), (0x1FC6, 'B'), (0x74, 'i'), (0x78, 'i'), (0x7C, 'i'), (0x80, 'i'),
          (0x84, 'i'), (0x88, 'i'), (0xAA4, 'i'), (0xAA8, 'i'), (0xAAC, 'i'), (0xC8C, 'i'), (0x1FC2, 'B'),
          (0x1FB8, 'H'), (0x1FBA, 'H'), (0x1F7C, 'i'), (0x1F80, 'i'), (0x1F5C, 'i'), (0x1F60, 'i'), (0x1F84, 'i'),
          (0xC98, 'H'), (0x36, 'H'), (0x38, 'H'), (0x3A, 'H'), (0x1F54, 'i'), (0x1FBC, 'H'), (0x1F90, 'H'),
          (0x1F92, 'H'), (0x1FBE, 'H'), (0x1FA0, 'H'), (0x1F30, 'i'), (0x1F34, 'i'), (0x1F38, 'i'), (0x1F3C, 'i'),
          (0x1F40, 'i'), (0x1F44, 'i'), (0x1F48, 'i'), (0x1F4C, 'i'), (0x1F88, 'i'), (0x1F8C, 'H'), (0x1F8E, 'H'),
          (0x1B60, 'i'), (0x1B7C, 'i'), (0x1FA2, 'H'), (0x1FA6, 'H'), (0x1FAA, 'H'), (0x1F70, 'i'), (0x1FC0, 'B'), (0x1FC1, 'B')]
BODIES, BODY = 0x13C, 64


def body_address(i):
    """The ten bodies of the system, then the ship and the three markers."""
    if i < 10:
        return OBJECT + BODIES + BODY * i
    if i == 14:
        return OBJECT + 0x1EF0
    return OBJECT + (0x1EB0 if i == 10 else 0x3BC + BODY * (i - 11))


def write_state(arm, values):
    masks = {'H': 0xFFFF, 'B': 0xFF}
    for (offset, kind), value in zip(LAYOUT, values):
        arm.mem_write(OBJECT + offset, pack('<' + kind, value & masks[kind] if kind in masks else value))
    arm.mem_write(OTHER_BRIGHTNESS, pack('<i', values[len(LAYOUT)]))
    arm.mem_write(BRIGHTNESS, pack('<i', values[len(LAYOUT) + 1]))
    for i in range(SPRITE_COUNT):
        arm.mem_write(OBJECT + 0x1CBC + 4 * i, pack('<I', SPRITES + 0x40 * i))
        x, y, attributes = values[FIELDS + SPRITE_VALUES * i:FIELDS + SPRITE_VALUES * (i + 1)]
        arm.mem_write(SPRITES + 0x40 * i + 0x14, pack('<ii', x, y))
        arm.mem_write(SPRITES + 0x40 * i + 0x26, bytes([attributes]))
    base = FIELDS + SPRITE_VALUES * SPRITE_COUNT
    for i in range(BODY_COUNT):
        b = values[base + BODY_VALUES * i:base + BODY_VALUES * (i + 1)]
        parent = body_address(b[6]) if b[6] >= 0 else 0
        arm.mem_write(body_address(i), pack('<6iIii', *b[:6], parent, b[7], b[14]))
        arm.mem_write(body_address(i) + 0x24, pack('<3i', b[17], b[15], b[16]))
        arm.mem_write(body_address(i) + 0x30, pack('<5Hxxi', *(v & 0xFFFF for v in b[8:13]), b[13]))
    base += BODY_COUNT * BODY_VALUES
    for k in range(10):
        arm.mem_write(OBJECT + VIEWS + VIEW * k, pack('<3H', *(v & 0xFFFF for v in values[base + 9 * k:base + 9 * k + 3])))
        arm.mem_write(OBJECT + 0x998 + 0x430 + VIEW * k, pack('<3i', *values[base + 9 * k + 3:base + 9 * k + 6]))
        arm.mem_write(OBJECT + 0x998 + 0x400 + VIEW * k, pack('<3i', *values[base + 9 * k + 6:base + 9 * k + 9]))
    base += 90
    for k in range(POINTS):
        x, y, z, distance, heading = values[base + 5 * k:base + 5 * k + 5]
        arm.mem_write(OBJECT + PATH + 20 * k, pack('<4iHxx', x, y, z, distance, heading & 0xFFFF))
    base += 5 * POINTS
    for e, engine in enumerate(ENGINES):
        for i in range(4):
            mode, x, y, dirty = values[base + 16 * e + 4 * i:base + 16 * e + 4 * i + 4]
            arm.mem_write(engine + 0x3C * i, pack('<i', mode))
            arm.mem_write(engine + 0xF0 + 8 * i, pack('<ii', x, y))
            arm.mem_write(engine + 0x124 + 0x2C * i, pack('<I', dirty))
    base += 32
    for k, record in enumerate(EXTRA_MODELS):
        mode, tilt, spin, roll, *rest = values[base + 10 * k:base + 10 * k + 10]
        at = OBJECT + MODELS + MODEL * record
        arm.mem_write(at, pack('<i', mode))
        arm.mem_write(at + 0xA, pack('<3H', tilt & 0xFFFF, spin & 0xFFFF, roll & 0xFFFF))
        arm.mem_write(at + 0x10, pack('<3i', *rest[:3]))
        arm.mem_write(at + 0x40, pack('<3i', *rest[3:]))


def read_state(arm):
    sizes = {'H': 2, 'B': 1, 'i': 4}
    values = [unpack('<' + kind, arm.mem_read(OBJECT + offset, sizes[kind]))[0] for offset, kind in LAYOUT]
    values.append(unpack('<i', arm.mem_read(OTHER_BRIGHTNESS, 4))[0])
    values.append(unpack('<i', arm.mem_read(BRIGHTNESS, 4))[0])
    for i in range(SPRITE_COUNT):
        values += list(unpack('<ii', arm.mem_read(SPRITES + 0x40 * i + 0x14, 8)))
        values.append(arm.mem_read(SPRITES + 0x40 * i + 0x26, 1)[0])
    for i in range(BODY_COUNT):
        b = list(unpack('<6iIi', arm.mem_read(body_address(i), 32)))
        parent = (b[6] - body_address(0)) // BODY if b[6] else -1
        values += b[:6] + [parent, b[7]] + list(unpack('<5Hxxi', arm.mem_read(body_address(i) + 0x30, 16)))
        values.append(unpack('<i', arm.mem_read(body_address(i) + 0x20, 4))[0])
        values += list(unpack('<ii', arm.mem_read(body_address(i) + 0x28, 8)))
        values.append(unpack('<i', arm.mem_read(body_address(i) + 0x24, 4))[0])
    for k in range(10):
        values += list(unpack('<3H', arm.mem_read(OBJECT + VIEWS + VIEW * k, 6)))
        values += list(unpack('<3i', arm.mem_read(OBJECT + 0x998 + 0x430 + VIEW * k, 12)))
        values += list(unpack('<3i', arm.mem_read(OBJECT + 0x998 + 0x400 + VIEW * k, 12)))
    for k in range(POINTS):
        values += list(unpack('<4iHxx', arm.mem_read(OBJECT + PATH + 20 * k, 20)))
    for engine in ENGINES:
        for i in range(4):
            values += [unpack('<i', arm.mem_read(engine + 0x3C * i, 4))[0]]
            values += list(unpack('<ii', arm.mem_read(engine + 0xF0 + 8 * i, 8)))
            values += [unpack('<I', arm.mem_read(engine + 0x124 + 0x2C * i, 4))[0]]
    for record in EXTRA_MODELS:
        at = OBJECT + MODELS + MODEL * record
        values += [unpack('<i', arm.mem_read(at, 4))[0]] + list(unpack('<3H', arm.mem_read(at + 0xA, 6)))
        values += list(unpack('<3i', arm.mem_read(at + 0x10, 12))) + list(unpack('<3i', arm.mem_read(at + 0x40, 12)))
    return values


def random_state(rng):
    near = lambda: rng.randrange(-(1 << 24), 1 << 24)
    values = [rng.choice((2, 3, 6, 7)), rng.randrange(100), rng.randrange(10), rng.randrange(10),
              rng.randrange(3), rng.randrange(3), rng.choice((0, 1, 2, 31, 32, rng.randrange(1 << 16))),
              rng.choice((0, 32)), rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(256),
              rng.choice((0, 1)), rng.choice((0, 32, 64)), rng.randrange(-5, 5), rng.randrange(-5, 5),
              rng.randrange(7), rng.randrange(300), rng.choice((0, 1, 5)), rng.randrange(1 << 16),
              rng.randrange(-20, 280), rng.randrange(-20, 220), rng.randrange(-20, 280), rng.randrange(-20, 220),
              rng.randrange(7), rng.randrange(3), rng.randrange(2)]
    values += [near() for _ in range(6)] + [rng.choice((1024, rng.randrange(-(1 << 31), 1 << 31))) for _ in range(3)]
    values += [rng.randrange(8), rng.choice((0, 1, 2, 3, 6, rng.randrange(256))), rng.randrange(4), rng.randrange(66),
               rng.choice((0, -(255 << 12), rng.randrange(-(1 << 31), 1 << 31))),
               rng.choice((0, -(255 << 12), rng.randrange(-(1 << 31), 1 << 31))),
               rng.choice((0, 1)), rng.choice((0, 0, 1)), rng.randrange(-5, 5), rng.randrange(1 << 16),
               rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(-3, 3),
               rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16),
               rng.choice((0, 1, 5, rng.randrange(1 << 16))), rng.randrange(1 << 16)]
    values += [rng.choice((rng.randrange(-5000, 1100), 1023, 1024)) for _ in range(3)]
    values += [rng.randrange(-(1 << 31), 1 << 31) for _ in range(3)]
    values += [rng.randrange(-3, 3), rng.choice((0, 1, 0x333, rng.randrange(-5000, 5000))),
               rng.randrange(-(1 << 30), 1 << 30), rng.randrange(1 << 16), rng.choice((0x1500, 0x1554, rng.randrange(1 << 16))),
               rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-(1 << 31), 1 << 31), rng.randrange(1 << 16),
               rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(-1, 3),
               rng.choice((0, 1, 30, 31, 32, rng.randrange(256))), rng.randrange(3), rng.randrange(-17, 17),
               rng.randrange(-17, 17)]
    for i in range(SPRITE_COUNT):
        values += [rng.choice((rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-40, 300) << 16)),
                   rng.choice((rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-40, 220) << 16)),
                   rng.randrange(256)]
    for i in range(BODY_COUNT):
        parent = rng.choice(([] if 11 <= i <= 13 else [-1, -1]) + [j for j in range(10) if j != i])  # markers have planets
        values += [near(), near(), near(), near(), near(), near(), parent,
                   rng.choice((0, rng.randrange(1 << 20), rng.randrange(-(1 << 31), 1 << 31))), rng.randrange(1 << 16),
                   rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16),
                   rng.choice((0, 0, 1, 2, 32, 128, rng.randrange(1 << 16))),
                   rng.choice((0, 21840, 43680, -65536, rng.randrange(-(1 << 31), 1 << 31))),
                   rng.choice((rng.randrange(1 << 16), rng.randrange(-(1 << 31), 1 << 31))),
                   rng.randrange(-20, 280), rng.randrange(-20, 220),
                   rng.choice((0, 40, rng.randrange(-(1 << 31), 1 << 31)))]
    for _ in range(10):
        values += [rng.randrange(1 << 16) for _ in range(3)] + [rng.randrange(-(1 << 31), 1 << 31) for _ in range(3)]
        values += [rng.choice((4096, 65536, rng.randrange(-(1 << 31), 1 << 31))) for _ in range(3)]
    for _ in range(POINTS):
        values += [rng.randrange(-(1 << 31), 1 << 31) for _ in range(4)] + [rng.randrange(1 << 16)]
    for _ in range(8):
        values += [rng.choice((0, 1, 2, 3, 4, 5, rng.randrange(-(1 << 31), 1 << 31))), rng.randrange(-(1 << 31), 1 << 31),
                   rng.randrange(-(1 << 31), 1 << 31), rng.randrange(3)]
    for _ in EXTRA_MODELS:
        values += [rng.randrange(-(1 << 31), 1 << 31)] + [rng.randrange(1 << 16) for _ in range(3)]
        values += [rng.randrange(-(1 << 31), 1 << 31) for _ in range(6)]
    return values


TRAIL, CAMERA, ORBITS = 0x020B9CDC, 0x0208CFBC, 0x020BDE90


def compare_trail(arm, call, native, rng, state, tables):
    """020B9CDC draws the flight's trail straight into the geometry engine."""
    writes = []
    hook = arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, address, size, value, user:
                        writes.append((min(address, 0x04000400) if address < 0x04000440 else address,
                                       value & 0xFFFFFFFF)), begin=0x04000400, end=0x040006FF)
    kept_camera = bytes(arm.mem_read(CAMERA, 48))
    out, total, orbits = (c.c_uint32 * 16384)(), 0, 0
    for case in range(3000):
        values = random_state(rng)
        values[12] = rng.choice((2, 3, 32, 33, 64, 65, rng.randrange(1, 66)))  # the flight's length
        values[38] = rng.choice((0, 1, values[12] - 1, values[12], rng.randrange(65)))  # the progress
        values[37] = rng.randrange(4)
        flying = rng.randrange(3)
        camera = [rng.choice((0, 4096, rng.randrange(-(1 << 31), 1 << 31))) for _ in range(12)]
        write_state(arm, values)
        arm.mem_write(CAMERA, pack('<12i', *camera))
        writes.clear()
        if flying == 2:
            call(ORBITS, OBJECT, count=5000000)
        else:
            call(TRAIL, OBJECT, flying)
        expected = read_state(arm)
        state[:] = values
        count = native.planetTrailRun(state, flying, (c.c_int * 12)(*camera), tables[1], out, 8192)
        mine = [(out[2 * i], out[2 * i + 1]) for i in range(min(count, 8192))]
        orbits += flying == 2
        if mine != writes or list(state) != expected:
            first = next((i for i, (a, b) in enumerate(zip(mine, writes)) if a != b), min(len(mine), len(writes)))
            diff = [(i, a, b) for i, (a, b) in enumerate(zip(state, expected)) if a != b][:6]
            raise AssertionError((case, flying, values[12], values[38], len(mine), len(writes), first,
                                  mine[first:first + 3], writes[first:first + 3], diff))
        total += len(writes)
    arm.hook_del(hook)
    arm.mem_write(CAMERA, kept_camera)
    return 3000 - orbits, orbits, total


def compare_planet_screen(arm, call, native):
    rng = Random(0x20B97C4)
    tables = bytes(arm.mem_read(ARCTANGENT, 258)), bytes(arm.mem_read(SIN_COS, 16384))
    kept, kept_brightness = bytes(arm.mem_read(KEYS, 8)), bytes(arm.mem_read(OTHER_BRIGHTNESS, 0x34))
    kept_engines = bytes(arm.mem_read(ENGINES[0], 0x440))
    kept_object = bytes(arm.mem_read(PLANET_OBJECT, 4))
    arm.mem_write(PLANET_OBJECT, pack('<I', OBJECT))
    pen, events, held, story, random_calls, story_event = [False, 0, 0], [], [False], set(), [0], [0]

    def hook(uc, pc, size, user):
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in EVENTS:
            events.append(EVENTS[pc])
        elif pc == PROJECT:
            x, _, z = unpack('<3i', uc.mem_read(uc.reg_read(UC_ARM_REG_R0), 12))
            uc.mem_write(uc.reg_read(UC_ARM_REG_R1), pack('<i', ((x >> 12) & 0xFF) - 16))
            uc.mem_write(uc.reg_read(UC_ARM_REG_R2), pack('<i', ((z >> 12) & 0xFF) - 16))
            uc.reg_write(UC_ARM_REG_R0, 1)
        elif pc == FADE:
            events.extend([130 + (uc.reg_read(UC_ARM_REG_R0) - RESOURCES) // 0x40, uc.reg_read(UC_ARM_REG_R1)])
        elif pc == RANDOM:
            limit = uc.reg_read(UC_ARM_REG_R0) & 0xFFFF
            uc.reg_write(UC_ARM_REG_R0, (7 * random_calls[0] + 3) % limit)
            random_calls[0] += 1
        elif pc == EVENT:
            uc.reg_write(UC_ARM_REG_R0, story_event[0])
        elif pc == STOP:
            events.extend([150, uc.reg_read(UC_ARM_REG_R1)])
        elif pc == TEXT_COLOR:
            events.extend([141, uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)])
        elif pc == PRESSED:
            uc.reg_write(UC_ARM_REG_R0, int(pen[0]))
        elif pc == POSITION:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), pack('<ii', pen[1], pen[2]))
        elif pc == HELD:
            uc.reg_write(UC_ARM_REG_R0, int(held[0]))
        elif pc == FLAG:
            uc.reg_write(UC_ARM_REG_R0, int(uc.reg_read(UC_ARM_REG_R0) in story))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at)
             for at in (SOUND, PRESSED, POSITION, HELD, FLAG, PROJECT, FADE, RANDOM, TEXT_COLOR, STOP,
                        EVENT)
             + tuple(EVENTS)]
    for i in range(10):  # each body's model points at a resource whose material is itself
        arm.mem_write(RESOURCES + 0x40 * i, bytes(0x40))
        arm.mem_write(OBJECT + MODELS + MODEL * (4 + i) + 0xA0, pack('<I', RESOURCES + 0x40 * i))
    arm.ctl_flush_tb()
    size = FIELDS + SPRITE_VALUES * SPRITE_COUNT + BODY_COUNT * BODY_VALUES + 90 + 5 * POINTS + 32 + 10 * len(EXTRA_MODELS)
    state, out = (c.c_int * size)(), (c.c_int * 64)()
    counts, outcomes, panels, questions, hits, focuses, zooms = Counter(), Counter(), 0, 0, 0, 0, 0
    state_ends = Counter()
    for case in range(40000):
        values = random_state(rng)
        pen[:] = [rng.random() < 0.6, rng.randrange(-10, 270), rng.randrange(-10, 200)]
        if pen[0] and rng.random() < 0.5:
            pen[1:] = rng.choice(((rng.randrange(64, 97), rng.randrange(154, 181)),
                                  (rng.randrange(152, 185), rng.randrange(154, 181))))
        operation = rng.choice((0, 1, 2, 2, 2, 3, 3, 3, 4, 4, 5, 5, 5, 6, 6, 7, 8, 9, 9, 9, 10, 10, 10, 10, 11, 11,
                                12, 12, 13, 13) + tuple(n for n in STATES for _ in range(3)))
        if operation in STATES:
            values[0] = STATE_NUMBER[operation]
        if operation == 19 and rng.random() < 0.5:
            values[16] = rng.choice((0, 1, 2, 0xFFFF))  # the name about to go
        if operation == 19 and pen[0] and rng.random() < 0.4:
            name = FIELDS + SPRITE_VALUES * 10
            values[name:name + 2] = [(pen[1] - rng.randrange(14, 53)) << 16, (pen[2] - rng.randrange(6, 29)) << 16]
            values[16] = rng.randrange(1, 200)
        if operation == 19 and pen[0] and rng.random() < 0.3:
            back = FIELDS + SPRITE_VALUES * 35
            values[back:back + 2] = [(pen[1] - rng.randrange(-2, 43)) << 16, (pen[2] - rng.randrange(-2, 27)) << 16]
        if operation in STATES and rng.random() < 0.5:
            values[1] = rng.choice((0, 1, 2))  # the timer near its end
        if operation in STATES and rng.random() < 0.5:
            values[7] = 0  # nothing sliding
        if operation in (26, 27) and rng.random() < 0.5:
            values[53] = rng.choice((0, 1, 61))  # the landing about to end
        if operation in (28, 32) and rng.random() < 0.5:
            values[53] = rng.choice((59, 60, 61, 149, 150, 151))  # the run-in about to end
        story_event[0] = rng.choice((152, 618, 0))
        if operation in (33, 35, 37, 40) and rng.random() < 0.5:
            values[42] = 0  # no story event pending
        if operation in (36, 38) and rng.random() < 0.6:
            values[60] = rng.choice((0, 408, 409, 410, 449, 6144))  # the ship speed
        if operation == 38 and rng.random() < 0.6:
            values[53] = rng.choice((18, 19, 20, 49, 50, 51))
        if operation in (42, 43, 44) and rng.random() < 0.6:
            values[1], values[8] = rng.choice((0, 1, 2)), rng.choice((0, 1, 2))
        if operation == 47 and rng.random() < 0.6:
            values[53] = rng.choice((25, 26, 30, 31, 40, 41, 43, 44, 59, 60, 110, 111, 150, 151))
        if operation in (52, 53, 54, 55, 56, 57) and rng.random() < 0.6:
            values[53] = rng.choice((19, 20, 21, 29, 30, 31, 59, 60, 61, 99, 100, 101, 129, 130, 131, 149, 150, 151))
        if operation in (52, 53, 54, 55, 56, 57) and rng.random() < 0.6:
            body = FIELDS + SPRITE_VALUES * SPRITE_COUNT + BODY_VALUES * 10 + 17
            values[body] = rng.choice((0, 1, 40, 41, 103, 511, 512))
        if operation in range(48, 58) and rng.random() < 0.6:
            values[4], values[5] = rng.choice((0, 1, 2)), rng.choice((0, 1, 2))
        if operation in (45, 46, 48, 49, 50, 51) and rng.random() < 0.5:
            values[FIELDS - 2] = rng.choice((-16, -15, -1, 0))
        if operation == 41 and rng.random() < 0.6:
            values[61] = rng.choice((0, 819, 820, 2047, 2048))
        if operation in (29, 30) and rng.random() < 0.6:
            values[60] = rng.choice((0, 408, 409, 410, 449, 6144, 20000))  # the ship speed
        extra_story = set()
        if operation == 29 and rng.random() < 0.5:
            values[2] = rng.choice((5, 8))
            extra_story = set(rng.sample((194, 196, 228, 229), rng.randrange(3)))
        if operation in (21, 22, 23, 24, 25):
            values[12] = rng.choice((32, 64, rng.randrange(2, 66)))
            values[38] = rng.choice((rng.randrange(66), max(values[12] - 2, 0), values[12] - 1))  # progress
            if rng.random() < 0.5:
                values[FIELDS - 1] = rng.choice((-16, -15, -1, 0))  # the brightness near an end
        if operation in STATES and rng.random() < 0.5:
            values[8:10] = [rng.randrange(6), rng.randrange(6)]  # near the end of the blinks
        if operation in STATES and rng.random() < 0.3:
            values[3] = values[2]  # the ship is at the focused planet
        if operation in STATES and rng.random() < 0.5:
            values[FIELDS + SPRITE_VALUES * SPRITE_COUNT + BODY_VALUES * values[2] + 12] = 0  # not turning
        if operation == 13:
            argument = rng.randrange(2)
        if operation == 12:
            values[12] = rng.choice((32, 64, rng.randrange(1, 66)))
            argument = rng.randrange(2)
        if operation == 11:
            values[12] = rng.choice((32, 64, rng.randrange(1, 65)))
            values[2], values[3] = rng.sample(range(10), 2)
        if operation == 6 and rng.random() < 0.5:
            values[8:10] = [rng.randrange(6), rng.randrange(6)]  # near the end of the blinks
        if operation == 5 and rng.random() < 0.5:
            values[1] = 0  # the timer is out
        story.clear()
        story.update(f for f in STORY_FLAGS if rng.random() < 0.4)
        story.update(extra_story)
        row = values[23]
        if operation in (3, 14) and not any(f == 0 or f in story for f in PLACE_FLAGS[row] if f != 0xFFFF):
            story.add(PLACE_FLAGS[row][0])  # with no open place the cartridge searches for ever
        held[0] = rng.random() < 0.7
        if held[0] and rng.random() < 0.5:
            values[19] = pen[1] + rng.choice((-30, -11, -10, -9, 0, 9, 10, 11, 30))
        if operation in (9, 14) and pen[0] and rng.random() < 0.6:
            slot = rng.choice((0, 1, 2, 11, 12, 13))
            sprite = FIELDS + SPRITE_VALUES * slot
            values[sprite:sprite + 2] = [(pen[1] - rng.randrange(-3, 52)) << 16, (pen[2] - rng.randrange(-3, 20)) << 16]
        if operation == 10 and pen[0] and rng.random() < 0.6:
            body = FIELDS + SPRITE_VALUES * SPRITE_COUNT + BODY_VALUES * rng.randrange(10)
            values[body + 15:body + 17] = [pen[1] + rng.randrange(-18, 19), pen[2] + rng.randrange(-10, 11)]
        if operation == 10 and pen[0] and rng.random() < 0.3:
            slot = rng.choice((31, 32))
            sprite = FIELDS + SPRITE_VALUES * slot
            values[sprite:sprite + 2] = [(pen[1] + rng.randrange(-40, 40)) << 16, (pen[2] + rng.randrange(-40, 40)) << 16]
        if pen[0] and rng.random() < 0.2:
            sprite = FIELDS + SPRITE_VALUES * 33
            values[sprite:sprite + 2] = [(pen[1] - rng.randrange(0, 50)) << 16, (pen[2] - rng.randrange(0, 26)) << 16]
        pressed = rng.choice((0, 0, 1, 2, 16, 32, 3, 49, rng.randrange(1 << 16)))
        if operation == 2 and rng.random() < 0.3:
            values[3] = values[2]  # the target is the focused body
            if rng.random() < 0.5:
                values[4] = values[5]
        if operation not in (12, 13):
            argument = rng.randrange(10) if operation == 0 else rng.choice((0, 1, 2, 3, 4)) if operation == 1 else 0
        write_state(arm, values)
        arm.mem_write(KEYS + 6, pack('<H', pressed))
        events.clear()
        random_calls[0] = 0
        if operation == 0:
            call(PLACE, body_address(argument))
        elif operation == 1:
            call(SLIDE, OBJECT, argument)
        elif operation == 2:
            call(QUESTION, OBJECT)
        elif operation == 12:
            call(FLY, OBJECT, argument)
        elif operation == 13:
            call(PANEL, OBJECT, argument)
        elif operation in STATES:
            call(STATES[operation], OBJECT)
        else:
            result = call({3: TURN, 4: SPIN, 5: ZOOM, 6: BLINK, 7: TURN_WITH, 8: MOONS, 9: PLACE_TAP,
                           10: PLANET_TAP, 11: PLAN_FLIGHT}[operation], OBJECT)
        expected = read_state(arm)
        state[:] = values
        flags = (c.c_int * 16)(*sorted(story), -1)
        count = native.planetScreenRun(state, operation, argument, int(pen[0]), int(held[0]), pen[1], pen[2],
                                       pressed, flags, tables[0], tables[1], out, story_event[0])
        mine = list(state)
        hit = count < 0
        if hit:
            count = -1 - count
        if operation == 9:
            hits += hit
            if hit != bool(result):
                raise AssertionError((case, 'hit', hit, result))
        if mine != expected or list(out[:count]) != events:
            diff = [(i, a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b][:6]
            raise AssertionError((case, operation, argument, pen, pressed, diff, list(out[:count]), events))
        counts[operation] += 1
        if operation == 2:
            outcomes[expected[0]] += 1
        panels += operation == 5 and expected[FIELDS + SPRITE_VALUES * 19] != values[FIELDS + SPRITE_VALUES * 19]
        if operation in STATES:
            state_ends[STATE_NUMBER[operation], expected[0]] += 1
        focuses += 107 in events
        zooms += operation == 10 and 107 not in events and 1 in events
        questions += operation == 6 and 104 in events
    for handle in hooks:
        arm.hook_del(handle)
    arm.ctl_flush_tb()
    trails, orbit_drawings, trail_writes = compare_trail(arm, call, native, rng, state, tables)
    arm.mem_write(KEYS, kept)
    arm.mem_write(OTHER_BRIGHTNESS, kept_brightness)
    arm.mem_write(ENGINES[0], kept_engines)
    arm.mem_write(PLANET_OBJECT, kept_object)
    arm.ctl_flush_tb()
    print(f"Matched {counts[0]:,} placed bodies, {counts[1]:,} button slides, {counts[2]:,} departure questions "
          f"ending in states {dict(sorted(outcomes.items()))}, {counts[3]:,} turns of a planet, {counts[4]:,} "
          f"of planet 5, {counts[5]:,} frames of the camera closing in ({panels:,} bringing the panel in), "
          f"{counts[6]:,} blinks ({questions:,} opening the question), {counts[7]:,} turns with planet 5 and "
          f"{counts[8]:,} of the moons, {counts[9]:,} taps on the place buttons ({hits:,} hits) and "
          f"{counts[10]:,} on the system ({focuses:,} focusing a planet, {zooms:,} zooming), {counts[11]:,} "
          f"flights planned, {counts[12]:,} frames of flying and {counts[13]:,} of the panel sliding on the planet screen")
    moves = sum(n for (state, end), n in state_ends.items() if state != end)
    print(f"Matched {sum(counts[n] for n in STATES):,} frames of planet states 0 to 43, {moves:,} of them changing state: "
          + ", ".join(f"{state} to {end}: {n:,}" for (state, end), n in sorted(state_ends.items()) if state != end))
    print(f"Matched {trails:,} drawings of the flight's trail and {orbit_drawings:,} of the orbits: "
          f"{trail_writes:,} writes to the geometry engine")
