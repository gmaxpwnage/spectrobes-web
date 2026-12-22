"""The organiser's screen during a round of a wireless game of 16 in overlay 7, with the library's quicksort."""
import ctypes as c
from collections import Counter, deque
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

WORK, BUFFER, SPRITES, SAVE, SCRATCH = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215E000
RUNNER, WORK_POINTER, LINKED, BUSY = WORK+0x614, 0x020E9A50, 0x0208AB40, 0x0208AA28
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE, MAKE_PICTURE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068, 0x0201CFF4
PROGRAM, NEXT_ROUND, MENU_SCENE = 0x020E56E0, 0x020E4F6C, 0x02074614
TABLE, LIST, BEACON, SEND, CONNECT, SENT = 0x020B41E4, 0x020B3CB0, 0x02024570, 0x0202521C, 0x020252D4, 0x020CA1E4
IGNORED = (0x0201FB50, 0x0201E294, 0x0201E3C4, 0x020CAC98, 0x020CB614, 0x020CB4E0, 0x020CB44C, 0x020CB6A0)
SPRITE_LIST = [(0x020B3880, 0x020E53D4), (0x020B3710, 0x020E5548), (0x020B35A0, 0x020E5824)]
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530


def compare_tournament_organiser(arm, call, native):
    rng = Random(0x0E6A)
    events, decision = [], {'taken': 1}
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        r0, r1, r2, r3 = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        stack = unpack('<3I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 12))
        if pc == SOUND:
            events.append(r2)
        elif pc == 0x02024520:
            events.append(100)
        elif pc == CONNECT:
            assert r0 == 0x020C9FAC
            events.append(101)
        elif pc == BEACON:
            assert (r1, r2, stack[0], stack[1]) == (4, 0x400176, 1, 0)
            events.extend([200, *unpack('<2H', uc.mem_read(r0, 4))])
        elif pc == SEND:
            assert (r0, r1, r2) == (0x020E9A80, 32, SENT)
            events.extend([300, *unpack('<3H', uc.mem_read(r0, 6))])
            result = decision['taken']
        elif pc == TABLE:
            assert (r1, r3, stack[0]) == (SAVE+0x1908, SAVE+0x1680, BUFFER)
            events.extend([500 + r0, r2])
        elif pc == LIST:
            assert (r1, r3, stack[0]) == (half(SAVE+0x167E), SAVE+0x18C0, BUFFER+0xA00)
            events.extend([600 + r0, r2])
        elif pc == ALLOCATE:
            result = BUFFER if r1 >= 0x1000 or r0 >= 0x1000 else SCRATCH
        elif pc in (MAKE_SPRITE, MAKE_PICTURE):
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (SOUND, 0x02024520, CONNECT, BEACON, SEND, TABLE, LIST, ALLOCATE, MAKE_SPRITE, MAKE_PICTURE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (LINKED, 4), (BUSY, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.organiserCreate.restype = c.c_void_p
    native.organiserCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_void_p]
    native.organiserUpdate.argtypes = [c.c_void_p]*6
    native.organiserReport.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int]
    native.organiserSent.argtypes = [c.c_void_p]
    native.organiserClock.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int]
    native.organiserDestroy.argtypes = [c.c_void_p]
    frames, ends, sends, ranks, closes = 0, Counter(), 0, 0, 0

    for case in range(300):
        arm.mem_write(WORK, bytes(0x1400)), arm.mem_write(BUFFER, bytes(0x4800)), arm.mem_write(SPRITES, bytes(0x1000))
        for i, (_, picture) in enumerate(SPRITE_LIST):
            arm.mem_write(SPRITES+76*i, pack('<I', picture))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        guests = rng.sample(range(1, 16), rng.randrange(2, 16))
        members = 1 | sum(1 << s for s in guests)
        started = members & rng.randrange(65536) | 1 if case % 3 == 0 else members
        playing = rng.sample(guests, len(guests) & ~1)
        seated = sum(1 << s for s in playing)
        record[0x314:0x316] = pack('<H', members)
        record[0x3E:0x40] = pack('<H', started)
        record[0x2C0:0x2C2] = pack('<H', seated)
        for slot in range(16):
            at = 0x40+36*slot
            seed = rng.randrange(1, 17) if rng.random() < 0.5 else 16 - slot
            # Scores around the report bonus distinguish the two ranking weights.
            score = rng.choice((0, 1, 9, 15, 17, 31, rng.randrange(65536)))
            record[at+28:at+36] = pack('<4H', slot, score, rng.randrange(3), seed)
        order = rng.sample(guests, len(guests)) + rng.sample([s for s in range(16) if s not in guests], rng.randrange(0, 16 - len(guests)))
        for i in range(16):
            record[0x280+4*i:0x284+4*i] = pack('<I', SAVE+0x1680+36*order[i] if i < len(order) else 0)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        carried = [rng.randrange(2), rng.randrange(120), rng.randrange(120), rng.randrange(102), rng.randrange(32), rng.randrange(32)]
        arm.mem_write(WORK+0x1370, pack('<i', carried[0]))
        arm.mem_write(WORK+0x1350, pack('<3i', *carried[1:4]))
        for at, level in ((108, carried[4]), (220, carried[5])):
            arm.mem_write(DISPLAY+at, pack('<H', level))
        call(START, RUNNER, PROGRAM)
        mine = native.organiserCreate(bytes(record), SAVE, (c.c_int*6)(*carried))
        known = [0]*16
        history = deque([0]*4, maxlen=4)
        linked = members if rng.random() < 0.7 else members & rng.randrange(65536) | 1
        pending_sent = None
        out, got = (c.c_int*18)(), (c.c_int*96)()
        mine_record = (c.c_uint8*RECORD_SIZE)()
        gesture = None
        for frame in range(2500):
            if frame == 1 and rng.random() < 0.7:  # The clock moves on.
                clock = (rng.choice((0, 1, 2, 5, 9, 9, 10)), rng.randrange(60), rng.randrange(60))
                if clock[0] == 9 and rng.random() < 0.6:
                    clock = (9, 59, rng.randrange(30, 60))
                arm.mem_write(BUFFER+0x470C, pack('<3i', *clock))
                native.organiserClock(mine, *clock)
            # Results come in through the library's connection check.
            reported = half(SAVE+0x1902)
            if frame > 0 and rng.random() < 0.03:
                left = [s for s in playing if not reported >> s & 1]
                if left:
                    slot = rng.choice(left)
                    score, won = rng.choice((0, 1, 2, 3, 40000)), rng.randrange(3)
                    arm.mem_write(SAVE+0x1902, pack('<H', reported | 1 << slot))
                    arm.mem_write(SAVE+0x1680+36*slot+0x1E, pack('<2H', score, won))
                    native.organiserReport(mine, slot, score, won)
            if pending_sent is not None:
                pending_sent -= 1
                if pending_sent <= 0:
                    call(SENT)
                    native.organiserSent(mine)
                    pending_sent = None
            reported = half(SAVE+0x1902)
            for slot in range(1, 16):
                if rng.random() < 0.08:
                    lacking = [s for s in range(16) if reported >> s & 1 and not known[slot] >> s & 1]
                    if lacking:
                        known[slot] |= 1 << rng.choice(lacking)
                elif rng.random() < 0.002:
                    known[slot] = rng.randrange(65536)
            history.append(half(WORK+0x12E8))
            states = [history[rng.randrange(len(history))] if rng.random() < 0.998 else rng.choice((63, 64, 65, 0)),
                      half(WORK+0x12EA) if rng.random() < 0.85 else rng.randrange(65536)]
            for slot in range(1, 16):
                states += [63 if rng.random() < 0.93 else rng.choice((0, 64, 66)), known[slot] if rng.random() < 0.97 else reported]
            if rng.random() < 0.01:
                linked = rng.choice((members, members, 1, 3, members & rng.randrange(65536) | 1))
            if gesture is None and rng.random() < 0.08:
                target = rng.random()
                if target < 0.3:
                    point = (rng.choice((143, 144, 207, 208, rng.randrange(140, 212))), rng.randrange(0, 36))
                elif target < 0.55:
                    point = (rng.choice((127, 128, 239, 240, rng.randrange(124, 244))), rng.randrange(0, 36))
                elif target < 0.75:
                    point = (rng.choice((240, rng.randrange(240, 256))), rng.choice((55, 56, 63, 64, 100, 181, 182, 189, 190)))
                else:
                    point = (rng.randrange(256), rng.randrange(192))
                gesture = [point, rng.randrange(1, 20), True]
            if gesture is not None:
                (x, y), left, first = gesture
                pressed, held = int(first), 1
                gesture[2] = False
                if rng.random() < 0.2:
                    y = max(0, min(191, y + rng.randrange(-15, 16)))
                    gesture[0] = (x, y)
                gesture[1] -= 1
                if gesture[1] <= 0:
                    gesture = None
            else:
                pressed, held, x, y = 0, 0, rng.randrange(256), rng.randrange(192)
            turn = rng.random() < 0.01
            can_send = rng.random() < 0.8
            decision['taken'] = int(rng.random() < 0.7)
            arm.mem_write(LINKED, pack('<H', linked)), arm.mem_write(BUSY, pack('<i', 0 if can_send else 1))
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', rng.choice((256, 512)) if turn else 0))
            arm.mem_write(WORK+0x12A2, b''.join(pack('<H', v) for v in states))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAM
            if ours:
                for i, (update, _) in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            n = native.organiserUpdate(mine, (c.c_int*8)(pressed, held, x, y, turn, linked, can_send, decision['taken']),
                                       (c.c_uint16*32)(*states), got, out, mine_record)
            assert got[:n] == events, (case, frame, got[:n], events)
            if 300 in events:
                sends += 1
                if decision['taken'] and pending_sent is None:
                    pending_sent = rng.randrange(1, 20)
            ranks += any(e >= 600 for e in events[::2])
            closes += events.count(101)
            exit = 0
            if not ours:
                if signed(RUNNER) == NEXT_ROUND:
                    exit = 1
                else:
                    exit = 2
                    assert signed(WORK+4) == MENU_SCENE and signed(SAVE+0x1640) == 0x020E57E8
            expected = [signed(RUNNER+8) if ours else 4, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x135C),
                        signed(WORK+0x1370), signed(WORK+0x1350), signed(WORK+0x1354), signed(WORK+0x1358),
                        signed(BUFFER+0x4708), half(BUFFER+0x4704), signed(BUFFER+0x470C), signed(BUFFER+0x4710),
                        signed(BUFFER+0x4714), half(WORK+0x12E8), half(WORK+0x12EA),
                        *(half(DISPLAY+at) & 31 for at in (108, 220))]
            if exit:
                expected[9:14] = out[9:14]  # The next program has the buffer.
            assert out[:] == expected, (case, frame, (pressed, held, x, y, turn, linked, can_send), states[:2], out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, wrong[:12]))
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.organiserDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[1] > 20 and ends[2] > 20 and closes > 20, (ends, closes)
    print(f'Matched {frames:,} frames of 300 rounds watched by the organiser with {sends} reports passed on, '
          f'{closes} closings and {ranks} rankings: {ends[1]} next rounds and {ends[2]} ends of the game')
