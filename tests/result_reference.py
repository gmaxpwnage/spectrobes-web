"""The scene after a won battle: growth, money, items and the choice to go on."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

CTX, SAVE, DATA = 0x02140000, 0x02180000, 0x02190000
WORK = CTX+0x11BA4
SPECIES, OPPONENTS, SPRITE, LABELS, GAINS, MONEY, CALLS, DRIVER = (DATA+0x800*i for i in range(8))
DISPLAY, KEYS, PEN, BUSY = 0x02089C10, 0x02089B70, 0x02089BD4, 0x02089BA0
SETUP, WRITE, LEVEL_SPRITE, LEVEL_SETUP = 0x020A2B68, 0x020A2D78, 0x020B2614, 0x020A4514
GAIN_SPRITE, MONEY_LABEL = 0x020A41EC, 0x020A4C68
VALUE_LABELS = (0x020A522C, 0x020A5104, 0x020A4FDC)
# In the order of BattleResult::Step.
STEPS = (0x020A1928, 0x020A1874, 0x020A1778, 0x020A1390, 0x020A1114, 0x020A0E50, 0x020A1644, 0x020A0D8C, 0x020A0D3C,
         0x020A0C38, 0x020A09E0, 0x020A0968, 0x020A08C8, None)
# In the order of BattleResult::Message.
MESSAGES = (0x020B25FC, 0x020B256C, 0x020B25F0, 0x020B2578)
REPLACE, POP, FINISH, MAKE_SPRITE, MAKE_WINDOW = 0x02010A54, 0x02010A88, 0x02010B1C, 0x0201CFF4, 0x0201C868
SOUND, LEVEL_SOUND, RANDOM, SPECIES_ROW, OPPONENT_ROW = 0x0202752C, 0x020275C8, 0x02007A88, 0x020237B8, 0x0202333C
DRAW_NUMBER, DRAW_MONEY, DRAW_GAIN = 0x020A33E8, 0x020A4D48, 0x020A437C


def compare_battle_results(arm, call, native, rom):
    rng = Random(0xA2C3C)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = lambda index: pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*index))]
    species_rows, opponent_rows = table(0x7D2), table(0x7C5)
    current = STEPS[0]
    roll = 0
    events = []

    def stub(uc, pc, size, user):
        nonlocal current
        r = [uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        result = 0
        if pc == REPLACE:
            assert r[1:3] == [CTX, 0]
            current = r[0]
        elif pc == POP:
            current = STEPS[1]
        elif pc == FINISH:
            current = None
        elif pc == MAKE_SPRITE:
            description, work = unpack('<2I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 8))
            assert (description, work, r[1]) == (LEVEL_SPRITE, WORK, 0x07000400)
            # Continue with the setup that the sprite manager would call.
            uc.mem_write(SPRITE+0x14, pack('<2I', r[2] << 16 & 0xFFFFFFFF, r[3] << 16 & 0xFFFFFFFF))
            uc.mem_write(SPRITE+0x34, pack('<I', work))
            events.append((2, int(r[2] == 256), unpack('<I', uc.mem_read(WORK+0x98, 4))[0], 0))
            uc.reg_write(UC_ARM_REG_R1, SPRITE)
            uc.reg_write(UC_ARM_REG_PC, LEVEL_SETUP)
            return
        elif pc == MAKE_WINDOW:
            events.append((1, MESSAGES.index(unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]), 0, 0))
        elif pc == SOUND:
            if r[2] != 141:
                events.append((0, r[2], 0, 0))
        elif pc == LEVEL_SOUND:
            assert r[:2] == [0, 47]
        elif pc == RANDOM:
            assert r[0] == 100
            result = roll
        elif pc == SPECIES_ROW:
            result = SPECIES+80*(r[1] >> 12)
        elif pc == OPPONENT_ROW:
            result = OPPONENTS+64*r[1]
        elif pc == DRAW_GAIN:
            points = unpack('<H', uc.mem_read(WORK+136+2*r[2], 2))[0] & 255
            events.append((3, r[1], r[2], points))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (REPLACE, POP, FINISH, MAKE_SPRITE, MAKE_WINDOW, SOUND, LEVEL_SOUND, RANDOM, SPECIES_ROW, OPPONENT_ROW,
               DRAW_NUMBER, DRAW_MONEY, DRAW_GAIN)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    # Calls r1 functions from a list of address, r0 and r1, to run a whole frame at once.
    arm.mem_write(DRIVER, pack('<10I', 0xE92D4030, 0xE1A04000, 0xE1A05001, 0xE494C004, 0xE4940004, 0xE4941004,
                               0xE12FFF3C, 0xE2555001, 0x1AFFFFF9, 0xE8BD8030))
    arm.mem_write(0x02089AF4, pack('<I', SAVE))
    native.resultCreate.restype = c.c_void_p
    native.resultCreate.argtypes = [c.c_void_p]*4
    native.resultDestroy.argtypes = [c.c_void_p]
    native.resultTick.argtypes = native.resultRead.argtypes = [c.c_void_p]*3
    native.resultRead.argtypes = [c.c_void_p]*2
    native.resultSave.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_int, c.c_void_p, c.c_void_p, c.c_void_p]
    frames = levels = items = 0
    exits = [0, 0, 0]

    for case in range(420):
        arm.mem_write(CTX+0x11000, bytes(0x1000)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(DATA, bytes(DRIVER-DATA))
        local, used, selected = rng.randrange(2), rng.randrange(2), rng.randrange(47, 82)
        roll, leader_hp = rng.randrange(100), rng.randrange(1, 500)
        money = rng.choice((0, rng.randrange(99999), 0x1000000-rng.randrange(1, 300), 0x1000000))
        variant, course, cleared = rng.randrange(2), rng.randrange(9), rng.choice((30, 50, 55, 60, 65, 70, 10))
        # The partners, with real species near the interesting borders.
        records, species, health = bytearray(128), bytearray(160), []
        for i in range(2):
            row = bytearray(species_rows[80*(k := rng.randrange(76)):80*k+80])
            limits = unpack_from('<9H', row, 28)
            near = lambda limit, span: max(1, limit-rng.choice((0, 0, 1, rng.randrange(span), rng.randrange(span*8))))
            stats = [near(limits[3*j], 12) for j in range(3)]
            points = [rng.choice((0, max(0, limits[3*j+2]-1), limits[3*j+2], rng.randrange(limits[3*j+2]+9))) for j in range(3)]
            level = rng.choice((1, 60, 125, 126, 127, 128))
            hp = rng.choice((0, 1, stats[0], stats[0], stats[0]))
            present = rng.random() < 0.85
            # The stub tells the two rows apart by the upper bits of the number.
            pack_into('<8HBB', records, 64*i, (0x1000*i+k+1)*present, 5, 6, points[0], stats[1], points[1], stats[2],
                      points[2], 1, level)
            species[80*i:80*i+80] = row
            health += [hp, stats[0]]
        opponents, kinds = bytearray(192), []
        for i in range(3):
            k = rng.randrange(67)
            opponents[64*i:64*i+64] = opponent_rows[64*k:64*k+64]
            if rng.randrange(3):
                opponents[64*i+57] = rng.choice((1, 20, 60, 120))
            if rng.randrange(3):
                opponents[64*i+62] = rng.choice((0, 50, 100))
            kinds.append(rng.choice((3, 3, 0)))
            if case % 7 == 0:
                opponents[64*i+57:64*i+60] = bytes(3)
        last = rng.randrange(-1, 3)
        inventory = bytes(rng.choice((0, 1, 50, 98, 99)) for _ in range(35))

        arm.mem_write(SPECIES, bytes(species)), arm.mem_write(OPPONENTS, bytes(opponents))
        arm.mem_write(SAVE+0x1124+64, bytes(records)), arm.mem_write(SAVE+0x1554, inventory)
        arm.mem_write(SAVE+0x1579, bytes([selected])), arm.mem_write(SAVE+0x12E4, pack('<I', money))
        arm.mem_write(SAVE+0x10AA, pack('<H', variant)), arm.mem_write(SAVE+0x10CC, pack('<2H', local, 1-local))
        arm.mem_write(SAVE+0x1B71, bytes([cleared])), arm.mem_write(SAVE+0x1B7C, bytes([course]))
        own, other = (SAVE+2448+888*side for side in (local, 1-local))
        arm.mem_write(own+48, pack('<H', leader_hp)), arm.mem_write(own+786, pack('<H', used))
        for i in range(2):
            arm.mem_write(own+112*(i+1)+48, pack('<2H', *health[2*i:2*i+2]))
        for i in range(3):
            arm.mem_write(other+112*i+44, pack('<2H', kinds[i], i))
        arm.mem_write(other+856, pack('<I', other+112*last if last >= 0 else 0))
        call(SETUP, CTX)
        setup = (c.c_int*13)(money, variant, course, cleared, last, roll, *health, *(int(kind == 3) for kind in kinds))
        scene = native.resultCreate(setup, bytes(records), bytes(species), bytes(opponents))

        # Everything that updates after the current step, as the scene creates it.
        updates, present = [], [records[64*i:64*i+2] != b'\0\0' for i in range(2)]
        for side in range(2):
            for trait in range(3):
                label, sprite = LABELS+64*(3*side+trait), GAINS+80*(3*side+trait)
                arm.mem_write(label+0x30, pack('<I', WORK)), arm.mem_write(label+0x40, bytes([side]))
                arm.mem_write(label+60, unpack_from('2s', species, 80*side+28)[0])
                arm.mem_write(sprite+0x34, pack('<I', WORK)), arm.mem_write(sprite+0x48, bytes([side, trait]))
        updates += [(GAIN_SPRITE, 0, GAINS+80*i) for i in range(6)]
        updates += [(VALUE_LABELS[i % 3], 0, LABELS+64*i) for i in range(6) if present[i//3]]
        arm.mem_write(MONEY+0x30, pack('<I', WORK))
        updates.append((MONEY_LABEL, 0, MONEY))
        arm.mem_write(CALLS+12, b''.join(pack('<3I', *each) for each in updates))
        arm.mem_write(DISPLAY+108, pack('<H', 0x401F)), arm.mem_write(DISPLAY+220, pack('<H', 0x401F))

        current, held = STEPS[0], 0
        patience = rng.choice((0.004, 0.05, 0.3))
        hold = rng.random() < 0.4
        for frame in range(6000):
            if not held and hold and rng.random() < 0.02:
                held = rng.randrange(1, 30)
            held = max(0, held-1)
            pressed, tapped = rng.random() < patience, rng.random() < patience
            left, right, busy = rng.randrange(8) == 0, rng.randrange(8) == 0, rng.randrange(4) == 0
            x = rng.choice((74, 75, 115, 116, 154, 155, 195, 196, rng.randrange(256)))
            y = rng.choice((177, 178, 198, 199, 188, 188, 188))
            arm.mem_write(KEYS+10, pack('<H', int(held > 0)))
            arm.mem_write(KEYS+14, pack('<H', pressed | right << 4 | left << 5))
            arm.mem_write(PEN+2, pack('<H', tapped*4)), arm.mem_write(PEN+40, pack('<2h', x, y))
            arm.mem_write(BUSY, pack('<H', busy))
            arm.mem_write(CALLS, pack('<3I', current, CTX, 0))
            events.clear()
            call(DRIVER, CALLS, 1+len(updates))
            mine = (c.c_int*400)()
            size = native.resultTick(scene, (c.c_int*8)(pressed, held > 0, left, right, tapped, x, y, busy), mine)
            got = [tuple(mine[i:i+4]) for i in range(0, size, 4)]
            # Both screens list the gains, sorted by partner or by trait.
            assert sorted(got) == sorted(events) and [e for e in got if e[0] != 3] == [e for e in events if e[0] != 3], (
                case, frame, got, events)
            levels += sum(event[0] == 2 for event in events)
            work = bytes(arm.mem_read(WORK, 0x9C))
            expected = [STEPS.index(current), unpack_from('<H', work, 142)[0], unpack_from('<h', work, 120)[0],
                        arm.mem_read(DISPLAY+108, 1)[0] & 31, *unpack_from('<2i', work, 0x7C)]
            for side in range(2):
                expected.append(unpack_from('<H', work, 132+2*side)[0])
                for trait in range(3):
                    if trait:
                        shown, _, reached, points, _, target = unpack_from('<6H', work, 8+42*side+14*trait)
                    else:
                        shown, reached, points, _, target = unpack_from('<5H', work, 8+42*side+2)
                    expected += [shown, reached, points, target]
            state = (c.c_int*64)()
            size = native.resultRead(scene, state)
            assert state[:size] == expected, (case, frame, state[:size], expected)
            frames += 1
            if current is None:
                break
        else:
            raise AssertionError((case, 'never ends'))

        call(WRITE, WORK)
        mine_inventory, mine_records, rest = (c.c_uint8*35)(*inventory), (c.c_uint8*128)(), (c.c_int*3)()
        native.resultSave(scene, leader_hp, used, selected, mine_inventory, mine_records, rest)
        assert bytes(mine_records) == arm.mem_read(SAVE+0x1124+64, 128), case
        assert bytes(mine_inventory) == arm.mem_read(SAVE+0x1554, 35), case
        assert rest[:] == [unpack('<H', arm.mem_read(SAVE+0x15FC, 2))[0], unpack('<i', arm.mem_read(SAVE+0x12E4, 4))[0],
                           arm.mem_read(SAVE+0x1579, 1)[0]], case
        exits[unpack('<H', arm.mem_read(WORK+142, 2))[0]] += 1
        items += unpack('<i', arm.mem_read(WORK+0x94, 4))[0] != -1
        native.resultDestroy(scene)
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f'Matched 420 battle results in {frames:,} frames, {levels:,} levels, {items} items and exits {exits}')
