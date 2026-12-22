"""A left-out guest's screen during a round of a wireless game of 16 in overlay 7, with the organiser's reports."""
import ctypes as c
from collections import Counter, deque
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

WORK, BUFFER, SPRITES, SAVE, PACKET = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215F000
RUNNER, WORK_POINTER = WORK+0x614, 0x020E9A50
KEYS, SAVE_POINTER, DISPLAY = 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE, MAKE_PICTURE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068, 0x0201CFF4
PROGRAM, NEXT_ROUND, MENU_SCENE, TABLE, RECEIVE = 0x020E59B0, 0x020E5074, 0x02074614, 0x020B4034, 0x020CA174
IGNORED = (0x0201FB50, 0x0201E294, 0x0201E3C4, 0x020CAC98, 0x020CB614, 0x020CB4E0, 0x020CB44C, 0x020CB6A0)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530


def compare_tournament_spectator(arm, call, native):
    rng = Random(0x5BEC)
    events = []
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        r0, r1, r2, r3 = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        if pc == SOUND:
            events.append(r2)
        elif pc == 0x02024520:
            events.append(100)
        elif pc == TABLE:
            last = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]
            assert (r1, r3) == (SAVE+0x1908, SAVE+0x1680) and last in (BUFFER+0xA00, BUFFER+0x1A0C, BUFFER+0x240C), hex(last)
            events.extend([500 + r0, r2])
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc in (MAKE_SPRITE, MAKE_PICTURE):
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (SOUND, 0x02024520, TABLE, ALLOCATE, MAKE_SPRITE, MAKE_PICTURE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.spectatorCreate.restype = c.c_void_p
    native.spectatorCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_int, c.c_int, c.c_int]
    native.spectatorUpdate.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_void_p, c.c_void_p, c.c_void_p]
    native.spectatorReceive.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int]
    native.spectatorDestroy.argtypes = [c.c_void_p]
    frames, ends, heard = 0, Counter(), 0

    for case in range(300):
        arm.mem_write(WORK, bytes(0x1400)), arm.mem_write(BUFFER, bytes(0x4800)), arm.mem_write(SPRITES, bytes(0x1000))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(0x40)
        record[0x308:0x30C] = pack('<I', case % 2)  # Index into the mode's picture table.
        page, top, bottom = rng.randrange(2), rng.randrange(32), rng.randrange(32)
        arm.mem_write(WORK+0x1370, pack('<i', page))
        for at, level in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', level))
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        call(START, RUNNER, PROGRAM)
        mine = native.spectatorCreate(bytes(record), SAVE, page, top, bottom)
        history = deque([0]*4, maxlen=4)
        out, got = (c.c_int*10)(), (c.c_int*32)()
        mine_record = (c.c_uint8*RECORD_SIZE)()
        late = rng.randrange(50, 1500)
        for frame in range(2000):
            if frame > 0 and rng.random() < 0.04:
                slot, won, score = rng.randrange(16), rng.randrange(3), rng.choice((0, 1, 5, 40000))
                size = 32 if rng.random() < 0.95 else rng.choice((0, 16, 31))
                arm.mem_write(PACKET, pack('<3H', slot, won, score))
                call(RECEIVE, 0, PACKET, size)
                if size == 32:
                    native.spectatorReceive(mine, slot, won, score)
                    heard += 1
            history.append(half(WORK+0x12E8))
            command = rng.choice((64, 65, 64)) if frame > late and rng.random() < 0.05 else rng.choice((63, 63, 0, 66))
            states = [command, rng.randrange(65536)]
            for slot in range(1, 16):
                states += [63 if rng.random() < 0.95 else rng.choice((0, 64, history[0])), rng.randrange(65536)]
            turn = rng.random() < 0.02
            arm.mem_write(KEYS+14, pack('<H', rng.choice((256, 512)) if turn else 0))
            arm.mem_write(WORK+0x12A2, b''.join(pack('<H', v) for v in states))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAM
            n = native.spectatorUpdate(mine, turn, (c.c_uint16*32)(*states), got, out, mine_record)
            assert got[:n] == events, (case, frame, got[:n], events)
            exit = 0
            if not ours:
                if signed(RUNNER) == NEXT_ROUND:
                    exit = 1
                else:
                    exit = 2
                    assert signed(WORK+4) == MENU_SCENE and signed(SAVE+0x1640) == 0x020E57E8
            expected = [signed(RUNNER+8) if ours else 4, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x1370),
                        half(BUFFER+0x4704), half(WORK+0x12E8), half(WORK+0x12EA), *(half(DISPLAY+at) & 31 for at in (108, 220))]
            if exit:
                expected[5] = out[5]  # The next program has the buffer.
            assert out[:] == expected, (case, frame, turn, states[:4], out[:], expected)
            assert signed(WORK+0x630) == 2 or frame == 0 and not ours
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, wrong[:12]))
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.spectatorDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[1] > 20 and ends[2] > 20, ends
    print(f'Matched {frames:,} frames of 300 rounds watched by a left-out guest with {heard} reports heard: '
          f'{ends[1]} next rounds and {ends[2]} ends of the game')
