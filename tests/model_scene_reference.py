"""Resident code 02017380 to 0201A848: the lists of a scene's models, its first lights and values, and the drawing."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

SCENE, NODES, MODELS, SINES = 0x02230000, 0x02240000, 0x02250000, 0x0206F47C
ROTATION, BASE = 0x0208D02C, 0x0208CF70


def compare_model_scene(rom, native, lists=60, frames=400, seed=0x0201A7DC):
    rng, screen, log, spaces, attributes, colors = Random(seed), Screen(rom, 6), [], iter([]), [], []

    def words(at, count):
        return unpack(f'<{count}i', screen.read(at, 4 * count))

    def direct(command, at, count):
        log.extend((command, *words(at, count)))

    scale, moved = [], []
    screen.install({
        0x02018D7C: lambda *a: 1, 0x02018D44: lambda heap, size, tag: next(spaces), 0x02019590: lambda at: 0,
        0x0202B864: lambda *a: 0, 0x0202B878: lambda *a: 0, 0x020394E4: lambda *a: 0,
        0x0202B7F0: lambda *a: attributes.extend((*a[:4], screen.stack(0), screen.stack(1))),
        0x0202B840: lambda *a: colors.extend(a[:3]), 0x0202B81C: lambda *a: colors.extend(a[:3]),
        0x0202E748: direct, 0x0202B8B0: lambda at: scale.__setitem__(slice(None), words(at, 3)),
        0x0202B8D8: lambda at: moved.__setitem__(slice(None), words(at, 3)),
        0x0202B900: lambda: log.extend((1, *scale, *words(ROTATION, 9), *moved)),
        0x0202B988: lambda: log.extend((1, *scale, *words(ROTATION, 9), *moved)),
        0x0202E934: lambda: 0, 0x0202E1FC: lambda at: log.extend((2, (at - 0xA4 - MODELS) // 0xFC)),
        0x0202E534: lambda at, material, shape, send: screen.check((material, shape, send) == (0, 0, 1)) or log.extend((3, at)),
    })
    out, count = (c.c_uint32 * 64)(), c.c_int()
    changes = 0
    for number in range(lists):
        capacity = rng.randrange(1, 12)
        spaces = iter((NODES, NODES + 0x1000, NODES + 0x2000))
        screen.write(SCENE, bytes(0x140))
        attributes.clear(), colors.clear()
        screen.write(screen_stack(screen), pack('<2I', 3, 4))
        screen.call(0x0201A7DC, SCENE, 0, 0, capacity, count=4000000)
        if not number:
            lights, a, k = (c.c_int16 * 16)(), (c.c_uint32 * 6)(), (c.c_uint32 * 6)()
            native.modelSceneStart(lights, a, k)
            assert screen.read(SCENE + 0xC8, 32) == bytes(lights)
            assert attributes == list(a) and colors == list(k), (attributes, list(a), colors, list(k))
        native.modelSceneList(0, capacity, out, c.byref(count))
        for _ in range(60):
            what, value = rng.choice((1, 1, 2, 2, 3)), rng.randrange(1, 9)
            if what == 3 and not count.value:
                continue
            theirs = screen.call({1: 0x020174C8, 2: 0x0201745C, 3: 0x020173CC}[what], SCENE, value)
            assert bool(theirs) == bool(native.modelSceneList(what, value, out, c.byref(count)))
            order, at = [], unpack('<I', screen.read(SCENE + 4, 4))[0]
            while at:
                item, at = unpack('<2I', screen.read(at, 8))
                order.append(item)
            assert order == out[:count.value] and unpack('<I', screen.read(SCENE + 12, 4))[0] == count.value
            changes += 1
    sines = (c.c_int16 * 8192).from_buffer_copy(screen.read(SINES, 16384))
    mine, drawn = (c.c_int32 * 4096)(), 0
    for frame in range(frames):
        models = rng.randrange(0, 8)
        records = bytearray(rng.randbytes(0xFC * models))
        for i in range(models):
            records[0xFC * i:0xFC * i + 4] = pack('<I', rng.randrange(7))
            records[0xFC * i + 0xA8:0xFC * i + 0xAC] = pack('<I', i)
            screen.write(NODES + 8 * i, pack('<2I', MODELS + 0xFC * i, NODES + 8 * (i + 1) if i + 1 < models else 0))
        screen.write(MODELS, bytes(records) or bytes(4)), screen.write(SCENE, pack('<4I', 0, NODES if models else 0, 0, models))
        log.clear()
        screen.call(0x02019B7C, SCENE, count=4000000)
        size = native.modelSceneDraw(bytes(records), models, sines, mine)
        assert log == mine[:size], (frame, len(log), size, next((i for i, (a, b) in enumerate(zip(log, mine)) if a != b), None))
        drawn += models
    print(f'Model scene: {changes:,} changes of lists and {drawn:,} models in {frames} frames match')


def screen_stack(screen):
    return 0x023FF000
