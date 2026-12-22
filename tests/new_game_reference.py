"""Overlay 6: the save and the storage of a new game. Resident code 020133AC: the state when the console is turned on."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

SAVE, SCENE, STORAGE, SIZE = 0x02260000, 0x02240000, 0x02280000, 0x2000
CASES = 40


def without_leftovers(data, *records):
    """The word at +24 of the new records is never set: it keeps what was on the stack."""
    for at in records:
        data = data[:at + 24] + bytes(4) + data[at + 28:]
    return data


def compare_new_game(rom, native, cases=CASES, seed=0x020A3E5C):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    health, times, written = [0], [], []

    def allocate(heap, size, name):
        if name == 0x020D9290:
            return STORAGE
        screen.next += size + 31 & ~31
        return screen.next - (size + 31 & ~31)

    screen.install({
        0x02023614: lambda heap, item, flag, out: screen.check((item, flag) == (31, 1)) or screen.write(out + 64, pack('<H', health[0])),
        0x02023758: lambda heap, species, flag, *a: screen.check(species in (104, 112)) or 0,
        0x02042598: lambda value, at, size: screen.write(at, bytes([value]) * size),
        0x02042538: lambda source, to, size: screen.write(to, screen.read(source, size)),
        0x0201FBD0: allocate, 0x0201FB50: lambda *a: 0, 0x02041098: lambda *a: 0, 0x02040F40: lambda: times.append(0) or timers[len(times) - 1],
        0x020165B0: lambda *a: written.append(a),
    })
    screen.write(0x02089AF4, pack('<I', SAVE))
    names = screen.read(0x020CC760, 64)
    assert names == screen.read(0x020CC720, 64)
    storage = c.create_string_buffer(16384)
    for case in range(cases):
        before = rng.randbytes(SIZE)
        health[0] = rng.randrange(65536)
        timers = (c.c_uint16 * 2)(rng.randrange(65536), rng.randrange(65536))
        save = c.create_string_buffer(before, SIZE)
        native.newGameRun(save, names, health[0], timers, storage)
        screen.write(SAVE, before), screen.write(SCENE, bytes(SIZE))
        screen.next, _ = 0x02300000, (times.clear(), written.clear())
        screen.call(0x020A3E5C, 0, count=4000000)
        found = after = screen.read(SAVE, SIZE)
        found = without_leftovers(found, 0x1164, 0x11A4)
        assert save.raw == found, [(hex(i), a, b) for i, (a, b) in enumerate(zip(save.raw, found)) if a != b][:20]
        screen.call(0x020A443C, SCENE, count=20000000)
        found = without_leftovers(screen.read(STORAGE, 16384), 0, 64)
        assert storage.raw == found, [(hex(i), a, b) for i, (a, b) in enumerate(zip(storage.raw, found)) if a != b][:20]
        assert screen.read(SAVE, SIZE) == after and written == [(STORAGE, 128, 4, 1800)], written
    print(f'Matched the save and the storage of {cases} new games')


def compare_power_on(rom, native, cases=20, seed=0x020133AC):
    rng, screen = Random(seed), Screen(rom, 6)
    screen.install({0x02042598: lambda value, at, size: screen.write(at, bytes([value]) * size)})
    screen.write(0x02089AF4, pack('<I', SAVE))
    name = screen.read(0x0206E938, 14)
    # What comes from the stack: unused flags, the ends of the names, and four bits of each fossil
    masks = {at: 0 for i in range(3) for at in range(0x1124 + 64 * i + 46, 0x1164 + 64 * i)}
    masks.update({0x1124 + 64 * i + 18: 7 for i in range(3)})
    masks.update({0x12E8 + 4 * i + 3: 15 for i in range(99)})

    def known(data):
        data = bytearray(data)
        for at, mask in masks.items():
            data[at] &= mask
        return bytes(data)

    for case in range(cases):
        before = rng.randbytes(SIZE) if case else bytes(SIZE)
        save = c.create_string_buffer(before, SIZE)
        screen.write(SAVE, before)
        native.newGamePowerOn(save, name)
        screen.call(0x020133AC, SAVE, count=4000000)
        mine, found = known(save.raw), known(screen.read(SAVE, SIZE))
        assert mine == found, (case, [(hex(i), a, b) for i, (a, b) in enumerate(zip(mine, found)) if a != b][:20])
    print(f'Matched the state after {cases} starts of the console')
