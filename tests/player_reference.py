"""Field player, input, environmental damage and event contact."""
import ctypes as c
from random import Random
from struct import pack
from unicorn.arm_const import UC_ARM_REG_R2
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_player(arm, call, native):
    rng = Random(0x9E284)
    model, shadow = CTX + 512, CTX + 768
    marks = {0x9FD64: 4, 0x17FF0: 16, 0x17FC0: 512, 0xA1140: 32, 0x9F0EC: 64}

    def service(fn, a, b):
        nonlocal effects
        if fn == 0x2752C:
            effects |= {35: 1, 24: 2, 21: 8, 22: 256}[arm.reg_read(UC_ARM_REG_R2)]
        if fn == 0x17344:
            return 1
        if fn == 0x1715C:
            return 0xfffe
        effects |= marks.get(fn, 0)

    handles = hooks(arm, [*marks, 0x2752C, 0x17344, 0x1715C], service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    arm.mem_write(FIELD+0x5F4, pack("<4i", -30000, 30000, -30000, 30000))
    base = FIELD + 0x4800
    for i in range(2400):
        effects = 0
        held = i % 16 * 16 + (i >> 4 & 1)*2
        edge = rng.choice([0, 1, 0x200, 0x400, 0x600])
        map_id = rng.choice([0xfffe, 30, 12])
        flags = rng.choice([0, 0x2400, 0x2408])
        scene = rng.choice([2, 2, 5])
        vectors = [rng.randint(-31000, 31000) for _ in range(6)]
        speed = rng.choice([0, 42, 84, 336, 337, 672, 675, 756])
        heading = rng.randrange(8)*8190
        height = rng.randint(0, 10000)
        timer = rng.choice([0, 0, 63, 9])
        flash = rng.randint(-17, 18)
        locked = int(i % 17 == 0)
        slide = rng.randrange(1, 9) if i % 4 == 0 else 0
        # Supply a valid alternate heading after the slide step.
        slide_heading = (3*8190 - (-1 if slide % 2 == 0 else 1)*slide*8190) & 65535
        if slide == 1 and heading == 7*8190:
            heading = 0
        trigger = i >> 3 & 1
        event, contact, resume = rng.choice([-1, 13, 620]), rng.choice([0, 1, 8, 9]), rng.randrange(2)
        equipment = rng.choice([0, 36, 42])
        hp = [rng.choice([0, 1, 7, 8, 20, 125, 400]) for _ in range(8)]
        slots = [rng.choice([1, 255, 3, 4]) for _ in range(7)]
        frame, pitch = i % 8, rng.randrange(90)
        automatic, reverse = int(i % 5 == 0), int(i % 10 == 0)
        x, _, z = vectors[:3]
        line = [x-9000, z+rng.randint(-4000, 4000), x+9000, z+rng.randint(-4000, 4000)]
        data = (c.c_int*47)(held, edge, map_id, flags, scene, *vectors, speed, heading, height,
                             timer, flash, locked, slide, slide_heading, trigger, event, contact,
                             resume, equipment, *hp, *slots, frame, pitch, automatic, reverse, *line)
        arm.mem_write(CTX, bytes(1024))
        arm.mem_write(CTX, pack("<II", model, shadow))
        arm.mem_write(model+24, pack("<i", height))
        arm.mem_write(model+94, pack("<HH", 1, frame))
        arm.mem_write(FIELD+0x63A, pack("<H", pitch))
        arm.mem_write(0x020D8DF0, pack("<I", 1))
        arm.mem_write(CTX+64, pack("<i", speed))
        arm.mem_write(CTX+100, pack("<6i", *vectors))
        arm.mem_write(CTX+156, pack("<H10xHxBHH", heading, locked, timer, slide, slide_heading))
        arm.mem_write(0x02084600, pack("<HH", held, edge))
        arm.mem_write(0x020847B4, pack("<I", 15))
        arm.mem_write(0x020847C8, pack("<i44xi", 16, 16))
        arm.mem_write(SAVE+4, pack("<H", map_id))
        arm.mem_write(SAVE+120, pack("<HH", flags, scene))
        arm.mem_write(SAVE+0x1577, bytes([equipment]))
        arm.mem_write(SAVE+0x15FC, pack("<H", hp[0]))
        for j in range(7):
            arm.mem_write(SAVE+0x1126+64*j, pack("<H", hp[j+1]))
        arm.mem_write(FIELD+0x646, pack("<H", trigger*32))
        arm.mem_write(FIELD+0x3418, pack("<7i", 1, line[0], 0, line[1], line[2], 0, line[3]))
        arm.mem_write(FIELD+0x3434, pack("<5i", -2896, 0, 2896, event, contact))
        arm.mem_write(FIELD+0x375C, pack("<I", 1))
        arm.mem_write(FIELD+0x37E4, bytes(12))
        arm.mem_write(base, bytes(256))
        arm.mem_write(base+40, pack("<I4xI", resume, 1))
        arm.mem_write(base+60, pack("<II", automatic, reverse))
        arm.mem_write(base+76, pack("<I", 1))
        arm.mem_write(base+144, pack("<H", 65535))
        arm.mem_write(base+170, pack("<7HbB", *slots, flash, 1))
        # The direction switch leaves its scratch vector untouched for
        # out-of-range slide angles. Specify zeroed scratch for this case.
        arm.mem_write(0x023FF000 - 24, bytes(12))
        call(0x0209E284, CTX)
        if not read(arm, FIELD+0x375C):
            effects |= 128
        expected = [read(arm, base+150, "H"), read(arm, base+32), read(arm, base+152, "H"),
                    *[read(arm, FIELD+0x37E4+4*j, "i") for j in range(3)], read(arm, CTX+64, "i"),
                    read(arm, CTX+156, "H"), read(arm, base+44), read(arm, CTX+76),
                    read(arm, CTX+162, "H"), read(arm, CTX+170, "B"), read(arm, CTX+171, "B"),
                    read(arm, base+184, "b"), read(arm, CTX+174, "H"), read(arm, base+60),
                    read(arm, base+40), read(arm, base+144, "H"), read(arm, 0x020847C8, "i"),
                    read(arm, 0x020847F8, "i"), read(arm, 0x020847B4), read(arm, base+48),
                    read(arm, model+12, "i"), read(arm, shadow+12, "i"), read(arm, shadow+16, "i"),
                    effects, read(arm, SAVE+0x15FC, "H"),
                    *[read(arm, SAVE+0x1126+64*j, "H") for j in range(7)],
                    read(arm, CTX+80, "h"), read(arm, CTX+158, "H"), read(arm, model+2, "H"),
                    read(arm, CTX+168, "H"), read(arm, base+64)]
        before = data[:]
        native.fieldPlayer(data)
        assert data[:39] == expected, (i, before, data[:39], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 2,400 field player updates, trigger contacts and party HP changes")
