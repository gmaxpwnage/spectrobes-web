"""The score for a course of battles: the totals, the points and the scene that counts them."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

WORK, SAVE = 0x02140000, 0x02180000
SCORE = WORK+0x11BA4
PEN, KEYS, SAVE_POINTER = 0x02089BD4, 0x02089B70, 0x02089AF4
DONE, SPRITE, LABEL, MESSAGE, SOUND, MUSIC, BLEND = (
    0x02010A88, 0x0201CFF4, 0x0201BF34, 0x0201C868, 0x0202752C, 0x020275C8, 0x020A9A94)
COUNTS = [0x020A7EC0, 0x020A7E28, 0x020A7D98, 0x020A7D10, 0x020A7C80, 0x020A7BF0, 0x020A7B68]
PAUSE = 0x020A7F5C
# The steps in the order in which they run, between the fades (020A883C).
STEPS = [0x020A82B4, 0x020A8108, 0x020A80AC]
for count in COUNTS[:-1]:
    STEPS += [count, PAUSE]
STEPS += [COUNTS[-1], 0x020A7AC0, 0x020A79B4, 0x020A790C, 0x020A78A0, 0x020A7838]
NAMES = [0, 1, 2, *(3+i % 2 for i in range(12)), 3, 5, 6, 7, 8, 9, 10]
TICK, MARKER, NAME, FANFARE, BEST_LAYERS, BEST_SCORE, COMPLETE = range(7)
MARKER_SPRITE, RECORD_SPRITE, NAME_LABEL, COMPLETE_MESSAGE = 0x020B2C74, 0x020B2C2C, 0x020B2BF0, 0x020B2CBC
# Offset and size of the shown and the wanted points of each line.
LINES = [(56, 58, 'H'), (60, 62, 'H'), (64, 68, 'I'), (88, 90, 'H'), (72, 76, 'I'), (80, 82, 'H'), (84, 86, 'H')]


def _course_in_save(arm):
    data = bytes(arm.mem_read(SAVE+0x1B70, 0x40))
    return [*data[:4], *unpack_from('<2I', data, 4), data[12], *data[13:20], *unpack_from('<7I', data, 20)]


def _write_course(arm, course):
    arm.mem_write(SAVE+0x1B70, bytes(course[:4])+pack('<2I', *course[4:6])+bytes(course[6:14])+pack('<7I', *course[14:]))


def compare_course_scores(arm, call, native):
    rng = Random(0x5C0E)
    stack, events, dark = [], [], 0

    def stub(uc, pc, size, user):
        nonlocal dark
        word = lambda at: unpack('<I', uc.mem_read(at, 4))[0]
        number = lambda offset: unpack('<H', uc.mem_read(SCORE+offset, 2))[0]
        if pc == DONE:
            stack.pop(0)
        elif pc == SOUND:
            assert uc.reg_read(UC_ARM_REG_R2) == 10
            events.append((TICK, 0))
        elif pc == MUSIC:
            assert uc.reg_read(UC_ARM_REG_R1) == 48
            events.append((FANFARE, 0))
        elif pc == BLEND:
            dark = uc.reg_read(UC_ARM_REG_R1)
        else:
            description = word(uc.reg_read(UC_ARM_REG_SP))
            if description == MARKER_SPRITE:
                assert uc.reg_read(UC_ARM_REG_R2) == 8+24*number(2)
                events.append((MARKER, number(2)))
            elif description == RECORD_SPRITE:
                events.append((BEST_LAYERS if uc.reg_read(UC_ARM_REG_R3) == 32 else BEST_SCORE, 0))
            elif description == NAME_LABEL:
                events.append((NAME, number(28)))
            elif description == COMPLETE_MESSAGE:
                events.append((COMPLETE, 0))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
             for at in (DONE, SPRITE, LABEL, MESSAGE, SOUND, MUSIC, BLEND)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SAVE, bytes(0x2000))
    native.courseScoreCreate.restype = c.c_void_p
    for name in ('courseScoreDestroy', 'courseScoreCourse', 'courseScoreUpdate', 'courseScoreRead'):
        getattr(native, name).argtypes = [c.c_void_p, c.c_int, c.c_void_p] if name.endswith('Update') else \
            [c.c_void_p] if name.endswith('Destroy') else [c.c_void_p]*2

    def random_course():
        number = rng.randrange(8)
        size = (30, 50, 55, 60, 65, 70, 70, 30)[number]
        return [rng.randrange(7), rng.choice((size, rng.randrange(size+1), rng.randrange(size+1))), rng.choice((rng.randrange(100), 99)),
                rng.randrange(60), rng.choice((0, rng.randrange(3000), rng.randrange(400000))),
                rng.choice((0, rng.randrange(3000), rng.randrange(400000))), number,
                *(rng.randrange(71) for _ in range(7)), *(rng.randrange(60000) for _ in range(7))]

    for _ in range(4000):
        course = random_course()
        side, won = rng.randrange(2), rng.randrange(3)
        battle = [rng.choice((0, rng.randrange(100))), rng.randrange(60), rng.randrange(1 << 18), rng.randrange(1 << 18)]
        _write_course(arm, course)
        arm.mem_write(SAVE+0x10A8+36, pack('<H', side)), arm.mem_write(SAVE+0x10A8+46, bytes((battle[1], battle[0])))
        arm.mem_write(SAVE+0x10A8+60, pack('<H', won))
        arm.mem_write(SAVE+2448+888*side+860, pack('<2I', battle[3], battle[2]))
        mine = (c.c_uint32*21)(*course)
        native.courseAdd(mine, (c.c_uint32*5)(*battle, won == 1))
        call(0x020A9114)
        assert mine[:] == _course_in_save(arm), (course, battle, won)

    frames, seen = 0, Counter()
    for case in range(150):
        course = random_course()
        health = [rng.choice((0, 0, 50)) for _ in range(6)]
        won = rng.randrange(3)
        _write_course(arm, course)
        for i, hp in enumerate(health):
            arm.mem_write(SAVE+0x1164+64*i+2, pack('<H', hp))
        arm.mem_write(SAVE+0x10E4, pack('<H', won))
        arm.mem_write(WORK, bytes(0x11D00))
        call(0x020A9020, WORK)
        if case % 3 == 0:
            # Only a better result is a record.
            place = course[6] if course[6] < 7 else 0
            course[7+place] = course[1]
            course[14+place] = unpack('<I', arm.mem_read(SCORE+0x60, 4))[0]
            _write_course(arm, course)
            arm.mem_write(WORK, bytes(0x11D00))
            call(0x020A9020, WORK)
        mine = native.courseScoreCreate((c.c_uint32*21)(*course), sum(hp > 0 for hp in health), won == 1)
        stack[:] = range(len(STEPS))
        dark, hurry = 16, rng.random()*0.2
        while stack:
            tapped = rng.random() < hurry+0.01
            with_pen = rng.random() < 0.5
            arm.mem_write(PEN+2, pack('<H', 4 if tapped and with_pen else 0))
            arm.mem_write(KEYS+14, pack('<H', 1 if tapped and not with_pen else 0))
            events.clear()
            step = stack[0]
            call(STEPS[step], WORK)
            found = (c.c_uint32*16)()
            count = native.courseScoreUpdate(mine, tapped, found)
            got = [(found[2*i], found[2*i+1]) for i in range(count)]
            assert got == events, (case, frames, NAMES[step], got, events)
            seen.update(event for event, _ in events)
            state = bytes(arm.mem_read(SCORE, 0x68))
            read = lambda kind, at: unpack_from('<'+kind, state, at)[0]
            after = stack[0] if stack else len(STEPS)
            line = min(max((after-3+1)//2 if (after-3) % 2 == 0 else (after-3)//2, 0), 6)
            expected = [NAMES[after], line, *(read(kind, at) for _, at, kind in LINES), *(read(kind, at) for at, _, kind in LINES),
                        read('I', 0x60), read('I', 0x5C), read('H', 6), read('H', 24), read('H', 20), read('H', 22), state[11]]
            out = (c.c_uint32*23)()
            native.courseScoreRead(mine, out)
            assert out[:] == expected, (case, frames, step, course, out[:], expected)
            if STEPS[step] in (STEPS[0], STEPS[2]):
                assert dark == read('H', 6)
            frames += 1
        call(0x020A922C, SCORE)
        out = (c.c_uint32*21)()
        native.courseScoreCourse(mine, out)
        assert out[:] == _course_in_save(arm), case
        native.courseScoreDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[event] > 5 for event in range(7)), seen
    print(f'Matched 4,000 battles of a course and {frames:,} frames of 150 scores')
