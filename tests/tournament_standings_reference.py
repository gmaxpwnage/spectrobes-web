"""Replay the organiser's podium selection and the guests' award ceremony in overlay 7."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from tournament_fixture import start_screen
from tournament_intermission_reference import POLL, REQUESTS
from tournament_organiser_reference import (RUN, RUNNER, KEYS, PEN, ALLOCATE, SOUND, MAKE_SPRITE, MAKE_PICTURE,
                                           IGNORED, SPRITE_LIST, SPRITES, BUFFER, SCRATCH, RECORD, RECORD_SIZE,
                                           SAVE, WORK, DISPLAY, WORK_POINTER, SAVE_POINTER, LIST)

PROGRAMS = (0x020E4FE4, 0x020E56F8)
LINKED, MUSIC, TEXT, PODIUM = 0x02025D74, 0x020275C8, 0x020CB614, 0x020AA490
MODEL, RELEASE = 0x020CB7E0, 0x020CB6F0


def compare_standings(arm, call, native, rom):
    start, end = unpack('<2I', arm.mem_read(0x0205F8B8+4*0x7CB, 8))
    table = rom.getFileByName('PackData/_out_US.pck')[start:end]
    rows = [table[i:i+80] for i in range(0, len(table), 80)]

    # Test the four selectors on every item, including both weapon groups
    # and non-equipment rows which the award ceremony never requests.
    model = (c.c_int*10)()
    native.equipmentModel.argtypes = [c.c_char_p, c.c_void_p]
    for number, row in enumerate(rows, 1):
        arm.mem_write(SCRATCH, bytes(row))
        values = []
        for entry in (0x020A6EC8, 0x020A6E24, 0x020A6D90, 0x020A6CFC):
            call(entry, SCRATCH)
            values.append(arm.reg_read(UC_ARM_REG_R0))
        if values[2]:
            values[2:] = [*unpack('<4H', arm.mem_read(values[2], 8)), *unpack('<4h', arm.mem_read(values[3], 8))]
        else:
            assert values[3] == 0
            values[2:] = [0]*8
        native.equipmentModel(bytes(row), model)
        assert model[:] == values, (number, model[:], values)

    def worn(bit):
        return [i+1 for i, row in enumerate(rows) if row[77] & (1 << (bit-8))]

    armor, guards = worn(12), worn(9)
    rng = Random(0xA989C)
    events, exits, music = [], Counter(), Counter()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]

    def stub(uc, pc, size, user):
        value = 0
        r0, r1, r2 = (uc.reg_read(reg) for reg in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        if pc == POLL:
            value = state
        elif pc == LINKED:
            value = mask
        elif pc == 0x02023614:
            assert (r0, r1, r2) == (0, equipment[len(requested)], 1)
            requested.append(r1)
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), bytes(rows[r1-1]))
        elif pc == LIST:
            events.extend([600 + r0, r1, r2])
        elif pc == SOUND:
            events.append(r2)
        elif pc == MUSIC:
            events.append(r1)
            music[r1] += 1
        elif pc in REQUESTS:
            events.append(100 + REQUESTS.index(pc))
        elif pc == TEXT:
            events.append(r0)
        elif pc == PODIUM:
            assert r1 == WORK+0x1360 and r2 == SAVE+0x1680
            events.extend([200+r0, *unpack('<3i', uc.mem_read(r1, 12))])
        elif pc in (MAKE_SPRITE, MAKE_PICTURE):
            value = SPRITES + 0x800
        elif pc == ALLOCATE:
            value = SCRATCH
        elif pc in (MODEL, RELEASE):
            index = (BUFFER+0x25A0, BUFFER+0x2744).index(r1)
            if pc == MODEL:
                tracks, start, scale = unpack('<3I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 12))
                events.extend([300 + index, r2, uc.reg_read(UC_ARM_REG_R3), scale, None,
                               *unpack('<4H', uc.mem_read(tracks, 8)), *unpack('<4h', uc.mem_read(start, 8))])
            else:
                events.append(400 + index)
        uc.reg_write(UC_ARM_REG_R0, value)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (*REQUESTS, POLL, LINKED, LIST, SOUND, MUSIC, PODIUM, MAKE_SPRITE, MAKE_PICTURE, ALLOCATE, *IGNORED,
              MODEL, RELEASE, 0x02019590, 0x02019568, 0x02023614)]
    arm.ctl_flush_tb()
    saved = [(at, bytes(arm.mem_read(at, size))) for at, size in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224), (PEN, 24), (KEYS, 16), (0x02089CF8, 4), (SAVE+0x1574, 4))]
    arm.mem_write(0x02089CF8, pack('<I', SPRITES+0xC00))
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    native.standingsCreate.restype = c.c_void_p
    native.standingsCreate.argtypes = [c.c_char_p, c.c_uint32, c.c_void_p, c.c_char_p]
    native.standingsFrame.argtypes = [c.c_void_p]*6
    native.standingsDestroy.argtypes = [c.c_void_p]
    frames = drops = 0
    for case in range(120):
        role = case % 2
        record, initial, members, guests = start_screen(arm, call, rng, case, role, PROGRAMS[role], 71)
        equipment = (armor[(case//2) % len(armor)], guards[(case//2) % len(guards)])
        requested = []
        arm.mem_write(SAVE+0x1574, pack('<B2xB', equipment[1], equipment[0]))
        items = b''.join(rows[i-1] for i in equipment)
        mine = native.standingsCreate(record, SAVE, (c.c_int*8)(*initial), items)
        out, got, save = (c.c_int*19)(), (c.c_int*48)(), (c.c_uint8*RECORD_SIZE)()
        command = 71
        for frame in range(2300):
            mask = rng.choice((members, members, 1))
            state = 5 if case < 2 else rng.randrange(7)
            pressed, held = rng.randrange(2), rng.randrange(2)
            x = rng.choice((7, 8, 71, 72, 119, 120, 183, 184, 239, 240, 247, 248))
            y = rng.choice((1, 2, 33, 34, 55, 56, 59, 63, 64, 115, 181, 182, 189, 190, 191))
            old_x = rng.choice((79, 80, 103, 104, 115, 116, 139, 140, 151, 152, 175, 176))
            old_y = rng.choice((7, 8, 31, 32))
            keys = rng.choice((0, 0, 0, 1, 2, 3))
            if frame == 140 or case < 2 and frame == 1:
                command = 0x1000 | sum(slot << (i*4) for i, slot in enumerate(guests[:3]))
                if case % 4 == 0:
                    command = 0x1000 | guests[1]
            elif role and frame < 140 and case >= 2 and rng.random() < 0.25:
                command = half(WORK+0x12E8)
            words = [command, mask]
            for _ in range(15):
                words.extend((71 if rng.random() < 0.9 else 0, 0))
            arm.mem_write(WORK+0x12A2, pack('<32H', *words))
            arm.mem_write(PEN+2, pack('<H12x4H', held | pressed << 2, x, y, old_x, old_y))
            arm.mem_write(KEYS+14, pack('<H', keys))
            events.clear()
            call(RUN, WORK, RUNNER)
            exit = 0
            if read(WORK+4) == 0x0207495C:
                assert read(SAVE+0x163C) == 0x020E57E8
                exit = 1
            elif read(WORK) == 1:
                assert read(WORK+4) == 0x02074614 and read(RECORD) == 0x020E57E8
                exit = 2
            elif read(RUNNER+8) <= 3:
                for i, (update, _) in enumerate(SPRITE_LIST):
                    call(update, WORK, SPRITES+76*i)
            if read(BUFFER+0x28E8):
                events.insert(0, 210)
                arm.mem_write(BUFFER+0x28E8, bytes(4))
            for i, event in enumerate(events):
                if event is None:
                    events[i] = read(BUFFER + (0x260C if events[i-4] == 300 else 0x27B0))
            inputs = (c.c_int*9)(pressed, held, x, y, old_x, old_y, keys, mask, state)
            count = native.standingsFrame(mine, inputs, (c.c_uint16*32)(*words), out, got, save)
            assert got[:count] == events, (case, frame, inputs[:], got[:count], events)
            drops += bool(events and events[0] == 208 and events[-1] == 2)
            expected = [8 if exit else read(RUNNER+8), exit, read(WORK+0x638), read(BUFFER+0x2588),
                        read(BUFFER+0x2580), read(BUFFER+0x2584), *(read(WORK+at) for at in
                        (0x135C, 0x1350, 0x1354, 0x1358)), half(WORK+0x12E8), half(WORK+0x12EA),
                        half(DISPLAY+108) & 31, half(DISPLAY+220) & 31,
                        unpack('<h', arm.mem_read(DISPLAY+26, 2))[0], *unpack('<3i', arm.mem_read(WORK+0x1360, 12)),
                        half(WORK+0x136C)]
            assert half(DISPLAY+26) == half(DISPLAY+30)
            assert out[:] == expected, (case, frame, inputs[:], out[:], expected)
            theirs = arm.mem_read(RECORD, RECORD_SIZE)
            assert bytes(save)[4:] == theirs[4:], (case, frame, [hex(i) for i in range(4, RECORD_SIZE) if save[i] != theirs[i]])
            frames += 1
            if exit:
                exits[role, exit] += 1
                break
        assert not requested or tuple(requested) == equipment
        native.standingsDestroy(mine)
    for hook in hooks:
        arm.hook_del(hook)
    for at, value in saved:
        arm.mem_write(at, value)
    arm.ctl_flush_tb()
    assert len(exits) == 4 and sum(exits.values()) == 120 and drops and music[51] and music[46], (exits, drops, music)
    print(f'Matched {frames:,} standings frames with {drops} placements and {sum(music.values())} ceremonies')
