"""The communication menu of overlay 7: turning the ring of models, choosing and leaving."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, BUFFER, SPRITE, SAVE = 0x02140000, 0x02150000, 0x02158000, 0x02180000
RUNNER, PROGRAM, NEXT_PROGRAM = WORK+0x614, 0x020E57E8, 0x020E5740
PEN, KEYS, SAVE_POINTER, DISPLAY, SINES = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10, 0x0206F47C
RUN, START, ALLOCATE, SOUND, PROJECT, MAKE_SPRITE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0202EC4C, 0x0201D068
# Models, texts, sprites and the scrolling background.
IGNORED = (0x0201FB50, 0x020CBBF8, 0x020C9B3C, 0x0201E294, 0x020CAC98, 0x020C9BFC, 0x020CB44C, 0x020CB614,
           0x02019590, 0x02019568, 0x020CB6A0, 0x020C9BB8, 0x020CB9DC)


def project(x, y, z):
    # The same in communication_menu_probe.hpp.
    return 128 + ((x - z) >> 8), 96 - ((2*z - y) >> 8)


def compare_communication_menu(arm, call, native):
    rng = Random(0x7E1)
    sounds = []
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITE
        elif pc == PROJECT:
            vector, to_x, to_y = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
            x, y = project(*unpack('<3i', uc.mem_read(vector, 12)))
            uc.mem_write(to_x, pack('<i', x)), uc.mem_write(to_y, pack('<i', y))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (SOUND, ALLOCATE, MAKE_SPRITE, PROJECT, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (DISPLAY, 240))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    table = bytes(arm.mem_read(SINES, 4096*4))
    sines = (c.c_int16*8192).from_buffer_copy(table)
    native.menuCreate.restype = c.c_void_p
    native.menuCreate.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int]
    native.menuUpdate.argtypes = [c.c_void_p]*4
    native.menuDestroy.argtypes = [c.c_void_p]
    frames, ends, turns = 0, Counter(), 0

    for case in range(500):
        arm.mem_write(WORK, bytes(0x700)), arm.mem_write(BUFFER, bytes(0x2300)), arm.mem_write(SAVE, bytes(0x2000))
        saved, top, bottom = rng.randrange(3), rng.randrange(32), rng.randrange(32)
        arm.mem_write(SAVE+0x1948, pack('<I', saved))
        # The animations that the model loader would have made (020C9674 writes through them).
        arm.mem_write(BUFFER+0x810, pack('<25I', *([SPRITE+0x100] + [0]*7)*3, SPRITE+0x100))
        arm.mem_write(DISPLAY+108, pack('<H', top)), arm.mem_write(DISPLAY+220, pack('<H', bottom))
        call(START, RUNNER, PROGRAM)
        mine = native.menuCreate(sines, saved, top, bottom)
        out, got = (c.c_int*26)(), (c.c_int*8)()
        held, x, y, last, start = False, 0, 0, (0, 0), (0, 0)
        lazy = rng.choice((0.01, 0.05))
        for frame in range(1500):
            pressed = released = False
            last = (x, y)
            if held:
                if rng.random() < 0.2:
                    held, released = False, True
                elif rng.random() < 0.1:
                    # Right at the edges of a drag.
                    x = min(255, max(0, start[0] + rng.choice((-1, 1))*rng.randrange(49, 53)))
                    y = min(191, max(0, start[1] + rng.choice((-36, -35, -34, 34, 35, 36))))
                elif rng.random() < 0.3:
                    x, y = min(255, max(0, x + rng.randrange(-30, 31))), min(191, max(0, y + rng.randrange(-12, 13)))
            elif rng.random() < 0.08:
                held = pressed = True
                x, y = (rng.randrange(208, 256), rng.randrange(30)) if rng.random() < lazy else (rng.randrange(256), rng.randrange(192))
                start = x, y
            keys = [int(rng.random() < chance) for chance in (lazy/4, lazy/4, 0.02, 0.02)]
            accept, back, right, left = keys
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2 | released << 3))
            arm.mem_write(PEN+16, pack('<2H', x, y)), arm.mem_write(PEN+32, pack('<2H', *last))
            arm.mem_write(KEYS+10, pack('<H', right << 4 | left << 5)), arm.mem_write(KEYS+14, pack('<H', accept | back << 1))
            sounds.clear()
            call(RUN, WORK, RUNNER)
            count = native.menuUpdate(mine, (c.c_int*11)(pressed, released, held, x, y, *last, accept, back, right, left), got, out)
            ours = signed(RUNNER) == PROGRAM
            step = signed(RUNNER+8) if ours else 6
            flags = signed(BUFFER+0x874)
            expected = [step, signed(WORK+0x62C), *(signed(BUFFER+at) for at in (0, 4, 8, 0x86C, 0x870)), flags & 3,
                        *(signed(BUFFER+at) for at in (0x878, 0x884, 0x888, 0x88C, 0x890)), signed(WORK+0x634),
                        *(signed(BUFFER+0x70+324*i) for i in range(3)),
                        *(unpack('<H', arm.mem_read(DISPLAY+at, 2))[0] & 31 for at in (108, 220)), signed(SAVE+0x1948),
                        *(signed(BUFFER+0x68+324*i+at) for i in range(3) for at in (0, 4))]
            if step == 0:
                expected[-6:] = out[-6:]  # Before the setup the models have no place yet.
            assert out[:] == expected, (case, frame, (pressed, released, held, x, y, last, keys), out[:], expected)
            assert got[:count] == sounds, (case, frame, got[:count], sounds)
            turns += out[12] == 1
            frames += 1
            if not ours:
                ends[out[1]] += 1
                break
        native.menuDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[0] > 100 and ends[1] > 100 and turns > 1000, (ends, turns)
    print(f'Matched {frames:,} frames of 500 visits to the communication menu, {turns} turns, {ends[1]} choices and {ends[0]} ways back')
