"""Cards: the order of the taps, the three holes of each card and the prizes."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

from collection_reference import RAW, SAVE, STORAGE, STORED, Services, load, read, storage

TABLES_SIZE = RAW-STORED
WORK, DUMMY = 0x02110000, 0x02118000
TAPS, RESULT = WORK+0x4B8, WORK+0x149C
KEYS, TOUCH, DISPLAY = 0x020845FC, 0x02075100, 0x02089C10
STEPS, RESET, REDEEM = 0x020D9690, 0x020A57F4, 0x020A6CB0
SIDES, HOLES, SIDE = 0x020CE2A4, 0x020D03C8, 0x020CE91C
SOUND, FLAG, TABLE_ROW, PART_ROW = 0x0202752C, 0x02017344, 0x020227C8, 0x02023394
IGNORED = (0x0202751C, 0x0202E9B4, 0x020398C0, 0x02039638, 0x02039484, 0x020393FC, 0x02042738, 0x020A5194, 0x020A4EE4, 0x02023614, 0x020234D0)
# The steps of the scene and the reader's own.
STATES = {0: 0, 1: 1, 3: 2, 4: 3, 6: 4, 9: 5, 2: 6}


def stubs(arm, answers, ignored):
    def stub(uc, pc, size, user):
        result = answers[pc](*(uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))) if pc in answers else None
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (*answers, *ignored)]
    arm.ctl_flush_tb()
    return hooks


def compare_card_reader(arm, call, native):
    rng, sounds, redeemed = Random(0xCA4D), [], []
    hooks = stubs(arm, {SOUND: lambda a, b, sound, d: sounds.append(sound),
                        REDEEM: lambda scene, card, *rest: redeemed.append(card) or rng.randrange(2)}, IGNORED)
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((KEYS, 12), (TOUCH, 68), (DISPLAY, 224))]
    tables = [bytes(arm.mem_read(at, size)) for at, size in ((SIDES, 16), (HOLES, 135), (SIDE, 45))]
    native.cardCreate.restype = c.c_void_p
    native.cardCreate.argtypes = [c.c_char_p]*3
    native.cardUpdate.argtypes = [c.c_void_p]+[c.c_int]*4+[c.c_void_p]*2
    native.cardDestroy.argtypes = [c.c_void_p]
    byte = lambda at: arm.mem_read(at, 1)[0]
    places = [(10, 10, 10), (246, 10, 10), (246, 182, 10), (10, 182, 10)]+[(53+i % 4*50, 46+i//4*50, 25) for i in range(12)]
    frames, found, states = 0, Counter(), Counter()

    for case in range(900):
        arm.mem_write(WORK, bytes(0x1B00))
        for i in range(40):  # The sprites.
            arm.mem_write(WORK+0x18E0+4*i, pack('<I', DUMMY))
        call(RESET, WORK)
        mine = native.cardCreate(*tables)
        card = case % 45
        side = tables[2][card]
        right = [*tables[0][4*side:4*side+4], *tables[1][3*card:3*card+3]]
        plan = list(right)
        if rng.random() < 0.4:  # Almost right, the first time.
            i, j = rng.randrange(7), rng.randrange(7)
            plan[i], plan[j] = plan[j], plan[i]
            if rng.random() < 0.5:
                plan[i] = rng.randrange(16)
        todo, before = list(plan), False
        for frame in range(1500):
            x, y, down, accept = rng.randrange(256), rng.randrange(192), False, rng.random() < 0.02
            if rng.random() < 0.3 and not before:
                down = True
                if todo and rng.random() < 0.98:
                    at = places[todo[0]]
                    x, y = (min(max(v+rng.choice((-at[2]-1, -at[2], at[2]-1, at[2], *[0]*8)), 0), top) for v, top in zip(at, (255, 191)))
            step = byte(TAPS)
            arm.mem_write(KEYS+4, pack('<2H', accept, accept))
            arm.mem_write(TOUCH, pack('<I', 1)), arm.mem_write(TOUCH+0x14, pack('<2I', down, before)), arm.mem_write(TOUCH+0x2C, pack('<2i', x, y))
            pressed, before = down and not before, down
            sounds.clear()
            count = byte(TAPS+1)
            call(unpack('<I', arm.mem_read(STEPS+4*step, 4))[0], WORK)
            got, state = (c.c_int*4)(), (c.c_int*10)()
            size = native.cardUpdate(mine, x, y, pressed, accept, got, state)
            there = [STATES[byte(TAPS)], byte(TAPS+1)]
            there += unpack(f'<{there[1]}b', arm.mem_read(TAPS+9, there[1])) if there[0] != 4 else ()
            mine_there = [state[0], *state[2:3+state[2]]] if state[0] != 4 else [state[0], state[2]]
            assert mine_there == there and got[:size] == sounds, (case, frame, (x, y, pressed, accept), mine_there, there, got[:size], sounds)
            if byte(TAPS+1) > count and todo:
                todo = plan[byte(TAPS+1):]
            elif byte(TAPS+1) < count:
                plan = right
                todo = list(plan)
            frames += 1
            states[state[0]] += 1
            if state[0] == 4:
                assert redeemed.pop() == state[1]
                found[state[1]] += 1
                break
        native.cardDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert len(found) == 45 and len(states) == 7, (found, states)
    print(f'Matched {frames:,} frames of reading cards, {sum(found.values())} of them found')


def compare_card_prizes(arm, call, native):
    rng, services = Random(0x6CB0), Services(arm)
    call(0x02013970, DUMMY)
    blank = bytes(arm.mem_read(DUMMY, 64))
    row = part_row = b''
    known = 0

    def table_row(*_):
        index, size, number, at = unpack('<4I', arm.mem_read(arm.reg_read(UC_ARM_REG_SP), 16))
        assert (index, size, number) == (card, 48, 1)
        arm.mem_write(at, row)

    hooks = stubs(arm, {TABLE_ROW: table_row, FLAG: lambda flag, *_: known if flag == 622 else 1/0,
                        PART_ROW: lambda a, b, d, at: arm.mem_write(at, part_row)}, (0x02023614, 0x020234D0))
    species = [*range(1, 23), *range(101, 123), *range(201, 226)]
    results = Counter()

    for case in range(1500):
        count = rng.choice((0, 1, 100, 255, 256)) if case % 4 else rng.choice((255, 256))
        raw = storage(rng, count)[:64*count]+blank*(256-count)+bytes(rng.randrange(100) for _ in range(TABLES_SIZE))
        mine = load(arm, raw)
        card, kind, limit = rng.randrange(45), rng.randrange(4) if case % 4 else 0, rng.choice((1, 4, 82, 255))
        item = (rng.choice(species), rng.randrange(55, 62), rng.randrange(1, 139), rng.randrange(1, 73))[kind]
        part_item = rng.choice((0, rng.randrange(1, 139)))
        row = pack('<2H2BH2B3H', card+1, item, kind, limit, part_item, rng.randrange(3), rng.randrange(1, 100),
                   *(rng.randrange(1, 999) for _ in range(3)))+rng.randbytes(32)
        wearer = rng.choice([s for s in species if s > 100])
        flags = rng.randrange(3) << 1 | rng.randrange(2)
        part_row = pack('<2H', item, wearer)+bytes(48)+pack('<H', flags)
        seconds, services.timer, known = rng.randrange(65536), rng.randrange(65536), rng.random() < 0.8
        services.row = bytes(54)+pack('<H', seconds)+bytes(24)
        owned = bytearray(rng.choice((0, 0, 1, 98, 99, 100, 255)) for _ in range(107))
        owned += bytes(rng.choice((0, 0, 1, 3, 4, 81, 82, 255)) for _ in range(45))+bytes([rng.choice((0, 55))])
        at = ((0x1554, 0, 35), (0x1504, 35, 72), (0x1598, 107, 45), (0x1578, 152, 1))
        for offset, start, size in at:
            arm.mem_write(SAVE+offset, bytes(owned[start:start+size]))
        arm.mem_write(WORK, bytes(0x1B00)), arm.mem_write(RESULT+0x164, pack('<I', STORAGE)), arm.mem_write(WORK+0x18E0+0x58, pack('<I', DUMMY))
        services.heap = 0x02140000
        given = call(REDEEM, WORK, card)
        result = 4 if given else arm.mem_read(RESULT+0x14F, 1)[0]
        theirs = read(arm)
        # The messages come in the order of the reasons; a full storage is number 1.
        owned_c = (c.c_ubyte*153).from_buffer(owned)
        got = native.cardRedeem(mine, row, card, wearer, flags, seconds, int(known), services.timer, owned_c)
        assert got == result, (case, kind, got, result)
        for offset, start, size in at:
            assert arm.mem_read(SAVE+offset, size) == owned[start:start+size], (case, kind, hex(offset))
        # Bits 3 to 7 of a new Spectrobe's flags are whatever the stack held.
        places = [i for i in range(256) if theirs[64*i:64*i+64] != raw[64*i:64*i+64]]
        assert len(places) == (given and kind == 0), (case, places)
        for i in places:
            theirs = theirs[:64*i+18]+bytes([theirs[64*i+18] & 7])+theirs[64*i+19:]
        assert theirs == mine.raw, (case, kind, result)
        results[kind, result] += 1

    for hook in hooks:
        arm.hook_del(hook)
    services.close()
    assert len(results) == 11 and min(results.values()) > 5, results
    print(f'Matched {sum(results.values()):,} cards, {sum(n for (_, result), n in results.items() if result == 4)} with a prize')
