"""The four shops: choosing, asking, paying, turning pages and scrolling."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_SP)

WORK, SAVE, TABLE, SPRITES, SCREEN = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A4000
SHOP = WORK+0x11BB4
PEN, KEYS, SAVE_POINTER = 0x02089BD4, 0x020845FC, 0x02089AF4
ITEM_ROWS, MINERAL_ROWS, ITEM_TEXT, MINERAL_TEXT = 0x02023674, 0x02023530, 0x020235D0, 0x0202348C
SPRITE, NUMBER, CLOSE, SOUND, MODEL, COLOR, WRITE = (
    0x0201C868, 0x02095A58, 0x02010A88, 0x0202752C, 0x02096944, 0x02095A08, 0x02097B8C)
ITEMS, TOOLS, EQUIPMENT, MINERALS = range(4)
# The steps, the goods, and the sprites that react to the pen: start, update, x, y and parameter.
BACK = (0x02096D38, 0x02096C60, 208, 0, 5)
STEPS = (0x020AE334, 0x020AE550, 0x020AE778, 0x020AEAE8)
GOODS = (0x020998E0, 0x0209B6B8, 0x0209DD2C, 0x020A0D8C)
CONTROLS = (
    [(0, 0x0209A13C, 0, 0, 0), BACK],
    [(0, 0x0209BEB8, 0, 0, 0), BACK],
    [(0, 0x0209E970, 0, 0, 0), BACK]+[(0x0209EE4C, 0x0209EC30, 23+25*i, -21, i) for i in range(4)],
    [(0, 0x020A1AA4, 0, 0, 0), BACK, (0x020A1A50, 0x020A1904, 248, 54, 5),
     (0x020A18A0, 0x020A17C4, 242, 46, 0), (0x020A18A0, 0x020A17C4, 242, 183, 1)])
QUESTION, EXPENSIVE, MANY, NOT_FOR_SALE = 1, 2, 3, 4
MESSAGES = {0x020B1408: MANY, 0x020B1438: EXPENSIVE, 0x020B1444: QUESTION, 0x020B1420: QUESTION,
            0x020B142C: NOT_FOR_SALE}
CLOSED, TELL, ASK, LEAVE = 6, 4, 3, 5


def compare_shops(arm, call, native, rom):
    rng = Random(0x5409)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    table = lambda index: bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*index))])
    items, minerals = table(0x7CB), table(0x7CE)
    quoted, closed, messages = 0, False, []

    def stub(uc, pc, size, user):
        nonlocal quoted, closed
        result = 0
        if pc in (ITEM_ROWS, MINERAL_ROWS):
            result = TABLE+80*(uc.reg_read(UC_ARM_REG_R1)-1)
        elif pc == NUMBER:
            quoted = c.c_int32(uc.reg_read(UC_ARM_REG_R1)).value
        elif pc == SPRITE:
            messages.append(unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0])
        elif pc == CLOSE:
            closed = True
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (ITEM_ROWS, MINERAL_ROWS, ITEM_TEXT, MINERAL_TEXT, SPRITE, NUMBER, CLOSE, SOUND, MODEL, COLOR)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((SAVE_POINTER, 4), (PEN, 48), (KEYS, 8))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.shopCreate.restype = c.c_void_p
    native.shopCreate.argtypes = [c.c_int, c.c_void_p, c.c_void_p, c.c_int]
    native.shopDestroy.argtypes = [c.c_void_p]
    native.shopUpdate.argtypes = [c.c_void_p, c.c_void_p]
    native.shopRead.argtypes = [c.c_void_p]*3
    native.shopPlaces.argtypes = [c.c_void_p]*2
    seen, frames, trades, full, pages, scrolls = Counter(), 0, Counter(), 0, set(), set()

    for case in range(240):
        kind = case % 4
        rows = minerals if kind == MINERALS else items
        arm.mem_write(WORK, bytes(0x14400)), arm.mem_write(SPRITES, bytes(0x1000)), arm.mem_write(TABLE, rows)
        save = bytearray(0x1C00)
        for flag in (191, 227):
            save[8+flag//8] |= rng.randrange(2) << flag % 8
        money = rng.choice((0, rng.randrange(3000), rng.randrange(100000), rng.randrange(1 << 24), (1 << 24)-5))
        if kind != MINERALS and rng.random() < 0.4:  # Exactly enough for one of the goods.
            first, last = ((67, 76), (62, 66), (2, 46))[kind]
            price = unpack_from('<H', rows, 80*(rng.randint(first, last)-1)+70)[0]
            money = price*(rng.choice((1, 3, 5)) if kind == ITEMS else 1)
        save[0x12E4:0x12E8] = pack('<I', money)
        density = rng.choice((0.05, 0.5, 1))
        for i in range(64):
            if rng.random() < density:
                save[0x1504+i] = rng.choice((1, 2, 4, rng.randrange(1, 100), 127, 128))
        for i in range(35):
            if rng.random() < 0.4:
                save[0x1554+i] = rng.choice((1, rng.randrange(1, 100), 94, 96, 98, 99))
        save[0x154C:0x1554] = bytes(rng.randrange(256) & rng.randrange(256) for _ in range(8))
        arm.mem_write(SAVE, bytes(save))
        arm.mem_write(SHOP+0x2270, pack('<4h', 0, 1, 48, 1))
        arm.mem_write(SHOP+0x18, pack('<I', TABLE))
        call(GOODS[kind], WORK)
        controls = []
        for i, (start, update, x, y, parameter) in enumerate(CONTROLS[kind]):
            sprite = SPRITES+0x80*i
            arm.mem_write(sprite+0x14, pack('<2i', x << 16, y << 16))
            arm.mem_write(sprite+0x30, pack('<2I', SCREEN, SHOP))
            arm.mem_write(SHOP, pack('<I', parameter))
            if start:
                call(start, WORK, sprite)
            controls.append((update, sprite))
        mine = native.shopCreate(kind, bytes(save), rows, len(rows))
        steps = unpack('<6I', arm.mem_read(STEPS[kind], 24))
        counter, closed = 0, False
        player = visitor(rng, kind)
        step = kind_of_message = 0
        while not closed:
            pressed, released, x, y, accept, back, left, right = keys = player.send((step, frames)) if frames and \
                counter else next(player)
            # Nobody leaves in the one frame in which a tab still goes down.
            switching = kind == EQUIPMENT and any(
                unpack('<H', arm.mem_read(SPRITES+0x80*i+66, 2))[0] for i in range(2, 6))
            if switching:
                back = False
                keys = (*keys[:5], False, *keys[6:])
                if y <= 24 and x >= 208:
                    pressed = False
                    keys = (False, *keys[1:])
            arm.mem_write(PEN+2, pack('<H', pressed*4 | released*8))
            arm.mem_write(PEN+40, pack('<2h', x, y))
            arm.mem_write(KEYS+6, pack('<H', accept | back << 1 | right << 4 | left << 5))
            messages.clear()
            step = unpack('<H', arm.mem_read(SHOP+4, 2))[0]
            counted = sum(arm.mem_read(SAVE+0x1504, 0x73))
            call(steps[step], WORK)
            if messages:
                assert len(messages) == 1
                after = unpack('<H', arm.mem_read(SHOP+4, 2))[0]
                kind_of_message = QUESTION if after == ASK else MESSAGES.get(messages[0], EXPENSIVE)
                assert kind not in (ITEMS, MINERALS) or kind_of_message == MESSAGES[messages[0]]
                seen[kind, kind_of_message] += 1
            trades[kind] += step == ASK and counted != sum(arm.mem_read(SAVE+0x1504, 0x73))
            for update, sprite in controls:
                call(update, WORK, sprite)
            native.shopUpdate(mine, (c.c_int*8)(*keys))

            state = bytes(arm.mem_read(SHOP, 0x2C))
            step = CLOSED if closed else unpack_from('<H', state, 4)[0]
            if not unpack_from('<H', state, 6)[0]:
                kind_of_message = 0
            page = state[0x12]
            ware = bytes(arm.mem_read(unpack('<I', arm.mem_read(SHOP+0x2C+0x888*page, 4))[0], 32))
            number = unpack_from('<h', ware)[0]
            scroll = unpack('<h', arm.mem_read(SHOP+0x2270, 2))[0]
            after = bytes(arm.mem_read(SAVE, 0x1C00))
            expected = [step, kind_of_message, page, scroll, state[10], state[12] & 1,
                        c.c_int8(state[0x28]).value, state[0x14], number,
                        unpack_from('<h', ware, 2)[0] if kind == MINERALS and number else 0,
                        unpack_from('<I', ware, 4)[0] if number else 0,
                        ware[0x11] != 0 if number else 0, unpack_from('<i', after, 0x12E4)[0]]
            got, bag = (c.c_int*14)(), (c.c_uint8*107)()
            native.shopRead(mine, got, bag)
            values = got[:]
            asked = values.pop(8)
            if not number:
                values[9:12] = [0]*3
            if kind in (TOOLS, EQUIPMENT) and not (state[12] & 2 or step in (2, ASK)):
                expected[6] = values[6]  # These shops leave the amount unset until a ware is over the box.
            assert values == expected, (case, kind, counter, keys, values, expected)
            assert step != ASK or asked == quoted, (case, kind, counter, asked, quoted)
            assert bytes(bag) == after[0x1504:0x1544]+after[0x1554:0x1577]+after[0x154C:0x1554], (case, counter)
            if counter % 64 == 0 or closed:
                places = bytes(arm.mem_read(SHOP+0x34+0x888*page, 64*32))
                rows_now = []
                for at in range(0, 64*32, 32):
                    place, count, price = unpack_from('<2hi', places, at)
                    rows_now += [place, count if kind == MINERALS and place else 0, price if place else 0]
                mine_now = (c.c_int*192)()
                native.shopPlaces(mine, mine_now)
                assert mine_now[:] == rows_now, (case, kind, counter)
            counter += 1
            frames += 1
            pages.add((kind, page)), scrolls.add(scroll)
        native.shopDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    for wanted in ((ITEMS, QUESTION), (ITEMS, EXPENSIVE), (ITEMS, MANY), (TOOLS, QUESTION), (TOOLS, EXPENSIVE),
                   (EQUIPMENT, QUESTION), (EQUIPMENT, EXPENSIVE), (MINERALS, QUESTION), (MINERALS, NOT_FOR_SALE)):
        assert seen[wanted] > 5, (wanted, seen)
    assert all(trades[kind] > 20 for kind in range(4)) and len(pages) == 7 and len(scrolls) > 50, (trades, pages)
    print(f'Matched {frames:,} frames in four shops with {sum(seen.values())} messages and '
          f'{sum(trades.values())} trades')


def visitor(rng, kind):
    """Yields pressed, released, x, y, A, B, left and right for each frame, and receives the step."""
    def keys(pressed=0, released=0, x=0, y=0, accept=0, back=0, left=0, right=0):
        return pressed, released, x, y, accept, back, left, right
    boxes = ((136, 20), (88, 20), (40, 20), (120, 20), (110, 10))
    tile = lambda: (rng.randrange(5)*48+rng.randrange(48), 48+rng.randrange(144) if rng.random() < 0.6 else
                    48+rng.randrange(48))
    answer = yield keys()
    for action in range(rng.randrange(20, 60)):
        step = answer[0] if answer else 0
        if step == ASK:
            choice = rng.random()
            if choice < 0.5:
                for x in (60, 60) if rng.random() < 0.7 else (180, 60, 180, 180):
                    answer = yield keys(1, 0, x+rng.randrange(-18, 19), 170+rng.randrange(-18, 19))
                    answer = yield keys(0, 1, x, 170)
            else:
                for _ in range(rng.randrange(1, 4)):
                    answer = yield keys(accept=rng.random() < 0.5, left=rng.random() < 0.6, right=rng.random() < 0.4)
        elif step == TELL:
            answer = yield keys(accept=1)
            answer = yield keys(1, 0, rng.randrange(256), rng.randrange(192))
            answer = yield keys(0, 1)
        choice = rng.random()
        if choice < 0.6:
            x, y = tile()
            answer = yield keys(1, 0, x, y, back=rng.random() < 0.02)
            end = rng.choice(boxes)
            end = end[0]+rng.randrange(-20, 21), end[1]+rng.randrange(-20, 21)
            for _ in range(rng.randrange(1, 5)):
                x, y = (x+end[0])//2, (y+end[1])//2
                answer = yield keys(0, 0, x, y)
            answer = yield keys(0, 0, *end)
            answer = yield keys(0, 1, *end)
        elif choice < 0.75 and kind == EQUIPMENT:
            answer = yield keys(1, 0, 23+25*rng.randrange(4)+rng.randrange(-14, 15), 17+rng.randrange(-15, 16))
            answer = yield keys(0, 1)
        elif choice < 0.85 and kind == MINERALS:
            x, y = rng.randrange(240, 256), rng.choice((54, 183, rng.randrange(44, 58), rng.randrange(181, 192),
                                                        rng.randrange(50, 190)))
            answer = yield keys(1, 0, x, y)
            for _ in range(rng.randrange(4)):
                y = max(0, min(191, y+rng.randrange(-40, 41)))
                answer = yield keys(0, 0, x, y)
            answer = yield keys(0, 1, x, y)
        else:
            answer = yield keys(1, 0, rng.randrange(256), rng.randrange(26, 192))
            answer = yield keys(0, 1)
        for _ in range(rng.choice((0, 0, 1, 10))):
            answer = yield keys()
    while True:
        step = answer[0] if answer else 0
        if step == TELL:
            answer = yield keys(1, 0, 128, 100)
        elif step == ASK:
            answer = yield keys(left=1) if rng.random() < 0.1 else keys(accept=1)
        elif rng.random() < 0.5:
            answer = yield keys(1, 0, rng.randrange(200, 256), rng.randrange(0, 30))
        else:
            answer = yield keys(0, 1, back=rng.random() < 0.3)


def compare_money_counter(arm, call, native):
    rng = Random(0xC01)
    sprite, money_at = SPRITES, SAVE+0x12E4
    hooks = [arm.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: uc.reg_write(
        UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR)), begin=at, end=at) for at in (SOUND, WRITE)]
    arm.ctl_flush_tb()
    kept = bytes(arm.mem_read(PEN, 48))
    frames = 0
    for case in range(400):
        start = money = rng.choice((0, rng.randrange(100), rng.randrange(100000), rng.randrange((1 << 24)+1)))
        arm.mem_write(SPRITES, bytes(0x100)), arm.mem_write(sprite+0x30, pack('<I', SHOP))
        arm.mem_write(SHOP+0x1C, pack('<I', money_at)), arm.mem_write(money_at, pack('<i', money))
        arm.mem_write(PEN+2, b'\0\0')
        call(0x02097EF8, WORK, sprite)
        values, presses, expected = [], [], []
        for frame in range(300):
            if rng.random() < 0.02:
                change = rng.choice((1, 10, 100, 1000, 10000, 100000, 1000000, 10000000))*rng.randrange(1, 10)
                money = max(0, min(1 << 24, money+rng.choice((-1, 1))*(change+rng.randrange(3)-1)))
            values.append(money), presses.append(rng.random() < 0.01)
            arm.mem_write(money_at, pack('<i', money)), arm.mem_write(PEN+2, pack('<H', 4*presses[-1]))
            call(0x02097D54, WORK, sprite)
            expected.append(unpack('<i', arm.mem_read(sprite+0x34, 4))[0])
        shown = (c.c_int*300)()
        native.moneyCounter(start, (c.c_int*300)(*values), (c.c_int*300)(*presses), 300, shown)
        assert shown[:] == expected, next((case, i, *row) for i, row in enumerate(zip(shown, expected, values))
                                          if row[0] != row[1])
        frames += 300
    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(PEN, kept)
    arm.ctl_flush_tb()
    print(f'Matched {frames:,} frames of the money counter')
