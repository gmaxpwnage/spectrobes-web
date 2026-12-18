"""Battle damage calculation and contact callback order."""
import ctypes as c
from random import Random
from struct import pack
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_contacts(arm, call, native):
    rng = Random(0xA18F4)
    actor, unit = FIELD, FIELD+1024
    actor_info, unit_info = FIELD+4096, FIELD+5120
    team = SAVE+2448
    callbacks = [0x9EAE8, 0x9EB10, 0x9EBA8, 0x9EBF4, 0x9F410, 0x9F454]

    def service(fn, a, b):
        nonlocal trace, amount
        if fn == 0xA1C28:
            kind = {0x020E7880: 1, 0x020E78B0: 2}[arm.reg_read(UC_ARM_REG_R2)]
            amount = arm.reg_read(UC_ARM_REG_R3)
            trace = trace*11 + 6 + kind
            return 0
        index = callbacks.index(fn)
        trace = trace*11 + index+1
        return int(index != reject)

    handles = hooks(arm, [*callbacks, 0xA1C28], service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, pack("<II36xI", 1, actor, CTX+128))
    arm.mem_write(CTX+128, pack("<II", 1, unit))
    addresses = [0x02000000 + v for v in callbacks]
    arm.mem_write(actor_info+4, pack("<4I", *addresses[:2], *addresses[4:]))
    arm.mem_write(unit_info+100, pack("<II", *addresses[2:4]))
    arm.mem_write(actor, pack("<I", actor_info))
    arm.mem_write(unit+8, pack("<I", unit_info))
    arm.mem_write(unit+86, bytes(1))
    arm.mem_write(actor+46, bytes(1))
    for i in range(4096):
        trace, amount = 0, -1
        effect = rng.choice([0, 1, 1, 1, 2, 3])
        flags = rng.choice([0, 2, 2, 2, 6])
        power, recovery = rng.randint(-10, 900), rng.randint(0, 500)
        scale = rng.randint(512, 8192)
        affinity, target = i % 4, i//4 % 4
        radius, size = rng.randint(100, 12000), rng.randint(100, 12000)
        reaction, pending = rng.randrange(2), rng.choice([0, 0x201, 0x308])
        unit_flags = rng.choice([0, 16, 16, 16, 80])
        kind, defense, action = rng.randrange(4), rng.randrange(400), rng.choice([1, 7, 8, 9, 10])
        dx, dz = [rng.randint(-6000, 6000) for _ in range(2)]
        if i % 17 == 0:
            dx, dz = radius+size, 0
        hp = rng.choice([0, 1, 120, 450, 500])
        attack_stage, defense_stage = rng.randint(-2, 2), rng.randint(-2, 2)
        reject = rng.choice([-1, -1, -1, -1, 0, 1])
        arm.mem_write(team+789, pack("<b", defense_stage))
        arm.mem_write(team+888+788, pack("<b", attack_stage))
        arm.mem_write(team+860, bytes(4))
        arm.mem_write(actor+48, pack("<H4xHH4xH2xH", 1, affinity, effect, flags, pending))
        arm.mem_write(actor+132, bytes(8))
        arm.mem_write(actor+232, pack("<hHi4xi", power, recovery, scale, radius))
        arm.mem_write(actor+756, bytes(4))
        arm.mem_write(actor_info+148, pack("<I", reaction))
        arm.mem_write(unit+88, pack("<H2xHH2xHh2xH4xH", kind, target, 500, defense, hp, 0, unit_flags))
        arm.mem_write(unit+120, pack("<H6xhh", action, 3, 7))
        arm.mem_write(unit+180, pack("<i", size))
        arm.mem_write(unit+208, pack("<ii", dx, dz))
        raw = call(0x020A1C98, CTX, actor, unit)
        call(0x020A18F4, CTX)
        data = (c.c_int*21)(effect, flags, power, recovery, scale, affinity, radius, reaction,
                             pending, unit_flags, kind, target, defense, action, size, dx, dz,
                             hp, attack_stage, defense_stage, reject)
        native.contactTest(data)
        expected = [raw, read(arm, unit+100, "h"), read(arm, team+860), read(arm, actor+66, "H"),
                    0 if read(arm, actor+756) == unit else -1, read(arm, unit+128, "H"),
                    read(arm, unit+130, "H"), amount, trace]
        assert data[:9] == expected, (i, data[:9], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 4,096 affinity, damage, recovery and contact callback cases")


def compare_reactions(arm, call, native):
    unit, actor, info = FIELD, FIELD+1132, FIELD+2048
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(actor, pack("<I", info))
    arm.mem_write(unit+12, pack("<I", 123))
    arm.mem_write(unit+104, bytes(2))
    rng = Random(0x9E458)
    for i in range(1536):
        handler = i % 2
        state, flags = rng.randrange(4), rng.choice([0, 16, 64])
        action, pending = rng.choice([0, 7, 8, 10, 11]), rng.choice([0, 0x201, 0xF03, 0x1000])
        effect, impact, hp = rng.choice([0, 1, 1, 1, 2]), rng.randrange(4), rng.randrange(2)
        arm.mem_write(SAVE+0xCE8, bytes(4))
        arm.mem_write(unit+100, pack("<h", hp))
        arm.mem_write(unit+108, pack("<HH6xHH", state, flags, pending, action))
        arm.mem_write(actor+56, pack("<H", effect))
        arm.mem_write(info+96, pack("<H", impact))
        call((0x0209E458, 0x0209E548)[handler], CTX, unit, actor)
        data = (c.c_int*8)(handler, state, flags, action, pending, effect, impact, hp)
        native.contactReaction(data)
        expected = [read(arm, unit+108, "H"), read(arm, unit+118, "H"), read(arm, SAVE+0xCE8)]
        assert data[:3] == expected, (i, data[:3], expected)
    print("Matched 1,536 damage reactions, guards and defeat records")


def compare_impacts(arm, call, native):
    rng = Random(0xA16D0)
    actor, info, unit, owner = FIELD, FIELD+1024, FIELD+2048, FIELD+4096
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    filters = [0xA0F28, 0xA18DC, 0xA18B4, 0xA18A0, 0xA1878, 0xA1850]
    responses = [0xA0F24, 0xA16C4, 0xA1224, 0xA1234, 0xA13B4, 0xA1548, 0xA16D0]
    arm.mem_write(actor, pack("<I", info))
    arm.mem_write(owner+208, pack("<ii", 4000, -18000))
    arm.mem_write(unit+104, bytes(2))
    for i in range(2048):
        check, response = i % 6, i % 7
        side, source = rng.randrange(2), rng.randrange(2)
        force, delay = rng.randint(-18000, 18000), rng.randint(1, 255)
        angle = rng.randint(-0x10000000, 0x10000000)
        x, z, tx, tz = [rng.randint(-200000, 200000) for _ in range(4)]
        scale, first, second = rng.randrange(8193), rng.randrange(2), rng.randrange(2)
        action, flags = rng.choice([1, 7, 8, 9, 10]), rng.choice([0, 0, 64])
        arm.mem_write(actor+48, pack("<H", side))
        arm.mem_write(actor+72, pack("<i", angle))
        arm.mem_write(actor+132, pack("<ii", x, z))
        arm.mem_write(actor+244, pack("<i", 5000))
        arm.mem_write(actor+748, pack("<I", owner if source else unit))
        arm.mem_write(info+98, pack("<H", delay))
        arm.mem_write(info+116, pack("<i", force))
        arm.mem_write(unit+110, pack("<H", flags))
        arm.mem_write(unit+120, pack("<H2xhh", action, first, second))
        arm.mem_write(unit+144, bytes(8))
        arm.mem_write(unit+192, pack("<i", scale))
        arm.mem_write(unit+208, pack("<ii", tx, tz))
        arm.mem_write(unit+256, pack("<i", 87))
        arm.mem_write(unit+280, pack("<ii", 87, 87))
        accepted = call(0x02000000+filters[check], CTX, actor, unit)
        call(0x02000000+responses[response], CTX, actor, unit)
        values = (c.c_int*16)(check+1, response+1, side, source, force, delay, x, z, angle,
                              tx, tz, scale, first, second, action, flags)
        native.impactTest(values, atan, sine)
        expected = [accepted, read(arm, actor+244), read(arm, unit+124, "h"), read(arm, unit+126, "h")]
        expected.extend(read(arm, unit+j, "i") for j in (144, 148, 280, 284, 256))
        assert values[:9] == expected, (i, values[:9], expected)
    print("Matched 2,048 actor target checks, cooldowns and knockback responses")
