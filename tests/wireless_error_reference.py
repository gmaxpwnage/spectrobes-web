"""Overlay 7: the screen after a failed wireless game and the developer's page of the font."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R3

WORK, SAVE = 0x02140000, 0x02180000
DISPLAY, KEYS, SAVE_POINTER, FLAGS, FRAME = 0x02089C10, 0x02089B70, 0x02089AF4, 0x020844E8, 0x027FFC3C
RESET, PUSH = 0x02010ADC, 0x02010AAC
SCROLLS = 0x02089C2E, 0x02089C9E  # two background offsets of the display copy (020CB6A0)
LINK_STATE, END, CANCEL, RESET_LINK, CHANGE = 0x02025D64, 0x02024FC8, 0x0202514C, 0x02025058, 0x020200F4
LEAVE = 0x02020054
# Sprites, texts, models and the camera that the frame only draws.
DRAWING = (0x0201D9A8, 0x0201D64C, 0x02042140, 0x0201CE48, 0x0201BE0C, 0x0201CC70, 0x0201BBA8, 0x0201CF04,
           0x0201BEC8, 0x0203C060, 0x0203BED0, 0x02017E0C, 0x02019568, 0x020198A4, 0x02019B7C)
TEXTS = (0x0201E294, 0x0201E3C4, 0x020426A4, 0x02020E08, 0x02006424, 0x02020E98)


def stub(arm, places, answer):
    def hook(uc, pc, size, user):
        result = answer(pc, uc)
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at) for at in places]
    arm.ctl_flush_tb()
    return hooks


def unhook(arm, hooks, kept):
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()


def keep(arm):
    return [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (DISPLAY, 224), (KEYS, 24), (FLAGS, 4))]


def frame_page(arm):
    try:
        arm.mem_map(0x027FF000, 0x1000)
    except Exception:
        pass


def compare_wireless_error(arm, call, native):
    rng = Random(0xCCB8C)
    frame_page(arm)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    events, state = [], [0]

    def answer(pc, uc):
        if pc == LINK_STATE:
            return state[0]
        if pc == END:
            events.append(0)
        elif pc == CANCEL:
            events.append(0x100)
        elif pc == RESET_LINK:
            events.append(0x200)
        elif pc == CHANGE:
            events.append(uc.reg_read(UC_ARM_REG_R0))
        return None

    hooks = stub(arm, (LINK_STATE, END, CANCEL, RESET_LINK, CHANGE, *DRAWING), answer)
    kept = keep(arm)
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.wirelessErrorCreate.restype = c.c_void_p
    native.wirelessErrorUpdate.argtypes = [c.c_void_p]*5
    native.wirelessErrorDestroy.argtypes = [c.c_void_p]
    frames, ends, seen = 0, Counter(), Counter()
    for visit in range(400):
        kind = visit % 7
        arm.mem_write(WORK, bytes(0x800)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(DISPLAY, bytes(224))
        flags = rng.randrange(1 << 16)
        save = [rng.randrange(2), rng.randrange(2), flags, rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(2)]
        arm.mem_write(SAVE+0x1B60, pack('<3I', kind, save[0], save[1]))
        arm.mem_write(FLAGS, pack('<I', flags))
        arm.mem_write(SAVE+0x163C, pack('<2I', save[3], save[4])), arm.mem_write(SAVE+0x194C, pack('<I', save[5]))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x401F))
        call(RESET)
        for task in (0x020CCEEC, 0x020CCD9C, 0x020CCDF0, 0x020CCF8C):
            call(PUSH, task, WORK, 0)
        mine = native.wirelessErrorCreate(kind)
        native_save = (c.c_uint*6)(*save)
        out, trace = (c.c_int*3)(), (c.c_uint*8)()
        patience = rng.choice((0.02, 0.2, 0.6))
        left = 0
        scrolls = [0, 0]
        for frame in range(400):
            state[0] = rng.choice((0, 1, 2, 3, 4, 8, 9, 10, 11)) if rng.random() < patience else rng.choice((1, 3, 3, 8))
            pressed = rng.randrange(4) if rng.random() < 0.08 else 0
            counter = rng.randrange(1 << 32)
            arm.mem_write(KEYS+14, pack('<H', pressed)), arm.mem_write(FRAME, pack('<I', counter))
            events.clear()
            call(0x020CCB8C, WORK)
            count = native.wirelessErrorUpdate(mine, (c.c_int*3)(state[0], pressed, counter), native_save, out, trace)
            moved = [half(at) for at in SCROLLS]
            mine_trace = [t for t in trace[:count] if t not in (0x300, 0x301)]
            for i in (0, 1):
                scrolls[i] += sum(t == 0x300 + i for t in trace[:count])
            assert mine_trace == events, (visit, frame, mine_trace, events)
            assert scrolls == moved, (visit, frame, scrolls, moved)
            levels = [half(DISPLAY+108) & 31, half(DISPLAY+220) & 31]
            expected = [*levels, word(SAVE+0x1B64), word(SAVE+0x1B68), word(FLAGS), word(SAVE+0x163C)]
            assert [*out[1:3], *native_save[:4]] == expected, (visit, frame, [*out[1:3], *native_save[:4]], expected)
            seen[out[0]] += 1
            frames += 1
            if events and events[-1] in (0x0207495C, 0x02074650):
                left += 1
                if left == 3:
                    ends[kind] += 1
                    break
        native.wirelessErrorDestroy(mine)

    # The texts: 020CC644 with the drawing stubbed.
    shown = []

    def texts(pc, uc):
        if pc == 0x02020E08:
            shown.append(uc.reg_read(UC_ARM_REG_R1))
        elif pc == 0x0201E294:
            shown.append(uc.reg_read(UC_ARM_REG_R3))
        return 0

    unhook(arm, hooks, [])
    hooks = stub(arm, TEXTS, texts)
    for kind in range(7):
        for choice in range(3):
            arm.mem_write(SAVE+0x1B60, pack('<I', kind)), arm.mem_write(SAVE+0x1948, pack('<I', choice))
            shown.clear()
            call(0x020CC644, WORK)
            got = (c.c_uint*2)()
            native.wirelessErrorTexts(kind, choice, got)
            assert shown[-1] == got[0] and shown[2] == got[1] and shown[6] == got[1], (kind, choice, shown, got[:])
    unhook(arm, hooks, kept)
    assert all(seen[task] for task in range(5)) and ends[1] == 0 and all(ends[k] > 20 for k in (0, 2, 3, 4, 5, 6)), (seen, ends)
    print(f'Matched {frames:,} frames of 400 wireless error screens, {sum(ends.values())} of them leaving, and 21 texts')


def compare_font_viewer(arm, call, native):
    rng = Random(0xCDA44)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    table = unpack('<576H', arm.mem_read(0x020E8A00, 1152))
    events, codes = [], []

    def answer(pc, uc):
        if pc == LEAVE:
            events.append(-1)
        elif pc == 0x020CDD98:
            events.append(word(WORK+0x1794))
        return 0

    hooks = stub(arm, (LEAVE, 0x020CDD98, *DRAWING), answer)
    kept = keep(arm)
    native.fontViewerCreate.restype = c.c_void_p
    native.fontViewerUpdate.argtypes = [c.c_void_p, c.c_int, c.c_void_p, c.c_void_p]
    native.fontViewerDestroy.argtypes = [c.c_void_p]
    frames = pages = 0
    for visit in range(60):
        arm.mem_write(WORK, bytes(0x1800))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x401F))
        call(RESET)
        for task in (0x020CDC5C, 0x020CDBF8, 0x020CDCFC):
            call(PUSH, task, WORK, 0)
        mine = native.fontViewerCreate()
        out, trace = (c.c_int*4)(), (c.c_int*4)()
        for frame in range(800):
            pressed = (1 if rng.random() < 0.3 else 0) | (2 if rng.random() < 0.004 else 0)
            arm.mem_write(KEYS+14, pack('<H', pressed))
            events.clear()
            call(0x020CDA44, WORK)
            count = native.fontViewerUpdate(mine, pressed, out, trace)
            assert trace[:count] == events, (visit, frame, trace[:count], events)
            expected = [half(DISPLAY+108) & 31, half(DISPLAY+220) & 31, word(WORK+0x1794)]
            assert out[1:] == expected, (visit, frame, out[1:], expected)
            pages += sum(event >= 0 for event in events)
            frames += 1
            if -1 in events:
                break
        native.fontViewerDestroy(mine)

    # The page itself: 020CDD98 converts each character with 020120BC and draws it twice.
    unhook(arm, hooks, [])

    def drawn(pc, uc):
        if pc == 0x020120BC:
            codes.append(half(uc.reg_read(UC_ARM_REG_R0)))
        return 0

    hooks = stub(arm, (0x020120BC, *TEXTS), drawn)
    for page in range(36):
        arm.mem_write(WORK+0x1794, pack('<I', page))
        codes.clear()
        call(0x020CDD98, WORK)
        assert codes == [code for code in table[16*page:16*page+16] if code], (page, codes)
    unhook(arm, hooks, kept)
    print(f'Matched {frames:,} frames of the font viewer with {pages:,} pages turned, and its 36 pages')
