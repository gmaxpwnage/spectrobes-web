"""How a battle begins, overlay 4: the whole entry 020959FC in each mode, fresh and resumed, with the six battles of the developers."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

SAVE, SCENE, WORK, SIZE = 0x02210000, 0x02220000, 0x02200000, 0x2000
# What the entry sets up besides, checked elsewhere: memory, files, lists, displays and tasks
OTHERS = (0x02006E08, 0x02098104, 0x0209806C, 0x02096E74, 0x0200770C, 0x02097FA8, 0x02097AE8, 0x02097D88, 0x02097D70, 0x02097C60, 0x02097C14, 0x020978B8, 0x02097830,
          0x0209C5C0, 0x0209758C, 0x020987D8, 0x0209708C, 0x020975F4, 0x02097050, 0x02097038, 0x02010B1C)


def compare_battle_opening(rom, native, runs=1200, seed=0x020959FC):
    rng, screen, log, rule = Random(seed), Screen(rom, 4), [], [0, 0]
    screen.stubs.clear()
    screen.install({**{address: lambda *a: 0 for address in OTHERS}, 0x02007114: lambda heap, size: screen.check(size == 0x121D4) or SCENE,
                    0x0209E868: lambda a, b: log.extend((1, a, b)), 0x0209CD30: lambda: log.append(2), 0x0209CDB8: lambda: log.append(3),
                    0x020981D4: lambda scene: screen.check(scene == SCENE) or log.append(4), 0x020168A0: lambda side: log.extend((5, side)),
                    0x0209CBC8: lambda side: log.extend((6, side)), 0x0209CA58: lambda side: log.extend((7, side)),
                    0x02012064: lambda kind: screen.check(kind == 5) or rule[0], 0x02012054: lambda kind: screen.check(kind == 5) or rule[1]})
    screen.write(0x02089AF4, pack('<I', SAVE)), screen.write(0x02089BA8, pack('<I', WORK))
    events, seen = (c.c_int * 64)(), set()
    for _ in range(runs):
        save = bytearray(rng.randbytes(SIZE))
        mode, number, flags = rng.choice((0, 1, 2, 3, 3, 3, 3, 4)), rng.randrange(8), rng.choice((0, 0, 1, 2, 3))
        save[0x10A8:0x10AC], save[0x10CC:0x10D0], save[0x1679] = pack('<HH', flags, mode), pack('<HH', *rng.choice(((0, 1), (1, 0)))), 5
        rule[:] = rng.randrange(100), rng.randrange(60)
        screen.write(SAVE, bytes(save)), screen.write(WORK + 0x30, pack('<I', number))
        ours = (c.c_uint8 * SIZE).from_buffer_copy(save)
        count = native.battleBeginning(ours, number, bytes(rule), events)
        log.clear()
        screen.call(0x020959FC, 0)
        name = mode, number, flags
        assert events[:count] == log, (name, events[:count], log)
        a, b = bytes(ours), screen.read(SAVE, SIZE)
        assert a == b, (name, [(hex(i), a[i], b[i]) for i in range(SIZE) if a[i] != b[i]][:8])
        seen.add((mode, number if mode == 3 else 0, flags & 2))
    assert len(seen) == 24, len(seen)
    print(f'Matched {runs:,} openings of battles in 4 modes with 6 battles of the developers')
