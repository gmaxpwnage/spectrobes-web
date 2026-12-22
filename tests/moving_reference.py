"""Moving Spectrobes between a chamber of the incubator, the team and the storage."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

WORK, SAVE, STORAGE, SPRITES, PALETTE = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A1000
SCREEN, PAIR = WORK+0x11BB4, WORK+0x124B8
PEN, PRESSED, KEYS, SAVE_POINTER, BLANK = 0x02089BD4, 0x02089B7E, 0x02084602, 0x02089AF4, 0x020B6630
SETUP, LISTS, STORE, PHASE, SCROLL, TICK = 0x020AEE84, 0x020AEC48, 0x020AF198, 0x020ADD68, 0x020AF4F0, 0x020969DC
NEXT_PHASE, SOUND, SPECIES_ROW, CLOCK = 0x02010A88, 0x0202752C, 0x02023758, 0x0204A694
# Drawing, files, texts, memory and the calendar.
IGNORED = (0x020237B8, 0x0201C868, 0x020AF200, 0x020AF2EC, 0x0200F0D8, 0x02006E44, 0x0201D1C8, 0x0201FB50, 0x02020D3C,
           0x0204A268, 0x0204A018)
# Sprites in the order of their updates: start, update, number and corner.
CONTROLS = ((0x020B2F2C, 0x020B2EB8, 0, 0, 142), (0x020B2DA0, 0x020B2CBC, 0, 216, 0), (None, 0x020B1060, 0, 120, 103),
            (0x020B1654, 0x020B1568, 0, 242, 92), (0x020B1654, 0x020B1568, 1, 242, 178), (0x020B1818, 0x020B16F4, 0, 250, 104))
CORNERS = ((82, 2), (134, 2), (2, 46), (35, 46), (75, 46), (108, 46), (141, 46), (174, 46), (214, 46))
CHILDREN, GROWN = range(1, 23), (*range(101, 123), *range(201, 226))
START, CHOOSE, LEAVE, ASK, WAIT, CLOSED = range(6)


def compare_moving(arm, call, native, rom):
    rng = Random(0x30C7)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*0x7D2))])
    rows = {unpack_from('<H', table, at)[0]: table[at:at+80] for at in range(0, len(table)-79, 80)}
    sounds, ended, now = [], False, 0

    def stub(uc, pc, size, user):
        nonlocal ended
        result = 0
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == NEXT_PHASE:
            ended = True
        elif pc == SPECIES_ROW:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), rows.get(uc.reg_read(UC_ARM_REG_R1), bytes(80)))
        elif pc == CLOCK:
            result = now
        elif pc == IGNORED[0]:
            result = PALETTE+0x100  # The table of the species, for the colors only.
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (NEXT_PHASE, SOUND, SPECIES_ROW, CLOCK, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (PRESSED, 2), (KEYS, 2), (SAVE_POINTER, 4), (BLANK, 64), (0x02089C10, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.movingCreate.restype = c.c_void_p
    native.movingCreate.argtypes = [c.c_char_p, c.c_int, c.c_void_p]
    native.movingUpdate.argtypes = [c.c_void_p, c.c_void_p, c.c_int, c.c_void_p]
    native.movingRead.argtypes = native.movingPlaces.argtypes = [c.c_void_p]*2
    native.movingStore.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_void_p]
    native.movingDestroy.argtypes = [c.c_void_p]
    frames, seen, refusals, moves, friendships = 0, Counter(), Counter(), Counter(), Counter()

    for case in range(300):
        chamber, light, joined = rng.randrange(4), rng.randrange(4), rng.random() < 0.95
        numbers = rng.sample(range(1, 0x10000), 256)
        records = [bytes(64)]*256
        free = rng.sample(range(256), 256)
        # Who lives where. The rest is in the storage, with gaps.
        homes = [(8+chamber, i) for i in range(2) if rng.random() < 0.8]
        homes += [(8+other, i) for other in range(4) if other != chamber for i in range(2) if rng.random() < 0.5]
        homes += [(1, 0)]*joined+[(place, 0) for place in range(2, 8) if rng.random() < (0.4 if place < 4 else 0.7)]
        homes += [(0, 0)]*min(rng.choice((0, 3, 30, 120, 230, 256)), 256-len(homes))
        # With few of them, friends meet again in the chamber.
        small = joined and rng.random() < 0.3
        if small:
            homes = [(8+chamber, 0), (8+chamber, 1), (1, 0), (2, 0), (0, 0)]
        start, elements = [None, None], [0, 0]
        for location, side in homes:
            place = free.pop()
            species = rng.choice(CHILDREN if location == 1 or (not 2 <= location < 8 and rng.random() < 0.4) else GROWN)
            record = bytearray(rng.randbytes(64))
            record[0:4] = pack('<2H', species, rng.choice((1, 60, 99)) if rng.random() < 0.93 else 0)
            record[0x12:0x14] = bytes((rng.randrange(8) | side << 3, location))
            record[0x14:0x18] = pack('<I', rng.choice((0, 1, 2, rng.randrange(20000))))
            record[0x1C:0x20] = pack('<2H', numbers[place], rng.choice(numbers))
            records[place] = bytes(record)
            if location == 8+chamber:
                start[side], elements[side] = place, unpack_from('<H', rows[species], 78)[0] % 8-1
        # Some already know each other.
        known = [place for place in range(256) if any(records[place])]
        for place in start:
            if place is not None and rng.random() < 0.8:
                other = rng.choice([at for at in start+(known if small else known[:3]) if at is not None])
                for a, b in (place, other), (other, place):
                    records[a] = records[a][:0x1E]+pack('<H', numbers[b])+records[a][0x20:]
        # A friendship starts in the first frame or later than this visit.
        time = rng.choice((None, 1, *(rng.randrange(50000, 0x107AC0) for _ in range(3))))
        now = rng.randrange(1, 0x30000000)

        arm.mem_write(WORK, bytes(0x12A00)), arm.mem_write(SAVE, bytes(0x2000)), arm.mem_write(BLANK, bytes(64))
        arm.mem_write(STORAGE, b''.join(records)+bytes(64)), arm.mem_write(SAVE+0x1120, pack('<I', STORAGE))
        arm.mem_write(SAVE+0x58, bytes([joined])), arm.mem_write(SAVE+0x15C8+chamber, bytes([light]))
        arm.mem_write(SAVE+0x15EC+4*chamber, pack('<i', -1 if time is None else time))
        arm.mem_write(PAIR+0x28, pack('<I', 6)), arm.mem_write(PAIR+0x150, bytes([chamber]))
        call(0x02096130, PAIR), call(0x02097400, PAIR), call(SETUP, WORK)
        arm.mem_write(SCREEN+48, pack('<5h', 0, 1, 0, 96, 1))
        call(LISTS, WORK)
        arm.mem_write(SPRITES, bytes(0x400)), arm.mem_write(PALETTE, bytes(0x100))
        for i, (begin, _, number, x, y) in enumerate(CONTROLS):
            arm.mem_write(SPRITES+80*i+0x14, pack('<2i', x << 16, y << 16))
            arm.mem_write(SPRITES+80*i+0x30, pack('<2I', PALETTE, SCREEN)), arm.mem_write(SCREEN, pack('<I', number))
            if begin:
                call(begin, SCREEN, SPRITES+80*i)
        saved = (c.c_int*5)(light, time is not None, time or 0, *elements)
        mine = native.movingCreate(b''.join(records), chamber, saved)
        x = y = steps = 0
        held = ended = closed = False
        target, leave_at = None, rng.choice((60, 300))

        def index(at):
            place = (at-STORAGE)//64
            return place if 0 <= place < 256 else -1

        for frame in range(600):
            screen = bytes(arm.mem_read(SCREEN, 0x50))
            step, scroll = unpack_from('<H', screen, 4)[0], unpack_from('<h', screen, 48)[0]
            pressed = released = accept = back = left = right = other = False
            if held and not steps:
                held, released = False, True
            elif held:
                steps -= 1
                back = rng.random() < 0.02
                x, y = target if target and steps < 2 else (rng.randrange(256), rng.randrange(192))
            elif step == ASK:
                choice = rng.randrange(12)
                if choice < 4:
                    held = pressed = True
                    target, steps = None, 0
                    x, y = rng.choice((rng.randrange(42, 79), rng.randrange(162, 199))), rng.randrange(160, 192)
                elif choice < 7:
                    accept, left, right = ((1, 0, 0), (0, 1, 0), (0, 0, 1))[choice-4]
                elif choice == 7:
                    accept, back, left, right = (rng.randrange(2) for _ in range(4))
            elif rng.random() < 0.5:
                held = pressed = True
                steps, where = rng.randrange(4), rng.random()
                spots = [(a+rng.randrange(-2, 34), b+rng.randrange(-2, 34)) for a, b in CORNERS]
                entries = [(rng.randrange(242), rng.randrange(94, 192)) for _ in range(6)]+[(rng.randrange(48), 97)]
                target = rng.choice((*spots, *spots[:2]*4, *entries))
                if where < 0.3:
                    x, y = rng.choice(entries)
                    target = rng.choice(spots[:2])
                elif where < 0.75:
                    x, y = rng.choice((*spots, *spots[:2]*3))
                elif where < 0.85:
                    x, y = rng.randrange(242, 258) % 256, rng.choice((rng.randrange(88, 112), rng.randrange(174, 192)))
                elif where < 0.97:
                    x, y = rng.randrange(241, 256), rng.randrange(101, 186)
                elif frame > leave_at:
                    x, y = rng.randrange(212, 256), rng.randrange(24)
                x, y = max(x, 0), max(y, 0)
                target = tuple(max(at, 0) for at in target)
            else:
                back = rng.random() < (0.1 if frame > leave_at else 0.001)
                accept, other = rng.random() < 0.1, rng.random() < 0.05
            keys = accept | back << 1 | right << 4 | left << 5
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2 | released << 3)), arm.mem_write(PEN+40, pack('<2H', x, y))
            arm.mem_write(KEYS, pack('<H', keys)), arm.mem_write(PRESSED, pack('<H', keys | other << 3 | 0x1000*rng.randrange(2)))
            before = bytes(arm.mem_read(SCREEN+64+0x840, 8))
            sounds.clear()
            call(PHASE, WORK)
            closed, ended = ended, False
            call(SCROLL, SCREEN)
            for i, (_, update, *_) in enumerate(CONTROLS):
                call(update, 0, SPRITES+80*i)
            call(TICK, PAIR)
            played = (c.c_uint8*8)()
            made = native.movingUpdate(mine, (c.c_int*9)(pressed, released, x, y, accept, back, left, right, bool(keys) or other),
                                       joined, played)
            assert list(played[:made]) == sounds, (case, frame, step, (pressed, released, x, y), list(played[:made]), sounds)

            screen = bytes(arm.mem_read(SCREEN, 0xC60))
            half = lambda at: unpack_from('<h', screen, at)[0]
            flags, target_entry = half(6), half(38)
            assert flags & ~0x27 == 0, flags
            over = flags >> 1 & 1
            spot = lambda place, entry: (0, place) if entry == 0x101 else (1, entry)
            number = unpack_from('<I', screen)[0] if screen[0xC59] == 1 else 0
            expected = [CLOSED if closed else half(4), 1 if flags & 1 else 2 if flags & 4 else 3 if flags & 0x20 else 0,
                        *((1, half(14)) if half(44) == 300 else (0, half(44))), over,
                        *(spot(half(36), target_entry) if over else (0, 0)), half(48), screen[0xC5A], number]
            got = (c.c_int*10)()
            native.movingRead(mine, got)
            assert got[:] == expected, (case, frame, (pressed, released, x, y, accept, back, left, right), got[:], expected)
            if sounds or not frame:
                places = (c.c_int16*270)()
                native.movingPlaces(mine, places)
                pointers = [*unpack_from('<9I', screen, 64+0x840), *unpack_from('<261I', screen, 64+0x420)]
                assert places[:] == [index(at) for at in pointers], (case, frame)
                moves[before != screen[64+0x840:64+0x848]] += 1
            refusals[number] += 11 in sounds
            seen[expected[0]] += 1
            frames += 1
            if closed:
                break
        if closed:
            call(STORE, WORK)
            after, rest = (c.c_uint8*0x4000)(), (c.c_int*2)()
            native.movingStore(mine, now, after, rest)
            theirs = bytes(arm.mem_read(STORAGE, 0x4000))
            assert bytes(after) == theirs, (case, [i for i in range(256) if bytes(after)[64*i:64*i+64] != theirs[64*i:64*i+64]])
            later = [unpack('<i', arm.mem_read(SAVE+0x15CC+8*chamber, 4))[0], unpack('<i', arm.mem_read(SAVE+0x15EC+4*chamber, 4))[0]]
            assert rest[:] == later, (case, rest[:], later)
            friendships['none' if later[1] == -1 else 'new' if later[1] == 0x107AC0 else 'kept'] += 1
        native.movingDestroy(mine)

    # By mistake two might claim the same place. The second one gets the other.
    for sides in ((0, 0), (1, 1), (1, 0), (0, 1)):
        records = [bytes([101, 0, 1])+bytes(15)+bytes([side << 3, 8])+bytes(44) for side in sides]+[bytes(64)]*254
        arm.mem_write(STORAGE, b''.join(records)), arm.mem_write(PAIR+0x150, b'\0')
        call(LISTS, WORK)
        mine, places = native.movingCreate(b''.join(records), 0, (c.c_int*5)()), (c.c_int16*270)()
        native.movingPlaces(mine, places)
        assert places[:2] == [index(at) for at in unpack('<2I', arm.mem_read(SCREEN+64+0x840, 8))], (sides, places[:2])
        native.movingDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[step] for step in range(START, CLOSED+1)) and all(refusals[why] > 10 for why in range(1, 5)), (seen, refusals)
    assert moves[True] > 1000 and all(friendships[end] > 20 for end in ('none', 'new', 'kept')), (moves, friendships)
    print(f'Matched {frames:,} frames of {sum(friendships.values())} visits that moved Spectrobes {moves[True]:,} times')
