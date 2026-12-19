"""Run both pages of the leader menu with the original partner tables."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from action_reference import BATTLE, TEAMS, KEYS, PARTNERS
from scene_reference import FIELD, SAVE, hooks, read
from script_reference import BASE, CTX, unit_definitions


def compare_commands(arm, call, native):
    menu = CTX + 0x1213C
    rng = Random(0xA6A54)
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    partners = [p for p, _ in unit_definitions(image)
                if unpack_from("<H", image, read(arm, p)-BASE)[0] == 1]
    assert partners
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(SAVE+0x10A4, bytes(2))
    arm.mem_write(KEYS, bytes(48))
    gear = FIELD + 0x5000
    arm.mem_write(gear+60, pack("<h6xh6xI", 81, -113, 7 << 20))
    for i in range(2):
        arm.mem_write(PARTNERS+128*i, pack("<H76xH", 5, 1))

    def service(fn, a, b):
        if fn == 0x12074:
            return allow_ultimate
        if fn == 0x12098:
            return allow_item
        r2 = arm.reg_read(UC_ARM_REG_R2)
        if fn == 0x2752C:
            events.append(r2)
        elif fn == 0x1D068:
            events.append((r2 << 16) | arm.reg_read(UC_ARM_REG_R3))
        elif fn == 0x9F8B0:
            sp = arm.reg_read(UC_ARM_REG_SP)
            angles = unpack("<3i", arm.mem_read(read(arm, sp), 12))
            events.extend([b, (r2-FIELD)//1132, read(arm, sp+4)*4096, *angles])

    handles = hooks(arm, (0x12074, 0x12098, 0x2752C, 0x1D068, 0x9F8B0), service)
    full = 4 << 19
    choice = rng.choice
    seen = set()
    for i in range(4096):
        events = []
        mode, local, active = (i >> 4) % 4, (i >> 3) % 2, i >> 2 & 1
        force = i % 128 < 64
        combo = 0 if force else choice([0, 0, 7])
        lock = 0 if force else rng.randrange(2)
        delay = choice([0, 1, 9])
        latch = 0 if force else rng.randrange(2)
        charge = full if force else choice([full, full-1, full//2])
        reserve = full if force else choice([0, full-1, full, rng.randrange(full)])
        rate = rng.randint(-2, 2)
        flags = 0 if force else rng.randrange(4)
        weapon = rng.randrange(4)
        mask = 31 if force else rng.randrange(32) | 1
        allow_ultimate, allow_item = rng.randrange(2), rng.randrange(2)
        action = 8 if force else choice([7, 8, 9, 10])
        pending = 0 if force else choice([0, 0, 0x301])
        timers = [0, 0] if force else [choice([0, 0, 3]) for _ in range(2)]
        definitions = [choice(partners) if force or rng.randrange(3) else 0 for _ in range(2)]
        hp = [int(bool(d) and (force or rng.randrange(2))) for d in definitions]
        actions = [choice([8, 12]) for _ in range(2)]
        phases = [rng.randrange(2) for _ in range(2)]
        held = choice([0, 1, 256, 512, 768])
        face = [0, 1, 1024, 2048][i % 4] if force else choice([0, 1, 2, 1024, 1026, 2048, 2050])
        shoulders = choice([0, 256, 512, 768])
        if face == 1026 and not weapon:
            charge = full
        data = [mode, local, combo, active, lock, delay, latch, charge, reserve, rate,
                flags, weapon, mask, allow_ultimate, allow_item, action, pending, *timers,
                *definitions, *hp, *actions, *phases, held, face, shoulders]
        arm.mem_write(menu, pack("<II4xIH2xI", 6, FIELD, CTX, local, KEYS))
        arm.mem_write(CTX+0x11C8C, pack("<I", 3))
        arm.mem_write(BATTLE, bytes(64))
        arm.mem_write(BATTLE+2, pack("<H32xH16xH", mode, local, combo))
        arm.mem_write(FIELD, bytes(6*1132))
        arm.mem_write(TEAMS, bytes(1776))
        arm.mem_write(TEAMS+12, pack("<II4xI", gear, gear, gear))
        arm.mem_write(TEAMS+60, bytes((mask >> j) & 1 for j in range(5)))
        arm.mem_write(TEAMS+786, pack("<H3xbII", flags, rate, charge, reserve))
        arm.mem_write(TEAMS+810, pack("<5HII", lock, active, delay, latch, weapon, FIELD, FIELD))
        arm.mem_write(TEAMS+888+820, pack("<II", FIELD+3396, FIELD+3396))
        arm.mem_write(FIELD+3396+104, pack("<H", 1))
        arm.mem_write(KEYS+10, pack("<H2xHH", held, face, shoulders))
        arm.mem_write(FIELD+8, pack("<I", 0x020EB55C))
        arm.mem_write(FIELD+118, pack("<HH6xHH", pending, action, *timers))
        for j in range(2):
            slot = FIELD + (j+1)*1132
            arm.mem_write(TEAMS+112*(j+1), pack("<I", PARTNERS+128*j))
            arm.mem_write(slot+8, pack("<I", definitions[j]))
            arm.mem_write(slot+100, pack("<H18xHH", hp[j], actions[j], 8))
            arm.mem_write(slot+826, pack("<H", phases[j]))
        call(0x0209BC04, menu)
        expected = [read(arm, TEAMS+804), *[read(arm, TEAMS+n, "H") for n in (812, 810, 814, 816)],
                    read(arm, TEAMS+792, "i"), read(arm, TEAMS+796, "i"),
                    read(arm, TEAMS+786, "H"), read(arm, TEAMS+818, "H"), read(arm, TEAMS+63, "B"),
                    read(arm, FIELD+96, "h"), read(arm, FIELD+118, "H"),
                    *[read(arm, FIELD+n, "H") for n in (1132, 2264, 1254, 2386)],
                    read(arm, CTX+0x11C8C), read(arm, BATTLE+54, "H"),
                    read(arm, TEAMS+800, "H"), read(arm, TEAMS+802, "H"), *events]
        out = (c.c_int*48)()
        native.commandTest(image, len(image), (c.c_int*len(data))(*data), out)
        assert out[:] == expected + [0]*(48-len(expected)), (i, data, out[:len(expected)], expected)
        seen.add(expected[11])
    assert {528, 529, 530, 531, 539} <= seen, seen
    compare_partner_pages(arm, call, native, image, menu, events)
    for hook in handles:
        arm.hook_del(hook)
    print(f"Matched 4,096 leader menu updates across {len(partners)} partner definitions")


def compare_partner_pages(arm, call, native, image, menu, events):
    pages = []
    for index in range(22, 69):
        definition = read(arm, 0x020E9DC8 + 4*index)
        table = read(arm, definition)
        if read(arm, table, "H") == 1:
            continue
        pages.append((definition, 1, 0))
        for row in range(table+96, table+192, 16):
            if read(arm, row+8) == 0x020A79E0:
                pages.append((definition, 2, read(arm, row+12, "H")))
    full = 4 << 19
    arm.mem_write(menu+16, bytes(2))
    arm.mem_write(BATTLE, bytes(64))
    arm.mem_write(TEAMS, bytes(1776))
    arm.mem_write(FIELD, bytes(6*1132))
    arm.mem_write(TEAMS+888+820, pack("<II", FIELD+3396, FIELD+3396))
    arm.mem_write(FIELD+3396+104, pack("<H", 1))
    cases = 0
    for definition, page, subpage in pages:
        for selected in (1, 2):
            slot = FIELD + 1132*selected
            for mask in (63, 7, 15, 23, 39, 1 | 1 << selected, 0):
                present = mask if mask else 63
                for i in range(6):
                    unit = FIELD+i*1132
                    pointer = [0x020EB55C, definition, definition, 0x020EA35C, 0x020EA35C, 0x020EA35C][i]
                    arm.mem_write(unit+8, pack("<I", pointer if present & (1 << i) else 0))
                    arm.mem_write(unit+100, pack("<HBBH", mask >> i & 1, i, i%3, i//3))
                for key in (1, 2, 1024, 2048, 256, 512):
                    events.clear()
                    face, release = key & ~768, key & 768
                    arm.mem_write(KEYS+10, pack("<H2xHH", 0, face, release))
                    arm.mem_write(TEAMS+792, pack("<IIHHIHH", full, full, page, selected, 0, subpage, 0))
                    arm.mem_write(TEAMS+820, pack("<II", FIELD, slot))
                    arm.mem_write(FIELD+118, pack("<HH", 0, 8))
                    arm.mem_write(slot, pack("<4H", 0, 31, 32, 33))
                    arm.mem_write(slot+122, bytes(2))
                    call(0x0209BC04, menu)
                    data = (c.c_int*10)(page, subpage, selected, full, present, mask,
                                        8, definition, face, release)
                    result = (c.c_int*13)()
                    native.partnerMenu(image, len(image), data, result)
                    expected = [read(arm, TEAMS+804), *[read(arm, TEAMS+j, "H") for j in (800, 808, 802)],
                                read(arm, TEAMS+792), read(arm, TEAMS+796), read(arm, FIELD+118, "H"),
                                *unpack("<4H", arm.mem_read(slot, 8)), read(arm, slot+122, "H"),
                                *(events or [0])]
                    assert result[:] == expected, (data[:], result[:], expected)
                    cases += 1
    print(f"Matched {cases:,} selections on {len(pages)} partner and technique pages")
