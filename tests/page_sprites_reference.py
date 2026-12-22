"""Overlay 7: the page sprites of Seq_TeamSelMB (020D46F4) and the callbacks of their templates."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

from team_list_reference import LIST, PEN, POOL, SPRITE, random_list, read_list, write_list

RANDOM, ADD_SPRITE, BUILD_PAGE, WORK_POINTER = 0x02007A88, 0x0201CFF4, 0x020D46F4, 0x020EE2E8
TEAM_SPRITES, KEYS, SOUND, TASK, ICON = 0x020CFD00, 0x02089B70, 0x0202752C, 0x02010A54, 0x020D0848
LIST_SPRITES, ADD_WINDOW, WINDOW_TEXT = 0x020CFF2C, 0x0201C868, 0x02022638
LINK_LEVEL, WORK = 0x0204CA74, 0x02200000
RECORDS = 48
ALLOCATE, TAG, CLEAR, COPY, HEAP, BUFFER = 0x02007020, 0x02006E08, 0x02042520, 0x02042538, 0x020844F4, 0x02320000
SPECIES_TABLE = 0x02310000
ROWS = 420
CALLBACKS = (0x020D18FC, 0x020D192C, 0x020D1950, 0x020D19F4, 0x020D1A70, 0x020D1B28, 0x020D3B94, 0x020D3BD4,
             0x020D3BF8, 0x020D3C1C, 0x020D3C40, 0x020D3D48, 0x020D3D8C, 0x020D3DDC, 0x020D3EE4, 0x020D3F28,
             0x020D3FAC, 0x020D3FDC, 0x020D4024, 0x020D4054, 0x020D409C, 0x020D40A0,
             0x020D4BE0, 0x020D4C40, 0x020D4C5C, 0x020D4CC8, 0x020D4D28, 0x020D4DF0, 0x020D4E0C, 0x020D4E74,
             0x020D4EE0, 0x020D4F40, 0x020D502C, 0x020D511C, 0x020D5154, 0x020D51C0, 0x020D5218, 0x020D52C0,
             0x020D5374, 0x020D53B8, 0x020D5404, 0x020D5438, 0x020D5524, 0x020D561C, 0x020D5654, 0x020D569C,
             0x020D56A0, 0x020D56D8, 0x020D571C, 0x020D5798, 0x020D5800, 0x020D58F4, 0x020D4348,
             0x020D0F04, 0x020D0F2C, 0x020D0FBC, 0x020D1050, 0x020D1090, 0x020D1128, 0x020D11E4, 0x020D1280,
             0x020D12E0, 0x020D1328, 0x020D1354, 0x020D13C0)
# Callbacks that index a table of two by the sprite's slot.
TOGGLES = (0x020D4CC8, 0x020D4EE0, 0x020D51C0, 0x020D5404, 0x020D11E4)
# The sprite's fields in the probe's order.
SPRITE_FIELDS = ((4, 'I'), (8, 'I'), (0x10, 'I'), (0x14, 'i'), (0x18, 'i'), (36, 'H'), (0x38, 'i'), (64, 'H'),
                 (66, 'H'), (68, 'H'), (70, 'H'), (0x48, 'B'), (0x49, 'B'), (0x30, 'I'), (0x4A, 'B'))
SIZES = {'I': 4, 'i': 4, 'H': 2, 'B': 1}


def compare_page_sprites(arm, call, native):
    rng = Random(0x20D46F4)
    randoms, limits = [], []

    def draw(uc, pc, size, user):
        limits.append(uc.reg_read(UC_ARM_REG_R0))
        uc.reg_write(UC_ARM_REG_R0, randoms[len(limits) - 1])
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    events, tag, level = [], [None], [0]
    kept_work = bytes(arm.mem_read(WORK_POINTER, 4))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))

    def back(uc):
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def stub(uc, pc, size, user):
        r = [uc.reg_read(reg) for reg in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        if pc == SOUND:
            assert r[:2] == [1, 0]
            events.extend((1, r[2]))
        elif pc == TASK:
            assert r[1] == unpack('<I', uc.mem_read(WORK_POINTER, 4))[0] and r[2] == 0
            events.extend((2, r[0]))
        elif pc == ALLOCATE:
            assert r[:2] == [HEAP, 26]
            uc.reg_write(UC_ARM_REG_R0, BUFFER)
        elif pc == TAG:
            assert r[:2] == [HEAP, BUFFER]
            tag[0] = r[2]
        elif pc == CLEAR:
            assert r[:3] == [0, BUFFER, 26]
        elif pc == COPY:
            assert r[1:3] == [BUFFER, 26]
            events.extend((3, tag[0], r[0]))
        elif pc == LINK_LEVEL:
            uc.reg_write(UC_ARM_REG_R0, level[0] & 0xFFFFFFFF)
        elif pc == ICON:
            assert unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0] == 11
            events.extend((4, *r))
        else:
            return
        back(uc)

    hooks = [arm.hook_add(UC_HOOK_CODE, draw, begin=RANDOM, end=RANDOM)]
    hooks += [arm.hook_add(UC_HOOK_CODE, stub, begin=address, end=address)
              for address in (SOUND, TASK, ALLOCATE, TAG, CLEAR, COPY, ICON, LINK_LEVEL)]
    arm.ctl_flush_tb()
    attributes = [rng.randrange(1 << 16) for _ in range(ROWS)]
    table = bytearray(80 * ROWS)
    for row, value in enumerate(attributes):
        table[80 * row + 78:80 * row + 80] = pack('<H', value)
    arm.mem_write(SPECIES_TABLE, bytes(table))
    native_attributes = (c.c_uint16 * ROWS)(*attributes)
    counts = Counter()
    for case in range(60000):
        callback = CALLBACKS[case % len(CALLBACKS)]
        values = random_list(rng)
        values[20] = SPECIES_TABLE
        values[21] = rng.choice((0, 1, rng.randrange(-4, 4)))  # +4, the page the switch shows
        values[10] = rng.randrange(7)  # the cursor stays on a place: 020D3F28 indexes its table by it
        if rng.random() < 0.5:
            values[0] = rng.choice((0, 1, 8, 9, 16, 48, 17, 32))
        if callback == 0x020D571C:
            values[9] = rng.choice((0, 1, 2, 3, 4, 5))  # the mark under the pen, within the table
        if callback == 0x020D5800:  # the picked place and its mark stay on the table
            values[4], values[5] = rng.randrange(7), rng.choice((0, 1, 2, 4))
        if callback == 0x020D0FBC:  # the page indexes a table of four
            values[21] = rng.randrange(4)
        if rng.random() < 0.3:  # the record on show is the seventh place's
            values[19] = values[18]
        values += [rng.randrange(-0x8000, 0x8000),
                   rng.randrange(4 if callback in (0x020D4054, 0x020D1280) else 6 if callback == 0x020D4F40 else 3)]
        pool = bytearray(rng.randrange(256) for _ in range(RECORDS * 64))
        for i in range(RECORDS):
            species = rng.choice((0, rng.randrange(1, 101), rng.randrange(101, 201), rng.randrange(201, 301),
                                  rng.randrange(301, 400)))
            pool[64 * i:64 * i + 2] = pack('<H', species)
            if rng.random() < 0.5:
                pool[64 * i + 28:64 * i + 30] = pack('<H', rng.randrange(4))
            if rng.random() < 0.5:  # a partner's number that some record holds
                pool[64 * i + 30:64 * i + 32] = pack('<H', rng.choice((rng.randrange(4), 0xFFFF)))
        stored = [rng.randrange(7, RECORDS) for _ in range(256)]
        if rng.random() < 0.5:  # nothing stored
            for i in range(7, RECORDS):
                pool[64 * i:64 * i + 2] = b'\0\0'
        level[0] = rng.choice((0, 1, 2, 3, 4, 7))
        sprite = [rng.choice((callback, rng.randrange(1 << 32))), rng.randrange(1 << 32), rng.randrange(1 << 32),
                  rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-(1 << 31), 1 << 31), rng.randrange(1 << 16),
                  rng.randrange(-(1 << 31), 1 << 31)]
        words = [rng.randrange(1 << 16) for _ in range(4)]
        if rng.random() < 0.5:  # close to a place, or on it
            words = [rng.randrange(0, 256), rng.randrange(0, 256)]
            words += [words[0] + rng.randrange(-3, 4), words[1] + rng.randrange(-3, 4)]
            words = [w & 0xFFFF for w in words]
        if rng.random() < 0.3:  # the numbers as the records hold them
            words = [unpack('<H', pool[64 * values[14 + i] + 28:64 * values[14 + i] + 30])[0] for i in range(4)]
        if rng.random() < 0.3:  # the icons' numbers as the records hold them
            place = rng.randrange(7)
            words[1] = unpack('<H', pool[64 * values[12 + place] + rng.choice((0, 28)):][:2])[0]
        slot = rng.choice((0, 1)) if callback in TOGGLES else rng.choice((0, 1, 6, 7, rng.randrange(256)))
        sprite += words + [rng.choice((0, 18, 19, 28, 29, rng.randrange(256))), slot,
                           rng.randrange(1 << 32), rng.randrange(8)]
        pen = [rng.choice((0, 4, 4, 8, rng.randrange(1 << 16))),
               rng.choice((rng.randrange(80, 260), rng.randrange(-0x8000, 0x8000))),
               rng.choice((rng.randrange(-4, 22), rng.randrange(-0x8000, 0x8000))), rng.choice((0, 2, 2, 1, 3)),
               rng.choice((0, 0x100, 0x200, 0x300, rng.randrange(1 << 16))), rng.choice((0, 1, 2, 2, 3)), level[0]]
        arm.mem_write(PEN + 2, pack('<H', pen[0]))
        arm.mem_write(PEN + 40, pack('<2h', pen[1], pen[2]))
        arm.mem_write(KEYS + 14, pack('<H', pen[3]))
        arm.mem_write(KEYS + 10, pack('<H', pen[4]))
        arm.mem_write(WORK + 0x12A78, pack('<I', pen[5]))
        arm.mem_write(LIST + 0x5C, pack('<256I', *(POOL + 64 * i for i in stored)))
        events.clear()
        randoms[:] = [rng.randrange(64) for _ in range(4)]
        limits.clear()
        write_list(arm, values[:26])
        arm.mem_write(LIST + 48, pack('<h', values[26]))
        arm.mem_write(LIST + 0x46C, pack('<I', values[27]))
        arm.mem_write(POOL, bytes(pool))
        arm.mem_write(SPRITE + 0x34, pack('<I', LIST))
        for (offset, kind), value in zip(SPRITE_FIELDS, sprite):
            arm.mem_write(SPRITE + offset, pack('<' + kind, value))
        call(callback, 0, SPRITE, count=200000)
        expected_list = read_list(arm) + [unpack('<h', arm.mem_read(LIST + 48, 2))[0],
                                          unpack('<I', arm.mem_read(LIST + 0x46C, 4))[0]]
        expected_sprite = [unpack('<' + kind, arm.mem_read(SPRITE + offset, SIZES[kind]))[0]
                           for offset, kind in SPRITE_FIELDS]
        mine_list = (c.c_int * 28)(*[(v + (1 << 31)) % (1 << 32) - (1 << 31) for v in values])
        mine_sprite = (c.c_int * 15)(*[(v + (1 << 31)) % (1 << 32) - (1 << 31) for v in sprite])
        mine_limits = (c.c_int * 8)()
        mine_events = (c.c_int * 64)()
        drawn = native.pageSpriteRun(callback, mine_sprite, mine_list, (c.c_uint8 * len(pool))(*pool), RECORDS,
                                     (c.c_int * 256)(*stored), native_attributes, ROWS, (c.c_uint16 * 4)(*randoms),
                                     mine_limits, (c.c_int * 7)(*pen), mine_events)
        u32 = lambda v: v & 0xFFFFFFFF
        got_sprite = [u32(v) if i in (0, 1, 2, 13) else v for i, v in enumerate(mine_sprite)]
        got_events = [u32(v) for v in mine_events[:list(mine_events).index(-1)]]
        got_list = list(mine_list)
        got_list[20], got_list[27] = u32(got_list[20]), u32(got_list[27])
        expected_list[20] = u32(expected_list[20])
        if (drawn < 0 or got_sprite != expected_sprite or got_list != expected_list
                or list(mine_limits[:drawn]) != limits or got_events != events):
            raise AssertionError((case, hex(callback),
                                  [(i, a, b) for i, (a, b) in enumerate(zip(got_sprite, expected_sprite)) if a != b],
                                  [(i, a, b) for i, (a, b) in enumerate(zip(got_list, expected_list)) if a != b],
                                  drawn, limits, got_events, events))
        counts[callback] += 1
        counts['restarts'] += expected_sprite[5] == 1 and sprite[5] != 1
        counts['hidden'] += expected_sprite[2] == 0 and sprite[2] != 0
        counts['moved'] += expected_sprite[3] != sprite[3]
        counts['random'] += drawn
        counts['sounds'] += events.count(1) and events[0] == 1
        counts['tasks'] += 2 in events[::2]
        counts['icons'] += events.count(4) > 0
    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(WORK_POINTER, kept_work)

    # 020D46F4, with the sprite library's add stubbed.
    placed = []

    def add(uc, pc, size, user):
        sp = uc.reg_read(UC_ARM_REG_SP)
        template, data = unpack('<2I', uc.mem_read(sp, 8))
        assert uc.reg_read(UC_ARM_REG_R0) == WORK + 0x11B7C and data == WORK + 0x11BA4
        signed = lambda reg: (uc.reg_read(reg) + (1 << 31)) % (1 << 32) - (1 << 31)
        placed.append((uc.reg_read(UC_ARM_REG_R1), signed(UC_ARM_REG_R2), signed(UC_ARM_REG_R3), template,
                       unpack('<I', uc.mem_read(WORK + 0x11BA4 + 0x46C, 4))[0]))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    kept = bytes(arm.mem_read(WORK_POINTER, 4))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    texts = []

    def window(uc, pc, size, user):
        sp = uc.reg_read(UC_ARM_REG_SP)
        r = [uc.reg_read(reg) for reg in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        if pc == ADD_WINDOW:
            template, data = unpack('<2I', uc.mem_read(sp, 8))
            assert r[:3] == [WORK + 0x11B94, 13, 0] and data == WORK + 0x11BA4
            placed.append((0, 0, r[3], template, unpack('<I', uc.mem_read(WORK + 0x11BA4 + 0x46C, 4))[0]))
        else:
            texts.append((*r, unpack('<I', uc.mem_read(sp, 4))[0]))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, add, begin=ADD_SPRITE, end=ADD_SPRITE)
    window_hooks = [arm.hook_add(UC_HOOK_CODE, window, begin=a, end=a) for a in (ADD_WINDOW, WINDOW_TEXT)]
    arm.ctl_flush_tb()
    pages = 0
    for page in (0, 1, 2, -1, 9, 8):
        start = rng.randrange(1 << 16)
        arm.mem_write(WORK + 0x11BA4 + 0x46C, pack('<I', start))
        placed.clear()
        texts.clear()
        if page == 9:
            call(TEAM_SPRITES, WORK, count=100000)
        elif page == 8:
            call(LIST_SPRITES, WORK, count=100000)
            assert texts == [(0, 0, 4, 2, 12), (0, 0, 4, 3, 12)]
        else:
            call(BUILD_PAGE, page, count=100000)
        out = (c.c_int * 256)()
        count = native.pagePlacementRun(page, start, out)
        mine = [tuple(v & 0xFFFFFFFF if j in (0, 3, 4) else v for j, v in enumerate(out[5 * i:5 * i + 5]))
                for i in range(count)]
        if mine != placed or out[5 * count] & 0xFFFFFFFF != unpack('<I', arm.mem_read(WORK + 0x11BA4 + 0x46C, 4))[0]:
            raise AssertionError((page, mine, placed))
        pages += len(placed)
    arm.hook_del(hook)
    for h in window_hooks:
        arm.hook_del(h)
    arm.mem_write(WORK_POINTER, kept)
    arm.ctl_flush_tb()
    print(f"Matched 60,000 frames of the {len(CALLBACKS)} sprite callbacks of Seq_TeamSelMB: "
          f"{counts['restarts']:,} animations restarted, {counts['hidden']:,} hidden, {counts['moved']:,} moved, "
          f"{counts['random']:,} random draws, {counts['sounds']:,} with a sound, {counts['tasks']:,} ending the "
          f"screen and {counts['icons']:,} drawing an icon; and the {pages} placements of the two pages, the start and the list with its windows")
