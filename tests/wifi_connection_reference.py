"""ASUE overlay 11 connection steps. Every external network service is a local stub."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

SCENE, TASK = 0x02200000, 0x02210000
BASE = SCENE + 0xA8
FIELDS = (0x10, 0x14, 0x18, 0x24, 0x28, 0x2C, 0x744, 0x748)
STEPS = (0x020A6B64, 0x020A6B90, 0x020A6BD0, 0x020A6BEC, 0x020A6CA4, 0x020A6CE0,
         0x020A6D1C, 0x020A6D50, 0x020A6DC4, 0x020A6E0C, 0x020A6EBC, 0x020A6ED4)


def compare_wifi_connection(rom, native):
    s = Screen(rom, 11)
    rng = Random(0x020A6B64)
    calls = []

    def error_code(to):
        nonlocal reads
        calls.append(5)
        s.write(to, pack('<i', inputs[1+reads]))
        reads += 1

    def error(code, kind):
        calls.append(11)
        s.write(code, pack('<i', inputs[1]))
        s.write(kind, pack('<i', inputs[4]))

    def clear(zero, to, size):
        assert (zero, to, size) == (0, BASE + 64, 1792)
        calls.append(16)

    def checked(tag, *args):
        def check(*actual):
            assert actual[:len(args)] == args
            calls.append(tag)
        return check

    s.install({
        0x02011B44: checked(1, TASK), 0x020AFF38: checked(2),
        0x020B06D4: lambda: calls.append(3) or inputs[0], 0x020B06C8: checked(4),
        0x020B0050: error_code, 0x020B07E4: checked(6),
        0x020B02B0: lambda: calls.append(7) or inputs[3], 0x020B014C: checked(8),
        0x020B0458: checked(9), 0x020B04EC: lambda: calls.append(10) or inputs[3],
        0x020AFF60: error, 0x02041C90: checked(12), 0x020B0650: checked(13, BASE),
        0x020B05EC: checked(14, 2), 0x020B053C: checked(15), 0x02042598: clear,
        0x020AB4FC: lambda: calls.append(17) or inputs[0],
        0x020B00D8: checked(18, 0x02096178, 0x02096140),
    })
    out = (c.c_int * 32)()
    for step, pc in enumerate(STEPS):
        for _ in range(500):
            calls.clear()
            reads = 0
            inputs = [rng.randrange(7), rng.choice((0, -1, 4)), rng.randrange(2), rng.randrange(2), rng.randrange(8)]
            fields = [rng.randrange(2) for _ in FIELDS]
            for offset, value in zip(FIELDS, fields):
                s.write(BASE + offset, pack('<I', value))
            result = s.call(pc, SCENE if step == 11 else TASK, SCENE)
            if step == 11:
                assert s.word(0x020F8064) == BASE
            actual = [result, *(s.word(BASE + offset) for offset in FIELDS), *calls]
            n = native.wifiStep(step, (c.c_int*13)(*inputs, *fields), out)
            assert actual == out[:n], (hex(pc), inputs, fields, actual, out[:n])

    seen = set()
    for i in range(100000):
        code = i if i % 2 else -i
        mode = rng.randrange(-1, 5)
        value = s.call(0x020A6F9C, code, mode)
        assert value == native.wifiMessage(code, mode), (code, mode, value)
        seen.add(value)
    assert seen == set(range(13))
    print('Matched 6,000 offline connection steps and 100,000 error codes across 13 messages')
