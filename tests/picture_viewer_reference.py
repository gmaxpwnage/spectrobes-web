"""The viewer of the picture book: forms, colours, parts, turning the model and leaving."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2

WORK, SAVE, TABLE, SPRITES, BLANK, MODELS_LIST = 0x02140000, 0x02180000, 0x02190000, 0x021A0000, 0x021A8000, 0x021AC000
VIEWER, MODELS, LIST = WORK+0x11BB4, WORK+0x11ED0, WORK+0x11B8C
PEN, KEYS, SAVE_POINTER, DISPLAY = 0x02089BD4, 0x020845FC, 0x02089AF4, 0x02089C10
DONE, SOUND, ROWS, LOOK = 0x02010A88, 0x0202752C, 0x020237B8, 0x020ADA2C
FRAME, START, SETUP = 0x020A80CC, 0x020AAFF0, 0x020A9010
SIZES, FACING = 0x0206F1DC, 0x020B1008
# Texts, sprite pictures, textures and the parts of the models that only draw.
IGNORED = (0x020AAC60, 0x020A9840, 0x020A92D0, 0x020AA8DC, 0x02023714, 0x0201C868, 0x020ACE10, 0x020ACD70, 0x020ACC44,
           0x020ACBC4, 0x020ACAE8, 0x020ACCC4, 0x020AD540, 0x0201DB2C, 0x0201A594, 0x0201A3F0, 0x020196C4, 0x0201E184,
           0x0201A188, 0x02019DE8, 0x0201A144, 0x0201A2E0, 0x0201A288, 0x0201FB50)
# Start, update, x and y of the buttons that matter, in the order of 020A9840; the number goes to viewer+0.
COLORS = [(0x020AB7D0, 0x020AB680, 24 + 72*i, 96, i) for i in range(3)]
PARTS = [(0x020AC14C, 0x020AC03C, 234, 64, 0), (0x020AC14C, 0x020AC03C, 166, 64, 1),
         (0x020AC548, 0x020AC378, 176, 36, 1), (0x020AC548, 0x020AC378, 240, 36, 2), (0x020ABAC4, 0x020AB970, 176, 36, 0)]
BACK = (0x020AC65C, 0x020AC594, 168, 0, 2)


def arrows(first):
    return [(0x020AB608, 0x020AB4DC, 26, 0, first), (0x020AB608, 0x020AB4DC, 134, 0, first+1)]


def row(species):
    # 02022DE8
    return 69 if species == 0 else species-1 if species < 101 else species-79 if species < 201 else \
        species-157 if species < 301 else species-232


def compare_picture_viewer(arm, call, native):
    rng = Random(0x5EE)
    sounds, done = [], False

    def stub(uc, pc, size, user):
        nonlocal done
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == DONE:
            done = True
        elif pc == ROWS:
            uc.reg_write(UC_ARM_REG_R0, TABLE)
        elif pc == LOOK:
            # 020ADA2C without the model's data: forgets the model.
            models = uc.reg_read(1 + UC_ARM_REG_R0)
            uc.mem_write(models+0x65B, b'\0'), uc.mem_write(models, pack('<I', BLANK))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (DONE, SOUND, ROWS, LOOK, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in ((PEN, 48), (KEYS, 8), (SAVE_POINTER, 4), (DISPLAY, 224))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    native.viewerCreate.restype = native.viewerCreateSpecial.restype = c.c_void_p
    native.viewerCreate.argtypes = [c.c_void_p, c.c_int, c.c_int, c.c_void_p]
    native.viewerUpdate.argtypes = [c.c_void_p]*4
    native.viewerDestroy.argtypes = [c.c_void_p]
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    frames, seen, ends = 0, Counter(), 0

    def make(controls):
        made = []
        for i, (start, update, x, y, number) in enumerate(controls):
            at = SPRITES+76*i
            arm.mem_write(VIEWER, pack('<I', number))
            arm.mem_write(at+4, pack('<I', update)), arm.mem_write(at+0x14, pack('<2i', x << 16, y << 16))
            arm.mem_write(at+0x34, pack('<I', VIEWER))
            call(start, LIST, at)
            made.append(at)
        return made

    def tap():
        # Mostly on the buttons.
        x, y = rng.choice(((rng.randrange(8, 52), rng.randrange(2, 30)), (rng.randrange(116, 160), rng.randrange(2, 30)),
                           (rng.randrange(30, 234), rng.randrange(94, 130)), (rng.randrange(232, 256), rng.randrange(62, 90)),
                           (rng.randrange(164, 192), rng.randrange(62, 90)), (rng.randrange(162, 190), rng.randrange(26, 46)),
                           (rng.randrange(226, 254), rng.randrange(26, 46)), (rng.randrange(256), rng.randrange(192))))
        return x, y

    for case in range(600):
        special = case % 6 == 5
        arm.mem_write(WORK+0x11000, bytes(0x2000)), arm.mem_write(SPRITES, bytes(0x1000)), arm.mem_write(SAVE, bytes(0x2000))
        arm.mem_write(TABLE, bytes(0x2000)), arm.mem_write(BLANK, bytes(0x400))
        family, everything = rng.randrange(25) if case % 3 else rng.randrange(22, 25), int(rng.random() < 0.15)
        density = rng.random()
        bits = [sum((rng.random() < density) << bit for bit in range(32)) for _ in range(15)]
        arm.mem_write(SAVE+0x157C, pack('<3I', *bits[:3])), arm.mem_write(SAVE+0x1604, pack('<7I', *bits[3:10]))
        arm.mem_write(SAVE+0x1620, pack('<5I', *bits[10:]))
        arm.mem_write(SAVE+0x1BFC, bytes((family, int(special), 0, everything)))
        call(START, WORK)
        if special:
            models, target = rng.randrange(1, 8), rng.randrange(0, 4000)
            arm.mem_write(WORK+0x12530+0x4AC, pack('<I', MODELS_LIST))
            arm.mem_write(MODELS_LIST, pack('<3I', *(BLANK if models >> i & 1 else 0 for i in range(3))))
            arm.mem_write(MODELS_LIST+0x3C, pack('<i', target))
            sprites = make([BACK])
            mine = native.viewerCreateSpecial(models, target)
        else:
            call(SETUP, WORK)
            controls = COLORS + (PARTS if family < 24 else []) + arrows(0 if family < 22 else 2) + [BACK]
            sprites = make(controls)
            sizes = []
            for i in range(3):
                species = family+1+100*i if family < 22 or i == 2 else 0
                sizes += [unpack('<i', arm.mem_read(SIZES+4*row(species), 4))[0] >> 2, arm.mem_read(FACING+row(species), 1)[0]]
            mine = native.viewerCreate((c.c_uint32*15)(*bits), family, everything, (c.c_int*6)(*sizes))
        done = False
        keys = 0
        out, got = (c.c_int*12)(), (c.c_int*8)()
        for frame in range(700):
            pressed = rng.random() < 0.12
            x, y = tap() if pressed else (rng.randrange(256), rng.randrange(192))
            if rng.random() < 0.05:
                keys = rng.choice((0, 0, 256, 512, 768))
            back = int(rng.random() < (0.002 if frame < 400 else 0.02))
            arm.mem_write(PEN+2, pack('<H', pressed << 2)), arm.mem_write(PEN+40, pack('<2h', x, y))
            arm.mem_write(KEYS+4, pack('<2H', keys, back << 1))
            sounds.clear()
            call(FRAME, WORK)
            if not done:
                for at in sprites:
                    call(word(at+4), LIST, at)
            count = native.viewerUpdate(mine, (c.c_int*6)(pressed, x, y, back, keys >> 9 & 1, keys >> 8 & 1), got, out)
            assert got[:count] == sounds, (case, frame, got[:count], sounds)
            state = unpack('<H', arm.mem_read(VIEWER+4, 2))[0]
            leaving = [arm.mem_read(VIEWER+8, 1)[0], word(WORK+0x11BB0), int(done)]
            if special:
                block = lambda i, at: WORK+0x12530+396*i+at
                expected = [state, *leaving, *(unpack('<i', arm.mem_read(block(i, 0x20), 4))[0] for i in range(3)),
                            *(unpack('<H', arm.mem_read(block(i, 28), 2))[0] for i in range(3))]
                assert out[:10] == expected, (case, frame, out[:10], expected)
            else:
                place, color, part = arm.mem_read(VIEWER+0xD, 3)
                expected = [state, place, color, part, arm.mem_read(VIEWER+0xC, 1)[0], *leaving,
                            unpack('<i', arm.mem_read(MODELS+0x30, 4))[0], unpack('<i', arm.mem_read(MODELS+0x65C, 4))[0],
                            arm.mem_read(MODELS+0x65B, 1)[0], unpack('<H', arm.mem_read(MODELS+44, 2))[0]]
                assert out[:] == expected, (case, frame, (pressed, x, y, back, keys), out[:], expected)
                seen[state] += 1
            frames += 1
            if done:
                ends += 1
                break
        native.viewerDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[state] > 50 for state in range(7)) and ends > 400, (seen, ends)
    print(f'Matched {frames:,} frames of 600 visits to the viewer of the picture book, {ends} of them to the end')
