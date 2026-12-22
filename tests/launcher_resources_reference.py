"""Overlay 10, launcher resource setup and cleanup callbacks."""
import ctypes as c
from random import Random
from struct import pack, unpack

from launcher_reference import WORK, NEXT_PIECE
from screen_harness import Screen, ITEM


def compare_launcher_resources(rom, native):
    s = Screen(rom, 10, WORK)
    s.arm.mem_map(0x04001000, 4096)
    rng = Random(0x02095EB4)
    controls = (0x04000008, 0x04001008)
    log = []
    out = (c.c_int*512)()

    def event(tag, *args):
        log.extend((tag, *args, *([0]*(5-len(args)))))

    def queue(owner, items, size, callback):
        assert (owner, items, callback) == (WORK+0x15F1C, WORK+0x15F5C, 0x020965F0)
        event(3, size)

    def load(files, a, b, name):
        assert (a, b, s.stack(), s.stack(1)) == (0, 0, 1, 0)
        event(4, files, name)
        return ITEM

    def track(owner, kind, handle):
        assert owner == WORK + 0x15F1C
        event(5, kind, handle-WORK if kind >= 3 else handle)

    def background(screen, source, layer, zero):
        assert (zero, s.stack()) == (0, 1)
        event(8, screen, source, layer)
        return 201 + screen

    def text(to, args):
        screen, zero, files, kind, a, b, xy, width, height = unpack('<7I2H', s.read(args, 32))
        assert (zero, a, b, xy) == (0, 0, 0, 0)
        assert to == WORK + (0x15B00 if screen else 0x156E4)
        event(11, screen, files, kind, width, height)

    def release(kind):
        return lambda handle: event(14, kind, handle)

    nothing = lambda: 0
    s.install({
        0x02095800: lambda: event(1), 0x0203A024: nothing, 0x0203A008: nothing,
        0x02002F2C: nothing, 0x02011210: nothing, 0x0200EF48: queue,
        0x0200AE6C: lambda: archive, 0x0200F0A4: lambda: files, 0x0200F790: load, 0x0200ED70: track,
        0x0200E030: lambda screen, source, index: event(6, screen, source, index),
        0x0200E384: lambda screen, source, index: event(7, screen, source, index, c.c_int(s.stack()).value),
        0x0200D008: background, 0x0200BD80: nothing,
        0x0200BCEC: lambda screen, bg, x, y: event(9, bg, x, c.c_int(y).value),
        0x02007200: lambda pool, data, n: event(10, n, 64),
        0x0200A934: lambda owner, pool, n: s.check(n == 64),
        0x0201131C: text, 0x02010ADC: lambda: event(12), 0x02010AAC: lambda phase: event(13, phase),
        **{at: release(i) for i, at in enumerate((0x0200AD14, 0x0200F040, 0x0200F0D8, 0x0200A8C4, 0x020112D8))},
    })
    s.write(0x020889F0, pack('<4I', 0, 1, 0, 1))
    for case in range(256):
        log.clear()
        archive, files = rng.randrange(65536), rng.randrange(65536)
        values = (c.c_int*11)(*(rng.randrange(65536) for _ in range(8)), archive, files, ITEM)
        for i in range(2):
            s.arm.mem_write(controls[i], pack('<4H', *values[4*i:4*i+4]))
        base = ITEM + 0x100 + 4*rng.randrange(64)
        s.write(ITEM+8, pack('<I', base-32))
        for j in range(1, 4):
            s.write(base+8*j, pack('<I', j*4096))
        s.write(base+4096, pack('<I', rng.randrange(2**32)))
        s.call(0x02095EB4, WORK)
        assert s.read(WORK+0x116CC, 12) == pack('<3I', NEXT_PIECE, 30, 240)
        assert s.read(WORK+0x64, 100) == bytes([255])*100
        assert s.read(WORK+16, 8) == pack('<2I', files, ITEM)
        initial = log[6:]
        del log[6:]
        for i in range(2):
            registers = unpack('<4H', s.arm.mem_read(controls[i], 8))
            display = 0x02084798
            event(2, i, c.c_int(s.word(display+48*(i+1))).value, s.word(display+28+48*i), s.half(0x02084C3C + 1024*i))
            for j in range(4):
                layer = display+100+544*i+60*j
                event(registers[j], *(s.word(layer+k) for k in (28, 32, 40, 44, 52)))
        log.extend(initial)
        for event_id in range(3):
            for i in range(6):
                s.write(ITEM+72, pack('<2I', i, 42+i))
                s.call(0x020965F0, ITEM+64, event_id)
        n = native.launcherResources(values, s.ram, out)
        assert log == out[:n], (case, [(i, a, b) for i, (a, b) in enumerate(zip(log, out)) if a != b][:12])
    print('Matched 256 launcher display and resource setups and 4,608 cleanup notifications')
