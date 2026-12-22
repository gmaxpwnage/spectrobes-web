"""Resident material accessors and overlay 1's landing effect."""
import ctypes as c
from random import Random
from struct import pack, pack_into


def compare_material_fields(arm, call, native):
    rng = Random(0x0202EEBC)
    entries = (0x0202EF94, 0x0202EFC4, 0x0202EFF4, 0x0202F024, 0x0202F054, 0x0202F084,
               0x0202F0B8, 0x0202F0EC, 0x0202F120, 0x0202F154, 0x0202F184, 0x0202F1D8,
               0x0202F228, 0x0202F27C, 0x0202F2CC, 0x0202F310, 0x0202F358, 0x0202F3A0,
               0x0202EEBC, 0x0202EF04, 0x0202EF4C, 0x0202F3E8, 0x0202F458, 0x020B46BC)
    obj, base = 0x02200000, 0x02280000
    arm.mem_write(obj + 0x1800, pack('<I', base))
    for case in range(4800):
        op = case % len(entries)
        count = rng.randrange(5 if op == 23 else 0 if 18 <= op <= 22 else 1, 17)
        index = rng.randrange(2) if op in (21, 22) else rng.randrange(max(count, 1))
        value = rng.choice((0, 1, 31, 63, rng.getrandbits(32)))
        data = bytearray(rng.getrandbits(8) for _ in range(1536))
        start = 0
        if op == 23:
            start = 128
            pack_into('<H', data, 14, 32)
            pack_into('<I', data, 44, start)
        table = start + rng.choice((64, 96, 128))
        pack_into('<I', data, start + 8, table - start)
        data[start + 24] = data[table + 5] = count
        stride = rng.choice((4, 8, 12))
        pack_into('<H', data, table + 10, 32)
        pack_into('<H', data, table + 36, stride)
        for i, slot in enumerate(rng.sample(range(16), count)):
            pack_into('<I', data, table + 40 + stride * i, 256 + slot * 48)
        arm.mem_write(base, bytes(data))
        if 18 <= op <= 20:
            expected = call(entries[op], base, value)
        else:
            expected = call(entries[op], obj if op == 23 else base, index, value)
        mine = (c.c_uint8 * len(data)).from_buffer_copy(data)
        got = native.materialFieldRun(mine, len(data), op, index, value)
        assert got == (expected if op < 14 else 1), (case, op, got, expected)
        assert bytes(mine) == arm.mem_read(base, len(data)), (case, op, index, value)
    print('Matched 4,800 material operations across 23 resident routines and the landing alpha wrapper')
