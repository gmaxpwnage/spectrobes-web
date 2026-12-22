"""The table of a wireless game of 16 in overlay 7: the host gives the guests their places while they watch."""
import ctypes as c
from collections import Counter, deque
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

WORK, BUFFER, SPRITES, SAVE = 0x02140000, 0x02150000, 0x02158000, 0x02180000
RUNNER, WORK_POINTER, WIRELESS, LINKED = WORK+0x614, 0x020E9A50, 0x0208AA14, 0x0208AB40
PEN, KEYS, SAVE_POINTER = 0x02089BD4, 0x02089B70, 0x02089AF4
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE, MAKE_PICTURE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068, 0x0201CFF4
PROGRAMS = {True: 0x020E5104, False: 0x020E5B18}
HOST_TABLE, GUEST_TABLE, LIST = 0x020B41E4, 0x020B4034, 0x020B3CB0
# Requests as TournamentBracket::Request: reset, disconnect, only the game's players and no more noting of drops.
REQUESTS = {0x02024520: 0, 0x02025058: 1, 0x020252D4: 2, 0x020252C4: 3}
IGNORED = (0x0201FB50, 0x0201E294, 0x0201E3C4, 0x020CAC98, 0x020CB614, 0x020CB4E0, 0x020CB44C, 0x020CB6A0)
# The scroll bar and its arrows, with their first pictures.
SPRITE_LIST = [(0x020B3880, 0x020E53D4), (0x020B3710, 0x020E5548), (0x020B35A0, 0x020E5824)]
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530
EXITS = {True: {0x020E5CC8: 2, 0x020E5968: 3}, False: {0x020E4EA0: 2, 0x020E5068: 3, 0x020E5854: 4}}
SEAT_BUTTON, START_BUTTON, CLEAR_BUTTON = (116, 140, 16, 40), (144, 208, 2, 34), (48, 112, 2, 34)


def compare_tournament_bracket(arm, call, native):
    rng = Random(0x16B4)
    events = []
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        r0, r1, r2, r3 = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        last = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]
        if pc == SOUND:
            events.append(r2)
        elif pc in REQUESTS:
            if pc == 0x020252D4:
                assert r0 == 0x020C9FB4
            if pc != 0x020252C4 or r0 == 0:
                events.append(100 + REQUESTS[pc])
        elif pc in (HOST_TABLE, GUEST_TABLE):
            assert (r1, r2, r3) == (SAVE+0x1908, 0 if pc == HOST_TABLE else 0xFFFF, SAVE+0x1680)
            assert last in ((BUFFER+0x1A0C,) if pc == HOST_TABLE else (BUFFER+0x1A0C, BUFFER+0x240C))  # The guest's setup draws into its other half.
            events.append(500 + r0)
        elif pc == LIST:
            seated = unpack('<H', uc.mem_read(SAVE+0x1900, 2))[0]
            assert (r1, r3, last) == (unpack('<H', uc.mem_read(SAVE+0x167E, 2))[0], SAVE+0x18C0, BUFFER+0x240C)
            assert r2 in (0, seated)
            events.append(600 + r0)
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc in (MAKE_SPRITE, MAKE_PICTURE):
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (SOUND, ALLOCATE, MAKE_SPRITE, MAKE_PICTURE, HOST_TABLE, GUEST_TABLE, LIST, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (LINKED, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.bracketCreate.restype = c.c_void_p
    native.bracketCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_int]
    native.bracketUpdate.argtypes = [c.c_void_p]*6
    native.bracketDestroy.argtypes = [c.c_void_p]
    frames, ends, seated_most, refused = 0, Counter(), 0, 0

    for case in range(400):
        hosting = case % 2 == 0
        arm.mem_write(WORK, bytes(0x1400)), arm.mem_write(BUFFER, bytes(0x3000)), arm.mem_write(SPRITES, bytes(0x1000))
        for i, (_, picture) in enumerate(SPRITE_LIST):
            arm.mem_write(SPRITES+76*i, pack('<I', picture))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        guests = rng.sample(range(1, 16), rng.randrange(1, 16))
        members = 1 | sum(1 << slot for slot in guests)
        record[0x3E:0x40] = pack('<H', members)
        record[0x3D] = 0 if rng.random() < 0.85 else rng.randrange(1, 256)
        for slot in range(16):
            record[0x40+36*slot+28:0x40+36*slot+30] = pack('<H', slot)
        order = sorted(guests)
        if rng.random() < 0.2:  # Now and then an entry of someone who did not start.
            order.insert(rng.randrange(len(order)+1), rng.choice([s for s in range(16) if not members >> s & 1] or [0]))
        order = order[:16]
        for i in range(16):
            entry = SAVE+0x1680+36*order[i] if i < len(order) else 0
            record[0x280+4*i:0x284+4*i] = pack('<I', entry)
        record[0x2C6:0x2C8] = pack('<H', rng.choice(guests) if rng.random() < 0.9 else rng.randrange(16))
        record[0x308:0x30C] = pack('<I', 2)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        call(START, RUNNER, PROGRAMS[hosting])
        mine = native.bracketCreate(bytes(record), SAVE, hosting)
        wireless, pending, delay = 5, None, 0
        linked = members if rng.random() < 0.8 else members & rng.randrange(65536) | 1
        history = deque([0]*4, maxlen=4)
        busy = 0
        gesture, last = None, (0, 0)
        stuck = rng.random() < 0.12  # The library never answers.
        late = rng.randrange(200, 1500) if stuck else rng.randrange(300, 2500)
        out, got = (c.c_int*15)(), (c.c_int*32)()
        mine_record = (c.c_uint8*RECORD_SIZE)()
        for frame in range(4000):
            count = signed(BUFFER)
            # What the stations share: the host's command (its own, a few frames late, or a made-up one
            # for a guest), the stations it links and mostly idle guests.
            if hosting:
                history.append(half(WORK+0x12E8))
                command = history[rng.randrange(len(history))]
                host_linked = half(WORK+0x12EA) if rng.random() < 0.9 else rng.randrange(65536)
            else:
                roll = rng.random()
                unseated = [s for s in guests if not half(SAVE+0x1900) >> s & 1]
                if roll < 0.08 and unseated:
                    command = 46 + rng.choice(unseated)
                elif roll < 0.1:
                    command = 46 + rng.randrange(16)
                elif roll < 0.11:
                    command = 45
                elif roll < (0.115 if frame < late else 0.14):
                    command = rng.choice((43, 44, 44))
                else:
                    command = rng.choice((42, 42, 42, 0, rng.randrange(65536)))
                host_linked = linked
            if 46 <= command <= 61 and count >= 15:
                command = 42  # Past 16 places the original writes on into the save.
            if busy > 0:
                busy -= 1
            elif rng.random() < 0.02:
                busy = rng.randrange(1, 12)
            states = [command, host_linked]
            for slot in range(1, 16):
                states += [42 if busy == 0 or rng.random() < 0.5 else rng.choice((0, 26, 41, 43)), 0]
            # The pen: a gesture held for a few frames, on the rows, the buttons or the scroll bar.
            if gesture is None and rng.random() < 0.15:
                target = rng.random()
                if target < 0.45:
                    point = (rng.randrange(0, 240), rng.randrange(59, 195))
                elif target < 0.6:
                    point = (rng.randrange(240, 256), rng.choice((55, 56, 63, 64, 100, 181, 182, 189, 190)))
                elif target < 0.7:
                    box = rng.choice((START_BUTTON, CLEAR_BUTTON))
                    point = (rng.randrange(box[0]-2, box[1]+2), rng.randrange(box[2]-2, box[3]+2))
                elif target < 0.73 and frame > late:
                    point = (rng.randrange(200, 256), rng.randrange(30))
                else:
                    point = (rng.randrange(256), rng.randrange(192))
                gesture = [point, rng.randrange(1, 25), True]
            if gesture is not None:
                (x, y), left, first = gesture
                pressed, held = int(first), 1
                gesture[2] = False
                if rng.random() < 0.3:  # Drag towards the seat button or along the bar.
                    if rng.random() < 0.6:
                        x, y = rng.randrange(SEAT_BUTTON[0]-3, SEAT_BUTTON[1]+3), rng.randrange(SEAT_BUTTON[2]-3, SEAT_BUTTON[3]+3)
                    else:
                        y = max(0, min(191, y + rng.randrange(-20, 21)))
                    gesture[0] = (x, y)
                gesture[1] -= 1
                if gesture[1] <= 0:
                    gesture = None
            else:
                pressed, held = 0, 0
                x, y = last if rng.random() < 0.5 else (rng.randrange(256), rng.randrange(192))
            back = int(rng.random() < (0.0005 if frame < late else 0.01))
            turn = rng.random() < 0.01
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            if rng.random() < 0.002 and not stuck:
                wireless = rng.choice((0, 1, 5, 5, 7))
            alone = rng.random() < 0.3
            library_linked = 1 if alone else linked
            arm.mem_write(WIRELESS, pack('<i', wireless)), arm.mem_write(LINKED, pack('<H', library_linked))
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2)), arm.mem_write(PEN+16, pack('<4H', x, y, *last))
            arm.mem_write(KEYS+14, pack('<H', back << 1 | (rng.choice((256, 512)) if turn else 0)))
            arm.mem_write(WORK+0x12A2, b''.join(pack('<H', v) for v in states))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAMS[hosting]
            if ours and hosting:
                for i, (update, _) in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            n = native.bracketUpdate(mine, (c.c_int*10)(pressed, held, x, y, *last, back, turn, wireless, library_linked),
                                     (c.c_uint16*32)(*states), got, out, mine_record)
            assert sorted(got[:n]) == sorted(events), (case, frame, hosting, got[:n], events)
            last = (x, y)
            if 101 in events and pending is None and not stuck:
                pending, delay = 1, rng.randrange(3, 30)
            refused += events.count(3)
            exit = 0
            if signed(WORK) == 1:
                exit = 1
                assert signed(SAVE+0x1640) == 0x020E57E8 and signed(WORK+4) == 0x02074614
            elif not ours:
                exit = EXITS[hosting][signed(RUNNER)]
            expected = [signed(RUNNER+8) if ours else 3, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x638),
                        signed(BUFFER), signed(BUFFER+4), signed(BUFFER+8), signed(WORK+0x1370), signed(WORK+0x135C),
                        signed(WORK+0x1350), signed(WORK+0x1354), signed(WORK+0x1358), half(WORK+0x12E8), half(WORK+0x12EA)]
            if exit and not ours:
                expected[5:8] = out[5:8]  # The next program has the buffer.
            assert out[:] == expected, (case, frame, hosting, (pressed, held, x, y, last, back, turn, wireless, library_linked),
                                        states[:2], out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, hosting, wrong[:12]))
            seated_most = max(seated_most, out[5])
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.bracketDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(ends[exit] > 10 for exit in (1, 2, 3)) and ends[4] > 0 and seated_most >= 8, (ends, seated_most)
    print(f'Matched {frames:,} frames of 400 tables of a game of 16, up to {seated_most} places, {refused} refusals: '
          f'{ends[3]} on to the rounds, {ends[4]} left out, {ends[2]} back to the rules and {ends[1]} links given up')
