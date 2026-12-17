"""Battle command selection, partner combos and gauge refill."""
import ctypes as c
from random import Random
from struct import pack, unpack
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from scene_reference import CTX, SAVE, FIELD, hooks, read

BATTLE = SAVE + 0x10A8
TEAMS = SAVE + 2448
MENU = CTX + 0x1213C
KEYS = FIELD + 0x3000
PARTNERS = FIELD + 0x4000


def compare_actions(arm, call, native):
    rng = Random(0x9BC04)
    def service(fn, a, b):
        nonlocal sounds, effects
        if fn in (0x9BBEC, 0x9BBDC):
            side = (a - TEAMS) // 888
            slot = (arm.reg_read(UC_ARM_REG_R3) - 0x020E765C) // 16
            if fn == 0x9BBEC:
                return (records[side][16] >> (slot*4)) & 15
            masks[side] |= read(arm, arm.reg_read(UC_ARM_REG_SP))
            return int(records[side][17] == slot)
        if fn == 0x2752C:
            sounds = sounds * 100 + arm.reg_read(UC_ARM_REG_R2)
        if fn == 0x9F8B0:
            effects |= 1 << ((arm.reg_read(UC_ARM_REG_R2) - FIELD) // 1132 % 3 - 1)
        if fn == 0x9F410:
            effects |= b << 2

    handles = hooks(arm, (0x9BBEC, 0x9BBDC, 0x2752C, 0x9F8B0, 0x9F410, 0x1D068), service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(MENU + 12, pack("<I", CTX))
    arm.mem_write(MENU + 20, pack("<I", KEYS))
    full = 4 << 19
    combos = set()
    for i in range(1536):
        local, mode, scripted = i % 2, i >> 1 & 1, i >> 2 & 1
        masks = [0, 0]
        sounds = effects = 0
        records = []
        arm.mem_write(TEAMS, bytes(1776))
        arm.mem_write(BATTLE, bytes(64))
        arm.mem_write(BATTLE + 2, pack("<H", mode))
        arm.mem_write(BATTLE + 36, pack("<H", local))
        arm.mem_write(SAVE + 0x10A4, pack("<H", scripted))
        arm.mem_write(MENU + 16, pack("<H", local))
        arm.mem_write(CTX + 0x11C8C, pack("<I", 3))
        for side in range(2):
            team = TEAMS + side*888
            units = FIELD + side*3396
            arm.mem_write(units, bytes(3396))
            arm.mem_write(units + 104, pack("<H", side))
            arm.mem_write(team + 0x334, pack("<II", units, units))
            forced = i % 3 == 0
            charge = full if forced else rng.randrange(full + 1)
            reserve = full if forced else rng.choice([0, full])
            active = 1 if forced else rng.randrange(2)
            latch = rng.randrange(2)
            select, age = rng.choice([0, 1, 119, 120]), rng.choice([0, 359, 360])
            lock, delay = (0, 6) if forced else (rng.randrange(2), rng.randrange(7))
            species = [rng.choice([1, 2, 3, 223, 224]) for _ in range(2)]
            traits = [rng.randint(1, 3) + 8*rng.randint(1, 2) for _ in range(2)]
            present = [rng.randrange(2) for _ in range(2)]
            hp = [20, 20] if forced else [rng.randrange(2), rng.randrange(2)]
            checks = rng.choice([0x222222, 0x333333, rng.randrange(1 << 24)])
            stop = rng.randrange(7)
            held = 768 if forced else rng.randrange(4096)
            pressed = 0 if forced else rng.randrange(4096)
            records.append([charge, reserve, active, latch, select, age, lock, delay,
                            *species, *traits, *present, *hp, checks, stop, held, pressed])
            arm.mem_write(team+792, pack("<II", charge, reserve))
            arm.mem_write(team+810, pack("<HH2xH", lock, active, latch))
            arm.mem_write(team+846, pack("<H", age))
            arm.mem_write(team+868, pack("<H", select))
            arm.mem_write(KEYS+24*side+10, pack("<H4xH", held, pressed))
            if delay < 6:
                arm.mem_write(units + 1132*(delay%3) + 128 + 2*(delay//3), pack("<H", 1))
            for j in range(2):
                slot = units + (j+1)*1132
                info = PARTNERS + (side*2+j)*128
                arm.mem_write(team+112*(j+1), pack("<I", info))
                arm.mem_write(info, pack("<H76xH", species[j], traits[j]))
                arm.mem_write(slot+8, pack("<I", present[j]))
                arm.mem_write(slot+100, pack("<H", hp[j]))
        call(0x0209C2F8)
        call(0x0209BC04, MENU)
        out = (c.c_uint * 23)()
        native.actionTest((c.c_int*43)(local, mode, scripted, *records[0], *records[1]), out)
        expected = []
        for side in range(2):
            team = TEAMS + side*888
            expected.extend([read(arm, team+792), read(arm, team+796),
                             *[read(arm, team+j, "H") for j in (812, 816, 868, 846, 870)],
                             read(arm, team+804), masks[side]])
        expected.extend([read(arm, CTX+0x11C8C), read(arm, BATTLE+52, "H"),
                         read(arm, BATTLE+54, "H"), sounds, effects])
        assert out[:] == expected, (i, records, out[:], expected)
        combos.add(out[20])
    assert combos == {0, *range(512, 523)}, combos
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 1,536 paired battle command updates including all 11 combos")


def compare_turns(arm, call, native):
    rng = Random(0x9E968)
    handlers = [0x0209EAB8, 0x0209EA54, 0x0209E9BC]
    callbacks = [None, 0x0209EB10, 0x0209EBA8, 0x0209EBF4]
    def service(fn, unit, action):
        nonlocal effect
        effect = action
    handles = hooks(arm, [0x9F410], service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for i in range(2048):
        side = i % 2
        base = TEAMS + 888*side + 840
        units = FIELD + side*3396
        phase, current = rng.randrange(3), rng.randrange(3)
        granted, delay = rng.randrange(2), rng.choice([1, 1, 2, 30])
        age, present, alive = rng.choice([0, 359, 360]), rng.randint(1, 7), rng.randrange(8)
        slot = current if i & 2 else rng.randrange(3)
        callback, effect = i >> 2 & 3, 0
        data = (c.c_int*9)(phase, current, granted, delay, age, present, alive, slot, callback)
        arm.mem_write(base, pack("<4HI", current, granted, delay, age, handlers[phase]))
        for j in range(3):
            unit = units + 1132*j
            info = PARTNERS + 128*j
            arm.mem_write(unit+8, pack("<I", info if present & (1 << j) else 0))
            arm.mem_write(info+20, pack("<H", 17+j))
            arm.mem_write(unit+100, pack("<HxBH", alive >> j & 1, j, side))
            arm.mem_write(unit+828, pack("<3H", 8, 31, 32))
        call(handlers[phase], TEAMS+888*side, MENU, units)
        if callback:
            call(callbacks[callback], 0, units+1132*slot)
        expected = [handlers.index(read(arm, base+8)),
                    *unpack("<4H", arm.mem_read(base, 8)), effect]
        native.teamTurns(data)
        assert data[:6] == expected, (i, data[:6], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 2,048 team turns, slot rotations and action callbacks")


def compare_collisions(arm, call, native):
    rng = Random(0x9EC40)
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    for i in range(1200):
        count = 1 + i % 6
        arm.mem_write(MENU, pack("<II", count, FIELD))
        data = []
        for j in range(count):
            unit = FIELD + 1132*j
            present, hidden = int(rng.randrange(8) != 0), int(rng.randrange(8) == 0)
            flags = rng.choice([0, 16, 16, 16, 18])
            radius = rng.randrange(20000, 60000)
            x, z = [rng.randint(-45000, 45000) for _ in range(2)] if i % 7 else [0, 0]
            push = [rng.randint(-100, 100) for _ in range(2)]
            data.extend([present, hidden, flags, radius, x, z, *push])
            arm.mem_write(unit+8, pack("<I", present))
            arm.mem_write(unit+86, pack("<B", hidden))
            arm.mem_write(unit+110, pack("<H", flags))
            arm.mem_write(unit+180, pack("<3i", radius, *push))
            arm.mem_write(unit+208, pack("<2i", x, z))
        call(0x0209EC40, MENU)
        expected = [v for j in range(count)
                    for v in unpack("<2i", arm.mem_read(FIELD + 1132*j + 184, 8))]
        result = (c.c_int*len(data))(*data)
        native.battleCollisions(result, count, atan, sine)
        assert result[:2*count] == expected, (i, data, result[:2*count], expected)
    print("Matched 1,200 battle formations and collision displacements")
