"""The rings of lights, custom parts and chambers in the incubator."""
import ctypes as c
from collections import Counter, namedtuple
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2

WORK, SAVE = 0x02140000, 0x02180000
PEN, KEYS, SAVE_POINTER, SIN_COS = 0x02089BD4, 0x020845FC, 0x02089AF4, 0x0206F47C
SOUND, RADIUS, UNDER_PEN = 0x0202752C, 0x02022E44, 0x020AC480
# The room's lights for the new chamber, and closing a scene.
IGNORED = (0x020981E0, 0x020980AC, 0x02010A88)
TURN_SOUND, ACCEPT_SOUND = 139, 2
NONE, TURNED, ACCEPTED = range(3)
NO_PEN, DOWN, MOVE, UP = range(4)
COUNT, CAN_WEAR = WORK+0x13210, WORK+0x132A0
Screen = namedtuple('Screen', 'setup menu turn ring entries chosen target width turning')
SCREENS = (
    Screen(0x020A4D3C, 0x020A4078, 0x020A53C0, 0x11F10, 0x11F20, 0x11F0A, 0x11F0C, 'h', 0x11F1C),
    Screen(0x020AA4E0, 0x020A942C, 0x020AAF74, 0x11F0C, 0x11F18, 0x11F09, 0x11F0A, 'b', 0x11FCC),
    Screen(0x020ACC38, 0x020ABB6C, 0x020AD510, 0x11F10, 0x11F1C, 0x11F0A, 0x11F0C, 'h', 0x133D8))
LIGHT, PART, ROOM = range(3)
LAMPS, LAMP_FRAMES = WORK+0x1200C, WORK+0x13E00


def compare_ring_menus(arm, call, native):
    rng = Random(0x2149)
    sounds, under, asked = [], -1, 0

    def stub(uc, pc, size, user):
        nonlocal asked
        result = 0
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == RADIUS:
            result = 6*0x4000
        elif pc == UNDER_PEN:
            result, asked = int(asked == under), asked+1
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (SOUND, RADIUS, UNDER_PEN, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((PEN, 48), (KEYS, 8))]
    table = bytes(arm.mem_read(SIN_COS, 16384))
    native.ringCreate.restype = c.c_void_p
    native.ringDestroy.argtypes = [c.c_void_p]
    native.ringOpen.argtypes = [c.c_void_p, c.c_int]
    native.ringUpdate.argtypes = [c.c_void_p, c.c_int, c.c_void_p]
    native.ringRead.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_void_p]
    frames, seen, fronts = 0, Counter(), set()

    for case in range(180):
        kind = case % 3
        screen = SCREENS[kind]
        entries = rng.randrange(4) if kind == PART else 4
        arm.mem_write(WORK, bytes(0x14000))
        arm.mem_write(COUNT, pack('<H', entries)), arm.mem_write(CAN_WEAR, b'\1\1\1')
        call(screen.setup, WORK)
        arm.mem_write(WORK+screen.target, pack('<'+screen.width, -1))
        mine = native.ringCreate(kind, entries)
        if kind == ROOM:
            chamber = rng.randrange(4)
            call(0x020AC30C, WORK, 8, 0xFFFFFFFF, chamber+4)
            # 020ABC50 does this at the end of the fade.
            arm.mem_write(WORK+0x11F0A, pack('<h', chamber)), arm.mem_write(WORK+0x11F0E, pack('<h', chamber))
            native.ringOpen(mine, chamber)
            for i in range(4):
                arm.mem_write(LAMPS+632*i+0x124, pack('<I', LAMP_FRAMES+4*i))
        x = y = held = steps = 0
        for frame in range(500):
            # The pen taps, drags or swipes. The buttons are used in between.
            before = x
            accept = left = right = False
            if not held:
                action = rng.random()
                pen = DOWN if action < 0.12 else NO_PEN
                if pen == DOWN:
                    x, y = rng.choice(((128, 108), (184, 86), (128, 46), (72, 86), (128, 136), (128, 64), (192, 72),
                                       (64, 72), (rng.randrange(256), rng.randrange(192))))
                    edges = [side*(radius+over) for side in (-1, 1) for radius in (16, 24, 32) for over in (0, 1)]
                    near = range(-33, 34)
                    x, y = x+rng.choice(rng.choice((edges, near))), y+rng.choice(rng.choice((edges, near)))
                    held, steps = True, rng.randrange(5)
                    under = rng.randrange(-1, 4)
                else:
                    left, right = rng.random() < 0.05, rng.random() < 0.05
                    accept = rng.random() < 0.03
            elif steps:
                pen, steps = MOVE, steps-1
                x += rng.choice((0, rng.randrange(-6, 7), rng.randrange(-20, 21)))
            else:
                pen, held = UP, False
            arm.mem_write(PEN+2, pack('<H', (0, 5, 3, 8)[pen]))
            arm.mem_write(PEN+32, pack('<6h', before, y, pen > DOWN, 0, x, y))
            arm.mem_write(KEYS+4, pack('<2H', right << 4 | left << 5, accept))
            sounds.clear()
            asked = 0
            if kind == LIGHT:
                arm.mem_write(WORK+0x11F02, b'\1')
            call(screen.menu, WORK)
            if kind == ROOM:
                for i in range(4):
                    playing, _, speed = unpack('<2Ii', arm.mem_read(LAMPS+632*i+0x12C, 12))
                    if playing & 1:
                        at = unpack('<i', arm.mem_read(LAMP_FRAMES+4*i, 4))[0]
                        arm.mem_write(LAMP_FRAMES+4*i, pack('<i', max(0, min(24576, at+speed))))
                call(0x020AC5EC, WORK)
            call(screen.turn, WORK+screen.ring)
            event = native.ringUpdate(mine, entries, (c.c_int*8)(pen, x, y, x-before, left, right, accept, under))
            wanted = ACCEPTED if ACCEPT_SOUND in sounds else TURNED if TURN_SOUND in sounds else NONE
            assert event == wanted, (case, frame, kind, event, sounds)
            expected = [unpack('<'+screen.width, arm.mem_read(WORK+screen.chosen, 1 if kind == PART else 2))[0],
                        int(arm.mem_read(WORK+screen.turning, 1)[0] != 0)]
            for i in range(entries):
                entry = bytes(arm.mem_read(WORK+screen.entries+60*i, 60))
                expected += [unpack_from('<H', entry, 4)[0], *unpack_from('<3i', entry, 32)]
            got = (c.c_int*(2+4*entries))()
            native.ringRead(mine, entries, table, got)
            assert got[:] == expected, (case, frame, kind, entries, got[:], expected)
            seen[kind, event] += 1
            fronts.add((kind, entries, expected[0]))
            frames += 1
        native.ringDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[kind, event] > 20 for kind in range(3) for event in (TURNED, ACCEPTED)), seen
    assert len(fronts) >= 4+1+1+2+3+4, fronts
    print(f'Matched {frames:,} frames of three rings in the incubator')


def compare_custom_parts(arm, call, native):
    rng = Random(0x9A27)
    kept = bytes(arm.mem_read(SAVE_POINTER, 4))
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    changes = 0
    for case in range(2000):
        arm.mem_write(WORK+0x11F00, bytes(0x1500))
        counts = bytes(rng.choice((0, 0, 1, rng.randrange(1, 99), 99)) for _ in range(140))
        arm.mem_write(SAVE+0x1478, counts)
        species = rng.choice((rng.randrange(101, 123), rng.randrange(201, 223), 223, 224))
        worn = rng.randrange(3)
        arm.mem_write(WORK+0x13209, bytes((species,))), arm.mem_write(WORK+0x13212, bytes((worn,)))
        call(0x020AA3DC, WORK)
        shown = [part for part, count in enumerate(arm.mem_read(WORK+0x1321C, 3)) if count]
        parts = (c.c_uint8*3)()
        found = native.partsToWear(counts, species, parts)
        assert parts[:found] == shown and unpack('<H', arm.mem_read(COUNT, 2))[0] == found, (case, species)
        if not found:
            continue
        chosen = rng.randrange(found)
        arm.mem_write(WORK+0x13220, bytes(shown)), arm.mem_write(WORK+0x11F09, bytes((chosen,)))
        call(0x020A9B38, WORK)
        mine = (c.c_uint8*140).from_buffer_copy(counts)
        native.exchangePart(mine, species, worn, shown[chosen])
        assert bytes(mine) == bytes(arm.mem_read(SAVE+0x1478, 140)), (case, species, worn, shown[chosen])
        assert bytes(arm.mem_read(SAVE+0x1BF8, 2)) == bytes((2, shown[chosen]))
        changes += 1
    arm.mem_write(SAVE_POINTER, kept)
    print(f'Matched {changes:,} changes of a custom part')
