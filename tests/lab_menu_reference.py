"""The menus of the lab and the Mobile: the ring of entries, its marker and the map behind it."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack
from types import SimpleNamespace

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R6)

WORK, SPRITES, POOL, DUMMY, TIMES = 0x02140000, 0x02148000, 0x02148200, 0x02149000, 0x0214A000
VIEW = WORK+0x4B8
SAVE, SAVE_POINTER, KEYS, TOUCH, DISPLAY, LEAVING = 0x02180000, 0x02089AF4, 0x020845FC, 0x02075100, 0x02089C10, 0x020E0AD0
ANIMATE, NEXT, SOUND, HIT, NO_CALLBACK = 0x0201CE48, 0x02010A88, 0x0202752C, 0x02098814, 0x0201D2F4
CLOSED = 5
# The addresses of both copies. `state` is where the ring keeps its states, followed by those of a turn and of the way out.
LAB = SimpleNamespace(
    name='lab', mobile=False, map=WORK+0x62C, panel=WORK+0x168C, ring=WORK+0x1754, state=0x13BC, visible=0x170, panel_state=0xC4,
    blink=0xC6, view=0xAC, map_state=0x46, reset=0x020AC610, control=0x020ACD08, scroll=0x020B15CC, show=0x020B0078,
    turn=0x020ADAB4, layout=0x020AFCA0, done=1, counts=(4, 4, 2), turns=((1, 3), (3, 1), (1, 2)), ways_out=8, sounds=(2, 3, 4, 139),
    sprites=((8, 0x020D1074), (12, 0x020D0FA4), (0x30, 0x020D0F94), (0x40, 0x020D0FA4)),
    # Models, pictures, texts and saving the game on the way out.
    ignored=(0x020ADB6C, 0x020AFEEC, 0x020B192C, 0x020B1374, 0x020B13D8, 0x020B1270, 0x020B14BC, 0x020AC9C0, 0x020AD578))
MOBILE = SimpleNamespace(
    name='Mobile', mobile=True, map=WORK+0x620, panel=WORK+0x1678, ring=WORK+0x171C, state=0x13B8, visible=0x164, panel_state=0xA0,
    blink=0xA2, view=0x88, map_state=0x46, reset=0x020B2834, control=0x020B2C3C, scroll=0x020B6E40, show=0x020B5C70,
    turn=0x020B36A8, layout=0x020B5898, done=10, counts=(4, 2), turns=((1, 4), (1, 2)), ways_out=6, sounds=(2, 3, 139),
    sprites=((4, 0x020D2070), (8, 0x020D2000), (0x30, 0x020D0F94), (0x44, 0x020D2000)),
    ignored=(0x020B3748, 0x020B5AE4, 0x020B7188, 0x020B6CF8, 0x020B6D5C, 0x020B6C0C, 0x020B315C))
IGNORED = (0x020198A4, 0x02019B7C, 0x02019568, 0x020965A0, 0x02096440, 0x020381E8, 0x02038200, 0x020165B0)


def compare_lab_menu(arm, call, native):
    compare_ring(arm, call, native, LAB)


def compare_mobile_menu(arm, call, native):
    compare_ring(arm, call, native, MOBILE)


def compare_ring(arm, call, native, menu):
    rng = Random(menu.reset)
    rings = {4: 0, 7: 1, 5: 2, 8: 3, 6: 4, menu.done: CLOSED}
    panel, ring = menu.panel, menu.ring
    sounds, described, under = [], -1, 0

    def stub(uc, pc, size, user):
        r0, r1, r2 = (uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        if pc == SOUND:
            sounds.append(r2)
        elif pc == HIT:
            uc.reg_write(UC_ARM_REG_R0, under >> uc.reg_read(UC_ARM_REG_R6) & 1)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (NEXT, SOUND, HIT, *IGNORED, *menu.ignored)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at & ~1, end=at & ~1) for at in stubbed]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (KEYS, 12), (TOUCH, 68), (DISPLAY, 224), (LEAVING, 16))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SAVE, bytes(0x2000))
    native.labMenuCreate.restype = c.c_void_p
    native.labMenuUpdate.argtypes = [c.c_void_p]*4
    native.labMenuChosen.argtypes = native.labMenuDestroy.argtypes = [c.c_void_p]
    word = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<h', arm.mem_read(at, 2))[0]
    byte = lambda at: arm.mem_read(at, 1)[0]
    frames, left, heard, pages, described_entries = 0, Counter(), Counter(), Counter(), Counter()

    for case in range(400):
        page = rng.choice((0, 0, 1, 1, len(menu.counts)-1))
        turns = rng.choice(menu.turns[page])
        arm.mem_write(WORK, bytes(0x2D00)), arm.mem_write(SPRITES, bytes(0x400)), arm.mem_write(LEAVING, bytes(16))
        arm.mem_write(DUMMY, bytes(64)), arm.mem_write(TIMES, bytes(64))
        call(menu.reset, WORK)
        arm.mem_write(VIEW+0x14C, pack('<2h', page, page)), arm.mem_write(VIEW+0x15C, pack('<I', turns))
        arm.mem_write(VIEW+0x80, pack('<2i', 1, -36864)), arm.mem_write(VIEW+0x90, pack('<i', 9216))
        # Everything has slid in, and the map lies at its middle.
        arm.mem_write(menu.map+0x3C, pack('<I', VIEW)), arm.mem_write(menu.map+menu.map_state, b'\x03\x00')
        arm.mem_write(DISPLAY+136, pack('<2H', 128, 160))
        arm.mem_write(panel+menu.view, pack('<I', VIEW)), arm.mem_write(panel+menu.panel_state, b'\x04')
        arm.mem_write(panel+menu.blink, pack('<h', page))
        arm.mem_write(SPRITES, pack('<2I', 4, POOL))
        for i, ((at, script), (x, y)) in enumerate(zip(menu.sprites, ((128, 96), (128, 96), (256, -2), (128, 172)))):
            sprite = POOL+76*i
            arm.mem_write(sprite, pack('<3I', NO_CALLBACK, NO_CALLBACK, script+8))
            arm.mem_write(sprite+0x14, pack('<2i', x << 16, y << 16)), arm.mem_write(sprite+36, pack('<H', 2))
            arm.mem_write(panel+at, pack('<I', sprite))
        for i in range(5):
            at = ring+400*i
            arm.mem_write(at+0x18C, pack('<I', 0x4999)), arm.mem_write(at+0x95C, pack('<I', 0x4999))
            arm.mem_write(at+0x11C, pack('<I', TIMES+4*i)), arm.mem_write(at+0x13C, pack('<I', DUMMY)), arm.mem_write(at+0x92C, pack('<I', DUMMY))
        arm.mem_write(ring+0x10EC, pack('<I', DUMMY)), arm.mem_write(ring+menu.state, b'\x04')
        call(menu.layout, ring)
        described = -1
        mine = native.labMenuCreate(menu.mobile, page, turns)
        down, released, x, y, idle = False, False, 0, 0, rng.choice((0.3, 0.02, 0.005))
        calm = rng.random() < 0.5

        for frame in range(1500):
            ready = described >= 0
            before = down
            down = rng.random() < 0.85 if down else rng.random() < 0.3 if released else rng.random() < (idle if ready or not calm else 0.01)
            pressed, released = down and not before, before and not down
            if pressed:
                under = 0
                where = rng.random()
                x, y = rng.randrange(256), rng.randrange(192)
                if where < 0.5:
                    under = 1 << rng.randint(1, menu.counts[page]) | (1 << rng.randint(1, menu.counts[page]) if rng.random() < 0.1 else 0)
                elif where < 0.8:
                    x, y = rng.randrange(60, 197), rng.randrange(148, 192)
                elif where < 0.85:
                    x, y = rng.randrange(196, 256), rng.randrange(0, 26)
                reach = rng.choice((0, 3, 12, 60))
            elif down or released and rng.random() < 0.3:
                x, y = max(0, min(x+rng.randint(-reach, reach), 255)), max(0, min(y+rng.randint(-reach, reach), 191))
            buttons = (rng.random() < idle*0.3) | (rng.random() < idle*0.2) << 1
            held = rng.choice((16, 32, 48)) if rng.random() < idle else 0
            arm.mem_write(KEYS+4, pack('<2H', held, buttons))
            arm.mem_write(TOUCH, pack('<I', 1)), arm.mem_write(TOUCH+0x14, pack('<2I', down, before)), arm.mem_write(TOUCH+0x2C, pack('<2i', x, y))
            sounds.clear()
            call(menu.control, WORK)
            visible = word(VIEW+menu.visible)
            described = -1 if not visible else byte(VIEW+0x151) if described < 0 else described
            call(menu.scroll, menu.map)
            call(menu.show, panel)
            call(menu.turn, ring)
            # The glow of each entry moves on, up to its end.
            if byte(ring+menu.state) not in (9, 10):
                for i in range(5):
                    at = ring+400*i+0x114
                    if word(at+0x10) & 1:
                        arm.mem_write(TIMES+4*i, pack('<i', min(word(TIMES+4*i)+word(at+0x18), 36863)))
            call(ANIMATE, SPRITES)

            data = (c.c_int*9)(x, y, pressed, released, buttons & 1, buttons >> 1, held >> 5, held >> 4 & 1, under)
            got, state = (c.c_int*16)(), (c.c_int*19)()
            size = native.labMenuUpdate(mine, data, got, state)
            page = half(VIEW+0x14E)
            entries = range(1, menu.counts[page]+1)
            mark = word(panel+menu.sprites[1][0])
            expected = [rings[byte(ring+menu.state)], page, byte(VIEW+0x150), byte(VIEW+0x151), described,
                        word(mark+0x14) >> 16, word(mark+0x18) >> 16, *unpack('<2H', arm.mem_read(DISPLAY+136, 4))]
            assert got[:size] == sounds, (case, frame, data[:], got[:size], sounds)
            assert state[:9] == expected, (case, frame, data[:], state[:9], expected)
            frames += 1
            heard.update(sounds)
            described_entries[page, described] += 1
            if expected[0] == CLOSED:
                assert native.labMenuChosen(mine) == unpack('<H', arm.mem_read(LEAVING, 2))[0], (case, frame)
                left[page, native.labMenuChosen(mine)] += 1
                break
            expected = [word(ring+400+0x48), word(VIEW+0x84)]
            assert state[9:11] == expected, (case, frame, state[9:11], expected)
            for layer in (0, 0x7D0):
                at = [ring+layer+400*i for i in entries]
                expected = [unpack('<H', arm.mem_read(one+0x180, 2))[0] for one in at]
                assert state[11:11+len(at)] == expected, (case, frame, state[11:15], expected)
                expected = [word(one+0x18C) != 0x4999 for one in at]
                assert [bool(one) for one in state[15:15+len(at)]] == expected, (case, frame, state[15:], expected)
            pages[page] += 1
        native.labMenuDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert len(left) >= menu.ways_out and all(heard[sound] > 50 for sound in menu.sounds), (left, heard, described_entries)
    print(f'Matched {frames:,} frames of the {menu.name} menu with {heard[139]:,} turns of its ring and {sum(left.values())} ways out')
