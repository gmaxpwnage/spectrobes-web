"""The models that fighters wear in a battle, overlay 4: random scripts of every command, places and new models, on both sides."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from screen_harness import Screen

LIST, GEAR, SAVE, UNIT, SCRIPT, TABLE, FILES, MODEL, ARENA, EQUIPMENT = (0x02200000 + 0x4000 * i for i in range(10))
UNITS = 0x02240000
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
STEP, PLACE, SETTLE, BEGIN = 0x020A22BC, 0x020A2038, 0x020A24B4, 0x020A2520
PLAIN = (0x020A2DDC, 0x020A2E0C, 0x020A2F74, 0x020A2F84, 0x020A3124)


def script(rng, at, size, index):
    """A script of all commands, with jumps only to starts of commands. It ends with a command that stays."""
    few = lambda *v: rng.choice(v)
    commands = []
    while len(commands) < size:
        kind = rng.randrange(20)
        now = {0: (0x80000000 | few(1, 1, 2, 3), rng.randrange(1 << 32)), 1: (0x020A2C84, 1 << rng.randrange(16)), 2: (0x020A2CB4, 1, rng.randrange(99)),
               3: (0x020A2CE4, 0x020A2B60), 4: (0x020A2D04, few(1, 2, 0x103)), 5: (0x020A2DA4, rng.randrange(4) << 16 | rng.randrange(0x204)),
               6: (0x020A2E38, rng.randrange(1 << 17)), 7: (0x020A2E80, few(0, rng.randrange(1 << 18))), 8: (0x020A2EC0, few(0, 1, 2)), 9: (0x020A2F04,),
               10: (0x020A2F34, rng.randrange(6) | rng.randrange(4) << 16), 11: (0x020A2F94, *(rng.randrange(1 << 20) for _ in range(7)), rng.randrange(3)),
               12: (0x020A3054, *(rng.randrange(1 << 20) for _ in range(7))), 13: (0x020A30D4, rng.randrange(1 << 17), rng.randrange(300)),
               14: ('levels', few(0x020A2B74, 0x020A2BB8, 0x020A2BFC, 0x020A2C40)),
               # Only to scripts behind this one, so that it ends
               15: (0x020A2D74, rng.randrange(256) << 8 | min(index + 1, 5)) if index < 5 else (0x020A2DDC,)}.get(kind, (few(*PLAIN),))
        if now[0] == 'levels':
            # Four short scripts that come back behind the list of their addresses
            now = (now[1], 4, *(at + 0x2000 + 12 * k for k in range(4)))
        commands.append(now)
    flat = [w for command in commands for w in command]
    return words(*flat, 0x80000001, 5, 0x020A2D28), words(*(w for k in range(4) for w in (0x020A2F34, k, 0x020A2B64)))


def compare_battle_gear(rom, native, scripts=150, frames=40, seed=0x020A2520):
    rng = Random(seed)
    few = lambda *v: rng.choice(v)
    screen, log = Screen(rom, 4), []

    def bind(model, clip, number):
        part = (clip - GEAR - 0x1EC) // 28
        table = screen.word(GEAR + 0x6C)
        clips = [k for k in range(6) if screen.half(table + 24 + 8 * k + 2 * part) == number & 0xFFFF]
        assert model == GEAR + 0x70 and len(clips) == 1
        log.extend((1, part, clips[0]))

    def launch(pool, row, unit, first):
        offset, second, argument = (screen.stack(i) for i in range(3))
        assert pool == 0x5555
        log.extend((5, row, first, second, argument, *(screen.word(offset + 4 * i) for i in range(3)), -1 if unit == UNIT else (unit - UNITS) // 0x46C))

    def aim(units, unit, cone, to):
        assert (units, unit, to) == (0x4444, UNIT, UNIT + 60)
        log.extend((3, cone, screen.stack()))

    screen.stubs.clear()
    screen.install({0x02019BC0: bind, 0x0202752C: lambda bank, zero, number: log.extend((2, bank, number)), 0x0209F8B0: launch, 0x0209F1A8: aim,
                    0x0209EFE4: lambda to: screen.check(to == UNIT + 60) or log.append(4), 0x0201DB2C: lambda *a: 0x7777, 0x0201A528: lambda *a: 1, 0x0201A3F0: lambda *a: 1,
                    0x020196C4: lambda *a: 1, 0x0200667C: lambda: None, 0x0201FB50: lambda *a: None, 0x0201E184: lambda *a: 0x7777, 0x0201A188: lambda *a: 1})
    native.battleGear.argtypes = [c.c_int, c.c_void_p] + [c.c_uint32] * 3 + [c.c_void_p] * 3
    events, levels, start = (c.c_int * 4096)(), (c.c_uint * 4)(), (c.c_uint32 * 5)()
    screen.write(0x02089AF4, words(SAVE)), screen.write(LIST, words(1, GEAR)), screen.write(LIST + 0x20, words(ARENA, 0x4444, 0x5555))
    screen.write(MODEL + 24, pack('<24h', *(100 + 4 * k + part for k in range(6) for part in range(4))))
    screen.write(SAVE + 0xCC4, words(UNITS)), screen.write(SAVE + 0xCC4 + 888, words(UNITS))
    for i in range(3): screen.write(UNITS + 0x46C * i + 8, words(1)), screen.write(UNITS + 0x46C * i + 100, pack('<h', 5))

    # All that changes lies in this window; the overlay's own scripts are copied once.
    window, memory = 0x50000, (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram)

    def native_memory():
        c.memmove(c.byref(memory, LIST - 0x02000000), screen.read(LIST, window), window)
        return memory

    def both(what, address, *arguments, unit=UNIT):
        ram = native_memory()
        log.clear()
        count = native.battleGear(what, ram, GEAR, unit, ARENA, levels, start, events)
        screen.call(address, *(arguments or (LIST,)))
        assert events[:count] == [signed(v) for v in log], (hex(address), events[:count], log)
        for at, size in ((GEAR, 640), (FILES, 0x80), (UNIT, 0x46C)):
            a, b = bytes(ram[at - 0x02000000:at - 0x02000000 + size]), screen.read(at, size)
            assert a == b, (hex(address), [(hex(i), a[i], b[i]) for i in range(size) if a[i] != b[i]][:8])

    def files(at, base):
        for part in range(4):
            screen.write(at + 28 * part + 8, words(few(FILES + base + 4 * part, FILES + base + 4 * part, 0 if part else FILES + base), rng.randrange(4), rng.randrange(8)))
            screen.write(FILES + base + 4 * part, words(rng.randrange(1 << 18)))

    # Every template of the overlay: a setup, two empty words, the look and the first action, two scales and the scripts
    data = rom.loadArm9Overlays()[4]
    first, last, templates = data.ramAddress, data.ramAddress + len(data.data), 0
    image = screen.read(first, len(data.data))
    for at in range(0x020C1000, last - 0x80, 4):
        setup, a, b, action, speed, scale, script_at = unpack_from('<7I', image, at - first)
        if (first <= setup < 0x020C1000 and not setup % 4 and not a | b and action & 0xFFFF == 0x108 and action >> 16 < 8 and
                0x100 <= speed <= 0x8000 and 0x100 <= scale <= 0x8000 and 0x020C1000 <= script_at < last):
            screen.write(GEAR, bytes(640))
            screen.call(setup, LIST, GEAR)
            expected = bytearray(640)
            expected[0x22:0x24] = pack('<H', native.gearFollowing(setup))
            assert screen.read(GEAR, 640) == expected, hex(setup)
            templates += 1
    assert templates == 152
    runs = 0
    for _ in range(scripts):
        # The fighter, and its equipment's levels
        unit = bytearray(rng.randbytes(0x46C))
        for at, value in ((0x0C, words(EQUIPMENT)), (0x58, pack('<HH', 2, few(0, 5))), (0x68, pack('<H', rng.randrange(2))), (0x64, pack('<h', few(0, 9))), (0x6A, pack('<H', few(3, 4, 4))),
                          (0xB4, words(few(0, 0, 1))), (0x338, pack('<H', few(3, 4, 4))), (0x344, pack('<HH', rng.randrange(6), rng.randrange(4))),
                          (0x78, pack('<H', rng.randrange(4))), (0x12C, words(EQUIPMENT + 0x800)), (0xC4, pack('<6i', *(rng.randrange(-500, 500) for _ in range(6)))),
                          (0x118, pack('<3i', *(rng.randrange(-65536, 65536) for _ in range(3))))):
            unit[at:at + len(value)] = value
        screen.write(UNIT, bytes(unit)), files(UNIT + 0x2AC, 0x40)
        for slot in range(4):
            levels[slot] = rng.randrange(4)
            screen.write(EQUIPMENT + 8 + 4 * slot, words(EQUIPMENT + 0x200 + 0x80 * slot))
            screen.write(EQUIPMENT + 0x200 + 0x80 * slot + 0x4C, words(rng.randrange(256) << 24 | levels[slot] << 20 | rng.randrange(1 << 20)))
        # The equipment of a custom part, which has its files in MODEL
        screen.write(EQUIPMENT + 0x42, bytes(2)), screen.write(EQUIPMENT + 0x898, words(MODEL))
        screen.write(MODEL, pack('<12H', *(few(0, 7) for _ in range(12))))
        table = [TABLE + 0x400, rng.randrange(1 << 32), 0, rng.randrange(1 << 16) << 16 | rng.randrange(6), rng.randrange(1 << 32), rng.randrange(1 << 32)]
        for k in range(6):
            body, parts = script(rng, SCRIPT + 0x400 * k, 12, k)
            screen.write(SCRIPT + 0x400 * k, body), screen.write(SCRIPT + 0x400 * k + 0x2000, parts)
            table.append(SCRIPT + 0x400 * k)
        table[3] = few(0, 1, 2, 3) | rng.randrange(8) << 16
        screen.write(TABLE, words(*table))
        # A new model
        screen.write(GEAR, bytes(640))
        start[:] = [TABLE, int.from_bytes(unit[0x68:0x6A], 'little'), table[3] >> 16, table[3] & 0xFFFF, table[4]]
        ram = native_memory()
        native.battleGear(3, ram, GEAR, UNIT, ARENA, levels, start, events)
        screen.write(TABLE, words(0x020A2B60)), screen.write(ARENA + 0x14, words(rng.randrange(600), rng.randrange(600), rng.randrange(100)))
        assert screen.call(BEGIN, LIST, UNIT, 0, TABLE) == GEAR
        assert bytes(ram[GEAR - 0x02000000:GEAR - 0x02000000 + 0x68]) == screen.read(GEAR, 0x68)
        assert screen.read(GEAR + 0x68, 4) == words(table[5])
        # It lives for some frames.
        files(GEAR + 0x1EC, 0)
        for frame in range(frames):
            if rng.randrange(5) == 0: screen.write(GEAR + 0x26, pack('<H', rng.randrange(6) | few(0, 0x200)))
            if rng.randrange(8) == 0: screen.write(GEAR + 0x22, pack('<H', rng.randrange(65536)))
            if rng.randrange(8) == 0: screen.write(GEAR + 0x24, pack('<H', rng.randrange(4)))
            if rng.randrange(6) == 0: screen.write(GEAR + 0x1EC + 12, words(rng.randrange(4)))
            if rng.randrange(6) == 0: screen.write(FILES, words(rng.randrange(1 << 18)))
            screen.write(UNIT + 0x6C, pack('<H', few(0, 0, 0, 256))), screen.write(UNIT + 0x78, pack('<H', rng.randrange(6)))
            if rng.randrange(30) == 0: screen.write(GEAR + 0x16, bytes([rng.randrange(4)]))
            both(0, STEP), both(1, PLACE), both(2, SETTLE)
            runs += 1
            if not screen.word(GEAR): break
    print(f'Matched the setups of {templates} templates and {runs:,} frames of {scripts} worn battle models with random scripts of 26 commands')
