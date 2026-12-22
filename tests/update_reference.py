"""Compare overlay update decisions at the boundary with rendering and IO."""
import ctypes as c
from itertools import product
from field_ui_reference import FieldMemory, field_cases, toolbar_cases
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R12)


def scene_cases(scene, step):
    cases = [(0, 0, 0, 0, 0)]
    local = [(0, 42, 99)]
    if scene == 0:
        if step == 2:
            cases = product((0, 5, 7), (0, 1, 15), (0, 3), (99, 100), (0, 1))
        elif step == 3:
            cases = [(tool, 0, 0, 0, 0) for tool in (0, 4, 5, 6, 7, 8)]
        elif step == 5:
            cases = product((0,), (0,), (0,), (94, 95, 99, 100), (0, 1))
        elif step in (6, 7):
            local.extend((step, page, ticks) for page in range(11) for ticks in (0, 8, 9, 16, 17, 99))
        elif step == 8:
            local.append((step, 0, 99))
    for case, root, intro, task in product(cases, range(2), range(2), local):
        mode, _, category, _, result = case
        for probe, tap in field_cases(scene, step, root, intro, mode):
            yield (*case, root, intro, *task, probe, tap)
        if scene == 0 and step in (1, 2) and not (root or mode or category or result):
            for probe, tap in toolbar_cases():
                # Only tools 3 and up keep the toolbar waiting.
                yield (3 if probe.locked else mode, *case[1:], root, intro, *task, probe, tap)


def compare_updates(arm, call, native):
    # Same order as Operation. The two empty callbacks are ignored.
    operations = [
        0x1D64C, 0x1D9A8, 0x42140, 0x10A2C, 0x10A40,
        0x96EB4, 0x97E88, 0x9D9C0, 0xA1B64, 0xA1B08, 0xA0970,
        0x9F2C0, 0x9E768, 0x96F78, 0x9F218, 0x9F170,
        0x9ED28, 0x96C24, "start", 0xA0634, 0xA0188, (0x2752C, 131), 0x9F808, 0x9D34C,
        0x96B34, 0x20054, 0xA7700, 0xA5B30, 0xA35E4,
        0xA2ED8, 0xAA54C, 0xA9CE0, 0xAA430, 0x200B8,
        0x2007C, 0x1CE48, 0x1CC70, 0x1CF04, 0x9F9C4, 0x10A88, 0x10AAC,
        0xA1738, (0x27584, 1), (0x27584, 3), (0x27584, 4), (0x2752C, 2),
        (0x2752C, 1), "stop", 0xA0CA4, (0x1D068, 112), (0x1D068, 78),
        (0x1D068, 150), 0xA156C, 0xA185C, 0xA0E00, 0xA0D4C, (0x1D068, 196),
    ]
    ctx = 0x02100000
    field = FieldMemory(arm, ctx)
    tasks = {6: 0x02096610, 7: 0x020965BC, 8: 0x020965B0}
    task_steps = {address: step for step, address in tasks.items()}
    sprites = [0x02140000 + 256 * i for i in range(11)]
    arm.mem_write(ctx + 0x168D4, pack("<11I", *sprites))
    offsets = (0, 0x29C4, 0x16A80, 0x16908, 0x16A84, 0x16912, 0x16850,
               0x16902, 0x16884, 0x16886, 0x16C20)
    formats = ("<I", "<I") + ("<H",) * 8 + ("<I",)
    trace = (c.c_uint * 64)()
    observed = []

    # Sprites of the title and the three rows, for the find and the summary.
    title = [0x16A04]
    find_rows = [title, [0x168F4, 0x168D4], [0x168F8, *range(0x168D8, 0x168EC, 4)], [0x168FC, 0x168EC, 0x168F0]]
    summary_rows = [title, [0x168F4, 0x16894, 0x16898, *range(0x168A4, 0x168B8, 4)],
                    [0x168F8, 0x1689C, *range(0x168B8, 0x168CC, 4)], [0x168FC, 0x168A0, 0x168CC]]
    extra = [0x02144000 + 64 * i for i in range(20)]
    for offset, sprite in zip([0x16A04, 0x16890, *range(0x16894, 0x168D4, 4)], extra):
        arm.mem_write(ctx + offset, pack("<I", sprite))
    save, experience, level = 0x02146000, 0x10EE, 0x16880
    arm.mem_write(0x02089AF4, pack("<I", save))
    moved = 0

    def sprite_at(offset):
        return unpack("<I", arm.mem_read(ctx + offset, 4))[0]

    def intercept(machine, pc, length, data):
        if pc == 0x020965B4:  # stage 8 tail-calls the stack pop via bx r12
            assert machine.reg_read(UC_ARM_REG_R12) == 0x02010A88
            observed.append(0x10A88)
            state[15] = 0
            machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))
            return
        instruction = unpack("<I", machine.mem_read(pc, 4))[0]
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xffffff
        if target in (0x957E0, 0x95824, 0x9586C, 0x9D86C, 0x9D734, 0x9D59C,
                      0x9D3A4, 0x9D364, 0x9D384, 0x9FBAC, 0x9FED4, 0x9F7D0, 0xA065C, 0xA06A4, 0xA0ED0, 0x9F384, 0x9F478, 0xA028C,
                      0xA02C4, 0xA05D8, 0xA0584, 0x9F57C, 0xA09C8, 0xA0C60, 0xA0C00):
            return
        if target in (0xA156C, 0xA185C):
            observed.append(target)
            return
        if target == 0x10A2C and state[15]:
            machine.reg_write(UC_ARM_REG_R0, ctx)
            machine.reg_write(UC_ARM_REG_LR, pc + 4)
            machine.reg_write(UC_ARM_REG_PC, tasks[state[15]])
            return
        if target == 0x10A88:
            state[15] = 0
        if target == 0xA1738:
            machine.mem_write(ctx + 0x1691A, pack("<H", 1))
        if target == 0x10AAC:
            state[15] = task_steps[machine.reg_read(UC_ARM_REG_R0)]
        result = {0x10A40: root, 0x97E88: intro, 0x10B48: state[13]}.get(target, 1234)
        if target == 0x10B30:
            state[13] = machine.reg_read(UC_ARM_REG_R0)
        elif target == 0x27584:
            observed.append((target, machine.reg_read(UC_ARM_REG_R0)))
        elif target in (0x2752C, 0x1D068):
            arg = machine.reg_read(UC_ARM_REG_R2)
            observed.append((target, arg))
            if target == 0x1D068:
                if arg == 196:  # the level-up sign
                    result = extra[-1]
                else:
                    result = field.objects[15 + (112, 78, 150).index(arg)]
                    machine.mem_write(result + 38, bytes(1))
        elif target not in (0x275C8, 0x964B4, 0xA27D8, 0x10B48):
            observed.append(target)
        machine.reg_write(UC_ARM_REG_R0, result)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020957E0, end=0x020A27D8)
    count = 0
    for scene, table, steps in [(0, 0x020AFAF0, 8), (1, 0x020B3290, 3),
                                (2, 0x020B3288, 1), (3, 0x020B3280, 1)]:
        for step in range(1, steps + 1):
            entry = unpack("<I", arm.mem_read(table + step * 4, 4))[0]
            for case in scene_cases(scene, step):
                mode, status, category, percent, result, root, intro, task, counter, ticks, probe, tap = case
                state = [intro, 1 + root, mode, status, category, percent, result,
                         5, ticks, counter, 0, root, intro, step, 0, task, root, tap] + [0]*11
                arm.mem_write(ctx + 0x16900, bytes(2))
                field.reset(probe, count)
                arm.mem_write(0x02089BD6, pack("<H", tap * 4 + probe.released * 8))
                for i, sprite in enumerate(sprites):
                    arm.mem_write(sprite + 38, bytes([32 + i]))
                for offset, fmt, value in zip(offsets, formats, state):
                    arm.mem_write(ctx + offset, pack(fmt, value))
                rows = find_rows if step == 6 else summary_rows
                for offset in sum(rows, []):
                    arm.mem_write(sprite_at(offset) + 20, pack("<i", 316 << 16))
                probe.experience = (0, 100, 1499, 1500, 5000, 59999, 60000)[count % 7]
                probe.level = count % 3
                arm.mem_write(save + experience, pack("<H", probe.experience))
                arm.mem_write(ctx + level, pack("<H", probe.level))
                observed.clear()
                inputs = (c.c_uint * len(state))(*state)
                call(entry, ctx)
                n = native.updateTest(scene, step, inputs, trace, c.byref(probe), field.sin_cos)
                expected = [operations[i] for i in trace[:n]]
                if "start" in expected:
                    expected[expected.index("start")] = (0x97BF4, 0x97B04, 0x97E18,
                                                         0x97D00, 0x97D8C)[inputs[2] - 4]
                if "stop" in expected:
                    expected[expected.index("stop")] = (0x97B94, 0x97AA4, 0x97DE0,
                                                       0x97CC8, 0x97D54)[mode - 4]
                assert observed == expected, (scene, step, observed, expected)
                field.check(probe, observed)
                for i, (offset, fmt) in enumerate(zip(offsets, formats)):
                    assert arm.mem_read(ctx + offset, len(pack(fmt, 0))) == pack(fmt, inputs[i]), (step, i)
                assert inputs[13] == state[13]
                assert arm.mem_read(ctx + 0x16900, 2) == pack("<H", inputs[14])
                assert inputs[15] == state[15]
                assert [arm.mem_read(p + 38, 1)[0] for p in sprites] == inputs[18:]
                assert arm.mem_read(ctx + level, 2) == pack("<H", probe.level), case
                if scene == 0 and step in (6, 7):
                    for offsets_in_row, pixels in zip(rows, probe.slid):
                        for offset in offsets_in_row:
                            x, = unpack("<i", arm.mem_read(sprite_at(offset) + 20, 4))
                            # A new task has already put its own rows back.
                            if inputs[15] == task or offset == title[0]:
                                assert x == 316 - pixels << 16, (step, case, hex(offset), x >> 16)
                    moved += any(probe.slid)
                count += 1
    arm.hook_del(hook)
    print(f"Matched {count} scene update paths, {moved} with sliding result rows")


def compare_awakening(arm, call, native):
    targets = [0x2752C, 0xA8B84, 0xA8C70, 0xA8B48, 0xA8B10,
               0xA5D50, 0xA6A6C, 0xA88EC, 0x1D1C8, 0x1FB50,
               0x20D3C, 0x1FB50, 0xA89C4, 0x10A88]
    ctx, save, button = 0x02100000, 0x02120000, 0x02130000
    sprites = [button + 256 * (i + 1) for i in range(6)]
    arm.mem_write(0x02089AF4, pack("<I", save))
    arm.mem_write(save + 0x12E8, pack("<HBBHBB", 11, 21, 254, 42, 128, 255))
    arm.mem_write(ctx + 0x32C4, pack("<I", button))
    arm.mem_write(ctx + 0x32E8, pack("<6I", *sprites))
    arm.mem_write(ctx + 0x31B0, pack("<10I", *range(10)))
    observed = []

    def intercept(machine, pc, length, data):
        instruction = unpack("<I", machine.mem_read(pc, 4))[0]
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xffffff
        arg = machine.reg_read(UC_ARM_REG_R1) if target == 0x1FB50 else 0
        observed.append((target, arg))
        machine.reg_write(UC_ARM_REG_R0, result)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020A7700, end=0x020A794C)
    inputs = [(1, 0, 0, 0), (0, 0, 225, 5)]
    inputs += [(0, 1, x, y) for x, y in product((221, 222, 253, 254), (1, 2, 33, 34))]
    count = 0
    for phase in (*range(7), 65535):
        for ready, result, slot in product(range(2), repeat=3):
            cases = product((58, 59, 60), inputs) if phase == 0 else [(0, inputs[0])]
            for elapsed, (b, touch, x, y) in cases:
                for ticks in ((38, 39, 40) if phase == 6 else (7,)):
                    arm.mem_write(ctx + 0x35B8, pack("<I", ready))
                    arm.mem_write(ctx + 0x3196, pack("<HH", phase, slot))
                    arm.mem_write(ctx + 0x31AC, pack("<H", elapsed))
                    arm.mem_write(ctx + 0x31A4, pack("<H", ticks))
                    arm.mem_write(ctx + 0x330A, bytes(6))
                    arm.mem_write(button, bytes(40))
                    arm.mem_write(0x02089B7E, pack("<H", b * 2))
                    arm.mem_write(0x02089BD6, pack("<H", touch * 4))
                    arm.mem_write(0x02089BFC, pack("<HH", x, y))
                    for i, sprite in enumerate(sprites):
                        arm.mem_write(sprite + 38, bytes([16 + i]))
                    observed.clear()
                    call(0x020A7700, ctx)
                    state = (c.c_uint * 20)(ready, phase, elapsed, ticks, slot, b, touch, x, y, result)
                    trace = (c.c_uint * 32)()
                    n = native.awakeningTest(state, trace)
                    expected = [(targets[t % 256], 9 if t == 9 else t // 256) for t in trace[:n]]
                    assert observed == expected, (phase, observed, expected)
                    for offset, value in zip((0x3196, 0x31AC, 0x31A4), state[1:4]):
                        assert arm.mem_read(ctx + offset, 2) == pack("<H", value)
                    assert arm.mem_read(button + 8, 4) == pack("<I", 0x020B5AA0 * state[10])
                    assert arm.mem_read(button + 36, 2) == pack("<H", state[10])
                    assert arm.mem_read(ctx + 0x330A, 6) == pack("<3H", *state[11:14])
                    assert [arm.mem_read(p + 38, 1)[0] for p in sprites] == state[14:]
                    count += 1
    arm.hook_del(hook)
    print(f"Matched {count} awakening phase updates")
