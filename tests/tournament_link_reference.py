"""The links before each round of a wireless game of 16 in overlay 7: the organiser, a player and a spectator."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, BUFFER, SPRITES, SAVE = 0x02140000, 0x02150000, 0x02158000, 0x02180000
RUNNER, WORK_POINTER, WIRELESS, LINKED = WORK+0x614, 0x020E9A50, 0x0208AA14, 0x0208AB40
PEN, SAVE_POINTER = 0x02089BD4, 0x02089AF4
RUN, START, ALLOCATE, MAKE_SPRITE, MAKE_PICTURE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0201D068, 0x0201CFF4
PROGRAMS = (0x020E5968, 0x020E5068, 0x020E5854)  # The organiser, a player, a spectator.
SIMPLE = {0x02024520: 100, 0x02025C7C: 101, 0x020254F4: 102, 0x0202514C: 105}
SETTERS = (0x02024D08, 0x02024CF8, 0x02024CE8, 0x02024CD8, 0x02024CC8)
IGNORED = (0x0201FB50, 0x0201E294, 0x0201E3C4, 0x020CAC98, 0x020CB614, 0x020CB6A0, 0x020AEF64, 0x02025AAC, 0x0204C748)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530


def compare_tournament_link(arm, call, native):
    rng = Random(0x11E7)
    events = []
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        r0, r1, r2 = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        if pc in SIMPLE:
            events.append(SIMPLE[pc])
            if pc == 0x020254F4:
                assert r0 == 4
        elif pc == 0x02026960:
            assert r0 == 5 and r2 == 0 and r1 in (SAVE+0x1644, SAVE+0x1696)
            events.append(103 if r1 == SAVE+0x1644 else 104)
        elif pc == 0x020252D4:
            events.append({0x020C9FB4: 106, 0x02024B4C: 107}[r0])
        elif pc == 0x020252C4:
            assert r0 == 0x02024BDC
            events.append(108)
        elif pc == 0x02025280:
            assert r0 == 0x020CA174
            events.append(109)
        elif pc == 0x02025D84:
            events.extend([200] if r0 == 0 else [201, *unpack('<2H', uc.mem_read(r0, 4))])
            assert r1 == (0 if r0 == 0 else 4)
        elif pc == 0x02024C80:
            events.extend([300, r2] if r0 == 0 else [301, r2, *unpack('<2H', uc.mem_read(r0, 4))])
            assert r1 == (0 if r0 == 0 else 4)
        elif pc == 0x02024D28:
            events.extend([400, r0 + 1])
        elif pc in SETTERS:
            events.append(r0)
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc in (MAKE_SPRITE, MAKE_PICTURE):
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (*SIMPLE, 0x02026960, 0x020252D4, 0x020252C4, 0x02025280, 0x02025D84, 0x02024C80, 0x02024D28, *SETTERS,
               ALLOCATE, MAKE_SPRITE, MAKE_PICTURE, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (LINKED, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.roundLinkCreate.restype = c.c_void_p
    native.roundLinkCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_int]
    native.roundLinkUpdate.argtypes = [c.c_void_p]*6
    native.roundLinkDestroy.argtypes = [c.c_void_p]
    frames, ends, hosts = 0, Counter(), 0

    for case in range(600):
        role = case % 3
        arm.mem_write(WORK, bytes(0x1400)), arm.mem_write(BUFFER, bytes(0x3400)), arm.mem_write(SPRITES, bytes(0x1000))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        # A table of distinct slots, this station's among them.
        players = rng.sample(range(16), rng.choice((2, 4, 6, 8, 10, 12, 14, 16)))
        seats = players + rng.sample(range(16), 16 - len(players))
        own = rng.choice(players) if role == 1 else rng.randrange(16)
        record[0x2C8:0x308] = b''.join(pack('<i', s) for s in seats)
        record[0x280:0x2C0] = bytes(0x40)
        record[0x2C6:0x2C8] = pack('<H', own)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        call(START, RUNNER, PROGRAMS[role])
        mine = native.roundLinkCreate(bytes(record), SAVE, role)
        stuck = rng.random() < 0.15
        wireless, pending, delay = 1, None, 0
        out, got = (c.c_int*8)(), (c.c_int*64)()
        mine_record = (c.c_uint8*RECORD_SIZE)()
        tapped = rng.randrange(1, 200)
        for frame in range(2500):
            linked = rng.choice((1, 3, 3, 3, 7, 0xFFFF))
            other = rng.choice((66, 66, 66, 67, 0))
            states = [rng.choice((67, 67, half(WORK+0x12E8), 66, 0)), half(WORK+0x12EA) if rng.random() < 0.8 else rng.choice((1, 3, 7))]
            for slot in range(1, 16):
                states += [66 if rng.random() < 0.9 else other, 0]
            pressed = int(frame >= tapped and rng.random() < 0.05)
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            if rng.random() < 0.004 and not stuck:
                wireless = rng.choice((0, 1, 5, 7, 8))
            arm.mem_write(WIRELESS, pack('<i', wireless)), arm.mem_write(LINKED, pack('<H', linked))
            arm.mem_write(PEN+2, pack('<H', pressed << 2))
            arm.mem_write(WORK+0x12A2, b''.join(pack('<H', v) for v in states))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAMS[role]
            n = native.roundLinkUpdate(mine, (c.c_int*3)(pressed, wireless, linked), (c.c_uint16*32)(*states), got, out,
                                       mine_record)
            assert got[:n] == events, (case, frame, role, got[:n], events)
            if not stuck and pending is None:
                if 101 in events:
                    pending, delay = 7, rng.randrange(2, 20)
                elif 102 in events or 103 in events or 104 in events:
                    pending, delay = (8 if 103 in events and rng.random() < 0.2 else 5), rng.randrange(2, 30)
                elif 105 in events:
                    pending, delay = 1, rng.randrange(2, 10)
            hosts += events.count(102)
            exit = 0
            if signed(WORK) == 1:
                exit = 1
                assert signed(SAVE+0x1640) == 0x020E57E8 and signed(WORK+4) == 0x02074614
            elif not ours:
                exit = 2
            expected = [signed(RUNNER+8) if ours else 4, exit, signed(RUNNER) if exit == 2 else 0, signed(WORK+0x638),
                        signed(BUFFER+0x33C0) if role != 1 else 0, signed(WORK+0x1370), half(WORK+0x12E8), half(WORK+0x12EA)]
            if exit == 2:
                expected[4] = out[4]  # The next program has the buffer.
            assert out[:] == expected, (case, frame, role, (pressed, wireless, linked), states[:4], out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, role, wrong[:12]))
            frames += 1
            if exit:
                ends[(role, exit, signed(RUNNER) if exit == 2 else 0)] += 1
                break
        native.roundLinkDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    tally = Counter()
    for (role, exit, _), n in ends.items():
        tally[(role, exit)] += n
    assert all(tally[(role, exit)] > 10 for role in range(3) for exit in (1, 2)), ends
    assert ends[(1, 2, 0x020E4F00)] > 10 and ends[(1, 2, 0x020E4F3C)] > 10, ends
    print(f'Matched {frames:,} frames of 600 links before a round of 16 with {hosts} hosted: '
          f'organiser {tally[(0, 2)]} on and {tally[(0, 1)]} given up, players {ends[(1, 2, 0x020E4F00)]} hosting and '
          f'{ends[(1, 2, 0x020E4F3C)]} joining and {tally[(1, 1)]} given up, spectators {tally[(2, 2)]} on and {tally[(2, 1)]} given up')
