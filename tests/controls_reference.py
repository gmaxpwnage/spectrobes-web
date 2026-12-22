"""The controls on the lower screen of a battle, overlay 4: their layout and every callback, with random sides and fighters."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

ITEM, SAVE, SCENE, UNITS, PAGES = 0x02200000, 0x02210000, 0x02220000, 0x02240000, 0x02250000
WINDOWS = (0x020A863C, 0x020A86DC, 0x020A877C, 0x020A85E4, 0x020A858C, 0x020A8534, 0x020A84DC, 0x020A8484, 0x020A842C, 0x020A8658, 0x020A8694, 0x020A86F8, 0x020A8734)
SPRITES = (0x020A8F0C, 0x020A8F18, 0x020A9084, 0x020A9090, 0x020A9340, 0x020A934C, 0x020A9358, 0x020A9364, 0x020A93F0, 0x020A94C8, 0x020A94D8, 0x020A8BCC,
           0x020A8CE4, 0x020A8D98, 0x020A94D4, 0x020A9718, 0x020A8F24, 0x020A8F7C, 0x020A8FD4, 0x020A902C, 0x020A8E50, 0x020A8D9C, 0x020A92D4, 0x020A9268,
           0x020A916C, 0x020A91D8, 0x020A90DC, 0x020A9370, 0x020A93B0, 0x020A93FC, 0x020A9464, 0x020A96A8, 0x020A8AB8, 0x020A8BD0, 0x020A8CE8, 0x020A9560,
           0x020A94E4, 0x020A9600, 0x020A95C0, 0x020A969C, 0x020A9628, 0x020A971C, 0x020A9788, 0x020A9804, 0x020A9834, 0x020A9864, 0x020A8798, 0x020A8928,
           0x020A87EC, 0x020A897C)
FULL = 32 << 16
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value


def compare_battle_control_layout(rom, native):
    """0209708C in a linked battle and in another"""
    screen, made = Screen(rom, 4), []
    screen.stubs.clear()

    def sprite(owner, place, x, y):
        assert (owner, place, screen.stack(1)) == (SCENE + 0x11DEC, 0x07000000, SCENE)
        made.extend((0, screen.stack(), x, y))

    def strip(owner, layer, picture, row):
        assert (owner, layer, screen.stack(1)) == (SCENE + 0x11DF8, 12, SCENE)
        made.extend((1, screen.stack(), picture, row))

    screen.install({0x0201CFF4: sprite, 0x0201C868: strip, 0x0201DB2C: lambda zero, a, b, number: screen.check((zero, a, b) == (0, 5, 6)) or number})
    screen.write(0x02089AF4, words(SAVE)), screen.write(SAVE + 0x1C64, words(5, 6))
    out = (c.c_int * 200)()
    count = native.controlLayout(out)
    for mode in (0, 2):
        made.clear()
        screen.write(SAVE + 0x10AA, pack('<H', mode))
        screen.call(0x0209708C, SCENE)
        theirs = [signed(v) for v in made]
        ours = [v for i in range(0, count, 4) if mode == 2 or out[i + 1] != 0x020E79AC for v in out[i:i + 4]]
        assert ours == theirs, (mode, ours, theirs)
    print(f'Matched the {count // 4} places of the battle controls')


def compare_battle_controls(rom, native, each=400, seed=0x0209708C):
    rng, screen, signal, runs = Random(seed), Screen(rom, 4), 0, 0
    few = lambda *values: rng.choice(values)
    screen.stubs.clear()
    screen.install({0x0204CA74: lambda: signal})
    native.controlDisplay.argtypes = [c.c_uint32, c.c_void_p] + [c.c_uint32] * 4 + [c.c_int]
    window = PAGES + 0x1000 - ITEM
    screen.write(0x02089AF4, words(SAVE)), screen.write(SCENE + 0x12140, words(UNITS))
    ram = (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram)
    seen = {}
    for address in WINDOWS + SPRITES:
        for _ in range(each):
            signal = rng.randrange(4)
            side, own = SAVE + 0x990, rng.randrange(2)
            screen.write(SAVE + 0x10A8, pack('<H', rng.randrange(8))), screen.write(SAVE + 0x10CC, pack('<H', own))
            screen.write(SAVE + 0x10DE, pack('<H', few(0, 0, 0, 0x103))), screen.write(SAVE + 0x1B71, bytes([rng.randrange(99)]))
            screen.write(SCENE + 0x11C8C, words(few(0, 1, 2, 3, 3, 3)))
            for i in range(2):
                gauge = lambda: few(FULL, FULL, FULL, rng.randrange(FULL), FULL - 1, 0)
                screen.write(side + 888 * i + 0x318, words(gauge(), gauge(), 0, few(0x333333, rng.randrange(1 << 24))))
                screen.write(side + 888 * i + 0x32A, pack('<HH', few(0, 0, 1), few(0, 1, 1))), screen.write(side + 888 * i + 0x332, pack('<H', rng.randrange(4)))
                screen.write(side + 888 * i + 0x334, words(UNITS + 3 * 0x46C * i))
                screen.write(side + 888 * i + 0x33C, words(PAGES + 0x100 * i)), screen.write(side + 888 * i + 0x364, pack('<H', few(0, rng.randrange(121), 120)))
                screen.write(PAGES + 0x100 * i, rng.randbytes(96))
            for i in range(6):
                unit = UNITS + 0x46C * i
                screen.write(unit + 8, words(few(0, *[PAGES + 0x200 + 16 * i] * 4))), screen.write(unit + 0x64, pack('<h', few(0, 5, 9, 9, 9)))
                screen.write(unit + 0x80, pack('<hh', *(few(*[0] * 12, 3) for _ in range(2))))
                screen.write(PAGES + 0x200 + 16 * i, words(0, PAGES + 0x300 + 16 * i)), screen.write(PAGES + 0x300 + 16 * i, bytes(15) + bytes([rng.randrange(6)]))
            item = bytearray(rng.randbytes(0x4C))
            item[0x34:0x38] = words(rng.randrange(1000) if address in (0x020A87EC, 0x020A897C) else SCENE)
            if address in (0x020A87EC, 0x020A897C) and few(0, 1): item[0x34:0x38] = words(rng.randrange(100))
            if address in (0x020A94E4,): item[0x40:0x42] = pack('<H', rng.randrange(4))
            if address == 0x020A95C0: item[0x48] = rng.randrange(4)
            if address in (0x020A9804, 0x020A9834): item[0x48] = rng.randrange(13)
            if address in WINDOWS[3:]: item[0x40] = own
            screen.write(ITEM, bytes(item))
            c.memmove(c.byref(ram, ITEM - 0x02000000), screen.read(ITEM, window), window)
            assert native.controlDisplay(address, ram, ITEM, SAVE, SCENE, UNITS, signal) == 1
            screen.call(address, 0, ITEM)
            a, b = bytes(ram[ITEM - 0x02000000:ITEM - 0x02000000 + 0x4C]), screen.read(ITEM, 0x4C)
            assert a == b, (hex(address), [(hex(i), a[i], b[i], item[i]) for i in range(0x4C) if a[i] != b[i]])
            seen.setdefault(address, set()).add(b[0x17] & 1 if address in SPRITES else b[0x10:0x14])
            runs += 1
    # Those that can hide have been seen in both states.
    for address in SPRITES[16:27] + SPRITES[31:35]: assert len(seen[address]) == 2, hex(address)
    print(f'Matched {runs:,} runs of {len(WINDOWS + SPRITES)} callbacks of the battle controls')
