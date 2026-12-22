"""The flow of the card scene: texts, questions, the prize, saving and the way out."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP

WORK, SAVE, SPRITE = 0x02140000, 0x02180000, 0x02148000
SAVE_POINTER, KEYS, RUNNING = 0x02089AF4, 0x020845FC, 0x0208928C
STATES, LOADED, LEAVE, SAVING = 0x020D9690, 0x020A5CEC, 0x020A6090, 0x020A60EC
PUSH, POP, POSITION, PRESSED, ROOM = 0x02010AAC, 0x02010A88, 0x02010F74, 0x0201101C, 0x02012750
PLAYING, PLAY, STOP, SOUND, STOP_SOUND = 0x020341C4, 0x020275C8, 0x02027584, 0x0202752C, 0x0202751C
START_SAVING, RESULT, OTHER_RESULT = 0x020165B0, 0x0201541C, 0x02015490
TO_WHITE, FROM_WHITE, LOAD_PRIZE, PRIZE_DONE = 0x020A9F58, 0x020A9FF8, 0x020A7B58, 0x020A84A0
IGNORED = (0x020A8764, 0x02039484, 0x0201E184, 0x0201E3C4, 0x02021C3C, 0x0201FB50, 0x020A5194, 0x020A4EE4, 0x02042738, 0x020984BC)
# The original's states. 18, 19 and 20 need more than the number.
NAMES = {11: 0, 12: 1, 13: 2, 0: 3, 9: 4, 2: 5, 6: 6, 7: 7, 8: 8, 15: 9, 16: 10, 14: 11, 10: 12, 17: 13, 19: 15}
READING, SAVE_WAITING, FAILED, LEAVING = 3, 14, 15, 16


def compare_card_scene(arm, call, native):
    rng = Random(0xA5A6C)
    events, phases = [], []
    frame = {}
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    byte = lambda at: arm.mem_read(at, 1)[0]

    def stub(uc, pc, size, user):
        first, number, third = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        result = 0
        if pc == LOAD_PRIZE:
            # The model of the prize does not matter here.
            events.append(3002)
            uc.reg_write(UC_ARM_REG_PC, PRIZE_DONE)
            return
        if pc == PUSH:
            phases.append(first)
            events.extend({TO_WHITE: [3000], FROM_WHITE: [3001]}.get(first, []))
        elif pc == POP:
            phases.pop()
        elif pc == POSITION:
            uc.mem_write(first, pack('<2i', 0, 96))  # No hole is here.
        elif pc == PRESSED:
            result = frame['pen']
        elif pc == ROOM:
            result = 255 if frame['room'] else 256
        elif pc == PLAYING:
            result = frame['music'][first]
        elif pc == PLAY:
            events.append(2000+number)
        elif pc == STOP:
            events.append(1000)
        elif pc == SOUND:
            events.append(third)
        elif pc == STOP_SOUND:
            events.append(-number)
        elif pc == START_SAVING:
            events.append(3003)
        elif pc in (RESULT, OTHER_RESULT):
            result = frame['saved']
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (PUSH, POP, POSITION, PRESSED, ROOM, PLAYING, PLAY, STOP, SOUND, STOP_SOUND, START_SAVING, RESULT, OTHER_RESULT, LOAD_PRIZE, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((SAVE_POINTER, 4), (KEYS, 12), (RUNNING+4, 4), (0x02089C10, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SAVE, bytes(0x1D00))
    native.cardSceneCreate.restype = c.c_void_p
    native.cardSceneUpdate.argtypes = [c.c_void_p]*4
    native.cardSceneCard.argtypes = [c.c_void_p, c.c_int]
    native.cardSceneDestroy.argtypes = [c.c_void_p]
    frames, ends, texts = 0, Counter(), Counter()
    for case in range(400):
        arm.mem_write(WORK, bytes(0x1A00)), arm.mem_write(SPRITE, bytes(76))
        arm.mem_write(WORK+0x1900, pack('<I', SPRITE)), arm.mem_write(WORK+0x193C, pack('<I', SPRITE))
        loaded = rng.choice((1, 1, 1, 1, 1, 2, 3))
        arm.mem_write(WORK+0x1610, pack('<I', loaded)), arm.mem_write(WORK+0x15E9, bytes([min(loaded, 2)]))
        phases.clear()
        call(LOADED, WORK)
        mine = native.cardSceneCreate(loaded)
        out, got = (c.c_int*5)(), (c.c_int*16)()
        leaving = False
        lazy = rng.choice((0.02, 0.2))
        for step in range(6000):
            if step and out[0] == READING and not leaving and rng.random() < 0.1:
                # What the reader of the cards does at the end (020A6888).
                card = rng.randrange(6)
                if card == 5:
                    arm.mem_write(WORK+0x4B8, b'\x09'), arm.mem_write(WORK+0x1494, bytes(4))
                else:
                    arm.mem_write(WORK+0x4B8, b'\x06'), arm.mem_write(WORK+0x1494, pack('<I', 0xD05))
                    arm.mem_write(WORK+0x1419, bytes([7 if card == 4 else 14])), arm.mem_write(WORK+0x15EB, bytes([card]))
                    if card == 4:
                        arm.mem_write(WORK+0x15FC, pack('<I', word(WORK+0x15FC) | 256))
                native.cardSceneCard(mine, card)
            pen, *keys = (int(rng.random() < lazy/4) for _ in range(5))
            accept, back, left, right = keys
            if out[0] == READING:
                back = int(rng.random() < 0.01)
            other = rng.choice((0, 0, 0, 0, 64, 1024, 4, 8)) if rng.random() < lazy else 0
            held = accept | back << 1 | left << 5 | right << 4 | other
            frame.update(pen=pen, room=rng.random() < 0.8, saved=rng.choice((0, 0, 0, 1, 1, 2, 3)),
                         music={number: rng.randrange(2) for number in (4, 49, 53)})
            fading = int(rng.random() < 0.8)
            arm.mem_write(KEYS+6, pack('<H', held))
            arm.mem_write(RUNNING+4, pack('<I', TO_WHITE if fading else 0))
            data = (c.c_int*12)(pen, accept, back, int(held & 0xF0F != 0), left, right, frame['saved'], frame['room'], fading,
                                *(frame['music'][number] for number in (49, 53, 4)))
            events.clear()
            # The same order as in the main loop: what runs on its own, then the state.
            if SAVING in phases:
                call(SAVING, WORK)
                if SAVING not in phases and byte(WORK+0x4B8) == 20:
                    leaving = True
            asked = word(WORK+0x160C)
            call(LEAVE, WORK)
            if asked and byte(WORK+0x4B8) == 20:
                leaving = True
            call(word(STATES+4*byte(WORK+0x4B8)), WORK)
            phases[:] = [phase for phase in phases if phase == SAVING]
            count = native.cardSceneUpdate(mine, data, got, out)
            number, flags = byte(WORK+0x4B8), word(WORK+0x15FC)
            state = LEAVING if leaving else SAVE_WAITING if SAVING in phases else NAMES[number]
            expected = [state, byte(WORK+0x1780), flags >> 5 & 1, flags >> 7 & 1, unpack('<i', arm.mem_read(WORK+0x1494, 4))[0]]
            # The original also forgets the answer when it hides it.
            if not expected[2]:
                expected[3] = out[3]
            assert out[:] == expected, (case, step, data[:], out[:], expected)
            assert got[:count] == events, (case, step, state, got[:count], events)
            texts[out[1]] += 1
            frames += 1
            if leaving or state == FAILED and rng.random() < 0.05:
                ends[state] += 1
                break
        native.cardSceneDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert len(texts) == 15 and sum(ends.values()) > 380 and len(ends) == 2, (texts, ends)
    print(f'Matched {frames:,} frames of the card scene with {ends[LEAVING]} ways out and {ends[FAILED]} failures')
