"""The status screen of the Mobile: choosing a member, its model, the gloves and the way out."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, SAVE, SPRITES, POOL, DUMMY = 0x02140000, 0x02180000, 0x02148000, 0x02148200, 0x02149000
TEXT, BUTTONS, MODEL, VIEW = WORK+0x4B8, WORK+0x528, WORK+0x6F8, WORK+0xA30
SAVE_POINTER, KEYS, TOUCH, DISPLAY = 0x02089AF4, 0x020845FC, 0x02075100, 0x02089C10
RESET, CONTROL, TAP, SHOW_TEXT, SHOW_BUTTONS, SHOW_MODEL, SWITCH, ANIMATE = (
    0x020B7E3C, 0x020B86AC, 0x020B8510, 0x020BAE70, 0x020B9A40, 0x020B8A98, 0x020B84B8, 0x0201CE48)
NEXT, SOUND, GROWN, PLAYER, GEAR, DETAILS = 0x02010A88, 0x0202752C, 0x020B99C0, 0x020B9A08, 0x020B9754, 0x02023714
BLINK, NO_CALLBACK = 0x020D3518, 0x0201D2F4
# Models, pictures and texts.
IGNORED = (0x020198A4, 0x02019B7C, 0x0201FB50, 0x020B8E50, 0x02022EAC, 0x020BB880, 0x020BB7E8, 0x020B9A84, 0x020B9E34, 0x020BAE18,
           0x02020E98, 0x02006424, 0x02042738, 0x020426A4, 0x020B8E20)


def compare_mobile_status(arm, call, native):
    rng = Random(0x57A7)
    events, finished = [], False

    def stub(uc, pc, size, user):
        nonlocal finished
        r0, r1, r2 = (uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        if pc == NEXT:
            finished = True
        elif pc == SOUND:
            events.append((0, r2))
        elif pc in (GROWN, PLAYER):
            events.append((1, unpack('<h', uc.mem_read(VIEW+0x14C, 2))[0]))
            assert (pc == PLAYER) == (events[-1][1] == 0)
        elif pc == GEAR:
            events.append((2, r1))
        elif pc == DETAILS:
            uc.reg_write(UC_ARM_REG_R0, DUMMY)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (NEXT, SOUND, GROWN, PLAYER, GEAR, DETAILS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (KEYS, 12), (TOUCH, 68), (DISPLAY, 224), (0x04000304, 2), (0x020E0AD0, 16))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.mobileStatusCreate.restype = c.c_void_p
    native.mobileStatusUpdate.argtypes = [c.c_void_p]*4
    native.mobileStatusDestroy.argtypes = [c.c_void_p]
    word = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    frames, closed, seen, told = 0, 0, Counter(), Counter()

    for case in range(400):
        team, gear = rng.randrange(128), rng.randrange(1, 8)
        arm.mem_write(WORK, bytes(0x1200)), arm.mem_write(SAVE, bytes(0x1400)), arm.mem_write(SPRITES, bytes(0x400))
        call(RESET, WORK)
        # The scene has opened with the player.
        for i in range(7):
            arm.mem_write(SAVE+0x1124+64*i, pack('<H', rng.choice((1, 120, 230)) if team >> i & 1 else 0))
            arm.mem_write(VIEW+116*(i+1)+0x154, pack('<I', i))
        for i in range(3):
            arm.mem_write(VIEW+0x4F6+80*i, pack('<H', i+1 if gear >> i & 1 else 0xFFFF))
        arm.mem_write(VIEW+0x6DC, pack('<I', 1)), arm.mem_write(VIEW+0x6EC, b'\x01')
        arm.mem_write(TEXT, b'\x01'), arm.mem_write(TEXT+0x68, b'\x03')
        arm.mem_write(BUTTONS+0x1C8, b'\x01'), arm.mem_write(BUTTONS+0x1A0, pack('<I', POOL))
        arm.mem_write(MODEL+0x32C, b'\x03'), arm.mem_write(MODEL+0x334, pack('<I', 1))
        for at in (0x11C, 0x2B0):
            arm.mem_write(MODEL+at, pack('<I', DUMMY))
        arm.mem_write(SPRITES, pack('<2I', 1, POOL))
        arm.mem_write(POOL, pack('<3I', NO_CALLBACK, NO_CALLBACK, BLINK+8)), arm.mem_write(POOL+36, pack('<H', 4))
        mine = native.mobileStatusCreate(team, gear)
        leave_at, held = rng.randrange(20, 400), 0

        for frame in range(600):
            x, y, down = rng.choice((rng.randrange(256), 199, 200)), rng.randrange(192), rng.random() < 0.15
            if down and 200 <= x and y < 22 and frame < leave_at:
                down = False
            before = held
            held = held if held and rng.random() < 0.8 else rng.choice((256, 512, 768)) if rng.random() < 0.15 else 0
            back = frame > leave_at and rng.random() < 0.05
            arm.mem_write(KEYS+4, pack('<2H', held, held & ~before | back << 1))
            arm.mem_write(TOUCH, pack('<I', 1)), arm.mem_write(TOUCH+0x14, pack('<2I', down, 0)), arm.mem_write(TOUCH+0x2C, pack('<2i', x, y))
            events.clear()
            finished = False
            call(CONTROL, WORK)
            # The last frame does all of its work, too (020B83D8).
            call(TAP, WORK), call(SHOW_TEXT, TEXT), call(SHOW_BUTTONS, BUTTONS), call(SHOW_MODEL, MODEL), call(SWITCH, WORK)
            call(ANIMATE, SPRITES)
            data = (c.c_int*6)(x, y, down, back, held & ~before != 0, held != 0)
            got, state = (c.c_int*32)(), (c.c_int*5)()
            size = native.mobileStatusUpdate(mine, data, got, state)
            assert [tuple(got[2*i:2*i+2]) for i in range(size)] == events, (case, frame, data[:], got[:2*size], events)
            expected = [finished, unpack('<h', arm.mem_read(VIEW+0x14C, 2))[0], word(VIEW+0x150), word(TEXT+0x64) != 0,
                        word(MODEL+0x334) and arm.mem_read(MODEL+0x32C, 1)[0] == 3]
            assert state[:] == expected, (case, frame, data[:], state[:], expected)
            frames += 1
            seen[state[1], state[3]] += 1
            told.update(events)
            if finished:
                closed += 1
                break
        native.mobileStatusDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert closed > 350 and len(seen) == 16 and all(told[2, i] > 50 for i in range(3)), (closed, seen, told)
    print(f'Matched {frames:,} frames of {closed} visits to the status screen of the Mobile')
