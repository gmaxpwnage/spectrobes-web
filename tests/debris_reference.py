"""ARM comparisons for overlay 5 particle storage and motion."""
import ctypes as c
from random import Random
from struct import pack, unpack

from camera_reference import install_camera, install_divider
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3


def field_camera(arm):
    # Orthographic test camera covering the entire debris play area.
    return install_camera(arm, (0, 0, 223, 191),
                          (4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 0),
                          (300, 0, 0, 0, 0, 380, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096),
                          (55924, 0, 0, 0, 0, 44151, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096))


def compare_scatter(arm, call, native, ctx, mask):
    install_divider(arm)
    camera = field_camera(arm)
    arc = bytes(arm.mem_read(0x02073580, 129 * 2))
    pairs = bytes(arm.mem_read(0x0206F47C, 4096 * 4))
    arm.mem_write(mask, bytes(256 * 192))
    arm.mem_write(0x020AFB20, pack("<H", 1))
    records = c.create_string_buffer(256 * 40)
    arm.mem_write(ctx + 0x983C, records.raw)
    for i in range(225):
        dy, dx = divmod(i, 15)
        weights = bytearray(225)
        weights[i] = 1
        arm.mem_write(0x020B0084, bytes(weights))
        arm.mem_write(ctx + 0xC03C, bytes([80]) * (224 * 192))
        arm.mem_write(ctx + 0x16A88, pack("<H", 128))
        arm.mem_write(0x020BC760, bytes(2))
        arm.reg_write(UC_ARM_REG_R2, 112)
        arm.reg_write(UC_ARM_REG_R3, 96)
        arm.mem_write(0x023FF000, pack("<i", 53))
        call(0x02099A08, ctx, 0)
        native.scatterCell(records, arc, pairs, dx - 7, dy - 7, camera)
        expected = arm.mem_read(ctx + 0x983C + 40 * i, 40)
        actual = records.raw[40 * i:40 * (i + 1)]
        assert expected == actual, (i, unpack("<6i", expected[:24]), unpack("<6i", actual[:24]))
    print("Matched ARM9 launch velocities at all 225 brush cells")


def compare_debris(arm, call, native, ctx, mask):
    rng = Random(123)
    pool = ctx + 0x983C
    records = c.create_string_buffer(256 * 40)
    for a, b in [(0, 0), (1, 2), (65535, 65535), (0x5678, 0xABCD)]:
        records.raw = rng.randbytes(len(records))
        seeds = (c.c_uint16 * 2)(a, b)
        arm.mem_write(pool, records.raw)
        arm.mem_write(0x02075070, pack("<H", a))
        arm.mem_write(0x02075074, pack("<H", b))
        call(0x0209CFBC, ctx)
        native.resetPool(records, seeds)
        assert records.raw == arm.mem_read(pool, len(records)), (a, b)
        assert arm.mem_read(0x02075070, 2) == pack("<H", seeds[0])
        assert arm.mem_read(0x02075074, 2) == pack("<H", seeds[1])

    # Include the first rejected launch, then compare the entire pool on
    # every frame, including stale data in free and settled slots.
    scratch = 0x02200000
    for i in range(257):
        values = (c.c_int32 * 6)(rng.randint(-52428, 52019), rng.randint(-40140, 39731),
                                 rng.randrange(100 * 256), rng.randint(-900, 900),
                                 rng.randint(-900, 900), rng.randint(-500, 512))
        arm.mem_write(scratch, bytes(values))
        arm.reg_write(UC_ARM_REG_R2, scratch + 12)
        call(0x0209CF38, ctx, scratch)
        native.spawn(records, values)
        assert records.raw == arm.mem_read(pool, len(records)), i

    camera = field_camera(arm)
    field = bytes(rng.randrange(40) for _ in range(256 * 192))
    soil = bytes(rng.randrange(80) for _ in range(224 * 192))
    arm.mem_write(mask, field)
    arm.mem_write(ctx + 0xC03C, soil)
    for frame in range(32):
        call(0x0209CD24, ctx)
        native.simulate(records, field, soil, camera)
        expected = arm.mem_read(pool, len(records))
        if records.raw != expected:
            index = next(i for i, (a, b) in enumerate(zip(records.raw, expected)) if a != b)
            raise AssertionError((frame, *divmod(index, 40), records.raw[index], expected[index]))
    print("Matched ARM9 for 4 pool resets, 257 launches and 32 motion frames")
