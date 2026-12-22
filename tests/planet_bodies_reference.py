"""Overlay 1, 020B5728: how the planets stand when the selection opens."""
import ctypes as c
from random import Random

from screen_harness import Screen

SCREEN, SINES = 0x02230000, 0x0206F47C


def compare_planet_bodies(rom, native, cases=200, seed=0x020B5728):
    rng, screen, event = Random(seed), Screen(rom, 1), [0]
    screen.install({0x02017344: lambda number: screen.check(number == 0x269) or event[0]})
    sines = (c.c_int16 * 8192).from_buffer_copy(screen.read(SINES, 16384))
    for case in range(cases):
        event[0] = case % 2
        record = bytearray(rng.randbytes(640)) if case > 1 else bytearray(640)
        screen.write(SCREEN + 0x13C, bytes(record))
        screen.call(0x020B5728, SCREEN)
        mine = (c.c_uint8 * 640)(*record)
        native.planetBodiesArrange(mine, SCREEN + 0x13C, sines, event[0])
        theirs = screen.read(SCREEN + 0x13C, 640)
        assert theirs == bytes(mine), (case, [(i // 64, hex(i % 64)) for i in range(640) if theirs[i] != mine[i]])
    print(f'Planet bodies: {cases} arrangements match')
