"""Overlay 1: the shade the field draws straight into the geometry engine (0209A70C)."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_MEM_WRITE

MAP_OBJECT, MAP = 0x020D8DF4, 0x02200000
DRAW, SET, CAMERA, SIN_COS = 0x0209A70C, 0x0209A6E4, 0x0208CFBC, 0x0206F47C


def compare_map_shade(arm, call, native):
    rng = Random(0x209A70C)
    writes = []
    hook = arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, address, size, value, user:
                        writes.append((min(address, 0x04000400) if address < 0x04000440 else address,
                                       value & 0xFFFFFFFF)), begin=0x04000400, end=0x040006FF)
    sin_cos = (c.c_int16 * 8192)(*unpack('<8192h', arm.mem_read(SIN_COS, 16384)))
    kept_camera, kept_map = bytes(arm.mem_read(CAMERA, 48)), bytes(arm.mem_read(MAP_OBJECT, 4))
    arm.mem_write(MAP_OBJECT, pack('<I', MAP))
    out = (c.c_uint32 * 256)()
    counts = Counter()

    def coordinate():
        return rng.choice((0, rng.randrange(-4096, 4096), rng.randrange(-(1 << 20), 1 << 20),
                           rng.randrange(-(1 << 24), 1 << 24)))

    for case in range(20000):
        shown = rng.choice((1, 1, 1, 0, 2))
        source = [coordinate() for _ in range(3)]
        target = [p + coordinate() if rng.random() < 0.8 else p for p in source]
        alpha, goal = rng.randrange(32), rng.randrange(32)
        values = [shown, *source, *target, rng.choice((0, 90, 180, 359, rng.randrange(360))), alpha, goal]
        camera = [rng.randrange(-(1 << 16), 1 << 16) for _ in range(12)]
        arm.mem_write(CAMERA, pack('<12i', *camera))
        if rng.random() < 0.5:
            arm.mem_write(MAP + 0x4838, pack('<i', rng.randrange(-3, 4)))
            arm.mem_write(MAP + 0x4892, pack('<H', rng.randrange(1 << 16)))
            call(SET, shown, goal)
        else:
            arm.mem_write(MAP + 0x4838, pack('<i', shown))
            arm.mem_write(MAP + 0x4892, pack('<H', goal))
        arm.mem_write(MAP + 204, pack('<6i', *source, *target))
        arm.mem_write(MAP + 0x63A, pack('<H', values[7]))
        arm.mem_write(MAP + 0x4894, pack('<H', alpha))
        writes.clear()
        call(DRAW)
        expected = [unpack('<i', arm.mem_read(MAP + 0x4838, 4))[0], *unpack('<6i', arm.mem_read(MAP + 204, 24)),
                    *unpack('<H', arm.mem_read(MAP + 0x63A, 2)), *unpack('<2H', arm.mem_read(MAP + 0x4894, 2) +
                                                                     arm.mem_read(MAP + 0x4892, 2))]
        mine = (c.c_int * 10)(*values)
        count = native.mapShadeRun(mine, (c.c_int * 12)(*camera), sin_cos, out, 128)
        native_writes = [(out[2 * i], out[2 * i + 1]) for i in range(min(count, 128))]
        if list(mine) != expected or native_writes != writes:
            first = next((i for i, (a, b) in enumerate(zip(native_writes, writes)) if a != b), None)
            raise AssertionError((case, values, list(mine), expected, len(native_writes), len(writes), first,
                                  [(hex(a), hex(b)) for a, b in native_writes[first:first + 3]] if first is not None else None,
                                  [(hex(a), hex(b)) for a, b in writes[first:first + 3]] if first is not None else None))
        counts['drawn' if writes else 'hidden'] += 1
        counts['writes'] += len(writes)
        counts['eased'] += expected[8] != alpha
    arm.hook_del(hook)
    arm.mem_write(CAMERA, kept_camera)
    arm.mem_write(MAP_OBJECT, kept_map)
    print(f"Matched {counts['drawn'] + counts['hidden']:,} frames of the field's shade: {counts['drawn']:,} drawn "
          f"with {counts['writes']:,} writes to the geometry engine, {counts['hidden']:,} hidden, "
          f"{counts['eased']:,} with the alpha easing")
