"""Compare map tasks and overlay 4 frame orchestration with stubbed devices."""
import ctypes as c
from itertools import product
from random import Random
from struct import calcsize, pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R1, UC_ARM_REG_SP)

CTX, SAVE, FIELD = 0x02100000, 0x02130000, 0x02140000


def hooks(arm, services, callback):
    def intercept(uc, pc, size, data):
        result = callback(pc & 0xffffff, uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1))
        uc.reg_write(UC_ARM_REG_R0, result or 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    return [arm.hook_add(UC_HOOK_CODE, intercept, begin=0x02000000 + fn, end=0x02000000 + fn)
            for fn in services]


def read(arm, addr, fmt="I"):
    return unpack("<" + fmt, arm.mem_read(addr, calcsize("<" + fmt)))[0]


def compare_follow(arm, call, native):
    rng = Random(9900)
    table = bytes(arm.mem_read(0x0206F47C, 16384))
    handles = hooks(arm, (0x96C08, 0x9AD60), lambda *_: 0)
    matrices = (c.c_int * 28)()
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    for i in range(2048):
        vectors = [rng.randrange(-200000, 200001) for _ in range(13)]
        vectors[9] = 3 if i & 1 else 11
        pan, alternate = i >> 1 & 1, i >> 2 & 1
        remaining = rng.choice([0, 1, 2, 15, 100])
        pitch, distance = rng.randrange(360), rng.randint(0, 64)
        ticks = rng.choice([0, 1, 2, 7, 96, 65535])
        overlay, far = i >> 3 & 1, rng.randrange(30, 200) * 4096
        values = (c.c_int * 21)(*vectors, pan, alternate, remaining, pitch, distance, ticks, overlay, far)
        for offset, start in ((0xD8, 0), (0x37E4, 3), (0x38BC, 6), (0x37B0, 10)):
            arm.mem_write(FIELD+offset, pack("<3i", *vectors[start:start+3]))
        for offset, value in ((0x4896, vectors[9]), (0x37AC, pan), (0x4834, alternate),
                              (0x37BC, remaining), (0x63A, pitch), (0x620, distance), (0x4794, ticks)):
            arm.mem_write(FIELD+offset, pack("<I", value))
        arm.mem_write(0x020D8DF0, pack("<I", overlay))
        arm.mem_write(FIELD+0x61C, pack("<I", far))
        arm.mem_write(FIELD+0xE4, pack("<iii", 0, 4096, 0))
        project = pitch % 180 < 75
        call(0x02096CA4 if project else 0x0209A900)
        native.followTest(values, table, matrices if project else None)
        if project:
            original = unpack("<28i", arm.mem_read(0x0208CFBC, 48) + arm.mem_read(0x0208CF78, 64))
            assert matrices[:] == list(original), (i, matrices[:], original)
        expected = [*unpack("<6i", arm.mem_read(FIELD+0xCC, 24)),
                    read(arm, FIELD+0x37BC, "H"), read(arm, FIELD+0x620, "i"),
                    read(arm, FIELD+0x4794, "i")]
        assert expected == values[:9], (i, expected, values[:9])
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 2,048 map camera updates including both projection modes")


def compare_tasks(arm, call, native):
    rng = Random(99648)
    def service(fn, a, b):
        nonlocal popped, started, volume
        if fn == 0x10A88:
            popped = 1
        if fn == 0x2751C:
            volume = b
        if fn == 0x1715C:
            return event
        if fn == 0xA60C:
            params = read(arm, arm.reg_read(UC_ARM_REG_SP) + 4)
            started = read(arm, params + 12, "H")

    handles = hooks(arm, (0x10A88, 0x2751C, 0x1715C, 0xA60C, 0xA574), service)
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for i in range(1800):
        phase = i % 3
        event = (0xfffe, 618, 7, 256)[(i // 3) % 4]
        previous = rng.choice([0, 4, 6, 7, 14])
        top = rng.choice([0, 16, -16, rng.randint(-16, 16)])
        bottom = rng.choice([0, -top, rng.randint(-16, 16)])
        delay = rng.choice([0, 0, 0, 2])
        request = rng.choice([0, 0, 0, 3, 11, 4])
        scripted, blocked = rng.randrange(2), rng.randrange(2)
        pending = rng.choice([0xffff, 0, 239])
        state = (c.c_int * 19)(phase, top, bottom, delay, event, previous,
                               request, scripted, pending, blocked)
        popped = volume = 0
        started = -1
        arm.mem_write(SAVE + 122, pack("<HH", 9, previous))
        arm.mem_write(SAVE + 0x888, pack("<H", delay))
        arm.mem_write(SAVE + 0x87E, bytes(1))
        arm.mem_write(SAVE + 0x10A6, bytes(2))
        arm.mem_write(CTX + 0x21AD4, bytes(4))
        arm.mem_write(FIELD + 0x4800, bytes(256))
        arm.mem_write(FIELD + 0x4820, pack("<I", scripted))
        arm.mem_write(FIELD + 0x4830, pack("<I", 1))
        arm.mem_write(FIELD + 0x4848, pack("<I", delay))
        arm.mem_write(FIELD + 0x4890, pack("<H4xH", pending, request))
        arm.mem_write(FIELD + 0x48BA, bytes([blocked]))
        arm.mem_write(0x020D8DE0, pack("<iII", -4, 0, 0))
        arm.mem_write(0x020847C8, pack("<i44xi", top, bottom))
        call((0x02099AF0, 0x02099648, 0x020999CC)[phase], CTX)
        native.mapTask(state)
        def get(addr, fmt="I"):
            return read(arm, addr, fmt)
        expected = [phase+popped, get(0x020847C8, "i"), get(0x020847F8, "i"),
                    get(SAVE+0x888, "H"), get(FIELD+0x4848), get(FIELD+0x4890, "H"),
                    get(FIELD+0x4820), get(FIELD+0x48B9, "B"), get(FIELD+0x484C),
                    get(FIELD+0x4830), get(SAVE+0x87E, "b"), get(0x020D8DE8),
                    get(0x020D8DE4), get(CTX+0x21AD4), get(SAVE+122, "H"),
                    get(SAVE+124, "H"), get(SAVE+0x10A6, "H"), started, volume]
        assert state[:] == expected, (i, state[:], expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 1,800 map fade, event and exit task updates")


def compare_battles(arm, call, native):
    passes = (0x1C740, 0xA31EC, 0x9C2F8, 0x9BC04, 0x9E968, 0x9B054, 0xA244C,
              0xA03B0, 0x1CE48, 0x1BE0C, 0x9ABA4, 0x9FE5C, 0x9EC40, 0xA18F4,
              0x9AA80, 0xA22BC, 0x9FCB0, 0x9A794, 0xA2038, 0x9FBA4, 0x1CC70,
              0x1BBA8, 0x9B180, 0xA24B4, 0xA0440, 0x1CF04, 0x1C7FC, 0x1BEC8,
              0x198A4, 0x98220, 0x3C060, 0x3BED0, 0x19B7C, 0x2E934)
    marks = {fn: 20+i for i, fn in enumerate(passes)}
    marks.update({0x248A8: 1, 0x9C3B8: 2, 0x9C4DC: 3, 0x2007C: 5, 0x20054: 6,
                  0x96D80: 9, 0x98748: 10, 0x37DD4: 11, 0x42140: 17,
                  0x96024: 18, 0x770C: 60})
    def service(fn, a, b):
        nonlocal trace
        if fn == 0x24D38:
            return int(bool(bits & 2))
        if fn == 0x24E94:
            return int(bool(bits & 4))
        if fn == 0x200F4:
            mark = {0x0207468C: 7, 0x02074614: 8}[a]
        elif fn == 0x1D9F0:
            mark = 16 if a == 0x02089B70 else 12 + (a - FIELD) // 24
        elif fn == 0x1D674 and a == CTX + 0x4BC:
            mark = 61
        elif fn in marks:
            mark = marks[fn]
        else:
            return
        trace = (trace * 37 + mark) & 0xffffffff

    services = [*marks, 0x24D38, 0x24E94, 0x200F4, 0x1D9F0, 0x1D674, 0x1D6AC,
                0x986CC, 0x98584]
    handles = hooks(arm, services, service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_map(0x027FF000, 4096)
    arm.mem_write(0x027FFFA8, pack("<H", 0x1000))
    arm.mem_write(0x04000130, pack("<H", 0xfa))
    arm.mem_write(0x04000006, pack("<H", 177))
    native.battleClose.restype = native.battleFrame.restype = c.c_uint
    for mode, count, status, result in product(range(4), range(3), range(2), range(8)):
        trace = 0
        arm.mem_write(SAVE + 0x10CC, pack("<H", 1))
        arm.mem_write(SAVE + 0x10E4, pack("<H", count))
        arm.mem_write(SAVE + 2448 + 888 + 870, pack("<H", status))
        arm.mem_write(CTX + 0x11C90, pack("<I", result))
        call((0x02096C58, 0x02096D20, 0x02096BE8, 0x02096B88)[mode], CTX)
        actual = native.battleClose(mode, count, status, result)
        assert actual == trace, (mode, count, status, result, actual, trace)
    out = (c.c_int * 4)()
    for bits, count in product(range(128), range(5)):
        trace = 0
        arm.mem_write(SAVE + 0x10C4, pack("<I2xH", bits & 1, count))
        arm.mem_write(CTX + 0x4BA, bytes(2))
        arm.mem_write(CTX + 0x4C4, pack("<II", FIELD, FIELD + 1024))
        arm.mem_write(CTX + 0x6E0, pack("<III", 0x02096024, bits >> 5 & 1, 0))
        arm.mem_write(CTX + 0x11C8C, pack("<I", bits >> 3 & 3))
        for addr in (0x02089C7C, 0x02089CEC):
            arm.mem_write(addr, pack("<H", 31 if bits & 64 else 10))
        call(0x02095C50, CTX)
        actual = native.battleFrame(bits, count, out)
        expected = [read(arm, CTX+0x6E8, "H"), read(arm, CTX+0x4BA, "H"),
                    read(arm, CTX+0x11C8C), read(arm, 0x02089C7C, "H")]
        assert (actual, out[:]) == (trace, expected), (bits, count, actual, trace, out[:], expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 192 battle exits and 640 frame schedules")


def compare_records(arm, call, native):
    state, menu = SAVE + 0x10A8, CTX + 0x1213C
    teams = SAVE + 2448
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(menu+4, pack("<I", FIELD))
    rng = Random(0x9C3B8)
    for mode, local, flags, present, count in product(range(4), range(2), range(4), range(8), (0, 3)):
        item = rng.randrange(47, 82)
        hp = [rng.randrange(0, 256) for _ in range(6)]
        arm.mem_write(state+2, pack("<H", mode))
        arm.mem_write(state+36, pack("<HH", local, 1-local))
        arm.mem_write(SAVE+0x1579, bytes([item]))
        arm.mem_write(SAVE+0x1554+item-47, bytes([count]))
        arm.mem_write(SAVE+0x15FC, pack("<H", 900))
        for j in range(2):
            arm.mem_write(SAVE+0x1166+64*j, pack("<H", 800))
            arm.mem_write(teams+j*888+786, pack("<H", flags))
            arm.mem_write(teams+j*888+860, pack("<I", 123+j))
        for j in range(6):
            arm.mem_write(FIELD+j*1132+8, pack("<I", present & (1 << (j%3))))
            arm.mem_write(FIELD+j*1132+100, pack("<H", hp[j]))
        call(0x0209C3B8, menu)
        call(0x0209C4DC, menu)
        result = (c.c_int*13)(mode, local, flags, present, item, count, *hp)
        native.battleRecords(result)
        expected = [read(arm, SAVE+addr, "H") for addr in (0x15FC, 0x1166, 0x11A6)]
        expected.extend([read(arm, SAVE+0x1579, "B"), read(arm, SAVE+0x1554+item-47, "B")])
        for j in range(2):
            expected.extend(read(arm, teams+j*888+48+112*k, "H") for k in range(3))
            expected.append(read(arm, teams+j*888+864))
        assert result[:] == expected, (mode, local, flags, present, result[:], expected)
    print("Matched 512 battle party and result record writes")


def compare_opening(arm, call, native):
    from unicorn.arm_const import UC_ARM_REG_R3
    state, teams = SAVE + 0x10A8, SAVE + 2448
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    callbacks = (0x0209699C, 0x02096750, 0x02096160)

    def service(fn, a, b):
        nonlocal asset, banners
        if fn == 0x1CFF4:
            banners += 1
        if fn == 0x1DDEC:
            asset = arm.reg_read(UC_ARM_REG_R3)

    handles = hooks(arm, [0x9CEF0, 0x1CFF4, 0x1DDEC, 0x96B08], service)
    for mode, arg, phase, linked, mask in product(range(4), (0, 2), range(2), range(2), range(32)):
        asset = banners = 0
        top = 0x8000 | (mask & 1)
        bottom = 0x4000 | (mask & 2)
        signals = [mask >> 2 & 1, mask >> 3 & 3]
        arm.mem_write(state, bytes(64))
        arm.mem_write(state+54, pack("<H", 0x204))
        arm.mem_write(state+43, pack("<B2xB", 5, 9))
        arm.mem_write(teams+792, pack("<II", 17, 22))
        call(0x0209E898, mode, arg)
        call(0x0209CD30 if arg else 0x0209CDB8)
        arm.mem_write(state+28, pack("<I", linked))
        arm.mem_write(CTX+0x4CC, pack("<HH", *signals))
        arm.mem_write(CTX+0x6E0, pack("<I", callbacks[phase]))
        arm.mem_write(CTX+0x11C8C, bytes(4))
        arm.mem_write(0x02089C7C, pack("<H", top))
        arm.mem_write(0x02089CEC, pack("<H", bottom))
        call(callbacks[phase], CTX)
        result = (c.c_int*14)(mode, arg, top, bottom, linked, phase, *signals)
        native.battleOpening(result)
        expected = [read(arm, state+j, "H") for j in (56, 54, 60, 62)]
        expected.extend([read(arm, state+43, "B"), read(arm, state+46, "B"),
                         read(arm, teams+792), read(arm, teams+796),
                         read(arm, 0x02089C7C, "H"), read(arm, 0x02089CEC, "H"),
                         callbacks.index(read(arm, CTX+0x6E0)), banners, read(arm, CTX+0x11C8C), asset])
        assert result[:] == expected, (mode, arg, phase, mask, result[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,024 battle entries, resumptions and intro banner updates")
