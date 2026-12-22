"""Frame replays of the two trade offer programs, including list controls and exits."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
from trade_offers_reference import (WORK, SAVE, DISPLAY, PEN, KEYS, SOUND, SAVE_POINTER, WORK_POINTER, BUFFER,
                                    SEND, MESSAGE, QUESTION, PACKET, SOURCE, DRAW, SPECIES_ROW, PART_ROW)
from trade_menu_reference import OFFERS, PROGRAMS, RUN, START, RUNNER, ALLOCATE, FREE
from collection_reference import TIMER_START, TIMER

STORAGE, SCRATCH, CONTROLS = 0x02190000, 0x021C0000, 0x0215A000
BAR = CONTROLS+4*76
LISTEN = 0x02025280


def compare_trade_scene(arm, call, native, rom):
    rng = Random(0xB480C)
    bank = rom.getFileByName('PackData/_out_US.pck')

    def table(number):
        start, end = unpack('<2I', arm.mem_read(0x0205F8B8+4*number, 8))
        return bytes(bank[start:end])

    species, parts = table(0x7D2), table(2000)
    events, exits = [], Counter()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        nonlocal heap
        result = 0
        r0, r1 = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == QUESTION:
            events.append(100)
        elif pc == MESSAGE:
            events.append(r1)
        elif pc == SEND:
            events.append(102)
            result = taken
        elif pc == LISTEN:
            assert r0 in (0, 0x020CA0F0)
            events.append(200 if r0 else 201)
        elif pc == SPECIES_ROW:
            pos = 80*(r1-(1 if r1 < 101 else 79 if r1 < 201 else 157 if r1 < 301 else 232))
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), species[pos:pos+80])
        elif pc == PART_ROW:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), parts[54*(r1-1):54*r1])
        elif pc == TIMER:
            result = 55
        elif pc == ALLOCATE:
            if r1 == 0x9968:
                result = BUFFER
            else:
                result, heap = heap, heap+((r1+31) & ~31)
                assert heap < 0x021E0000
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    # Rendering and asset binding are external. Run setup, the real inventory
    # and packet routines, the decision loop and each interactive sprite.
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (*DRAW, SOUND, MESSAGE, QUESTION, SEND, LISTEN, SPECIES_ROW, PART_ROW, ALLOCATE, FREE, TIMER_START, TIMER,
              0x02023810, 0x020B6148, 0x020B52F4, 0x020B5268, 0x020CB6A0)]
    arm.ctl_flush_tb()
    saved = [(at, bytes(arm.mem_read(at, n))) for at, n in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224), (PEN, 24), (KEYS, 16), (PACKET, 64))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.tradeSceneCreate.restype = c.c_void_p
    native.tradeSceneCreate.argtypes = [c.c_void_p, c.c_char_p, c.c_int, c.c_char_p, c.c_void_p, c.c_void_p, c.c_void_p]
    native.tradeSceneFrame.argtypes = [c.c_void_p]*6
    native.tradeSceneDestroy.argtypes = [c.c_void_p]
    frames = refusals = 0
    for case in range(72):
        category, hosting, returning = case % 3, case//3 % 2, case//6 % 2
        heap = SCRATCH
        arm.mem_write(WORK, bytes(0x1400))
        arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(BUFFER, bytes(0x9968))
        arm.mem_write(PACKET, bytes(64))
        arm.mem_write(CONTROLS, bytes(7*76))
        arm.mem_write(BAR+24, pack('<i', 48 << 16))
        for i, picture in enumerate((0x020E3C70, 0x020E3D24, 0x020E3B38, 0x020E3BEC, 0x020E3C10, 0x020E3A90, 0x020E3D30)):
            arm.mem_write(CONTROLS+76*i, pack('<I', picture))
            arm.mem_write(CONTROLS+76*i+52, pack('<I', i))
        initial = [category, hosting, returning, rng.randrange(32), rng.randrange(32)]
        storage, counts, fossils = (c.create_string_buffer(n) for n in (16384, 140, 396))
        mine = native.tradeSceneCreate((c.c_int*5)(*initial), species, len(species), parts, storage, counts, fossils)
        arm.mem_write(STORAGE, storage.raw)
        arm.mem_write(SAVE+0x1120, pack('<I', STORAGE))
        arm.mem_write(SAVE+0x1478, counts.raw)
        arm.mem_write(SAVE+0x12E8, fossils.raw)
        arm.mem_write(SAVE+0x164A, pack('<H', hosting))
        arm.mem_write(SAVE+0x1B18, pack('<2I', category, returning))
        for at, value in zip((108, 220), initial[3:]):
            arm.mem_write(DISPLAY+at, pack('<H', value))
        call(START, RUNNER, OFFERS[hosting])
        out, got, sent = (c.c_int*32)(), (c.c_int*20)(), c.create_string_buffer(64)
        packet = (storage.raw[640:704], pack('<I60x', 45), pack('<HBB60x', 522, 96, 0))[category]
        refused = False
        tick = 0
        for frame in range(600):
            events.clear()
            taken, complete, incoming = True, -1, None
            phase, pen = read(BUFFER), read(BUFFER+4)
            x, y, old_x, old_y = 0, 0, 129, 17
            pressed, held, released, keys = 0, 0, 0, 0
            words = [37, 37]
            if read(RUNNER+8) == 2:
                tick += 1
                if phase == 6:
                    keys = 1
                elif phase == 7:
                    words = [41, 41]
                elif phase == 2:
                    keys = 1 if (case//12 % 3 == 1 and not refused) or read(WORK+0x1374) else 32
                elif phase in (3, 4):
                    words = [39, 39]
                    if phase == 4:
                        words[0 if hosting else 1] = 40
                        refused = True
                        refusals += 1
                elif phase == 0:
                    if tick < 38:
                        if not pen:
                            pressed = held = 1
                            x, y = rng.choice(((246, 42), (246, 187), (246, rng.randrange(48, 182)),
                                               (rng.randrange(96), 10), (rng.randrange(240), 89)))
                        else:
                            released, old_x = 1, 0
                    elif tick < 95 and read(BUFFER+0x25A0):
                        if pen:
                            released = 1
                        else:
                            pressed = held = 1
                            x, y = 246, 48
                    elif case//12 % 3 == 2:
                        words = [38, 37]
                    elif pen:
                        released = 1
                    elif read(WORK+0x1300):
                        complete = 1
                        call(0x020CA148, complete)
                        incoming = packet
                        arm.mem_write(SOURCE, packet)
                        call(0x020CA0F0, 0, SOURCE, 64)
                    elif not read(WORK+0x1308):
                        pressed = held = 1
                        x, y = rng.randrange(240), rng.randrange(38, 160)
            arm.mem_write(WORK+0x12A2, pack('<3H', words[0], 0, words[1]))
            arm.mem_write(PEN+2, pack('<H12x4H', held | pressed << 2 | released << 3, x, y, old_x, old_y))
            arm.mem_write(KEYS+10, pack('<H2xH', 0, keys))
            call(RUN, WORK, RUNNER)
            exit = 0
            if read(WORK+4) == 0x020748E4:
                assert read(SAVE+0x163C) == OFFERS[hosting]
                exit = 2
            elif read(RUNNER) == PROGRAMS[hosting]:
                exit = 1
            else:
                if category == 0:
                    for i in range(4):
                        call(0x020BC548, WORK, CONTROLS+76*i)
                for i, update in enumerate((0x020BC2F0, 0x020BC178, 0x020BC040)):
                    call(update, WORK, BAR+76*i)
            inputs = [pressed, held, released, x, y, old_x, old_y, keys, 0, *words, complete, taken]
            n = native.tradeSceneFrame(mine, (c.c_int*13)(*inputs), incoming, out, got, sent)
            expected = [5 if exit else read(RUNNER+8), exit, read(BUFFER), read(BUFFER+4), read(BUFFER+8),
                        *(read(BUFFER+at) for at in (0x2590, 0x2594, 0x2598, 0x25A0, 0x25A8, 0x9964)),
                        *(read(WORK+at) for at in (0x1374, 0x1300, 0x1304, 0x1308, 0x1310, 0x1314)),
                        half(WORK+0x12E8), read(WORK+0x62C), read(WORK+0x634), half(DISPLAY+108) & 31,
                        half(DISPLAY+220) & 31, read(BUFFER+0x259C), read(BAR+24) >> 16, read(SAVE+0x1B1C),
                        read(BUFFER+0x2584), read(BUFFER+0x2588), read(BUFFER+0x25A4),
                        *(read(CONTROLS+76*i+24) for i in range(4))]
            assert got[:n] == events, (case, frame, inputs, got[:n], events)
            assert out[:] == expected, (case, frame, inputs, [(i,a,b) for i,(a,b) in enumerate(zip(out, expected)) if a != b])
            assert sent.raw == arm.mem_read(PACKET, 64), (case, frame, 'packet')
            frames += 1
            if exit:
                exits[category, hosting, exit] += 1
                break
        native.tradeSceneDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, value in saved:
        arm.mem_write(at, value)
    arm.ctl_flush_tb()
    assert len(exits) == 12 and sum(exits.values()) == 72 and refusals, (exits, refusals)
    print(f'Matched {frames:,} frames in 72 trade offer visits including {refusals} refusals')
