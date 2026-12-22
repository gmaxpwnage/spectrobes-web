"""The host's own room in overlay 7: guests join and drop, every slot goes out to them in turn, the start or the way back."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_SP

WORK, BUFFER, SPRITES, SAVE, INFO = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215C000
RUNNER, PROGRAM, WORK_POINTER, WIRELESS, ALONE = WORK+0x614, 0x020E5800, 0x020E9A50, 0x0208AA14, 0x0208AB40
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x02089C10
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068
OWN_NUMBER, LIMIT, DESCRIBE, ANNOUNCE, SEND, ENTRIES = 0x02024FB8, 0x02024D28, 0x02025D84, 0x02024570, 0x0202521C, 0x02024640
SET_JOIN, SET_DROP, OWN_NAME, OWN_ADDRESS = 0x020252D4, 0x020252C4, 0x020CB3E8, 0x02041AB4
JOIN, DROP, TURN_AWAY, NOTE_DROP, BEACON_CHANGED, SENT = 0x020CA4F4, 0x020CA3C8, 0x020C9FAC, 0x02024BDC, 0x020CA208, 0x020CA328
# Requests as HostRoom::Request: reset, prepare, host and disconnect; the rest come from ENTRIES and SET_DROP.
REQUESTS = {0x02024520: 0, 0x02025C7C: 1, 0x020254F4: 2, 0x02025058: 7}
IGNORED = (0x0201FB50, 0x0201E294, 0x020CB614, 0x020CB4E0, 0x020C7E28, 0x020CB6A0, 0x02024D08, 0x02024CF8, 0x02024CE8,
           0x02024CD8, 0x02024CC8, 0x02025AAC, 0x0204C748, 0x020246D0)
SPRITE_LIST = (0x020C8AF4, 0x020C8740, 0x020C8558)
RECORD, RECORD_SIZE = SAVE+0x1640, 0x530


def compare_host_room(arm, call, native):
    rng = Random(0x4057)
    events, sent, own = [], [], {}
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS[pc])
        elif pc == LIMIT:
            events.append(300 + uc.reg_read(UC_ARM_REG_R0))
        elif pc == DESCRIBE:
            at = uc.reg_read(UC_ARM_REG_R0)
            assert unpack('<H', uc.mem_read(at, 2))[0] == own['choice'] and bytes(uc.mem_read(at+4, 22)) == own['name']
            events.append(500 + unpack('<H', uc.mem_read(at+2, 2))[0])
        elif pc == ANNOUNCE:
            count = unpack('<H', uc.mem_read(uc.reg_read(UC_ARM_REG_R0)+2, 2))[0]
            room = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]
            events.append(600 + 2*count + room)
            own['later'].append((own['frame'] + own['rng'].randrange(1, 20), 'beacon', 0))
        elif pc == SEND:
            at = uc.reg_read(UC_ARM_REG_R0)
            mask, slot = unpack('<Hh', uc.mem_read(at, 4))
            sent.append((mask, slot, bytes(uc.mem_read(at+4, 28))))
            result = own['takes']
            if result:
                own['later'].append((own['frame'] + own['rng'].randrange(1, 8), 'sent', int(own['rng'].random() < 0.85)))
        elif pc == ENTRIES:
            events.append(103 if uc.reg_read(UC_ARM_REG_R0) == 0 else 104)
        elif pc == SET_JOIN:
            own['join'] = uc.reg_read(UC_ARM_REG_R0)
        elif pc == SET_DROP:
            own['drop'] = uc.reg_read(UC_ARM_REG_R0)
            if own['drop'] == NOTE_DROP:
                events.append(105)
            elif own['drop'] == 0:
                events.append(106)
        elif pc == OWN_NAME:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), own['name'])
        elif pc == OWN_ADDRESS:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), own['address'])
        elif pc == OWN_NUMBER:
            result = own['number']
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (SOUND, LIMIT, DESCRIBE, ANNOUNCE, SEND, ENTRIES, SET_JOIN, SET_DROP, OWN_NAME, OWN_ADDRESS,
                        OWN_NUMBER, ALLOCATE, MAKE_SPRITE, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4), (ALONE, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.hostRoomCreate.restype = c.c_void_p
    native.hostRoomCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_char_p, c.c_int, c.c_int]
    native.hostRoomCall.argtypes = [c.c_void_p, c.c_int, c.c_char_p, c.c_int, c.c_int, c.c_void_p, c.c_void_p]
    native.hostRoomUpdate.argtypes = [c.c_void_p]*7
    native.hostRoomDestroy.argtypes = [c.c_void_p]
    frames, ends, joins, drops, turned, messages = 0, Counter(), 0, 0, 0, 0
    got, count = (c.c_int*16)(), c.c_int()

    def library_call(mine, kind, entry, player=bytes(28), slot=0, guest_kind=0):
        """Calls the scene's callback in both: 0 join, 1 drop, 2 beacon changed, 3 sent."""
        events.clear()
        if kind <= 1:
            arm.mem_write(INFO, bytes(64))
            arm.mem_write(INFO+10, player[22:28]), arm.mem_write(INFO+16, pack('<H', slot))
            arm.mem_write(INFO+20, player[:22]), arm.mem_write(INFO+42, pack('<H', guest_kind))
            theirs = call(entry, INFO) if entry else 1
        else:
            theirs = call(entry, slot)  # The beacon callback ignores it; the sent one takes success.
        mine_answer = native.hostRoomCall(mine, kind, player, slot, guest_kind, got, c.byref(count))
        assert sorted(got[:count.value]) == sorted(events), (kind, got[:count.value], events)
        if kind == 0:
            assert bool(theirs & 0xFF) == bool(mine_answer), (slot, guest_kind, theirs, mine_answer)
            return bool(mine_answer)

    for case in range(300):
        arm.mem_write(WORK, bytes(0x1300)), arm.mem_write(BUFFER, bytes(0x30A8)), arm.mem_write(SPRITES, bytes(0x1000))
        record = bytearray(rng.randrange(256) for _ in range(RECORD_SIZE))
        record[0x280:0x2C0] = bytes(0x40)
        choice = rng.choice((0, 1, 2, 2))
        limit = rng.choice((2, 2, 4, 16)) if choice < 2 else rng.choice((3, 6, 9, 16, 16))
        record[0x308:0x30C], record[0x310:0x314] = pack('<I', choice), pack('<i', limit)
        record[0x528:0x530] = pack("<ii", rng.randrange(2), rng.randrange(2))  # A guest dropped earlier; the beacon busy.
        arm.mem_write(RECORD, bytes(record)), arm.mem_write(SAVE+0x1630, bytes(16))
        own.update(name=bytes(rng.randrange(256) for _ in range(22)), address=bytes(rng.randrange(256) for _ in range(6)),
                   number=rng.randrange(16), choice=choice, later=[], rng=rng, frame=0, takes=1, join=JOIN, drop=DROP)
        top, bottom = rng.randrange(32), rng.choice((rng.randrange(32), 31))
        for at, level in ((108, top), (220, bottom)):
            arm.mem_write(DISPLAY+at, pack('<H', level | rng.choice((0, 0x4000, 0x8000))))
        call(START, RUNNER, PROGRAM)
        mine = native.hostRoomCreate(bytes(record), SAVE, own['name'] + own['address'], top, bottom)
        stuck_open, stuck_leave = rng.random() < 0.08, rng.random() < 0.08
        busy = rng.choice((0.02, 0.06))
        arrivals, departures = rng.choice((0.01, 0.03, 0.08)), rng.choice((0.002, 0.01))
        wireless, pending, delay, linked = 1, None, 0, set()
        held, x, y = False, 0, 0
        out, mine_record, sent_out, player_out = (c.c_int*18)(), (c.c_uint8*RECORD_SIZE)(), (c.c_int*3)(), (c.c_uint8*28)()
        for frame in range(5000):
            own['frame'] = frame
            ours = signed(RUNNER) == PROGRAM
            # The library's calls between frames.
            for when, what, value in [item for item in own['later'] if item[0] <= frame]:
                own['later'].remove((when, what, value))
                if ours:
                    library_call(mine, 2 if what == 'beacon' else 3, BEACON_CHANGED if what == 'beacon' else SENT, slot=value)
            if wireless == 4 and ours:
                if rng.random() < arrivals:
                    slot = rng.randrange(1, 16)
                    if slot not in linked:
                        kind = choice if rng.random() < 0.9 else rng.randrange(3)
                        player = bytes(rng.randrange(256) for _ in range(28))
                        if library_call(mine, 0, own['join'], player, slot, kind):
                            linked.add(slot)
                            joins += 1
                        else:
                            turned += 1
                if linked and rng.random() < departures:
                    slot = rng.choice(sorted(linked))
                    linked.discard(slot)
                    library_call(mine, 1, own['drop'], slot=slot)
                    drops += 1
            pressed = False
            if held:
                held = rng.random() < 0.9
                if rng.random() < 0.3:
                    y = min(191, max(0, y + rng.randrange(-20, 21)))
            elif rng.random() < busy:
                held = pressed = True
                x, y = rng.choice(((rng.randrange(236, 256), rng.randrange(40, 196)), (rng.randrange(256), rng.randrange(192)),
                                   (rng.randrange(92, 148), rng.randrange(2, 42)), (rng.randrange(200, 256), rng.randrange(30))))
                if rng.random() < 0.9 and frame < 2500 and y < 24 and x >= 208:
                    x = 150  # Rarely leave early.
            back = int(rng.random() < (0.0003 if frame < 2500 else 0.01))
            if pending is not None:
                delay -= 1
                if delay <= 0:
                    wireless, pending = pending, None
            alone = int(not linked or rng.random() < 0.05)
            own['takes'] = int(rng.random() < 0.85)
            arm.mem_write(WIRELESS, pack('<i', wireless)), arm.mem_write(ALONE, pack('<H', alone))
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', back << 1))
            events.clear(), sent.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAM
            if ours and limit >= 6:
                for i, update in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            n = native.hostRoomUpdate(mine, (c.c_int*9)(pressed, held, x, y, back, wireless, alone, own['takes'], own['number']),
                                      got, out, mine_record, sent_out, player_out)
            assert sorted(got[:n]) == sorted(events), (case, frame, got[:n], events)
            for event in events:
                if event == 101 and pending is None and not stuck_open:
                    pending, delay = 7, rng.randrange(3, 40)
                elif event == 102 and pending is None:
                    pending, delay = 4, rng.randrange(3, 40)
                elif event == 107 and pending is None and not stuck_leave:
                    pending, delay = 1, rng.randrange(5, 60)
                    linked.clear()
            assert sent_out[0] == len(sent), (case, frame, sent_out[0], sent)
            if sent:
                mask, slot, player = sent[0]
                assert (sent_out[1], sent_out[2]) == (mask, slot), (case, frame, sent_out[:], sent)
                assert slot < 0 or bytes(player_out) == player, (case, frame)
                messages += 1
            exit = 0
            if signed(WORK) == 1:
                exit = 1
                assert signed(SAVE+0x1640) == 0x020E57E8 and signed(WORK+4) == 0x02074614
            elif signed(SAVE+0x163C) == 0x020E5998:
                exit = 3
                assert signed(WORK+4) == 0x02074998
            elif not ours:
                exit = 2
                assert signed(RUNNER) == 0x020E5740 or signed(RUNNER+12) == 0x020E5740, hex(signed(RUNNER))
            expected = [signed(RUNNER+8) if ours else 6, signed(WORK+0x62C), exit, signed(WORK+0x634), signed(WORK+0x638),
                        signed(BUFFER+0x3094), signed(BUFFER+0x30A4), signed(BUFFER+0x3098), signed(BUFFER+0x30A0),
                        half(BUFFER+0x3080), half(BUFFER+0x3084), half(BUFFER+0x3086), signed(BUFFER+0x3088),
                        signed(BUFFER+0x308C), signed(BUFFER+0x3090), half(WORK+0x1284),
                        *(half(DISPLAY+at) & 31 for at in (108, 220))]
            assert out[:] == expected, (case, frame, (pressed, held, x, y, back, wireless, alone), out[:], expected)
            theirs = bytes(arm.mem_read(RECORD, RECORD_SIZE))
            if bytes(mine_record)[4:] != theirs[4:]:
                wrong = [hex(0x1640+i) for i in range(4, RECORD_SIZE) if mine_record[i] != theirs[i]]
                raise AssertionError((case, frame, wrong[:12]))
            frames += 1
            if exit:
                ends[exit] += 1
                break
        native.hostRoomDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[1] > 15 and ends[2] > 30 and ends[3] > 30, ends
    print(f'Matched {frames:,} frames of 300 hosts with {joins:,} guests joining, {turned:,} turned away, {drops:,} dropping '
          f'and {messages:,} messages: {ends[3]} games began, {ends[2]} went back to the list and {ends[1]} links gave up')
