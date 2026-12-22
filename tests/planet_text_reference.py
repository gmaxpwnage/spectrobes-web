"""Seq_SelPlanet text layout and sprite replacement, with the text renderer stubbed."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP)


def compare_planet_text(arm, call, native):
    rng = Random(0x20B3408)
    obj, records, row, name, heap = 0x02200000, 0x02210000, 0x02220000, 0x02230000, 0x02240000
    flags, root = 0x02084798, 0x02089AF4
    entries = (0x020B3408, 0x020B35F8, 0x020B36F0, 0x020B387C, 0x020B38E0,
               0x020B39BC, 0x020B3B54, 0x020B3E0C, 0x020B3EA8, 0x020B3F30)
    stubs = (0x0201FBD0, 0x0201E184, 0x0201FB50, 0x02042598, 0x02021C3C, 0x02020E98,
             0x0203B750, 0x0203B770, 0x020425E4, 0x02006424, 0x02023270, 0x0202322C, 0x0201DFE0)
    events = []

    def stub(uc, pc, size, user):
        nonlocal handle, measure
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                                                   UC_ARM_REG_R3, UC_ARM_REG_SP))
        result = 0
        if pc in (0x0201FBD0, 0x0201E184, 0x02023270, 0x0202322C):
            assert a == 0
            handle += 256
            result = handle
        if pc == 0x0201FBD0:
            events.extend((1, b))
        elif pc == 0x0201E184:
            events.extend((2, e))
        elif pc == 0x0201FB50:
            assert a == 0
            events.extend((3, b))
        elif pc == 0x02042598:
            assert a == 0
            events.extend((4, b, d))
        elif pc == 0x02021C3C:
            assert b == 0
            events.extend((5, a))
            result = args[13 + measure]
            measure += 1
        elif pc == 0x02020E98:
            events.extend((6, a, b, d, e, *unpack('<5I', uc.mem_read(sp, 20))))
        elif pc in (0x0203B750, 0x0203B770):
            result = 0x02260000 if pc == 0x0203B750 else 0x02250000
        elif pc == 0x020425E4:
            if b in (0x02260400, 0x02250400):
                events.extend((7, a, int(b == 0x02260400), d))
            else:
                events.extend((8, a, b - 0x06400000, d))
        elif pc == 0x02006424:
            assert a == 7
            events.extend((8, d, b - 0x06400000, e))
        elif pc == 0x02023270:
            assert d == 1
            events.extend((9, b))
            uc.mem_write(result + 22, pack('<HH', args[16], args[17]))
        elif pc == 0x0202322C:
            events.extend((10, b, d))
        elif pc == 0x0201DFE0:
            events.extend((11, e, unpack('<I', uc.mem_read(sp, 4))[0]))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    saved = [(a, bytes(arm.mem_read(a, 4))) for a in (root, flags + 28, flags + 76)]
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in stubs]
    arm.ctl_flush_tb()
    templates = (c.c_uint32 * 256).from_buffer_copy(arm.mem_read(0x020D4A00, 1024))
    arm.mem_write(root, pack('<I', obj))
    arm.mem_write(obj + 0x1CBC, pack('<20I', *(records + i * 76 for i in range(20))))
    arm.mem_write(obj + 0x1E90, pack('<I', name))
    try:
        for case in range(1400):
            op, current = case % 10, case // 10 % 7
            handle, measure = heap, 0
            events.clear()
            places = [rng.choice((-1, -1, 0, 7, 127, -128)) for _ in range(3)]
            args = (c.c_uint32 * 18)(current, rng.randrange(7), rng.randrange(3), rng.getrandbits(32),
                                     rng.getrandbits(32), rng.getrandbits(16), rng.getrandbits(16), *places,
                                     row, name, heap, *(rng.randrange(500) for _ in range(3)),
                                     rng.getrandbits(16), rng.getrandbits(16))
            arm.mem_write(obj + 0x1D70 + current * 4, pack('<I', row))
            arm.mem_write(row + 44, pack('<HH3b', args[5], args[6], *places))
            arm.mem_write(obj + 0x1F9C, pack('<H', args[2]))
            arm.mem_write(obj + 0x1FA4, pack('<H2xH', current, args[1]))
            arm.mem_write(flags + 28, pack('<I', args[3]))
            arm.mem_write(flags + 76, pack('<I', args[4]))
            initial = bytes(rng.getrandbits(8) for _ in range(20 * 76))
            arm.mem_write(records, initial)
            call(entries[op], obj)
            mine = (c.c_uint8 * len(initial)).from_buffer_copy(initial)
            out = (c.c_uint32 * 256)()
            n = native.planetTextRun(op, args, mine, templates, out)
            assert out[:n] == events, (case, out[:n], events)
            expected = arm.mem_read(records, len(initial))
            assert bytes(mine) == expected, (case, next(i for i, v in enumerate(mine) if v != expected[i]))
            assert [unpack('<I', arm.mem_read(flags + a, 4))[0] for a in (28, 76)] == args[3:5]
    finally:
        for a, data in saved:
            arm.mem_write(a, data)
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print('Matched 1,400 planet text and sprite updates across all seven rows and ten actions')
