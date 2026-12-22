"""The player's equipment: the six slots, putting things on, the health of the armor and the shown values."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_SP)

WORK, SAVE, SPRITES = 0x02140000, 0x02180000, 0x021A0000
PEN, KEYS, SAVE_POINTER, SCREEN, DISPLAY = 0x02089BD4, 0x02089B7E, 0x02089AF4, 0x020E9848, 0x02089C10
NEXT_PHASE, SOUND, ITEM_ROW, NUMBER = 0x02010A88, 0x0202752C, 0x02023614, 0x020A63B0
# Drawing, texts and models.
IGNORED = (0x020CAD4C, 0x02020E98, 0x02006424, 0x02013A68, 0x020A33CC, 0x020A4AD0, 0x020A4CEC, 0x020A536C, 0x020A5A10,
           0x020A5B70, 0x020A5C0C, 0x020A5DAC, 0x020A6360, 0x020A64A8, 0x020A668C, 0x020A66DC, 0x020A6F60)
# The arrows and the bar, then the tabs.
CONTROLS = ((0x020A34C8, 0), (0x020A35EC, 0), (0x020A376C, 0), *((0x020A3150, number) for number in range(6)))
START, SHOW, CHOOSE, WAIT = 0x020A3F8C, 0x020A5F2C, 0x020A43B0, 0x020A4964
WORN = (0x1574, 0x1575, 0x1576, 0x1577, 0x1579, 0x1578)
ARMOR = 3
# The places of the three sums at the right edge.
SUMS = {7: 0, 10: 1, 13: 2}


class EquipmentSave(c.Structure):
    _fields_ = [('unlocked', c.c_uint32*2), ('hp', c.c_uint16), ('maxHp', c.c_uint16), ('inventory', c.c_uint8*35),
                ('worn', c.c_uint8*6)]


def compare_equipment_screen(arm, call, native, rom):
    rng = Random(0xE9)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*0x7CB))])
    sounds, sums, ended = [], [0]*3, False

    def stub(uc, pc, size, user):
        nonlocal ended
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == NEXT_PHASE:
            ended = True
        elif pc == ITEM_ROW:
            at = 80*(uc.reg_read(UC_ARM_REG_R1)-1)
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), table[at:at+80])
        elif pc == NUMBER:
            row, = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))
            if uc.reg_read(UC_ARM_REG_R3) == 30 and row in SUMS:
                sums[SUMS[row]] = uc.reg_read(UC_ARM_REG_R1)
        uc.reg_write(UC_ARM_REG_R0, 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (NEXT_PHASE, SOUND, ITEM_ROW, NUMBER, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 2), (SAVE_POINTER, 4), (SCREEN, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SCREEN, pack('<I', WORK))
    native.equipmentCreate.restype = c.c_void_p
    native.equipmentCreate.argtypes = [c.c_void_p, c.c_char_p, c.c_uint]
    native.equipmentUpdate.argtypes = [c.c_void_p]*3
    native.equipmentRead.argtypes = native.equipmentEntries.argtypes = native.equipmentSave.argtypes = [c.c_void_p]*2
    native.equipmentDestroy.argtypes = [c.c_void_p]
    frames, slots, changes, scrolls = 0, Counter(), Counter(), set()

    for case in range(200):
        save = EquipmentSave()
        density = rng.choice((0.2, 0.6, 1))
        save.unlocked[0], save.unlocked[1] = (sum((rng.random() < density) << bit for bit in range(32)) for _ in range(2))
        for i in range(35):
            # Half of the players have no Ultimate form.
            save.inventory[i] = rng.randrange(1, 100) if rng.random() < density and (case % 2 or not 8 <= i < 15) else 0
        for slot, items in enumerate(((1, 11), (11, 21), (21, 31), (31, 47), (67, 76), (55, 62))):
            save.worn[slot] = rng.choice((0, rng.randrange(*items)))
        save.maxHp = rng.choice((100, 300, 650))
        save.hp = rng.choice((1, save.maxHp, rng.randrange(1, save.maxHp+1)))
        arm.mem_write(WORK, bytes(0x5800)), arm.mem_write(SPRITES, bytes(0x1000)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(SAVE+0x154C, bytes(save.unlocked)), arm.mem_write(SAVE+0x1554, bytes(save.inventory))
        arm.mem_write(SAVE+0x15FC, pack('<2H', save.hp, save.maxHp))
        for at, item in zip(WORN, save.worn):
            arm.mem_write(SAVE+at, bytes([item]))
        call(START, WORK)
        call(SHOW, WORK)
        ultimates, = unpack('<I', arm.mem_read(WORK+0x584, 4))
        for i, (_, number) in enumerate(CONTROLS):
            arm.mem_write(SPRITES+76*i+0x34, pack('<I', number))
        mine = native.equipmentCreate(c.byref(save), table, len(table))
        x = y = steps = 0
        held = ended = False
        target = None
        leave_at = rng.choice((100, 300))

        for frame in range(400):
            work = arm.mem_read(WORK, 0x5B0)
            listed, = unpack_from('<i', work, 0x578)
            scroll, = unpack_from('<i', work, 0x598)
            pressed = released = back = False
            if not held:
                if rng.random() < 0.5:
                    held = pressed = True
                    target, steps = None, rng.randrange(3)
                    where = rng.random()
                    if where < 0.5 and listed:
                        entry = rng.randrange(listed+1)
                        x = rng.randrange(48)+entry % 5*48
                        y = min(max(entry//5*48-scroll+38+rng.randrange(48), 30), 191)
                        reach = rng.choice((2, 14))
                        target = (159+rng.randrange(-reach, reach+1), 16+rng.randrange(-reach, reach+1))
                        if rng.random() < 0.2:
                            target = rng.randrange(256), rng.randrange(192)
                    elif where < 0.65:
                        x, y = rng.randrange(236, 256), rng.randrange(26, 192)
                    elif where < 0.75:
                        x, y = rng.randrange(238, 256), rng.choice((rng.randrange(28, 47), rng.randrange(178, 192)))
                    else:
                        x, y = rng.randrange(150), rng.randrange(34)
                    if frame > leave_at and rng.random() < 0.05:
                        x, y = rng.randrange(190, 256), rng.randrange(22)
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
            arm.mem_write(KEYS, pack('<H', back << 1))
            sounds.clear()
            leaving, ended = ended, False
            call(WAIT if leaving else CHOOSE, WORK)
            if not leaving:
                for i, (update, _) in enumerate(CONTROLS if ultimates else CONTROLS[:-1]):
                    call(update, WORK+0x4BC, SPRITES+76*i)
            closed = leaving and ended
            played = (c.c_uint8*8)()
            made = native.equipmentUpdate(mine, (c.c_int*5)(pressed, released, x, y, back), played)
            assert list(played[:made]) == sounds, (case, frame, (pressed, released, x, y), list(played[:made]), sounds)

            work = bytes(arm.mem_read(WORK, 0x5B0))
            word = lambda offset: unpack_from('<i', work, offset)[0]
            got = (c.c_int*13)()
            native.equipmentRead(mine, got)
            expected = [word(0x4EC), 2 if closed else 1 if ended or leaving else 0, word(0x4F4), word(0x588), word(0x580),
                        word(0x598), word(0x5A0), word(0x58C), word(0x590), word(0x578), *sums]
            assert got[:] == expected, (case, frame, (pressed, released, x, y, back), got[:], expected)
            if sounds or not frame:
                entries = (c.c_int*32)()
                native.equipmentEntries(mine, entries)
                assert entries[:] == list(unpack_from('<32i', work, 0x4F8)), (case, frame, 'entries')
                before = bytes(save.worn)
                native.equipmentSave(mine, c.byref(save))
                assert [arm.mem_read(SAVE+at, 1)[0] for at in WORN] == list(save.worn), (case, frame, 'worn')
                assert unpack('<2H', arm.mem_read(SAVE+0x15FC, 4)) == (save.hp, save.maxHp), (case, frame, 'health')
                changes.update(i for i in range(6) if before[i] != save.worn[i])
            slots[word(0x4EC)] += 1
            if word(0x4EC) == ARMOR:
                scrolls.add(word(0x598))
            frames += 1
            if closed:
                break
            ended = ended or leaving
        native.equipmentDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(slots[i] > 500 and changes[i] > 20 for i in range(6)) and len(scrolls) > 10, (slots, changes, scrolls)
    print(f'Matched {frames:,} frames of 200 visits to the equipment screen with {sum(changes.values())} changes')
