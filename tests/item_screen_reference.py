"""The player's belongings: the four lists, using items, throwing fossils away and leaving."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

WORK, SAVE, TABLE, SPRITES, HEAP = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A4000
PEN, KEYS, SAVE_POINTER, ARGUMENT, SCREEN, DISPLAY = 0x02089BD4, 0x02089B7E, 0x02089AF4, 0x02089BC4, 0x020E9440, 0x02089C10
NEXT_PHASE, SOUND, ITEM_ROW, ALLOCATE, QUESTION, STATEMENT = (
    0x02010A88, 0x0202752C, 0x02023614, 0x0201FBD0, 0x0209B3A8, 0x0209B23C)
# Drawing, texts and other resources.
IGNORED = (0x0201FB50, 0x0201E294, 0x020CAC98, 0x020CAD4C, 0x02023810, 0x020234D0, 0x02098310, 0x02098404, 0x02098518,
           0x0209860C, 0x02099C5C, 0x0209A37C, 0x0209ADE0, 0x0209AE7C, 0x0209AEB4, 0x0209AF64, 0x0209B114, 0x0209B628,
           0x0209B748, 0x0209B978, 0x0209BA1C, 0x0209BD68, 0x0209BFEC, 0x0209C40C, 0x0209C510, 0x0209C7FC)
# The tabs, the arrows and the bar.
CONTROLS = ((0x02096CB4, 0), (0x02096CB4, 1), (0x02097130, 0), (0x02097248, 0), (0x020973A0, 0))
CHOOSE, WAIT = 0x02098BB0, 0x02099940
ITEMS, EQUIPMENT, FOSSILS, MINERALS = range(4)
MESSAGES = {0x4D2: 1, 0x4D5: 2, 0x4D6: 3, 0x4D9: 4}
PLACES = (30, 46, 99, 64)
NO_WAY_OUT = (0x100, 0x108, 0x1200, 0x1208, 0x1210, 0x1218, 0x1300, 0x4400, 0x4408, 0x6200, 0x6208, 0x6300)


class ItemSave(c.Structure):
    class Fossil(c.Structure):
        _fields_ = [('id', c.c_uint16), ('quality', c.c_uint8), ('flags', c.c_uint8)]
    _fields_ = [('mapId', c.c_uint16), ('hp', c.c_uint16), ('maxHp', c.c_uint16), ('mayDiscard', c.c_uint8),
                ('selectedItem', c.c_uint8), ('unlocked', c.c_uint32*2), ('inventory', c.c_uint8*35),
                ('counts', c.c_uint8*72), ('fossils', Fossil*99), ('vitals', c.c_uint16*14)]


def _make_save(rng, case):
    save = ItemSave()
    save.mapId = rng.choice((*NO_WAY_OUT, *(rng.randrange(0x7000) for _ in range(12)), 0x1201, 0x6301))
    density = rng.choice((0.1, 0.5, 1))
    for i in range(35):
        save.inventory[i] = rng.choice((1, 1, 2, 99)) if rng.random() < (density if i else 0.95) else 0
    for i in range(72):
        save.counts[i] = rng.randrange(1, 129) if rng.random() < density else 0
    save.unlocked[0], save.unlocked[1] = (sum((rng.random() < density) << bit for bit in range(32)) for _ in range(2))
    for i in range(rng.choice((0, 1, 20, 98, 99))):
        save.fossils[i].id, save.fossils[i].quality, save.fossils[i].flags = (
            rng.randrange(501, 523), rng.randrange(1, 101), rng.randrange(8))
    save.mayDiscard, save.selectedItem = rng.random() < 0.8, rng.choice((0, rng.randrange(47, 77)))
    health = lambda most: rng.choice((0, 1, most, rng.randrange(most+1)))
    save.maxHp = rng.choice((100, 400))
    save.hp = health(save.maxHp)
    for i in range(7):
        if rng.random() < 0.7:
            save.vitals[2*i+1] = rng.randrange(1, 600)
            save.vitals[2*i] = health(save.vitals[2*i+1])
    return save


def compare_item_screen(arm, call, native, rom):
    rng = Random(0x17E3)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*0x7CB))])
    sounds, message, ended = [], 0, False

    def stub(uc, pc, size, user):
        nonlocal message, ended
        result = 0
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == NEXT_PHASE:
            ended = True
        elif pc in (QUESTION, STATEMENT):
            message = MESSAGES[uc.reg_read(UC_ARM_REG_R1)]
        elif pc == ITEM_ROW:
            at = 80*(uc.reg_read(UC_ARM_REG_R1)-1)
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), table[at:at+80])
        elif pc == ALLOCATE:
            result = HEAP
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (NEXT_PHASE, SOUND, ITEM_ROW, ALLOCATE, QUESTION, STATEMENT, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 2), (SAVE_POINTER, 4), (ARGUMENT, 4), (SCREEN, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SCREEN, pack('<I', WORK))
    native.itemsCreate.restype = c.c_void_p
    native.itemsCreate.argtypes = [c.c_void_p, c.c_int, c.c_char_p, c.c_uint]
    native.itemsUpdate.argtypes = [c.c_void_p]*3
    native.itemsRead.argtypes = native.itemsEntries.argtypes = native.itemsSave.argtypes = [c.c_void_p]*2
    native.itemsDestroy.argtypes = [c.c_void_p]
    frames, seen, exits = 0, Counter(), Counter()

    for case in range(300):
        save, findings = _make_save(rng, case), case % 2
        arm.mem_write(WORK, bytes(0x8010)), arm.mem_write(SPRITES, bytes(0x1000)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(SAVE+120, pack('<H', save.mapId)), arm.mem_write(SAVE+8+162//32*4, pack('<I', save.mayDiscard << 162 % 32))
        arm.mem_write(SAVE+0x15FC, pack('<2H', save.hp, save.maxHp)), arm.mem_write(SAVE+0x1579, bytes([save.selectedItem]))
        arm.mem_write(SAVE+0x154C, bytes(save.unlocked)), arm.mem_write(SAVE+0x1554, bytes(save.inventory))
        arm.mem_write(SAVE+0x1504, bytes(save.counts)), arm.mem_write(SAVE+0x12E8, bytes(save.fossils))
        for i in range(7):
            hp, most = save.vitals[2*i:2*i+2]
            arm.mem_write(SAVE+0x1124+64*i, pack('<3H', bool(most), hp, most))
        arm.mem_write(ARGUMENT, pack('<I', findings))
        call(0x02098708, WORK)
        for i, (_, number) in enumerate(CONTROLS):
            arm.mem_write(SPRITES+76*i+0x34, pack('<I', number))
        mine = native.itemsCreate(c.byref(save), findings, table, len(table))
        x = y = steps = message = 0
        held = ended = False
        target = None
        leave_at = rng.choice((200, 500, 900))

        for frame in range(900):
            work = arm.mem_read(WORK, 0xB44)
            kind, asking, pen = unpack_from('<3i', work, 0x4E8)
            scroll, = unpack_from('<i', work, 0xB38)
            count, = unpack_from('<i', work, 0x4F4)
            pressed = released = accept = back = left = right = False
            if asking:
                # A question or a statement. Tapping an answer twice confirms it.
                choice = rng.randrange(12)
                if held:
                    held, released = False, True
                elif choice < 4:
                    held = pressed = True
                    x, y = rng.choice((rng.randrange(50, 102), rng.randrange(154, 206))), rng.randrange(170, 186)
                elif choice < 7:
                    accept, left, right = ((1, 0, 0), (0, 1, 0), (0, 0, 1))[choice-4]
                elif choice == 7:
                    accept, back, left, right = (rng.randrange(2) for _ in range(4))
            elif not held:
                if rng.random() < 0.5:
                    held = pressed = True
                    target, steps = None, rng.randrange(3)
                    where = rng.random()
                    if where < 0.55 and count:
                        # An entry, mostly one that the list really has.
                        entry = rng.randrange(min(count+2, PLACES[kind]))
                        if kind == ITEMS and scroll < 48 and rng.random() < 0.5:
                            entry = 0  # Most likely the item that leaves the field.
                        row = min(max(entry//5, scroll//48), scroll//48+3)
                        x = rng.randrange(48)+entry % 5*48
                        y = min(max(row*48-scroll+38+rng.randrange(48), 30), 191)
                        side = rng.choice((82, 82, 146)) if kind != FOSSILS else rng.choice((146, 146, 82))
                        reach = rng.choice((2, 14))
                        target = (side+rng.randrange(-reach, reach+1), 16+rng.randrange(-reach, reach+1))
                        if rng.random() < 0.2:
                            target = rng.randrange(256), rng.randrange(192)
                    elif where < 0.65:
                        x, y = rng.randrange(236, 256), rng.randrange(26, 192)
                    elif where < 0.8:
                        x, y = rng.randrange(238, 256), rng.choice((rng.randrange(28, 47), rng.randrange(178, 192)))
                    elif where < 0.95:
                        x, y = rng.randrange(75), rng.randrange(34)
                    else:
                        x, y = rng.randrange(256), rng.randrange(20, 192)
                    if frame > leave_at and rng.random() < 0.05:
                        x, y = rng.randrange(190, 256), rng.randrange(22)
                    elif x >= 192 and y < 20:
                        x = 191
                else:
                    back = frame > leave_at and rng.random() < 0.02
            elif steps:
                steps -= 1
                x, y = target or (min(max(x+rng.randrange(-20, 21), 0), 255), min(max(y+rng.randrange(-30, 31), 0), 191))
            else:
                held, released = False, True
                if target:
                    x, y = target
            arm.mem_write(PEN+2, pack('<H', pressed << 2 | released << 3)), arm.mem_write(PEN+16, pack('<4H', x, y, x, y))
            arm.mem_write(KEYS, pack('<H', accept | back << 1 | right << 4 | left << 5))
            sounds.clear()
            # The phase, then the controls. At the end the scene waits before it fades out.
            leaving = ended
            if leaving:
                ended = False
            call(WAIT if leaving else CHOOSE, WORK)
            if not leaving:
                for i, (update, _) in enumerate(CONTROLS):
                    call(update, WORK+0x4BC, SPRITES+76*i)
            closed = leaving and ended
            played = (c.c_uint8*8)()
            made = native.itemsUpdate(mine, (c.c_int*8)(pressed, released, x, y, accept, back, left, right), played)
            assert list(played[:made]) == sounds, (case, frame, (pressed, released, x, y), list(played[:made]), sounds)

            work = bytes(arm.mem_read(WORK, 0xB44))
            word = lambda offset: unpack_from('<i', work, offset)[0]
            field, = unpack('<i', arm.mem_read(WORK+0x4, 4))
            cursor, = unpack('<i', arm.mem_read(WORK+0x7FD8, 4))
            step = 4 if closed else 3 if ended or leaving else word(0x4EC)
            got = (c.c_int*12)()
            native.itemsRead(mine, got)
            expected = [word(0x4E8), step, message if step in (1, 2) else 0, word(0x4F0), word(0xB28), word(0xB38), cursor,
                        word(0xB40), word(0xB2C), word(0xB30), word(0x4F4), field]
            assert got[:] == expected, (case, frame, (pressed, released, x, y, accept, back, left, right), got[:], expected)
            if sounds:
                entries = (c.c_int*396)()
                native.itemsEntries(mine, entries)
                assert entries[:] == list(unpack_from('<396i', work, 0x4F8)), (case, frame, 'entries')
                native.itemsSave(mine, c.byref(save))
                records = bytearray(arm.mem_read(SAVE+0x12E8, 396))
                # The original does not clear the upper half of the flags of a blank record.
                records[3::4] = bytes(flags & 15 for flags in records[3::4])
                assert bytes(records) == bytes(save.fossils), (case, frame, 'fossils')
                assert bytes(arm.mem_read(SAVE+0x1554, 35)) == bytes(save.inventory), (case, frame, 'items')
                theirs = [unpack('<H', arm.mem_read(SAVE+0x1126+64*i, 2))[0] for i in range(7)]
                assert theirs == save.vitals[::2], (case, frame, theirs, save.vitals[::2])
                assert (unpack('<H', arm.mem_read(SAVE+0x15FC, 2))[0], arm.mem_read(SAVE+0x1579, 1)[0]) == (
                    save.hp, save.selectedItem), (case, frame)
            seen[word(0x4E8), step, message if step in (1, 2) else 0] += 1
            frames += 1
            if closed:
                exits[field] += 1
                assert unpack('<I', arm.mem_read(SAVE+0x878, 4))[0] == field
                break
            # The first frame of leaving can also be the one that ends it.
            if leaving:
                ended = True
        native.itemsDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    for wanted in ((ITEMS, 1, 1), (ITEMS, 2, 2), (FOSSILS, 1, 3), (FOSSILS, 2, 4), (EQUIPMENT, 0, 0), (MINERALS, 0, 0)):
        assert seen[wanted] > 20, (wanted, seen)
    assert exits[0] > 20 and exits[1] > 20, exits
    print(f'Matched {frames:,} frames of 300 visits to the item screen with {exits[1]} ways out of the field')
