"""Replay overlay 6's four tile animations without submitting graphics commands."""
import ctypes as c
from struct import Struct, pack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_LR

BASE = 0x020DB5C0
FLAGS = BASE + 0x4000
TILE = Struct("<2H4xH2x2h28x12i4x3i4x")
HANDLERS = [(0x02095BE4, 0x020977D0), (0x02095B60, 0x02097770),
            (0x02095B38, 0x0209769C), (0x02095B2C, 0x020975F4)]


def compare_grids(arm, call, native):
    def pick(uc, pc, size, data):
        if hit >= 0:
            uc.mem_write(BASE + 0x180, pack("<iii", 1, 0, hit))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    # The press handler first releases the old tile, then polls for a new hit.
    hook = arm.hook_add(UC_HOOK_CODE, pick, begin=0x02097438, end=0x02097438)
    out = (c.c_int * (7 + 165 * 20))()
    frames = 0
    for mode, (initialize, advance) in enumerate(HANDLERS):
        for center in ([82, 0, 164] if mode != 1 else [97, 0, 164]):
            arm.mem_write(BASE, bytes(0x4A30))
            arm.mem_write(0x020DFFC0 + 52, pack("<HH", 15, 11))
            arm.mem_write(BASE + 0x178, pack("<ff", 1, 1))
            arm.mem_write(BASE + 0x18C, pack("<i", mode))
            call(0x02095EA0, BASE)
            call(initialize, BASE)
            arm.mem_write(BASE + 0x180, pack("<iii", 1, 0, center))
            native.startGrid(mode, center)
            for frame in range(400):
                hit = -1
                if mode >= 2 and 1 <= frame <= 16:
                    hit = center if frame < 14 else frame
                call(advance, BASE)
                native.stepGrid(hit, out)
                frames += 1
                data = arm.mem_read(BASE, 0x1A8 + 112 * 165)
                flags = unpack_from("<i12xi", arm.mem_read(FLAGS + 0xA00, 20))
                expected = flags + unpack_from("<iii", data, 0x180)
                assert tuple(out[2:7]) == expected, (mode, center, frame, expected, out[:7])
                if mode < 2:
                    wave = unpack_from("<h2xh", data, 0x156)
                    assert tuple(out[:2]) == wave, (mode, center, frame, wave, out[:2])
                values = tuple(out[7:])
                for index, tile in enumerate(TILE.iter_unpack(memoryview(data)[0x1A8:])):
                    actual = values[index * 20:index * 20 + 20]
                    assert tile == actual, (mode, center, frame, index, tile, actual)
                if flags[0]:
                    break
            else:
                raise AssertionError((mode, center, "never settled"))
    arm.hook_del(hook)
    print(f"Matched {frames} title transition frames across all 165 tiles")


def compare_capture(arm, call, native):
    from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

    update, mode, block, force, start, continuous, clear, reset = range(8)
    entries = (0x020966F8, 0x0209653C, 0x02096480, 0x02096674, 0x020964A0,
               0x02096490, 0x02095834, 0x02095808)
    events = []
    out = (c.c_int * 16)()
    pen = 0x02075100
    def render(uc, pc, size, data):
        if pc == 0x02097210:
            events.append(4 if uc.mem_read(FLAGS + 0x9E4, 1)[0] else 5)
            return
        if pc == 0x0203AA48:
            assert uc.reg_read(UC_ARM_REG_R0) == 8
            events.append(1)
        elif pc == 0x0203AD54:
            events.append(2)
        elif pc == 0x0203DA6C:
            assert tuple(uc.reg_read(reg) for reg in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)) == (
                0x06860000, 32768, 98304)
            events.append(3)
        elif pc == 0x0209683C:
            events.append(6)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, render, begin=pc, end=pc) for pc in (
        0x02097210, 0x0203AA48, 0x0203AD54, 0x0203DBD0, 0x0203DA6C,
        0x0203D9FC, 0x0203C060, 0x0203BED0, 0x0209683C, 0x02096768)]
    arm.mem_write(BASE, bytes(0x4A44))
    arm.mem_write(0x020DFFC0 + 52, pack("<HH", 15, 11))
    arm.mem_write(BASE + 0x178, pack("<ff", 1, 1))
    call(0x02095AD0, BASE)
    arm.mem_write(FLAGS + 0x9F4, pack("<I", 0x02100000))
    call(0x0209652C, 1)
    call(0x020957E0, 1)
    call(0x020957F4, 0x06860000, 0)
    call(0x02096480, 1)
    native.captureStep(-1, 0, 0, 0, 0, out)
    frames = 0

    def step(op=update, a=0, b=0, x=-1, y=-1):
        nonlocal frames
        events.clear()
        arm.mem_write(pen, pack("<I", 1))
        arm.mem_write(pen + 20, pack("<I", x >= 0))
        arm.mem_write(pen + 44, pack("<ii", x, y))
        call(entries[op], a, b)
        native.captureStep(op, a, b, x, y, out)
        flags = arm.mem_read(FLAGS, 0xA44)
        expected = [flags[i] for i in (0x9E4, 0x9F8, 0x9FC, 0xA00, 0xA10, 0xA14,
                                        0xA18, 0xA1C, 0xA20, 0xA30, 0xA40)]
        expected.extend(unpack_from("<iii", arm.mem_read(BASE + 0x180, 12))[::-1])
        expected.extend((call(0x0209654C), int("0" + "".join(map(str, events)))))
        assert out[:] == expected, (frames, op, expected, out[:])
        if 1 in events:
            assert arm.mem_read(0x04000064, 4) == pack("<I", 0x80330808)
        frames += 1

    step(force, 1, 32768)
    step()
    step()
    step(start, 7, 5)
    for _ in range(400):
        step()
        if out[14]:
            break
    assert out[14]
    step(block, 0)
    step(mode, 2)
    step()
    for i in range(512):
        step(x=i % 256, y=(i * 37) % 192)
    step(block, 1)
    step(reset)
    step(force, 0, 32768)
    step(clear)
    step(mode, 1)
    step()
    step(force, 1, 32768)
    step()
    step()
    step(continuous, 1)
    step(start, 7, 6)
    for _ in range(100):
        step()
        if out[14]:
            break
    assert out[14]
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {frames} capture steps including 512 pen positions and both transitions")
