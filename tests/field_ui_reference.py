"""Synthetic excavation UI state shared by the ARM9 and C++ scene drivers."""
import ctypes as c
from itertools import product
from struct import pack, unpack


class FieldProbe(c.Structure):
    _fields_ = [(name, c.c_int) for name in (
        "keys x y ready locked canFinish choice phase ticks cursor minutes seconds "
        "fraction angle control dialogState toolState toolTimer").split()] + [
        ("positions", c.c_int * 9), ("flags", c.c_int * 3), ("digits", c.c_int * 6),
        ("background", c.c_ubyte * 16), ("released", c.c_int), ("releaseX", c.c_int),
        ("releaseY", c.c_int), ("dragX", c.c_int), ("dragY", c.c_int), ("tools", c.c_int * 3),
        ("highlightedSlot", c.c_int), ("allowTool5", c.c_int), ("notified", c.c_int),
        ("level", c.c_int), ("experience", c.c_int), ("slid", c.c_int * 4)]


def field_cases(scene, step, root, intro, mode):
    if step == 3 and mode:
        yield FieldProbe(phase=2, x=144, y=68, allowTool5=1, notified=1), 1
        yield FieldProbe(phase=2, x=48, y=28), 1
        return
    yield FieldProbe(keys=root), intro
    if scene:
        return
    if step == 3:
        for phase, ticks in product(range(5), (1, 2)):
            yield FieldProbe(phase=phase, ticks=ticks), 0
        for x, y in product((48, 96, 144, 224), (3, 28, 68, 108, 150, 180)):
            yield FieldProbe(phase=2, x=x, y=y), 1
        for cursor, y in product(range(6, 15), (28, 68, 108, 150)):
            yield FieldProbe(phase=3, cursor=cursor, released=1, releaseX=240, releaseY=y), 0
    if step in (4, 5):
        for choice in (0, 1):
            for keys in (1, 2, 3, 16, 32, 49):
                yield FieldProbe(keys=keys, choice=choice), 0
            for x, y in ((54, 112), (102, 136), (103, 120), (126, 112),
                         (174, 136), (175, 120), (60, 111), (60, 137)):
                yield FieldProbe(keys=2, x=x, y=y, choice=choice), 1


def toolbar_cases():
    yield FieldProbe(ready=1, notified=1), 0
    for y in (2, 3, 19, 20, 28, 60, 68, 100, 108, 140, 141, 173, 174, 189, 190):
        yield FieldProbe(ready=1, x=224, y=y, canFinish=1), 1
    yield FieldProbe(ready=1, keys=2), 0
    yield FieldProbe(ready=1, keys=2, locked=1), 0
    yield FieldProbe(ready=1, x=240, y=150), 1
    yield FieldProbe(ready=1, x=223, y=180, keys=2), 1


class FieldMemory:
    def __init__(self, arm, ctx):
        self.arm, self.ctx = arm, ctx
        self.sin_cos = bytes(arm.mem_read(0x0206F47C, 16384))
        self.digits = unpack("<10I", arm.mem_read(0x020BB564, 40))
        self.objects = [0x02150000 + i * 256 for i in range(30)]
        for offset, start, count in ((0x169B8, 0, 6), (0x16A54, 6, 9),
                                     (0x169F8, 15, 3), (0x16A28, 18, 6)):
            arm.mem_write(ctx + offset, pack(f"<{count}I", *self.objects[start:start+count]))
        arm.mem_write(ctx + 0x16A78, pack("<I", self.objects[24]))
        arm.mem_write(ctx + 0x16A40, pack("<3I", *self.objects[25:28]))
        arm.mem_write(ctx + 0x16974, pack("<I", self.objects[28]))
        arm.mem_write(ctx + 0x16928, pack("<9H", 1, 1, 1, 1, 1, 0, 1, 1, 1))

    def reset(self, p, index):
        arm, ctx = self.arm, self.ctx
        p.minutes, p.seconds, p.fraction = (99 if index % 2 else 12), 59, (9832, 9833, 9999)[index % 3]
        p.angle, p.control = (index * 7919) & 65535, 0x405
        arm.mem_write(ctx + 0x16A22, pack("<3H", 1, 2, 3))
        for obj in self.objects[25:28]:
            arm.mem_write(obj + 8, bytes(4))
        arm.mem_write(self.objects[24] + 20, pack("<ii", -64 << 16, -64 << 16))
        arm.mem_write(0x02089BE8, pack("<HH", p.releaseX, p.releaseY))
        p.dialogState, p.toolState, p.toolTimer = 1, 1, 8
        arm.mem_write(0x02084602, pack("<H", p.keys))
        arm.mem_write(0x02089BFC, pack("<HH", p.x, p.y))
        arm.mem_write(0x02089C10, pack("<I", p.control))
        arm.mem_write(ctx + 0x16C24, pack("<I", p.ready))
        arm.mem_write(ctx + 0x16914, pack("<H", p.canFinish))
        arm.mem_write(ctx + 0x16A82, pack("<H", p.locked))
        arm.mem_write(ctx + 0x16932, pack("<H", p.allowTool5))
        arm.mem_write(ctx + 0x1691A, pack("<HI", 0, p.notified))
        arm.mem_write(ctx + 0x16920, pack("<4H", 1, p.minutes, p.seconds, p.fraction))
        arm.mem_write(ctx + 0x1693C, pack("<HH", p.angle, p.choice))
        arm.mem_write(ctx + 0x16A4C, pack("<HhH", p.phase, p.cursor, p.ticks))
        arm.mem_write(ctx + 0x16C1C, pack("<I", p.dialogState))
        arm.mem_write(ctx + 0x16A86, pack("<H", p.toolState))
        arm.mem_write(ctx + 0x16C08, pack("<H", p.toolTimer))
        for i, obj in enumerate(self.objects[6:15]):
            arm.mem_write(obj + 20, pack("<i", i * 65536))
        for i, obj in enumerate(self.objects[15:18]):
            arm.mem_write(obj + 38, bytes([64 + i]))

    def check(self, p, observed):
        read, ctx = self.arm.mem_read, self.ctx
        assert read(ctx + 0x16922, 6) == pack("<3H", p.minutes, p.seconds, p.fraction)
        assert read(ctx + 0x1693C, 4) == pack("<HH", p.angle, p.choice)
        assert read(ctx + 0x16A4C, 6) == pack("<HhH", p.phase, p.cursor, p.ticks)
        assert read(ctx + 0x16C1C, 4) == pack("<I", p.dialogState)
        assert read(ctx + 0x16A86, 2) == pack("<H", p.toolState)
        assert read(ctx + 0x16C08, 2) == pack("<H", p.toolTimer)
        assert read(0x02089C10, 4) == pack("<I", p.control)
        assert read(ctx + 0x16A22, 6) == pack("<3H", *p.tools)
        assert read(ctx + 0x16A82, 2) == pack("<H", p.locked)
        assert read(ctx + 0x1691A, 2) == pack("<H", p.notified)
        for slot, obj in enumerate(self.objects[25:28]):
            assert (read(obj + 8, 4) == pack("<I", 0x020B249C)) == (slot == p.highlightedSlot)
        assert read(self.objects[24] + 20, 8) == pack("<ii", p.dragX << 16, p.dragY << 16)
        for obj, position in zip(self.objects[6:15], p.positions):
            assert read(obj + 20, 4) == pack("<i", position)
        for obj, flags in zip(self.objects[15:18], p.flags):
            assert read(obj + 38, 1)[0] == flags
        if 0xA156C in observed:
            for obj, digit in zip(self.objects, p.digits):
                assert read(obj + 8, 4) == pack("<I", self.digits[digit])
        if 0xA185C in observed:
            assert read(0x02089CB0, 16) == bytes(p.background)
