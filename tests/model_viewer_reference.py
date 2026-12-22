"""Overlay 8: the developer's viewer of the models (Seq_SpeViewer)."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

WORK, TEXT, BUFFER = 0x02140000, 0x02160000, 0x02160100
VIEWER, MODEL = WORK+0x11BA4, WORK+0x11BC8  # the first of five model slots, 532 bytes each
ROTATION = WORK+0x11BFA
DISPLAY, KEYS, STYLUS, PEN = 0x02089C10, 0x02089B70, 0x02089BA0, 0x02089BD4
RESET, PUSH, RUN, AT_ROOT = 0x02010ADC, 0x02010AAC, 0x02010A2C, 0x02010A40
RELOAD, ANIMATE, MENU, SETUP = 0x020AA1B4, 0x020198A4, 0x020AB874, 0x020AB488
TASKS = (0x020A9E18, 0x020A9DB8, 0x020A9DE8, 0x020A9EB8)


def compare_model_viewer(arm, call, native):
    rng = Random(0x9F54)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    events = []

    def stub(uc, pc, size, user):
        if pc == RELOAD:
            stack = uc.reg_read(UC_ARM_REG_SP)
            events.append([0, uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3),
                           *unpack('<3I', uc.mem_read(stack, 12))])
        elif pc == ANIMATE:
            events.append([1, 0, 0, 0, 0, 0, 0])
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (RELOAD, ANIMATE)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((DISPLAY, 224), (KEYS, 24), (STYLUS, 4), (PEN, 48))]
    native.modelViewerCreate.restype = c.c_void_p
    native.modelViewerUpdate.argtypes = [c.c_void_p]*4
    native.modelViewerDestroy.argtypes = [c.c_void_p]
    frames, loads, rows = 0, 0, Counter()
    out, trace = (c.c_int*21)(), (c.c_int*28)()
    for visit in range(120):
        arm.mem_write(WORK, bytes(0x12C00)), arm.mem_write(TEXT, bytes(0x200))
        call(SETUP, WORK)
        arm.mem_write(MODEL, pack('<I', 1))
        arm.mem_write(TEXT+0x2C, pack('<2I', BUFFER, VIEWER))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x401F))
        call(RESET)
        for task in TASKS:
            call(PUSH, task, WORK, 0)
        mine = native.modelViewerCreate()
        held = 0
        pen = True
        for frame in range(1500):
            if rng.random() < 0.15:
                held = rng.choice((0, 0, 16, 32, 64, 128, 256, 512, 1, 2, 4, 4 | 1, 16 | 32, 1 | 512, 2 | 256))
            pressed = held & rng.choice((0, 0xFFFF)) if rng.random() < 0.3 else 0
            if rng.random() < 0.002 and frame > 600:
                pressed |= 8
            if rng.random() < 0.05:
                pen = not pen
            tapped = rng.random() < 0.02
            arm.mem_write(KEYS+10, pack('<3H', held, 0, pressed))
            arm.mem_write(STYLUS, pack('<H', int(pen)))
            arm.mem_write(PEN+2, pack('<H', tapped << 2))
            events.clear()
            call(RUN)
            if call(AT_ROOT) == 1:
                events.append([2, 0, 0, 0, 0, 0, 0])
            call(MENU, 0, TEXT)
            count = native.modelViewerUpdate(mine, (c.c_int*4)(held, pressed, pen, tapped), out, trace)
            mine_events = [list(trace[7*i:7*i+7]) for i in range(count)]
            assert mine_events == events, (visit, frame, mine_events, events)
            settings = [half(VIEWER+2*i) for i in range(16)]
            expected = [half(DISPLAY+108) & 31, half(DISPLAY+220) & 31, settings[0], *settings[1:11],
                        *(half(ROTATION+2*i) for i in range(3)), settings[14], settings[15]]
            assert out[1:19] == expected, (visit, frame, out[1:19], expected)
            assert settings[11:14] == list(out[14:17]), (visit, frame, settings[11:14])
            loads += sum(event[0] == 0 for event in events)
            rows[out[3]] += 1
            frames += 1
            if events and events[-1][0] == 2:
                break
        native.modelViewerDestroy(mine)

    table = unpack('<138H', arm.mem_read(0x020B3384, 276))
    for sheet in range(2):
        for entry in range(69):
            assert native.modelViewerSpecies(sheet, entry) == table[69*sheet+entry], (sheet, entry)
    digits = (c.c_int*3)()
    for value in [*range(0, 1200), 0xFFFF, 54321]:
        arm.mem_write(BUFFER, bytes(8))
        call(0x020AB630, value, BUFFER)
        native.modelViewerDigits(value, digits)
        assert list(digits) == list(unpack('<3H', arm.mem_read(BUFFER, 6))), value
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(rows[row] > 1000 for row in range(5)), rows
    print(f'Matched {frames:,} frames of the model viewer with {loads:,} model changes, 138 species and 1,202 counters')


def compare_model_lineup(arm, call, native):
    """Seq_SpeViewer2: six slots edited on a grid and stored at save+0x1BA0."""
    rng = Random(0xADB9C)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    SAVE, SAVE_POINTER = 0x02180000, 0x02089AF4
    UNLOAD, DETACH, CLEAR, LOAD, PLACE = 0x020AC3BC, 0x020AC4CC, 0x020ACED0, 0x020AC728, 0x020AC664
    GRID, CURSOR_SPRITES, LINE_SETUP = 0x020ADB9C, (0x020AE098, 0x020AE014), 0x020AD710
    events = []

    def stub(uc, pc, size, user):
        if pc == UNLOAD:
            events.append([0, 0, 0, 0, 0, 0, 0])
        elif pc == LOAD:
            stack = uc.reg_read(UC_ARM_REG_SP)
            events.append([1, uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3),
                           *unpack('<3I', uc.mem_read(stack, 12))])
        elif pc == ANIMATE:
            events.append([2, 0, 0, 0, 0, 0, 0])
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    places = (UNLOAD, DETACH, CLEAR, LOAD, PLACE, ANIMATE, *CURSOR_SPRITES)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in places]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((DISPLAY, 224), (KEYS, 24), (STYLUS, 4), (SAVE_POINTER, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.modelLineupCreate.restype = c.c_void_p
    native.modelLineupUpdate.argtypes = [c.c_void_p]*5
    native.modelLineupDestroy.argtypes = [c.c_void_p]
    frames, stores, cells = 0, 0, Counter()
    out, trace = (c.c_int*35)(), (c.c_int*70)()
    for visit in range(80):
        arm.mem_write(WORK, bytes(0x16000)), arm.mem_write(TEXT, bytes(0x200)), arm.mem_write(SAVE, bytes(0x2000))
        call(LINE_SETUP, WORK)
        arm.mem_write(TEXT+0x30, pack('<I', VIEWER))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x401F))
        call(RESET)
        for task in (0x020AC0B0, 0x020AC050, 0x020AC080, 0x020AC150):
            call(PUSH, task, WORK, 0)
        mine = native.modelLineupCreate()
        stored = (c.c_uint16*30)()
        held, pen = 0, True
        for frame in range(2500):
            if rng.random() < 0.12:
                held = rng.choice((0, 0, 1024, 2048, 3072, 16, 32, 64, 128))
            pressed = rng.choice((0, 16, 32, 64, 128, 48, 192, 80)) if rng.random() < 0.15 else 0
            if rng.random() < 0.01:
                pressed |= 4
            if rng.random() < 0.0015 and frame > 1200:
                pressed |= 8
            if rng.random() < 0.05:
                pen = not pen
            arm.mem_write(KEYS+10, pack('<3H', held, 0, pressed))
            arm.mem_write(STYLUS, pack('<H', int(pen)))
            events.clear()
            call(RUN)
            if call(AT_ROOT) == 1:
                events.append([3, 0, 0, 0, 0, 0, 0])
            call(GRID, 0, TEXT)
            count = native.modelLineupUpdate(mine, (c.c_int*3)(held, pressed, pen), stored, out, trace)
            mine_events = [list(trace[7*i:7*i+7]) for i in range(count)]
            assert mine_events == events, (visit, frame, mine_events, events)
            fields = [half(VIEWER+16+2672*slot+2*row) for slot in range(6) for row in range(5)]
            expected = [half(DISPLAY+108) & 31, half(DISPLAY+220) & 31, half(VIEWER), half(VIEWER+2), *fields]
            assert out[1:35] == expected, (visit, frame, out[1:35], expected)
            assert list(stored) == list(unpack('<30H', arm.mem_read(SAVE+0x1BA0, 60))), (visit, frame)
            stores += sum(event[0] == 0 for event in events)
            cells[half(VIEWER)] += 1
            frames += 1
            if events and events[-1][0] == 3:
                break
        native.modelLineupDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert len(cells) == 30, cells
    print(f'Matched {frames:,} frames of the model lineup with {stores} lines stored in the save')
