"""Overlay 7: the team list of Seq_TeamSelMB, the sprite callback at 020D40DC."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

LIST, SPRITE, POOL, PEN = 0x02300000, 0x02301000, 0x02302000, 0x02089BD4
FRAME, SOUND, ICON = 0x020D40DC, 0x0202752C, 0x020D0848
# The list's halfwords, in the probe's order, then +4, +6, +28 and +40 after the pointers.
FIELDS = (0, 2, 20, 22, 24, 26, 32, 34, 36, 38, 44, 46)
EXTRA = (4, 6, 28, 40)
BRIGHTNESS = 0x02089C10 + 0x80
# The page switch: the two buttons, the fades and the start.
SWITCH = (0x020D4498, 0x020D440C, 0x020D4524, 0x020D45EC, 0x020D46BC)
BUILD = {0x020D49D4: 210, 0x020D4A80: 211, 0x020D4B6C: 212, 0x020D46F4: 213, 0x0201C868: 220}


def write_list(arm, values):
    for offset, value in zip(FIELDS, values):
        arm.mem_write(LIST + offset, pack('<h', value))
    arm.mem_write(LIST + 0x3C, pack('<7I', *(POOL + 64 * e for e in values[12:19])))
    arm.mem_write(LIST + 0x58, pack('<I', POOL + 64 * values[19]))
    arm.mem_write(LIST + 0x468, pack('<I', values[20] & 0xFFFFFFFF))
    for offset, value in zip(EXTRA, values[21:25]):
        arm.mem_write(LIST + offset, pack('<h', value))
    arm.mem_write(LIST + 0x34, pack('<i', values[25]))


def read_list(arm):
    values = [unpack('<h', arm.mem_read(LIST + offset, 2))[0] for offset in FIELDS]
    values += [(p - POOL) // 64 for p in unpack('<7I', arm.mem_read(LIST + 0x3C, 28))]
    values += [(unpack('<I', arm.mem_read(LIST + 0x58, 4))[0] - POOL) // 64,
               unpack('<i', arm.mem_read(LIST + 0x468, 4))[0]]
    values += [unpack('<h', arm.mem_read(LIST + offset, 2))[0] for offset in EXTRA]
    return values + [unpack('<i', arm.mem_read(LIST + 0x34, 4))[0]]


def random_list(rng):
    values = [rng.choice((0, 1, 2, 3, 8, 9, 64, 128, 192, 0x100, 0x200, rng.randrange(-0x8000, 0x8000))),
              rng.choice((0, 0, 1, 2, 3, -1))]
    values += [rng.randrange(-0x8000, 0x8000) for _ in range(2)]
    values += [rng.randrange(7), rng.randrange(-8, 8)]
    values += [rng.randrange(-0x8000, 0x8000) for _ in range(2)]
    values += [rng.randrange(7), rng.randrange(-8, 8), rng.randrange(-8, 8), rng.randrange(-8, 8)]
    entries = list(range(7))
    rng.shuffle(entries)
    values += entries + [rng.randrange(7), rng.randrange(-(1 << 31), 1 << 31)]
    values += [rng.choice((0, 1, rng.randrange(-0x8000, 0x8000))) for _ in range(4)]
    return values + [rng.choice((0, 0x01000000, rng.randrange(-(1 << 31), 1 << 31)))]
PLACES = ((24, 25), (64, 25), (104, 44), (144, 44), (184, 44), (224, 44), (72, 44))


def compare_team_list(arm, call, native):
    rng = Random(0x20D40DC)
    events = []

    def hook(uc, pc, size, user):
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        else:
            sp = uc.reg_read(UC_ARM_REG_SP)
            events.extend([200] + [unpack('<i', pack('<I', uc.reg_read(r)))[0]
                                   for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)])
            assert unpack('<H', uc.mem_read(sp, 2))[0] == 11
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def build(uc, pc, size, user):
        code = BUILD[pc]
        if code == 220:
            assert uc.reg_read(UC_ARM_REG_R0) == 0x02100000 + 0x11B94 and uc.reg_read(UC_ARM_REG_R1) == 8
            events.append(220)
        else:
            register = UC_ARM_REG_R1 if code == 210 else UC_ARM_REG_R0
            events.extend([code, unpack('<i', pack('<I', uc.reg_read(register)))[0]])
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at) for at in (SOUND, ICON)]
    hooks += [arm.hook_add(UC_HOOK_CODE, build, begin=at, end=at) for at in BUILD]
    work_pointer = bytes(arm.mem_read(0x020EE2E8, 4))
    arm.mem_write(0x020EE2E8, pack('<I', 0x02100000))
    arm.ctl_flush_tb()
    kept_pen, kept_brightness = bytes(arm.mem_read(PEN, 44)), bytes(arm.mem_read(BRIGHTNESS, 2))
    counts, out = Counter(), (c.c_int * 64)()
    for case in range(30000):
        values = random_list(rng)
        entries = values[12:19]
        sprite = [rng.randrange(1 << 31), rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-(1 << 31), 1 << 31),
                  rng.randrange(-(1 << 31), 1 << 31), rng.randrange(1, 1 << 31), rng.randrange(8)]
        pool = bytearray(rng.randrange(256) for _ in range(7 * 64))
        for i in range(7):
            pool[64 * i + 28:64 * i + 30] = pack('<H', rng.randrange(8))
        flags = rng.choice((0, 4, 8, 12, rng.randrange(1 << 16)))
        if rng.random() < 0.7:  # near a place
            x, y = rng.choice(PLACES)
            x, y = x + rng.randrange(-18, 19), y + rng.randrange(-18, 19)
        else:
            x, y = rng.randrange(-40, 300), rng.randrange(-40, 230)
        write_list(arm, values)
        arm.mem_write(SPRITE + 4, pack('<I', sprite[0]))
        arm.mem_write(SPRITE + 0x10, pack('<3i', *sprite[1:4]))
        arm.mem_write(SPRITE + 0x30, pack('<iI', sprite[4], LIST))
        arm.mem_write(SPRITE + 66, pack('<H', sprite[5]))
        arm.mem_write(POOL, bytes(pool))
        arm.mem_write(PEN + 2, pack('<H', flags))
        arm.mem_write(PEN + 40, pack('<hh', x, y))
        events.clear()
        call(FRAME, 0, SPRITE)
        expected = read_list(arm)
        expected_sprite = [unpack('<i', arm.mem_read(SPRITE + 4, 4))[0], *unpack('<3i', arm.mem_read(SPRITE + 0x10, 12)),
                           unpack('<i', arm.mem_read(SPRITE + 0x30, 4))[0], unpack('<H', arm.mem_read(SPRITE + 66, 2))[0]]
        expected_pool = bytes(arm.mem_read(POOL, 7 * 64))
        state, sprite_state = (c.c_int * 26)(*values), (c.c_int * 6)(*sprite)
        sprite_state[0] = unpack('<i', pack('<I', sprite[0]))[0]
        mine_pool = (c.c_uint8 * (7 * 64))(*pool)
        count = native.teamListRun(state, sprite_state, flags, x, y, mine_pool, out)
        mine_sprite = list(sprite_state)
        mine_sprite[0] = unpack('<i', pack('<I', mine_sprite[0] & 0xFFFFFFFF))[0]
        if (list(state) != expected or mine_sprite != expected_sprite or bytes(mine_pool) != expected_pool
                or list(out[:count]) != events):
            raise AssertionError((case, values, sprite, flags, x, y, list(state), expected, mine_sprite,
                                  expected_sprite, list(out[:count]), events, bytes(mine_pool) == expected_pool))
        picked, over = values[0] & 1, values[0] & 2
        if not values[0] & 0x700 and values[1] != 2:
            counts['frames'] += 1
            counts['taps'] += expected[0] & 1 and not values[0] & 1
            counts['swaps'] += expected_pool != bytes(pool)
            counts['drags'] += picked and not flags & 8 and bool(expected[0] & 2)
        counts['icons'] += 200 in events
        counts['handed'] += values[1] == 2 and not values[0] & 0x700
    switches = Counter()
    brightness = (c.c_int * 1)()
    for case in range(20000):
        values = random_list(rng)
        operation = rng.randrange(5)
        if operation < 2 and rng.random() < 0.3:
            values[1] = 2
        toggle = [rng.randrange(1 << 31), rng.choice((18, 19, 20, 255, rng.randrange(256))), rng.randrange(2)]
        shade = rng.randrange(1 << 16)
        write_list(arm, values)
        arm.mem_write(SPRITE + 4, pack('<I', toggle[0]))
        arm.mem_write(SPRITE + 0x34, pack('<I', LIST))
        arm.mem_write(SPRITE + 0x48, bytes(toggle[1:]))
        arm.mem_write(BRIGHTNESS, pack('<H', shade))
        events.clear()
        call(SWITCH[operation], 0, SPRITE)
        expected = read_list(arm)
        expected_toggle = [unpack('<i', arm.mem_read(SPRITE + 4, 4))[0], *arm.mem_read(SPRITE + 0x48, 2)]
        expected_shade = unpack('<H', arm.mem_read(BRIGHTNESS, 2))[0]
        state, mine_toggle = (c.c_int * 26)(*values), (c.c_int * 3)(*toggle)
        brightness[0] = shade
        count = native.teamSwitchRun(state, mine_toggle, operation, brightness, out)
        if (list(state) != expected or list(mine_toggle) != expected_toggle or brightness[0] != expected_shade
                or list(out[:count]) != events):
            raise AssertionError((case, operation, values, toggle, shade, list(state), expected, list(mine_toggle),
                                  expected_toggle, brightness[0], expected_shade, list(out[:count]), events))
        switches[operation] += 1
        switches['pages'] += 210 in events
        switches['handed'] += expected_toggle[0] == 0x020D4524 and toggle[0] != 0x020D4524
        switches['windows'] += 220 in events
        switches['lit'] += any(e == 211 and n in (2, 3) for e, n in zip(events, events[1:]))
    for handle in hooks:
        arm.hook_del(handle)
    arm.mem_write(0x020EE2E8, work_pointer)
    arm.mem_write(BRIGHTNESS, kept_brightness)
    arm.mem_write(PEN, kept_pen)
    arm.ctl_flush_tb()
    print(f"Matched {counts['frames']:,} frames of the team list of Seq_TeamSelMB: {counts['taps']:,} places picked, "
          f"{counts['drags']:,} drags over another place, {counts['swaps']:,} swaps, {counts['icons']:,} icons "
          f"redrawn and {counts['handed']:,} hand-overs to the second page")
    print(f"Matched {sum(switches[n] for n in range(5)):,} frames of its page switch: {switches[0] + switches[1]:,} of the "
          f"buttons ({switches['lit']:,} lighting, {switches['handed']:,} starting the switch), {switches[2]:,} of the "
          f"fade out ({switches['pages']:,} building a page), {switches[3]:,} of the fade in ({switches['windows']:,} "
          f"opening a window) and {switches[4]:,} starts")
