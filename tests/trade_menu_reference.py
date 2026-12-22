"""The three-way trade menu and its wireless handshake (ASUE overlay 7)."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2
from tournament_link_reference import (WORK, BUFFER, SPRITES, SAVE, RUNNER, WORK_POINTER, PEN, SAVE_POINTER,
                                       RUN, START, ALLOCATE, MAKE_SPRITE, SETTERS, RECORD, RECORD_SIZE)
from tournament_organiser_reference import KEYS, SOUND, DISPLAY

PROGRAMS = (0x020E50A4, 0x020E508C)
OFFERS = (0x020E4E58, 0x020E5BC0)
POLL, MASK, TEXT, FREE = 0x02025D64, 0x02025D74, 0x020CB614, 0x0201FB50
LOAD, ANIMATE, RELEASE = 0x020CBBF8, 0x020C9B3C, 0x020CB9DC
REQUESTS = {0x02024520: 100, 0x02025C7C: 101, 0x0202514C: 102, 0x02024FC8: 104, 0x02025058: 105}
IGNORED = (0x0201E294, 0x020CAC98, 0x020CB44C, 0x020CB6A0, 0x020426A4, 0x02019590, 0x02019568,
           0x020C9BB8, 0x02025AAC, 0x0204C748)


def compare_trade_menu(arm, call, native):
    rng = Random(0xBE324)
    events, exits, categories = [], Counter(), Counter()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        r0, r1, r2 = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        value = 0
        if pc == POLL:
            value = state
        elif pc == MASK:
            value = mask
        elif pc == TEXT:
            events.append(r0)
        elif pc == SOUND:
            events.append(r2)
        elif pc in REQUESTS:
            events.append(REQUESTS[pc])
        elif pc == 0x02025D84:
            assert r0 == r1 == 0
            events.append(200)
        elif pc == 0x02024C80:
            assert r0 == r1 == 0
            events.append(300+r2)
        elif pc == 0x02024D28:
            events.append(400+r0)
        elif pc in SETTERS:
            events.append(r0)
        elif pc == 0x020252D4:
            assert r0 == 0x02024B4C
            events.append(106)
        elif pc == 0x020252C4:
            if r0 == 0:
                events.append(103)
            else:
                assert r0 == 0x02024BDC and events[-1] == 106
        elif pc == 0x02025280:
            assert r0 == 0x020CA0F0
            events.append(107)
        elif pc == 0x020254F4:
            assert r0 == 4
            events.append(500)
        elif pc == 0x02026960:
            assert (r0, r1, r2) == (5, SAVE+0x1644, 0)
            events.extend([501, *uc.mem_read(r1, 6)])
        elif pc == FREE and r0 == 4:
            assert r1 == SPRITES+0xF00
            events.append(502)
        elif pc == ALLOCATE:
            value = BUFFER
        elif pc == MAKE_SPRITE:
            value = SPRITES
        elif pc == ANIMATE:
            uc.mem_write(r2+12, pack('<I', SPRITES+0x100+(r2-BUFFER)))
        elif pc == RELEASE and r1 < BUFFER+0x42C:
            events.append(700+(r1-BUFFER)//324)
        uc.reg_write(UC_ARM_REG_R0, value)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (POLL, MASK, TEXT, SOUND, *REQUESTS, *SETTERS, 0x02025D84, 0x02024C80, 0x02024D28, 0x020252D4,
              0x020252C4, 0x02025280, 0x020254F4, 0x02026960, FREE, ALLOCATE, MAKE_SPRITE, LOAD, ANIMATE, RELEASE, *IGNORED)]
    arm.ctl_flush_tb()
    saved = [(at, bytes(arm.mem_read(at, n))) for at, n in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (KEYS, 16), (PEN, 20), (DISPLAY, 224), (SAVE+0x1120, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.tradeMenuCreate.restype = c.c_void_p
    native.tradeMenuCreate.argtypes = [c.c_char_p, c.c_void_p]
    native.tradeMenuFrame.argtypes = [c.c_void_p]*6
    native.tradeMenuDestroy.argtypes = [c.c_void_p]
    frames = 0
    for case in range(300):
        role = case % 2
        arm.mem_write(WORK, bytes(0x1400))
        arm.mem_write(BUFFER, bytes(0x2400))
        record = bytearray(rng.randbytes(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(64)
        record[0x308:0x30C] = pack('<I', 1)
        arm.mem_write(RECORD, bytes(record))
        initial = [role, rng.randrange(32), rng.randrange(32), 0, rng.randrange(4), rng.randrange(2)]
        arm.mem_write(SAVE+0x1120, pack('<I', SPRITES+0xF00 if initial[5] else 0))
        for at, level in zip((108, 220), initial[1:3]):
            arm.mem_write(DISPLAY+at, pack('<H', level))
        arm.mem_write(WORK+0x12E8, pack('<2H', *initial[3:5]))
        call(START, RUNNER, PROGRAMS[role])
        mine = native.tradeMenuCreate(bytes(record), (c.c_int*6)(*initial))
        out, got, save = (c.c_int*10)(), (c.c_int*64)(), (c.c_uint8*RECORD_SIZE)()
        for frame in range(2100):
            step = read(RUNNER+8)
            state = rng.choice((0, 1, 3, 4, 5, 5, 7, 8))
            mask = rng.choice((1, 3, 3))
            if case < 2 or (case < 4 and step == 5):
                state = 5 if step == 5 else 1
            pressed, back = rng.randrange(2), rng.random() < 0.025
            x = rng.choice((111, 112, 207, 208, 239, 240, 255))
            y = rng.choice((0, 23, 24, 39, 40, 71, 72, 95, 96, 127, 128, 151, 152, 183, 184))
            command, guest = rng.choice((31, 31, 0)), rng.choice((31, 31, 0))
            if step >= 4:
                command = half(WORK+0x12E8) if role else rng.choice((32, 33, 34, 35, 36, 37))
                if case in (2, 3):
                    command = 36
                guest = rng.choice((31, 32, 32))
            words = [command, 3, guest, 0] + [0]*28
            arm.mem_write(WORK+0x12A2, pack('<32H', *words))
            arm.mem_write(PEN+2, pack('<H12x2H', pressed*4, x, y))
            arm.mem_write(KEYS+14, pack('<H', int(back)*2))
            events.clear()
            call(RUN, WORK, RUNNER)
            if step == 0:
                for i in range(3):
                    pos = unpack('<3i', arm.mem_read(BUFFER+324*i+0x5C, 12))
                    assert pos == unpack('<3i', arm.mem_read(BUFFER+324*i+0x488, 12))
                    events.extend([600+i, *pos, read(read(BUFFER+0x804+32*i))])
            inputs = (c.c_int*6)(back, pressed, x, y, mask, state)
            n = native.tradeMenuFrame(mine, inputs, (c.c_uint16*32)(*words), out, got, save)
            assert got[:n] == events, (case, frame, step, got[:n], events)
            exit = 0
            if read(WORK) == 1:
                assert read(WORK+4) == 0x02074614 and read(RECORD) == 0x020E57E8
                exit = 3
            elif read(RUNNER+8) == 6 or read(RUNNER) != PROGRAMS[role]:
                target = read(RUNNER+12) if read(RUNNER) == PROGRAMS[role] else read(RUNNER)
                exit = {0x020E57E8: 1, OFFERS[role]: 2}[target]
            finished = exit == 3 or read(RUNNER) != PROGRAMS[role]
            expected = [7 if finished else read(RUNNER+8), read(WORK+0x62C), read(WORK+0x638), read(WORK+0x634),
                        half(WORK+0x12E8), half(WORK+0x12EA), half(DISPLAY+108) & 31, half(DISPLAY+220) & 31,
                        int(bool(read(SAVE+0x1120))), exit]
            assert out[:] == expected, (case, frame, step, inputs[:], words[:4], out[:], expected)
            assert bytes(save)[4:] == arm.mem_read(RECORD+4, RECORD_SIZE-4), (case, frame, step)
            frames += 1
            if finished:
                exits[role, exit] += 1
                if exit == 2:
                    categories[role, read(SAVE+0x1B18)] += 1
                break
        native.tradeMenuDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in saved:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert sum(exits.values()) == 300 and len(exits) == len(categories) == 6, (exits, categories)
    print(f'Matched {frames:,} trade menu frames, {sum(categories.values())} selections and {exits[0,3]+exits[1,3]} timeouts')
