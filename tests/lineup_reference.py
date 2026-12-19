"""Trace party, equipment, support stages and enemy construction from save data."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack, unpack_from
from unicorn.arm_const import UC_ARM_REG_R3, UC_ARM_REG_SP
from scene_reference import SAVE, hooks, read
from script_reference import CTX


def install_catalog(arm, main, localized):
    tables = {0x7C5: (0x02200000, 64), 0x7CB: (0x02210000, 80), 0x7D2: (0x02220000, 80)}
    ids = {}
    for file, (base, size) in tables.items():
        start, end = unpack_from("<II", main, 0x5F8B8+4*file)
        arm.mem_write(base, localized[start:end])
        ids[file] = [unpack_from("<H", localized, offset)[0] for offset in range(start, end, size)]

    def resource(fn, a, b):
        if fn == 0x981D4:
            return 0
        base, size = tables[arm.reg_read(UC_ARM_REG_R3)]
        row, stride, count = unpack("<3I", arm.mem_read(arm.reg_read(UC_ARM_REG_SP), 12))
        assert size == stride and count == 1
        return base + size*row

    return hooks(arm, (0x22A54, 0x981D4), resource), ids


def compare_lineups(arm, call, native, rom):
    main = bytes(rom.loadArm9().sections[0].data)
    localized = bytes(rom.getFileByName("PackData/_out_US.pck"))
    handles, ids = install_catalog(arm, main, localized)
    rng = Random(0x168A0)
    native.fieldLineup.restype = c.c_bool
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    out = (c.c_int*525)()

    def inspect(data):
        return native.fieldLineup(main, len(main), localized, len(localized), data, len(data), out)

    assert not inspect(bytes(0x15FF))
    for i in range(256):
        local = i % 2
        data = bytearray(0x1600)
        pack_into("<HH", data, 0x10CC, local, 1-local)
        pack_into("<HH", data, 0x109C, i % 25, i % 5)
        pack_into("<HH", data, 0x15FC, 777, 1200)
        gear = [rng.randint(1, 10), rng.randint(11, 20), rng.randint(21, 30),
                rng.choice([0, 34, 39, 40]), rng.choice([0, 55, 62]), rng.choice([0, 67, 75])]
        data[0x1574:0x157A] = bytes(gear)
        for slot in range(7):
            enemy = ids[0x7C5][(i+slot) % 67] if slot < 2 or rng.randrange(2) else 0
            pack_into("<H", data, 0x1080 + slot*4, enemy)
            if slot < 6 and (slot < 2 or rng.randrange(3)):
                species = ids[0x7D2][(i+slot) % 69]
                pos = 0x1164 + slot*64
                data[pos:pos+64] = rng.randbytes(64)
                pack_into("<3H", data, pos, species, 500, 600)
        for resume in (False, True):
            if resume:
                data = bytearray(arm.mem_read(SAVE, len(data)))
                pack_into("<H", data, 0x10A8, 2)
                for side in range(2):
                    team = 2448 + 888*side
                    pack_into("<H", data, team+48, 99)
                    pack_into("<iii", data, team+100, 123, -456, 789)
                data[2448 + 888*local + 63] = 0
            arm.mem_write(SAVE, bytes(data))
            call(0x0209CD30 if resume else 0x0209CDB8)
            call(0x020A36D4 if resume else 0x020A3708, CTX)
            expected = [local, read(arm, SAVE+0x10B2, "H")]
            for side in range(2):
                team = SAVE + 2448 + 888*side
                expected.extend([read(arm, team+784, "H"), *unpack("<4b", arm.mem_read(team+788, 4))])
                for slot in range(7):
                    unit = team + slot*112
                    expected.append(unit)
                    expected.extend(unpack("<HH4bHHhHhHHH6xBB16H3i", arm.mem_read(unit+36, 76)))
            leader = SAVE + 2448 + 888*local
            expected.extend(arm.mem_read(leader+60, 6))
            for offset, field in [(12, 60), (16, 68), (24, 76)]:
                pointer = read(arm, leader+offset)
                expected.append(0 if not pointer else read(arm, pointer+field, "h") if offset != 24
                                else read(arm, pointer+field) >> 20 & 15)
            assert inspect(bytes(data)), (i, resume)
            assert out[:] == expected, (i, resume, len(expected),
                [(j, a, b) for j, (a, b) in enumerate(zip(out, expected)) if a != b][:10])
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 256 fresh and 256 resumed battle lineups with the US gameplay tables")
