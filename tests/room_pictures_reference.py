"""Overlay 2: the sprites, model files, signs, sounds and camera of the incubator."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import ITEM, Screen

ROOM, DATA, SAVE, OWNER = 0x02200000, 0x02250000, 0x02260000, 0x02270000
PEOPLE = ROOM + 0x3C4C
CALLBACKS = {0: 0x02098528, 1: 0x02098AD0, 2: 0x02098A10, 3: 0x02098B70, 4: 0x02098B40, 5: 0x02098E68, 6: 0x02098C3C, 7: 0x02098FB0,
             8: 0x02098E88, 9: 0x02099218, 10: 0x02099098}
CASES = 4000


def compare_room_pictures(rom, native, cases=CASES, seed=0x0209D274):
    rng = Random(seed)
    screen = Screen(rom, 2, ROOM)
    few = lambda *values: rng.choice(values)
    signed = lambda v: c.c_int32(v).value
    look_is_face = lambda look: look == 0x020B9114
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    sprites, files, bones, points, events = [], [], [], [], []

    def project(vector, x, y):
        across, down = points.pop(0)
        screen.write(x, words(across)), screen.write(y, words(down))

    def make(owner, on, x, y):
        sprites.append((owner, on, signed(x), signed(y), screen.stack(0), screen.stack(1), screen.word(ROOM + 16292), screen.half(ROOM + 16304),
                        screen.read(screen.stack(1), 1)[0] if look_is_face(screen.stack(0)) else 0))

    def load(heap, name, table, number):
        files.append(number)
        return number

    def body(owner, model, zero, file):
        files.append(('model', file))
        screen.write(model + 16, words(1000, 1000, 1000))

    def clip(owner, model, at, file):
        files.append(('clip', file))
        screen.write(at + 8, words(1))

    screen.install({
        0x0202EC4C: project, 0x0201CFF4: make, 0x0201D3D0: lambda: events.append('gone'), 0x0201DB2C: load, 0x0201E184: load, 0x0201A594: body,
        0x0201A3F0: lambda owner, texture, file: files.append(('texture', file)), 0x020196C4: lambda: 0, 0x0201A188: clip,
        0x02019DE8: lambda model, at, bone: bones.append(signed(bone)), 0x02099584: lambda: 0, 0x02099704: lambda: 0,
        0x0202752C: lambda one, zero, sound: events.append(sound), 0x0202751C: lambda: events.append(-1),
        0x0201E3C4: lambda heap, source, table, number: files.append((number, screen.stack())),
        0x0201E294: lambda heap, source, table, number: files.append((number, screen.stack())),
        0x02098088: lambda: chosen[0]})
    chosen = [1]
    out, values = (c.c_int * 256)(), (c.c_int * 4)()
    tiles = (c.c_uint16 * 20)(*unpack('<20H', screen.read(0x020B43B0, 40)))
    screen.write(0x02089AF4, words(SAVE))

    # The sprites and the way they go. Each runs on for a while from its start.
    counts = dict.fromkeys(CALLBACKS, 0)
    for case in range(cases):
        kind = few(0, 2, 4, 6, 8, 10)
        item = bytearray(rng.randbytes(76))
        item[48:52] = item[52:56] = words(DATA)
        value = {0: 0, 2: rng.randrange(2), 4: rng.randrange(6), 6: 0, 8: few(0, 1, -1), 10: rng.randrange(6)}[kind]
        start = {0: None, 2: 1, 4: 3, 6: 5, 8: 7, 10: 9}[kind]
        if kind == 0:
            item[72] = rng.randrange(2)
        for step in range(rng.randrange(2, 130)):
            now = start if step == 0 else kind
            if now is None:
                continue
            values[:] = [value, 0, 0, 0]
            if now == 0:
                values[:] = [few(3, 3, 3, 3, 1), few(1, 1, 3, 3, 2, 0xFFFF, 0xFFFE), rng.randrange(-300, 300), rng.randrange(-300, 300)]
                points[:] = [(values[2], 7), (9, values[3])]
                screen.write(DATA, words(DATA + 64, DATA + 96, 0x4000)), screen.write(DATA + 64, words(values[0]) + bytes(12) + pack('<H', values[1]))
                screen.write(item and ITEM, bytes(item))
            elif now == 2:
                values[1] = few(0, 0, 1)
                values[0] = value = few(value, value, value, value, value, value, value, value, value, rng.randrange(8))
                screen.write(DATA, bytes(values[:2]))
            elif now in (1, 6, 9, 10):
                if now == 6 and rng.randrange(40) == 0:
                    values[0] = value = rng.randrange(-128, 128)
                screen.write(DATA, pack('<b', value) + bytes(3))
            elif now in (7, 8):
                if rng.randrange(30) == 0:
                    values[0] = value = few(0, 5, -5, 1, -1)
                screen.write(DATA, pack('<h', value))
            elif now == 3:
                item[52:56] = words(value)
            screen.write(ITEM, bytes(item))
            events.clear(), sprites.clear()
            screen.call(CALLBACKS[now], OWNER, ITEM)
            mine = (c.c_uint8 * 76).from_buffer_copy(item)
            stays = native.roomSprite(now, mine, values, ITEM, tiles)
            theirs = screen.read(ITEM, 76)
            assert bytes(mine) == theirs, (kind, now, step, value, bytes(item).hex(' ', 4), bytes(mine).hex(' ', 4), theirs.hex(' ', 4))
            assert events == ([] if stays else ['gone']), (now, events)
            item, counts[now] = bytearray(theirs), counts[now] + 1
            if now in (6, 10):
                value = values[0]
                assert unpack('<b', screen.read(DATA, 1))[0] == value
            if now == 10 and not stays:
                assert len(sprites) == (value > 0)
                break
            if not stays:
                break

    # What is there at the start
    for flags in range(16):
        screen.write(ROOM + 0x3C44, bytes([(flags & 1) | (flags & 2) << 1]))
        screen.write(PEOPLE + 332, pack('<2H', *(5 if flags & 4 << side else 0xFFFF for side in range(2))))
        for side in range(2):
            screen.write(ROOM + 2368 + 2240 * side, words(ROOM + 0x5000))
        sprites.clear()
        screen.call(0x0209D274, ROOM)
        count = native.roomPlaced(flags, out)
        mine = [tuple(out[i:i + 5]) for i in range(0, 5 * count, 5)]
        theirs = []
        for owner, on, x, y, look, data, entry, side, face in sprites:
            assert owner == ROOM + (0x4C4 if on == 0x07000400 else 0x4B8)
            which = {0x020B9148: data - ROOM - 0x3FD8, 0x020B9130: data - ROOM - 0x3FCC, 0x020B90D0: entry, 0x020B90AC: side, 0x020B9114: face}[look]
            if look == 0x020B9148:
                which = which // 20 * 3 + which % 20
            if look == 0x020B9130:
                which = which // 20 * 3 + which % 20 // 2
            theirs.append((look, int(on == 0x07000400), x, y, which))
        assert mine == theirs, (flags, mine, theirs)

    # The files
    def expected(*sets):
        """The files in the order the original loads them."""
        result = []
        for model, texture, *clips in sets:
            result += [model, texture, ('model', model), ('texture', texture)] + [x for clip in clips if clip != -1 for x in (clip, ('clip', clip))]
        return sorted(map(str, result))

    def models(kind, which=0):
        count = native.roomModels(kind, which, out)
        return [out[6 * i:6 * i + 6] for i in range(count)]

    names = lambda: sorted(map(str, files))
    shadow, pen = models(3)
    screen.call(0x0209DCD8, ROOM)
    assert names() == expected(*[m for m in models(1) if m[0] != -1] * 2), files
    for light in range(4):
        files.clear()
        screen.write(PEOPLE + 336, bytes([light])), screen.write(ROOM + 15773, bytes([light]))
        screen.write(PEOPLE + 332, pack('<2H', 0xFFFF, 0xFFFF)), screen.write(SAVE + 0x1BE0, bytes(5))
        screen.call(0x0209E6D0, ROOM)
        assert names() == expected(*[m for m in models(1) if m[0] != -1] * 2, *models(0, light)), (light, files)
        files.clear()
        screen.call(0x0209E7D4, ROOM)
        native.roomPlaces(light, out)
        assert files == [tuple(out[9 + 2 * i:11 + 2 * i]) for i in range(7)], files
    screen.write(0x020BA3E0, words(OWNER)), screen.write(0x020BA3E4, words(OWNER + 256))
    for case in range(200):
        plates = [few(0, rng.randrange(1, 41), rng.randrange(61, 65)) if case else 0 for _ in range(5)]
        files.clear()
        screen.write(SAVE + 0x1BE0, bytes(plates))
        screen.call(0x0209D6FC, ROOM)
        assert names() == expected(*(m for n in plates if n for m in (*models(2, n), shadow)), *[pen] * any(plates)), (plates, files)
        for i, n in enumerate(plates):
            native.roomPlaces(i, out)
            if n:
                assert list(unpack('<3i', screen.read(ROOM + 12120 + 600 * i, 12))) == out[:3]
        native.roomPlaces(int(any(plates)), out)
        assert list(unpack('<3i', screen.read(ROOM + 2160, 12))) == out[3:6]
        x = rng.randrange(256)
        screen.write(0x02089BE4, pack('<H', x))
        screen.call(0x0209AC18, DATA)
        native.roomPlaces(x, out)
        assert list(unpack('<3i', screen.read(DATA + 64, 12))) == out[6:9]
    for case in range(cases // 20):
        species = [few(rng.randrange(1, 79), rng.randrange(101, 179), rng.randrange(201, 256)) for _ in range(2)]
        species = [s if row(s) < 68 else 1 for s in species]
        colors, elements = [rng.randrange(256) for _ in species], [rng.randrange(32) << 3 | rng.randrange(6) for _ in species]
        screen.write(PEOPLE + 332, pack('<2H', 5, 5))
        for i in range(2):
            screen.write(ROOM + 15496 + 64 * i, pack('<H', species[i])), screen.write(ROOM + 15512 + 64 * i, bytes([colors[i]]))
            screen.write(ROOM + 0x3C9A + 64 * i, bytes([elements[i]]))
        files.clear(), bones.clear()
        screen.write(ROOM + 2368, bytes(2 * 2240))
        screen.call(0x0209E36C, ROOM)
        wanted, wanted_bones = [], []
        for i in range(2):
            sets = screen.read(0x020B8F98 + 4 * row(species[i]), 4)
            native.roomPartner(species[i], colors[i], elements[i] >> 1 & 3, sets[0], screen.ram, out)
            looks = [out[11 * k:11 * k + 11] for k in range(5)]
            wanted += [look[1:7] for look in looks if look[1] != -1] + [shadow]
            for look in looks:
                if look[1] != -1:
                    wanted_bones += [bone for bone, file in zip(look[7:], look[3:7]) if file != -1]
            at = ROOM + 2368 + 2240 * i
            assert screen.word(at + 4) == out[0] & 0xFFFFFFFF and signed(screen.word(at + 300)) == out[55] and screen.word(at + 28) == 1300
        assert names() == expected(*wanted) and bones == wanted_bones, (species, files, wanted, bones, wanted_bones)

    view = (c.c_int * 6)(0, 0x40000, 0x60000)
    sides = (c.c_uint8 * 40)()
    walkers, chain = ROOM + 0x3BBC, ROOM + 0x3B94
    for case in range(cases):
        # The camera, and the places of the signs
        if case % 60 == 0:
            place = [rng.randrange(-1 << 17, 1 << 17) for _ in range(3)] + [rng.randrange(6000), rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(-4096, 4096),
                                                                          rng.randrange(1 << 16), few(rng.randrange(1, 79), rng.randrange(101, 179), rng.randrange(201, 279))]
            kind, side = rng.randrange(3) > 0, rng.randrange(2)
        chosen[0], at = side + 1, ROOM + 2368 + 2240 * side
        model, bob = ROOM + 0x5000, ROOM + 0x5100
        screen.write(at, words(model)), screen.write(at + 76, words(*place[:3])), screen.write(at + 28, words(place[3])), screen.write(at + 180, words(bob))
        screen.write(model + 60, words(place[7])), screen.write(model + 72, words(place[4])), screen.write(model + 84, words(place[5]))
        screen.write(bob + 52, pack('<h', place[6])), screen.write(ROOM + 15496 + 64 * side, pack('<H', place[8]))
        screen.write(ROOM + 1348, bytes(view)), screen.write(ROOM + 16296, words(int(kind)))
        old, new, mood = rng.randrange(8), few(2, 6, rng.randrange(8)), rng.randrange(1, 4)
        old = few(old, 255)
        screen.write(PEOPLE + 332, pack('<2H', *(5 if i == side else 0xFFFF for i in range(2))))
        screen.write(ROOM + 15434 + side, bytes([old])), screen.write(walkers + 68 * side + 48, bytes([new]))
        screen.write(ROOM + 12288 + 3486 + side, bytes([mood])), screen.write(chain, bytes(40))
        flags = ROOM + 6848 + 0x6E4 * side
        for f in range(7):
            screen.write(flags + 252 * f, words(9)), screen.write(flags + 252 * f + 64, words(0, 0, 0))
        screen.call(0x0209BB0C, ROOM)
        restarted = native.roomFeeling(old, new, mood, out)
        hidden, shown, sound = out[:3]
        marks = [screen.word(flags + 252 * f) for f in range(7)]
        wanted = [9] * 7
        if hidden != -1:
            wanted[hidden] = 4
        if shown != -1:
            wanted[shown] = 0
        assert marks == wanted, (old, new, mood, marks, wanted)
        assert screen.word(chain + 20 * side) == (1 << sound - 137 if sound != -1 else 0), (old, new, mood)
        native.roomView(kind, (c.c_int * 9)(*place), view, out)
        if new != 2 and new != 7:
            placed = list(unpack('<3i', screen.read(flags + 252 * new + 64, 12)))
            assert placed == (out[3:6] if new == 6 else out[:3]), (new, placed, out[:7])
        screen.call(0x0209D1E8, ROOM)
        assert screen.read(ROOM + 1348, 24) == bytes(view), (kind, place, list(view))

        # The sounds
        asked = few(0, 0, 0, rng.randrange(134, 148))
        which, present, feelings = rng.randrange(2), rng.randrange(4), (c.c_uint8 * 2)(few(5, 1, 7), few(5, 1, 7))
        screen.write(chain, bytes(sides))
        screen.call(0x0209AA50, ROOM, which, asked)
        c.memmove(sides, screen.read(chain, 40), 40)
        screen.write(PEOPLE + 332, pack('<2H', *(5 if present & 1 << i else 0xFFFF for i in range(2))))
        for i in range(2):
            screen.write(walkers + 68 * i + 48, bytes([feelings[i]]))
        events.clear()
        screen.call(0x0209A834, ROOM)
        count = native.roomVoices(sides, present, feelings, out)
        assert events == out[:count] and screen.read(chain, 40) == bytes(sides), (events, out[:count])

        # The values
        value, waiting, step, limit = (c.c_int * 1)(rng.randrange(300)), (c.c_int * 1)(rng.randrange(-300, 300)), rng.randrange(1, 60), rng.randrange(1, 400)
        screen.write(DATA, pack('<Hh', value[0], waiting[0]))
        theirs = screen.call(0x0209AC70, DATA, DATA + 2, step, limit)
        assert native.roomPour(value, waiting, step, limit) == theirs and unpack('<Hh', screen.read(DATA, 4)) == (value[0], waiting[0]), (step, limit)
    print(f'Matched {sum(counts.values()):,} updates of the incubator\'s sprites, all model files, and {cases:,} frames of its signs, sounds and camera')


def row(species):
    """The row of a species, as `speciesTableRow` in species.hpp."""
    return species - (1 if species < 101 else 79 if species < 201 else 157 if species < 301 else 232) if species else 69
