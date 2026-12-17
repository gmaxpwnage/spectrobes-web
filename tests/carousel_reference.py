"""Compare the two fossil-selection handlers in their original call order."""
import ctypes as c
from itertools import product
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2


class Probe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "current target direction speed progress ticks queued hintTicks "
        "startX startY hit holdTicks scroll previewX labelX successes "
        "x y tap held left right cancel phase hintHidden").split()] + [("trace", c.c_int * 24)]


def cases():
    for index in (0, 1, 50, 98):
        for x, y in product((0, 24, 64, 111, 112, 143, 144, 160, 200, 240),
                            (68, 99, 104, 135, 164, 176)):
            yield Probe(current=index, target=index, x=x, y=y, tap=1)
        for x, y in ((222, 2), (253, 33), (254, 34), (30, 164), (227, 175),
                     (14 + 2 * index, 176), (46 + 2 * index, 191)):
            yield Probe(current=index, target=index, x=x, y=y, tap=1)
        for x, hit, y in product((0, 103, 104, 152, 153, 255), (3, 10), (96, 97)):
            yield Probe(current=index, target=index, startY=120, x=x, y=y, held=1, hit=hit)
        for left, right, cancel in product(range(2), repeat=3):
            yield Probe(current=index, target=index, cancel=cancel, left=left, right=right)
        for direction, queued, ticks, progress in product((-1, 1), (0, 1, 3, 5), (0, 3), (0, 2, 3)):
            yield Probe(current=index, target=(index + direction) % 99, direction=direction,
                        progress=progress, ticks=ticks, queued=queued, speed=1)


def compare_carousel(arm, call, native):
    ctx, save = 0x02100000, 0x02120000
    base = ctx + 0x3198
    preview, label, hint, cancel = (0x02180000 + 128 * i for i in range(4))
    for offset, obj in ((0xF4, preview), (0x14C, label), (0x168, hint), (0x12C, cancel)):
        arm.mem_write(base + offset, pack("<I", obj))
    arm.mem_write(0x02089AF4, pack("<I", save))
    targets = [(0x2752C, 3), (0x2752C, 147), 0x1D068, (0x2752C, 11), 0xA8F80,
               0xA9B14, 0xA9B40, 0xA9A94, 0xA9BD0, 0xA953C, 0xA9688, (0x2752C, 146)]
    observed = []

    def intercept(machine, pc, length, data):
        instruction = unpack("<I", machine.mem_read(pc, 4))[0]
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xffffff
        if target in (0xA9448, 0xA91B4, 0xA9988):
            return
        if target == 0x2752C:
            target = (target, machine.reg_read(UC_ARM_REG_R2))
        observed.append(target)
        machine.reg_write(UC_ARM_REG_R0, hint if target == 0x1D068 else 0)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020A8B84, end=0x020A953C)
    ids = [500 + i if i % 5 else 0 for i in range(99)]
    arm.mem_write(save + 0x12E8, pack("<99I", *ids))
    native_ids = pack("<99H", *ids)
    for count, p in enumerate(cases(), 1):
        p.hintTicks = (0, 59, 60, 61)[count % 4]
        p.successes = 3 if count % 7 == 0 else 0
        p.scroll, p.previewX, p.labelX = 12, 42, 43
        arm.mem_write(base - 2, pack("<10h", 1, p.current, p.target, 0, p.direction,
                                     p.speed, p.progress, p.ticks, p.queued, p.hintTicks))
        arm.mem_write(save + 0x10F7, bytes([p.successes]))
        arm.mem_write(0x02089C90, pack("<H", p.scroll))
        arm.mem_write(0x02089B7A, pack("<HHH", p.right * 16 + p.left * 32, 0, p.cancel * 2))
        arm.mem_write(0x02089BD6, pack("<H", p.tap * 4 + p.held))
        arm.mem_write(0x02089BFC, pack("<HH", p.x, p.y))
        arm.mem_write(0x020BC804, pack("<h2xh2xh", p.startX, p.startY, p.holdTicks))
        arm.mem_write(0x020BB77C, pack("<h", p.hit))
        arm.mem_write(preview + 20, pack("<i", p.previewX << 16))
        arm.mem_write(label + 20, pack("<i", p.labelX << 16))
        arm.mem_write(hint + 38, bytes(1))
        observed.clear()
        call(0x020A8B84, ctx)
        call(0x020A8C70, ctx)
        n = native.carouselTest(c.byref(p), native_ids)
        assert observed == [targets[i] for i in p.trace[:n]], (count, observed, p.trace[:n])
        expected = (p.phase, p.current, p.target, 0, p.direction, p.speed,
                    p.progress, p.ticks, p.queued, p.hintTicks)
        actual = unpack("<10h", arm.mem_read(base - 2, 20))
        assert expected == actual, (count, expected, actual)
        assert arm.mem_read(0x020BC804, 10) == pack("<h2xh2xh", p.startX, p.startY, p.holdTicks)
        assert arm.mem_read(0x020BB77C, 2) == pack("<h", p.hit)
        assert arm.mem_read(0x02089C90, 2) == pack("<H", p.scroll)
        assert arm.mem_read(preview + 20, 4) == pack("<i", p.previewX << 16)
        assert arm.mem_read(label + 20, 4) == pack("<i", p.labelX << 16)
        assert arm.mem_read(hint + 38, 1) == bytes([p.hintHidden * 2])
    arm.hook_del(hook)
    print(f"Matched {count} fossil carousel updates")
