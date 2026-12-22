"""Overlay 7 commands between rounds, spectator fade and link shutdown."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1

WORK, SAVE, DISPLAY = 0x02140000, 0x02180000, 0x02089C10
SAVE_POINTER, WORK_POINTER = 0x02089AF4, 0x020E9A50
ADVANCE, SWITCH, POLL = 0x020CBE64, 0x020CBE7C, 0x02025D64
PEN, LIST = 0x02089BD4, 0x020B3CB0
REQUESTS = (0x020252C4, 0x02024520, 0x02024FC8, 0x02025058)


def compare_intermission(arm, call, native):
    rng = Random(0xAB8B4)
    entries = (0x020AB8B4, 0x020AA6D0, 0x020AA54C, 0x020AA740)
    saved = [(at, bytes(arm.mem_read(at, size))) for at, size in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224), (PEN, 20))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))

    def stub(uc, pc, size, user):
        nonlocal event, forward, redraw
        if pc == LIST:
            redraw = [uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)]
        if pc in REQUESTS:
            event = REQUESTS.index(pc) + 1
            if event == 1:
                assert uc.reg_read(UC_ARM_REG_R0) == 0
        if pc == ADVANCE:
            forward = 1
        if pc == SWITCH:
            forward = {0x020E5B18: 2, 0x020E4FE4: 3}[uc.reg_read(UC_ARM_REG_R1)]
        uc.reg_write(UC_ARM_REG_R0, state if pc == POLL else 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (*REQUESTS, ADVANCE, SWITCH, POLL, LIST, 0x020CB6A0)]
    arm.ctl_flush_tb()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    for case in range(4000):
        stage = case % 4
        result = -1 if stage in (0, 3) else rng.randrange(2)
        delay, timeout = rng.choice((0, 0, 1, 40)), rng.choice((0, 1, 1800))
        top, bottom = (rng.choice((31, 30, rng.randrange(32))) for _ in range(2))
        rounds, current, state = rng.randrange(1, 8), rng.randrange(7), rng.randrange(7)
        words = [rng.choice((68, 69, 70, 71)), rng.randrange(65536)]
        for _ in range(15):
            words.extend((rng.choice((68, 68, 68, 68, 0)), 0))
        arm.mem_write(WORK, bytes(0x1400))
        arm.mem_write(WORK+0x62C, pack('<4i', result, 2, delay, timeout))
        arm.mem_write(WORK+0x12A2, pack('<32H', *words))
        arm.mem_write(SAVE+0x1678, pack('<B4xB', rounds, current))
        arm.mem_write(SAVE+0x1B60, pack('<ii', 3, 1))
        for at, value in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', value))
        data = (c.c_int*24)(result, delay, timeout, top, bottom, rounds, current, 3, 1, state)
        if stage == 3:
            drag, drawn, scroll = rng.choice((0, 0, 0, 2, 3, 4)), rng.randrange(120), rng.randrange(120)
            members, pressed, held = rng.randrange(65536), rng.randrange(2), rng.randrange(2)
            x, y = rng.choice((239, 240, 255)), rng.choice((55, 56, 63, 64, 181, 182, 189, 190))
            data[12:20] = drag, drawn, members, scroll, pressed, held, x, y
            arm.mem_write(WORK+0x1350, pack('<4i', scroll, drawn, 0, drag))
            arm.mem_write(SAVE+0x167E, pack('<H', members))
            arm.mem_write(PEN+2, pack('<H12x2H', held | pressed << 2, x, y))
            redraw = [-1, -1]
        event = forward = 0
        call(entries[stage], WORK)
        native.intermissionStep(stage, data, (c.c_uint16*32)(*words))
        if read(WORK+4) == 0x02074614:
            assert read(SAVE+0x1640) == 0x020E57E8
            forward = 1
        expected = [read(WORK+at) for at in (0x62C, 0x634, 0x638)]
        expected.extend(read(DISPLAY+at) & 31 for at in (108, 220))
        expected.extend((rounds, arm.mem_read(SAVE+0x167D, 1)[0], read(SAVE+0x1B60),
                         read(SAVE+0x1B64), state, forward, event))
        if stage == 3:
            offsets = [unpack('<h', arm.mem_read(DISPLAY+at, 2))[0] for at in (26, 30)]
            assert offsets[0] == offsets[1]
            expected.extend((read(WORK+0x135C), read(WORK+0x1354), members, scroll, pressed, held,
                             x, y, read(WORK+0x12E8) & 65535, *redraw, offsets[0]))
        assert data[:len(expected)] == expected, (case, words[:2], data[:], expected)
    for hook in hooks:
        arm.hook_del(hook)
    for at, value in saved:
        arm.mem_write(at, value)
    arm.ctl_flush_tb()
    print('Matched 4,000 intermission command, spectator list, fade and spectator departure steps')


def replay_intermission(arm, call, native):
    from collections import Counter
    from tournament_fixture import start_screen
    from unicorn.arm_const import UC_ARM_REG_R2
    from tournament_organiser_reference import (RUN, RUNNER, KEYS, ALLOCATE, SOUND, MAKE_SPRITE, IGNORED,
                                               SPRITE_LIST, SPRITES, SCRATCH, RECORD, RECORD_SIZE)

    programs = (0x020E5074, 0x020E4F6C)
    tables, finals = (0x020E5B18, 0x020E5104), (0x020E4FE4, 0x020E56F8)
    linked, open_question, draw_text = 0x02025D74, 0x02006424, 0x020CB614
    rng = Random(0xAAED4)
    events, exits = [], Counter()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        value = 0
        if pc == POLL:
            value = state
        elif pc == linked:
            value = mask
        elif pc == LIST:
            events.extend([600 + uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)])
            assert uc.reg_read(UC_ARM_REG_R2) == 0
        elif pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS.index(pc))
        elif pc == open_question:
            events.append(200)
        elif pc == draw_text and frame:
            events.append(201)
        elif pc == MAKE_SPRITE:
            value = SPRITES + 0x800
        elif pc == ALLOCATE:
            value = SCRATCH
        uc.reg_write(UC_ARM_REG_R0, value)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (*REQUESTS, POLL, linked, LIST, SOUND, open_question, MAKE_SPRITE, ALLOCATE, *IGNORED,
              0x020426A4, 0x02020E08, 0x0201E184, 0x02021C3C, 0x02020E98)]
    arm.ctl_flush_tb()
    saved = [(at, bytes(arm.mem_read(at, size))) for at, size in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224), (PEN, 20), (KEYS, 16))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.intermissionCreate.restype = c.c_void_p
    native.intermissionCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_void_p]
    native.intermissionFrame.argtypes = [c.c_void_p]*6
    native.intermissionDestroy.argtypes = [c.c_void_p]
    frames = 0
    for case in range(240):
        role = case % 2
        record, initial, members, _ = start_screen(arm, call, rng, case, role, programs[role], 68)
        mine = native.intermissionCreate(bytes(record), SAVE, (c.c_int*8)(*initial))
        out, got, save = (c.c_int*15)(), (c.c_int*32)(), (c.c_uint8*RECORD_SIZE)()
        command = 68
        for frame in range(2100):
            mask = rng.choice((members, members, 1))
            state = 5 if case in (0, 1) else rng.randrange(7)
            pressed, held = rng.randrange(2), rng.randrange(2)
            x = rng.choice((143, 144, 207, 208, 239, 240, 255))
            y = rng.choice((1, 2, 23, 24, 33, 34, 55, 56, 63, 64, 115, 181, 182, 189, 190))
            keys = rng.choice((0, 0, 0, 1, 2, 16, 32, 33, 3))
            if frame > 60 or case in (0, 1):
                command = 69 if case % 4 < 2 else 70
            elif role and rng.random() < 0.3:
                command = half(WORK+0x12E8)
            words = [command, mask]
            for _ in range(15):
                words.extend((68 if rng.random() < 0.9 else 0, 0))
            arm.mem_write(WORK+0x12A2, pack('<32H', *words))
            arm.mem_write(PEN+2, pack('<H12x2H', held | pressed << 2, x, y))
            arm.mem_write(KEYS+14, pack('<H', keys))
            events.clear()
            call(RUN, WORK, RUNNER)
            program = read(RUNNER)
            exit = 0
            if program == programs[role] and read(WORK) != 1:
                for i, (update, _) in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            elif program in (tables[role], finals[role]):
                exit = 2 if program == tables[role] else 3
            else:
                assert read(WORK+4) == 0x02074614 and read(RECORD) == 0x020E57E8, (case, frame, hex(program))
                exit = 1
            inputs = (c.c_int*7)(pressed, held, x, y, keys, mask, state)
            count = native.intermissionFrame(mine, inputs, (c.c_uint16*32)(*words), out, got, save)
            assert got[:count] == events, (case, frame, inputs[:], got[:count], events)
            expected = [4 if exit else read(RUNNER+8), exit, *(read(WORK+at) for at in
                        (0x62C, 0x634, 0x638, 0x135C, 0x1374, 0x1350, 0x1354, 0x1358)),
                        half(WORK+0x12E8), half(WORK+0x12EA), half(DISPLAY+108) & 31, half(DISPLAY+220) & 31,
                        unpack('<h', arm.mem_read(DISPLAY+26, 2))[0]]
            assert half(DISPLAY+26) == half(DISPLAY+30)
            assert out[:] == expected, (case, frame, inputs[:], out[:], expected)
            theirs = arm.mem_read(RECORD, RECORD_SIZE)
            assert bytes(save)[4:] == theirs[4:], (case, frame, [hex(i) for i in range(4, RECORD_SIZE) if save[i] != theirs[i]])
            frames += 1
            if exit:
                exits[role, exit] += 1
                break
        native.intermissionDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, value in saved:
        arm.mem_write(at, value)
    arm.ctl_flush_tb()
    assert len(exits) == 6 and sum(exits.values()) == 240, exits
    print(f'Matched {frames:,} frames of 240 tournament intermissions with {sum(exits[r, 1] for r in range(2))} quits')
