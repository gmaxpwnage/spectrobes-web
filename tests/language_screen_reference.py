"""The choice of the language: the five buttons, the question, saving and the cases without the screen."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2

WORK, SAVE, SPRITES = 0x02140000, 0x02180000, 0x02148000
PANEL, LIST, MODELS, INPUT, VIEW = WORK+0x4B8, WORK+0x4C0, WORK+0x610, WORK+0x74C, WORK+0x754
SAVE_POINTER, KEYS, TOUCH, DISPLAY = 0x02089AF4, 0x020845FC, 0x02075100, 0x02089C10
PREPARE, SHOW_PANEL, SHOW_BUTTONS, ANSWER, ENTER, ANIMATE = 0x020C9AD8, 0x020CB4A0, 0x020CA3D0, 0x020CA14C, 0x020C9D10, 0x0201CE48
OPEN, CLOSE, IDLE, READ, READ_SETTINGS, STORE = 0x020CA09C, 0x020C9FFC, 0x020C9EE4, 0x020C9EE8, 0x020CB7E8, 0x020CB7A8  # The phases.
END_PHASE, PUSH_PHASE, SOUND, HEADER, SETTINGS, WRITE_SAVE = 0x02010A88, 0x02010AAC, 0x0202752C, 0x02013D6C, 0x02013EE0, 0x020153B8
NO_CALLBACK, HIDDEN = 0x0201D2F4, 0x020D55E4
IGNORED = (0x02015200, 0x0201FB50, 0x020426A4, 0x02006424, 0x02020D3C, 0x02020E08, 0x02021828, 0x020215D0)
CHOOSING, ANSWERING = 1, 5
# States of the scene and the screen's own, which names the steps of a choice.
STATES = {1: 0, 2: 1, 4: 4, 5: 5, 6: 6, 7: 7, 9: 8}
CORNERS = (12, 16), (142, 16), (12, 144), (142, 144)


def compare_language_screen(arm, call, native):
    rng = Random(0x1A46)
    sounds, phases = [], []
    header = settings = 1
    saved = False
    word = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    byte = lambda at: arm.mem_read(at, 1)[0]

    def stub(uc, pc, size, user):
        result = None
        if pc == END_PHASE:
            phases.pop()
        elif pc == PUSH_PHASE:
            phases.append(uc.reg_read(UC_ARM_REG_R0))
        elif pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == HEADER:
            result = header
        elif pc == SETTINGS:
            result = settings
        elif pc == WRITE_SAVE:
            result = int(saved)
        if result is not None:
            uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (END_PHASE, PUSH_PHASE, SOUND, HEADER, SETTINGS, WRITE_SAVE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((SAVE_POINTER, 4), (KEYS, 12), (TOUCH, 68), (DISPLAY, 224), (0x020E0AD0, 16))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.languageScreenCreate.restype = c.c_void_p
    native.languageScreenUpdate.argtypes = [c.c_void_p]*4
    native.languageScreenDestroy.argtypes = [c.c_void_p]
    frames, closed, picked, answers = 0, 0, Counter(), Counter()

    def reset(language, forced):
        arm.mem_write(WORK, bytes(0x900)), arm.mem_write(SAVE, bytes(0x1C80)), arm.mem_write(SPRITES, bytes(0x800))
        call(PREPARE, WORK)
        arm.mem_write(SAVE+0x1C60, pack('<I', language+1)), arm.mem_write(VIEW+0x160, pack('<I', forced))
        arm.mem_write(DISPLAY+108, pack('<H', 0x401F)), arm.mem_write(DISPLAY+220, pack('<H', 0x401F))
        arm.mem_write(DISPLAY+22, pack('<3H', 256, 0, 208))
        # The sprites, as the first step of the buttons makes them.
        for i in range(18):
            arm.mem_write(SPRITES+8+76*i, pack('<3I', NO_CALLBACK, NO_CALLBACK, HIDDEN)), arm.mem_write(SPRITES+8+76*i+36, pack('<H', 1))
        arm.mem_write(SPRITES, pack('<2I', 18, SPRITES+8))
        at = iter(range(SPRITES+8, SPRITES+8+76*18, 76))
        for i in range(5):
            button = LIST+4+60*i
            arm.mem_write(button, pack('<4I', VIEW, next(at), next(at), next(at)))
            arm.mem_write(button+0x28, pack('<2I', 52 << 16, 16 << 16)), arm.mem_write(button+0x30, pack('<2I', i, 1))
        arm.mem_write(LIST+312, pack('<4I', next(at), next(at), next(at), 1))
        arm.mem_write(word(LIST+312+4)+0x18, pack('<I', 75 << 16))
        for part in (PANEL, MODELS+0x134):
            arm.mem_write(part, b'\x05')
        arm.mem_write(LIST+0x14C, b'\x07')

    # Which cartridges show the screen.
    for header in range(5):
        for settings in range(5):
            for forced in range(2):
                reset(3, forced)
                phases[:] = CLOSE, IDLE, READ
                for _ in range(3):
                    if phases[-1] != IDLE:
                        call(phases[-1], WORK)
                state, language = byte(VIEW+0x171), word(SAVE+0x1C60)
                if header == 0 or header == 1 and settings == 0:
                    assert state == 0
                    continue
                has_save = header == 1
                assert (state == 1) == bool(native.languageScreenAppears(has_save, forced)) and state in (1, 8), (header, settings, forced, state)
                assert word(VIEW+0x16C) == (has_save and forced)
                assert language == (4 if header == 1 and settings == 1 else 1), (header, settings, language)

    for case in range(400):
        language, must_save = rng.randrange(5), rng.randrange(2)
        reset(language, must_save)
        arm.mem_write(VIEW+0x16C, pack('<I', must_save)), arm.mem_write(VIEW+0x171, b'\x01')
        phases[:] = CLOSE, IDLE
        call(ENTER, WORK), call(SHOW_BUTTONS, LIST)
        mine = native.languageScreenCreate(language, must_save)
        state, before, rounds = [0]*19, False, 0

        for frame in range(6000):
            saved = rng.random() < 0.1
            x, y, down = rng.randrange(256), rng.randrange(192), rng.random() < 0.1
            accept = change = False
            if state[0] == CHOOSING and rng.random() < 0.3:
                i = rng.randrange(5)
                wide, high = (120, 40) if i == state[1] else (104, 32)
                x, y = state[9+2*i]//65536+rng.choice((-1, 0, wide//2, wide-1, wide)), state[10+2*i]//65536+rng.choice((-1, 0, 9, high-1, high))
                down = True
            elif state[0] == ANSWERING:
                accept, change = rng.random() < 0.05, rng.random() < 0.1
                if rng.random() < 0.2:
                    x, y, down = rng.choice((51, 163))+rng.choice((-1, 0, 20, 47, 48)), 165+rng.choice((-1, 0, 9, 19, 20)), True
            x, y = min(max(x, 0), 255), min(max(y, 0), 191)
            arm.mem_write(KEYS+4, pack('<2H', 0, accept | change*rng.choice((16, 32))))
            arm.mem_write(TOUCH, pack('<I', 1)), arm.mem_write(TOUCH+0x14, pack('<2I', down, before)), arm.mem_write(TOUCH+0x2C, pack('<2i', x, y))
            data = (c.c_int*7)(x, y, down, down and not before, accept, change, saved)
            before = down
            sounds.clear()
            call(phases[-1], WORK)
            if phases:
                call(SHOW_PANEL, PANEL), call(SHOW_BUTTONS, LIST), call(ANSWER, WORK), call(ENTER, WORK)
                call(ANIMATE, SPRITES)
            got, state = (c.c_int*8)(), (c.c_int*19)()
            size = native.languageScreenUpdate(mine, data, got, state)
            frames += 1
            assert got[:size] == sounds, (case, frame, data[:], state[:], got[:size], sounds)
            if not phases:
                assert state[0] == 9 and state[2] == 31
                closed += 1
                break
            step = byte(VIEW+0x171)
            there = STATES[step] if step in STATES else 8
            if step == 2 and byte(VIEW+0x172) in (3, 4):
                there = byte(VIEW+0x172)-1
            expected = [there, word(SAVE+0x1C60)-1, half(DISPLAY+108) & 31, word(VIEW+0x150), word(word(LIST+312+4)+0x18) >> 16, word(VIEW+0x14C),
                        word(VIEW+0x154), half(DISPLAY+26), half(DISPLAY+22)]
            for i in range(5):
                expected += word(LIST+4+60*i+0x20), word(LIST+4+60*i+0x24)
            if step == 7 and state[0] == 7 or step == 8:
                expected[0] = state[0]
            assert state[:] == expected, (case, frame, data[:], state[:], expected)
            picked[state[1]] += state[0] == 2
            answers.update((state[0], sound) for sound in sounds)
        native.languageScreenDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert closed == 400 and len(picked) == 5 and len(answers) == 4, (closed, picked, answers)
    print(f'Matched {frames:,} frames of {closed} choices of the language')
