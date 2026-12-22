"""Overlay 0: the slides about fossils and the puzzle with the ball and the ring."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP

WORK, SAVE, CLIPS = 0x02140000, 0x02180000, 0x02190000
DISPLAY, NEW_KEYS, SAVE_POINTER, KEYS, PEN = 0x02089C10, 0x02084540, 0x02089AF4, 0x02089B70, 0x02089BD4
SOUND, STOP_SOUND, PLAYING, SET_FLAG, LEAVE = 0x0202752C, 0x0202751C, 0x020274E0, 0x020172F8, 0x02020054
NEW_SPRITE, CHANGE_SPRITE, REMOVE_SPRITE = 0x0201D068, 0x0201D0D4, 0x0201D3D0
# The slides.
RUNNER, PUSH, RUN, TAPPED, SHOW_TEXT = WORK+0x4B4, 0x02011B8C, 0x02011C88, 0x0201101C, 0x0209A030
SLIDES, ARROW = (0x0209E7C8, 0x0209E798, 0x0209E7BC, 0x0209E7E0, 0x0209E78C, 0x0209E7B0), 0x0209E7D4
LOADING = (0x0200770C, 0x02099E80, 0x02099DC4, 0x0201FD5C, 0x0201E7EC, 0x0201E56C, 0x020075EC, 0x0201FCA4, 0x02020D3C,
           0x02021810, 0x0201FBD0, 0x0209A114, 0x0201DFE0)
# The puzzle.
SHOW_LOOK, SHOW_PARTS, START_CLIPS, LIT = 0x02098738, 0x020988CC, 0x02098588, 0x0209E3BC
IGNORED = (SHOW_LOOK, SHOW_PARTS, START_CLIPS, 0x020336E8, 0x020336D0)
STATES = (0x02098000, 0x02097794, 0x0209763C, 0x02097694, 0x0209715C, 0x02097308, 0x02097344, 0x02097384, 0x020973C0,
          0x020973DC, 0x0209758C, 0x020975AC, 0x02097618, 0x0209708C, 0x02097F4C)
ENDING = 0x020975AC, 0x020975D0, 0x020975EC, 0x020975FC
TURNING, OPEN, LEFT = 1, 3, 15


def stubs(arm, answer, places):
    def stub(uc, pc, size, user):
        result = answer(pc, uc)
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in places]
    arm.ctl_flush_tb()
    return hooks


def keep(arm):
    return [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (DISPLAY, 224), (NEW_KEYS, 4), (KEYS, 24), (PEN, 64))]


def restore(arm, hooks, kept):
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()


def compare_fossil_slides(arm, call, native):
    rng = Random(0x99FA)
    texts, sounds, tapped, left = [0], [], False, False
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    SPRITE = WORK+0x2000

    def answer(pc, uc):
        nonlocal left
        stack = uc.reg_read(UC_ARM_REG_SP)
        if pc == TAPPED:
            return int(tapped)
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == SHOW_TEXT:
            texts.append(uc.reg_read(UC_ARM_REG_R1))
        elif pc == LEAVE:
            left = True
        elif pc == NEW_SPRITE:
            at = SPRITE + (word(stack) == ARROW)*76
            arm.mem_write(at, pack('<I', word(stack)))
            return at
        elif pc == CHANGE_SPRITE:
            arm.mem_write(uc.reg_read(UC_ARM_REG_R1), pack('<I', word(stack+4)))
        elif pc == REMOVE_SPRITE:
            arm.mem_write(uc.reg_read(UC_ARM_REG_R1), bytes(4))
        return 0

    hooks = stubs(arm, answer, (TAPPED, SOUND, SHOW_TEXT, LEAVE, NEW_SPRITE, CHANGE_SPRITE, REMOVE_SPRITE, *LOADING))
    kept = keep(arm)
    native.slidesCreate.restype = c.c_void_p
    native.slidesUpdate.argtypes = [c.c_void_p, c.c_int, c.c_void_p]
    native.slidesDestroy.argtypes = [c.c_void_p]
    frames = 0
    for case in range(20):
        arm.mem_write(WORK, bytes(0x2100)), arm.mem_write(DISPLAY, bytes(224))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x4010))
        call(0x02011D50, RUNNER, 0x0209E87C)
        for phase in (0x0209E784, 0x0209E77C, 0x0209E7A4, 0x0209E800):
            call(PUSH, RUNNER, phase)
        texts[:], left = [0], False
        mine, state = native.slidesCreate(), (c.c_int*6)()
        while not left:
            sounds.clear()
            tapped, key = rng.random() < 0.05, rng.random() < 0.05
            arm.mem_write(NEW_KEYS+2, pack('<H', key))
            call(RUN, RUNNER, WORK)
            count = native.slidesUpdate(mine, tapped or key, state)
            picture = word(SPRITE)
            white = {arm.mem_read(DISPLAY+screen, 1)[0] for screen in (108, 220)}
            expected = [SLIDES.index(picture) if picture else -1, texts[-1], word(DISPLAY) >> 9 & 15 == 15, word(SPRITE+76) != 0, *white, left]
            assert state[:] == expected, (case, frames, state[:], expected)
            assert sounds == [2]*count
            frames += 1
        native.slidesDestroy(mine)
    restore(arm, hooks, kept)
    print(f'Matched {frames:,} frames of the slides about fossils')


def compare_rotations(arm, call, native):
    rng = Random(0x39928)
    table = (c.c_int16*129)(*unpack('<129h', arm.mem_read(0x0207347C, 258)))
    native.radianDirection.argtypes = [c.c_void_p, c.c_int, c.c_int]
    out, turn = (c.c_int64*4)(), (c.c_int*4)()
    angles = [*range(-20, 20), *range(3210, 3224), *(rng.randrange(-60000, 60000) for _ in range(6000))]
    for angle in angles:
        waves = []
        for entry in (0x020399C8, 0x02039928):
            low = call(entry, angle & 0xFFFFFFFF)
            waves.append(unpack('<q', pack('<2I', low, arm.reg_read(UC_ARM_REG_R1)))[0])
        native.fixedWaves(angle, out)
        assert out[:] == [*waves, *(wave >> 20 for wave in waves)], (angle, out[:], waves)
    for case in range(6000):
        reach = rng.choice((3, 60, 4100))
        y, x = rng.randint(-reach, reach), rng.randint(-reach, reach)
        got = call(0x02039C28, y & 0xFFFFFFFF, x & 0xFFFFFFFF)
        assert native.radianDirection(table, y, x) == unpack('<i', pack('<I', got))[0], (y, x)
        axis, degrees = [rng.randint(-4096, 4096) for _ in range(3)], rng.randint(-400*4096, 400*4096)
        arm.mem_write(WORK, pack('<3i', *axis))
        call(0x02023D10, WORK+16, WORK, degrees & 0xFFFFFFFF)
        native.rotationAround((c.c_int*3)(*axis), degrees, turn)
        assert turn[:] == list(unpack('<4i', arm.mem_read(WORK+16, 16))), (axis, degrees)
    print(f'Matched {len(angles):,} angles, 6,000 directions and rotations')


def compare_alignment_puzzle(arm, call, native):
    rng = Random(0x97794)
    events, playing, left, lit = [], False, False, False
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    words = lambda at, count: list(unpack(f'<{count}i', arm.mem_read(at, 4*count)))

    def answer(pc, uc):
        nonlocal left, lit
        if pc == PLAYING:
            return 50 if playing else 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == STOP_SOUND:
            events.append(-uc.reg_read(UC_ARM_REG_R1))
        elif pc == SET_FLAG:
            events.append(uc.reg_read(UC_ARM_REG_R0))
        elif pc == LEAVE:
            left = True
        elif pc == CHANGE_SPRITE:
            lit = word(uc.reg_read(UC_ARM_REG_SP)+4) == LIT
        return None

    hooks = stubs(arm, answer, (PLAYING, SOUND, STOP_SOUND, SET_FLAG, LEAVE, CHANGE_SPRITE, *IGNORED))
    kept = keep(arm)
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    table = (c.c_int16*129)(*unpack('<129h', arm.mem_read(0x0207347C, 258)))
    native.puzzleCreate.restype, native.puzzleCreate.argtypes = c.c_void_p, [c.c_int, c.c_int, c.c_void_p]
    native.puzzleUpdate.argtypes = [c.c_void_p]*4
    native.puzzleDestroy.argtypes = [c.c_void_p]
    frames, seen, ends, heard = 0, Counter(), Counter(), Counter()
    for case in range(120):
        machine, ball = rng.randrange(2, 90), rng.randrange(1, 90)
        arm.mem_write(WORK, bytes(0x13000)), arm.mem_write(SAVE, bytes(16))
        for i, (at, length) in enumerate(((0x1268C, machine), (0x126E0, ball))):
            model = CLIPS+64*i
            arm.mem_write(model, pack('<3I', 0, 0, model+16)), arm.mem_write(model+20, pack('<H', length))
            arm.mem_write(WORK+at, pack('<I', model))
        for at in (0x12504, 0x12514, 0x12524, 0x12534, 0x12544):
            arm.mem_write(WORK+at, pack('<4i', 0, 0, 0, 4096))
        arm.mem_write(WORK+0x12F5C, pack('<6i', -614, 0, -3686, -614, 0, 0))
        arm.mem_write(WORK+0xCD4, pack('<I', STATES[0]))
        for screen in (108, 220):
            arm.mem_write(DISPLAY+screen, pack('<H', 0x401F))
        mine = native.puzzleCreate(machine, ball, table)
        left, lit, now, down, stay = False, False, (0, 0), False, 0
        wish = rng.random()  # Some players solve it, others play around.
        way = rng.choice((-1, 1))
        state, before = [0]*46, 0
        while not left:
            old, was, pressed = now, down, False
            aligned = half(WORK+0xCE8)
            if down:
                if rng.random() < 0.04 or not (6 < now[0] < 200) or wish < 0.7 and aligned:
                    down = False
                elif wish < 0.7:
                    now = now[0]+way*rng.randrange(0, 8), now[1]
                else:
                    reach = rng.choice((1, 4, 12, 60))
                    now = min(max(now[0]+rng.randint(-reach, reach), 0), 255), min(max(now[1]+rng.randint(-reach, reach), 0), 191)
            elif rng.random() < 0.3 and not (wish < 0.6 and aligned):
                down = pressed = True
                reach = 4 if wish < 0.7 else 60
                now = 128+rng.randint(-reach, reach), 96+rng.randint(-reach, reach)
                if rng.random() < 0.1:  # Exactly on the edge of the ball or the ring.
                    x, y = rng.choice(((33, 0), (0, 33), (32, 8), (53, 0), (28, 45), (45, -28), (-52, 10)))
                    now = 128+x, 96+y
            if rng.random() < 0.0008:
                now = 208+rng.choice((-1, 0, 47)), rng.choice((0, 24, 25))
            released = was and not down
            invalid = [rng.random() < 0.02 for _ in range(2)]
            back, select = rng.random() < 0.0005, rng.random() < 0.0005
            playing = rng.random() < 0.5
            data = (c.c_int*11)(*now, *old, pressed, released, *invalid, back, select, playing)
            arm.mem_write(PEN+8, pack('<2H', pressed, released))
            arm.mem_write(PEN+16, pack('<4H', *now, *old))
            arm.mem_write(PEN+32, pack('<8H', *old, was, invalid[1], *now, down, invalid[0]))
            arm.mem_write(NEW_KEYS+2, pack('<H', 2*back)), arm.mem_write(KEYS+14, pack('<H', 4*select))
            events.clear()
            call(word(WORK+0xCD4), WORK)
            got, state = (c.c_int*8)(), (c.c_int*46)()
            count = native.puzzleUpdate(mine, data, got, state)
            at = word(WORK+0xCD4)
            step = LEFT if left else STATES.index(at) if at in STATES else STATES.index(ENDING[0]) if at in ENDING else at
            expected = [step, word(WORK+0x122A0), {0: 0, 1: 1, 2: 2}[word(WORK+0xCD8)], half(DISPLAY+108) & 31, half(WORK+0xCB8), half(WORK+0x12572),
                        lit, half(SAVE+4) == 0xFFFE, word(CLIPS), word(CLIPS+64), *words(WORK+0x12F5C, 6),
                        *words(WORK+0x12524, 4), *words(WORK+0x12514, 4), *words(WORK+0x12534, 4)]
            assert got[:count] == events, (case, frames, data[:], got[:count], events)
            assert state[:28] == expected, (case, frames, data[:], state[:28], expected)
            if before:
                assert state[28:] == words(WORK+0x12AEC, 9) + words(WORK+0x12594, 9), (case, frames)
            assert half(DISPLAY+108) == half(DISPLAY+220)
            before = state[0]
            seen[before] += 1
            heard.update(events)
            frames += 1
        ends[bool(state[7]), 0x269 in events or heard[0x269]] += 1
        native.puzzleDestroy(mine)
    restore(arm, hooks, kept)
    assert len(seen) == 16 and heard[0x269] > 20 and heard[-51] > 5 and heard[50] > 100, (seen, heard)
    print(f'Matched {frames:,} frames of the puzzle, {heard[0x269]} of 120 solved')
