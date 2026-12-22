"""Overlay 3: the backgrounds of the shops and the picture book, the wares that turn, and the models of the viewer."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

WORK, SAVE, ITEMS, LAYER = 0x02200000, 0x02260000, 0x02240000, 0x02270000
MODEL = WORK + 0x13E5C


def compare_shop_rooms(rom, native, cases=1500, seed=0x02096520):
    rng = Random(seed)
    screen = Screen(rom, 3, WORK)
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    log, bones = [], []

    def load(heap, name, table, number):
        file = 0x02280000 + 16 * number  # the header that 020AD364 reads the size from
        screen.write(file, words(0x4000))
        return file

    number = lambda file: (file - 0x02280000) // 16
    screen.install({
        0x0201E3C4: lambda heap, name, table, n: log.append((n, screen.stack())), 0x0201E294: lambda heap, name, table, n: log.append((n, screen.stack())),
        0x02022638: lambda: 0, 0x02022270: lambda: 0, 0x020220F0: lambda: 0, 0x020223B0: lambda: 0,
        0x0201DB2C: load, 0x0201E184: load, 0x0201FB50: lambda: 0, 0x0200770C: lambda: 0, 0x0200667C: lambda: 0, 0x020196C4: lambda: 0,
        0x02007114: lambda: 0x02290000, 0x02006E08: lambda: 0, 0x020069E4: lambda to, file: screen.write(to, screen.read(file, 4)) or unpacked.append(number(file)),
        0x0202F4C8: lambda: 0,
        0x0201A594: lambda owner, model, zero, file: log.append(('model', number(file) if file < 0x02290000 else unpacked[-1])),
        0x0201A3F0: lambda owner, at, file: log.append(('texture', number(file))),
        0x0201A188: lambda owner, model, at, file: log.append(('clip', number(file), signed(screen.stack()))),
        0x02019DE8: lambda model, at, bone: bones.append(signed(bone)),
        0x02019B7C: lambda: 0, 0x0202E934: lambda: 0, 0x0203C060: lambda: 0, 0x0203BED0: lambda: 0, 0x02017E0C: lambda: 0, 0x02019568: lambda: 0,
        0x0201A144: lambda: 0, 0x0201A2E0: lambda: 0, 0x0201A288: lambda: 0})
    unpacked = []
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 7268, words(1, 2))
    out = (c.c_int * 64)()
    files = 0
    for room, entry in enumerate((0x02099B68, 0x0209B920, 0x0209E0A8, 0x020A1108, 0x020A40E4, 0x020AAC60, 0x020AAA60)):
        log.clear()
        screen.call(entry, WORK)
        count = native.shopRoomFiles(room, out)
        assert log == [tuple(out[2 * i:2 * i + 2]) for i in range(count)], (room, log)
        assert [screen.half(0x02089C60), screen.half(0x02089C62)] == out[2 * count:2 * count + 2]
        files += count

    for stage in range(3):
        log.clear()
        native.shopRoomStage(stage, out)
        screen.write(WORK, bytes(1200)), screen.write(WORK + 1188, bytes([stage]))
        screen.call(0x020AD364, LAYER, WORK)
        expected = []
        for i in range(3):
            if out[5 * i]:
                expected += [('model', out[5 * i])] + [('clip', clip) for clip in out[5 * i + 1:5 * i + 5] if clip]
                assert [signed(screen.word(WORK + 396 * i + 84)), signed(screen.word(WORK + 396 * i + 88))] == out[16:18]
        assert [entry[:2] for entry in log] == expected and signed(screen.word(WORK + 1192)) == out[15], (stage, log, out[:18])

    def shown():
        kinds = dict((entry[0], entry[1]) for entry in log)
        return [kinds['model'], kinds['texture'], kinds.get('clip', -1)]

    screen.write(0x02089CF0 + 560, words(LAYER))
    for case in range(cases):
        # The wares that turn
        what, look = rng.randrange(4), rng.randrange(3)
        n = [rng.randrange(1, 65), rng.randrange(1, 77), 0, rng.randrange(41)][what]
        screen.write(MODEL, bytes(400)), screen.write(MODEL + 308, pack('<H', n))
        log.clear()
        angles = [rng.randrange(65536) for _ in range(3)]
        screen.write(MODEL + 310, pack('<3H', *angles)), screen.write(MODEL + 316, words(-50, 777))
        if what == 0:
            screen.call(0x02096458, LAYER, MODEL)
            native.shopRoomModel(0, n, 0, screen.ram, out)
        elif what == 1:
            screen.call(0x020966D4, LAYER, MODEL)
            native.shopRoomModel(1, screen.half(0x0206F11C + 2 * n), 0, screen.ram, out)
        else:
            other = MODEL + 0x400
            if n:
                screen.write(ITEMS + 80 * (n - 1) + 76, words(rng.getrandbits(32) & ~0xC0000 | look << 18))
            if what == 2:
                screen.write(MODEL + 0x800 + 308, bytes(2)), screen.write(other + 308, bytes(2))
                screen.call(0x02096624, LAYER, MODEL, other, MODEL + 0x800, ITEMS)
                del log[3:]
            else:
                screen.call(0x02096520, LAYER, MODEL, other, ITEMS)
            native.shopRoomModel(what, n, look, screen.ram, out)
        assert shown() == out[:3], (what, n, look, log, out[:3])
        if what < 3:
            assert screen.read(MODEL + 18, 6) == pack('<3H', *angles)
            screen.call(0x0209687C, MODEL, 0, 91, 0)
            assert screen.half(MODEL + 20) == (angles[1] + 91) % 65536

        # The frames of the minerals
        scroll, palettes = rng.randrange(0, 2600), bytes(rng.randrange(16) for _ in range(20))
        screen.write(WORK + 0x13E24, pack('<h', scroll))
        for i, palette in enumerate(palettes):
            screen.write(WORK + 0x13FA0 + 4 * i, bytes([0, 0, palette, 0]))
        old = rng.randbytes(2048)
        screen.write(LAYER, old)
        mine = (c.c_uint16 * 1024).from_buffer_copy(old)
        screen.call(0x020A00C0, WORK)
        native.shopRoomFrames(scroll, palettes, 0x020B1870, screen.ram, mine)
        theirs = unpack("<1024H", screen.read(LAYER, 2048))
        assert theirs == tuple(mine), (scroll, [(i // 32, i % 32, hex(a), hex(b)) for i, (a, b) in enumerate(zip(theirs, mine)) if a != b][:8])

        # The Spectrobe of the viewer
        species, color, part = rng.choice((rng.randrange(1, 23), rng.randrange(101, 123), rng.randrange(201, 223))), rng.randrange(3), rng.randrange(3)
        screen.write(WORK, bytes(0x680)), screen.write(WORK + 1624, bytes([species, color, part, 0]))
        screen.call(0x020ADA2C, 0, WORK)
        row = screen.word(WORK)
        log.clear(), bones.clear()
        screen.call(0x020AD700, LAYER, WORK)
        head = unpack('<8H', screen.read(row, 16))
        clips, joints = unpack('<4H', screen.read(row + 16, 8)), unpack('<4h', screen.read(row + 48, 8))
        assert log == [('model', head[0]), ('texture', head[1 + color])] + [('clip', clip, 1) for clip in clips if clip], (species, log, head, clips)
        assert bones == [joint for clip, joint in zip(clips, joints) if clip]
        index = species - (1 if species < 101 else 79 if species < 201 else 157)
        native.shopRoomSpectrobe(index, screen.word(0x0206F1DC + 4 * index), out)
        assert [*unpack('<3i', screen.read(WORK + 96, 12)), signed(screen.word(WORK + 1628)), screen.half(WORK + 44)] == out[:5], (species, index, out[:5], signed(screen.word(WORK + 1628)), screen.half(WORK + 44))
        log.clear(), bones.clear()
        screen.call(0x020AD540, LAYER, WORK)
        expected, joints = [], []
        for i in range(3):
            if native.shopRoomPart(row, i, color, screen.ram, out):
                expected += [('model', out[0]), ('texture', out[1])] + ([('clip', out[2], 1)] if out[2] != -1 else [])
                joints += [out[3]] if out[2] != -1 else []
        assert log == expected and bones == joints, (species, log, expected)
    print(f'Matched {files} files of the shops and the picture book, their stages, and {cases:,} wares, lists and Spectrobes')
