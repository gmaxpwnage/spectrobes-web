"""Overlay 6 dialog dispatch with synthetic inputs and rendering services."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC

CTX = 0x02100000
SAVE = 0x02120000
CURSOR = 0x02130000
DISPLAY = 0x02089C10
GLOBAL = 0x020E0AD0


class Probe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "phase choice page selection x y ticks off hidden buttons touch penX penY "
        "blend weights brightness stage sprite counter exitSelection exiting task").split()] + [
        ("models", c.c_int * 9), ("events", c.c_int * 16)]


def compare_dialogs(arm, call, native):
    rng = Random(610)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    models = [0xB54+i*752+offset for i in range(3) for offset in (0x29C, 0x2B8, 0x2D4)]

    def intercept(uc, pc, size, data):
        nonlocal task, allocations
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        target = (pc+8+4*ins) & 0xFFFFFF
        if target in (0x988A8, 0x988C0, 0x9D8CC):
            return
        a, _, d, e = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        result = 0
        if target == 0x10F74:
            uc.mem_write(a, pack("<ii", p.penX, p.penY))
        elif target == 0x1101C:
            result = p.touch
        elif target == 0x2752C:
            events.append(100+d)
        elif target == 0x9DD30:
            events.append(a)
        elif target == 0x4A694:
            events.append(200)
        elif target == 0x1D068:
            allocations += 1
            result = CURSOR if p.phase == 1 and allocations == 3 else CURSOR+0x800+allocations*64
            uc.mem_write(result+20, pack("<II", d << 16, e << 16))
        elif target == 0x10AAC:
            task = {0x0209B408: 13, 0x0209A1B4: 14}[a]
        elif target not in (0x9DDB8, 0x9DC60, 0x4A018, 0xA3E5C, 0xA443C, 0xA4420, 0x15200):
            raise AssertionError(hex(target))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x0209CD54, end=0x0209DC60)
    for i in range(1600):
        events, task, allocations = [], 0, 0
        p = Probe()
        p.phase = i % 9 if i < 900 else 3
        p.choice = (i // 9) % 3
        p.page = rng.randrange([2,1,3][p.choice])
        p.selection = rng.randrange(2)
        p.x, p.y = 70+80*p.selection, 53
        p.ticks, p.off = rng.choice([0, 15, 16, 23, 24]), rng.randrange(2)
        p.buttons = rng.choice([0, 0, 1, 2, 3, 8, 16, 32, 33, 48])
        p.touch = rng.randrange(2)
        p.penX = rng.choice([76,77,92,106,107,156,157,172,186,187])
        p.penY = rng.choice([39,40,50,59,60])
        p.blend, p.weights, p.brightness = 45, 78, 2
        p.stage, p.sprite, p.counter, p.exitSelection = 4, 7, 2, 1
        p.models[:] = [rng.randrange(2) for _ in models]
        buf = bytearray(0x1EC8)
        for offset, value in zip(models, p.models):
            buf[offset:offset+4] = pack("<I", value)
        buf[0x1C90:0x1C97] = pack("<IBBB", p.selection, p.phase, p.page, p.choice)
        buf[0x1C84], buf[0xB18] = p.stage, p.sprite
        buf[0xAA4:0xAB0] = pack("<III", CURSOR, p.ticks, p.off)
        if p.phase != 1:
            buf[0xAB0:0xAB8] = pack("<II", CURSOR+64, CURSOR+128)
        arm.mem_write(CTX, bytes(buf))
        arm.mem_write(CURSOR, bytes(0x1000))
        arm.mem_write(CURSOR+20, pack("<ii", p.x << 16, p.y << 16))
        arm.mem_write(DISPLAY+80, pack("<HHH", p.blend, p.weights, p.brightness))
        arm.mem_write(GLOBAL, pack("<IIII", p.counter, p.exitSelection, 0, 0))
        arm.mem_write(0x02084602, pack("<H", p.buttons))
        call(0x0209CD54, CTX)
        native.dialogTest(c.byref(p))
        buf = arm.mem_read(CTX, len(buf))
        expected = unpack_from("<IBBB", buf, 0x1C90)
        assert expected == (p.selection,p.phase,p.page,p.choice), (i, expected, p.selection,p.phase,p.page)
        assert list(unpack_from("<II", buf, 0xAA8)) == [p.ticks, p.off]
        assert buf[0x1C84] == p.stage and buf[0xB18] == p.sprite
        assert [unpack_from("<I", buf, o)[0] for o in models] == p.models[:]
        assert unpack_from("<HHH", arm.mem_read(DISPLAY+80, 6)) == (p.blend,p.weights,p.brightness)
        assert unpack_from("<IIII", arm.mem_read(GLOBAL,16)) == (p.counter,p.exitSelection,0,p.exiting)
        assert unpack_from("<ii", arm.mem_read(CURSOR+20,8)) == (p.x << 16,p.y << 16), i
        assert arm.mem_read(CURSOR+38,1)[0] & 1 == p.hidden
        assert task == p.task
        assert p.events[:] == events + [0]*(16-len(events)), (i,events,p.events[:])
    arm.hook_del(hook)
    print("Matched 1,600 title dialog updates")


class ModalProbe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "task result save pending backup available claimed playing page count "
        "pressed touched phase choice stage sprite warning status mode").split()] + [
        ("events", c.c_int*16)]


def compare_modals(arm, call, native):
    rng = Random(611)
    entries = {13: 0x0209B408, 14: 0x0209A1B4, 15: 0x0209A42C,
               16: 0x0209A630, 17: 0x0209A9EC}
    targets = {addr: task for task, addr in entries.items()}

    def intercept(uc, pc, size, data):
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        dest = (pc+8+ins*4) & 0xFFFFFF
        if dest == 0x9A78C:
            return
        a, b, d = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        result = 0
        if dest in (0x15258, 0x1436C, 0x15490):
            result = p.result
        elif dest == 0x10A88:
            stack.pop()
        elif dest == 0x10AAC:
            stack.append(targets[a])
        elif dest == 0x9DD30:
            events.append(a)
        elif dest == 0x2752C:
            events.append(100+d)
        elif dest == 0x275C8:
            events.append(200+b)
        elif dest == 0xA3A3C:
            events.append(300+b)
        elif dest == 0x1FB50:
            events.append(400 if b == 1 else 401)
        elif dest == 0x984BC:
            events.append(402)
        elif dest == 0x4A694:
            events.append(403)
        elif dest == 0x165B0:
            events.append(404)
        elif dest == 0x17344:
            assert a == 169
            result = p.available
        elif dest == 0x1101C:
            result = p.touched
        elif dest == 0x341C4:
            result = p.playing
        elif dest == 0x22D04:
            assert a == 34
            result = 7
        elif dest == 0x1D068:
            result = CURSOR
        elif dest not in (0xA0498, 0xA10A8, 0x9DFB0, 0x96480, 0x9653C, 0xA0F48,
                          0x9DDB8, 0x9DC60, 0x234D0, 0x42738, 0x27584, 0x4A018):
            raise AssertionError(hex(dest))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x0209A1B4, end=0x0209B6C8)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for i in range(1000):
        p = ModalProbe()
        p.task, p.result = 13+i%5, (i//5)%5
        # 0209A1B4 only pushes the reward task while save state is 3.
        p.save = 3 if p.task == 15 else rng.choice([0,1,3,3,5])
        p.pending, p.backup, p.available, p.claimed, p.playing, p.touched = (
            rng.randrange(2) for _ in range(6))
        p.page, p.count = rng.randrange(2), rng.choice([0,1,98,99])
        p.pressed = rng.choice([0,1,8])
        stack, events = [9, p.task], []
        arm.mem_write(CTX, bytes(0x1EC8))
        arm.mem_write(CTX+0x1EC4, pack("<I", p.pending))
        arm.mem_write(CTX+0x1EB4, bytes([p.page]))
        arm.mem_write(CTX+0x1C84, bytes([13]))
        arm.mem_write(CTX+0xB18, bytes([7]))
        arm.mem_write(SAVE+0x1636, pack("<HBB", p.save, p.claimed, 0))
        arm.mem_write(SAVE+0x1120, pack("<I", p.backup))
        arm.mem_write(SAVE+0x150B, bytes([p.count]))
        arm.mem_write(0x02084602, pack("<H", p.pressed))
        call(entries[p.task], CTX)
        buf = arm.mem_read(CTX, 0x1EC8)
        native.modalTest(c.byref(p))
        assert stack[-1] == p.task, (i, stack, p.task)
        assert p.events[:] == events+[0]*(16-len(events)), (i,events,p.events[:])
        for value, offset in [(p.page,0x1EB4), (p.phase,0x1C94), (p.choice,0x1C96),
                              (p.stage,0x1C84), (p.sprite,0xB18), (p.warning,0x1EB8),
                              (p.status,0x1C98), (p.mode,0x4D0)]:
            assert value == buf[offset], (i,hex(offset),value,buf[offset])
        for value, offset in [(p.save,0x1636), (p.claimed,0x1638), (p.backup,0x1120), (p.count,0x150B)]:
            assert value == arm.mem_read(SAVE+offset, 1)[0], (i,hex(offset),value)
    arm.hook_del(hook)
    print("Matched 1,000 title save, backup and reward tasks")
