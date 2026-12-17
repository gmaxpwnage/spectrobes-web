"""Compare map transitions with the overlay 1 update and scene descriptor table."""
import ctypes as c
from struct import pack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1

CTX, SAVE, FIELD, OBJECTS = 0x02100000, 0x02130000, 0x02140000, 0x02150000
DESCRIPTORS = [0, 0, 0x4F38, 0x4C2C, 0x4A4C, 0x4EFC, 0x48A8, 0x3E58,
               0x41DC, 0x3F48, 0x3ED0, 0x4830, 0x4A10, 0x4EC0, 0x4E0C,
               0x49D4, 0x4FB0, 0x47F4, 0x4218, 0x4254, 0x4F74, 0x486C, 0x4E84, 0x4E48]


def compare_map(arm, call, native):
    def put(address, value):
        arm.mem_write(address, pack("<I", value))

    def word(address):
        return unpack_from("<I", arm.mem_read(address, 4))[0]

    def service(uc, pc, size, data):
        nonlocal target, trace, passes
        fn = pc - 0x02000000
        result = 0
        if fn in frame_calls:
            passes = c.c_int(passes * 31 + frame_calls.index(fn) + 1).value
        if fn == 0x10A40:
            result = int(bool(bits & 256))
        elif fn in (0x20054, 0x200F4):
            target = 1 if fn == 0x20054 else DESCRIPTORS.index(uc.reg_read(UC_ARM_REG_R0) - 0x02070000)
            trace = trace * 10 + 1
        elif fn == 0x99CC4:
            result = int(bool(bits & 32))
        elif fn == 0x27544:
            assert uc.reg_read(UC_ARM_REG_R1) == 30
            trace = trace * 10 + 2
        elif fn == 0x275C8:
            assert uc.reg_read(UC_ARM_REG_R1) == 0xfffffffc
            trace = trace * 10 + 3
        elif fn == 0x2C1C:
            trace = trace * 10 + 4
        elif fn == 0xBFA0 and uc.reg_read(UC_ARM_REG_LR) == 0x02097C40:
            trace = trace * 10 + 5
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    frame_calls = (0x42140, 0x11080, 0x10A2C, 0x3C060, 0x3BED0, 0x17E0C, 0x96CA4,
                   0xA8AC, 0x5714, 0x2CA0, 0x198A4, 0x18170, 0x19B7C, 0x9A70C)
    entries = frame_calls + (0x10A40, 0x20054, 0x200F4, 0x99CC4, 0x27544,
               0x275C8, 0x2C1C, 0xBFA0)
    hooks = [arm.hook_add(UC_HOOK_CODE, service, begin=0x02000000 + fn, end=0x02000000 + fn)
             for fn in entries]
    put(0x02089AF4, SAVE)
    put(0x020D8DF4, FIELD)
    put(0x020D8DF0, 0)
    arm.mem_write(FIELD + 0x37E4, pack("<6i", 1, 2, 3, 14, 15, 16))
    arm.mem_write(FIELD + 0xCC, pack("<6i", 4, 5, 6, 7, 8, 9))
    arm.mem_write(FIELD + 0x38BC, pack("<3i", 10, 11, 12))
    put(FIELD + 0x28, OBJECTS)
    put(FIELD + 0x83C, 2)
    arm.mem_write(OBJECTS, pack("<10i", *range(17, 27)))
    out = (c.c_int * 70)()
    cases = 0
    for request in [*range(31), 65535]:
        for map_id in (157, 177, 191, 206, 218, 223, 251, 253, 256, 602, 0, 999):
            for bits in (0, 9, 14, 63, 139, 258, 321, 505):
                target = trace = passes = 0
                put(0x020847B4, 0x35)
                put(0x020D8DF0, (bits >> 2) & 1)
                put(FIELD + 0x4830, (bits >> 4) & 1)
                put(FIELD + 0x4838, (bits >> 6) & 1)
                arm.mem_write(SAVE, bytes(0x1100))
                put(SAVE + 4, map_id)
                arm.mem_write(SAVE + 8, pack("<20I", *([40] * 20)))
                arm.mem_write(SAVE + 0x68, pack("<4I", *([39] * 4)))
                put(SAVE + 122, 5 if bits & 128 else 9)
                put(SAVE + 126, 41)
                put(SAVE + 0x88A, 42)
                put(SAVE + 0x878, int(bool(bits & 64)))
                put(CTX, (bits >> 1) & 1)
                put(CTX + 0x21AD4, (bits >> 2) & 1)
                put(FIELD + 0x4820, bits & 1)
                arm.mem_write(FIELD + 0x4896, pack("<HH", request, 13))
                put(0x020D8DE8, (bits >> 3) & 1)
                put(0x020D8DE4, (bits >> 4) & 1)
                put(0x020D8DE0, 252)
                call(0x0209708C, CTX)
                native.mapTest(request, map_id, bits, out)
                saved = arm.mem_read(SAVE, 0x1100)
                expected = [target, trace, word(CTX), word(CTX + 0x21AD4),
                            word(0x020D8DE8), word(0x020D8DE4)]
                for fmt, offset in (("4HI", 120), ("H", 0x874), ("H", 0x87C), ("H", 0x88A),
                                    ("H2xH2xH", 0x1080), ("HH4xHH", 0x109C), ("12i", 132),
                                    ("10I", 184), ("20I", 8), ("4I", 0x68)):
                    expected.extend(unpack_from("<" + fmt, saved, offset))
                expected.extend((passes, word(0x020847B4), word(0x04000540)))
                assert expected == out[:], (request, map_id, bits, [
                    (i, a, b) for i, (a, b) in enumerate(zip(expected, out)) if a != b])
                cases += 1
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {cases:,} map exits including battle presets and delayed transitions")
