"""The names in the credits: how lines become pages, how they slide in, wait and leave."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_SP

WORK, SPRITES, SCENE = 0x02140000, 0x02150000, 0x020E0CA4
ROWS, VIEW, FLIGHT = WORK+0x534, WORK+0x1FAC, WORK+0x1F54
LOAD, WIDTH, DRAW, CLEAR = 0x020227C8, 0x02021C3C, 0x020C9310, 0x020C9444
BUILD, UPDATE, STEP = 0x020C8D4C, 0x020C2A80, 0x020C1780
# The steps of the scene.
STATES = {6: 0, 7: 1, 8: 2, 10: 3}
TITLE, ROLE, NAME, END = range(4)
OFFSETS, TABLE = 0x02069584, 0x677


def random_lines(rng):
    # A title counts as a page of its own. The number in its line is not used.
    lines, page = [], 0
    while len(lines) < 0x160:
        if rng.random() < 0.4:
            lines.append((TITLE, rng.randrange(9), rng.choice((0, rng.randrange(1, 220)))))
            page += 1
        else:
            if lines and lines[-1][0] != TITLE:
                page += rng.randint(1, 2)
            size = rng.randint(1, 10)
            lines += [(rng.choice((ROLE, NAME, NAME)), page, rng.choice((0, rng.randrange(1, 180)))) for _ in range(size)]
    return lines


def compare_staff_roll(arm, call, native, rom):
    rng = Random(0xC8D4C)
    lines, starts = [], []
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<h', arm.mem_read(at, 2))[0]
    byte = lambda at: arm.mem_read(at, 1)[0]

    def stub(uc, pc, size, user):
        stack = uc.reg_read(UC_ARM_REG_SP)
        result = 0
        if pc == LOAD:
            index, length, _, target = unpack('<4I', uc.mem_read(stack, 16))
            kind, page, width = lines[index] if index < len(lines) else (END, 0, 0)
            assert length == 72
            uc.mem_write(target, pack('<H66x2h', width, kind, page))
        elif pc == WIDTH:
            result = unpack('<H', uc.mem_read(uc.reg_read(UC_ARM_REG_R0), 2))[0]
        elif pc == DRAW:
            starts.append(word(stack+4))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (LOAD, WIDTH, DRAW, CLEAR)]
    arm.ctl_flush_tb()
    kept = bytes(arm.mem_read(SCENE, 4))
    arm.mem_write(SCENE, pack('<I', WORK))
    native.staffCreate.restype, native.staffCreate.argtypes = c.c_void_p, [c.c_void_p, c.c_int, c.c_int]
    native.staffUpdate.argtypes = native.staffDestroy.argtypes = [c.c_void_p]
    native.staffRead.argtypes = [c.c_void_p, c.c_void_p]
    pack_file = rom.getFileByName('PackData/_out.pck')
    first = unpack('<I', arm.mem_read(OFFSETS+4*TABLE, 4))[0]
    real = [(*unpack_from('<2h', pack_file, first+72*i+68), 8*len(pack_file[first+72*i:first+72*i+68].split(b'\xff\xff')[0])//2)
            for i in range(0x146)]
    frames, pages, seen, finished = 0, 0, Counter(), 0

    def frames_until_names():
        # How long the native side takes to the first page of names that stands still.
        data = [value for line in lines for value in line]
        probe, out = native.staffCreate((c.c_int*len(data))(*data), len(lines), 0), (c.c_int*80)()
        for frame in range(1, 10000):
            native.staffUpdate(probe)
            native.staffRead(probe, out)
            if out[1]:
                break
        native.staffDestroy(probe)
        return frame

    for case in range(15):
        lines[:] = random_lines(rng) if case else real
        time = rng.choice((0, 900000, 1190000))
        if case > 8:  # Exactly at the two limits, and one step beside them.
            time = (950000, 1200000)[case % 2] + (-1, 0, 1)[case % 3] - 167*frames_until_names()
        for at, size in ((WORK, 0x2200), (SPRITES, 0x1000)):
            arm.mem_write(at, bytes(size))
        for i in range(11):
            arm.mem_write(ROWS+(0x2C+36*i if i < 10 else 0x194), pack('<3I', *(SPRITES+76*(3*i+k) for k in range(3))))
        arm.mem_write(ROWS, pack('<I', VIEW)), arm.mem_write(ROWS+0x208, b'\x09')
        arm.mem_write(VIEW+0x14C, pack('<I', 4)), arm.mem_write(VIEW+0x156, b'\x04\x04')
        arm.mem_write(VIEW+0x158, pack('<Q', time))
        data = [value for line in lines for value in line]
        mine = native.staffCreate((c.c_int*len(data))(*data), len(lines), time)
        starts.clear()
        call(BUILD, WORK), call(STEP, WORK)
        out = (c.c_int*80)()
        while True:
            count = native.staffRead(mine, out)
            state = STATES[byte(VIEW+0x157)]
            assert out[0] == state, (case, frames, out[0], state)
            if state == 1:
                assert out[2] == unpack('<i', arm.mem_read(VIEW+0x160, 4))[0]
            if state != 3:
                assert count == word(VIEW+0x164)
                title = byte(ROWS+0x44) == 4
                for i in range(count):
                    row = ROWS+(0x194 if title else 0x2C+36*i)
                    x, y, flags = unpack('<3i', arm.mem_read(row+12, 12))
                    expected = [x, y, byte(row+0x18), flags >> 1 & 1, flags >> 2 & 1, starts[i] & 0xFFFF]
                    got = [*out[3+6*i:8+6*i], out[8+6*i] & 0xFFFF]
                    assert got == expected, (case, frames, i, got, expected)
            seen[out[1]] += 1
            frames += 1
            if state == 3:
                finished += 1
                break
            arm.mem_write(FLIGHT, bytes(1))
            arm.mem_write(VIEW+0x158, pack('<Q', unpack('<Q', arm.mem_read(VIEW+0x158, 8))[0]+167))
            if state == 2:
                starts.clear()
                pages += 1
            call(UPDATE, ROWS), call(STEP, WORK)
            native.staffUpdate(mine)
            native.staffRead(mine, out)
            assert out[1] == (byte(FLIGHT) and {5: 1, 0: 2}[byte(VIEW+0x151)]), (case, frames, out[1])
        native.staffDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(SCENE, kept)
    arm.ctl_flush_tb()
    assert finished == 15 and len(seen) == 3, (finished, seen)
    print(f'Matched {frames:,} frames of the credits with {pages} pages')
