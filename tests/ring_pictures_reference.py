"""Overlay 2: the models, sprites and files of the incubator's ring menus and of the changing Spectrobe."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

WORK, SAVE, SPECTROBES, FLAGS = 0x02200000, 0x02260000, 0x02240000, 0x02270000
STATE = WORK + 0x11F00
CASES = 2000


def compare_ring_pictures(rom, native, cases=CASES, seed=0x020ABD54):
    rng = Random(seed)
    screen = Screen(rom, 2, STATE)
    few = lambda *values: rng.choice(values)
    signed = lambda v: c.c_int32(v).value
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    files, bones = [], []

    def load(heap, name, table, number):
        files.append(number)
        return number

    screen.install({
        0x0201DB2C: load, 0x0201E184: load, 0x0201FB50: lambda: 0, 0x0200667C: lambda: 0, 0x020196C4: lambda: 0,
        0x0201A594: lambda owner, model, zero, file: files.append(('model', file)), 0x0201A3F0: lambda owner, at, file: files.append(('texture', file)),
        0x0201A188: lambda owner, model, at, file: files.append(('clip', file)) or screen.write(at + 8, words(FLAGS)),
        0x02019DE8: lambda model, at, bone: bones.append(signed(bone)),
        0x0201E3C4: lambda heap, name, table, number: files.append((number, screen.stack())),
        0x020125E8: lambda: 0, 0x02013D1C: lambda: 0, 0x02013C7C: lambda: 0, 0x020237B8: lambda: 0, 0x020A7A5C: lambda at, species, element: marks.append((species, element)),
        0x020AA258: lambda: 0})
    marks = []
    out = (c.c_int * 512)()
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 7268, words(1, 2)), screen.write(SAVE + 4384, words(SPECTROBES))

    # The sprites and the files
    lists = 0x11B8C, 0x11B88, 0x11B98
    placed = 0
    for which, entry in enumerate((0x020A4AF4, 0x020ACA94, 0x020A9FF8, 0x020A9EF0, 0x020A9EF0, 0x020A7C10, 0x020A7C10, 0x020A7C10)):
        screen.write(WORK + 0x13210, pack('<H', which == 4)), screen.write(SAVE + 7160, bytes([max(which - 5, 0)]))
        placed += screen.compare_placements(native.ringPlaced, which, entry, WORK, 0x4000, lists)
    for which, entry in enumerate((0x020A4F8C, 0x020AAB24, 0x020AD08C, 0x020A83F8)):
        files.clear()
        screen.call(entry, WORK)
        count = native.ringFiles(which, out)
        assert files == [tuple(out[2 * i:2 * i + 2]) for i in range(count)], (which, files)

    def models(which):
        count = native.ringModels(which, out)
        return [out[6 * i:6 * i + 6] for i in range(count)]

    def expected(sets):
        result = []
        for model, texture, *clips in sets:
            result += [model, ('model', model)] + ([texture, ('texture', texture)] if texture != -1 else [])
            result += [x for clip in clips if clip != -1 for x in (clip, ('clip', clip))]
        return sorted(map(str, result))

    names = lambda: sorted(map(str, files))
    for which, entry, times in ((0, 0x020A4DBC, (1, 1, 1, 1)), (1, 0x020ACCB4, (4, 4))):
        files.clear()
        screen.call(entry, WORK)
        assert names() == expected([m for m, n in zip(models(which), times) for _ in range(n)]), (which, files)
    for kind, entry in enumerate((0x020A8214, 0x020A8100, 0x020A7FEC)):
        shell, spark = models(2 + kind)
        files.clear()
        screen.call(entry, WORK, WORK + 0x12D48)
        assert names() == expected([shell]), files
        files.clear()
        screen.call(0x020A7DFC, WORK, WORK + 0x12EDC)
        assert names() == expected([spark] * 4) and screen.word(WORK + 0x12EDC + 40) == 64, files

    lamps = bytearray(8)
    clips = (c.c_int * 24)()
    for case in range(cases):
        # Where the models are
        rings = ((0x020A428C, 0x11F20, 0x12014, 404, 4, 76, 28, 0x11F0C), (0x020A9488, 0x11F18, 0x11FD0, 404, 3, 76, 28, 0x11F0A),
                 (0x020ABD54, 0x11F1C, 0x1200C, 632, 4, 80, 32, 0x11F0C))
        ring = rng.randrange(3)
        entry, entries, at, length, count, place, scale, front = rings[ring]
        screen.write(WORK + 0x11F00, bytes(0x20))
        places = [[rng.randrange(-1 << 16, 1 << 16) for _ in range(3)] for _ in range(count)]
        size, first = few(60, 8192, rng.randrange(1, 20000)), rng.randrange(count)
        for i in range(count):
            screen.write(WORK + entries + 60 * i + 20, words(size, size, size, *places[i]))
        screen.write(WORK + front, pack('<h', first) if ring != 1 else bytes([first]))
        if ring == 2:  # with the lamps
            if case % 7 == 0:
                native.ringChoose(rng.randrange(4), rng.randrange(4), (state := (c.c_uint8 * 8)()))
                screen.call(0x020AC6E4, WORK, state[0], state[1])
                assert screen.read(WORK + 0x133CC, 6) == bytes(state[:6])
                lamps[:6] = state[:6]
            lamps[6:8] = bytes([rng.randrange(2), rng.randrange(2)])
            for i in range(4):
                clips[3 * i:3 * i + 3] = [rng.randrange(2), few(0, 1000, 1024, 1025, 20000), few(1024, -1024)]
                clips[12 + 3 * i:15 + 3 * i] = [rng.randrange(2), 0, few(0, 1024)]
                record = WORK + 0x1200C + 632 * i
                screen.write(record + 292, words(FLAGS + 16 * i)), screen.write(FLAGS + 16 * i, words(clips[3 * i + 1]))
                screen.write(record + 300, words(clips[3 * i])), screen.write(record + 308, words(clips[3 * i + 2]))
                screen.write(record + 412, words(clips[12 + 3 * i])), screen.write(record + 420, words(clips[14 + 3 * i]))
            screen.write(WORK + 0x133CC, bytes(lamps))
        screen.call(entry, WORK)
        for i in range(count):
            native.ringShown(ring, (c.c_int * 3)(*places[i]), i == first, size, out)
            record = WORK + at + length * i
            theirs = list(unpack('<3i', screen.read(record + place, 12))) + [signed(screen.word(record + scale))]
            assert theirs == out[:4], (ring, i, places[i], size, theirs, out[:4])
            if ring == 2:
                record = WORK + 0x129EC + length * i
                assert list(unpack('<3i', screen.read(record + place, 12))) + [signed(screen.word(record + scale))] == out[4:8]
        if ring == 2:
            mine = (c.c_uint8 * 8).from_buffer_copy(lamps)
            native.ringLamps(mine, clips)
            assert screen.read(WORK + 0x133CC, 8) == bytes(mine), (lamps, bytes(mine), screen.read(WORK + 0x133CC, 8))
            for i in range(4):
                record = WORK + 0x1200C + 632 * i
                assert [screen.word(record + 300) & 1, screen.word(FLAGS + 16 * i), signed(screen.word(record + 308))] == clips[3 * i:3 * i + 3], (i, lamps)
                assert [screen.word(record + 412) & 1, signed(screen.word(record + 420))] == [clips[12 + 3 * i], clips[14 + 3 * i]]
            lamps[:] = bytes(mine)

        # The parts
        owned = [rng.randrange(2) for _ in range(256)]
        present, side = rng.randrange(5) > 0, rng.randrange(2)
        species, color, element = few(rng.randrange(101, 123), rng.randrange(201, 223)), rng.randrange(256), rng.randrange(1, 4)
        panel = WORK + 0x11BAC
        screen.write(panel + 344, words(side + 1 if present else 0))
        screen.write(panel + 60 + 64 * side, pack('<H', species)), screen.write(panel + 76 + 64 * side, bytes([color, 0, element << 1]))
        screen.write(SAVE + 5240, bytes(owned)), screen.write(WORK + 0x13210, bytes(2))
        files.clear(), bones.clear()
        screen.call(0x020AA0D4, WORK)
        native.ringWearer(species if present else 0, out)
        who, look = out[0], color % 3 if present else 2
        if present:
            assert screen.read(WORK + 0x13208, 4) == bytes([side, species, color % 3, element])
        else:
            assert list(screen.read(WORK + 0x13208, 4)) == [0, out[0], out[1], out[2]]
        numbers = out[3:6]
        assert list(unpack('<3H', screen.read(WORK + 0x13214, 6))) == numbers
        have = [owned[n - 1] for n in numbers]
        assert list(screen.read(WORK + 0x1321C, 3)) == have and screen.half(WORK + 0x13210) == sum(have)
        row = screen.word(0x020837F4 + 4 * (who - (79 if who < 201 else 157)))
        sets, wanted = [], []
        for on_ring in (0, 1):
            for i in range(3):
                if native.ringPart(row, i, look, on_ring, screen.ram, out) and (not on_ring or have[i]):
                    sets.append([out[0], out[1], out[2], -1])
                    wanted.append(out[3])
        body = [n for n in files]
        for model in expected(sets):
            assert model in map(str, body), (who, model, files)
        assert bones[-len(wanted):] == wanted, (who, bones, wanted)

        # The change
        kind, value = rng.randrange(3), rng.randrange(4)
        form = (c.c_uint8 * 3)(few(rng.randrange(1, 23), rng.randrange(101, 123)), rng.randrange(3), rng.randrange(4))
        screen.write(SAVE + 7160, bytes([kind, value]))
        screen.write(panel + 60 + 64 * side, pack('<H', form[0])), screen.write(panel + 76 + 64 * side, bytes([form[1] + 3 * rng.randrange(20), 0, form[2] << 1]))
        screen.write(panel + 332, pack('<2h', 7, 7))
        marks.clear()
        screen.call(0x020A7814, WORK)
        native.ringChange(kind, present, form, value, out)
        assert list(screen.read(WORK + 0x13D30 + 5, 3) + screen.read(WORK + 0x13D38 + 5, 3)) == out[:6], (kind, list(form), out[:6])
        assert marks[-1] == (out[0], out[2]) and signed(screen.word(WORK + 0x13D44)) == SPECTROBES + 64 * (7 if present else 0)
    print(f'Matched {placed} sprites and lines of the ring menus, their files, and {cases:,} rings, sets of parts and changes')
