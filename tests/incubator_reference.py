"""The chambers of the incubator: aging, friendship, evolution and feeding."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_R10, UC_ARM_REG_SP)

WORK, SAVE, STORAGE, SLOTS, POINTS = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A0100
PAIR, SLOT_POINTER, BEHAVIORS = WORK+0x3C4C, 0x020BA3E4, WORK+0x3BBC
ENTER, CATCH_UP, TICK, CHANGE = 0x02097400, 0x02097AA8, 0x020969DC, 0x020976F8
CAN_EVOLVE = 0x02097FC4
LEAVE = (0x02097B90, 0x02097FA4, 0x02097F84)
FEED, LEVEL_UP = 0x0209B2AC, 0x0209AFD8
SPECIES_ROW, MINERAL_ROW, CLOCK = 0x02023758, 0x020234D0, 0x0204A694
SPRITE, GAIN_SPRITE, SOUND, STOP, EXPRESS = 0x0201CFF4, 0x020B913C, 0x0202752C, 0x0202751C, 0x0209A45C
# Drawing, the level jingle and the calendar.
IGNORED = (0x0201A2E0, 0x0209931C, 0x02027584, 0x020275C8, 0x0204A268, 0x0204A018)
KNOWN = ((0x157C, 12), (0x1588, 12), (0x1604, 28), (0x1620, 20))


def compare_incubator(arm, call, native, rom):
    rng = Random(0x1C0BA7)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = lambda index: pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*index))]
    species, minerals = bytes(table(0x7D2)), bytes(table(0x7CE))
    rows = {unpack_from('<H', species, at)[0]: species[at:at+80] for at in range(0, len(species)-79, 80)}
    kinds = [number for number in rows if number and number < 300]
    now = 0
    events = []

    def stub(uc, pc, size, user):
        r = [uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        if pc == LEVEL_UP:
            partner = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP)+12, 4))[0]
            events.append((3, partner, uc.reg_read(UC_ARM_REG_R10)))
            return
        if pc == SPECIES_ROW:
            uc.mem_write(r[3], rows.get(r[1], bytes(80)))
        elif pc == MINERAL_ROW:
            uc.mem_write(r[3], minerals[80*(r[1]-1):80*r[1]])
        elif pc == CLOCK:
            uc.reg_write(UC_ARM_REG_R0, now)
            uc.reg_write(UC_ARM_REG_R1, 0)
        elif pc == SPRITE:
            sprite, argument = unpack('<2I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 8))
            if sprite == GAIN_SPRITE:
                events.append((2, *divmod(argument, 3)))
        elif pc == SOUND:
            events.append((0, r[2], 0))
        elif pc == STOP:
            events.append((1, r[1], 0))
        elif pc == EXPRESS:
            assert r[2] == 8
            events.append((4, (r[0]-BEHAVIORS)//68, r[1]))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (SPECIES_ROW, MINERAL_ROW, CLOCK, SPRITE, SOUND, STOP, EXPRESS, LEVEL_UP, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    pointers = bytes(arm.mem_read(SLOT_POINTER, 4))
    arm.mem_write(0x02089AF4, pack('<I', SAVE)), arm.mem_write(SLOT_POINTER, pack('<I', SLOTS))
    native.incubatorEnter.restype = c.c_void_p
    native.incubatorEnter.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_void_p, c.c_int, c.c_void_p]
    for name, arguments in (('Destroy', ''), ('CatchUp', 'i'), ('Tick', ''), ('Change', 'iii'), ('Read', 'pp'),
                            ('Leave', 'ippp'), ('Offer', 'ii'), ('Reach', 'ii'), ('Feed', 'pppp')):
        getattr(native, 'incubator'+name).argtypes = [c.c_void_p]+[
            c.c_int if kind == 'i' else c.c_void_p for kind in arguments]
    meals = levels = changes = befriended = evolvable = frames = 0

    for case in range(600):
        arm.mem_write(WORK, bytes(0x5000)), arm.mem_write(SAVE, bytes(0x2000))
        chamber, light = rng.randrange(4), rng.randrange(4)
        storage = bytearray(0x4000)
        numbers = rng.sample(range(1, 0x10000), 256)
        pair = rng.sample(range(256), 2)
        present = [rng.random() < 0.9 for _ in pair]
        for place in range(256):
            number = rng.choice(kinds)
            if place in pair:
                i = pair.index(place)
                if not present[i]:
                    continue
                location, flags = 8+chamber, 1 | i << 3
            else:
                location, flags = rng.choice((0, 1, 7, 12, 8+(chamber+1) % 4)), rng.randrange(16)
            row = unpack_from('<27H', rows[number], 26)
            near = lambda limit, step: max(1, limit-rng.choice((0, 1, step, step+1, rng.randrange(1, step*6+2))))
            values = [near(row[4*t+1], row[4*t+2]) for t in range(3)]
            points = [rng.choice((rng.randrange(row[4*t+3]+1), row[4*t+3])) for t in range(3)]
            condition, threshold = row[12:14]
            if 2 <= condition <= 4 and rng.random() < 0.3:
                values[condition-2] = threshold
            friend = rng.choice((0, 0, rng.choice(numbers), numbers[pair[0]], numbers[pair[1]]))
            pack_into('<8H4B2I2H', storage, 64*place, number, rng.choice((0, 1, values[0])), values[0], points[0],
                      values[1], points[1], values[2], points[2], rng.randrange(3),
                      rng.choice((1, 60, 125, 126, 127, 128)), flags | rng.randrange(3) << 1, location,
                      rng.choice((0, 1, rng.randrange(600), rng.randrange(20000), rng.randrange(0x400000))), 0, numbers[place], friend)
        left = rng.randrange(1, 0x30000000)
        now = left+rng.choice((-5, 0, 1, rng.randrange(600), rng.randrange(20000), rng.randrange(0x200000), rng.randrange(0x4000000)))
        has_left = rng.random() < 0.9
        time = rng.choice((0xFFFFFFFF, 1, rng.randrange(1, 200), rng.randrange(1, 0x107AC0)))
        tray = bytearray(rng.choice((0, rng.randrange(1, 39), rng.randrange(31, 34), rng.randrange(40, 65)))
                         for _ in range(5))
        arm.mem_write(STORAGE, bytes(storage)), arm.mem_write(SAVE+0x1120, pack('<I', STORAGE))
        arm.mem_write(SAVE+0x15C8+chamber, bytes([light]))
        arm.mem_write(SAVE+0x15CC+8*chamber, pack('<q', left if has_left else -1))
        arm.mem_write(SAVE+0x15EC+4*chamber, pack('<I', time))
        arm.mem_write(SAVE+0x1BE0, bytes(tray))
        arm.mem_write(PAIR+0x28, pack('<I', 1)), arm.mem_write(PAIR+0x150, bytes([chamber]))
        arm.mem_write(SLOTS, pack('<5I', *(POINTS+16*i for i in range(5)))+b'\xFF'*5+bytes(3)+bytes(8)+b'\x80'*5)
        call(0x02096130, PAIR)
        call(ENTER, PAIR)
        saved = (c.c_int*5)(light, has_left, left, time != 0xFFFFFFFF, c.c_int(time).value)
        mine = native.incubatorEnter(species, len(species), minerals, bytes(storage), chamber, saved)

        def check(step):
            values, records = (c.c_int*15)(), (c.c_uint8*128)()
            native.incubatorRead(mine, values, records)
            pair_work = bytes(arm.mem_read(PAIR, 0x160))
            expected = [unpack_from('<i', pair_work, 0x138)[0]]
            for i in range(2):
                if not present[i]:
                    expected += [0]*7
                    continue
                ready = call(CAN_EVOLVE, PAIR+60+64*i, PAIR+188+58*i)
                expected += [pair_work[0x148+i], unpack_from('<I', pair_work, 0x130+4*i)[0],
                             unpack_from('<H', pair_work, 0x140+2*i)[0],
                             *unpack('<3h', arm.mem_read(WORK+0x3FCC+20*i, 6)), ready]
            assert values[:] == expected, (case, step, values[:], expected)
            assert bytes(records) == pair_work[60:188], (case, step, bytes(records).hex(), pair_work[60:188].hex())
            return values

        check('enter')
        if rng.random() < 0.8:
            call(CATCH_UP, PAIR)
            native.incubatorCatchUp(mine, now)
            befriended += check('catch up')[0] == 0
        for place, mineral in enumerate(tray):
            if mineral:
                arm.mem_write(WORK+0x3AD0+4*place, pack('<I', 2))
                arm.mem_write(SLOTS+0x14+place, bytes([mineral])), arm.mem_write(SLOTS+0x24+place, b'\0')
                native.incubatorOffer(mine, place, mineral)
        waiting = [place for place in range(5) if tray[place]] if any(present) else []
        for frame in range(rng.randrange(20, 160)):
            call(TICK, PAIR)
            native.incubatorTick(mine)
            if waiting and rng.random() < 0.1:
                place, eater = waiting.pop(rng.randrange(len(waiting))), rng.choice([i for i in range(2) if present[i]])
                arm.mem_write(SLOTS+0x24+place, bytes([4+eater]))
                native.incubatorReach(mine, place, eater)
                meals += 1
            events.clear()
            arm.mem_write(WORK+0x3FB0, b'\0\0')
            call(FEED, WORK)
            got, states, change = (c.c_int*120)(), (c.c_int*10)(), (c.c_int*3)()
            own_tray = (c.c_uint8*5)(*arm.mem_read(SAVE+0x1BE0, 5)) if frame == 0 else own_tray
            size = native.incubatorFeed(mine, own_tray, got, states, change)
            assert [tuple(got[3*i:3*i+3]) for i in range(size)] == events, (case, frame, got[:3*size], events)
            levels += sum(event[0] == 3 for event in events)
            assert bytes(own_tray) == arm.mem_read(SAVE+0x1BE0, 5), (case, frame)
            slots = bytes(arm.mem_read(SLOTS, 0x2C))
            expected = []
            for place in range(5):
                status = slots[0x24+place]
                expected += [0 if status == 0x80 else 3 if status & 8 else 2 if status & 4 else 1,
                             c.c_int8(slots[0x1C+place]).value]
            assert states[:] == expected, (case, frame, states[:], expected)
            expected = [-1]*3
            if arm.mem_read(WORK+0x3FB0, 2) == b'\xFE\xFF':
                expected = [arm.mem_read(PAIR+0x158, 1)[0]-1, *arm.mem_read(SAVE+0x1BF8, 2)]
                changes += 1
            assert change[:] == expected, (case, frame, change[:], expected)
            check(frame)
            frames += 1
        for i in range(2):
            kind, value = rng.randrange(4), rng.randrange(3)
            number = unpack('<H', arm.mem_read(PAIR+60+64*i, 2))[0]
            if not present[i] or kind == 3 or (kind == 0 and (number >= 200 or number+100 not in rows)) or (kind == 2 and number < 101):
                continue
            arm.mem_write(SAVE+0x1BF8, bytes([kind, value]))
            call(CHANGE, PAIR, i)
            native.incubatorChange(mine, i, kind, value)
            evolvable += kind == 0
            check('change')
        now += rng.randrange(1000)
        for entry in LEAVE:
            call(entry, PAIR)
        after, known, rest = (c.c_uint8*0x4000)(), (c.c_uint32*18)(), (c.c_int*2)()
        native.incubatorLeave(mine, now, after, known, rest)
        assert bytes(after) == arm.mem_read(STORAGE, 0x4000), case
        assert bytes(known) == b''.join(arm.mem_read(SAVE+at, size) for at, size in KNOWN), case
        assert rest[:] == [unpack('<q', arm.mem_read(SAVE+0x15CC+8*chamber, 8))[0],
                           unpack('<i', arm.mem_read(SAVE+0x15EC+4*chamber, 4))[0]], (case, rest[:])
        native.incubatorDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(SLOT_POINTER, pointers)
    arm.ctl_flush_tb()
    assert meals > 500 and levels > 200 and changes and befriended and evolvable
    print(f'Matched 600 visits to the incubator in {frames:,} frames: {meals} meals, {levels} levels, '
          f'{changes} changes, {befriended} friendships and {evolvable} evolutions')


SCENE, STOCK = WORK, 0x1504
TRAY, MODELS, BUFFERS, MODEL = SCENE+0x121F4, SCENE+0x11BB0, 0x02160000, 0x02168000
OPEN_TRAY, MAY_ADD, ADD, MODELS_TICK, BUTTONS = 0x020A0CD4, 0x020A3428, 0x020A3374, 0x020A2B10, 0x020A00B0
KEYS, PEN = 0x020845FC, 0x02089BD4
ALLOCATE, LOAD_MODEL, DROP_MODEL = 0x02007114, 0x020A293C, 0x020A28C0
TRAY_IGNORED = (0x02006E08, LOAD_MODEL, DROP_MODEL, SOUND, 0x02010A88)


def compare_mineral_tray(arm, call, native):
    rng = Random(0x314E5)
    buffers = iter(())

    def stub(uc, pc, size, user):
        if pc == ALLOCATE:
            uc.reg_write(UC_ARM_REG_R0, next(buffers))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (ALLOCATE, *TRAY_IGNORED)]
    arm.ctl_flush_tb()
    native.trayOpen.restype = c.c_void_p
    native.trayDestroy.argtypes = [c.c_void_p]
    native.trayAct.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_void_p, c.c_void_p]
    native.trayRead.argtypes = [c.c_void_p, c.c_void_p]
    arm.mem_write(0x02089AF4, pack('<I', SAVE)), arm.mem_write(KEYS+6, b'\0\0')
    actions, refusals = 0, set()
    for case in range(500):
        arm.mem_write(TRAY, bytes(0x100)), arm.mem_write(MODELS, bytes(0x40))
        arm.mem_write(MODELS+4, pack('<15I', *[MODEL]*15))
        buffers = iter(BUFFERS+0x400*i for i in range(3))
        crowded = rng.random() < 0.2
        stock = (c.c_uint8*64)(*(rng.choice((0, 1, 1, 2, 5, 99)) if crowded or rng.random() < 0.3 else 0
                                 for _ in range(64)))
        kinds = [n for n in range(1, 65) if not 41 <= n <= 60]
        saved = (c.c_uint8*5)(*(rng.choice((0, rng.choice(kinds), 5)) for _ in range(5)))
        if rng.random() < 0.3:
            saved = (c.c_uint8*5)()
        arm.mem_write(SAVE+STOCK, bytes(stock)), arm.mem_write(SAVE+0x1BE0, bytes(saved))
        call(OPEN_TRAY, SCENE)
        mine = native.trayOpen(stock, saved)

        def check(step):
            out = (c.c_uint16*96)()
            native.trayRead(mine, out)
            cells = unpack('<90H', arm.mem_read(unpack('<I', arm.mem_read(TRAY+0x48, 4))[0], 180))
            count, *tray = unpack('<6I', arm.mem_read(TRAY+0x60, 24))
            assert out[:] == [*cells, *(mineral & 255 for mineral in tray), count], (case, step, out[:], cells, tray)
            assert bytes(stock) == arm.mem_read(SAVE+STOCK, 64), (case, step)
            assert bytes(saved) == arm.mem_read(SAVE+0x1BE0, 5), (case, step)
            return cells, count

        cells, count = check('open')
        for step in range(30):
            filled = [i for i in range(45) if cells[2*i]]
            action = rng.choice((0, 0, 0, 0, 1, 1, 2, 3) if step < 29 else (3,))
            index = 0
            arm.mem_write(TRAY+120, b'\0\0')
            if action == 0:
                if not filled:
                    continue
                index = rng.choice(filled)
                arm.mem_write(TRAY+30, pack('<H', index))
                if call(MAY_ADD, TRAY):
                    call(ADD, TRAY)
            elif action == 1:
                if not count:
                    continue
                index = rng.randrange(count)
                # The player has dropped it on the list.
                arm.mem_write(PEN+2, b'\0\0'), arm.mem_write(PEN+32, pack('<2H', 100, 150))
                entry = TRAY+0x64+4*index
                arm.mem_write(entry, pack('<I', unpack('<I', arm.mem_read(entry, 4))[0] | 0x20000000))
                call(MODELS_TICK, MODELS, TRAY)
            else:
                arm.mem_write(PEN+2, pack('<H', 4)), arm.mem_write(PEN+16, pack('<2H', 170 if action == 2 else 210, 60))
                call(BUTTONS, SCENE)
            refusal = native.trayAct(mine, action, index, stock, saved)
            arm.mem_write(PEN+2, b'\0\0')
            call(MODELS_TICK, MODELS, TRAY)  # One frame loads and drops the models.
            assert refusal == arm.mem_read(TRAY+120, 1)[0], (case, step, action, refusal)
            refusals.add(refusal)
            cells, count = check((step, action, index))
            actions += 1
            if action == 3 and not refusal:
                break
        native.trayDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    assert refusals == set(range(5))
    print(f'Matched {actions:,} actions on 500 mineral trays')
