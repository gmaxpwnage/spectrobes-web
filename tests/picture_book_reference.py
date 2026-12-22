"""The picture book: choosing a family or special form, scrolling, the two pages and leaving."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2

WORK, SAVE, TABLE, SPRITES = 0x02140000, 0x02180000, 0x02190000, 0x021A0000
BOOK, TEXT = WORK+0x11BB4, SPRITES+0x2000
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x020845FC, 0x02089AF4, 0x02089C10
DONE, SOUND, ROWS = 0x02010A88, 0x0202752C, 0x020237B8
# Drawing the list, the names and the details.
IGNORED = (0x020A4EB4, 0x020A4C00, 0x020A4DD0)
# Start, update, x, y and parameter in the order of creation (020A3338): the pen, the way out, the bar, the arrows and the tabs.
CONTROLS = [(0, 0x020A6860, 0, 0, 0), (0x020A71B0, 0x020A7100, 168, 0, 3), (0x020A6E6C, 0x020A6D38, 250, 48, 0),
            (0x020A6CC0, 0x020A6BA8, 242, 34, 0), (0x020A6CC0, 0x020A6BA8, 242, 178, 1),
            (0x020A6678, 0x020A64D8, 12, -14, 0), (0x020A6678, 0x020A64D8, 36, -14, 1)]
LIST, NAMES, ENTRY = 712, 664, 764
HELD, OVER, OPENS = 1, 2, 16


def compare_picture_book(arm, call, native, rom):
    rng = Random(0xB00C)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*0x7D2))])
    sounds, done = [], False

    def stub(uc, pc, size, user):
        nonlocal done
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == DONE:
            done = True
        elif pc == ROWS:
            uc.reg_write(UC_ARM_REG_R0, TABLE)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (DONE, SOUND, ROWS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 8), (SAVE_POINTER, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(TABLE, table)
    native.bookCreate.restype = c.c_void_p
    native.bookCreate.argtypes = native.bookUpdate.argtypes = [c.c_void_p]*3
    native.bookRead.argtypes, native.bookDestroy.argtypes = [c.c_void_p]*2, [c.c_void_p]
    frames, seen = 0, Counter()

    for case in range(300):
        arm.mem_write(WORK, bytes(0x12000)), arm.mem_write(SPRITES, bytes(0x3000)), arm.mem_write(SAVE, bytes(0x2000))
        density = rng.random()
        known = [sum((rng.random() < density) << bit for bit in range(32)) for _ in range(3)]
        owned = bytes(rng.choice((0, 1, 5)) if case % 3 else 0 for _ in range(7))
        arm.mem_write(SAVE+0x157C, pack('<3I', *known)), arm.mem_write(SAVE+0x155C, owned)
        # The book remembers where it was left only after the viewer.
        back_from_viewer = rng.randrange(2)
        last = [int(any(owned) and rng.random() < 0.4), rng.randrange(0, 841), rng.randrange(109)]
        if last[0]:
            last[1], last[2] = rng.randrange(121), 0
        arm.mem_write(SAVE+0x1BFD, bytes((last[0], back_from_viewer))), arm.mem_write(SAVE+0x1C00, pack('<2h', *last[1:]))
        call(0x020A441C, WORK)
        call(0x020A3C58, WORK)
        if not back_from_viewer:
            last = [0, 0, 0]
        # 020A539C without the textures.
        names, below = unpack('<2h', arm.mem_read(SAVE+0x1C00, 4))
        arm.mem_write(BOOK+NAMES, pack('<6h', names, 1, 0, 1, 0, names))
        arm.mem_write(BOOK+LIST, pack('<4h', below, 1, 48, 1))
        controls = CONTROLS if any(owned) else CONTROLS[:-1]
        for i, (start, _, x, y, number) in enumerate(controls):
            at = SPRITES+76*i
            arm.mem_write(BOOK, pack('<I', number))
            arm.mem_write(at+0x14, pack('<2i', x << 16, y << 16))
            arm.mem_write(at+0x30, pack('<2I', TEXT, BOOK))
            if start:
                call(start, WORK, at)
        mine = native.bookCreate((c.c_uint32*3)(*known), owned, (c.c_int*3)(*last))
        done = held = False
        x = y = steps = 0
        for frame in range(400):
            pressed = released = back = False
            if not held:
                if rng.random() < 0.25:
                    held = pressed = True
                    x, y = rng.choice(([rng.randrange(242), rng.randrange(44, 192)],)*6 + (
                        [rng.randrange(244, 256), rng.randrange(44, 184)], [rng.randrange(240, 256), rng.randrange(32, 54)],
                        [rng.randrange(240, 256), rng.randrange(176, 192)], [rng.randrange(52), rng.randrange(40)],
                        [rng.randrange(52), rng.randrange(40)]))
                    if rng.random() < 0.008:
                        x, y = rng.randrange(206, 256), rng.choice((rng.randrange(18), 16, 17))
                    target = rng.choice(([rng.randrange(110, 146), rng.randrange(34)], [rng.randrange(256), rng.randrange(192)]))
                    steps = rng.randrange(5)
                else:
                    back = rng.random() < 0.001
            elif steps:
                steps -= 1
                # Opening ends the case, so it stays rare.
                if rng.random() < 0.4:
                    x, y = target if frame > 250 or rng.random() < 0.3 else (x, min(y+rng.randrange(-9, 10), 191))
                    y = max(y, 0)
            else:
                held, released = False, True
            arm.mem_write(PEN+2, pack('<H', pressed << 2 | released << 3)), arm.mem_write(PEN+40, pack('<2h', x, y))
            arm.mem_write(KEYS+6, pack('<H', back << 1))
            sounds.clear()
            call(0x020A28CC, WORK)
            call(0x020A527C, BOOK)
            call(0x020A5218, BOOK)
            for i, (_, update, *_) in enumerate(controls):
                call(update, WORK, SPRITES+76*i)
            played = (c.c_uint8*8)()
            made = native.bookUpdate(mine, (c.c_int*5)(pressed, released, x, y, back), played)
            assert list(played[:made]) == sounds, (case, frame, (pressed, released, x, y, back), list(played[:made]), sounds,
                                                   bytes(arm.mem_read(BOOK, 16)).hex())
            state = bytes(arm.mem_read(BOOK, 0x300))
            half = lambda offset: unpack_from('<h', state, offset)[0]
            choice = [0]*4
            if half(4) == 2 and done:
                entry, page = unpack('<2b', arm.mem_read(SAVE+0x1BFC, 2))
                choice = [entry, page, *unpack('<2h', arm.mem_read(SAVE+0x1C00, 4))]
            expected = [half(4), state[13], int(state[12] & HELD != 0), int(state[12] & OPENS != 0), int(state[12] & OVER != 0),
                        half(ENTRY), half(LIST), half(NAMES), int(done), *choice]
            got = (c.c_int*13)()
            native.bookRead(mine, got)
            assert got[:] == expected, (case, frame, (pressed, released, x, y, back), got[:], expected)
            seen[state[13], half(4)] += 1
            frames += 1
            if done:
                break
        native.bookDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[page, step] > 10 for page in range(2) for step in (1, 2, 3)), seen
    print(f'Matched {frames:,} frames of 300 visits to the picture book')
