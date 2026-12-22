"""Boss figures on the map, the flags of story battles and the rolling floor."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_SP)

BOSS, SPAWN, FIELD, SAVE, MODEL, CLIP = 0x02200000, 0x02202000, 0x02210000, 0x02220000, 0x02230000, 0x02231000
FILES = 0x02300000
PLACE, TICK, ADVANCE = 0x020AF86C, 0x020AF41C, 0x020198A4
LOAD_MODEL, LOAD_CLIP, BIND, SELECT, UNBIND = 0x0201DB2C, 0x0201E184, 0x0201A188, 0x02019DE8, 0x0201A144
GET_COLOR, SET_COLOR, GET_ALPHA, SET_ALPHA = 0x0202F27C, 0x0202EF4C, 0x0202F084, 0x0202EF04
SOUND, FLAG, OFFSET, RECORD = 0x0202752C, 0x02017344, 0x020AB770, 0x02022E78
IGNORED = (0x0201A594, 0x0201A3F0, 0x020196C4, 0x0200667C, 0x02006E44, 0x0201A2E0, 0x020243B8, 0x0202438C)


def compare_boss(arm, call, native):
    rng = Random(0xAF41C)
    loaded, sounds, clip, look = [], [], {}, {}
    flags, offset = set(), [0, 0]
    color = lambda model: (model*2654435761 >> 7) & 0x7FFF if model % 3 else model % 32
    length = lambda file, number: (file+number*5) % 40+25
    record = bytes(200)

    def stub(uc, pc, size, user):
        r = [uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        result = 0
        if pc == LOAD_MODEL:
            loaded.append(r[3])
            if len(loaded) % 2:  # The model comes first, then its texture.
                look.update(color=color(r[3]), alpha=31)
            result = FILES+r[3]
        elif pc == LOAD_CLIP:
            result = FILES+r[3]
        elif pc == BIND:
            uc.mem_write(r[2], pack('<IHHIIIII', r[3], 1, 0, CLIP, 0, 3, 0, 4096))
            clip.update(file=r[3]-FILES)
        elif pc == SELECT:
            clip.update(number=c.c_int16(r[2]).value)
            uc.mem_write(CLIP, pack('<3I', 0, 0, CLIP+16))
            uc.mem_write(CLIP+20, pack('<H', length(clip['file'], clip['number'])))
        elif pc == UNBIND:
            clip.clear()
        elif pc == GET_COLOR:
            result = look['color']
        elif pc == SET_COLOR:
            look['color'] = r[1]
        elif pc == GET_ALPHA:
            result = look['alpha']
        elif pc == SET_ALPHA:
            look['alpha'] = r[1]
        elif pc == SOUND:
            assert r[:2] == [1, 0]
            sounds.append(r[2])
        elif pc == FLAG:
            result = int(r[0] in flags)
        elif pc == OFFSET:
            uc.mem_write(r[1], pack('<i', offset[0]))
            uc.mem_write(r[2], pack('<i', offset[1]))
        elif pc == RECORD:
            result = SPAWN+256
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (LOAD_MODEL, LOAD_CLIP, BIND, SELECT, UNBIND, GET_COLOR, SET_COLOR, GET_ALPHA, SET_ALPHA, SOUND, FLAG,
               OFFSET, RECORD, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    saved = bytes(arm.mem_read(0x02089AF4, 4)), bytes(arm.mem_read(0x020D8DF4, 4))
    arm.mem_write(0x02089AF4, pack('<I', SAVE)), arm.mem_write(0x020D8DF4, pack('<I', FIELD))
    native.bossCreate.restype = c.c_void_p
    color_callback = c.CFUNCTYPE(c.c_int, c.c_int)(color)
    length_callback = c.CFUNCTYPE(c.c_int, c.c_int, c.c_int)(length)
    for name, args in (('bossDestroy', []), ('bossWalk', [c.c_void_p, c.c_int]), ('bossTick', [c.c_int]*3),
                       ('bossSet', [c.c_int]), ('bossAdvance', []), ('bossRead', [c.c_void_p]), ('bossDisplayed', [c.c_void_p])):
        getattr(native, name).argtypes = [c.c_void_p, *args]
    word = lambda address: unpack('<i', arm.mem_read(address, 4))[0]
    half = lambda address: unpack('<H', arm.mem_read(address, 2))[0]
    event = FIELD+0x48BA
    total = husks = vanished = 0

    def check(where):
        nonlocal total
        mine = (c.c_int*32)()
        size = native.bossRead(figure, mine)
        # The model and texture loaded last are the ones on the map.
        shown = loaded[-2:] or [0, 0]
        playing = word(BOSS+0x400) if clip else 0
        expected = [half(BOSS+0x58C), *shown, clip.get('file', 0), clip.get('number', 0), word(CLIP) if clip else 0,
                    playing & 1, playing >> 1 & 1, look.get('color', 0), look.get('alpha', 31), half(BOSS+0x58A),
                    half(BOSS+0x58E), int(word(BOSS+0xCC) == 0), half(BOSS+0x590), arm.mem_read(event, 1)[0],
                    word(BOSS+0x5C), half(BOSS+126), *unpack('<3i', arm.mem_read(BOSS+0x14, 12))]
        assert mine[:size] == expected, (where, mine[:size], expected)
        total += 1

    for case in range(600):
        loaded.clear(), sounds.clear(), clip.clear(), look.clear(), flags.clear()
        model = 35+case % 7
        behavior = rng.choice((0, 0, 1, 1, 2))
        started = rng.randrange(2)
        map_event = rng.choice((0xFFFE, 253, 206, 0))
        position = [rng.randrange(-200000, 200000) for _ in range(3)]
        player = position[2]+rng.choice((-1, 1))*rng.choice((0, 102399, 102400, rng.randrange(200000)))
        arguments = [1, 11, 12]
        story = rng.sample((11, 12, 609), rng.randrange(4))
        flags.update(story)
        hidden = 11 in flags and 12 not in flags
        record = pack('<100H', *(rng.randrange(1, 3000) if i in (0, 1, 8) else 0 if i in (9, 10, 11) else
                                 rng.randrange(4) for i in range(100)))
        arm.mem_write(BOSS, bytes(0x600)), arm.mem_write(FIELD, bytes(0x4C00)), arm.mem_write(CLIP, bytes(64))
        arm.mem_write(SPAWN+256, record)
        arm.mem_write(SAVE+4, pack('<H', map_event))
        arm.mem_write(event, bytes([started]))
        arm.mem_write(FIELD+0x37EC, pack('<i', player))
        arm.mem_write(BOSS+0x16C, pack('<I', MODEL))
        arm.mem_write(MODEL+14, pack('<H', 16)), arm.mem_write(MODEL+28, pack('<I', 64))
        arm.mem_write(SPAWN, pack('<3iIHHIH', *position, 1, 5, 0xFFFF, 2, model))
        arm.mem_write(FIELD+0x1058+2*96+0x10, pack('<3I', behavior, 0, 0))
        arm.mem_write(FIELD+0x1058+2*96+0x1C, pack('<4I', 3, *arguments))
        call(PLACE, BOSS, SPAWN)
        setup = (c.c_int*10)(model, behavior, started, map_event, 609 in flags, hidden, player, *position)
        buffer = c.create_string_buffer(record, 200)
        figure = native.bossCreate(setup, buffer, color_callback, length_callback)
        check((case, 'placed'))
        for tick in range(rng.choice((20, 160))):
            if rng.randrange(40) == 0:
                goal, remaining = [rng.randrange(-200000, 200000) for _ in range(3)], rng.randrange(1, 60)
                arm.mem_write(BOSS+0x2C, pack('<3i', *goal))
                arm.mem_write(BOSS+0x5C, pack('<I', 1)), arm.mem_write(BOSS+126, pack('<H', remaining))
                native.bossWalk(figure, (c.c_int*3)(*goal), remaining)
            # A husk gets no second event, because the map is loaded again before the next battle.
            if rng.randrange(60) == 0 and loaded[-2:] != [110, 109]:
                arm.mem_write(event, b'\1')
                native.bossSet(figure, 1)
            player += rng.choice((0, 0, -9000, 9000))
            offset[:] = [rng.randrange(-9000, 9000) for _ in range(2)]
            arm.mem_write(FIELD+0x37EC, pack('<i', player))
            before = arm.mem_read(event, 1)[0]
            sounds.clear()
            call(TICK, BOSS)
            # The husk's sound covers the first one, should both play at once.
            assert native.bossTick(figure, player, *offset) == (sounds[-1] if sounds else 0), (case, tick, sounds)
            shown = (c.c_int*3)()
            native.bossDisplayed(figure, shown)
            for at in (0x10C, 0x208, 0x304):
                assert shown[:] == [*unpack('<3i', arm.mem_read(BOSS+at, 12))], (case, tick)
            if before and not arm.mem_read(event, 1)[0]:
                vanished += half(BOSS+0x590)
                husks += 55 in sounds
            if clip:
                arm.mem_write(CLIP+32, pack('<II', BOSS+0x3F0, 0))
                arm.mem_write(SPAWN+0x24+1024, pack('<I', CLIP+32))
                call(ADVANCE, SPAWN+1024)
            native.bossAdvance(figure)
            check((case, tick))
        native.bossDestroy(figure)

    for hook in hooks:
        arm.hook_del(hook)
    results = []

    def note(uc, pc, size, user):
        if pc == 0x0201715C:
            uc.reg_write(UC_ARM_REG_R0, half(SAVE+4))
        else:
            assert uc.reg_read(UC_ARM_REG_R0+1) == 1
            results.append(uc.reg_read(UC_ARM_REG_R0))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, note, begin=at, end=at) for at in (0x0201715C, 0x020172F8)]
    arm.ctl_flush_tb()
    lost = 0
    for number in [*range(700), 0xFFFE]:
        for scene, won in ((4, 1), (4, 0), (15, 0), (16, 0), (14, 0), (17, 0), (rng.randrange(30), rng.randrange(3))):
            results.clear()
            previous, hp, full = rng.randrange(30), rng.randrange(900), rng.randrange(900)
            arm.mem_write(SAVE+4, pack('<H', number)), arm.mem_write(event, b'\1')
            arm.mem_write(SAVE+0x78, pack('<3H', 0x2308, scene, previous))
            arm.mem_write(SAVE+0x84, pack('<3i', 1, 2, 3)), arm.mem_write(SAVE+0x87C, pack('<H', 7))
            arm.mem_write(SAVE+0x10E4, pack('<H', won)), arm.mem_write(SAVE+0x15FC, pack('<2H', hp, full))
            arm.reg_write(UC_ARM_REG_SP, 0x023FE000)
            arm.emu_start(0x020983C8, 0x02098644)
            out = (c.c_int*11)()
            native.battleReturn((c.c_int*6)(number, scene, previous, won, hp, full), out)
            expected = [*(results or [0]), arm.mem_read(event, 1)[0], half(SAVE+4),
                        *unpack('<3H', arm.mem_read(SAVE+0x78, 6)), half(SAVE+0x87C),
                        *unpack('<3i', arm.mem_read(SAVE+0x84, 12)), half(SAVE+0x15FC)]
            assert out[:] == expected, (number, scene, won, out[:], expected)
            lost += half(SAVE+0x78) == 256
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    arm.mem_write(0x02089AF4, saved[0]), arm.mem_write(0x020D8DF4, saved[1])
    print(f'Matched 600 boss figures in {total:,} states, {husks} husks and {vanished} vanished, and 4,907 returns '
          f'from battle, {lost:,} of them lost')


def compare_rolling_floor(arm, call, native):
    rng = Random(0x9B5AC)
    saved = bytes(arm.mem_read(0x020D8DF4, 4))
    arm.mem_write(0x020D8DF4, pack('<I', FIELD))
    bent = 0
    for case in range(4000):
        strips = rng.choice((0, 1, 2, rng.randrange(10, 25)))
        size, tilt = rng.choice((12, 12, 7, 30)), rng.choice((910, 910, rng.randrange(1, 8192)))
        edge = lambda i: -i*size*4096
        near = lambda: edge(rng.randrange(strips+2))+rng.choice((0, 1, -1, rng.randrange(-size*4096, size*4096)))
        player, z = near(), near()
        angles = [rng.randrange(65536) for _ in range(32)]
        joints = [rng.randrange(-4096, 4097) if i % 12 < 9 else rng.randrange(-900000, 900000) for i in range(12*(strips+1))]
        arm.mem_write(FIELD, bytes(0x4900))
        arm.mem_write(FIELD+0x630, pack('<h', size)), arm.mem_write(FIELD+0x640, pack('<H', tilt))
        arm.mem_write(FIELD+0x64E, pack('<H', strips)), arm.mem_write(FIELD+0x37EC, pack('<i', player))
        arm.mem_write(FIELD+0x4850, pack('<32H', *angles))
        arm.mem_write(FIELD+0x38C8, pack(f'<{len(joints)}i', *joints))
        call(0x0209B738)
        strip = call(0x0209B6B4)
        call(0x0209B5AC, strip)
        arm.mem_write(BOSS, pack('<3i', 111, 222, z))
        angle = call(0x020AB770, BOSS, BOSS+16, BOSS+20) & 0xFFFF
        expected = [c.c_int(strip).value, *unpack('<2i', arm.mem_read(BOSS+16, 8)), angle]
        mine, turned = (c.c_int*4)(), (c.c_uint16*32)(*angles)
        native.rollFloor((c.c_int*5)(size, tilt, strips, player, z), (c.c_int*len(joints))(*joints), turned, mine)
        assert mine[:] == expected, (case, strips, player, z, mine[:], expected)
        assert bytes(turned) == arm.mem_read(FIELD+0x4850, 64), (case, strips, player)
        bent += expected[1] != 0
    # Later tests hook functions that have run here.
    arm.ctl_flush_tb()
    arm.mem_write(0x020D8DF4, saved)
    print(f'Matched 4,000 positions on rolling floors, {bent:,} of them moved')
