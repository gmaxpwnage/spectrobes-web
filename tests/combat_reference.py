"""Check battle clocks, outcome priority and timed results against overlay 4."""
import ctypes as c
from random import Random
from struct import pack, unpack
from unicorn.arm_const import UC_ARM_REG_R3
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_battle_view(arm, call, native):
    rng = Random(98220)
    table = bytes(arm.mem_read(0x0206F47C, 16384))
    camera = CTX + 0x11CC4
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX + 0x12140, pack("<I", FIELD))
    for i in range(1024):
        local, alive, results = i & 1, i >> 1 & 1, i >> 2 & 1
        leader = FIELD + 3396*local
        pos = [rng.randint(-500000, 500000) for _ in range(3)]
        angles = [rng.randrange(-32768, 32768) for _ in range(3)]
        distance = rng.randrange(65536, 300000)
        arm.mem_write(SAVE + 0x10CC, pack("<H", local))
        arm.mem_write(leader + 100, pack("<H", alive))
        arm.mem_write(leader + 0x118, pack("<i", 5678))
        arm.mem_write(leader + 0x170, pack("<3i", *pos))
        arm.mem_write(camera+6, pack("<3hi", *angles, distance))
        if results:
            call(0x0209825C, CTX)
        call(0x02098314, CTX)
        values = (c.c_int*14)(local, *pos, alive, *angles, distance, results)
        native.battleView(values, table)
        expected = [*unpack("<3hi", arm.mem_read(camera+6, 10)), read(arm, leader+0x118),
                    *unpack("<9i", arm.mem_read(camera+68, 36))]
        assert values[:] == expected, (i, values[:], expected)
    print("Matched 1,024 battle orbit and result camera poses")


def compare_combat(arm, call, native):
    phases = [0x96160, 0x96618, 0x9654C, 0x96480, 0x96024, 0x9670C, 0x968FC]
    def service(fn, a, b):
        if fn == 0x12064:
            return limit
        if fn == 0x37DD4:
            events[0] = b
        if fn == 0x37E00:
            events[1] = b
        if fn == 0x9F410:
            events[2] = b
        if fn == 0x1DDEC:
            events[3] = arm.reg_read(UC_ARM_REG_R3)
        if fn == 0x1CFF4:
            events[4] += arm.reg_read(UC_ARM_REG_R3)

    handles = hooks(arm, (0x12064, 0x37DD4, 0x37E00, 0x9F410, 0x1DDEC, 0x1CFF4), service)
    state = SAVE + 0x10A8
    frame = CTX + 0x11C84
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX + 0x12140, pack("<I", FIELD))
    rng = Random(96160)
    for i in range(3600):
        phase = 0 if i < 2400 else 1 + i % 5
        ticks = rng.choice([0, 14, 19, 29, 30, 119])
        result, cue = rng.choice([(3, 1), (4, 2)])
        mode, linked, local = i % 4, i // 4 % 2, i // 8 % 2
        combo = int(i % 13 == 0)
        limit = rng.choice([5, 99])
        hp = [rng.choice([0, 0, 27]) for _ in range(6)]
        status = [int(rng.randrange(8) == 0) for _ in range(2)]
        variants = [rng.randrange(5), rng.randrange(5)]
        clocks = []
        for _ in range(2):
            clocks.extend([rng.randrange(30), rng.choice([0, 1, 3, 98, 99]),
                           rng.choice([0, 0, 59]), rng.choice([0, 0, 1, 99])])
        arm.mem_write(state, bytes(64))
        arm.mem_write(state+2, pack("<H", mode))
        arm.mem_write(state+28, pack("<I", linked))
        arm.mem_write(state+36, pack("<HH8B", local, 1-local, *clocks))
        arm.mem_write(state+54, pack("<H", combo))
        arm.mem_write(frame, pack("<4i", cue, ticks, 3, result))
        arm.mem_write(CTX+0x6E0, pack("<I", 0x02000000 + phases[phase]))
        for j in range(2):
            team = SAVE + 2448 + j*888
            arm.mem_write(team+818, pack("<H", variants[j]))
            arm.mem_write(team+870, pack("<H", status[j]))
            for k in range(3):
                arm.mem_write(FIELD + (j*3+k)*1132 + 100, pack("<H", hp[j*3+k]))
            arm.mem_write(FIELD + j*3*1132 + 116, bytes(2))
        events = [-1, 0, 0, 0, 0]
        probe = (c.c_int * 28)(phase, ticks, 3, result, cue, mode, linked, local, combo,
                               limit, *hp, *status, *variants, *clocks)
        call(0x02000000 + phases[phase], CTX)
        native.combatTest(probe)
        expected = [phases.index(read(arm, CTX+0x6E0) & 0xffffff),
                    *[read(arm, frame+k) for k in (4, 8, 12, 0)],
                    read(arm, state+60, "H"), read(arm, state+62, "H"),
                    *[read(arm, FIELD+100+j*3396, "H") for j in range(2)],
                    *arm.mem_read(state+40, 8),
                    *[read(arm, FIELD+116+j*3396, "H") for j in range(2)], *events]
        assert probe[:24] == expected, (i, hp, clocks, probe[:24], expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 3,600 battle clock, knockout, combo and result updates")
