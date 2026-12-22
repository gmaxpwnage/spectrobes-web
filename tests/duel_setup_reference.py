"""The menu before each round of a one-on-one wireless battle in overlay 7, for the host and the guest."""
import ctypes as c
from collections import Counter, deque
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

WORK, BUFFER, SPRITES, SAVE = 0x02140000, 0x02150000, 0x02158000, 0x02180000
RUNNER, WORK_POINTER, WIRELESS, LINKED, SENT, RECEIVED = WORK+0x614, 0x020E9A50, 0x0208AA14, 0x0208AB40, 0x020E9A4C, 0x020EAB60
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068
PROGRAMS = {True: 0x020E4F00, False: 0x020E4F3C}
KIND, LIMIT, BUILD, UNLOCK = 0x02024C80, 0x02024D28, 0x020168A0, 0x020252C4
# Requests as DuelSetup::Request: reset, prepare, undescribe, host, join, retry, end, disconnect, then unlock from
# UNLOCK, the transfer's opening (both sides), sending the team, listening and closing.
REQUESTS = {0x02024520: 0, 0x02025C7C: 1, 0x02025D84: 2, 0x020254F4: 3, 0x02026960: 4, 0x0202514C: 5, 0x02024FC8: 6,
            0x02025058: 7, 0x02050CB0: 9, 0x02050BE8: 9, 0x02051338: 10, 0x02051248: 11, 0x02051274: 12}
IGNORED = (0x0201FB50, 0x0201E294, 0x020CB614, 0x020CB4E0, 0x020CB44C, 0x020CB6A0, 0x02024D08, 0x02024CF8, 0x02024CE8,
           0x02024CD8, 0x02024CC8, 0x02025AAC, 0x0204C748, 0x020CAC98, 0x020252D4, 0x02024630, 0x0202523C, 0x02050B24,
           0x02041830, 0x02041844, 0x020C2B58, 0x020C2F40, 0x020C2E64, 0x020C2BE4)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530
EXITS = {0x02074614: 1, 0x0207495C: 2, 0x02074DD0: 3, 0x020740B0: 4, 0x02073E1C: 5}


def compare_duel_setup(arm, call, native):
    rng = Random(0xD0E1)
    events, case_state = [], {}
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        r0, r1 = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS[pc])
            if pc == 0x02025D84:
                assert r0 == 0 and r1 == 0
            elif pc == 0x020254F4:
                assert r0 == 4
            elif pc == 0x02026960:
                assert r0 == 5 and r1 == SAVE+0x1644
            elif pc == 0x02051338:
                assert uc.reg_read(UC_ARM_REG_R3) == SAVE + (0x990 if case_state['hosting'] else 0xD08)
                assert unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0] == 888
            elif pc == 0x02051248:
                assert r0 == (2 if case_state['hosting'] else 1)
        elif pc == UNLOCK:
            if r0 == 0:
                events.append(108)
        elif pc == KIND:
            events.append(200 + uc.reg_read(UC_ARM_REG_R2))
        elif pc == LIMIT:
            events.append(300 + r0)
        elif pc == BUILD:
            events.append(400 + r0)
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (SOUND, UNLOCK, KIND, LIMIT, BUILD, ALLOCATE, MAKE_SPRITE, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (LINKED, 4), (DISPLAY, 224),
             (SENT, 4), (RECEIVED, 2*888))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.duelCreate.restype = c.c_void_p
    native.duelCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_char_p, c.c_void_p, c.c_int, c.c_int, c.c_int]
    native.duelUpdate.argtypes = [c.c_void_p]*8
    native.duelDestroy.argtypes = [c.c_void_p]
    frames, ends, cancels, battles = 0, Counter(), 0, 0

    for case in range(300):
        hosting = case % 2 == 0
        case_state['hosting'] = hosting
        arm.mem_write(WORK, bytes(0x1300)), arm.mem_write(BUFFER, bytes(0x2260)), arm.mem_write(SPRITES, bytes(0x1000))
        choice = rng.choice((0, 0, 0, 2))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(0x40)
        record[0x308:0x30C] = pack('<I', choice)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        teams = bytes(rng.randrange(256) for _ in range(2*888))
        halves = [rng.randrange(65536) for _ in range(4)]
        arm.mem_write(SAVE+0x990, teams), arm.mem_write(SAVE+0x10A8, pack('<2H', *halves[:2]))
        arm.mem_write(SAVE+0x15FC, pack('<2H', *halves[2:]))
        arm.mem_write(SENT, bytes(4)), arm.mem_write(RECEIVED, bytes(rng.randrange(256) for _ in range(2*888)))
        top, bottom = rng.randrange(32), rng.randrange(32)
        for at, level in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', level))
        call(START, RUNNER, PROGRAMS[hosting])
        mine = native.duelCreate(bytes(record), SAVE, teams, (c.c_uint16*4)(*halves), hosting, top, bottom)
        stuck = rng.random() < 0.06
        wireless, pending, delay = 1, None, 0
        history, other, hold, transfer = deque([0]*8, maxlen=8), 0, 0, None
        out, got = (c.c_int*13)(), (c.c_int*24)()
        mine_record, mine_teams, mine_halves = (c.c_uint8*RECORD_SIZE)(), (c.c_uint8*(2*888))(), (c.c_uint16*4)()
        for frame in range(4000):
            ours = signed(RUNNER) == PROGRAMS[hosting]
            # The other station mostly follows what this one showed a few frames ago.
            mine_shown = half(WORK+0x12E8)
            history.append(mine_shown)
            if hold <= 0:
                other = history[rng.randrange(len(history))] if rng.random() < 0.85 else rng.choice((0, 20, 21, 22, 23, 24))
                hold = rng.randrange(1, 10)
            hold -= 1
            host_shows, guest_shows = (mine_shown, other) if hosting else (other, mine_shown)
            arm.mem_write(WORK+0x12A2, pack('<H', host_shows)), arm.mem_write(WORK+0x12A6, pack('<H', guest_shows))
            if transfer is not None:
                transfer -= 1
                if transfer <= 0:
                    arm.mem_write(SENT, pack('<I', 1))
                    transfer = None
            sent = signed(SENT)
            pressed = rng.random() < 0.06
            x, y = rng.choice(((rng.randrange(108, 244), rng.choice((rng.randrange(36, 76), rng.randrange(92, 132),
                                                                     rng.randrange(148, 188)))),
                               (rng.randrange(256), rng.randrange(192)), (rng.randrange(200, 256), rng.randrange(30))))
            if rng.random() < 0.2:
                x = rng.choice((111, 112, 239, 240))  # The buttons' edges.
            back = int(rng.random() < 0.01)
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            if rng.random() < 0.003:
                wireless = rng.randrange(9)
            alone = int(wireless != 5 or rng.random() < 0.1)
            arm.mem_write(WIRELESS, pack('<i', wireless)), arm.mem_write(LINKED, pack('<H', 1 if alone else 3))
            arm.mem_write(PEN+2, pack('<H', pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', back << 1))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAMS[hosting]
            received = bytes(arm.mem_read(RECEIVED, 2*888))
            n = native.duelUpdate(mine, (c.c_int*9)(pressed, x, y, back, wireless, alone, host_shows, guest_shows, sent),
                                  received, got, out, mine_record, mine_teams, mine_halves)
            assert sorted(got[:n]) == sorted(events), (case, frame, hosting, got[:n], events)
            for event in events:
                if event == 101 and pending is None and not stuck:
                    pending, delay = 7, rng.randrange(3, 30)
                elif event in (103, 104) and pending is None and not stuck:
                    pending, delay = (8 if rng.random() < 0.1 else 5), rng.randrange(3, 30)
                elif event == 105:
                    pending, delay = 1, rng.randrange(2, 10)
                elif event == 107 and pending is None:
                    pending, delay = 1, rng.randrange(3, 30)
                elif event == 106 and pending is None and not stuck:
                    pending, delay = 0, rng.randrange(3, 30)
                elif event == 111:
                    transfer = rng.randrange(5, 60)
                    battles += 1
            exit = 0
            if signed(WORK) == 1:
                exit = 1
                assert signed(SAVE+0x1640) == 0x020E57E8 and signed(WORK+4) == 0x02074614
            elif not ours:
                exit = EXITS[signed(WORK+4)]
                if exit == 2:
                    assert signed(SAVE+0x163C) == 0x020E57E8
                else:
                    program = {3: 0x020E5590 if hosting else 0x020E5098}.get(exit, PROGRAMS[hosting])
                    assert signed(SAVE+0x163C) == program and signed(SAVE+0x1640) == 0x020E57E8, (exit, hex(signed(SAVE+0x163C)))
            expected = [signed(RUNNER+8) if ours else 11, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x638),
                        signed(BUFFER+0x2258), half(WORK+0x12E8), signed(WORK+0x12EC), signed(WORK+0x12F0),
                        signed(WORK+0x12F8), signed(WORK+0x12FC), *(half(DISPLAY+at) & 31 for at in (108, 220))]
            assert out[:] == expected, (case, frame, hosting, (pressed, x, y, back, wireless, alone, host_shows, guest_shows,
                                                                sent), out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, hosting, wrong[:12]))
            assert bytes(mine_teams) == bytes(arm.mem_read(SAVE+0x990, 2*888)), (case, frame, hosting)
            assert list(mine_halves) == [*unpack('<2H', arm.mem_read(SAVE+0x10A8, 4)), *unpack('<2H', arm.mem_read(SAVE+0x15FC, 4))]
            if out[6] == 21 and expected[0] == 2:
                cancels += 1
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.duelDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(ends[exit] > 10 for exit in range(1, 6)) and cancels > 20, (ends, cancels)
    print(f'Matched {frames:,} frames of 300 menus before a linked round with {battles} transfers and {cancels} changes of mind: '
          f'{ends[3]} battles, {ends[4]} team changes, {ends[5]} item changes, {ends[2]} back to the menu and '
          f'{ends[1]} links given up')
