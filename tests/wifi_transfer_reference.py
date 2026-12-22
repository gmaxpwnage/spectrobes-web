"""Offline overlay 11 request polling and allocation bookkeeping."""
import ctypes as c
from random import Random
from struct import pack

from wifi_connection_reference import BASE, SCENE, TASK
from screen_harness import Screen

SLOTS = BASE + 0x1094
STATE, CODE = 0x020F8084, 0x020F8060


def compare_wifi_transfer(rom, native):
    s = Screen(rom, 11)
    log = []
    rng = Random(0x020A6988)
    s.write(0x020F8064, pack('<I', BASE))

    def event(n, a=0, b=0):
        log.extend((n, a, b))

    def error(code, kind):
        event(10)
        s.write(code, pack('<i', -20101))
        s.write(kind, pack('<I', 6))

    s.install({
        0x02041830: lambda: event(1) or 27, 0x02041844: lambda key: event(2, key),
        0x0201FBD0: lambda heap, size: event(3, heap, size) or 0x02301230,
        0x0201FB50: lambda heap, handle: event(4, heap, handle), 0x02041C90: lambda: event(5),
        0x02011B44: lambda: event(6), 0x020B4278: lambda: event(7),
        0x020A7BA8: lambda: event(8), 0x020A7AD8: lambda: event(9),
        0x020AFF60: error, 0x02006CDC: lambda: event(11), 0x020B5194: lambda handle: event(12, handle),
    })
    out = (c.c_int * 1600)()
    for action, pc in enumerate((0x020A6988, 0x020A6908, 0x020A6EFC, 0x020A6F64,
                                 0x020A5FE4, 0x020A5F40, 0x020A5F78)):
        for i in range(100):
            slots = (c.c_uint32 * 512)()
            for index in rng.sample(range(512), (0, 1, 10, 511, 512)[i % 5]):
                slots[index] = 0x02230000 + 4*index
            if action == 1:
                arg = (0, 0x02240000, 0x02230000 + 4*rng.randrange(512))[i % 3]
            else:
                arg = rng.randrange(65536)
            fields = [rng.randrange(2), 87, rng.randrange(2), i % 4, rng.choice((400, 500, 600)),
                      7, 13, 0x02137000, 0x02136000]
            addresses = (BASE+20, BASE+24, BASE+44, STATE, CODE, BASE+28, BASE+32, BASE+0x1008, BASE+0xFB8)
            for addr, value in zip(addresses, fields):
                s.write(addr, pack('<I', value))
            s.write(SLOTS, bytes(slots))
            log.clear()
            result = s.call(pc, arg if action < 4 else TASK, SCENE)
            v = (c.c_int * 9)(*fields)
            n = native.wifiTransfer(action, arg, v, slots, out)
            assert log == out[:n], (action, i, log[:10], out[:10])
            assert s.read(SLOTS, 2048) == bytes(slots), (action, i)
            assert [s.word(a) for a in addresses[:7]] == v[:7], (action, i, v[:7])
            if action == 0 or action >= 4:
                assert result == v[7], (action, i, result, v[7])
    print('Matched 700 offline transfer and buffer operations, including full tables')
