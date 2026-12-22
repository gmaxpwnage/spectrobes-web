"""The scene in which a partner evolves: rubbing it, the change and its texts."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

WORK, SAVE, TILES, TEXT_SPRITE, HINT_SPRITE = 0x02140000, 0x02180000, 0x021A0000, 0x021B0000, 0x021B0100
PEN, KEYS, BUTTONS, SAVE_POINTER, DISPLAY, SCREENS = 0x02089BD4, 0x020845FC, 0x02089B70, 0x02089AF4, 0x02089C10, 0x02089CF0
RESET, HINT_OPEN, STATE, RUB, MODEL, MOTION, SPARKS = 0x020A84FC, 0x020BA428, WORK+0x11F00, WORK+0x11F0C, WORK+0x12D48, WORK+0x1352C, WORK+0x12EDC
# In their order.
PHASES = (0x020A6258, 0x020A6168, 0x020A6120, 0x020A6030, 0x020A5F84, 0x020A5F48, 0x020A5F04, 0x020A61B8)
TEXT_UPDATE, HINT_UPDATE = 0x020A89A4, 0x020A8CD4
NEXT, SOUND, MUSIC, DAB, PIXEL, CHANGE, TELL = (
    0x02010A88, 0x0202752C, 0x020275C8, 0x020A6E9C, 0x020A6FC0, 0x020976F8, 0x020A7344)
PROJECT, BRUSH = 0x0202E9B4, 0x020A6DF0
# Models, texts and the end of the music before.
IGNORED = (0x020A64BC, 0x020A67FC, 0x020A743C, 0x0201C868, 0x02027584, 0x02042554, 0x02042568)


def compare_evolution(arm, call, native):
    rng = Random(0xE01E)
    events, pixels, finished, where = [], [], False, 0

    def stub(uc, pc, size, user):
        nonlocal finished
        r = [uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        if pc == NEXT:
            finished = True
        elif pc == SOUND:
            events.append((0, r[2], 0, 0))
        elif pc == MUSIC:
            events.append((1, r[1], 0, 0))
        elif pc == DAB:
            assert r[2] == 2
            events.append((3, r[0]+4, r[1]+4, 0))
        elif pc == PIXEL:
            pixels.append((r[0], r[1]))
        elif pc == CHANGE:
            assert r[1] == 1
            events.append((4, 0, 0, 0))
        elif pc == TELL:
            events.append((5, 0, 0, 0))
            uc.mem_write(STATE+2, b'\x01')
        elif pc == PROJECT:
            # The spark's number is raised only after this.
            events.append((2, (uc.mem_read(RUB+0xE32, 1)[0]+1) & 3, r[0], r[1]))
        elif pc == 0x02042554 and r[1] == RUB:
            uc.mem_write(RUB, bytes(r[2]))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (NEXT, SOUND, MUSIC, DAB, CHANGE, TELL, PROJECT, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 12), (BUTTONS, 20), (SAVE_POINTER, 4), (DISPLAY, 224), (SCREENS, 0x200), (HINT_OPEN, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SCREENS, pack('<128I', *[TILES]*128))
    native.evolutionCreate.restype = c.c_void_p
    native.evolutionUpdate.argtypes = [c.c_void_p]*4
    native.evolutionDestroy.argtypes = [c.c_void_p]
    frames, closed, told, rubs = 0, 0, Counter(), Counter()

    for case in range(300):
        arm.mem_write(WORK, bytes(0x13E00)), arm.mem_write(TEXT_SPRITE, bytes(0x200))
        arm.mem_write(WORK+0x11BAC+0x158, pack('<I', 2))
        arm.mem_write(TEXT_SPRITE+0x34, pack('<I', STATE))
        arm.mem_write(HINT_SPRITE+0x2C, pack('<2I', TILES, STATE))
        for i in range(4):
            at = SPARKS+404*i
            arm.mem_write(at+0x12C, pack('<I', TILES)), arm.mem_write(at+0x148, pack('<I', TILES))
            arm.mem_write(at+0x164, pack('<I', TILES))
        call(RESET, WORK)
        arm.mem_write(DISPLAY+108, pack('<H', 0x401F)), arm.mem_write(DISPLAY+220, pack('<H', 0x401F)), arm.mem_write(DISPLAY+20, bytes(2))
        mine = native.evolutionCreate()
        # Some players wait for the hint to go by itself, some always miss the partner.
        patient, aim, keeps = rng.random() < 0.1, rng.choice((0.95, 0.6, 0.1)), rng.choice((0.5, 0.9, 0.97))
        reach = rng.choice((2, 8, 60))
        phase = 0
        x = y = 0
        down = False
        hold_until = -1
        long_hold = case % 50 == 7

        for frame in range(6000):
            before, last = down, (x, y)
            hint = phase == 1 and unpack('<I', arm.mem_read(HINT_OPEN, 4))[0] != 0
            tap_hint = hint and not patient
            if long_hold and phase == 1:
                # Never moves away from where it came down.
                down = not hint and (frame < 4500 or rng.random() < 0.5)
                if down and not before:
                    x, y = 128, 100
            elif hint and patient:
                down = False
            else:
                down = rng.random() < keeps if down else rng.random() < (0.05 if tap_hint or phase > 1 else 0.3)
                if down and not before:
                    if rng.random() < aim:
                        x, y = rng.randrange(89, 168), rng.randrange(30, 163)
                    else:
                        x, y = rng.randrange(256), rng.randrange(192)
                elif down:
                    x, y = (max(0, min(x+rng.randint(-reach, reach), 255)), max(0, min(y+rng.randint(-reach, reach), 191)))
            button = 0 if patient and phase == 1 else rng.choice((1, 2, 64, 0x1000)) if rng.random() < 0.02 else 0
            if long_hold and hint:
                button = 1
            pressed, released = down and not before, before and not down
            arm.mem_write(PEN+2, pack('<H', down | pressed << 2 | released << 3))
            arm.mem_write(PEN+32, pack('<3H', *last, before)), arm.mem_write(PEN+40, pack('<3H', x, y, down))
            arm.mem_write(KEYS+6, pack('<H', button)), arm.mem_write(BUTTONS+14, pack('<H', button))
            events.clear()
            finished = False
            call(PHASES[phase], WORK)
            call(TEXT_UPDATE, 0, TEXT_SPRITE)
            if phase or finished: # The hint exists from then on.
                call(HINT_UPDATE, 0, HINT_SPRITE)
            if phase == 1 and finished:
                rubs[unpack('<H', arm.mem_read(RUB+0xE38, 2))[0] > 11, released] += 1
            phase += finished

            got, state = (c.c_int*8192)(), (c.c_int*5)()
            size = native.evolutionUpdate(mine, (c.c_int*8)(down, before, x, y, *last, button & 1 or pressed, pressed or bool(button & 0xFFF)),
                                          got, state)
            assert [tuple(got[4*i:4*i+4]) for i in range(size)] == events, (case, frame, phase, got[:4*size], events)
            cover = [unpack('<H', arm.mem_read(DISPLAY+at, 2))[0] for at in (108, 220)]
            shift = unpack('<h', arm.mem_read(MODEL+38, 2))[0]
            scroll = unpack('<h', arm.mem_read(DISPLAY+20, 2))[0]
            angle = unpack('<H', arm.mem_read(MOTION+48, 2))[0]
            visible = arm.mem_read(STATE+2, 1)[0] == 2
            expected = [phase, cover[0] & 31, visible, scroll//2, angle]
            assert cover[0] == cover[1] and cover[0] >> 14 == 1 and shift == 128*scroll, (case, frame, cover, shift, scroll)
            assert state[:] == expected, (case, frame, state[:], expected)
            told.update(kind for kind, *_ in events)
            frames += 1
            if phase == len(PHASES):
                closed += 1
                break
        native.evolutionDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    hook = arm.hook_add(UC_HOOK_CODE, stub, begin=PIXEL, end=PIXEL)
    arm.ctl_flush_tb()
    for _ in range(200):
        x, y = rng.randrange(80, 180), rng.randrange(30, 170)
        pixels.clear()
        arm.mem_write(0x023FF000, bytes(4))
        call(BRUSH, 0, x, y, 2)
        got = (c.c_int*128)()
        size = native.glowDab(x, y, got)
        mine = [tuple(got[2*i:2*i+2]) for i in range(size)]
        assert pixels == (mine if 91 <= x <= 165 and 40 <= y <= 160 else []), (x, y)
    arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert closed > 250 and len(rubs) >= 3 and all(told[kind] > 200 for kind in range(6)), (closed, rubs, told)
    print(f'Matched {frames:,} frames of {closed} evolutions with {told[3]:,} dabs of the brush')
