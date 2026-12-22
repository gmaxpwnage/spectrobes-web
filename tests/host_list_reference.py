"""The list of nearby games in overlay 7: stations come and go, the player scrolls, joins, opens a game or leaves."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2

WORK, BUFFER, SPRITES, SAVE, BEACON = 0x02140000, 0x02150000, 0x02158000, 0x02180000, 0x0215C000
RUNNER, PROGRAM, WORK_POINTER, WIRELESS = WORK+0x614, 0x020E5740, 0x020E9A50, 0x0208AA14
PEN, KEYS, SAVE_POINTER = 0x02089BD4, 0x02089B70, 0x02089AF4
RUN, START, ALLOCATE, SOUND, MAKE_SPRITE, HEAR = 0x020CBD60, 0x020CBE84, 0x0201FBD0, 0x0202752C, 0x0201D068, 0x020CA668
# What the scene asks of the wireless library, in the order of HostList::Request.
REQUESTS = (0x02025888, 0x02024520, 0x02026670, 0x02024FC8)
# Texts, the list's drawing, sprites and the scrolling background.
IGNORED = (0x0201FB50, 0x0201E294, 0x020CAC98, 0x020C808C, 0x020CB614, 0x020CB44C, 0x020CB6A0, 0x02025DC8, 0x020268DC)
# The scroll bar, its up and its down arrow: update and first picture (020C78A0).
SPRITE_LIST = [(0x020C8B68, 0x020E5764), (0x020C87B4, 0x020E5920), (0x020C85CC, 0x020E5CF8)]


def compare_host_list(arm, call, native):
    rng = Random(0x5CA7)
    events = []
    signed = lambda at: unpack('<i', arm.mem_read(at, 4))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc in REQUESTS:
            events.append(100 + REQUESTS.index(pc))
        elif pc == ALLOCATE:
            result = BUFFER
        elif pc == MAKE_SPRITE:
            result = SPRITES+0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (SOUND, ALLOCATE, MAKE_SPRITE, *REQUESTS, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (WORK_POINTER, 4), (WIRELESS, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.hostsCreate.restype = c.c_void_p
    native.hostsCreate.argtypes = [c.c_void_p, c.c_int, c.c_int]
    native.hostsCreate.argtypes = [c.c_int]*3
    native.hostsUpdate.argtypes = native.hostsHear.argtypes = [c.c_void_p]*4
    native.hostsHear.argtypes = [c.c_void_p, c.c_char_p]
    native.hostsBeacon.argtypes = [c.c_void_p, c.c_int, c.c_void_p]
    native.hostsDestroy.argtypes = [c.c_void_p]
    frames, ends, heard, most, timeouts = 0, Counter(), 0, 0, 0

    for case in range(400):
        arm.mem_write(WORK, bytes(0x1300)), arm.mem_write(BUFFER, bytes(0x3100)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(SPRITES, bytes(0x1000))
        # The menu only gives 0 to 2. With another choice the setup (020C7D3C) writes through a stale register.
        choice, limit, on = rng.choice((0, 1, 2, 2)), rng.choice((2, 16, 5)), rng.randrange(2)
        arm.mem_write(SAVE+0x1948, pack('<I', choice)), arm.mem_write(SAVE+0x1950, pack('<i', limit))
        arm.mem_write(SAVE+0x1B64, pack('<i', on))
        for i, (_, picture) in enumerate(SPRITE_LIST):
            arm.mem_write(SPRITES+76*i, pack('<I', picture))
        call(START, RUNNER, PROGRAM)
        mine = native.hostsCreate(choice, limit, on)
        stations = [bytes(rng.randrange(256) for _ in range(6)) for _ in range(rng.choice((3, 12, 24)))]
        wireless, answer = rng.randrange(3), None
        held, x, y, previous = False, 0, 0, 0
        busy = rng.choice((0.05, 0.3))
        # In a quiet visit the beacons stop and the stations time out.
        quiet = case % 5 == 4
        silence, late = (rng.randrange(100, 300), 2200) if quiet else (3000, 1500)
        if quiet:
            busy = 0.002
        out, got, mine_bytes = (c.c_int*26)(), (c.c_int*16)(), (c.c_uint8*192)()
        for frame in range(3000):
            # Beacons arrive between frames.
            for _ in range(rng.choice((0, 0, 0, 1, 2)) if frame < silence else 0):
                beacon = bytearray(rng.randrange(256) for _ in range(192))
                beacon[4:10] = rng.choice(stations)
                beacon[0x4A] = 26 if rng.random() < 0.95 else rng.randrange(256)
                beacon[0x4B] = 1 if rng.random() < 0.9 else 0
                beacon[80:82] = pack('<H', choice if rng.random() < 0.9 else rng.randrange(4))
                arm.mem_write(BEACON, bytes(beacon))
                call(HEAR, BEACON)
                native.hostsHear(mine, bytes(beacon))
                heard += 1
            pressed = False
            if held:
                held = rng.random() < 0.9
                if rng.random() < 0.3:
                    y = min(191, max(0, y + rng.randrange(-20, 21)))
                elif rng.random() < 0.2:
                    y = rng.randrange(60, 180)  # Anywhere along the bar.
            elif rng.random() < busy:
                held = pressed = True
                x, y = rng.choice(((rng.randrange(232, 256), rng.randrange(40, 196)), (rng.randrange(256), rng.randrange(192)),
                                   (rng.randrange(20, 236), rng.randrange(44, 192)), (rng.randrange(200, 256), rng.randrange(30)),
                                   (rng.randrange(20, 160), rng.randrange(40))))
                if rng.random() < 0.15:
                    # The edges of the scroll bar and its arrows.
                    x, y = rng.randrange(240, 256), rng.choice((43, 44, 45, 55, 56, 59, 60, 177, 178, 181, 182, 193, 194))
                if rng.random() < 0.85 and frame < late:
                    x = min(x, 207) if y < 24 else x  # Rarely leave early.
                    if 24 <= x < 152 and 6 <= y < 38:
                        y = 40
            back = int(rng.random() < (0.001 if frame < late and not quiet else 0.02 if frame >= late else 0))
            # The library answers what the scene asked, now and then of its own accord.
            if answer is not None and rng.random() < 0.2:
                wireless, answer = answer, None
            elif rng.random() < 0.003:
                wireless = rng.randrange(3)
            arm.mem_write(WIRELESS, pack('<i', wireless))
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+14, pack('<H', back << 1))
            events.clear()
            call(RUN, WORK, RUNNER)
            ours = signed(RUNNER) == PROGRAM
            if ours:
                for i, (update, _) in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            count = native.hostsUpdate(mine, (c.c_int*6)(pressed, held, x, y, back, wireless), got, out)
            assert sorted(got[:count]) == sorted(events), (case, frame, got[:count], events)
            for event in events:
                if event >= 100:
                    answer = {100: 1, 101: 2, 102: 1, 103: 0}[event]
            mask = unpack('<H', arm.mem_read(WORK+0x1280, 2))[0]
            expected = [signed(RUNNER+8) if ours else 5, signed(WORK+0x62C), signed(WORK+0x634), mask, signed(BUFFER),
                        signed(BUFFER+0x1684), signed(BUFFER+0x168C), signed(BUFFER+0x3094), signed(SAVE+0x1950),
                        signed(SAVE+0x1B64), *(signed(WORK+0x123C+4*i) for i in range(16))]
            assert out[:] == expected, (case, frame, (pressed, held, x, y, back, wireless), out[:], expected)
            for slot in range(16):
                if mask >> slot & 1:
                    native.hostsBeacon(mine, slot, mine_bytes)
                    assert bytes(mine_bytes) == bytes(arm.mem_read(WORK+0x63C+192*slot, 192)), (case, frame, slot)
            timeouts += sum(1 for i in range(16) if out[10+i] == 0 and mask >> i & 1 == 0 and previous >> i & 1)
            previous = mask
            most = max(most, bin(mask).count('1'))
            frames += 1
            if not ours:
                ends[out[1]] += 1
                break
        native.hostsDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert ends[0] > 40 and ends[1] > 20 and ends[2] > 40 and most == 16 and timeouts > 100, (ends, most, timeouts)
    print(f'Matched {frames:,} frames of 400 visits to the list of nearby games with {heard:,} beacons and {timeouts} timeouts: '
          f'{ends[2]} joined, {ends[1]} opened their own and {ends[0]} went back')
