"""The list of stored Spectrobes: sorting, looking at one, releasing one, and the collected custom parts."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

WORK, SAVE, STORAGE, SPRITES, HEAP = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A4000
PEN, KEYS, SAVE_POINTER, ARGUMENT, SCREEN, DISPLAY = 0x02089BD4, 0x02089B7A, 0x02089AF4, 0x02089BC4, 0x020E9644, 0x02089C10
NEXT_PHASE, SOUND, SPECIES_ROW, PART_ROW, ALLOCATE = 0x02010A88, 0x0202752C, 0x02023758, 0x02023394, 0x0201FBD0
# Drawing, texts and models.
IGNORED = (0x0201FB50, 0x020CAD4C, 0x0209FA64, 0x0209FAC8, 0x020A0590, 0x020A0CBC, 0x020A0DE4, 0x020A0F50, 0x020A1B2C,
           0x020A1DA0, 0x020A1E0C, 0x020A21C8)
# The four tabs, which the parts do not have, then the arrows and the bar.
CONTROLS = (*((0x0209D900, number) for number in range(4)), (0x0209DAAC, 0), (0x0209DBB8, 0), (0x0209DD08, 0))
CHOOSE, WAIT = 0x0209F10C, 0x0209FE08
VIEW, RELEASE, PARTS = range(3)
FRIEND = 0x1E
# Species in the save: children, adults, evolved forms and the special ones.
SPECIES = (*range(1, 23), *range(101, 123), *range(201, 226), *range(301, 308))


def _record(rng, number, location):
    record = bytearray(rng.randbytes(64))
    record[0:2] = pack('<H', rng.choice(SPECIES))
    record[0x11] = rng.choice((1, 5, 5, rng.randrange(1, 100)))
    record[0x13] = location
    record[0x1C:0x20] = pack('<2H', number, rng.randrange(1, 300))
    return bytes(record)


def compare_spectrobe_list(arm, call, native, rom):
    rng = Random(0x5E1C)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = lambda index: bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*index))])
    species_table, part_table = table(0x7D2), table(2000)
    sounds, ended = [], False

    def species_row(species):
        return 69 if not species else species-(1 if species < 101 else 79 if species < 201 else 157 if species < 301 else 232)

    def stub(uc, pc, size, user):
        nonlocal ended
        result = 0
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == NEXT_PHASE:
            ended = True
        elif pc == SPECIES_ROW:
            at = 80*species_row(uc.reg_read(UC_ARM_REG_R1))
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), species_table[at:at+80])
        elif pc == PART_ROW:
            at = 54*(uc.reg_read(UC_ARM_REG_R1)-1)
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), part_table[at:at+54])
        elif pc == ALLOCATE:
            result = HEAP
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (NEXT_PHASE, SOUND, SPECIES_ROW, PART_ROW, ALLOCATE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 8), (SAVE_POINTER, 4), (ARGUMENT, 4), (SCREEN, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SCREEN, pack('<I', WORK))
    native.listCreate.restype = c.c_void_p
    native.listCreate.argtypes = [c.c_int, c.c_char_p, c.c_char_p, c.c_char_p, c.c_char_p, c.c_uint, c.c_int]
    native.listUpdate.argtypes = native.listRecords.argtypes = [c.c_void_p]*3
    native.listRead.argtypes = native.listEntries.argtypes = [c.c_void_p]*2
    native.listDestroy.argtypes = [c.c_void_p]
    frames, seen, orders, exits, released, forgotten = 0, Counter(), set(), Counter(), 0, 0

    for case in range(200):
        purpose, may_release = case % 5 % 3, rng.random() < 0.8
        count = rng.choice((0, 1, 7, 60, 255, 256))
        numbers = rng.sample(range(1, 300), 263)
        stored = [_record(rng, numbers[i], rng.choice((0, 0, 0, rng.randrange(12)))) for i in range(count)]
        stored += [bytes(64)]*(256-count)
        team = [_record(rng, numbers[256+i], i+1) if rng.random() < 0.8 else bytes(64) for i in range(7)]
        for i in range(7):
            if any(team[i]) and count:
                # Friends are in the storage.
                team[i] = team[i][:FRIEND]+rng.choice(stored[:count])[0x1C:0x1E]+team[i][FRIEND+2:]
        density = rng.choice((0.1, 1))
        parts = bytes(rng.randrange(1, 100) if rng.random() < density else 0 for _ in range(138))
        arm.mem_write(WORK, bytes(0x8D00)), arm.mem_write(SPRITES, bytes(0x1000)), arm.mem_write(SAVE, bytes(0x8000))
        arm.mem_write(STORAGE, b''.join(stored)), arm.mem_write(SAVE+0x1120, pack('<I', STORAGE))
        arm.mem_write(SAVE+0x1124, b''.join(team)), arm.mem_write(SAVE+0x1478, parts)
        arm.mem_write(SAVE+8+162//32*4, pack('<I', may_release << 162 % 32))
        # 3 is the list that the player opens from the viewer. It is the same as 0.
        arm.mem_write(ARGUMENT, pack('<I', 3 if purpose == VIEW and rng.random() < 0.5 else purpose))
        call(0x0209EC3C, WORK)
        for i, (_, number) in enumerate(CONTROLS):
            arm.mem_write(SPRITES+76*i+0x34, pack('<I', number))
        controls = range(4 if purpose == PARTS else 0, len(CONTROLS))
        mine = native.listCreate(purpose, b''.join(stored), b''.join(team), parts, species_table, len(species_table), may_release)
        x = y = steps = 0
        held = ended = shoulder = False
        target = None
        leave_at = rng.choice((150, 400))

        for frame in range(400):
            work = arm.mem_read(WORK, 0x2124)
            asking, pen, order = unpack_from('<3i', work, 0x4EC)
            listed, = unpack_from('<i', work, 0x20F8)
            scroll, = unpack_from('<i', work, 0x2114)
            pressed = released_pen = accept = back = left = right = False
            if asking:
                choice = rng.randrange(12)
                if held:
                    held, released_pen = False, True
                elif choice < 4:
                    held = pressed = True
                    x, y = rng.choice((rng.randrange(46, 98), rng.randrange(158, 210))), rng.randrange(170, 186)
                elif choice < 7:
                    accept, left, right = ((1, 0, 0), (0, 1, 0), (0, 0, 1))[choice-4]
                elif choice == 7:
                    accept, back, left, right = (rng.randrange(2) for _ in range(4))
            elif not held:
                if rng.random() < 0.5:
                    held = pressed = True
                    target, steps = None, rng.randrange(3)
                    where = rng.random()
                    if where < 0.5 and listed:
                        # An entry or the place behind the last one.
                        entry = rng.randrange(listed+1)
                        row = min(max(entry//5, scroll//48), scroll//48+3)
                        x = rng.randrange(48)+entry % 5*48
                        y = min(max(row*48-scroll+38+rng.randrange(48), 33), 191)
                        # Looking at one ends the visit, so it is rare at first.
                        if purpose != VIEW or frame > leave_at or rng.random() < 0.05:
                            reach = rng.choice((2, 14))
                            target = (129+rng.randrange(-reach, reach+1), 17+rng.randrange(-reach, reach+1))
                    elif where < 0.65:
                        x, y = rng.randrange(236, 256), rng.randrange(30, 192)
                    elif where < 0.8:
                        x, y = rng.randrange(238, 256), rng.choice((rng.randrange(33, 51), rng.randrange(180, 192)))
                    else:
                        x, y = rng.randrange(100), rng.randrange(34)
                    if frame > leave_at and rng.random() < 0.05:
                        x, y = rng.randrange(190, 256), rng.randrange(22)
                else:
                    back = frame > leave_at and rng.random() < 0.02
            elif steps:
                steps -= 1
                x, y = target or (min(max(x+rng.randrange(-20, 21), 0), 255), min(max(y+rng.randrange(-30, 31), 0), 191))
            else:
                held, released_pen = False, True
                if target:
                    x, y = target
            if rng.random() < (0.3 if shoulder else 0.03):
                shoulder = not shoulder
            arm.mem_write(PEN+2, pack('<H', held | pressed << 2 | released_pen << 3))
            arm.mem_write(PEN+16, pack('<4H', x, y, x, y))
            arm.mem_write(KEYS, pack('<3H', rng.choice((0x100, 0x200, 0x300)) if shoulder else 0, 0,
                                     accept | back << 1 | right << 4 | left << 5))
            before = bytes(arm.mem_read(STORAGE, 0x4000)) if asking == 1 else None
            sounds.clear()
            leaving, ended = ended, False
            call(WAIT if leaving else CHOOSE, WORK)
            if not leaving:
                for i in controls:
                    call(CONTROLS[i][0], WORK+0x4BC, SPRITES+76*i)
            closed = leaving and ended
            played = (c.c_uint8*8)()
            made = native.listUpdate(mine, (c.c_int*9)(pressed, released_pen, x, y, accept, back, left, right, held or shoulder),
                                     played)
            assert list(played[:made]) == sounds, (case, frame, (pressed, released_pen, x, y), list(played[:made]), sounds)

            work = bytes(arm.mem_read(WORK, 0x2124))
            word = lambda offset: unpack_from('<i', work, offset)[0]
            to_viewer, cursor = word(4), unpack('<i', arm.mem_read(WORK+0x8CA8, 4))[0]
            step = 4 if closed else 3 if ended or leaving else word(0x4EC)
            size = word(0x20F8)
            got = (c.c_int*11)()
            native.listRead(mine, got)
            expected = [step, word(0x4F0), word(0x4F4), word(0x2104), word(0x2114), cursor, word(0x2120), word(0x2108),
                        word(0x210C), size, to_viewer]
            assert got[:] == expected, (case, frame, (pressed, released_pen, x, y, accept, back, left, right), got[:], expected)
            if sounds or not frame:
                mine_listed = (c.c_uint16*256)()
                native.listEntries(mine, mine_listed)
                theirs = [unpack_from('<I', work, 0x4F8+28*i+0x14)[0] for i in range(size)]
                if purpose != PARTS:
                    theirs = [(at-STORAGE)//64 for at in theirs]
                assert mine_listed[:size] == theirs, (case, frame, word(0x4F4))
            if before is not None:
                records, members = c.create_string_buffer(0x4000), c.create_string_buffer(448)
                native.listRecords(mine, records, members)
                after = bytes(arm.mem_read(STORAGE, 0x4000))
                assert records.raw == after, (case, frame, 'storage')
                theirs = bytes(arm.mem_read(SAVE+0x1124, 448))
                assert members.raw == theirs, (case, frame, 'team')
                released += before != after
                forgotten += theirs != b''.join(team)
                team = [theirs[64*i:64*i+64] for i in range(7)]
            if word(0x2104) >= 0 and to_viewer and not leaving:
                entry = unpack_from('<I', work, 0x4F8+28*word(0x2104)+0x14)[0]
                assert unpack('<I', arm.mem_read(SAVE+0x10F0, 4))[0] == entry
            seen[purpose, step] += 1
            orders.add(word(0x4F4))
            frames += 1
            ended = ended or leaving
            if closed:
                exits[to_viewer] += 1
                break
        native.listDestroy(mine)

    # The search for friends in the storage, which really goes through the save.
    number, friend = 777, lambda at: unpack('<H', arm.mem_read(at+FRIEND, 2))[0]
    record = bytearray(64)
    record[0:2], record[FRIEND:FRIEND+2] = pack('<H', 101), pack('<H', number)
    arm.mem_write(STORAGE, bytes(record)*256), arm.mem_write(SAVE+0x1124, bytes(record)*256)
    call(0x0209F474, number)
    assert all(friend(STORAGE+64*i) == number and not friend(SAVE+0x1124+64*i) for i in range(256))

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    for wanted in ((VIEW, 3), (RELEASE, 1), (RELEASE, 2), (PARTS, 0)):
        assert seen[wanted] > 20, (wanted, seen)
    assert orders == {0, 1, 2, 3} and exits[0] > 20 and exits[1] > 20, (orders, exits)
    assert released > 100 and forgotten > 10, (released, forgotten)
    print(f'Matched {frames:,} frames of 200 Spectrobe lists with {released} released')
