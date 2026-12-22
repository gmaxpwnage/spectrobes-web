"""Keyboard comparisons using the cartridge's original key and glyph tables."""
import ctypes as c
from itertools import product
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R1, UC_ARM_REG_R2)


def compare_filter(arm, call, native):
    name, normalized, table = 0x02100000, 0x02101000, 0x02102000
    for i in range(560):
        raw = pack("<12H", i, 0, 33, 34, *([65535] * 8))
        arm.mem_write(name, raw)
        call(0x020230DC, name, normalized)
        call(0x02023098, normalized)
        call(0x02023014, normalized)
        expected = list(unpack("<12H", arm.mem_read(normalized, 24)))
        expected = expected[:expected.index(65535) + 1]
        for suffix in ([], [11]):
            words = [42, 65535, *expected[:-1], *suffix, 65535, 65534]
            data = pack(f"<{len(words)}H", *words)
            arm.mem_write(table, data)
            result = call(0x02022F5C, normalized, table)
            out = (c.c_uint16 * 12)()
            assert native.filterTest(raw, data, len(words), out) == result
            assert out[:len(expected)] == expected
    print("Matched 1,120 name normalization and validation cases")


class EntryProbe(c.Structure):
    _fields_ = [(name, c.c_int) for name in (
        "kind phase ready ticks tap buttons reject recordFlag category variant "
        "transition frame blend right left result nextStep registration registeredVariant"
    ).split()] + [("saved", c.c_uint16 * 12)]


def entry_cases():
    for kind in range(3):
        for phase, ready, keys, ticks in product((1, 2, 5, 65535), range(2), range(3), (38, 39)):
            yield EntryProbe(kind=kind, phase=phase, ready=ready, buttons=keys == 1,
                             tap=keys == 2, ticks=ticks)
        for reject, flag, category in product(range(2), repeat=3):
            yield EntryProbe(kind=kind, phase=1, ready=1, buttons=1, reject=reject,
                             recordFlag=flag, category=category, variant=2)
    for phase, transition, frame, scroll in product((0, 3, 4), range(4), (1, 5, 6), (0, 40, 48)):
        yield EntryProbe(phase=phase, transition=transition, frame=frame, right=scroll,
                         blend=0x010F if transition == 0 else 0x0F01, ready=1)


def compare_entry(arm, call, native):
    ctx, save, rename, display = 0x02100000, 0x02120000, 0x02130000, 0x02089C10
    arm.mem_write(0x02089AF4, pack("<I", save))
    arm.mem_write(save + 0x10F0, pack("<I", rename))
    execute = {0xAC454, 0xAC4C8, 0xAF040, 0xAEFC4, 0xAED24, 0xAEE24}

    def intercept(machine, pc, length, data):
        nonlocal next_step
        instruction = unpack("<I", machine.mem_read(pc, 4))[0]
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xffffff
        if target in execute:
            return
        if target in (0x1269C, 0x13C7C):
            registration.append((machine.reg_read(UC_ARM_REG_R0), machine.reg_read(UC_ARM_REG_R1)))
        if target == 0x10B30:
            next_step = machine.reg_read(UC_ARM_REG_R0)
        result = {0xACDE0: p.buttons, 0x22EE0: p.reject}.get(target, 0)
        machine.reg_write(UC_ARM_REG_R0, result)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020AA430, end=0x020AF124)
    arm.ctl_flush_tb()  # Other tests have run parts of this code without the hook.
    for count, p in enumerate(entry_cases(), 1):
        next_step, registration = 0, []
        arm.mem_write(ctx, bytes(0x35C0))
        arm.mem_write(ctx + 0x35B8, pack("<I", p.ready))
        arm.mem_write(ctx + 0x3196, pack("<H", p.phase))
        arm.mem_write(ctx + 0x3170, pack("<HH", p.transition, p.frame))
        arm.mem_write(ctx + 0x330A, pack("<HHH", 518, 0, p.recordFlag))
        arm.mem_write(ctx + 0x3324, bytes([p.category, p.variant]))
        arm.mem_write(ctx + 0x339C, pack("<6H", p.kind, 0, 0, 0, 2, 8))
        arm.mem_write(ctx + 0x33A8, pack("<12H", 33, 34, *([65535] * 10)))
        arm.mem_write(ctx + 0x33CE, pack("<H", p.ticks))
        arm.mem_write(0x02089B7E, pack("<H", p.buttons))
        arm.mem_write(0x02089BD6, pack("<H", p.tap * 4))
        arm.mem_write(display + 194, pack("<H", p.blend))
        arm.mem_write(display + 20, pack("<HHH", p.left, 0, p.right))
        output = (ctx + 0x3560, rename + 32, save + 0x10F8)[p.kind]
        arm.mem_write(output, bytes([0x55] * 24))
        call(0x020AA430 if p.kind == 2 else 0x020AA54C, ctx)
        native.entryTest(c.byref(p))
        assert arm.mem_read(ctx + 0x3196, 2) == pack("<H", p.phase), count
        assert arm.mem_read(ctx + 0x33CE, 2) == pack("<H", p.ticks)
        assert arm.mem_read(ctx + 0x33D2, 2) == pack("<H", p.result)
        assert arm.mem_read(ctx + 0x3170, 4) == pack("<HH", p.transition, p.frame)
        assert arm.mem_read(display + 194, 2) == pack("<H", p.blend)
        assert arm.mem_read(display + 20, 6) == pack("<HHH", p.left, 0, p.right)
        assert arm.mem_read(output, 24) == bytes(p.saved), count
        assert registration == ([(p.registration, p.registeredVariant)] * 2 if p.registration else [])
        assert next_step == p.nextStep
    arm.hook_del(hook)
    print(f"Matched {count} name entry and save paths")


class KeyboardProbe(c.Structure):
    _fields_ = [(name, c.c_int) for name in (
        "length limit page shift column row x y tap buttons kind flashX flashY flashTicks "
        "enabled result").split()] + [("sounds", c.c_int * 8), ("text", c.c_uint16 * 12)]


KEYS = [(0xB8B00, 5), (0xB95E8, 52), (0xB9258, 26), (0xB9168, 20),
        (0xB9858, 53), (0xB9AD4, 56), (0xB8C2C, 7), (0xB8AD0, 4), (0xB83BC, 2)]


def keyboard_cases(arm):
    for page in range(5):
        for col, row, button in product(range(12), range(5), (1, 16, 32, 64, 128)):
            yield KeyboardProbe(page=page, column=col, row=row, buttons=button)
        for button in (2, 2048, 48, 192, 3):
            yield KeyboardProbe(page=page, buttons=button)
        for region in ([0, 1, 6], [0, 2, 3, 7], [0, 4, 8], [0, 5, 8], [0, 5, 8])[page]:
            address, length = KEYS[region]
            for i in range(length):
                x, y, w, h = unpack("<4h", arm.mem_read(0x02000000 + address + 12 * i, 8))
                for dx, dy in ((0, 0), (w // 2, h // 2), (w, h)):
                    yield KeyboardProbe(page=page, x=x + dx, y=y + dy, tap=1)
        for x, y in ((222, 2), (254, 34), (255, 34), (0, 0)):
            yield KeyboardProbe(page=page, x=x, y=y, tap=1)


def compare_keyboard(arm, call, native):
    ctx = 0x02100000
    base = ctx + 0x339C
    tables = [(0xB9390, 600)] + [(a, 12 * n) for a, n in KEYS] + [
        (0xB8ED8, 208), (0xB8D98, 104), (0xB8B8C, 80), (0xB8E00, 106),
        (0xB9088, 224), (0xB8FA8, 224), (0xB8B3C, 80), (0xB8E6C, 108)]
    data = b"".join(arm.mem_read(0x02000000 + addr, n) for addr, n in tables)
    sounds = []
    flash, submit, cancel = 0x02180000, 0x02180100, 0x02180200

    def intercept(machine, pc, length, user):
        if pc == 0x0202752C:
            sounds.append(machine.reg_read(UC_ARM_REG_R2))
        if pc == 0x0201D068:
            machine.reg_write(UC_ARM_REG_R0, submit)
        machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))

    # Leave input, navigation, string changes and eligibility checks intact.
    services = (0xADFE0, 0xAE20C, 0xAE340, 0xAE83C, 0xAEA68, 0xAEA24, 0x2752C, 0x1D068)
    hooks = [arm.hook_add(UC_HOOK_CODE, intercept, begin=0x02000000 + a, end=0x02000000 + a)
             for a in services]
    for count, p in enumerate(keyboard_cases(arm), 1):
        p.kind = count % 3
        p.shift = count % (2 if p.page == 0 else 3) if p.page < 2 else 0
        p.limit = 8
        p.length = (0, 1, 3, 8)[count % 4]
        p.text[:] = [10] * p.length + [65535] * (12 - p.length)
        p.enabled = int(p.length > 0)
        p.flashTicks = count % 18
        arm.mem_write(ctx + 0x3196, pack("<H", 1))
        arm.mem_write(base, pack("<6H", p.kind, 0, 0, p.page, p.length, p.limit))
        arm.mem_write(base + 12, bytes(p.text))
        arm.mem_write(base + 36, pack("<6h", p.shift, p.column, p.row, 0, 0, p.flashTicks))
        arm.mem_write(base + 0x98, pack("<I", p.enabled * submit))
        arm.mem_write(base + 0xA4, pack("<I", flash))
        arm.mem_write(base + 0x130, pack("<I", cancel))
        arm.mem_write(flash + 20, bytes(8))
        arm.mem_write(0x02089B7E, pack("<H", p.buttons))
        arm.mem_write(0x02089BD6, pack("<H", p.tap * 4))
        arm.mem_write(0x02089BFC, pack("<HH", p.x, p.y))
        sounds.clear()
        case = (count, p.page, p.column, p.row, p.buttons, p.x, p.y)
        result = call(0x020ACDE0, ctx)
        if arm.mem_read(ctx + 0x3196, 2) == pack("<H", 5):
            result = 2
        n = native.keyboardTest(c.byref(p), data, len(data))
        assert n >= 0
        assert result == p.result, (case, result, p.result)
        assert sounds == p.sounds[:n], (case, sounds, p.sounds[:n])
        assert arm.mem_read(base + 6, 4) == pack("<HH", p.page, p.length), case
        assert arm.mem_read(base + 12, 24) == bytes(p.text), (case, p.text[:])
        expected = (p.shift, p.column, p.row)
        actual = unpack("<3h", arm.mem_read(base + 36, 6))
        assert actual == expected, (case, actual, expected)
        assert arm.mem_read(base + 46, 2) == pack("<h", p.flashTicks), case
        assert arm.mem_read(flash + 20, 8) == pack("<ii", p.flashX << 16, p.flashY << 16), case
        assert arm.mem_read(base + 0x98, 4) == pack("<I", p.enabled * submit), case
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {count} keyboard updates")
