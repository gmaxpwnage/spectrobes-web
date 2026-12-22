"""How the two Spectrobes of a chamber walk, look for minerals and show feelings."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0

BEHAVIORS, ACTORS, COLLIDERS, SLOTS, POINTS, RECORD, RULES = (0x02140000+0x400*i for i in range(7))
COLLIDER_POINTER, SLOT_POINTER, SEED, MIX = 0x020BA3E0, 0x020BA3E4, 0x02075070, 0x02075074
ENTER, EXPRESS, UPDATE, TEST_FLAG = 0x0209A5B8, 0x0209A45C, 0x0209A4A8, 0x02017344
ARCTANGENT, SIN_COS = 0x02073580, 0x0206F47C


def compare_walkers(arm, call, native):
    rng = Random(0x3A1C)
    allowed = 0

    def stub(uc, pc, size, user):
        assert uc.reg_read(UC_ARM_REG_R0) == 318
        uc.reg_write(UC_ARM_REG_R0, allowed)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, stub, begin=TEST_FLAG, end=TEST_FLAG)
    arm.ctl_flush_tb()
    pointers = bytes(arm.mem_read(COLLIDER_POINTER, 8))
    arm.mem_write(COLLIDER_POINTER, pack('<2I', COLLIDERS, SLOTS))
    arctangent, sin_cos = bytes(arm.mem_read(ARCTANGENT, 258)), bytes(arm.mem_read(SIN_COS, 16384))
    native.walkersCreate.restype = c.c_void_p
    native.walkersCreate.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_void_p, c.c_void_p]
    native.walkersDestroy.argtypes = [c.c_void_p]
    native.walkersPlate.argtypes = [c.c_void_p]+[c.c_int]*5
    native.walkersExpress.argtypes = [c.c_void_p]+[c.c_int]*3
    native.walkersEnd.argtypes = [c.c_void_p, c.c_int]
    native.walkersUpdate.argtypes = [c.c_void_p]+[c.c_int]*4
    native.walkersRead.argtypes = [c.c_void_p, c.c_void_p]
    meals = frames = evasions = feelings = 0

    for case in range(160):
        arm.mem_write(BEHAVIORS, bytes(0x1C00))
        seed, mix, allowed = rng.randrange(0x10000), rng.randrange(0x10000), rng.randrange(2)
        arm.mem_write(SEED, pack('<H', seed)), arm.mem_write(MIX, pack('<H', mix))
        alone = rng.random() < 0.15
        arm.mem_write(COLLIDERS, pack('<H', 7))
        # The slots point at the position itself, the colliders at the object around it.
        arm.mem_write(SLOTS, pack('<5I', *(POINTS+0x80*i+0x40 for i in range(5)))+b'\xFF'*5+bytes(11)+b'\x80'*5)
        for i in range(5):
            arm.mem_write(POINTS+0x80*i+0x40, pack('<3i', 0, -1, 0))
        setup, ready = [], []
        for i in range(2):
            mood, heading = rng.randrange(1, 4), rng.randrange(0x10000)
            radius = rng.choice((0x40, rng.randrange(0x1000, 0x9000), rng.randrange(0x1000, 0x9000)))
            x, z = rng.choice((0, rng.randrange(-0x4000, 0x4000))), rng.choice((0, rng.randrange(-0x4000, 0x4000)))
            setup += [mood, x, z, radius]
            actor, record = ACTORS+0x80*i, RECORD+0x80*i
            arm.mem_write(actor+12, pack('<H', heading)), arm.mem_write(actor+0x40, pack('<3i', x, 0, z))
            species, seconds = rng.choice((5, 105, 205)), rng.choice((0, 50, 50, 50))
            arm.mem_write(record, pack('<H', species)), arm.mem_write(record+20, pack('<I', seconds))
            ready.append((not seconds and species < 200, species < 100))
            if i == 0 or not alone:
                arm.mem_write(COLLIDERS+4+4*i, pack('<I', 1)), arm.mem_write(COLLIDERS+0x24+4*i, pack('<I', actor))
                arm.mem_write(COLLIDERS+0x44+4*i, pack('<I', radius))
            enter(arm, call, BEHAVIORS+68*i, record, RULES+0x80*i, actor, i, mood)
        mine = native.walkersCreate((c.c_int*8)(*setup), seed, mix, arctangent, sin_cos)
        present = [False]*5
        loop = [rng.choice((rng.randrange(20, 60), rng.randrange(300, 700))) for _ in range(2)]
        for frame in range(1500):
            if rng.random() < 0.01:
                i = rng.randrange(5)
                taken = arm.mem_read(SLOTS+0x24+i, 1)[0] & 12
                if present[i] and (taken or rng.random() < 0.3):
                    # It has been eaten.
                    present[i] = False
                    arm.mem_write(POINTS+0x80*i+0x40, pack('<3i', 0, -1, 0))
                    arm.mem_write(COLLIDERS+0x24+4*(i+2), bytes(4)), arm.mem_write(SLOTS+0x24+i, b'\x80')
                    native.walkersPlate(mine, i, 0, 0, 0, 0)
                elif not present[i]:
                    present[i] = True
                    x, z = rng.randrange(-0x28000, 0x28000), rng.randrange(-0x28000, 0x28000)
                    near = rng.random()
                    if near < 0.3:  # Close to one of them, or just where another one is.
                        at = ACTORS+0x80*rng.randrange(2)+0x40
                        x, z = (value+rng.randrange(-0x700, 0x700) for value in unpack('<i4xi', arm.mem_read(at, 12)))
                    elif near < 0.6 and sum(present) > 1:
                        other = rng.choice([j for j in range(5) if present[j] and j != i])
                        x, z = unpack('<i4xi', arm.mem_read(POINTS+0x80*other+0x40, 12))
                    radius = rng.choice((0x40, rng.randrange(0x400, 0x2000)))
                    arm.mem_write(POINTS+0x80*i+0x40, pack('<3i', x, 0, z)), arm.mem_write(SLOTS+0x24+i, b'\0')
                    arm.mem_write(COLLIDERS+4+4*(i+2), pack('<I', 2))
                    arm.mem_write(COLLIDERS+0x24+4*(i+2), pack('<I', POINTS+0x80*i))
                    arm.mem_write(COLLIDERS+0x44+4*(i+2), pack('<I', radius))
                    native.walkersPlate(mine, i, 1, x, z, radius)
            for i in range(1 if alone else 2):
                behavior = BEHAVIORS+68*i
                if rng.random() < 0.004:
                    for _ in range(rng.randrange(1, 3)):
                        feeling, priority = rng.randrange(7), rng.choice((4, 8, 8))
                        call(EXPRESS, behavior, feeling, priority)
                        native.walkersExpress(mine, i, feeling, priority)
                if frame % loop[i] == 0:
                    flags = unpack('<H', arm.mem_read(behavior+14, 2))[0]
                    arm.mem_write(behavior+14, pack('<H', flags | 0x8000))
                    native.walkersEnd(mine, i)
                before = unpack('<H', arm.mem_read(behavior+14, 2))[0]
                call(UPDATE, behavior)
                native.walkersUpdate(mine, i, alone, ready[i][0], ready[i][1] or allowed)
                evasions += bool(~before & unpack('<H', arm.mem_read(behavior+14, 2))[0] & 64)
            expected = []
            for i in range(2):
                behavior, actor = bytes(arm.mem_read(BEHAVIORS+68*i, 68)), bytes(arm.mem_read(ACTORS+0x80*i, 0x4C))
                position, flags = unpack_from('<3i', behavior, 20), unpack_from('<H', behavior, 14)[0]
                assert position == unpack_from('<3i', actor, 0x40), (case, frame)
                busy = unpack_from('<h', behavior, 8)[0]
                expected += [*position, *unpack_from('<3i', behavior, 32), unpack_from('<H', actor, 12)[0],
                             behavior[0x30], 3 if busy > 0 else 1 if flags & 2 else 2 if flags & 1 else 0]
            for i, status in enumerate(arm.mem_read(SLOTS+0x24, 5)):
                expected.append(status & 3 if status & 4 else -1)
            expected += [unpack('<H', arm.mem_read(at, 2))[0] for at in (SEED, MIX)]
            got = (c.c_int*25)()
            native.walkersRead(mine, got)
            assert got[:] == expected, (case, frame, got[:], expected)
            frames += 1
            feelings += expected[7] != 7
        meals += sum(value >= 0 for value in expected[18:23])
        native.walkersDestroy(mine)
    arm.hook_del(hook)
    arm.mem_write(COLLIDER_POINTER, pointers)
    arm.ctl_flush_tb()
    assert meals > 50 and evasions > 50 and feelings
    print(f'Matched {frames:,} frames of two Spectrobes in a chamber with {evasions} evasions')


def enter(arm, call, behavior, record, rules, actor, side, mood):
    """0209A5B8 takes two arguments on the stack, below which `call` starts."""
    arm.mem_write(0x023FF000, pack('<2I', side, mood))
    call(ENTER, behavior, record, rules, actor)
