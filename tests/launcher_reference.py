"""Overlay 10: the menu of the developers and its random music."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1

WORK, GROUPS, PIECES = 0x02140000, 0x02097254, 0x02097EB4
POSITION, PRESSED, DOWN, LEAVE = 0x02010F74, 0x0201101C, 0x02011058, 0x02010A88
PLAYING, TICKS, PLAY, FADE, STOP = 0x02043B54, 0x02040F50, 0x020275C8, 0x02027544, 0x02027584
NEXT_PIECE, UPDATE = 0x02096AB0, 0x02096678
ICONS = (0x0200A574, 0x02096F14, 0x02096F08, 0x0200A60C, 0x02007B50, 0x02007FF4, 0x020578AC)


def compare_launcher(arm, call, native):
    rng = Random(0x96678)
    word = lambda at: unpack('<i', arm.mem_read(at, 4))[0]
    pen, pressed, down, playing, ticks = (0, 0), 0, 0, 0, 0
    started, music = False, [-1, 0, 0]

    def stub(uc, pc, size, user):
        nonlocal started
        result = 0
        if pc == POSITION:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), pack('<2i', *pen))
        elif pc == PRESSED:
            result = pressed
        elif pc == DOWN:
            result = down
        elif pc == LEAVE:
            started = True
        elif pc == PLAYING:
            result = playing
        elif pc == TICKS:
            result = ticks & 0xFFFFFFFF
            uc.reg_write(UC_ARM_REG_R1, ticks >> 32)
        elif pc == PLAY:
            music[0] = uc.reg_read(UC_ARM_REG_R1)
        elif pc == FADE:
            assert uc.reg_read(UC_ARM_REG_R1) == 120
            music[1] += 1
        elif pc == STOP:
            music[2] += 1
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (POSITION, PRESSED, DOWN, LEAVE, PLAYING, TICKS, PLAY, FADE, STOP, *ICONS)]
    arm.ctl_flush_tb()
    tunes = unpack('<16i', arm.mem_read(PIECES, 64))
    counts = []
    while word(GROUPS+16*len(counts)) > 0:
        scenes, count = word(GROUPS+16*len(counts)+12), 0
        while word(scenes+16*count) > 0:
            count += 1
        counts.append(count)
    listed = (c.c_int*len(counts))(*counts)
    native.launcherCreate.restype = c.c_void_p
    native.launcherUpdate.argtypes = [c.c_void_p] + [c.c_int]*5 + [c.c_uint64, c.c_void_p, c.c_void_p]
    native.launcherDestroy.argtypes = [c.c_void_p]
    frames, starts, pieces = 0, 0, set()
    for case in range(60):
        arm.mem_write(WORK, bytes(0x16200))
        arm.mem_write(WORK+0x18, pack('<2i', len(counts), -1)), arm.mem_write(WORK+0x64, pack('<25i', *[-1]*25))
        arm.mem_write(WORK+0x116CC, pack('<3i', NEXT_PIECE, 30, 240))
        mine, out, started = native.launcherCreate(len(counts)), (c.c_int*7)(), False
        quiet = rng.random() < 0.3
        for frame in range(16000 if case < 3 else 2000):
            pen = rng.randrange(256), rng.randrange(192)
            if case < 3:
                pen = 0, 0
            elif rng.random() < 0.02:
                pen = rng.choice((223, 224, 255)), rng.choice((95, 96, 127, 128))
            pressed, down = int(rng.random() < 0.1), int(rng.random() < 0.3)
            playing, ticks = int(not quiet or rng.random() < 0.99), rng.getrandbits(64)
            music[:] = -1, 0, 0
            call(UPDATE, WORK)
            native.launcherUpdate(mine, *pen, pressed, down, playing, ticks, listed, out)
            piece = tunes[out[4]] if out[4] >= 0 else -1
            expected = [started, word(WORK+0x1C), word(WORK+0x64), word(WORK+0x60), *music]
            assert [*out[:4], piece, *out[5:]] == expected, (case, frame, pen, pressed, down, out[:], expected)
            frames += 1
            pieces.add(piece)
            if started:
                at = word(word(GROUPS+16*out[1]+12)+16*out[2]+12)
                assert word(WORK+4) == at
                starts += 1
                break
        native.launcherDestroy(mine)

    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    assert starts > 40 and len(pieces) > 8, (starts, pieces)
    print(f'Matched {frames:,} frames of the launcher with {starts} scenes started')


def compare_launcher_display(rom, native):
    from screen_harness import Screen, ITEM
    s = Screen(rom, 10, WORK)
    log = []
    rng = Random(0x02096F14)
    for attr in range(0, 65536, 13):
        s.write(ITEM + 26, pack('<H', attr))
        on = rng.randrange(2)
        s.call(0x02096F14, ITEM, on)
        assert s.half(ITEM + 26) == native.launcherHighlight(attr, on)

    def event(tag, a, b=0, c_=0, d=0):
        log.extend((tag, a, b, c_, d))

    def icon(owner, kind, a, b):
        nonlocal next_slot
        assert (owner, a, b, s.stack()) == (WORK + 0x1164C, 0, 0, 0)
        bank, number, x, y = unpack('<4I', s.read(s.stack(1), 16))
        assert bank == 123
        event(4, kind, number, x, y)
        next_slot += 1
        return 199 + next_slot

    def build(dest, fmt, date):
        nonlocal label
        label = dest, fmt, date

    def text(buffer, x, y, source):
        assert buffer == WORK + (0x15B0C if y == 0 else 0x156F0)
        if y == 0:
            assert source == label[0]
            event(7, x, y, label[1], label[2])
        else:
            event(6, x, y, source)

    def clear(buffer, x, y, width):
        assert buffer - WORK in (0x156F0, 0x15B0C)
        event(8 if buffer == WORK + 0x15B0C else 5, x, y, width, s.stack())

    s.install({
        POSITION: lambda to: s.write(to, pack('<2i', x, y)),
        PRESSED: lambda: pressed, DOWN: lambda: down, NEXT_PIECE: lambda: 0,
        LEAVE: lambda: event(1, 0),
        0x0200A574: lambda owner, index: index,
        0x02096F14: lambda index, on: event(2, index, on),
        0x02096F08: lambda index: event(3, index),
        0x0200A60C: icon, 0x02007B50: clear, 0x02007FF4: text, 0x020578AC: build,
    })
    s.arm.ctl_flush_tb()  # The palette routine above is now intercepted.
    groups = 0
    while s.word(GROUPS + 16*groups):
        groups += 1
    s.write(WORK + 16, pack('<I', 123))
    s.write(WORK + 24, pack('<Ii', groups, -1))
    s.write(WORK + 32, pack(f'<{groups}I', *range(100, 100 + groups)))
    s.write(WORK + 0x64, bytes([255]) * 100)
    s.write(WORK + 0x116CC, pack('<I', NEXT_PIECE))
    native.launcherCreate.restype = c.c_void_p
    native.launcherDraw.argtypes = [c.c_void_p] + [c.c_int]*4 + [c.c_void_p]*2
    native.launcherDestroy.argtypes = [c.c_void_p]
    instance = native.launcherCreate(groups)
    out = (c.c_int * 512)()
    frames = 0

    def frame(px, py, edge=0, held=1):
        nonlocal x, y, pressed, down, next_slot, frames
        x, y, pressed, down, next_slot = px, py, edge, held, 0
        log.clear()
        s.call(UPDATE, WORK)
        if log and log[0] == 1:
            log[1] = s.word(WORK + 4)
        n = native.launcherDraw(instance, x, y, pressed, down, s.ram, out)
        assert log == out[:n], (frames, x, y, log[:25], out[:25])
        frames += 1

    x = y = pressed = down = next_slot = label = 0
    try:
        for group in range(groups):
            frame(group % 8 * 32, group // 8 * 32)
            for i in range(s.word(WORK + 0x60)):
                frame(i % 8 * 32, 64 + i // 8 * 32)
                frame(240, 100, 1)
        for _ in range(2000):
            frame(rng.randrange(256), rng.randrange(192), rng.randrange(2), rng.randrange(2))
    finally:
        native.launcherDestroy(instance)
    print(f'Matched launcher icon and label calls across {groups} groups and {frames:,} frames')


def compare_launcher_icons(rom, native):
    from screen_harness import Screen, ITEM
    s = Screen(rom, 10, WORK)
    rng = Random(0x02096CF8)
    template, output, cells = 0x02097F1C, 0x02088A10, ITEM + 0x1000
    calls = []

    def matrix(owner, angle, x, y):
        assert owner == 0x0208583C + (bank & 3) * 0x108C
        assert (angle, x, y, s.stack()) == (0, sx, sy, 0)
        calls.append('matrix')
        return slot

    s.install({0x020054BC: matrix, 0x0200935C: lambda at: calls.append(at),
               0x02009384: lambda at, src: calls.append((at, src))})
    out = (c.c_int * 13)()
    for case in range(3000):
        retiring, delay = rng.randrange(2), rng.randrange(9)
        sx, sy = rng.randrange(9)*512, rng.randrange(9)*512
        if case % 4 == 0:
            sx = sy = 4096
        flags, bank = rng.randrange(65536), rng.randrange(32)
        cell, x, y = rng.randrange(256), rng.randrange(256), rng.randrange(192)
        loaded, table = rng.randrange(2), rng.choice((0, cells))
        index, slot, offset, count = rng.randrange(-1, 8), rng.randrange(64), rng.randrange(64), rng.randrange(16)
        values = (c.c_int*15)(retiring, delay, sx, sy, flags, bank, cell, x, y, loaded, table, index, slot, offset, count)
        native.launcherIcon(values, out)
        calls.clear()
        s.write(template, pack('<H', flags))
        s.write(WORK, bytes([255])*16)
        s.write(ITEM, pack('<4I', bank, cell, x, y))
        assert s.call(0x02096CF8, WORK, ITEM) == 1
        assert calls == [(WORK+16, template)] and s.read(WORK, 16) == bytes(16)
        assert [s.half(template + n) for n in (0, 4, 6, 26, 42)] == out[:5]
        assert s.word(template + 16) == WORK

        s.write(WORK, pack('<4I', 0, delay, sx, sy))
        if retiring:
            s.call(0x02096F08, WORK)
        s.write(ITEM + 10, pack('<H', flags))
        s.write(ITEM + 22, pack('<hII', index, loaded, table))
        s.write(ITEM + 36, pack('<I', WORK))
        s.write(cells + 8*index, pack('<HH', offset, count))
        calls.clear()
        s.call(0x02096D80, ITEM, 0, 2)
        assert calls == ([] if sx == sy == 4096 else ['matrix'])
        assert [s.half(ITEM+10), s.word(output+4), s.word(output+8)] == out[5:8]
        assert s.word(output+12) == 0 and s.word(output+16) == 0xFFFFFFFF
        calls.clear()
        assert s.call(0x02096C64, WORK) == out[8]
        assert calls == ([WORK+16] if out[8] else [])
        assert s.read(WORK, 16) == pack('<4i', *out[9:13])
    print('Matched 3,000 launcher icon setups, scaling steps and draws')


def compare_launcher_sequence(rom, native):
    from screen_harness import Screen
    s = Screen(rom, 10, WORK)
    rng = Random(0x02095B94)
    log = []
    displays = (0x0208583C, 0x020868C8)
    size = 0x1615C

    def event(tag, a=0, b=0, c_=0, d=0):
        log.extend((tag, a, b, c_, d))

    def allocate(heap, amount):
        assert heap == 0x020844F4
        event(10, amount)
        return WORK

    def set_work(value):
        nonlocal allocated
        allocated = bool(value)

    def clear(zero, work, n):
        assert (zero, work, n) == (0, WORK, size)
        s.write(WORK, bytes(n))
        event(11)

    def add(owner, kind, a, b):
        nonlocal count
        assert (owner, a, b, s.stack()) == (WORK + 0x1164C, 0, 0, 0)
        if not s.stack(1):
            event(13, kind)
            return 0
        _, cell, x, y = unpack('<4I', s.read(s.stack(1), 16))
        event(4, kind, cell, x, y)
        count += 1
        return count

    def drain(owner):
        nonlocal pending
        assert owner == WORK + 0x15F1C
        pending -= 1
        s.write(WORK + 0x15F3C, pack('<I', pending))
        event(24)

    s.install({
        0x02010B48: lambda: phase, 0x02007114: allocate, 0x02006E08: lambda: 0,
        0x02010B5C: set_work, 0x02006E20: lambda: size, 0x02042598: clear,
        0x02095EB4: lambda: event(12), 0x0200A60C: add, 0x02027618: lambda channel: event(14, channel),
        0x02010B1C: lambda: 0, 0x02010AF0: lambda: event(15), 0x02011080: lambda: event(16),
        0x02005714: lambda display: event(17, displays.index(display)),
        0x02002CA0: lambda display: event(18, displays.index(display)),
        0x02010A2C: lambda: event(19), 0x02010A40: lambda: done,
        0x020200F4: lambda target: event(20, target), 0x0200A8AC: lambda: event(21),
        0x02002C1C: lambda display: event(22, displays.index(display)),
        0x0200BFA0: lambda screen: event(23, screen),
        0x0200ECB8: drain, 0x020957E0: lambda: event(25), 0x02006E44: lambda: 0,
        0x02011884: lambda layer, value, speed: event(26, layer, c.c_int(value).value, speed),
        0x0201184C: lambda: done, LEAVE: lambda: event(27),
    })
    s.write(0x020889F8, pack('<2I', 0, 1))
    out = (c.c_int * 256)()
    for case in range(1000):
        phase = case % 5
        allocated = 1 if phase == 1 else rng.randrange(2)
        leaving, pending, done = rng.randrange(2), rng.randrange(4), rng.randrange(2)
        target = rng.randrange(0x02000000, 0x02090000)
        keys = [rng.randrange(65536) for _ in range(4)]
        values = (c.c_int*11)(phase, allocated, leaving, pending, 0, done, target, *keys)
        s.write(WORK, pack('<2I4H', leaving, target, 0, 0, 0, 0))
        # +15F3C is the outstanding work. The ROM spins when +15F50
        # is zero, so only compare runs where the service can drain it.
        s.write(WORK + 0x15F3C, pack('<I', pending))
        s.write(WORK + 0x15F50, pack('<I', 1))
        s.write(0x020845FC + 4, pack('<4H', *keys))
        count = 0
        log.clear()
        if phase < 3:
            if phase == 2 and case % 2:
                phase = 0x7FFFFFFF
            s.call(0x02095B94, WORK if allocated else 0)
            if values[0] == 0:
                assert s.word(WORK+24) == count-1 and s.word(WORK+92) == count
        else:
            s.call(0x02096B38 if phase == 3 else 0x02096B6C)
        event(28, allocated, s.word(WORK), s.word(WORK+4))
        event(29, *unpack('<4H', s.read(WORK+8, 8)))
        n = native.launcherSequence(values, s.ram, out)
        assert log == out[:n], (case, [(i, a, b) for i, (a, b) in enumerate(zip(log, out)) if a != b][:8])
    print('Matched 1,000 launcher setup, frame, teardown and fade paths')
