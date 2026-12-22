"""A guest's waiting room in overlay 7: connecting to the host, players coming and going, the start or the way back."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, BUFFER, SPRITES, SAVE, BEACON, MESSAGE = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215C000, 0x0215D000
RUNNER, PROGRAM, WORK_POINTER, WIRELESS = WORK+0x614, 0x020E58CC, 0x020E9A50, 0x0208AA14
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE, RECEIVE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068, 0x020CA224
OWN_NUMBER, KIND, LIMIT = 0x02024FB8, 0x02024C80, 0x02024D28
# The requests in the order of GuestRoom::Request.
REQUESTS = (0x02024520, 0x020252E4, 0x02025058, 0x0202514C)
# Texts, the list's drawing, sprites and the library's other settings.
IGNORED = (0x0201FB50, 0x0201E294, 0x020CB614, 0x020CB4E0, 0x020C7E28, 0x020CB6A0, 0x020CB3E8, 0x02025280,
           0x02024D08, 0x02024CF8, 0x02024CE8, 0x02024CD8, 0x02024CC8)
# The scroll bar, its up and its down arrow.
SPRITE_LIST = (0x020C8AF4, 0x020C8740, 0x020C8558)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530
EXITS = {0x02074614: 1, 0x02074998: 3}


def compare_guest_room(arm, call, native):
    rng = Random(0x6E57)
    events, own = [], [0]
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS.index(pc))
            if pc == REQUESTS[1]:
                assert uc.reg_read(UC_ARM_REG_R1) == BEACON
        elif pc == KIND:
            events.append(200 + uc.reg_read(UC_ARM_REG_R2))
        elif pc == LIMIT:
            events.append(300 + uc.reg_read(UC_ARM_REG_R0))
        elif pc == OWN_NUMBER:
            result = own[0]
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (SOUND, ALLOCATE, MAKE_SPRITE, OWN_NUMBER, KIND, LIMIT, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.guestCreate.restype = c.c_void_p
    native.guestCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_char_p, c.c_int, c.c_int]
    native.guestReceive.argtypes = [c.c_void_p, c.c_char_p]
    native.guestUpdate.argtypes = [c.c_void_p]*5
    native.guestDestroy.argtypes = [c.c_void_p]
    frames, ends, players, starts = 0, Counter(), 0, Counter()

    # 020CB050 on its own, with any slots taken.
    native.linkAddPlayer.argtypes = [c.c_int, c.c_int, c.c_char_p, c.c_void_p]
    added = 0
    for case in range(3000):
        members, limit = rng.randrange(65536) & rng.choice((0xFFFF, 0x00FF, 0x0F0F, 0x7FFF, 0xFFFE)), rng.randrange(18)
        player = bytes([1 + case % 250]) + bytes(rng.randrange(256) for _ in range(27))
        arm.mem_write(SAVE+0x1950, pack('<i', limit)), arm.mem_write(SAVE+0x1954, pack('<H', members))
        arm.mem_write(SAVE+0x1958, bytes(16*28))
        arm.mem_write(SAVE+0x1E00, player)
        call(0x020CB050, 0, SAVE+0x1E00, SAVE+0x1E00+22)
        names = (c.c_uint8*16)()
        mine = native.linkAddPlayer(members, limit, player, names)
        theirs = unpack('<H', arm.mem_read(SAVE+0x1954, 2))[0]
        assert mine == theirs and bytes(names) == bytes(arm.mem_read(SAVE+0x1958+28*i, 1)[0] for i in range(16)), (members, limit)
        added += mine != members
    assert added > 500, added

    for case in range(300):
        arm.mem_write(WORK, bytes(0x1300)), arm.mem_write(BUFFER, bytes(0x30A8)), arm.mem_write(SPRITES, bytes(0x1000))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(0x40)  # No guests in order yet.
        choice, limit = rng.choice((0, 1, 2, 2)), rng.choice((2, 4, 6, 9, 16, 16))
        record[0x308:0x30C], record[0x310:0x314] = pack('<I', choice), pack('<i', limit)
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        beacon = bytes(rng.randrange(256) for _ in range(192))
        arm.mem_write(BEACON, beacon), arm.mem_write(WORK+0x127C, pack('<I', BEACON))
        top, bottom = rng.randrange(32), rng.choice((rng.randrange(32), 31))
        for at, level in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', level | rng.choice((0, 0x4000, 0x8000))))
        call(START, RUNNER, PROGRAM)
        mine = native.guestCreate(bytes(record), SAVE, beacon, top, bottom)
        # How this visit's library and host behave.
        stuck_join, stuck_leave = rng.random() < 0.08, rng.random() < 0.08
        lively = rng.choice((0.01, 0.05, 0.2))
        start_chance = rng.choice((0.0, 0.002, 0.01))
        wireless, pending, delay = 1, None, 0
        held, x, y = False, 0, 0
        out, got, mine_record = (c.c_int*11)(), (c.c_int*16)(), (c.c_uint8*RECORD_SIZE)()
        own[0] = rng.randrange(16)
        for frame in range(4000):
            # The host's messages once the link stands.
            if wireless == 4 and frame > 2:
                for _ in range(rng.choice((0, 0, 0, 1)) if rng.random() < lively * 5 else 0):
                    kind = rng.random()
                    if kind < 0.6:
                        slot = rng.randrange(16)
                        message = pack('<Hh', rng.randrange(65536) | 1 << slot if rng.random() < 0.3 else 1 << slot, slot)
                        players += 1
                    elif kind < 0.9:
                        message = pack('<Hh', 1 << rng.randrange(16), -1)
                    else:
                        message = pack('<Hh', 0, rng.choice((-4, -5, 0x7FFF*-1, -2 if rng.random() < 0.2 else -4)))
                    message += bytes(rng.randrange(256) for _ in range(28))
                    arm.mem_write(MESSAGE, message)
                    call(RECEIVE, 0, MESSAGE, 32)
                    native.guestReceive(mine, message)
                if rng.random() < start_chance:
                    message = pack('<Hh', 0, -3) + bytes(28)
                    arm.mem_write(MESSAGE, message), call(RECEIVE, 0, MESSAGE, 32), native.guestReceive(mine, message)
                    starts['started'] += 1
            pressed = False
            if held:
                held = rng.random() < 0.9
                if rng.random() < 0.3:
                    y = min(191, max(0, y + rng.randrange(-20, 21)))
            elif rng.random() < lively:
                held = pressed = True
                x, y = rng.choice(((rng.randrange(236, 256), rng.randrange(40, 196)), (rng.randrange(256), rng.randrange(192)),
                                   (rng.randrange(200, 256), rng.randrange(30))))
                if rng.random() < 0.9 and frame < 1500 and y < 24:
                    x = min(x, 207)  # Rarely leave early.
            back = int(rng.random() < (0.0005 if frame < 1500 else 0.01))
            # The library answers the scene's requests after a while.
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            arm.mem_write(WIRELESS, pack('<i', wireless))
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', back << 1))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAM
            if ours and limit >= 6:
                for i, update in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            count = native.guestUpdate(mine, (c.c_int*7)(pressed, held, x, y, back, wireless, own[0]), got, out, mine_record)
            assert sorted(got[:count]) == sorted(events), (case, frame, got[:count], events)
            for event in events:
                if event == 101 and pending is None and not stuck_join:
                    pending, delay = (8 if rng.random() < 0.15 else 4), rng.randrange(5, 60)
                elif event == 102 and pending is None and not stuck_leave:
                    pending, delay = 1, rng.randrange(5, 60)
                elif event == 103:
                    pending, delay = 1, rng.randrange(2, 10)
            if signed(WORK) == 1 or not ours:
                exit = EXITS.get(signed(WORK+4), 2) if signed(WORK) == 1 or signed(SAVE+0x163C) == 0x020E5B0C else 2
                if signed(WORK) == 1:
                    exit = 1
                    assert signed(SAVE+0x1640) == 0x020E57E8
                elif signed(SAVE+0x163C) == 0x020E5B0C:
                    exit = 3
                    assert signed(WORK+4) == 0x02074998
                else:
                    assert signed(RUNNER) == 0x020E5740 or signed(RUNNER+12) == 0x020E5740, hex(signed(RUNNER))
            else:
                exit = 0
            expected = [signed(RUNNER+8) if ours else 6, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x638),
                        signed(BUFFER+0x3094), signed(BUFFER+0x30A4), signed(BUFFER+0x3098), signed(BUFFER+0x30A0),
                        *(unpack('<H', arm.mem_read(DISPLAY+at, 2))[0] & 31 for at in (108, 220))]
            assert out[:] == expected, (case, frame, (pressed, held, x, y, back, wireless), out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, wrong[:12]))
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.guestDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[1] > 15 and ends[2] > 30 and ends[3] > 30, ends
    print(f'Matched {frames:,} frames of 300 guests in a waiting room with {players:,} players joining: '
          f'{ends[3]} games began, {ends[2]} went back to the list and {ends[1]} links gave up')
