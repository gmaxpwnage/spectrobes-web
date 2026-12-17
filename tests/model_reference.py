"""Check the positions used by title input and each submitted model transform."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0
from camera_reference import install_camera

CTX = 0x02100000
SLOTS = 0xB54
FRONT, SHARED, BACK = SLOTS + 2256, SLOTS + 3008, SLOTS + 0xE08


def compare_models(arm, call, native):
    rng = Random(810)
    layers = {FRONT: 0, SHARED: 2, BACK: 4}
    for i in range(3):
        layers[SLOTS + 752 * i] = 1
        layers[SLOTS + 752 * i + 308] = 3

    def renderer(uc, pc, size, data):
        if pc == 0x0202E1FC:
            base = uc.reg_read(UC_ARM_REG_R0) - 164
            expected.append(layers[base - CTX])
            expected.extend(unpack("<15i", uc.mem_read(base + 16, 60)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, renderer, begin=0x02000000 + pc, end=0x02000000 + pc)
             for pc in (0x3C060, 0x3BED0, 0x19568, 0x2B8B0, 0x42638, 0x2B8D8, 0x2B988,
                        0x2E1FC, 0x2F358, 0x198A4, 0x19650)]
    table = bytes(arm.mem_read(0x0206F47C, 16384))
    out = (c.c_int * 200)()
    view = [4096 if i in (0, 4, 8) else 0 for i in range(12)]
    projection = [1024 if i in (0, 5, 10) else 0 for i in range(16)]
    projection[15] = 4096
    hits = draws = centers = 0
    for frame in range(512):
        buf = bytearray(0x1EC8)
        page, count, speed = frame % 3, (frame // 3) % 3 + 1, -(1 + frame % 6)
        front, hidden = (4 if frame & 4 else 0), (frame >> 3) & 1
        args = [page, count, speed, front, hidden]
        buf[0x1E14] = page
        pack_into("<i", buf, 0x1E1C, count)
        pack_into("<i", buf, 0x1C8C, speed)
        pack_into("<i", buf, FRONT, front)
        pack_into("<i", buf, BACK + 0x29C, hidden)
        pack_into("<H", buf, BACK + 10, 0x18E2)
        pack_into("<H", buf, SHARED + 10, 0x11C6)
        for base in (FRONT, BACK):
            depth = rng.randrange(20000)
            scale = [rng.randrange(81921) for _ in range(3)]
            args.extend([depth, *scale])
            pack_into("<i", buf, base + 0x288, depth)
            pack_into("<3i", buf, base + 0x2AC, *scale)
        for i in range(3):
            base = SLOTS + 752 * i
            angle, pitch, press = rng.randrange(65536), 0x11C6, -1024 if i == 0 else 0
            x, y, z = [rng.randrange(-8192, 8193) for _ in range(3)]
            flags = [rng.randrange(2) for _ in range(3)]
            vectors = [rng.randrange(-8192, 8193) for _ in range(15)]
            args.extend([angle, pitch, press, x, y, z, *flags, *vectors])
            pack_into("<H", buf, base + 10, pitch)
            pack_into("<H", buf, base + 318, pitch)
            pack_into("<I", buf, base + 0x268, CTX + SHARED)
            pack_into("<H", buf, base + 0x26C, 0xD548)
            pack_into("<H", buf, base + 0x270, angle)
            pack_into("<6i", buf, base + 0x274, x, y, 4096, 0, press, z)
            pack_into("<i", buf, base + 0x2A4, 0x555)
            for offset, value in zip((0x29C, 0x2B8, 0x2D4), flags):
                pack_into("<i", buf, base + offset, value)
            for j, offset in enumerate((0x2AC, 0x2BC, 0x2C8, 0x2D8, 0x2E4)):
                pack_into("<3i", buf, base + offset, *vectors[j*3:j*3+3])
        arm.mem_write(CTX, bytes(buf))
        expected = []
        call(0x0209F9FC, CTX)
        draws += len(expected) // 16
        matrices = install_camera(arm, (0, 0, 255, 191), view, projection, projection)
        pen = rng.randrange(256), rng.randrange(192)
        args.extend(pen)
        if page != 2:
            for i in range(count):
                center = unpack("<3i", arm.mem_read(CTX + SLOTS + 752 * i + 0x28C, 12))
                arm.mem_write(0x023FF000, pack("<4i", 3150, 16, *pen))
                hit = call(0x02098814, *center, 3150)
                hits += hit
                centers += 1
                expected.extend([*center, hit])
        length = native.modelTest(table, matrices, pack(f"<{len(args)}i", *args), out)
        assert expected == out[:length], (frame, len(expected), length, [
            (i, a, b) for i, (a, b) in enumerate(zip(expected, out)) if a != b][:15])
    assert 0 < hits < centers
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {draws:,} title model transforms and {centers} live carousel hit tests")
