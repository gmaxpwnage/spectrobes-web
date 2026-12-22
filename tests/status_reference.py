"""Overlay 7 status sprites, including the four-part picture built in RAM."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP)
from team_list_reference import LIST, POOL, SPRITE, write_list
from page_sprites_reference import (KEYS, ALLOCATE, TAG, CLEAR, COPY, HEAP, BUFFER, ICON, SPECIES_TABLE,
                                    ROWS, SPRITE_FIELDS, SIZES)


def compare_status(arm, call, native):
    rng = Random(0x20D13E8)
    callbacks = (0x020D13E8, 0x020D14F0, 0x020D1688, 0x020D173C, 0x020D2128, 0x020D21F0, 0x020D22B4, 0x020D23F8,
                 0x020D1B98, 0x020D1C74)
    calls = (ALLOCATE, TAG, CLEAR, COPY, ICON, 0x02042140, 0x020215E4, 0x020215D0, 0x02040290,
             0x02023714, 0x02020E98, 0x0201FB50, 0x02006424, 0x020420C4, 0x020226C0, 0x02022718)
    events = []
    attributes = [rng.getrandbits(16) for _ in range(ROWS)]
    table = bytearray(80 * ROWS)
    for i, value in enumerate(attributes):
        pack_into('<HH', table, i * 80 + 64, i, i + 1)
        pack_into('<H', table, i * 80 + 78, value)
    bonuses = [rng.choice((-127, -2, -1, 0, 1, 2, 127)) for _ in range(ROWS * 4)]
    for i in range(ROWS):
        pack_into('<4b', table, i * 80 + 70, *bonuses[i * 4:i * 4 + 4])
    arm.mem_write(SPECIES_TABLE, bytes(table))
    attr = (c.c_uint16 * (ROWS * 5))(*attributes, *bonuses)
    layer = 0x02089CF0 + 0x150
    saved = [(a, bytes(arm.mem_read(a, n))) for a, n in ((layer, 4), (KEYS + 10, 2))]
    arm.mem_write(layer, pack('<I', 0x06400000))

    def stub(uc, pc, size, user):
        nonlocal tag, allocated
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                                                   UC_ARM_REG_R3, UC_ARM_REG_SP))
        stack = unpack('<5I', uc.mem_read(sp, 20))
        result = 0
        if pc == ALLOCATE:
            assert a == HEAP
            allocated, result = b, BUFFER
        elif pc == TAG:
            assert a == HEAP and b == BUFFER
            tag = d
            if op != 7:
                events.extend((5, allocated, d))
        elif pc == CLEAR:
            assert a == 0 and b == BUFFER and d == allocated
            if op != 7:
                events.extend((6, b, d, 0))
        elif pc == COPY:
            assert b == BUFFER and d == 26
            events.extend((3, tag, a))
        elif pc == ICON:
            assert stack[0] == 11
            events.extend((4, a, b, d, e))
        elif pc == 0x02042140:
            assert a == 3 and d == 0
            events.extend((6, b, e, 1))
        elif pc == 0x020215E4:
            events.extend((7, a))
        elif pc == 0x020215D0:
            events.extend((8, a, b))
        elif pc == 0x02040290:
            events.append(9)
        elif pc == 0x02023714:
            assert a == 0 and d == b + 1
            result = 0x02280000 + b
        elif pc == 0x02020E98:
            assert (d, e, stack) == (0, 24, (8, 16, 0, 256, 256))
            events.extend((10, a, b - 0x02280000, e, stack[0], stack[1]))
        elif pc == 0x0201FB50:
            events.extend((15, b))
        elif pc == 0x02006424:
            assert a == 7
            events.extend((11, d, b, e, 0))
        elif pc == 0x020420C4:
            assert a == 3
            events.extend((11, b, d, e, 1))
        elif pc == 0x020226C0:
            assert a == 0 and d == 1
            events.extend((13, b, (e - 0x06400000) // 32, 0))
        elif pc == 0x02022718:
            assert a == 0 and d == 1 and e == 12
            events.extend((13, b, stack[0], 1))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in calls]
    arm.ctl_flush_tb()
    try:
        for case in range(5000):
            op = case % len(callbacks)
            callback = callbacks[op]
            tag = allocated = 0
            events.clear()
            values = [0] * 28
            values[0] = rng.choice((0, 1, 8, 16, 32))
            values[12:20] = range(8)
            values[20], values[21], values[27] = SPECIES_TABLE, rng.randrange(3), rng.randrange(2)
            write_list(arm, values)
            arm.mem_write(LIST + 0x46C, pack('<I', values[27]))
            held = rng.choice((0, 256, 512))
            arm.mem_write(KEYS + 10, pack('<H', held))
            pool = bytearray(512)
            for i in range(8):
                pack_into('<HH24xH', pool, 64 * i, rng.choice((0, 100, 101, rng.randrange(1, 402))),
                          rng.getrandbits(16), rng.randrange(3))
            arm.mem_write(POOL, bytes(pool))
            arm.mem_write(SPRITE + 0x34, pack('<I', LIST))
            sprite = [0, 0, 44, -1, 500, 0, 0, rng.choice((0, 100, 101)), rng.randrange(3),
                      0, 0, 7 if op == 0 else rng.randrange(2), 0, BUFFER, 0]
            for (offset, fmt), value in zip(SPRITE_FIELDS, sprite):
                arm.mem_write(SPRITE + offset, pack('<' + fmt, value))
            arm.mem_write(BUFFER, b'\xff' * 50)
            call(callback, 0, SPRITE)
            expected = [unpack('<' + fmt, arm.mem_read(SPRITE + offset, SIZES[fmt]))[0]
                        for offset, fmt in SPRITE_FIELDS]
            if op == 3 or (op == 2 and values[21] and expected[7] != sprite[7]):
                events.extend((12, BUFFER, *unpack('<13H', arm.mem_read(BUFFER, 26))))
            if op >= 8 and arm.mem_read(BUFFER + 2, 2) != b'\xff\xff':
                assert unpack('<H', arm.mem_read(BUFFER, 2))[0] == (8 if op == 9 else 65535)
                events.extend((14, BUFFER, int(op == 9), *unpack('<4b', arm.mem_read(LIST + 56, 4)),
                               *unpack('<24H', arm.mem_read(BUFFER + 2, 48))))
            out = (c.c_int * 128)()
            mine = (c.c_int * 15)(*sprite)
            result = native.pageSpriteRun(callback, mine, (c.c_int * 28)(*values),
                                          (c.c_uint8 * 512).from_buffer_copy(pool), 8, (c.c_int * 256)(),
                                          attr, ROWS, None, None, (c.c_int * 7)(0, 0, 0, 0, held, 0, 0), out)
            assert result == 0 and list(mine) == expected, (case, list(mine), expected)
            assert out[:len(events)] == events and out[len(events)] == -1, (case, events, out[:len(events) + 1])
    finally:
        for a, data in saved:
            arm.mem_write(a, data)
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print('Matched 5,000 status sprite updates including description uploads, symbols, charts and icons')


def compare_status_windows(arm, call, native):
    rng = Random(0x020D251C)
    callbacks = (0x020D251C, 0x020D2604, 0x020D2758, 0x020D2840, 0x020D2974, 0x020D2A60,
                 0x020D2BA4, 0x020D2CD4, 0x020D2DEC, 0x020D2E20, 0x020D2F08, 0x020D2F3C,
                 0x020D3024, 0x020D313C, 0x020D325C, 0x020D3310, 0x020D341C, 0x020D34D0,
                 0x020D35DC, 0x020D3718, 0x020D594C, 0x020D59A4, 0x020D5ACC, 0x020D5B24,
                 0x020D5C90, 0x020D5CDC)
    calls = (ALLOCATE, TAG, 0x02042598, 0x02042140, 0x020215E4, 0x02040290, 0x02006424, 0x020420C4,
             0x020426A4, 0x02023394, 0x02020E98, 0x02007114, 0x02006E20, 0x020215D0,
             0x02020E08, 0x02022718, 0x020226C0)
    events = []
    table = bytearray(80 * ROWS)
    for i in range(ROWS):
        table[80 * i + 68:80 * i + 70] = bytes((rng.randrange(13), rng.randrange(13)))
    arm.mem_write(SPECIES_TABLE, bytes(table))
    native_table = (c.c_uint8 * len(table)).from_buffer_copy(table)
    arm.mem_write(LIST + 0x5C, pack('<256I', *([POOL + 512] * 256)))

    def stub(uc, pc, size, user):
        nonlocal allocated, part
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                                                   UC_ARM_REG_R3, UC_ARM_REG_SP))
        result = 0
        if pc in (ALLOCATE, 0x02007114):
            assert a == HEAP
            allocated, result = b, BUFFER
        elif pc == TAG:
            assert a == HEAP and b == BUFFER
            events.extend((9 if op in (21, 23) else 1, allocated, d))
        elif pc == 0x02006E20:
            assert a == HEAP
            events.extend((10, b))
            result = 6176
        elif pc == 0x020215D0:
            events.extend((8, a, b))
        elif pc == 0x02020E08:
            rows, x, y, width, height = unpack('<5I', uc.mem_read(sp, 20))
            assert (d, e, rows, width, height) == (0, 32, 6, 256, 256)
            events.extend((11, a, b, x, y))
        elif pc == 0x02022718:
            assert a == 0 and d == 1
            events.extend((12, b, e, unpack('<I', uc.mem_read(sp, 4))[0]))
        elif pc == 0x020226C0:
            assert a == 0 and d == 1
            events.extend((13, b, e))
        elif pc == 0x02042598:
            assert a == 0
            events.extend((2, b, d, 0))
        elif pc == 0x02042140:
            assert a == 3 and d == 0
            events.extend((2, b, e, 1))
        elif pc == 0x020215E4:
            events.extend((3, a))
        elif pc == 0x02040290:
            events.append(4)
        elif pc == 0x02006424:
            assert a == 7
            events.extend((5, d, b, e, 0))
        elif pc == 0x020420C4:
            assert a == 3
            events.extend((5, b, d, e, 1))
        elif pc == 0x020426A4:
            events.extend((7, a, d, b))
        elif pc == 0x02023394:
            assert a == 0 and d == 1
            part = b, e + 26
        elif pc == 0x02020E98:
            assert d == 2 and unpack('<5I', uc.mem_read(sp, 20)) == (1, 0, 0, 256, 256)
            if b == part[1]:
                kind, index = 0, part[0]
            elif b >= SPECIES_TABLE:
                kind, index = 1, (b - SPECIES_TABLE - 2) // 80
            else:
                kind, index = 2, (b - POOL - 32) // 64
            events.extend((6, a, kind, index, e))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in calls]
    arm.ctl_flush_tb()
    try:
        for case in range(10400):
            op = case % len(callbacks)
            callback = callbacks[op]
            allocated, part = 0, (0, 0)
            events.clear()
            values = [0] * 28
            values[0] = rng.choice((0, 0, 1, 8, 16))
            values[12:20] = range(8)
            values[20], values[21], values[27] = SPECIES_TABLE, rng.randrange(2), rng.randrange(2)
            values[25] = rng.choice((0, 1 << 24))
            if op >= 20:
                values[0] = rng.getrandbits(15)
                values[26] = rng.randrange(16)
                values[27] = rng.randrange(8)
            write_list(arm, values)
            arm.mem_write(LIST + 48, pack('<h', values[26]))
            arm.mem_write(LIST + 0x46C, pack('<I', values[27]))
            pool = bytearray(576)
            for i in range(9):
                pack_into('<H', pool, 64 * i, rng.choice((0, 100, 101, 200, 223, rng.randrange(1, 402))))
                for off in (2, 4, 8, 12):
                    pack_into('<h', pool, 64 * i + off, rng.choice((-1, 0, 1, 90, 999, 1000, rng.randrange(-500, 1500))))
                pack_into('<BB', pool, 64 * i + 17, rng.randrange(256), rng.randrange(256))
                pack_into('<HH', pool, 64 * i + 28, rng.randrange(3), rng.randrange(3))
            arm.mem_write(POOL, bytes(pool))
            data = bytearray(rng.getrandbits(8) for _ in range(68))
            pack_into('<III', data, 44, BUFFER, LIST, rng.getrandbits(16) << 16 | rng.randrange(3))
            pack_into('<HHBB', data, 60, rng.randrange(3), rng.randrange(3), rng.randrange(2), rng.randrange(2))
            if op == 24:
                pack_into('<H', data, 60, rng.randrange(8))
            arm.mem_write(SPRITE, bytes(data))
            arm.mem_write(BUFFER, b'\xff' * 14)
            call(callback, 0, SPRITE)
            expected = arm.mem_read(SPRITE, 68)
            mine = (c.c_uint8 * 68).from_buffer_copy(data)
            out = (c.c_uint32 * 128)()
            digits = (c.c_uint16 * 7)(*([65535] * 7))
            native_list = (c.c_int * 28)(*values)
            n = native.statusWindowRun(callback, mine, native_list,
                                       (c.c_uint8 * 576).from_buffer_copy(pool), native_table, digits, out)
            assert bytes(mine) == expected, (case, next(i for i in range(68) if mine[i] != expected[i]))
            for i, offset in ((0, 0), (26, 48)):
                assert native_list[i] == unpack('<h', arm.mem_read(LIST + offset, 2))[0], (case, offset)
            assert out[:n] == events, (case, events, out[:n])
            assert bytes(digits) == arm.mem_read(BUFFER, 14), (case, list(digits), unpack('<7H', arm.mem_read(BUFFER, 14)))
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print('Matched 10,400 status and list window updates across 26 callbacks including prompts and icon refreshes')
