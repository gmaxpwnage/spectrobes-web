"""Overlay 1: how the planet selection screen starts and what it leaves in the save."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_SP

WORK, SAVE, OBJECT, SCRATCH = 0x02140000, 0x02180000, 0x02190000, 0x021A0000
SAVE_POINTER, PLANET = 0x02089AF4, 0x020D8F0C
ENTER, LEAVE, DISPATCH = 0x020B1760, 0x020B1E70, 0x020B16D4
# 020B1760: allocation, the heap and the work area's buffers.
ENTER_CALLS = (0x02007114, 0x02006E08, 0x02006E20, 0x02042598, 0x02007200, 0x0200A934)
# 020B2A28, 020B2B14 and 020B2C00: the planets, their models and the camera.
BEGIN_CALLS = (0x02011210, 0x02010B1C, 0x020B5D90, 0x020B5068, 0x020B2CAC, 0x020B4F5C, 0x020B4D04, 0x020B46E0,
               0x020B42F8, 0x020B41F8, 0x020B3ADC, 0x020B41B4, 0x020B31A4, 0x020B3068)
# 020B1E70: buffers, models, the screens and the heap.
LEAVE_CALLS = (0x0200A8C4, 0x020BE118, 0x020BE114, 0x020BE0C0, 0x020BE094, 0x020075C4, 0x020074AC, 0x020073B0,
               0x020B27A0, 0x02011074, 0x02006E44)
PLACES = (0x3100, 0x3300, 0x2100, 0x1100, 0x4208, 0x4100, 0x4108, 0x5100, 0x5200, 0x5300, 0x6100, 0x7100, 0x2200)
EVENTS = (152, 618, 153, 10, 197, 230, 0, 1, 617, 619)
FLAGS = (153, 196, 197, 229, 230, 240, 621)


def stub(arm, places, answer=lambda pc: None):
    def hook(uc, pc, size, user):
        result = answer(pc)
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at) for at in places]
    arm.ctl_flush_tb()
    return hooks


def unhook(arm, hooks):
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()


def compare_planet_selection(arm, call, native):
    rng = Random(0x20B1E70)
    try:
        arm.mem_map(0x04000000, 0x1000)
    except Exception:
        pass
    kept = [(at, bytes(arm.mem_read(at, 4))) for at in (SAVE_POINTER, PLANET)]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    out = (c.c_int * 8)()
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))

    hooks = stub(arm, ENTER_CALLS, lambda pc: OBJECT if pc == 0x02007114 else None)
    entries = 0
    for _ in range(4000):
        place = rng.choice((*PLACES, rng.randrange(0x10000), rng.randrange(8) << 12 | rng.randrange(0x100)))
        scene = rng.choice((0, 0, 12, rng.randrange(0x10000)))
        planet, row, column = (rng.randrange(0x10000) for _ in range(3))
        arm.mem_write(SAVE + 0x7A, pack('<H', scene))
        arm.mem_write(SAVE + 0x874, pack('<H', place))
        arm.mem_write(OBJECT + 0x1F9A, pack('<H', planet))
        arm.mem_write(OBJECT + 0x1F9E, pack('<H', column))
        arm.mem_write(OBJECT + 0x1FA6, pack('<H', row))
        call(ENTER, WORK)
        native.planetSelectionEnter(place, scene, planet, row, column, out)
        expected = [half(OBJECT + 0x1F9A), half(OBJECT + 0x1FA6), half(OBJECT + 0x1F9E),
                    unpack('<I', arm.mem_read(WORK + 0x8548, 4))[0], half(SAVE + 0x7A), half(SAVE + 0x7C),
                    unpack('<h', arm.mem_read(OBJECT + 0x1FAA, 2))[0]]
        assert expected == list(out[:7]), (hex(place), scene, expected, list(out[:7]))
        entries += 1
    unhook(arm, hooks)

    # The story entries, run from the dispatch at the end of 020B160C.
    hooks = stub(arm, BEGIN_CALLS)
    stop = 0x023F0000
    arm.mem_write(PLANET, pack('<I', OBJECT))
    arm.mem_write(OBJECT + 0x1D34, pack('<I', SCRATCH))
    starts = (*EVENTS, *(rng.randrange(0x10000) for _ in range(200)))
    for event in starts:
        arm.mem_write(SAVE + 4, pack('<H', event))
        for at in (0x1F9A, 0x1F98, 0x1FA4):
            arm.mem_write(OBJECT + at, pack('<H', 0x55))
        arm.mem_write(OBJECT + 0x1F96, pack('<H', 0x77))
        sp = 0x023FEFF0
        arm.mem_write(sp, pack('<4I', 0, WORK, 0, stop))
        arm.reg_write(UC_ARM_REG_SP, sp)
        arm.reg_write(UC_ARM_REG_R5, WORK)
        arm.emu_start(DISPATCH, stop, count=100000)
        assert arm.reg_read(UC_ARM_REG_PC) == stop
        native.planetSelectionBegin(event, out)
        expected = [half(OBJECT + at) for at in (0x1F96, 0x1F9A, 0x1F98, 0x1FA4)]
        assert expected == list(out[:4]), (event, expected, list(out[:4]))
    unhook(arm, hooks)

    hooks = stub(arm, LEAVE_CALLS)
    flags_in = (c.c_uint32 * 20)()
    location = (c.c_int * 6)()
    exits = 0
    for _ in range(6000):
        mode, chosen = rng.choice((0, 1, 1, 2, 3)), rng.choice((0, 1, 1, 2))
        home = rng.randrange(2)
        event = rng.choice((*EVENTS, rng.randrange(0x10000)))
        bits = [rng.randrange(1 << 32) for _ in range(20)]
        for flag in FLAGS:
            if rng.randrange(2):
                bits[flag // 32] ^= 1 << flag % 32
        place = [rng.randrange(0x10000), rng.choice((12, rng.randrange(0x10000))), rng.randrange(0x10000),
                 *(rng.randrange(-1 << 31, 1 << 31) for _ in range(3))]
        arm.mem_write(PLANET, pack('<I', OBJECT))
        arm.mem_write(OBJECT + 0x1F98, pack('<H', mode))
        arm.mem_write(OBJECT + 0x1F9C, pack('<H', chosen))
        arm.mem_write(WORK + 0x8548, pack('<I', home))
        arm.mem_write(SAVE + 4, pack('<H', event))
        arm.mem_write(SAVE + 8, pack('<20I', *bits))
        arm.mem_write(SAVE + 0x78, pack('<3H', *place[:3]))
        arm.mem_write(SAVE + 0x84, pack('<3i', *place[3:]))
        call(LEAVE, WORK)
        for i, value in enumerate(bits):
            flags_in[i] = value
        for i, value in enumerate(place):
            location[i] = value
        story = native.planetSelectionLeave(mode, chosen, home, flags_in, location, event)
        assert half(SAVE + 4) == story, (event, half(SAVE + 4), story)
        assert list(unpack('<20I', arm.mem_read(SAVE + 8, 80))) == list(flags_in)
        expected = [*unpack('<3H', arm.mem_read(SAVE + 0x78, 6)), *unpack('<3i', arm.mem_read(SAVE + 0x84, 12))]
        assert expected == list(location), (event, expected, list(location))
        assert unpack('<I', arm.mem_read(PLANET, 4))[0] == 0
        exits += story != event
    unhook(arm, hooks)
    for at, data in kept:
        arm.mem_write(at, data)
    print(f"Matched {entries:,} planet selection entries, {len(starts)} story starts and 6,000 exits, {exits:,} of them changing the story")
