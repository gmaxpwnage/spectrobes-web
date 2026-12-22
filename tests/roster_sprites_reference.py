"""Overlay 8: every sprite, tile and window callback of Seq_TeamSel and the screen's placements."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, pack_into, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

WORK, ITEM, POOL, TABLE, BUFFER, SAVE = 0x02200000, 0x02300000, 0x02304000, 0x02310000, 0x02320000, 0x02328000
STATE, SIZE = WORK + 0x11BA4, 0xD68
WORK_POINTER, SAVE_POINTER, PEN, KEYS, DISPLAY, LAYERS = (0x020B36C0, 0x02089AF4, 0x02089BD4, 0x02089B70, 0x02089C10,
                                                          0x02089CF0)
RECORDS, ROWS, NO_PLACE, HEAP = 40, 420, 300, 0x020844F4
ROSTER = (0x0209C908, 0x0209C930, 0x0209C958, 0x0209C98C, 0x0209CB5C, 0x0209CB9C, 0x0209CBC0, 0x0209CBE4, 0x0209CC08,
          0x0209CC3C, 0x0209CC9C, 0x0209CCF4, 0x0209CD18, 0x0209CD5C, 0x0209CDA4, 0x0209CEC8, 0x0209D014, 0x0209D2E0,
          0x0209D498, 0x0209D7F8, 0x0209D814, 0x0209D8D8, 0x0209D964, 0x0209D9F0, 0x0209DAD8, 0x0209DB54, 0x0209DB94,
          0x0209DDAC, 0x0209DE2C, 0x0209DED4, 0x0209DF34, 0x0209DF50, 0x0209DFBC, 0x0209E01C, 0x0209E05C, 0x0209E124,
          0x0209E140, 0x0209E1A8, 0x0209E214, 0x0209E274, 0x0209E2B4, 0x0209E3A0, 0x0209E498, 0x0209E4B4, 0x0209E57C,
          0x0209E674, 0x0209E690, 0x0209E748, 0x0209E848, 0x0209E880, 0x0209E9D0, 0x0209EAFC, 0x0209EB34, 0x0209EB74,
          0x0209EC4C, 0x0209ECA4, 0x0209ED58, 0x0209EE0C, 0x0209EE50, 0x0209EE90, 0x0209EEDC, 0x0209EF10, 0x0209F074,
          0x0209F16C, 0x0209F228, 0x0209F268, 0x0209F2B0, 0x0209F2B4, 0x0209F2EC, 0x0209F32C, 0x0209F370, 0x0209F484,
          0x0209F4EC, 0x0209F654, 0x0209F6AC, 0x0209F7DC, 0x0209F8F8, 0x0209F994, 0x0209FB34, 0x0209FC34, 0x0209FCB4,
          0x0209FD04)
STATUS = (0x020988EC, 0x02098984, 0x02098A40, 0x02098B00, 0x02098B60, 0x02098BA8, 0x02098BD4, 0x02098C40, 0x02098C68,
          0x02098D70, 0x02098F04, 0x02098FB8, 0x02099178, 0x02099198, 0x020991BC, 0x02099250, 0x020992DC, 0x0209937C,
          0x020993EC, 0x020994C8, 0x0209997C, 0x02099A44, 0x02099B08, 0x02099C4C)
WINDOWS = (0x02099D70, 0x02099E94, 0x02099FE8, 0x0209A10C, 0x0209A240, 0x0209A36C, 0x0209A4B0, 0x0209A56C, 0x0209A6C4,
           0x0209A760, 0x0209A880, 0x0209A91C, 0x0209AA3C, 0x0209AB4C, 0x0209AC84, 0x0209ADC4, 0x0209AF2C, 0x0209B06C,
           0x0209B1D4, 0x0209B310, 0x020A0700, 0x020A0760)
CASES = 32000


def signed(value):
    return value - (1 << 32) if value >> 31 else value


def compare_roster_sprites(arm, call, native, cases=CASES, seed=0x02096C14):
    rng = Random(seed)
    events, hover, child, allocated, part = [], [0], [0], [0], [(0, 0)]
    saved = [(a, bytes(arm.mem_read(a, n))) for a, n in
             ((WORK_POINTER, 4), (SAVE_POINTER, 4), (PEN, 48), (KEYS, 20), (DISPLAY, 224), (LAYERS + 0x150, 4))]
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(LAYERS + 0x150, pack('<I', 0x06400000))
    table = bytearray(rng.randrange(256) for _ in range(80 * ROWS))
    for row in range(ROWS):
        table[80 * row + 68:80 * row + 70] = bytes((rng.randrange(13), rng.randrange(13)))
        pack_into('<4b', table, 80 * row + 70, *(rng.choice((-127, -2, -1, 0, 0, 1, 2, 127)) for _ in range(4)))
        pack_into('<HH', table, 80 * row + 64, row, row + 1)
    arm.mem_write(TABLE, bytes(table))
    native_table = (c.c_uint8 * len(table)).from_buffer_copy(table)

    def text(uc, a, b, d, e, sp):
        rest = unpack('<5I', uc.mem_read(sp, 20))
        if d == 0:
            assert rest[2:] == (0, 256, 256)
            events.extend((10, a, b, e, rest[0], rest[1]))
            return
        assert d == 2 and rest == (1, 0, 0, 256, 256)
        if b == part[0][1]:
            kind, index = 0, part[0][0]
        elif TABLE <= b < TABLE + len(table):
            kind, index = 1, (b - TABLE - 2) // 80
        else:
            kind, index = 2, (b - POOL - 32) // 64
        events.extend((11, a, kind, index, e))

    def allocate(a, b):
        assert a == HEAP
        allocated[0] = b
        return BUFFER

    def tag(a, b, d):
        assert (a, b) == (HEAP, BUFFER)
        events.extend((1, allocated[0], d))

    def set_part(a, b, d, e):
        assert (a, d) == (0, 1)
        part[0] = b, e + 26

    def window(uc, a, b, d, e, sp):
        template, data = unpack('<2I', uc.mem_read(sp, 8))
        assert (a, b, d, e, data) == (WORK + 0x11B94, 8, 0, 480, STATE)
        events.extend((18, template))

    def check(value):
        assert value
        return None

    # Each takes the first four arguments; the few that need the stack are apart.
    log = events.extend
    stubs = {
        0x02007020: lambda a, b, d, e: allocate(a, b),
        0x02006E08: lambda a, b, d, e: tag(a, b, d),
        0x02042520: lambda a, b, d, e: log((2, b, d, 0)),
        0x02042598: lambda a, b, d, e: log((2, b, d, 0)),
        0x02042140: lambda a, b, d, e: check((a, d) == (3, 0)) or log((2, b, e, 1)),
        0x02042538: lambda a, b, d, e: check((b, d) == (BUFFER, 26)) or log((3, a)),
        0x020215E4: lambda a, b, d, e: log((4, a)),
        0x020215D0: lambda a, b, d, e: log((5, a, b)),
        0x02040290: lambda a, b, d, e: log((6,)),
        0x02006424: lambda a, b, d, e: check(a == 7) or log((7, d, b, e, 0)),
        0x020420C4: lambda a, b, d, e: check(a == 3) or log((7, b, d, e, 1)),
        0x020426A4: lambda a, b, d, e: log((8, a, d, b)),
        0x02098670: lambda a, b, d, e: log((9, a, b, d, e)),
        0x02023714: lambda a, b, d, e: check((a, d) == (0, b + 1)) or 0x02280000 + b,
        0x0201FB50: lambda a, b, d, e: log((15, b)),
        0x02023394: set_part,
        0x020226C0: lambda a, b, d, e: check((a, d) == (0, 1)) or log((13, b, e)),
        0x0202752C: lambda a, b, d, e: check((a, b) == (1, 0)) or log((16, d)),
        0x02010A88: lambda a, b, d, e: log((17,)),
        0x0209B6DC: lambda a, b, d, e: check(a == STATE) or log((19, b, d)) or (0 if hover[0] else 0xFFFFFFFF),
        0x0209BB00: lambda a, b, d, e: check(a == STATE) or log((20, b, d)),
        0x0209BA40: lambda a, b, d, e: check((signed(b), signed(d)) == (half(8), half(2))) or log((21,)),
        0x0209BFDC: lambda a, b, d, e: check(a == STATE) or log((22,)),
        0x0209E6C4: lambda a, b, d, e: check(a == ITEM) or log((23,)),
        0x0209E4E8: lambda a, b, d, e: check(a == ITEM) or log((24,)),
        0x0209BDDC: lambda a, b, d, e: check((a, signed(b)) == (STATE, half(8))) or log((25,)),
        0x0209BCCC: lambda a, b, d, e: check(signed(a) == half(8)) or log((26,)),
        0x0209DBD0: lambda a, b, d, e: check(a == ITEM) or log((27, b)),
        0x0209DC7C: lambda a, b, d, e: log((28, a)),
        0x0209DD68: lambda a, b, d, e: log((29, a)),
        0x0209B550: lambda a, b, d, e: check(a == STATE) or log((30,)),
        0x0209B608: lambda a, b, d, e: check(a == STATE) or log((31, b)),
        0x0201725C: lambda a, b, d, e: child[0],
    }
    half = lambda at: unpack('<h', arm.mem_read(STATE + at, 2))[0]

    def stub(uc, pc, size, user):
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                                                   UC_ARM_REG_SP))
        if pc == 0x02020E98:
            result = text(uc, a, b, d, e, sp)
        elif pc == 0x02022718:
            assert (a, d) == (0, 1)
            result = events.extend((12, b, e, unpack('<I', uc.mem_read(sp, 4))[0]))
        elif pc == 0x0201C868:
            result = window(uc, a, b, d, e, sp)
        else:
            result = stubs[pc](a, b, d, e)
        uc.reg_write(UC_ARM_REG_R0, result or 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in (*stubs, 0x02020E98, 0x02022718, 0x0201C868)]
    arm.ctl_flush_tb()
    callbacks = [(0, a) for a in ROSTER] + [(1, a) for a in STATUS] + [(2, a) for a in WINDOWS]
    coordinate = lambda: rng.choice((0, 36, 72, 102, 120, 200, 232, rng.randrange(-40, 300)))
    counts, seen = Counter(), Counter()
    try:
        for case in range(cases):
            kind, callback = callbacks[case % len(callbacks)]
            data = bytearray(SIZE)
            scroll = rng.choice((0, 48, 100, 2388, rng.randrange(2389)))
            put = lambda at, *values: pack_into(f'<{len(values)}h', data, at, *values)
            put(0, rng.choice((0, 0, 1, 1, 3, 3, 4, 8, 16, 48, 0x100, 0x200, rng.randrange(1 << 10))),
                rng.choice((0, 1, 1, 2)), rng.randrange(2), rng.randrange(60), scroll,
                rng.choice((scroll, rng.randrange(2389))), rng.choice((0, 0, rng.randrange(-60, 60))),
                coordinate(), coordinate(), rng.randrange(9, 29), rng.randrange(1, 257))
            put(22, 5, 1, coordinate(), coordinate(), rng.choice((rng.randrange(7), rng.randrange(9, 29))),
                rng.choice((257, rng.randrange(257))), rng.randrange(6), 0, coordinate(), coordinate(),
                rng.randrange(29), rng.choice((257, unpack_from('<h', data, 20)[0], rng.randrange(257))),
                rng.randrange(6), 0, rng.choice((NO_PLACE, NO_PLACE, rng.randrange(7))),
                rng.choice((NO_PLACE, NO_PLACE, rng.randrange(7))), rng.randrange(2), coordinate())
            pack_into('<I', data, 0x3C, rng.choice((0, 1 << 24, 1 << 24, rng.randrange(1 << 24))))
            entries = [rng.randrange(RECORDS) for _ in range(29)]
            if rng.random() < 0.3:
                entries[8] = rng.choice(entries[:8])
            pack_into('<29I', data, 0x44, *(POOL + 64 * i for i in entries))
            pack_into('<256I', data, 0x8D8, *(POOL + 64 * rng.randrange(RECORDS) for _ in range(256)))
            pack_into('<I', data, 0xCE8, TABLE)
            pack_into('<29I', data, 0xCF0, *(0x02330000 + 512 * i for i in range(29)))
            placing = rng.randrange({0: 20, 1: 2, 2: 2}[kind])
            if callback == 0x0209E2B4:
                placing = rng.randrange(6)
            elif callback == 0x0209CC9C:
                placing = rng.randrange(2)
            pack_into('<I', data, 0xD64, placing)

            pool = bytearray(rng.randrange(256) for _ in range(64 * RECORDS))
            serials = rng.choice((3, 40))
            for i in range(RECORDS):
                pack_into('<H', pool, 64 * i, rng.choice((0, 100, 101, 223, rng.randrange(1, 402))))
                for at in (2, 4, 8, 12):
                    pack_into('<h', pool, 64 * i + at, rng.choice((-1, 0, 9, 10, 99, 100, 999, 1000, rng.randrange(1500))))
                pack_into('<HH', pool, 64 * i + 28, rng.randrange(serials), rng.choice((0xFFFF, rng.randrange(serials))))

            item = bytearray(rng.randrange(256) for _ in range(68 if kind == 2 else 76))
            if kind == 2:
                pack_into('<II', item, 44, BUFFER, STATE)
                pack_into('<HH', item, 60, rng.randrange(29) if callback == 0x020A0700 else rng.randrange(serials),
                          rng.randrange(serials))
                pack_into('<I', item, 52, rng.randrange(serials))
                item[64], item[65] = rng.randrange(2), rng.randrange(9)
            else:
                pack_into('<iiI', item, 0x14, *(rng.choice((rng.randrange(-40, 300) << 16, 184 << 16,
                                                            rng.randrange(-1 << 31, 1 << 31))) for _ in range(2)), 0)
                pack_into('<II', item, 0x30, BUFFER, STATE)
                item[0x27] = rng.choice((0, 1, 2, 120))
                words = [rng.randrange(serials), rng.randrange(serials), rng.randrange(serials), rng.randrange(125)]
                pool_half = lambda i, at: unpack_from('<H', pool, 64 * entries[i] + at)[0]
                if callback == 0x0209D014:
                    words = [36, 74, 0, rng.choice((8, 9, 10, 118, 119, 120))]
                elif rng.random() < 0.5:  # nothing has changed
                    words = [pool_half(2 + i, 28) for i in range(4)]
                    if kind == 0:
                        words[rng.randrange(3)] = pool_half(rng.randrange(9), rng.choice((0, 28)))
                if callback == 0x020991BC:
                    words[1] = rng.randrange(16)  # an element
                pack_into('<4H', item, 0x40, *words)
                if kind == 0 and rng.random() < 0.5:  # the hand rests
                    pack_into('<ii', item, 0x38, *(v << 16 for v in unpack_from('<2h', data, 14)))
                small = callback in (0x0209CC3C, 0x0209E140) or kind == 1
                item[0x48] = rng.randrange(2) if small else rng.choice((0, 1, 18, 19, 20, rng.randrange(20)))
                if callback == 0x02098C68:
                    item[0x48] = 8
                item[0x49], item[0x4A], item[0x4B] = rng.randrange(2), rng.randrange(4), rng.randrange(3)

            pen = [rng.choice((0, 4, 4, 8, 12)), rng.randrange(256), rng.randrange(192)]
            targets = ((243, 183, 13, 10), (243, 67, 13, 10), (243, 78, 13, 104), (208, 0, 48, 24), (181, 0, 16, 16),
                       (92, 0, 44, 16), (136, 0, 44, 16), (0, 70, 240, 122), (52, 24, 32, 32), (84, 28, 32, 32))
            if rng.random() < 0.7:
                x, y, width, height = rng.choice(targets)
                pen[1:] = x + rng.randrange(-1, width + 2), y + rng.randrange(-1, height + 2)
            keys = rng.choice((0, 0, 1, 2, 3)), rng.choice((0, 0x100, 0x200))
            left, right = rng.choice(((0, 0), (0, 0), (0, 3), (5, 0), (0x8020, 0x4000)))
            tutorial, child[0], hover[0] = rng.randrange(2), rng.randrange(2), rng.randrange(2)
            brightness = rng.randrange(1 << 16)
            arm.mem_write(PEN + 2, pack('<H', pen[0]))
            arm.mem_write(PEN + 40, pack('<2h', *pen[1:]))
            arm.mem_write(KEYS + 10, pack('<H', keys[1]))
            arm.mem_write(KEYS + 14, pack('<H', keys[0]))
            arm.mem_write(DISPLAY + 108, pack('<H', left))
            arm.mem_write(DISPLAY + 220, pack('<H', right))
            arm.mem_write(DISPLAY + 128, pack('<H', brightness))
            arm.mem_write(SAVE + 0x10F7, bytes((tutorial,)))
            arm.mem_write(STATE, bytes(data))
            arm.mem_write(POOL, bytes(pool))
            arm.mem_write(ITEM, bytes(item))
            arm.mem_write(BUFFER, b'\xff' * 64)
            events.clear()
            call(callback, 0, ITEM, count=200000)

            mine_item = (c.c_uint8 * len(item)).from_buffer_copy(item)
            mine_data = (c.c_uint8 * SIZE).from_buffer_copy(data)
            mine_pool = (c.c_uint8 * len(pool)).from_buffer_copy(pool)
            values = (c.c_int * 10)(*pen, *keys, not (left | right) & 31, tutorial, child[0], hover[0], brightness)
            memory, out = (c.c_uint8 * 64)(*([255] * 64)), (c.c_uint32 * 256)()
            count = native.rosterRun(kind, c.c_uint32(callback), mine_item, mine_data, mine_pool, RECORDS,
                                     c.c_uint32(POOL), native_table, values, memory, out)
            assert count >= 0, hex(callback)
            for name, mine, theirs, before in (
                    ('item', bytes(mine_item), arm.mem_read(ITEM, len(item)), item),
                    ('state', bytes(mine_data), arm.mem_read(STATE, SIZE), data),
                    ('records', bytes(mine_pool), arm.mem_read(POOL, len(pool)), pool),
                    ('buffer', bytes(memory), arm.mem_read(BUFFER, 64), b'\xff' * 64),
                    ('events', out[:count], [v & 0xFFFFFFFF for v in events], ())):
                if mine != (theirs if name == 'events' else bytes(theirs)):
                    different = [(hex(i), hex(a), hex(b)) for i, (a, b) in enumerate(zip(mine, theirs)) if a != b][:12]
                    raise AssertionError((case, hex(callback), name, different, len(mine), len(theirs), out[:count], events))
                if name == 'item' and bytes(theirs) != bytes(before):
                    seen[callback] += 1
            assert values[9] == unpack('<H', arm.mem_read(DISPLAY + 128, 2))[0], hex(callback)
            counts['drags'] += callback == 0x0209D498 and 20 in events
            counts['drops'] += 22 in events[::1] and callback == 0x0209D498
            counts['pages'] += callback == 0x0209D9F0 and 30 in events
            counts['charts'] += kind == 1 and memory[2] != 255
            counts['uploads'] += 7 in events
            counts['sounds'] += 16 in events[:1]
        still = {0x0209CB9C, 0x0209F2B0}  # the two that do nothing
        assert {a for _, a in callbacks} - set(seen) <= still, [hex(a) for _, a in callbacks if a not in seen]
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        for address, before in saved:
            arm.mem_write(address, before)
        arm.ctl_flush_tb()

    total = placements(arm, call, native, rng, ((0, 0x02096C14), (1, 0x02097264), (2, 0x020971B8)), 0xD64)
    print(f"Matched {cases:,} updates of the {len(callbacks)} sprite, tile and window callbacks of Seq_TeamSel: "
          f"{counts['drags']:,} Spectrobes picked from the list, {counts['drops']:,} dropped, {counts['pages']:,} pages "
          f"built, {counts['charts']:,} charts, {counts['uploads']:,} with an upload; and {total} placements")


def placements(arm, call, native, rng, routines, index):
    """Run placement routines on random data left over in the state, whose placing index is at `index`."""
    placed = []

    def add(uc, pc, size, user):
        a, b, d, e, sp = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                                                   UC_ARM_REG_SP))
        if pc != 0x02022638:
            kind = {0x0201CFF4: 0, 0x0201BF34: 1, 0x0201C868: 2}[pc]
            template, data = unpack('<2I', uc.mem_read(sp, 8))
            assert (a, data) == (WORK + (0x11B7C, 0x11B88, 0x11B94)[kind], STATE)
            now = unpack('<I', uc.mem_read(STATE + index, 4))[0]
            placed.append((kind, b, d, signed(e), template, now))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, add, begin=a, end=a) for a in (0x0201CFF4, 0x0201BF34, 0x0201C868, 0x02022638)]
    arm.ctl_flush_tb()
    total = 0
    try:
        for which, entry in routines:
            arm.mem_write(STATE, bytes(rng.randrange(256) for _ in range(SIZE)))
            placing = c.c_uint32(unpack('<I', arm.mem_read(STATE + index, 4))[0])
            placed.clear()
            call(entry, WORK)
            out = (c.c_int * 1024)()
            count = native.rosterPlacementRun(which, c.byref(placing), out)
            mine = [tuple(v & 0xFFFFFFFF if j in (1, 4, 5) else v for j, v in enumerate(out[6 * i:6 * i + 6]))
                    for i in range(count)]
            placed.sort(key=lambda p: p[0])
            assert count and mine == placed, (hex(entry), [(a, b) for a, b in zip(mine, placed) if a != b][:4], count, len(placed))
            assert placing.value == unpack('<I', arm.mem_read(STATE + index, 4))[0], hex(entry)
            total += count
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    return total


def compare_status_placements(arm, call, native):
    print(f"Matched the {placements(arm, call, native, Random(0x020CF75C), ((3, 0x020CF75C),), 0x46C)} placements of "
          "the status display of Seq_TeamSelMB")
