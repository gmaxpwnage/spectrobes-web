"""Compare the search pulse on the map with 020A86C4 in overlay 1."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1,
                               UC_ARM_REG_R2)

PULSE, SAVE, FIELD, ITEMS = 0x02100000, 0x02130000, 0x02140000, 0x02150000
KINDS, MARKS, MODEL = 0x02158000, 0x02160000, 0x02168000
# Offsets and formats, in the order of `searchTick`.
STATE = [(FIELD + 0x4828, "i"), (FIELD + 0x4824, "i"), (PULSE + 0x708, "i"), (PULSE + 0x6C4, "i"),
         (PULSE + 0x6C8, "i"), (PULSE + 0x6CC, "i"), (PULSE + 0x6D0, "i"), (PULSE + 0x6FC, "i"),
         (PULSE + 0x700, "I"), (PULSE + 0x71A, "h")]
for _wave in range(3):
    STATE += [(PULSE + 0x70C + 2 * _wave, "H"), (PULSE + 0x67C + 4 * _wave, "i"), (PULSE + 0x6DC + 4 * _wave, "i")]
STATE.append((PULSE + 0xA34, "i"))
SIZES = {"i": 4, "I": 4, "h": 2, "H": 2}


def compare_search(arm, call, native):
    rng, points, sounds, messages, order = Random(86), [], [], [], []

    def read(address, kind="i"):
        return unpack("<" + kind, arm.mem_read(address, SIZES[kind]))[0]

    def write(address, *values, kind="i"):
        arm.mem_write(address, pack(f"<{len(values)}{kind}", *values))

    def argument(register):
        return arm.reg_read(register)

    def project(args):
        # The height identifies the mark.
        x, y, z = unpack("<3i", arm.mem_read(args[0], 12))
        index = next(i for i in range(len(points) // 4) if points[4 * i] == y)
        write(args[1], points[4 * index + 1])
        write(args[2], points[4 * index + 2])
        return int(not points[4 * index + 3])

    stubs = {0x0202E9B4: lambda a: 0, 0x020398C0: lambda a: 0, 0x02039638: lambda a: 0, 0x02039484: lambda a: 0,
             0x0202EF04: lambda a: 0, 0x0202EC4C: project, 0x0202752C: lambda a: sounds.append(a[2]),
             0x02099934: lambda a: messages.append(a[0])}

    def stub(uc, pc, size, handler):
        args = [argument(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2)]
        uc.reg_write(UC_ARM_REG_R0, handler(args) or 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, handler, begin=at, end=at) for at, handler in stubs.items()]
    arm.ctl_flush_tb()
    saved = {address: bytes(arm.mem_read(address, 4)) for address in (0x02089AF4, 0x020D8DF4, 0x020D8DF0)}
    write(0x02089AF4, SAVE, kind="I")
    write(0x020D8DF4, FIELD, kind="I")
    ticks = digs = refused = shown = 0
    for session in range(220):
        count = rng.choice((1, 2, 5, 33, 40, 99))
        arm.mem_write(PULSE, bytes(0x1000))
        arm.mem_write(SAVE, bytes(0x1200))
        arm.mem_write(FIELD, bytes(0x5000))
        arm.mem_write(MARKS, bytes(0x4000))
        for slot in range(4):
            write(PULSE + 252 * slot + 0xA0, MODEL, kind="I")
        write(FIELD + 0x28, ITEMS, kind="I")
        write(FIELD + 0x37DC, KINDS, kind="I")
        write(FIELD + 0x83C, count, kind="H")
        kinds = bytes(rng.choice((0, 2, 1, 255)) if i % 4 == 2 else rng.choice((0, 1, 2, 255)) for i in range(32))
        arm.mem_write(KINDS, kinds)
        player = [rng.randrange(-60000, 60000) for _ in range(3)]
        rank = rng.randrange(16)
        reach = call(0x020A9194, rank)
        assert native.searchRangeFor(rank) == reach, rank
        reach = reach or 4915
        width = rng.choice((4096, 8192, 8193, 16384, -8192))
        limit = abs(width // 2 * reach >> 12)
        objects = []
        for i in range(count):
            # Most items lie close to the edge of the range, on one axis.
            near = limit + rng.choice((-2, -1, 0, 1, 2, rng.randrange(-limit - 1, 4096)))
            side = rng.choice((1, -1))
            place = [player[0], rng.randrange(-9000, 9000), player[2]]
            place[rng.choice((0, 2))] += side * near
            item = rng.choice((39, 1, 64, 500, rng.randrange(1, 900)))
            objects += [*(p & 0xFFFFFFFF for p in place), rng.randrange(8) | item << 16, rng.choice((1, 2, 3, 16, 0))]
            write(PULSE + 0x4F0 + 4 * i, MARKS + 64 * i, kind="I")
        write(ITEMS, *objects, kind="I")
        points[:] = sum(([100000 + i, rng.randrange(256), rng.randrange(192), rng.random() < 0.9]
                         for i in range(count)), [])
        for i in range(count):
            write(MARKS + 64 * i + 12, points[4 * i])
        write(PULSE + 0x6FC, reach)
        write(PULSE + 0x700, rng.choice((1, 3, 31)), kind="I")
        write(PULSE + 0x71A, width, kind="h")
        write(PULSE + 0xA34, -1)
        write(SAVE + 0x68, *(rng.getrandbits(32) & rng.getrandbits(32) & rng.getrandbits(32) for _ in range(4)), kind="I")
        write(FIELD + 0x4828, 1)
        fossils = rng.choice((0, 98, 99, 100))
        write(FIELD + 0x481C, fossils)
        write(SAVE + 0x7E, rng.choice((0, 5, 65535)), kind="H")
        for tick in range(rng.randrange(60, 160)):
            if rng.random() < 0.02:
                write(FIELD + 0x4828, 1)
            if rng.random() < 0.02:
                write(FIELD + 0x4896, 0, kind="H")
                write(PULSE + 0xA34, rng.choice((-1, -1, 0)))
            menu, frame = rng.random() < 0.01, rng.randrange(2)
            write(FIELD + 0x4820, int(menu))
            write(0x020D8DF0, rng.randrange(1 << 20) << 1 | frame)
            if rng.random() < 0.1:
                player = [p + rng.randrange(-300, 300) for p in player]
            write(FIELD + 0x37F0, *player)
            touched = rng.random() < 0.15
            mark = rng.randrange(count)
            pen = [points[4 * mark + 1 + axis] + rng.choice((0, 7, 8, 9, -8, -9)) for axis in (0, 1)]
            write(0x02075100, 1)
            write(0x02075114, *((1, 0) if touched else rng.choice(((0, 0), (1, 1), (0, 1)))))
            write(0x0207512C, *pen)
            request = read(FIELD + 0x4896, "H")
            if pen[0] < 0 or pen[1] < 0:  # the touch screen reports (0, 0)
                pen = [0, 0]
            values = (c.c_int * 20)(*(c.c_int(read(*field)).value for field in STATE))
            marks = (c.c_int * (3 * count))(*sum(([read(MARKS + 64 * i, "H"), read(PULSE + 0x71C + 4 * i),
                                                    read(PULSE + 0x8A8 + 4 * i)] for i in range(count)), []))
            dug = (c.c_uint * 4)(*unpack("<4I", arm.mem_read(SAVE + 0x68, 16)))
            find = read(SAVE + 0x10EC, "H")
            inputs = (c.c_int * 11)(request, *player, fossils, menu, touched, *pen, read(SAVE + 0x7E, "H"), not frame)
            out = (c.c_int * 5)()
            sounds.clear(), messages.clear()
            call(0x020A86C4, PULSE)
            native.searchTick(values, marks, (c.c_uint * len(objects))(*objects), count, kinds,
                              (c.c_int * len(points))(*points), inputs, dug, out)
            assert list(values) == [c.c_int(read(*field)).value for field in STATE], (session, tick, list(inputs))
            assert read(PULSE + 0x6D4) == read(PULSE + 0x6D8) == values[6]
            assert list(marks) == sum(([read(MARKS + 64 * i, "H"), read(PULSE + 0x71C + 4 * i),
                                        read(PULSE + 0x8A8 + 4 * i)] for i in range(count)), []), (session, tick)
            assert pack("<4I", *dug) == arm.mem_read(SAVE + 0x68, 16)
            assert out[0] == read(FIELD + 0x4896, "H") and out[1] == read(SAVE + 0x7E, "H")
            dug_now = out[0] != request
            assert read(SAVE + 0x10EC, "H") == (out[2] if dug_now else find), (session, tick)
            assert [out[3] // 100, out[3] % 100][out[3] < 100:] == sounds or not sounds and not out[3]
            assert out[4] == (messages[0] if messages else 0)
            ticks, digs, refused = ticks + 1, digs + dug_now, refused + bool(messages)
            shown += any(marks[::3])
    for hook in hooks:
        arm.hook_del(hook)
    for address, value in saved.items():
        arm.mem_write(address, value)
    assert digs > 50 and refused > 10, (digs, refused)
    print(f"Matched {ticks:,} ticks of the search pulse, {shown:,} with marks, {digs} digs and {refused} refusals")
