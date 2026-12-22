"""The list of cubes: the grid, picking up and dropping, the text, the models and the way out."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

WORK, SAVE, POOL, CLOCKS, WORDS, DUMMY, PALETTES = 0x02140000, 0x02180000, 0x02148000, 0x0214A000, 0x0214B000, 0x0214C000, 0x0214D000
TEXT, SPRITES, MODELS, VIEW = WORK+0x4B8, WORK+0x714, WORK+0x7C0, WORK+0xDEC
STAND, RING, FLAGS = MODELS+0x150, MODELS+748, VIEW+0x14C
SAVE_POINTER, KEYS, TOUCH, DISPLAY, TEXTS, FOUND = 0x02089AF4, 0x020845FC, 0x02075100, 0x02089C10, 0x020DACD8, 0x020E0CA0
PREPARE, CONTROLS, SHOW_TEXT, SHOW_SPRITES, SHOW_MODELS, ENTER, SCROLL, MARK = (
    0x020BCC78, 0x020BD6B0, 0x020BFEA4, 0x020BF604, 0x020BE0CC, 0x020BD244, 0x020BCF38, 0x020BFD04)
OPEN, LEAVE, CLOSE, LAST = 0x020BD5F8, 0x020BD44C, 0x020BD544, 0x020BD6AC  # The phases.
END_PHASE, PUSH_PHASE, SOUND, FLAG, LOAD_TEXT, FIND_TEXT, OPACITY = 0x02010A88, 0x02010AAC, 0x0202752C, 0x02017344, 0x020231E4, 0x020231A0, 0x0202F084
CLEAR, TITLE, WRITE, TINT, TINT_LEVEL, TINT_END = 0x020C01CC, 0x020C03A4, 0x020C0454, 0x020C06F8, 0x020C07CC, 0x020C0A24
LOAD, LOAD_PACKED, ATTACH_CLIP, ADVANCE = 0x0201DB2C, 0x0201E184, 0x0201A188, 0x020198A4
IGNORED = (0x0201FB50, 0x020426A4, 0x02006424, 0x02021C3C, 0x020215E4, 0x02020E98, 0x020234D0, 0x02022CA0, 0x020223B0, 0x02022454,
           0x02023614, 0x02022D14, 0x02022270, 0x02022310, 0x0202F310, 0x020BF230, 0x020BF3A0, 0x0201A594, 0x0201A3F0, 0x020196C4,
           0x0201A144, 0x0201A288, 0x0201A2E0, 0x02019B7C, 0x0201D1C8)
CUBE_FLAGS = (*range(313, 333), 238, 333)
HIDDEN = 256  # Below the screen.
BROWSING, UNFOLDING, READING, LEAVING, CLOSED = 3, 4, 6, 8, 10


def pen_plan(rng, state, may_leave):
    """What the player does next, as places of the pen for some frames."""
    edge = lambda at, half: at+rng.choice((-half-1, -half, half-1, half, 0, 0, 0))
    place = lambda: (rng.randrange(256), rng.randrange(192))
    tap = lambda x, y, hx, hy: [(edge(x, hx), edge(y, hy), True)]*rng.randrange(1, 3)
    pause = [(0, 0, False)]*rng.randrange(1, 12)
    if state == READING:
        return (tap(136, 16, 16, 16) if rng.random() < 0.7 else [(*place(), True)])+pause
    if state != BROWSING:
        return [(*place(), rng.random() < 0.1)]+pause
    what = rng.random()
    if may_leave and what < 0.3:
        return tap(236, 16, 28, 12)+pause
    if what < 0.12:
        return tap(251, 42, 6, 4)+pause
    if what < 0.24:
        return tap(249, 184, 4, 4)+pause
    if what < 0.4:
        x, y = edge(251, 6), edge(113, 66)
        if rng.random() < 0.3:  # Just too far for the bubble of a cube in the first row.
            return [(x, rng.choice((76, 97, 136)), True)]*2+pause
        return [(x, y+rng.randrange(-9, 10)*i, True) for i in range(rng.randrange(2, 12))]+pause
    if what < 0.45:
        return [(*place(), True)]+pause
    x = rng.choice((rng.randrange(239), 0, 238, 239))
    y = rng.choice((*[rng.randrange(45, 191)]*3, 44, 45, 190, 191))
    end = (edge(24, 16), edge(16, 16)) if rng.random() < 0.6 else place()
    return [(x, y, True)]*rng.randrange(1, 14)+[(*end, True)]*rng.randrange(0, 5)+[(*end, False)]+pause*rng.randrange(1, 4)


def compare_cube_list(arm, call, native):
    rng = Random(0xC0BE)
    events, phases = [], []
    found = pages = 0
    word = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    byte = lambda at: arm.mem_read(at, 1)[0]

    def advance(clip, length):
        at = word(clip+0x11C)
        if at and word(clip+0x124) & 1:
            time = word(at)+word(clip+0x12C)
            if time >= length*4096:
                time = 0 if word(clip+0x124) & 2 else length*4096-1
            arm.mem_write(at, pack('<i', time))

    def stub(uc, pc, size, user):
        r0, r1, r2, r3 = (uc.reg_read(at) for at in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        result = None
        if pc == CLEAR:
            return events.append((4, 0, 0))
        if pc == TITLE:
            return events.append((2, byte(VIEW+0x160), 0))
        if pc == TINT_LEVEL:
            return uc.reg_write(UC_ARM_REG_PC, TINT_END)
        if pc == TINT:
            tints.append((r1-PALETTES, r2-PALETTES))
            return
        if pc == WRITE:
            if word(TEXT+0x30) == 2:
                events.append((3, byte(VIEW+0x160), word(TEXTS+2*24+0x14)//2))
            result = 0
            arm.mem_write(TEXT+0x254, b'\x01')
        elif pc == END_PHASE:
            phases.pop()
        elif pc == PUSH_PHASE:
            phases.append(r0)
        elif pc == SOUND:
            events.append((0, r2, 0))
        elif pc == FLAG:
            result = found >> CUBE_FLAGS.index(r0) & 1
        elif pc == LOAD_TEXT:
            events.append((1, r1, 0))
            uc.mem_write(VIEW+0x256, pack('<H', pages))
        elif pc == FIND_TEXT:
            result = WORDS
        elif pc == OPACITY:
            result = 15 if r1 else 31
        elif pc in (LOAD, LOAD_PACKED):
            result = DUMMY
        elif pc == ATTACH_CLIP:
            clock = CLOCKS+(r2-MODELS)
            uc.mem_write(r2+8, pack('<I', clock)), uc.mem_write(clock, bytes(4))
        elif pc == ADVANCE:
            advance(STAND, 46)
            for ring in (RING, RING+412):
                advance(ring, 21 if byte(RING+0x195) == 0 else 31)
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    tints = []
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (
        END_PHASE, PUSH_PHASE, SOUND, FLAG, LOAD_TEXT, FIND_TEXT, OPACITY, CLEAR, TITLE, WRITE, TINT, TINT_LEVEL,
        LOAD, LOAD_PACKED, ATTACH_CLIP, ADVANCE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (KEYS, 12), (TOUCH, 68), (DISPLAY, 224), (TEXTS, 72), (FOUND, 4), (0x020E0AD0, 16))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(WORDS, pack('<2H', 1, 0xFFFE)*200)
    native.cubeListCreate.restype = c.c_void_p
    native.cubeListUpdate.argtypes = [c.c_void_p]*4
    native.cubeListDestroy.argtypes = [c.c_void_p]
    frames, closed, hung, states, told = 0, 0, 0, Counter(), Counter()
    colors = {(0x200, 0x400): 0, (0, 0x400): 1, (0, 0x200): 2}

    for case in range(150):
        found = rng.choice((0x3FFFFF, rng.getrandbits(22), rng.getrandbits(22) | rng.getrandbits(22), rng.getrandbits(20), 0))
        unread = rng.getrandbits(22)
        arm.mem_write(WORK, bytes(0x1100)), arm.mem_write(SAVE+0x1600, pack('<I', unread))
        arm.mem_write(POOL, bytes(0x1000)), arm.mem_write(CLOCKS, bytes(0x1000)), arm.mem_write(DISPLAY, bytes(224))
        call(PREPARE, WORK)
        # What the first steps of the text, the sprites and the models leave behind.
        arm.mem_write(DISPLAY+108, pack('<H', 0x401F)), arm.mem_write(DISPLAY+220, pack('<H', 0x401F))
        arm.mem_write(DISPLAY+134, pack('<H', 218)), arm.mem_write(DISPLAY+138, pack('<H', 266))
        arm.mem_write(TEXT+0x34, pack('<3I', PALETTES, PALETTES+0x200, PALETTES+0x400))
        arm.mem_write(TEXT+0x254, b'\x01'), arm.mem_write(TEXT+0x248, pack('<H', 1))
        for i in range(36):
            arm.mem_write(SPRITES+4+4*i, pack('<I', POOL+0x60*i))
        arm.mem_write(POOL+0x60*2+0x14, pack('<I', 256 << 16)), arm.mem_write(POOL+0x60*3+0x18, pack('<I', 47 << 16))
        arm.mem_write(SPRITES+0xA8, b'\x01'), arm.mem_write(MODELS+0x624, b'\x0A'), arm.mem_write(VIEW+0x151, b'\x01')
        for i in (0x11C, 0x13C, 0x17C):
            arm.mem_write(STAND+i, pack('<I', CLOCKS+0x800+i))
        call(MARK, SPRITES)
        phases[:] = LAST, CLOSE, LEAVE, OPEN
        mine = native.cubeListCreate(found, unread)
        leave_at, plan, before, state, stuck = rng.randrange(200, 1600), [], False, [0], 0

        for frame in range(6000):
            pages = rng.randrange(1, 5)
            plan = plan or pen_plan(rng, state[0], frame > leave_at)
            x, y, down = plan.pop(0)
            y = max(0, min(191, y))
            back = frame > leave_at+40 and rng.random() < 0.05
            if state[0] != LEAVING and frame < leave_at and down and x >= 208 and y < 28 and not before:
                down = False  # Not yet.
            arm.mem_write(KEYS+4, pack('<2H', back << 1, back << 1))
            arm.mem_write(TOUCH, pack('<I', 1)), arm.mem_write(TOUCH+0x14, pack('<2I', down, before)), arm.mem_write(TOUCH+0x2C, pack('<2i', x, y))
            before = down
            events.clear()
            call(phases[-1], WORK)
            for step, at in ((CONTROLS, WORK), (SHOW_TEXT, TEXT), (SHOW_SPRITES, SPRITES), (SHOW_MODELS, MODELS), (ENTER, WORK), (SCROLL, WORK)):
                call(step, at)
                for tint in tints:
                    events.append((5, colors[tint], word(TEXT+0x244) >> 1))
                tints.clear()
            data, got, state = (c.c_int*5)(x, y, down, back, pages), (c.c_int*64)(), (c.c_int*24)()
            size = native.cubeListUpdate(mine, data, got, state)
            frames += 1
            states[state[0]] += 1
            white = half(DISPLAY+108) & 31
            if not phases:
                assert state[:2] == [CLOSED, white] == [CLOSED, 31], (case, frame, state[:2])
                closed += 1
                break
            expected = byte(VIEW+0x150)
            if phases[-1] == CLOSE:
                expected = 9
            elif byte(MODELS+0x624) == 10 and expected < 2:
                expected = 0
            flags, scroll = word(FLAGS), half(DISPLAY+134)-218
            sprite = lambda i: tuple(v >> 16 for v in unpack('<2i', arm.mem_read(POOL+0x60*i+0x14, 8)))
            marks, shown, first = 0, 0, scroll//48
            for i in range(20):
                at, cube = sprite(16+i), first*5+i
                shown |= 1 << cube
                if at[1] != HIDDEN:
                    assert at == (16+i % 5*48, 49-scroll % 48+i//5*48), (case, frame, i, at)
                    marks |= 1 << cube
            state_there = [
                expected, white, scroll, sprite(3)[1], marks, byte(VIEW+0x160), flags & 0x80 != 0 or not flags & 2, word(VIEW+0x16C), word(VIEW+0x170),
                *sprite(15), flags & 1, byte(TEXT+0x255), sprite(2)[0], flags >> 2 & 1, flags >> 3 & 1, word(MODELS+0xFC) != 0, word(MODELS+0x10),
                word(MODELS+0x134), half(MODELS+0x14C), byte(RING+0x195), word(word(RING+0x11C)) if word(RING+0x11C) else 0, half(RING+0x198),
                word(CLOCKS+0x91C)]
            mine_there = state[:]
            mine_there[4] &= shown
            assert [tuple(got[3*i:3*i+3]) for i in range(size)] == events, (case, frame, data[:], mine_there, got[:3*size], events)
            assert mine_there == state_there, (case, frame, data[:], mine_there, state_there)
            told.update(event[:2] if event[0] in (0, 5) else event[:1] for event in events)
            stuck = stuck+1 if state[0] == LEAVING else 0
            if stuck > 80:
                hung += 1
                break
        native.cubeListDestroy(mine)

    # The colors of the text box.
    arm.mem_write(WORK, bytes(0x1100)), arm.mem_write(TEXT+0x258, pack('<I', VIEW))
    for hook in hooks:
        arm.hook_del(hook)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=0x02006424, end=0x02006424)]
    arm.ctl_flush_tb()
    for level in range(64):
        there = [rng.getrandbits(15) for _ in range(512)]
        arm.mem_write(PALETTES, pack('<512H', *there)), arm.mem_write(TEXT+0x244, pack('<i', level)), arm.mem_write(TEXT+0x248, pack('<2h', 0, 0))
        call(TINT, TEXT, PALETTES, PALETTES+0x200)
        for i in range(96, 224):
            color = half(TEXT+68+2*i)
            assert color == native.cubeListBlend(there[i], there[256+i], level >> 1), (level, i)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert closed > 100 and all(states[i] for i in range(11)) and len(told) == 11, (closed, hung, states, told)
    print(f'Matched {frames:,} frames of the list of cubes with {told[3,]:,} pages, {closed} ways out and {hung} hangs')
