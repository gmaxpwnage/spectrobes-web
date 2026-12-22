"""Overlay 7: the question before a course battle, the fade and the exits of Seq_TeamSelMB."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2

WORK, SAVE = 0x02140000, 0x02180000
VIEW, MODE = WORK + 0x11BA4, WORK + 0x12A78
SAVE_POINTER, KEYS, PEN = 0x02089AF4, 0x02089B70, 0x02089BD4
LEVELS = 0x02089C7C, 0x02089CEC
TASKS = (0x020CE79C, 0x020CE6FC, 0x020CE4B0, 0x020CE464, 0x020CE3C4, 0x020CE7D8, 0x020CE7A8)
POP, SETUP, HELD = 0x02010A88, 0x020CFD00, 0x02089BA0
AFTER_POP = {5: 6, 6: 0}  # the fade-in leaves the release task, which leaves the display
SOUND, ASK, REPLACE, FINISH, DISPLAY = 0x0202752C, 0x0201C868, 0x02010A54, 0x02010B1C, 0x020CE874
# 020CDF80: sprites, models, texts, the heap and the link.
EXIT_CALLS = (0x020D3AF0, 0x020CE0D8, 0x02020D3C, 0x0201A734, 0x02006E44, 0x020CF424, 0x02010B5C)
CHANGE, RETURN = 0x020200F4, 0x020200B8
COURSES = 0x020E91D8
LOST, STEP, RUN = 0x02024D38, 0x02010B30, 0x02010A2C
# 020CE264 after the check: sprites, texts, models and the display.
FRAME_DRAWING = (0x0201D9A8, 0x0201D64C, 0x02042140, 0x020CF3FC, 0x020CF354, 0x0203C060, 0x0203BED0, 0x02019B7C,
                 0x0202E934, 0x0201CE48, 0x0201BE0C, 0x0201C740, 0x0201C490, 0x0201CC70, 0x0201BBA8, 0x0201C400,
                 0x0201CF04, 0x0201BEC8, 0x0201C7FC, 0x0201C54C)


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


def compare_course_team(arm, call, native):
    rng = Random(0x20CE4B0)
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    shalf = lambda at: unpack('<h', arm.mem_read(at, 2))[0]
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (KEYS, 24), (HELD, 2), (PEN, 48), (LEVELS[0], 2), (LEVELS[1], 2))]
    events, replaced = [], []

    def answer(pc, uc):
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == ASK:
            events.append(0x100)
        elif pc == FINISH:
            events.append(0x200)
        elif pc == SETUP:
            events.append(0x300)
        elif pc == REPLACE:
            replaced.append(uc.reg_read(UC_ARM_REG_R0))
        elif pc == POP:
            replaced.append(POP)
        return None

    hooks = stub(arm, (SOUND, ASK, REPLACE, FINISH, DISPLAY, POP, SETUP), answer)
    state, out = (c.c_int * 6)(), (c.c_int * 8)()
    frames, seen, sounds = 0, Counter(), Counter()
    for visit in range(1500):
        mode = rng.choice((1, 1, 1, 2, 0, 3))
        task = rng.choice((0, 1, 1, 2, 2, 2, 3, 4, 5, 5, 6))
        values = [task, rng.randrange(1 << 16), rng.choice((40, 1, 0, rng.randrange(1 << 16))),
                  rng.choice((0, 1, 0, 1, rng.randrange(1 << 16))),
                  rng.randrange(1 << 16), rng.randrange(1 << 16)]
        arm.mem_write(MODE, pack('<I', mode))
        arm.mem_write(VIEW, pack('<H', values[1]))
        arm.mem_write(VIEW + 6, pack('<H', values[2]))
        arm.mem_write(VIEW + 48, pack('<H', values[3]))
        for at, level in zip(LEVELS, values[4:]):
            arm.mem_write(at, pack('<H', level))
        values = [task, half(VIEW), shalf(VIEW + 6), shalf(VIEW + 48), *values[4:]]
        for frame in range(120):
            tap = rng.random() < 0.15
            x, y = (rng.randrange(60, 200), rng.randrange(150, 200)) if rng.random() < 0.8 else \
                (rng.randrange(-40, 300), rng.randrange(-40, 260))
            pressed = rng.choice((0, 0, 0, 1, 16, 32, 33, 17, 48, rng.randrange(1 << 16)))
            arm.mem_write(PEN + 2, pack('<H', 4 if tap else rng.choice((0, 3))))
            arm.mem_write(PEN + 40, pack('<hh', x, y))
            arm.mem_write(KEYS + 14, pack('<H', pressed))
            held = rng.random() < 0.5
            arm.mem_write(HELD, pack('<H', held | rng.randrange(1 << 16) & 0xFFFE))
            events.clear(), replaced.clear()
            seen[values[0]] += 1
            call(TASKS[values[0]], WORK)
            for i, value in enumerate(values):
                state[i] = value
            count = native.courseTeamStep(mode, state, tap, held, x, y, pressed, out)
            assert list(out[:count]) == events, (visit, frame, values, list(out[:count]), events)
            if replaced:
                values[0] = AFTER_POP[values[0]] if replaced[-1] == POP else TASKS.index(replaced[-1])
            values[1:] = [half(VIEW), shalf(VIEW + 6), shalf(VIEW + 48), half(LEVELS[0]), half(LEVELS[1])]
            assert list(state) == values, (visit, frame, list(state), values)
            sounds.update(events)
            frames += 1
            if 0x200 in events or values[0] == 0:
                break
    unhook(arm, hooks, [])

    # The exits.
    moved = []

    def exits(pc, uc):
        if pc in (CHANGE, RETURN):
            moved.append((pc, uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        return None

    @c.CFUNCTYPE(None, c.c_int, c.c_int, c.POINTER(c.c_uint8))
    def lookup(course, index, row):
        start = unpack('<I', arm.mem_read(COURSES + 4 * course, 4))[0]
        for i, value in enumerate(arm.mem_read(start + 4 * index, 4)):
            row[i] = value

    hooks = stub(arm, (*EXIT_CALLS, CHANGE, RETURN), exits)
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    leaves = Counter()
    targets = {0: 0x02074E0C, 1: 0x02074650, 2: 0x020748A8}
    for _ in range(3000):
        mode = rng.choice((1, 1, 2, 0, 3, rng.randrange(1 << 32)))
        course = rng.choice((*range(7), rng.randrange(256)))
        cleared = rng.choice((*range(8), rng.randrange(256)))
        before = [rng.randrange(1 << 16) for _ in range(4)]
        arm.mem_write(MODE, pack('<I', mode))
        arm.mem_write(SAVE + 0x1B7C, bytes((course,)))
        arm.mem_write(SAVE + 0x1B71, bytes((cleared,)))
        arm.mem_write(SAVE + 0x1120, pack('<I', 0xFFFFFFFF))
        for at, value in zip((0x1080, 0x1084, 0x1088, 0x109C), before):
            arm.mem_write(SAVE + at, pack('<H', value))
        moved.clear()
        call(0x020CDF80, WORK)
        result = (c.c_int * 5)(0, *before)
        native.courseTeamLeave(mode, course, cleared, lookup, result)
        assert len(moved) == 1 and moved[0][1] == targets[result[0]], (mode, moved, result[0])
        assert (moved[0][0] == RETURN) == (result[0] == 2) and (result[0] != 2 or moved[0][2] == 1)
        expected = [half(SAVE + at) for at in (0x1080, 0x1084, 0x1088, 0x109C)]
        assert expected == list(result[1:]), (mode, course, cleared, expected, list(result[1:]))
        assert unpack('<I', arm.mem_read(SAVE + 0x1120, 4))[0] == 0
        leaves[result[0]] += 1
    moved.clear()
    arm.mem_write(SAVE + 0x1120, pack('<I', 7))
    call(0x020CDF08, WORK)
    assert moved == [(CHANGE, 0x02074614, moved[0][2])] and unpack('<I', arm.mem_read(SAVE + 0x1120, 4))[0] == 0
    unhook(arm, hooks, [])

    # 020CE264: a linked game that lost its partner skips the frame and fades out.
    try:
        arm.mem_map(0x04000000, 0x1000)
    except Exception:
        pass
    frame_log = []

    def frame_calls(pc, uc):
        if pc == LOST:
            return lost[0]
        frame_log.append((pc, uc.reg_read(UC_ARM_REG_R0)))
        return None

    lost = [0]
    hooks = stub(arm, (LOST, REPLACE, STEP, RUN, *FRAME_DRAWING), frame_calls)
    abandoned = 0
    for mode in (0, 1, 2, 3):
        for lost[0] in (0, 1, 2):
            arm.mem_write(MODE, pack('<I', mode))
            frame_log.clear()
            call(0x020CE264, WORK)
            gone = native.courseTeamAbandon(mode, lost[0] == 1)
            expected = [(REPLACE, 0x020CE3C4), (STEP, 3)] if gone else None
            if gone:
                assert frame_log == expected, (mode, lost[0], frame_log)
                abandoned += 1
            else:
                assert any(pc == RUN for pc, _ in frame_log), (mode, lost[0], frame_log)
                assert not any(pc in (REPLACE, STEP) for pc, _ in frame_log), (mode, lost[0], frame_log)
    assert abandoned == 1
    unhook(arm, hooks, kept)
    assert all(seen[t] for t in range(7)) and all(sounds[s] for s in (1, 2, 3, 0x100, 0x200, 0x300)), (seen, sounds)
    assert all(leaves[e] for e in range(3)), leaves
    print(f"Matched {frames:,} frames of the course screen's fades and question, 3,001 exits "
          f"({leaves[0]:,} into a course battle) and the lost link in 12 frame cases")
