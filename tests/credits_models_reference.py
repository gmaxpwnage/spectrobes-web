"""Overlay 6 credits model ownership, resource selection and frame states 0 and 5."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP)
from credits_flight_reference import WORK, VIEW, SIN_COS


def compare_credits_models(arm, call, native):
    rng = Random(0x020C253C)
    entries = (0x020C253C, 0x020C2838, 0x020C236C, 0x020C22A4)
    offsets = (0xFC, 0x110, 0x130, 0x150, 0x170, 0x190, 0x164, 0x198, 0x19C, 0x1CC)
    positions = [WORK + 504 * i + off for i in range(5) for off in offsets]
    events = []

    def read(a, fmt='I'):
        return unpack('<' + fmt, arm.mem_read(a, {'I': 4, 'H': 2, 'B': 1}[fmt]))[0]

    setup = read(0x020DB2C8 + 40)
    calls = (0x0201DB2C, 0x0201E184, 0x0201FB50, 0x0201A144, 0x0201A288, 0x0201A2E0,
             0x0201A594, 0x0201A3F0, 0x0201A188, 0x020196C4, 0x02019568, 0x0202AF74,
             0x0202F310, setup, 0x02010A88)

    def stub(uc, pc, size, user):
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                                                   UC_ARM_REG_R3, UC_ARM_REG_SP))
        slot, at = divmod(b - WORK, 504)
        result = 0
        if pc in (0x0201DB2C, 0x0201E184):
            assert (a, b, d) == (0, 0x020DB46C, 0x02069584)
            events.extend((1, e, int(pc == 0x0201DB2C)))
            result = 0x02260000 + e * 4
        elif pc == 0x0201FB50:
            events.extend((2, b))
        elif pc in (0x0201A144, 0x0201A288, 0x0201A2E0):
            assert a == VIEW + 12
            part = 2 + (d - b - 276) // 32 if pc == 0x0201A144 else int(pc == 0x0201A288)
            events.extend((3, slot, part))
        elif pc == 0x0201A594:
            assert a == VIEW + 12 and at == d == read(sp) == 0
            events.extend((4, slot, 0, e))
            model = 0x02250000 + 256 * slot
            uc.mem_write(b + 0xA8, pack('<I', model))
            uc.mem_write(model + 50, pack('<3h', *bounds[3 * slot:3 * slot + 3]))
        elif pc == 0x0201A3F0:
            assert a == VIEW + 12 and at == 256
            events.extend((4, slot, 1, d))
        elif pc == 0x0201A188:
            assert a == VIEW + 12 and read(sp) == 1
            events.extend((4, slot, 2 + (d - b - 276) // 32, e))
        elif pc == 0x020196C4:
            assert a + 256 == b
            events.extend((5, slot))
        elif pc == 0x02019568:
            assert a == VIEW + 12
            events.extend((6, read(VIEW + 60), read(VIEW + 66, 'H'), read(VIEW + 68, 'H'), read(VIEW + 72),
                           *unpack('<6I', uc.mem_read(VIEW + 128, 24))))
        elif pc == 0x0202AF74:
            events.extend((7, (a - WORK - 164) // 504, b, d, e, read(sp)))
        elif pc == 0x0202F310:
            assert a == 0x02270080
            events.extend((8, 1, b, d))
        elif pc == setup:
            events.extend((9, read(VIEW + 336, 'B'), read(VIEW + 337, 'B')))
        else:
            events.extend((10, read(WORK + 0x1810, 'B')))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in calls]
    arm.ctl_flush_tb()
    arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
    arm.mem_write(WORK + 0x298, pack('<I', 0x02270000))
    arm.mem_write(0x0227000E, pack('<H', 32))
    arm.mem_write(0x0227002C, pack('<I', 128))
    try:
        for case in range(1320):
            op, model = case % 4, case // 4 % 11
            fields = (c.c_uint32 * 50)(*(rng.choice((0, rng.getrandbits(32))) for _ in positions))
            bounds = (c.c_int16 * 15)(*(rng.randrange(-32768, 32768) for _ in range(15)))
            for a, value in zip(positions, fields):
                arm.mem_write(a, pack('<I', value))
            arm.mem_write(VIEW + 336, bytes((model, 255)))
            arm.mem_write(VIEW + 60, b'\xff' * 96)
            arm.mem_write(WORK + 0x1810, b'\xff' * 3)
            arm.mem_write(WORK + 0x1860, b'\xff\xff')
            events.clear()
            call(entries[op], WORK, WORK + 1008)
            if op == 2:
                events.extend((11, *arm.mem_read(WORK + 0x1810, 3), read(WORK + 0x1860, 'H'), read(WORK + 0x5E0)))
                for i in range(2, 5):
                    events.extend(unpack('<3I', arm.mem_read(WORK + i * 504 + 420, 12)))
                    if i > 2:
                        events.append(read(WORK + i * 504 + 12, 'H'))
            out = (c.c_uint32 * 512)()
            n = native.creditsModelsRun(op, model, fields, bounds, out)
            assert events == out[:n], (case, events, out[:n])
            assert list(fields) == [read(a) for a in positions], (case, 'model fields')
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print('Matched 1,320 credits model loads, releases, scene starts and exits across all eleven resource rows')


def compare_credits_callbacks(arm, call, native):
    rng = Random(0x020C62BC)
    context, joint, pointer = 0x02250000, 0x02251000, 0x020E0CA4
    saved = bytes(arm.mem_read(pointer, 4))
    arm.mem_write(pointer, pack('<I', WORK - 0x744))
    arm.mem_write(context + 0xB4, pack('<I', joint))
    table = (c.c_int16 * 8192).from_buffer_copy(arm.mem_read(SIN_COS, 16384))
    writes = []
    hook = arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, a, size, v, user: writes.append(v & 0xFFFFFFFF),
                        begin=0x04000468, end=0x04000468)
    try:
        for case in range(1200):
            shadow, node = case % 2, case // 2 % 12
            ship, other = rng.getrandbits(16), rng.getrandbits(16)
            flags = rng.getrandbits(32)
            data = bytes(rng.getrandbits(8) for _ in range(76))
            arm.mem_write(joint, data)
            arm.mem_write(context + 8, pack('<I', flags))
            arm.mem_write(context + 0xAE, bytes((node,)))
            arm.mem_write(WORK + 0x1B8, pack('<H', ship))
            arm.mem_write(WORK + 0x3B0, pack('<H', other))
            writes.clear()
            call(0x020C62BC if shadow else 0x020C63A0, context)
            mine = (c.c_uint32 * 19).from_buffer_copy(data)
            out = (c.c_uint32 * 9)()
            n = native.creditsRollRun(shadow, flags, node, ship, other, table, mine, out)
            assert out[:n] == writes and bytes(mine) == arm.mem_read(joint, 76), (case, writes, out[:n])
    finally:
        arm.hook_del(hook)
        arm.mem_write(pointer, saved)
        arm.ctl_flush_tb()
    print('Matched 1,200 ship and shadow callbacks including joint rotations and geometry writes')


def compare_credits_frames(arm, call, native):
    """Dispatch the parked scene through the real clock, flight and render gates."""
    table = (c.c_int16 * 8192).from_buffer_copy(arm.mem_read(SIN_COS, 16384))
    calls = (0x02010F74, 0x0202B988, 0x0202E934, 0x02019568, 0x020198A4, 0x02019B7C)
    events = []
    writes = []

    def stub(uc, pc, size, user):
        events.append(calls.index(pc) + 1)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in calls]
    hooks.append(arm.hook_add(UC_HOOK_MEM_WRITE, lambda *args: writes.append(1),
                              begin=0x04000400, end=0x040006FF))
    arm.ctl_flush_tb()
    try:
        for case in range(120):
            state = (1, 2, 3, 4, 6)[case % 5]
            flags = case // 5 % 8
            elapsed = (1019999, 1020000, 1020001)[case // 40]
            arm.mem_write(WORK, bytes(0x2200))
            arm.mem_write(WORK + 0x1858, pack('<I', VIEW))
            arm.mem_write(WORK + 0x1810, bytes((state,)))
            arm.mem_write(VIEW + 0x151, bytes((10,)))
            arm.mem_write(VIEW + 0x14C, pack('<I', flags))
            arm.mem_write(VIEW + 0x158, pack('<q', elapsed))
            events.clear()
            writes.clear()
            call(0x020C1E78, WORK)
            events.extend((len(writes), arm.mem_read(WORK + 0x1810, 1)[0],
                           unpack('<I', arm.mem_read(VIEW + 0x14C, 4))[0], arm.mem_read(WORK + 0x1812, 1)[0],
                           unpack('<H', arm.mem_read(WORK + 0x1860, 2))[0], unpack('<H', arm.mem_read(WORK + 0x3B0, 2))[0]))
            out = (c.c_uint32 * 32)()
            n = native.creditsFrameRun(state, flags, c.c_int64(elapsed), table, out)
            assert out[:n] == events, (case, events, out[:n])
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print('Matched 120 parked credits frames across five dispatch states and eight view flag combinations')
