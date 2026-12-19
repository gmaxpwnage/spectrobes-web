"""Compare physical and published input state over consecutive frames."""
import ctypes as c
from random import Random
from struct import pack, unpack
from scene_reference import FIELD, hooks, read


def compare_input(arm, call, native):
    rng = Random(0x1D9F0)
    keypad, pen, sample = FIELD, FIELD+32, FIELD+96
    gate = read(arm, 0x0201DACC) + 24
    original = bytes(arm.mem_read(gate, 2))
    handles = hooks(arm, (0x4835C, 0x482B0, 0x48168), lambda *_: 0)
    call(0x0201DAF0, keypad, 30, 15)
    call(0x0201D8F8, pen, 30, 15)
    for h in handles:
        arm.hook_del(h)
    frames = []
    for i in range(4096):
        if i % 128 == 0:
            keys, x, y = rng.randrange(4096), rng.randrange(256), rng.randrange(192)
        if i % 128 >= 64:
            keys ^= 1 << rng.randrange(12)
            x, y = (x+rng.randint(-6, 4)) % 256, (y+rng.randint(-6, 4)) % 192
        down = i % 128 < 64 or rng.randrange(4) != 0
        frames.append((keys, x, y, down, rng.randrange(13) == 0, i % 47 < 5))
    trace = (c.c_uint16*(len(frames)*6))(*(v for frame in frames for v in frame))
    result = (c.c_uint16*(len(frames)*38))()
    native.inputTrace(trace, len(frames), result)
    for i, (keys, x, y, down, invalid, mask) in enumerate(frames):
        arm.mem_write(gate, pack("<H", mask))
        arm.mem_write(sample, pack("<4H", x, y, down, invalid))
        call(0x0201D9F0, keypad, keys)
        call(0x0201D6AC, pen, sample)
        expected = [*unpack("<10H2xB", arm.mem_read(keypad, 23)),
                    *unpack("<7H2x19H4xB", arm.mem_read(pen, 59))]
        actual = result[i*38:(i+1)*38]
        assert actual == expected, (i, frames[i], actual, expected)
    arm.mem_write(gate, original)
    print("Matched 4,096 consecutive button and stylus samples, repeats and input suppression")
