"""Small callbacks of a battle, overlay 4: 26 of the arenas, 4 of worn models, 2 of the announcement and the revival of a partner."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

BASE, SAVE, THING, UNITS, SCENE = 0x020957E0, 0x02210000, 0x02214000, 0x02216000, 0x02220000
BACKDROPS = '''20A8418 20A8404 20B6A78 20B6A50 20B6A28 20B6A14 20B6A00 20B69D8 20B69C4 20B69B0 20B6988 20B6974 20B6960 20B6924 20B68FC 20B68E8
20B68C0 20B68AC 20B6910 20B69EC 20B6A64 20B6A3C 20B6938 20B694C 20B6A8C 20B699C'''


def compare_battle_parts(rom, native, runs=2000, seed=0x020A31EC):
    rng, screen, numbers = Random(seed), Screen(rom, 4), []
    screen.stubs.clear()
    screen.install({0x0209E678: lambda: numbers.pop(0)})
    screen.write(0x02089AF4, pack('<I', SAVE))
    tags = [int(tag, 16) for tag in BACKDROPS.split()]
    assert len(set(tags)) == 26
    for tag in tags:
        for yaw in (0, 0xFFC0, rng.randrange(1 << 16)):
            before = bytearray(rng.randbytes(0x400))
            before[0x1BC:0x1BE] = pack('<H', yaw)
            screen.write(THING, bytes(before)), screen.call(tag, THING)
            before[0x1BC:0x1BE] = pack('<H', native.battleBackdrop(tag, yaw))
            assert screen.read(THING, 0x400) == before, hex(tag)
    for tag in (0x020A74A8, 0x020A7520, 0x020A7598, 0x020A7610):
        for weapon in range(6):
            side, before = rng.randrange(2), bytearray(rng.randbytes(0x60))
            before[0x1C:0x1E] = pack('<H', side)
            screen.write(SAVE + 0x990 + 888 * side + 0x332, pack('<H', weapon)), screen.write(THING, bytes(before))
            screen.call(tag, 0, THING)
            before[0x1E:0x20] = pack('<H', native.battleWeaponLook(tag, weapon))
            assert screen.read(THING, 0x60) == before, (hex(tag), weapon)
    for tag in (0x020A988C, 0x020A98A4):
        battle, ended = c.c_uint32(1), c.c_uint16(7)
        screen.write(THING + 0x34, pack('<I', SCENE)), screen.write(SCENE + 0x11C8C, pack('<I', 1)), screen.write(SCENE + 0x4B8, pack('<H', 7))
        assert screen.call(tag, 0, THING) == 1 and native.battleAnnounce(tag, c.byref(battle), c.byref(ended))
        assert (battle.value, ended.value) == (screen.word(SCENE + 0x11C8C), unpack('<H', screen.read(SCENE + 0x4B8, 2))[0]), hex(tag)
    image = screen.read(BASE, 0x68000)
    for _ in range(runs):
        side, place = rng.randrange(2), [rng.randrange(1 << 22) for _ in range(2)]
        state, most, draws = rng.randrange(1 << 16), rng.randrange(1, 1000), [rng.randrange(1 << 32) for _ in range(2)]
        unit, definition = UNITS + 1132 * (3 * side + 1), 0x020C0F8C
        screen.write(SAVE + 0x990 + 888 * side + 0x334, pack('<I', UNITS + 1132 * 3 * side)), screen.write(UNITS + 1132 * 3 * side + 0xD0, pack('<ii', *place))
        before = bytearray(rng.randbytes(1132))
        before[8:12], before[0x5E:0x60], before[0x68:0x6A], before[0x6C:0x6E] = pack('<I', definition), pack('<H', most), pack('<H', side), pack('<H', state)
        screen.write(unit, bytes(before))
        numbers[:] = draws
        assert screen.call(0x020A3CD0, 0, unit) == 1
        p = (c.c_int * 7)(side, *place, state, most, *(c.c_int(d).value for d in draws))
        assert native.battleRevive(image, len(image), definition, 0x020A3CD0, p)
        before[0xD0:0xD8], before[0xB4:0xB8], before[0x6C:0x6E], before[0x64:0x66] = pack('<ii', *p[:2]), pack('<i', p[2]), pack('<H', p[3]), pack('<H', p[4])
        before[0x338:0x33A], before[0x6A:0x6C] = pack('<H', p[5]), pack('<H', p[6])
        assert screen.read(unit, 1132) == before
    print(f'Matched 26 turning arenas, 4 models for a weapon, 2 commands of the announcement and {runs:,} revivals')
