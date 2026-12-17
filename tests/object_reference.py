"""Replay allocations and update/draw/destroy ordering on the resident object list."""
import ctypes as c
from random import Random
from struct import pack
from unicorn.arm_const import UC_ARM_REG_R3
from scene_reference import CTX, FIELD, hooks, read


def compare_objects(arm, call, native):
    rng = Random(0xA8AC)
    stack = 0x023FF000
    callback = 0x9E150

    def service(fn, a, obj):
        nonlocal trace
        if fn == 0xAA54:
            return FIELD
        phase = arm.reg_read(UC_ARM_REG_R3)
        kind = read(arm, obj+24)
        if phase:
            trace = (trace * 257 + kind*4 + phase) & 0xffffffff
        return int(phase != 1 or not (remove & (1 << (kind % 16))))

    handles = hooks(arm, [0xAA54, callback], service)
    for trial in range(16):
        arm.mem_write(CTX, bytes(128))
        arm.mem_write(stack, bytes(8))
        arm.mem_write(CTX+128, pack("<III", 0, 0x02000000+callback, 0))
        call(0x0200A934, CTX, 0, 32, 0)
        arm.mem_write(stack, bytes(8))
        data, expected = [], []
        for frame in range(64):
            paused = rng.randrange(4) if frame in (4, 22, 36, 54) else 0
            remove = rng.randrange(65536)
            data.extend([paused, remove])
            trace = 0
            for j in range(2):
                priority = rng.randrange(3)
                data.append(priority)
                handle = call(0x0200A60C, CTX, CTX+128, 2*frame+j+1, priority)
                expected.append(handle)
                if handle != 0xffffffff and paused & (1 << j):
                    flags = FIELD + 32*(handle & 65535) + 4
                    arm.mem_write(flags, pack("<H", read(arm, flags, "H") | 4))
            call(0x0200A8AC, CTX)
            expected.append(trace)
        actual = (c.c_uint*192)()
        native.objectReplay((c.c_int*256)(*data), actual)
        for j, value in enumerate(expected):
            assert actual[j] == value, (trial, j, actual[j], value)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,024 object scheduler frames with slot recycling and priorities")
