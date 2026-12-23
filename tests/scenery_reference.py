"""Overlay 1: the beams, rings and devices of the rooms, for every room of the planets."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

FIELD, SAVE, FILES, MODELS = 0x02250000, 0x02260000, 0x02270000, 0x02280000
# The areas of each planet in the tables at 020D4764. A table ends where the next one or a list of areas begins.
AREAS = {0x0100: 0x20D488C, 0x1100: 0x20D48BC, 0x1200: 0x20D8ECC, 0x1300: 0x20D8E0C, 0x2100: 0x20D8E00, 0x2200: 0x20D4798,
         0x2300: 0x20D8E78, 0x2400: 0x20D8E18, 0x3100: 0x20D4768, 0x3200: 0x20D8E30, 0x3300: 0x20D4814, 0x3400: 0x20D4774,
         0x4100: 0x20D4928, 0x4200: 0x20D48EC, 0x4300: 0x20D4844, 0x4400: 0x20D485C, 0x5100: 0x20D4874, 0x5200: 0x20D48A4, 0x5300: 0x20D48D4,
         0x6100: 0x20D4904, 0x6200: 0x20D47FC, 0x6300: 0x20D47B0, 0x7100: 0x20D482C, 0x7200: 0x20D8E9C, 0x7300: 0x20D8E48,
         0x7400: 0x20D8E60}
ENDS = sorted([*AREAS.values(), 0x20D4780, 0x20D47A4, 0x20D47BC, 0x20D4970, 0x20D8F08])
EVENTS = 228, 191, 241, 243, 244, 497, 501, 505, 616, 542, 591, 594, 232, 0x269
VISITS = 4000


def compare_scenery(rom, native, cases=VISITS, seed=0x0209C5C4):
    rng = Random(seed)
    screen = Screen(rom, 1, FIELD)
    log = screen.events.extend
    signed = lambda value: c.c_int(value).value
    flags = (c.c_uint8 * 1024)()
    loaded, freed, hidden, asked, sounds = [], [], [], [], []
    offset = [0, 0, 0]

    def load(heap, archive, end, number):
        screen.check((heap, archive, end) == (0, 0x020D4970, 0x02069584))
        loaded.append(number)
        return FILES + 16 * len(loaded)

    def floor(place, y, z):
        asked.append(signed(screen.word(place + 8)))
        screen.write(y, pack('<i', offset[0])), screen.write(z, pack('<i', offset[1]))
        return offset[2]

    machines = (c.c_int * 2)()
    native.sceneryMachine.restype = c.c_char_p
    names = [native.sceneryMachine(i, machines).decode() for i in range(5)]
    rules = [(native.sceneryMachine(i, machines), machines[0], machines[1])[1:] for i in range(5)]

    def find(table, name):
        text = screen.read(name, 16)
        return 10 + names.index(text[:text.index(0)].decode())

    screen.install({
        0x0202F518: find, 0x0202AF58: lambda model, hook: screen.check(model == FIELD + 748 and hook == 0x020AE368),
        0x02017344: lambda event: flags[event], 0x0201DB2C: load, 0x020AB770: floor,
        0x0202F310: lambda model, part, alpha: screen.check(model == MODELS + 128 and alpha == 0) or hidden.append(part),
        0x02006E44: lambda heap, file: freed.append(file), 0x0202752C: lambda bank, a, number: sounds.append((bank, a, number)),
        **{a: lambda: None for a in (0x0201A3F0, 0x0201A594, 0x0201A528, 0x020196C4, 0x0201A188, 0x0200667C, 0x0202EEBC,
                                     0x0202F358, 0x0201A144, 0x0201A2E0)},
    })
    sine = (c.c_int16 * 8192).from_buffer_copy(screen.read(0x0206F47C, 16384))
    files = (c.c_int * 12)()
    native.sceneryFiles(files)
    ring_files, beam_files, device_files = [*files[:3]], [*files[3:6]], [[*files[i:i + 2]] for i in (6, 8, 10)]
    rooms = [area + 8 * i for area, table in AREAS.items()
             for i in range((min(end for end in ENDS if end > table) - table) // 12)]
    screen.write(0x020D8DF4, pack('<I', FIELD)), screen.write(0x02089AF4, pack('<I', SAVE))
    frames = standing = 0
    for case in range(cases):
        room = rooms[case % len(rooms)]
        for event in EVENTS:
            flags[event] = rng.random() < .5
        screen.write(FIELD, bytes(0x4C00))
        for at in (744, 16316, 17076, 17836):  # models, whose materials begin at +128
            screen.write(FIELD + at, pack('<I', MODELS))
        screen.write(MODELS + 12, pack('<I', 128))
        for log_ in (loaded, freed, hidden, asked, sounds):
            log_.clear()
        if case % 97 == 0:  # overlay 2's display of a room
            screen.write(SAVE + 2164, pack('<H', room))
            screen.call(0x0209C5C4, 0x8000)
        else:
            screen.call(0x0209C5C4, room)
        enter, update, leave = unpack('<3I', screen.read(screen.word(FIELD + 872), 12))
        if enter:
            screen.call(enter)
        parts, steps = [*hidden], rng.randrange(1, 30)
        got = [*loaded]
        beam = beam_files[0] in got
        rings = ring_files[0] in got
        device = next((names for names in device_files if names[0] in got), None)
        want = [n for names, there in ((device or [], device), (ring_files, rings), (beam_files, beam)) if there for n in names]
        assert sorted(got) == sorted(want), (hex(room), got, want)

        def state(sound):
            word = lambda at: signed(screen.word(FIELD + at))
            place = lambda at: [word(at + 4 * i) for i in range(3)]
            return [int(bool(device)), int(rings), int(beam), sound, *place(0x3F5C), *place(0x4254), *place(0x454C),
                    *place(0x4780), screen.half(FIELD + 0x3F28), screen.half(FIELD + 0x4220),
                    word(17676) if beam else -1, word(17696) if beam else -1, screen.half(FIELD + 17686)]

        expected = state(0)
        leaving, offsets, times = [], [], rng.randrange(8, 14)
        cue = rng.randrange(256)
        screen.write(FIELD + 0x4000 + 2236, bytes([cue]))
        for _ in range(steps):
            offset[:] = rng.randrange(-90000, 90000), rng.randrange(-90000, 90000), rng.randrange(65536)
            going, talking = rng.random() < .9, rng.random() < .1
            screen.write(FIELD + 0x4844, pack('<2I', going, times)), screen.write(FIELD + 14272, pack('<I', talking))
            hidden.clear(), sounds.clear()
            if update:
                screen.call(update)
            assert not hidden or hidden == parts
            assert sounds in ([], [(1, 0, cue)])
            expected += state(len(sounds))
            offsets += offset
            leaving.append(times if going and not talking else -1)
            times = max(0, times - 1)
            frames += 1
        mine, theirs = (c.c_int * len(expected))(), (c.c_int * (3 * steps))()
        parts_out = (c.c_int * 16)()
        n = native.sceneryRun(room, sine, flags, steps, (c.c_int * steps)(*leaving), (c.c_int * len(offsets))(*offsets),
                              theirs, mine, parts_out)
        assert parts_out[:n & 255] == parts, (hex(room), parts_out[:n & 255], parts)
        assert [*mine] == expected, (hex(room), [(divmod(i, 21), a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b][:8])
        assert theirs[:len(asked)] == asked and not any(theirs[len(asked):])
        if leave:
            screen.call(leave)
        kept = [i for i, name in enumerate(got) if FILES + 16 * (i + 1) not in freed]
        forgotten = [name for name in (got[i] for i in kept) if name in beam_files[:2]]
        assert bool(forgotten) == bool(n & 256 and beam), (hex(room), forgotten)
        assert len(freed) == len(set(freed)) and len(kept) == len(forgotten), (hex(room), kept)
        standing += beam or rings or bool(device)
    for index in range(32 * 6 * 2):
        chosen, valid = index // 32 % 6, index < 192
        for i, (event, _) in enumerate(rules):
            flags[event] = index >> i & 1
        actor, pointer = MODELS + 0x400, MODELS + 0x600
        screen.write(actor, bytes(256)), screen.write(pointer, pack('<I', 7))
        screen.write(actor + 4, pack('<2I', MODELS + 0x800, 4 * valid)), screen.write(actor + 172, bytes([10 + chosen]))
        screen.write(actor + 184, pack('<I', pointer)), screen.write(MODELS + 0x804, pack('<I', MODELS + 0x900))
        screen.call(0x020AE380, actor)
        shown = not valid or chosen == 5 or bool(flags[rules[chosen][0]]) == bool(rules[chosen][1])
        assert screen.word(pointer) == 7 * shown, (index, chosen)
    print(f'Matched {cases:,} visits to {len(rooms)} rooms with {frames:,} updates of their scenery, {standing:,} of them '
          f'with a beam, rings or a device')
