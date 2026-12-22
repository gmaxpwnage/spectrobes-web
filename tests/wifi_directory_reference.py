"""Overlay 11 directory scheduler and fixed-stride result lookup, completely offline."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen, ITEM
from wifi_connection_reference import SCENE, TASK

WORK = SCENE + 0x193C
COUNT = WORK + 0x44CC
DONE, STOPPED, RESULT = 0x020F807C, 0x020F8078, 0x020F80A4


def compare_wifi_directory(rom, native):
    s = Screen(rom, 11)
    rng = Random(0x020A5AAC)
    events = []

    def service(tag, *expected):
        def stub(*args):
            assert args[:len(expected)] == expected, (tag, args, expected)
            events.append(tag)
            return accepted
        return stub

    def error(dest):
        events.append(4)
        s.write(dest, pack('<I', code))

    s.install({
        0x02011B44: service(1, TASK), 0x020B0A14: service(2, WORK+8, 0, 100),
        0x020B0A5C: service(3, COUNT), 0x020B0050: error, 0x02011C50: service(5, TASK, 0x020F3FC4),
        0x020B0A80: service(6, *([0x020F5248]*3)), 0x020B0AB4: service(7, 0x020A5CB0),
        0x02041C90: service(8), 0x020B0B0C: service(9, 0x020A8030),
    })
    entries = (0x020A5AAC, 0x020A5B0C, 0x020A5B9C, 0x020A5C00, 0x020A5C2C, 0x020A5C70, 0x020A5CC4, 0x020A5D60)
    fields = (COUNT, COUNT+4, COUNT+8, DONE, STOPPED, RESULT)
    out = (c.c_int*32)()
    for step, entry in enumerate(entries):
        for i in range(256):
            accepted, code, result = (rng.randrange(2) for _ in range(3))
            values = [rng.choice((0, 1, 99, 100, 101, 1024)), *(rng.randrange(2) for _ in range(4))]
            for at, value in zip(fields, [*values, result]):
                s.write(at, pack('<I', value))
            events.clear()
            rc = s.call(entry, TASK, SCENE)
            actual = [rc, *(s.word(at) for at in fields[:-1]), *events]
            n = native.wifiDirectory(step, (c.c_int*8)(*values, accepted, code, result), out)
            assert actual == out[:n], (step, values, actual, out[:n])

    for case in range(500):
        count = rng.randrange(101)
        records = bytearray(17600)
        for j in range(count):
            start = 176*j
            records[start:start+10] = rng.randbytes(10)
            records[start+172:start+176] = rng.randbytes(4)
        name = rng.randbytes(10)
        if count and case % 2:
            pos = 176*rng.randrange(count)
            name = bytes(records[pos:pos+10])
        name = name.ljust(201, b'\0')
        s.write(WORK+8, bytes(records))
        s.write(COUNT, pack('<I', count))
        s.write(ITEM, name)
        expected = s.call(0x020A5E7C, WORK, ITEM)
        assert expected == native.wifiDirectoryFind(count, bytes(records), name) & 0xFFFFFFFF
    print('Matched 2,048 directory steps and 500 record lookups')
