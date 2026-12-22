"""Overlay 1: the sparks that fly to where the text goes on, and the scene's list of events."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn.arm_const import UC_ARM_REG_SP

from screen_harness import Screen

TRAIL, SPRITES, IMAGE, LIST, SCENE = 0x02240000, 0x02250000, 0x02260000, 0x02261000, 0x02270000
CASES = 300


def compare_text_sparks(rom, native, cases=CASES, seed=0x020C701C):
    rng = Random(seed)
    screen = Screen(rom, 1, TRAIL)
    native.sparksNew.restype = c.c_void_p
    free, palettes, made = [], [], []
    signed = lambda value, bits: value - (1 << bits) if value >> bits - 1 else value

    def create(owner, where, x, y):
        priority, palette, table = unpack('<3I', screen.read(screen.arm.reg_read(UC_ARM_REG_SP), 12))
        screen.check((owner, where, priority, table) == (LIST, 0x7000000, 192, 0x020D55BC))
        at = next(a for a in range(SPRITES, SPRITES + 64 * 8, 64) if a not in made)
        made.append(at)
        screen.write(at + 16, pack('<I', palette))
        screen.write(at + 20, pack('<2i', signed(x, 32) << 16, signed(y, 32) << 16))
        return at

    screen.install({0x02042598: lambda value, at, size: screen.write(at, bytes(size)), 0x0201ADD0: create,
                    0x0201B0F8: lambda sprite: made.remove(sprite), 0x02040290: lambda: 0,
                    0x020420C4: lambda a, b, to, n: screen.check((a, n) == (3, 32)) or palettes.append((b, to)),
                    0x0201DB2C: lambda heap, pack_, end, number: screen.check(number == 43) or IMAGE})
    arctangent = (c.c_int16 * 129).from_buffer_copy(screen.read(0x02073580, 258))
    sines = (c.c_int16 * 8192).from_buffer_copy(screen.read(0x0206F47C, 16384))
    out = (c.c_int * 52)()
    updates = arrived = 0
    for case in range(cases):
        made.clear()
        screen.write(TRAIL, bytes(256))
        screen.call(0x020C76F0, TRAIL, LIST, 8)
        trail = c.c_void_p(native.sparksNew())
        x, y = 128, 120
        for frame in range(rng.randrange(40, 140)):
            choice = rng.random()
            if frame == 0 or choice < .08:
                op = 1
                x, y, together = rng.randrange(-20, 300), rng.randrange(-20, 220), rng.randrange(2)
            elif choice < .2:
                op, x, y, together = 1, x + rng.randrange(12), y + rng.randrange(2) * 16, 0
            elif choice < .22:
                op, x, together = 2, rng.randrange(2), 0
            else:
                op = 0
            palettes.clear()
            native.sparksCall(trail, op, x, y, together, arctangent, sines, out)
            if op == 0:
                screen.call(0x020C701C, TRAIL)
                updates += 1
            elif op == 1:
                screen.call(0x020C75E4, TRAIL, x & 0xFFFFFFFF, y & 0xFFFFFFFF, together)
            else:
                screen.call(0x020C750C, TRAIL, x)
            active = screen.word(TRAIL + 4)
            rows, sent = [], []
            for i in range(5):
                at = TRAIL + 40 + 36 * i
                number, frame_, wait = unpack('<B x 2H', screen.read(at, 6))
                px, py, speed, angle, palette, delay, sprite = unpack('<2iiH2BI', screen.read(at + 16, 20))
                assert number == i and palette == 8 + (i + 1) // 2
                place = out[10 * i + 7:10 * i + 9]
                if sprite:
                    assert sprite in made and screen.word(sprite + 16) == palette
                    place = [signed(v & 0xFFFFFFFF, 32) >> 16 for v in unpack('<2i', screen.read(sprite + 20, 8))]
                    arrived += op == 0 and i == 0 and frame_ > 0
                rows += [px, py, frame_, wait, delay, speed, int(bool(sprite)), *place]
                sent.append((IMAGE + 32 * out[10 * i + 9], 0x5000200 + 32 * (4 + (i + 1) // 2)))
            mine = [v for i in range(5) for v in out[10 * i:10 * i + 9]]
            assert mine == rows and out[50:] == [screen.half(TRAIL + 36), active], (case, frame, op, mine, rows)
            assert palettes == (sent if op == 0 and active else []), (palettes, sent)
        native.sparksDelete(trail)

    # The list of events
    toggled, loads = [], []
    screen.install({0x02017344: lambda event: event & 1, 0x020172F8: lambda event, on: toggled.append((event, on)),
                    0x0201E184: lambda *a: loads.append(a[3]) or SCENE + 0x2000, 0x0201FBD0: lambda *a: SCENE + 0x3000,
                    0x02000790: lambda *a: 0, 0x0201FB50: lambda *a: 0})
    screen.write(0x02089AF4, pack('<I', SCENE + 0x4000))
    result = (c.c_int * 3)()
    for case in range(20 * cases):
        event = rng.choice((0, 1, 9, 10, 616, 617, 625, 626, rng.randrange(627)))
        keys = rng.choice((1 << rng.randrange(12), rng.getrandbits(12)))
        screen.write(SCENE, bytes(0xF60)), screen.write(SCENE + 3908, pack('<H', event)), screen.write(0x02084542, pack('<H', keys))
        toggled.clear(), loads.clear()
        after = native.pickEvent(event, keys, result)
        screen.call(0x020BFE5C, SCENE)
        assert after == screen.half(SCENE + 3908), (event, keys)
        assert toggled == [(after, 1 - (after & 1))] * result[0], (toggled, after)
        file = screen.word(0x020D2558 + 4 * after)
        run = result[1] and file != 0xFFFFFFFF
        assert loads == [file] * run and screen.word(SCENE + 36) == run and screen.word(SCENE + 32) == result[2]
    print(f'Matched {updates:,} updates of the sparks beside the text ({arrived:,} at their place) and '
          f'{20 * cases:,} presses in the list of events')
