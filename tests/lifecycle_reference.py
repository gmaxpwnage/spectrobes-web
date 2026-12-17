"""Check the overlay 6 outer frame and its resident scene descriptors."""
import ctypes as c
from itertools import product
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1
from dialog_reference import CTX, SAVE, GLOBAL


class Frame(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "page index selected changed notice ready backup finished root exit next "
        "current previous last target argument timeLow timeHigh").split()] + [("trace", c.c_int*32)]


def compare_lifecycle(arm, call, native):
    slots = 0x02140000
    descriptors = [0, 0x02074EC0, 0x02074F38, 0x02074740, 0x0207477C]
    assert [unpack("<II", arm.mem_read(address, 8)) for address in descriptors[1:]] == [
        (1, 0x020B03F4), (1, 0x02096E80), (10, 0x02095B94), (11, 0x020A8138)]
    events = {0x11080: 6, 0x983D8: 7, 0x42140: 8, 0x1CE48: 9, 0x1CC70: 10,
              0x1CF04: 11, 0xA3534: 12, 0x1FB50: 13, 0x200B8: 14, 0x2002C: 14,
              0x20054: 14, 0x27630: 15, 0x27584: 16, 0xA3E5C: 17,
              0x16E8C: 18, 0x4A694: 19}

    def intercept(uc, pc, size, data):
        nonlocal target, argument
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        dest = (pc+8+ins*4) & 0xFFFFFF
        if dest in (0x9955C, 0x99560, 0x99574, 0x98348, 0x982D8):
            return
        if dest in events:
            trace.append(events[dest])
        else:
            assert dest in (0x10A2C, 0x10A40, 0x4A018), hex(dest)
        if dest == 0x983D8:
            return
        result = 0
        if dest == 0x10A40:
            result = 1 if p.root else 2
        elif dest == 0xA3534:
            result = p.ready
        elif dest == 0x200B8:
            target = descriptors.index(uc.reg_read(UC_ARM_REG_R0))
            argument = uc.reg_read(UC_ARM_REG_R1)
        elif dest in (0x2002C, 0x20054):
            target = 5 if dest == 0x2002C else 6
        elif dest == 0x4A694:
            result = 0x1234ABCD
            uc.reg_write(UC_ARM_REG_R1, 0x12345678)
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020982D8, end=0x020995D0)
    cases = 0
    for page, index, flags in product(range(3), range(3), range(128)):
        p = Frame(page, index, (index+flags) % 3, 0, 1)
        p.changed, p.ready, p.backup, p.finished, p.root, p.exit, p.next = (
            (flags >> k) & 1 for k in range(7))
        p.current, p.previous = 23, 41
        trace = []
        target = argument = 0
        arm.mem_write(CTX, pack("<I", p.finished))
        arm.mem_write(CTX+0x1E14, bytes([page]))
        arm.mem_write(CTX+0x4C8, pack("<I", 1))
        arm.mem_write(CTX+0x1EBC, pack("<I", p.changed))
        arm.mem_write(SAVE+0x1B64, pack("<I", p.notice))
        arm.mem_write(SAVE+0x1118, pack("<QI", 0, p.backup))
        arm.mem_write(SAVE+122, pack("<HH", p.current, p.previous))
        arm.mem_write(0x02089BD0, pack("<I", p.next))
        arm.mem_write(GLOBAL, pack("<6HII", p.selected, 0, index, 0, 4, 3, p.exit, slots))
        descriptor = arm.mem_read(0x020D8CD8+page*12+index*4, 4)
        arm.mem_write(slots+index*12, bytes(descriptor)+pack("<II", 0, 73))
        call(0x020993A8, CTX)
        native.lifecycleTest(c.byref(p))
        assert p.trace[:] == trace+[0]*(32-len(trace)), (flags, p.trace[:], trace)
        assert (p.target, p.argument) == (target, argument), (page, index, flags, p.target, target)
        assert (p.current, p.previous) == unpack("<HH", arm.mem_read(SAVE+122, 4))
        assert (p.timeLow, p.timeHigh, p.backup) == unpack("<III", arm.mem_read(SAVE+0x1118, 12))
        for field, address in [(p.finished, CTX), (p.changed, CTX+0x1EBC),
                               (p.notice, SAVE+0x1B64), (p.last, GLOBAL+2)]:
            assert field == arm.mem_read(address, 1)[0], (flags, hex(address))
        cases += 1
    arm.hook_del(hook)
    print(f"Matched {cases} title completion and destination updates")


def compare_teardown(arm, call, native):
    shadow, exmem = 0x02084798, 0x04000204
    services = {0x20D3C: 20, 0x1A734: 23, 0x11074: 26, 0x1E7EC: 27, 0x6E44: 28,
                0x10B5C: 29, 0xA493C: 30, 0x983A8: 31, 0x980F8: 32}
    reads = [0x75B0, 0x7498, 0x739C]
    writes = [0x75C4, 0x74AC, 0x73B0]

    def intercept(uc, pc, size, data):
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        dest = (pc + 8 + 4*ins) & 0xFFFFFF
        if dest in (0x99D84, 0x99D48):
            return
        if dest in reads:
            uc.reg_write(UC_ARM_REG_R0, initial[297+reads.index(dest)])
        elif dest in writes:
            banks.append(uc.reg_read(UC_ARM_REG_R0))
            if dest == writes[-1]:
                events.append(25)
        elif dest == 0x1FB50:
            events.append(uc.reg_read(UC_ARM_REG_R1))
        elif dest == 0x6CDC:
            events.append({0x02084500: 33, 0x020844F4: 34}[uc.reg_read(UC_ARM_REG_R0)])
        else:
            events.append(services[dest])
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x02099330, end=0x02099DDC)
    for case in range(32):
        events, banks = [], []
        initial = [(case*107+i*92821) & 0xffffffff for i in range(300)]
        before = 0x173 | (case & 8) << 12
        during = 0x652 | (case & 16) << 11
        words = (c.c_uint32*303)(*initial, before, during, case & 7)
        trace = (c.c_int*32)()
        arm.mem_write(shadow, pack("<297I", *initial[:297]))
        arm.mem_write(exmem, pack("<H", before))
        call(0x02099330, CTX)
        native.teardownTest(words, trace)
        assert words[300] == unpack("<H", arm.mem_read(exmem, 2))[0]
        arm.mem_write(shadow, bytes(1188))
        arm.mem_write(exmem, pack("<H", during))
        for mask, offset, resource in [(1,0xB10,21), (2,0x4BC,22), (4,0x618,24)]:
            arm.mem_write(CTX+offset, pack("<I", resource if case & mask else 0))
        call(0x02099C6C, CTX)
        assert words[:297] == list(unpack("<297I", arm.mem_read(shadow, 1188)))
        assert words[297:300] == banks
        assert words[301] == unpack("<H", arm.mem_read(exmem, 2))[0]
        assert trace[:] == events+[0]*(32-len(events)), (case, trace[:], events)
    arm.hook_del(hook)
    print("Matched 32 display restoration and title teardown paths")
