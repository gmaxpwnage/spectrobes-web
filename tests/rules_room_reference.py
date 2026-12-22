"""The rules room between wireless games in overlay 7, for the host and a guest, and the programs that lead to it."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, BUFFER, SPRITES, SAVE, INFO = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215C000
RUNNER, WORK_POINTER, WIRELESS, LINKED = WORK+0x614, 0x020E9A50, 0x0208AA14, 0x0208AB40
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068
PROGRAMS = {True: 0x020E5CC8, False: 0x020E4EA0}
KIND, LIMIT, SET_JOIN, SET_DROP, REJOIN_CHECK, NOTE_DROP = 0x02024C80, 0x02024D28, 0x020252D4, 0x020252C4, 0x020CA434, 0x02024BDC
# Requests as RulesRoom::Request: reset, prepare, undescribe, host, rejoin, retry, end, disconnect (unlock from SET_DROP).
REQUESTS = {0x02024520: 0, 0x02025C7C: 1, 0x02025D84: 2, 0x020254F4: 3, 0x02026960: 4, 0x0202514C: 5, 0x02024FC8: 6, 0x02025058: 7}
IGNORED = (0x0201FB50, 0x0201E294, 0x020CB614, 0x020CB4E0, 0x020CB44C, 0x020C7E28, 0x020CB6A0, 0x02024D08, 0x02024CF8,
           0x02024CE8, 0x02024CD8, 0x02024CC8, 0x02025AAC, 0x0204C748, 0x020CAC98, 0x020CB128, 0x020CB1E0, 0x02012064,
           0x02012054, 0x02012098, 0x02012074)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530


def compare_rules_room(arm, call, native):
    rng = Random(0x7E5)
    events, state = [], {}
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS[pc])
            if pc == 0x02025D84:
                assert uc.reg_read(UC_ARM_REG_R0) == 0 and uc.reg_read(UC_ARM_REG_R1) == 0
            elif pc == 0x02026960:
                assert uc.reg_read(UC_ARM_REG_R0) == 5 and uc.reg_read(UC_ARM_REG_R1) == SAVE+0x196E
        elif pc == KIND:
            events.append(200 + uc.reg_read(UC_ARM_REG_R2))
        elif pc == LIMIT:
            events.append(300 + uc.reg_read(UC_ARM_REG_R0))
        elif pc == SET_JOIN:
            state['join'] = uc.reg_read(UC_ARM_REG_R0)
        elif pc == SET_DROP:
            state['drop'] = uc.reg_read(UC_ARM_REG_R0)
            if state['drop'] == 0:
                events.append(108)
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (SOUND, KIND, LIMIT, SET_JOIN, SET_DROP, ALLOCATE, MAKE_SPRITE, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (LINKED, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.rulesCreate.restype = c.c_void_p
    native.rulesCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_int, c.c_int, c.c_int]
    native.rulesRejoin.argtypes = [c.c_void_p, c.c_char_p, c.c_int]
    native.rulesDrop.argtypes = native.rulesDestroy.argtypes = [c.c_void_p]
    native.rulesUpdate.argtypes = [c.c_void_p]*6
    native.rulesAfterGame.argtypes = [c.c_void_p, c.c_uint32, c.c_int, c.c_void_p]

    def fresh_record(choice):
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(0x40)
        record[0x308:0x30C] = pack('<I', choice)
        return record

    # The programs a game returns to (020E5998 and 020E5B0C).
    for case in range(40):
        hosting, choice = case % 2 == 0, case // 2 % 4
        record = fresh_record(choice)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16)), arm.mem_write(WORK, bytes(0x1300))
        call(START, RUNNER, 0x020E5998 if hosting else 0x020E5B0C)
        call(RUN, WORK, RUNNER)
        mine, out = (c.c_uint8*RECORD_SIZE).from_buffer_copy(record), (c.c_int*3)()
        native.rulesAfterGame(mine, SAVE, hosting, out)
        assert bytes(mine)[4:] == bytes(arm.mem_read(RECORD, RECORD_SIZE))[4:], case
        scene = signed(WORK+4) if signed(WORK+4) else 0
        assert [signed(RUNNER), scene, signed(SAVE+0x163C)] == [out[0], out[1], out[2]], (case, out[:], hex(signed(RUNNER)))

    frames, ends, rejoins, commands = 0, Counter(), Counter(), Counter()
    for case in range(400):
        hosting = case % 2 == 0
        arm.mem_write(WORK, bytes(0x1300)), arm.mem_write(BUFFER, bytes(0x2000)), arm.mem_write(SPRITES, bytes(0x1000))
        choice = rng.choice((0, 2))
        limit = rng.choice((2, 2, 4)) if choice == 0 else rng.choice((3, 6, 16))
        record = fresh_record(choice)
        record[0x310:0x314] = pack('<i', limit)
        members = 1 | sum(1 << slot for slot in range(1, limit) if rng.random() < 0.7)
        record[0x314:0x316] = pack('<H', members)
        if rng.random() < 0.3:
            record[0x38:0x3A] = bytes(rng.choice((0x80, 0x7F, 0xFF, 0x00, 0x06)) for _ in range(2))
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        top, bottom = rng.randrange(32), rng.randrange(32)
        for at, level in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', level))
        state.update(join=0, drop=0)
        call(START, RUNNER, PROGRAMS[hosting])
        mine = native.rulesCreate(bytes(record), SAVE, hosting, top, bottom)
        stuck, quiet = rng.random() < 0.06, rng.random() < 0.3
        wireless, pending, delay, linked = 1, None, 0, 1
        guests = [slot for slot in range(1, 16) if members >> slot & 1]
        shared = [[0, 0] for _ in range(16)]
        host_command, hold = 0, 0
        out, got, mine_record = (c.c_int*11)(), (c.c_int*16)(), (c.c_uint8*RECORD_SIZE)()
        for frame in range(3000):
            ours = signed(RUNNER) == PROGRAMS[hosting]
            # Old players link again; strangers and the wrong kind are turned away.
            if hosting and wireless == 5 and ours and state['join'] == REJOIN_CHECK and rng.random() < 0.1:
                slot = rng.randrange(1, 16)
                player = bytearray(rng.randrange(256) for _ in range(28))
                if rng.random() < 0.6:
                    # A known address, now and then the host's own.
                    known = slot if rng.random() < 0.8 else 0
                    player[22:28] = record[0x318+28*known+22:0x318+28*known+28]
                kind = rng.choice((3, 4, rng.randrange(6)))
                arm.mem_write(INFO, bytes(64)), arm.mem_write(INFO+10, bytes(player[22:28]))
                arm.mem_write(INFO+20, bytes(player[:22])), arm.mem_write(INFO+42, pack('<H', kind))
                theirs = call(REJOIN_CHECK, INFO) & 0xFF
                assert bool(theirs) == bool(native.rulesRejoin(mine, bytes(player), kind)), (case, frame, slot, kind)
                rejoins[bool(theirs)] += 1
            if hosting and ours and state['drop'] == NOTE_DROP and rng.random() < 0.002:
                call(NOTE_DROP, 0), native.rulesDrop(mine)
            # What the stations share: the host's command and bitmap, the guests' states.
            if hosting:
                shared[0] = [half(WORK+0x12E8), half(WORK+0x12EA)]
            else:
                if hold <= 0:
                    host_command = rng.choice((4, 4, 0, 1, 18 if frame > 600 else 4, 5 if frame > 900 else 4, *range(6, 18)))
                    hold = rng.randrange(1, 12)
                hold -= 1
                shared[0] = [host_command, rng.choice((members, members, linked, 0xFFFF))]
            for slot in range(1, 16):
                shared[slot] = [4 if rng.random() < (0.97 if quiet else 0.8) else rng.randrange(20), rng.randrange(65536)]
            for slot, (value, bits) in enumerate(shared):
                arm.mem_write(WORK+0x12A2+4*slot, pack('<HH', value, bits))
            pressed = rng.random() < 0.08
            x, y = rng.choice(((rng.randrange(130, 230), rng.randrange(60, 180)), (rng.randrange(256), rng.randrange(192)),
                               (rng.randrange(20, 236), rng.randrange(50, 190)), (rng.randrange(90, 150), rng.randrange(0, 44)),
                               (rng.randrange(200, 256), rng.randrange(30))))
            if frame < 700 and ((x >= 208 and y < 24) or (96 <= x < 144 and 6 <= y < 38)):
                y = 50  # Rarely start or leave early.
            back = int(rng.random() < (0.0003 if frame < 700 else 0.005))
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            if rng.random() < 0.004:
                wireless = rng.randrange(9)  # The library wanders off.
            if wireless == 5:
                linked = rng.choice((members, members, members, members & rng.randrange(65536) | 1, members | rng.randrange(65536)))
            else:
                linked = 1
            arm.mem_write(WIRELESS, pack('<i', wireless)), arm.mem_write(LINKED, pack('<H', linked))
            arm.mem_write(PEN+2, pack('<H', pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', back << 1))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAMS[hosting]
            flat = (c.c_uint16*32)(*[v for pair in shared for v in pair])
            n = native.rulesUpdate(mine, (c.c_int*6)(pressed, x, y, back, wireless, linked), flat, got, out, mine_record)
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
            exit, program = 0, 0
            if signed(WORK) == 1:
                exit = 1
                assert signed(SAVE+0x1640) == 0x020E57E8 and signed(WORK+4) == 0x02074614
            elif not ours:
                program = signed(RUNNER)
                if program == 0:
                    exit = 2
                    assert signed(WORK+4) == 0x0207495C and signed(SAVE+0x163C) == 0x020E57E8
                else:
                    exit = 3
            expected = [signed(RUNNER+8) if ours else 6, signed(WORK+0x62C), exit, program, signed(WORK+0x634),
                        signed(WORK+0x638), signed(BUFFER+0x1A00), half(WORK+0x12E8), half(WORK+0x12EA),
                        *(half(DISPLAY+at) & 31 for at in (108, 220))]
            assert out[:] == expected, (case, frame, hosting, (pressed, x, y, back, wireless, linked), out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, hosting, wrong[:12]))
            if expected[0] == 3 and shared[0][0] in range(5, 19):
                commands[shared[0][0]] += 1
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.rulesDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[1] > 10 and ends[2] > 40 and ends[3] > 40 and rejoins[True] > 100 and len(commands) == 14, (ends, rejoins, commands)
    print(f'Matched {frames:,} frames of 400 rules rooms with {sum(commands.values()):,} commands shared and '
          f'{rejoins[True]:,} players let back in ({rejoins[False]:,} turned away): {ends[3]} next rounds, '
          f'{ends[2]} back to the menu and {ends[1]} links given up; and 40 returns from a game')
