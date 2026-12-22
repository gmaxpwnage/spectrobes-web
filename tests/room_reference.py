"""The room of a chamber: its menu, stroking, the choice of a partner and laying out minerals."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, SAVE, SLOTS, POINTS, SPRITES, DUMMY = 0x02140000, 0x02180000, 0x021A0000, 0x021A0100, 0x021A1000, 0x021A2000
PAIR, BEHAVIORS, ROOM = WORK+0x3C4C, WORK+0x3BBC, WORK+0x3FA0
PEN, KEYS, SAVE_POINTER, SLOT_POINTER, DISPLAY = 0x02089BD4, 0x020845FC, 0x02089AF4, 0x020BA3E4, 0x02089C10
SETUP, FEED = 0x0209E8F4, 0x0209EB18
BUTTON_START, BUTTON_UPDATE = 0x020988B4, 0x020986C8
FEEDING, OVERVIEW, STATUS, EVOLVING, FADE = 0x0209EFE0, 0x0209F1CC, 0x0209F0F0, 0x0209EF94, 0x0209F368
NEXT, PUSH, SOUND, EVENT = 0x02010A88, 0x02010AAC, 0x0202752C, 0x02017344
PARTNERS_UNDER_PEN, MINERALS_UNDER_PEN = 0x0209C95C, 0x0209C800
UNPROJECT, EXPRESS, VOICE, EXTRA_TIME, CREATE = 0x0202E9B4, 0x0209A45C, 0x0209AA50, 0x02097FB4, 0x0201CFF4
# Drawing, texts and the camera. The last one only stops a sound.
IGNORED = (0x0202EF04, 0x0202F310, 0x020426A4, 0x02042738, 0x02020E98, 0x02012558, 0x02023394, 0x0201D3D0, 0x020393FC,
           0x02019568, 0x0202751C)
CORNERS = ((192, 192), (224, 192), (256, 192), (256, 128), (256, 160), (208, 0))
OPEN, WAITING, CLOSED = range(3)
IDLE, CHOSEN, STROKING, ASKING, LAYING = range(5)


def compare_room(arm, call, native):
    rng = Random(0x400C)
    phase, under, mineral_under, near, events, ticked, unlocked = 0, None, None, (0, 0, 0), [], [], ()

    def stub(uc, pc, size, user):
        nonlocal phase
        r0, r1, r2 = (uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        result, bits = 0, 0
        if pc == PUSH:
            phase = r0
        elif pc == SOUND:
            events.append((0, r2, 0))
        elif pc == VOICE:
            assert r2 == 140
            events.append((1, r1, 0))
        elif pc == EXPRESS:
            assert r2 == 4
            events.append((2, (r0-BEHAVIORS)//68, r1))
        elif pc == EVENT:
            result = r0 in unlocked
        elif pc == EXTRA_TIME:
            ticked.append(r1)
        elif pc == CREATE:
            result = DUMMY
        elif pc == UNPROJECT:
            uc.mem_write(r2, pack('<3i', *near))
        elif pc == PARTNERS_UNDER_PEN:
            for i in range(2):
                at = BEHAVIORS+68*i+14
                uc.mem_write(at, pack('<H', unpack('<H', uc.mem_read(at, 2))[0] & ~0x300))
            if under is not None:
                bits = 1 << 8+under
        elif pc == MINERALS_UNDER_PEN and mineral_under is not None:
            bits = 1 << 16+mineral_under
        if bits:
            uc.mem_write(ROOM+12, pack('<I', unpack('<I', uc.mem_read(ROOM+12, 4))[0] | bits))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (NEXT, PUSH, SOUND, EVENT, PARTNERS_UNDER_PEN, MINERALS_UNDER_PEN, UNPROJECT, EXPRESS, VOICE, EXTRA_TIME, CREATE, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 8), (SAVE_POINTER, 4), (SLOT_POINTER, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SLOT_POINTER, pack('<I', SLOTS))
    native.roomCreate.restype = c.c_void_p
    native.roomCreate.argtypes = [c.c_int, c.c_char_p, c.c_int, c.c_int, c.c_void_p]
    native.roomUpdate.argtypes = [c.c_void_p]*3
    native.roomRead.argtypes, native.roomFinishMeal.argtypes = [c.c_void_p]*2, [c.c_void_p, c.c_int]
    native.roomDestroy.argtypes = [c.c_void_p]
    frames, seen, exits, told, laid = 0, Counter(), Counter(), Counter(), 0

    for case in range(400):
        feeding = rng.random() < 0.4
        partners = [(rng.random() < 0.85, rng.choice((1, 20, 99, 101, 124, 201, 224, 225)), rng.randrange(1, 4)) for _ in range(2)]
        partners = [partner if partner[0] else (0, 0, 2) for partner in partners]
        tray = bytes(rng.choice((0, rng.randrange(1, 65))) for _ in range(5)) if feeding else bytes(5)
        unlocked = [event for event in (317, 318, 321) if rng.random() < 0.8]
        feelings = [7, 7]
        arm.mem_write(WORK, bytes(0x4100)), arm.mem_write(SAVE, bytes(0x2000)), arm.mem_write(SPRITES, bytes(0x400))
        arm.mem_write(SAVE+0x1BE0, tray)
        arm.mem_write(SLOTS, pack('<5I', *(POINTS+16*i for i in range(5)))+bytes(24))
        for i, (there, species, mood) in enumerate(partners):
            arm.mem_write(PAIR+60+64*i, pack('<H', species)), arm.mem_write(PAIR+0x152+i, bytes([mood]))
            arm.mem_write(PAIR+0x14C+2*i, pack('<H', i if there else 0xFFFF))
        call(SETUP, WORK)
        if feeding:
            call(FEED, WORK)
        numbers = [number for number in range(1, 7) if (number != 4 or 317 in unlocked) and (number != 5 or 321 in unlocked)]
        for number in numbers:
            at = SPRITES+80*number
            arm.mem_write(at+0x14, pack('<2i', *(corner << 16 for corner in CORNERS[number-1])))
            arm.mem_write(at+0x34, pack('<I', ROOM)), arm.mem_write(ROOM+4, pack('<I', number))
            call(BUTTON_START, 0, at)
        arm.mem_write(ROOM+4, pack('<I', 0))
        phase = FEEDING if feeding else OVERVIEW
        mine = native.roomCreate(feeding, tray, 317 in unlocked, 321 in unlocked,
                                 (c.c_int*6)(*(value for partner in partners for value in partner)))
        x = y = 0
        down, finished = False, False
        leave_at = rng.choice((60, 300))

        for frame in range(500):
            view, step, choice, _ = (unpack('<4i', arm.mem_read(ROOM+at, 16))[i] for at, i in ((8, 0), (0, 0), (4, 0), (8, 0)))
            states = unpack('<5i', arm.mem_read(WORK+0x3AD0, 20))
            pressed, back, mineral_under = False, False, None
            before = down
            down = rng.random() < (0.97 if step == STROKING else 0.85) if down else rng.random() < 0.3
            pressed = down and not before
            if pressed:
                where, under = rng.random(), None
                x, y = rng.randrange(256), rng.randrange(192)
                present = [i for i in range(2) if partners[i][0]]
                if view == 1:
                    present = [unpack('<I', arm.mem_read(PAIR+0x158, 4))[0]-1]
                if where < 0.45 and present:
                    under = rng.choice(present)
                elif where < 0.8:
                    number = rng.choice([number for number in numbers if number != 2 or frame > leave_at] if frame > leave_at
                                        else [number for number in numbers if number in (1, 4)])
                    at = [value >> 16 for value in unpack('<2i', arm.mem_read(SPRITES+80*number+0x14, 8))]
                    x, y = max(at[0], 0)+rng.randrange(-2, 35), max(at[1], 0)+rng.randrange(-2, 35)
                if view == 2 and rng.random() < 0.6:
                    on_tray = [i for i in range(5) if tray[i] and states[i]]
                    mineral_under = rng.choice(on_tray) if on_tray else None
                if view == 2 and frame > leave_at and rng.random() < 0.3:
                    x, y = rng.randrange(204, 260), rng.randrange(0, 28)
            elif down:
                if rng.random() < 0.5:
                    x, y = rng.choice((rng.randrange(66, 190), rng.randrange(256))), rng.choice((rng.randrange(20, 28), rng.randrange(192)))
                if under is not None and partners[1-under][0] and view == 0 and rng.random() < 0.03:
                    under = 1-under
            else:
                under = None
                back = frame > leave_at and rng.random() < 0.05
            x, y = max(0, min(x, 259)), max(0, y)
            near = tuple(rng.randrange(-limit, limit) for limit in (400000, 60000, 300000))
            for i in range(2):
                if rng.random() < 0.05:
                    feelings[i] = rng.choice((1, 2, 3, 7, 5) if rng.random() < 0.2 else (1, 2, 3, 7))
                arm.mem_write(BEHAVIORS+68*i+0x30, bytes([feelings[i]]))
            arm.mem_write(PEN+2, pack('<H', down | pressed << 2)), arm.mem_write(PEN+16, pack('<2H', x, y))
            arm.mem_write(KEYS+6, pack('<H', back << 1))
            events.clear(), ticked.clear()
            for number in numbers:
                call(BUTTON_UPDATE, 0, SPRITES+80*number)
            current = phase
            call(current, WORK)
            # Drawing notes the feelings that it shows.
            arm.mem_write(WORK+0x3C4A, bytes(feelings))

            data = (c.c_int*12)(pressed, down, x, y, back, -1 if under is None else under,
                                -1 if mineral_under is None else mineral_under, *feelings, *near)
            got = (c.c_int*48)()
            size = native.roomUpdate(mine, data, got)
            assert [tuple(got[3*i:3*i+3]) for i in range(size)] == events, (case, frame, data[:], got[:3*size], events)
            step, choice, view = unpack('<3i', arm.mem_read(ROOM, 12))
            result, count = unpack('<2H', arm.mem_read(ROOM+16, 4))
            state = CLOSED if phase == FADE else WAITING if phase == EVOLVING else OPEN
            out = (c.c_int*44)()
            native.roomRead(mine, out)
            if state == OPEN:
                assert [out[1], out[2]] == [view, step], (case, frame, data[:], out[:9], (view, step))
                if step in (CHOSEN, ASKING):
                    assert out[3] == choice, (case, frame)
                if step in (CHOSEN, STROKING):
                    assert out[6] == count, (case, frame, out[6], count)
                assert out[5] == (result if step == ASKING else 0), (case, frame)
                assert out[4] == unpack('<I', arm.mem_read(PAIR+0x158, 4))[0], (case, frame)
            flags = [unpack('<H', arm.mem_read(BEHAVIORS+68*i+14, 2))[0] >> 9 & 1 for i in range(2)]
            if current in (OVERVIEW, STATUS):
                assert out[7:9] == flags and ticked == [i for i in range(2) if flags[i] and partners[i][0]], (case, frame, out[7:9], flags)
            expected = []
            for number in range(1, 6):
                expected += unpack('<2i', arm.mem_read(SPRITES+80*number+0x14, 8)) if number in numbers else (0, 0)
            assert out[9:19] == expected, (case, frame, out[9:19], expected)
            if current == FEEDING:
                states = unpack('<5i', arm.mem_read(WORK+0x3AD0, 20))
                expected = []
                for i, kind in enumerate(states):
                    at = WORK+0x2F18+600*i
                    ground = unpack('<I', arm.mem_read(at+16, 4))[0]
                    assert ground in (0, 1024, 4096)
                    expected += (kind, *unpack('<3i', arm.mem_read(at+0x40, 12)), ground == 4096) if kind else (0,)*5
                assert out[19:] == expected, (case, frame, data[:], out[19:], expected)
                laid += 4 in states
                # A partner eats up what lies there.
                for i, kind in enumerate(states):
                    if kind == 4 and rng.random() < 0.05:
                        arm.mem_write(SLOTS+0x24+i, b'\x80'), arm.mem_write(WORK+0x3AD0+4*i, bytes(4))
                        native.roomFinishMeal(mine, i)
            seen[view, step] += 1
            told.update(kind for kind, *_ in events)
            frames += 1
            if state == CLOSED:
                assert out[0] == CLOSED
                assert out[3] == (0 if current == EVOLVING else choice), (case, frame, out[3], choice)
                assert out[4] == unpack('<I', arm.mem_read(PAIR+0x158, 4))[0]
                exits['evolution' if current == EVOLVING else (view, choice)] += 1
                break
            assert out[0] == state, (case, frame, out[0], state)
        native.roomDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(exits[end] > 2 for end in ('evolution', (2, 6), *((0, choice) for choice in range(2, 7)))), exits
    assert all(seen[at] > 50 for at in ((0, IDLE), (0, CHOSEN), (0, STROKING), (0, ASKING), (1, IDLE), (1, STROKING), (2, LAYING))), seen
    assert all(told[kind] > 20 for kind in range(3)) and laid > 100, (told, laid)
    print(f'Matched {frames:,} frames of 400 visits to the chamber room')
