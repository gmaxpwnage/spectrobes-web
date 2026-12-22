"""Resident code 02010EA0 to 02011210: the touch screen as the scenes read it."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

STATE, OUT = 0x02075100, 0x02230000


def compare_touch_input(rom, native, runs=60, frames=250, seed=0x02011080):
    rng, screen = Random(seed), Screen(rom, 1)
    sample = bytearray(8)
    available = [1]
    screen.install({
        0x0204835C: lambda: None, 0x020482B0: lambda to: available[0], 0x02047D7C: lambda a, b: None, 0x020479B4: lambda a: None,
        0x020479A0: lambda a: 0, 0x02048168: lambda at: None, 0x020480C8: lambda: 0, 0x02047FF0: lambda to: screen.write(to, bytes(sample)),
    })
    pens = taps = 0
    for run in range(runs):
        available[0] = int(run % 10 != 9)
        screen.call(0x02011210)
        state = (c.c_int32 * 15)(*unpack('<15i', screen.read(STATE, 60)))
        if available[0]:
            assert list(state) == [1, 0, 0, 255, 191, 0, 0, 0, 14, -1, 0, -128, -128, -128, -128]
        if run % 3 == 2:  # other borders and another time for taps
            state[1:5] = [rng.randrange(-40, 60), rng.randrange(-40, 60), rng.randrange(100, 300), rng.randrange(100, 250)]
            screen.write(STATE, bytes(state))
            screen.call(0x02010EA0, tap := rng.randrange(1, 40))
            state[8] = tap - 1
        touched, x, y = 0, 0, 0
        for frame in range(frames):
            if rng.random() < .2:
                touched = rng.choice((0, 1, 1)) if rng.random() < .97 else 2
            x, y = (rng.randrange(256), rng.randrange(256)) if rng.random() < .1 else ((x + rng.randrange(-9, 10)) & 255, (y + rng.randrange(-9, 10)) & 255)
            sample[:] = pack('<4H', x, y, touched, rng.choice((0, 0, 0, 0, 1, 2, 3, 4)))
            screen.call(0x02011080)
            answers = (c.c_int32 * 7)()
            native.touchInputUpdate(state, (c.c_uint16 * 4)(*unpack('<4H', sample)), answers)
            assert screen.read(STATE, 60) == bytes(state), (run, frame, unpack('<15i', screen.read(STATE, 60)), list(state))
            theirs = [screen.call(at) for at in (0x02011058, 0x0201101C, 0x02010FE0)]
            for at in (0x02010F74, 0x02010EB4):
                screen.call(at, OUT)
                theirs += unpack('<2i', screen.read(OUT, 8))
            assert theirs == list(answers), (run, frame, theirs, list(answers))
            pens += answers[1]
            taps += state[10] > 1
    assert pens > 300 and taps > 100
    print(f'Touch input: {runs * frames:,} frames with {pens:,} touches match')
