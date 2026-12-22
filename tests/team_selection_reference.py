"""The choice of the team: dragging, scrolling, turning pages, messages and storing."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R2, UC_ARM_REG_SP

WORK, POOL, TABLE, SAVE, SPRITES = 0x02140000, 0x02160000, 0x02168000, 0x02180000, 0x02190000
SCREEN, NOBODY = WORK+0x11BA4, 0x020AF3D0
PEN, KEYS, SAVE_POINTER, SCENE, DISPLAY, MAPS = 0x02089BD4, 0x02089B70, 0x02089AF4, 0x020B36C0, 0x02089C10, 0x02089CF0
SPRITE, SOUND = 0x0201C868, 0x0202752C
# Texts, tiles, fades and the end of the scene.
IGNORED = (0x02098670, 0x0209DBD0, 0x0209DC7C, 0x0209DD68, 0x0209CFF8, 0x0209D004, 0x02010A88, 0x02042140, 0x02006424)
# In the order of their creation: the pages, the pen, up, down, the bar, the
# frame, twenty cells, the arrow, the tabs and the way out.
CONTROLS = [(0x0209DB54, 0), (0x0209D498, 0), (0x0209E57C, 0), (0x0209E3A0, 0), (0x0209E748, 0), (0x0209FCB4, 0),
            *((0x0209CDA4, i) for i in range(20)), (0x0209EE50, 0), (0x0209F228, 0), (0x0209EB34, 0)]
FAINTED, KEEP_CHILD, EMPTY_TEAM, WELCOME, CHILD_HINT = 0x020B1E28, 0x020B1E1C, 0x020B1E4C, 0x020B1E64, 0x020B1E7C
MESSAGES = (FAINTED, KEEP_CHILD, EMPTY_TEAM, WELCOME, CHILD_HINT)
HELD, VALID, OPEN, ASKING, CLOSING, HINTED = 1, 2, 16, 32, 256, 512
PLACES = [(4, 9), (44, 9), (84, 28), (124, 28), (164, 28), (204, 28), (52, 24)]


def compare_team_selection(arm, call, native, rom):
    rng = Random(0x7EA3)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_us = rom.getFileByName('PackData/_out_US.pck')
    species_table = bytes(pack_us[slice(*unpack_from('<2I', main, 0x5F8B8+4*0x7D2))])
    sounds, message, seen = [], 0, Counter()

    def flags(value=None):
        if value is None:
            return unpack('<H', arm.mem_read(SCREEN, 2))[0]
        arm.mem_write(SCREEN, pack('<H', value))

    def stub(uc, pc, size, user):
        nonlocal message
        if pc == SOUND:
            sounds.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == SPRITE:
            # The messages set these in 020A0490, 020A060C, 020A01CC, 0209FF3C and 0209FDB4.
            message = unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))[0]
            seen[message] += 1
            sounds.append(11)
            flags(flags() | OPEN | (HINTED if message == CHILD_HINT else ASKING if message == EMPTY_TEAM else 0))
            if message == EMPTY_TEAM:
                uc.mem_write(SCREEN+54, b'\1\0')
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (SPRITE, SOUND, *IGNORED)]
    arm.ctl_flush_tb()
    kept = [(at, bytes(arm.mem_read(at, size))) for at, size in
            ((PEN, 48), (KEYS, 16), (SAVE_POINTER, 4), (SCENE, 4), (DISPLAY, 224), (MAPS+0x238, 32), (NOBODY, 64))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE)), arm.mem_write(SCENE, pack('<I', WORK))
    arm.mem_write(DISPLAY, bytes(224)), arm.mem_write(MAPS+0x238, bytes(32))
    native.teamCreate.restype = c.c_void_p
    native.teamCreate.argtypes = [c.c_void_p, c.c_int, c.c_int]
    native.teamUpdate.argtypes = [c.c_void_p]*3
    for name in ('teamRead', 'teamLists', 'teamRecords'):
        getattr(native, name).argtypes = [c.c_void_p]*2
    native.teamDestroy.argtypes = native.teamStore.argtypes = [c.c_void_p]
    index = lambda at: -1 if at == NOBODY else (at-POOL)//64
    frames, stored = 0, 0

    for case in range(160):
        records = bytearray()
        count = rng.choice((3, 12, 40, 120, 256))
        places = rng.sample(range(count), min(count, 7))
        crowded = rng.random() < 0.5
        # Some players have only grown Spectrobes and all of them in the list, others mostly children.
        full, young = case % 8 == 1, case % 8 in (2, 3)
        if full:
            count, places = 256, []
        for i in range(256):
            kind = 1 if full else rng.random()*(0.42 if young else 1)
            species = 0 if i >= count or kind < 0.05 else rng.randrange(1, 23) if kind < 0.4 else \
                rng.choice((rng.randrange(101, 123), rng.randrange(201, 223), 223, 224))
            location = rng.choice((0, 0, 0, 0, 0, 8, 9, 11)) if species and not full else 0
            record = bytearray(rng.randbytes(64)) if species else bytearray(64)
            record[19] = location
            record[:4] = pack('<2H', species, rng.choice((0, 30, 200, 999)) if species else 0)
            record[28:30] = pack('<H', i+1)
            records += record
        for place, i in enumerate(places):
            if crowded or young and place == 6 or rng.random() < 0.3:
                wanted = 1 if place == 6 else place+2
                species = rng.randrange(1, 23) if place == 6 else rng.randrange(101, 123)
                records[64*i:64*i+2], records[64*i+19] = pack('<H', species), wanted
        tutorial, child = rng.randrange(2), rng.randrange(2)
        arm.mem_write(WORK, bytes(0x14000)), arm.mem_write(POOL, bytes(records)), arm.mem_write(TABLE, species_table)
        arm.mem_write(SAVE+0x58, bytes((child,))), arm.mem_write(SAVE+0x10F7, bytes((tutorial,)))
        # 02097C60 without the storage and the textures.
        arm.mem_write(SCREEN+2, b'\2')
        call(0x0209B550, SCREEN)
        arm.mem_write(SCREEN+0x8D8, b''.join(pack('<I', POOL+64*i) for i in range(256)))
        arm.mem_write(SCREEN+0xCE8, pack('<I', TABLE))
        for step in (0x02097FB8, 0x02097EBC):
            call(step, SCREEN)
        call(0x0209B608, SCREEN, 0)
        for i, (handler, number) in enumerate(CONTROLS):
            sprite = bytearray(76)
            sprite[4:8], sprite[0x34:0x38], sprite[0x48] = pack('<I', handler), pack('<I', SCREEN), number
            arm.mem_write(SPRITES+76*i, bytes(sprite))
        mine = native.teamCreate(bytes(records), tutorial, child)
        message, held, steps, x, y, target, last = 0, False, 0, 0, 0, (0, 0), (0, 0)
        # In some cases the player first goes to the children, selects one, scrolls it just out of
        # view and drags the child of the team back to it. That cell is not loaded again.
        script = iter(())
        if young:
            script = iter([(0, 0, 0, 0)]*22+[(1, 0, 150, 8), (0, 1, 150, 8)]+[(0, 0, 0, 0)]*44 +
                          [(1, 0, 72, 94), (0, 1, 72, 94), (1, 0, 249, 88), (0, 1, 249, 88),
                           (1, 0, 68, 40), (0, 0, 72, 74), (0, 0, 72, 74), (0, 1, 72, 74)])
        # The first frame only finds that the screen has faded in.
        for frame in range(-1, rng.choice((300, 900))):
            pressed = released = False
            accept = back = left = right = other = False
            if not held:
                if rng.random() < 0.3:
                    held = pressed = True
                    x, y = rng.choice(([rng.randrange(241), rng.randrange(70, 192)],)*5 + (
                        [rng.randrange(256), rng.randrange(192)], [249, rng.choice((72, 188))], [249, rng.randrange(76, 185)],
                        [rng.choice((150, 150, 188, 197) if young else (91, 92, 92, 150, 181, 197)), rng.choice((0, 8, 16))], [rng.choice((80, 150)), 183]))
                    if rng.random() < 0.25:
                        x, y = (at+rng.randrange(-1, 34) for at in rng.choice(PLACES))
                    if rng.random() < 0.01:
                        x, y = rng.randrange(206, 256), rng.randrange(26)
                    target = rng.choice(([rng.randrange(241), rng.randrange(66, 192)], [24, 94], [rng.randrange(241), 72],
                                         [rng.randrange(241), 189], [at+16 for at in rng.choice(PLACES)],
                                         [at+16 for at in rng.choice(PLACES)]))
                    steps = rng.choice((0, 2, 3, 6, 25))
                    # The last move can lead away from the edge, where the list has scrolled.
                    last = target if rng.random() < 0.5 else (rng.randrange(241), rng.randrange(70, 192))
                else:
                    accept, left, right, other = (rng.random() < 0.06 for _ in range(4))
                    back = rng.random() < 0.004
            elif steps:
                steps -= 1
                target = last if steps < 2 else target
                x, y = (target[0]+rng.randrange(-3, 4), target[1]+rng.randrange(-3, 3)) if steps < 20 else (x, y)
                x, y = min(max(x, 0), 255), min(max(y, 0), 191)
            else:
                held, released = False, True
            scripted = next(script, None)
            if scripted:
                pressed, released, x, y = scripted
                accept = back = left = right = other = held = False
            if case % 4 == 0 and frame == 19:
                pressed, released, held, steps, x, y = True, False, True, 0, 220, 10
            arm.mem_write(PEN+2, pack('<H', pressed << 2 | released << 3))
            arm.mem_write(PEN+40, pack('<2h', x, y))
            keys = accept | back << 1 | right << 4 | left << 5 | other << 9
            arm.mem_write(KEYS+14, pack('<H', keys))
            sounds.clear()
            for i in range(len(CONTROLS)):
                at = SPRITES+76*i
                call(unpack('<I', arm.mem_read(at+4, 4))[0], WORK, at)
            if message:
                at = SPRITES+0x1000
                arm.mem_write(at, bytes(68)), arm.mem_write(at+0x30, pack('<I', SCREEN))
                call(unpack('<I', arm.mem_read(message+4, 4))[0], WORK, at)
                if unpack('<I', arm.mem_read(at+8, 4))[0]:
                    message = 0
            if frame < 0:
                assert not sounds
                continue
            played = (c.c_uint8*16)()
            made = native.teamUpdate(mine, (c.c_int*9)(pressed, released, x, y, accept, back, left, right, keys != 0), played)
            assert list(played[:made]) == sounds, (case, frame, list(played[:made]), sounds)
            state = bytes(arm.mem_read(SCREEN, 0xB8))
            half = lambda offset: unpack_from('<h', state, offset)[0]
            bits, valid = half(0) & 0xFFFF, bool(half(0) & VALID)
            expected = [half(2), bits & HELD, int(valid), int(bits & CLOSING != 0), int(bits & OPEN != 0),
                        int(bool(bits & OPEN) and bool(bits & ASKING) and half(54) == 0), half(8), half(14), half(16), half(18),
                        half(20), half(50), *map(index, unpack_from('<2I', state, 0x60)), arm.mem_read(SAVE+0x58, 1)[0],
                        half(42) if valid else 0, half(44) if valid else 0, *map(index, unpack_from('<29I', state, 0x44))]
            # Cells 7 and 8 hold the selected Spectrobes in the original.
            expected[17+7:17+9] = [-1, -1]
            got = (c.c_int*(17+29))()
            native.teamRead(mine, got)
            assert got[:] == expected, (case, frame, (pressed, released, x, y), got[:], expected)
            seen[half(2), bits & HELD, valid] += 1
            if released or frame % 100 == 0:
                lists = [index(at) for page in range(2)
                         for at in unpack('<257I', arm.mem_read(SCREEN+0xB8+1040*page, 1028))]
                got = (c.c_int*514)()
                native.teamLists(mine, got)
                assert got[:] == lists, (case, frame)
                pool = (c.c_uint8*(64*256))()
                native.teamRecords(mine, pool)
                assert bytes(pool) == bytes(arm.mem_read(POOL, 64*256)), (case, frame)
            frames += 1
            if bits & CLOSING and rng.random() < 0.05:
                break
        call(0x0209C68C, WORK), native.teamStore(mine)
        pool = (c.c_uint8*(64*256))()
        native.teamRecords(mine, pool)
        assert bytes(pool) == bytes(arm.mem_read(POOL, 64*256)), case
        stored += 1
        native.teamDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in kept:
        arm.mem_write(at, data)
    arm.ctl_flush_tb()
    assert all(seen[at] > 5 for at in MESSAGES) and seen[0, 1, True] > 500 and seen[1, 1, True] > 500, seen
    print(f'Matched {frames:,} frames of the team selection and {stored} stored teams')
