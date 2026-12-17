"""FieldMsg task sequencing and tile wipe timing."""
import ctypes as c
from itertools import product
from random import Random
from struct import pack
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_wipe(arm, call, native):
    patterns = bytes(arm.mem_read(0x020D1BF4, 192))
    frames = pack("<176H", *range(176))
    handles = hooks(arm, [0x40290, 0x3BA10, 0x420C4], lambda *_: 0)
    arm.mem_write(CTX + 0x764, pack("<II", FIELD, FIELD+1024))
    arm.mem_write(FIELD, frames)
    for pattern, orientation in product(range(4), range(4)):
        variant = pattern + 64*orientation + (4 if orientation % 2 else 0)
        call(0x020C109C, CTX)
        for frame in range(128):
            done = call(0x020C0F08, CTX, variant, frame)
            call(0x020C0E10, CTX, int(bool(variant & 4)))
            tiles, state = (c.c_uint16*768)(), (c.c_uint8*145)()
            native.wipeTest(variant, frame, patterns, frames, tiles, state)
            assert bytes(state) == bytes(arm.mem_read(CTX+0x76C, 144)) + bytes([done]), (variant, frame)
            assert bytes(tiles) == arm.mem_read(FIELD+1024, 1536), (variant, frame)
            if done:
                break
        assert done
    for handle in handles:
        arm.hook_del(handle)
    print("Matched all 16 field-message wipe patterns and orientations through completion")


def compare_messages(arm, call, native):
    rng = Random(0xBF6F4)
    patterns = bytes(arm.mem_read(0x020D1BF4, 192))
    marks = {0x99844: 1, 0x997D4: 2, 0xC0850: 3, 0x9A27C: 4, 0xC0264: 5, 0xC01E0: 6,
             0xC0104: 7, 0xC00CC: 8, 0xC00A4: 9, 0xC007C: 10, 0xBFD2C: 13,
             0xBFCD4: 14, 0xBFCB4: 15, 0xBFC94: 16, 0xBFC68: 17}

    def service(fn, a, b):
        nonlocal trace
        if fn == 0x7A88:
            return 17
        if fn == 0x2C1C:
            return
        mark = (11 if b else 12) if fn == 0xC0E10 else marks[fn]
        if mark in (5, 6, 7, 8, 9, 10, 13, 14, 15, 16, 17):
            arm.mem_write(CTX+32, pack("<I", step+1))
        trace = trace * 31 + mark
        return 1

    handles = hooks(arm, [*marks, 0x7A88, 0x2C1C, 0xC0E10], service)
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(FIELD+24, pack("<I", CTX))
    for i in range(1230):
        scene, step = (5, i % 41) if i % 41 < 27 else (12, i % 41 - 27)
        frame = rng.choice([0, 1, 16, 17])
        light = rng.choice([0, -16, -1, -4, -14])
        top, bars, keep = [rng.randrange(2) for _ in range(3)]
        delay = int(rng.randrange(8) == 0)
        event = rng.choice([65535, 65534]) if step == 0 else 123
        trace = 0
        arm.mem_write(CTX, bytes(0xf48))
        arm.mem_write(CTX, pack("<IIIH", 0x02099844, 0x020997D4, FIELD, event))
        arm.mem_write(CTX+28, pack("<iI4xI", light, step, delay))
        arm.mem_write(CTX+84, pack("<I", keep))
        arm.mem_write(CTX+0xDF8, pack("<II", frame, 3))
        arm.mem_write(CTX+0xE42, pack("<H", bars))
        arm.mem_write(CTX+0xF38, pack("<III", 0x02099844, 0x020997D4, FIELD))
        arm.mem_write(SAVE+122, pack("<H", scene))
        arm.mem_write(FIELD+0x4838, pack("<I", bars))
        arm.mem_write(FIELD+0x4892, pack("<HH", 0, 12))
        arm.mem_write(0x020847B4, pack("<I", 12))
        arm.mem_write(0x020847C8, pack("<i44xi", 16, 16))
        arm.mem_write(0x020D8DF0, pack("<I", top))
        live = call(0x020BF6F4, 0, FIELD)
        data = (c.c_int*14)(scene, step, frame, light, top, bars, keep, delay, event)
        native.fieldMessage(data, patterns)
        expected = [live, read(arm, CTX+32), read(arm, CTX+0xDF8), read(arm, CTX+28, "i"),
                    read(arm, 0x020847C8, "i"), read(arm, 0x020847F8, "i"),
                    read(arm, FIELD+0x4838), read(arm, FIELD+0x4892, "H"),
                    read(arm, FIELD+0x4894, "H"), read(arm, CTX+40), read(arm, 0x020847B4),
                    trace, read(arm, CTX+0xDFC), read(arm, SAVE+122, "H")]
        assert data[:] == expected, (i, scene, step, data[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,230 FieldMsg updates across both routes")
