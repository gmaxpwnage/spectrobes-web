"""Compare overlay 6 with the native title callbacks."""
import ctypes as c
from itertools import product
from random import Random
from struct import calcsize, pack, unpack, pack_into, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC

CTX = 0x02100000
SAVE = 0x02120000
MODEL = [0, 0x274, 0x278, 0x288, 0x29C, *range(0x2AC, 0x2F0, 4)]


class PromptProbe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "stage resume remaining save changed alternate mode counter step "
        "keys touch active after expanded complete period attachments").split()] + [
        ("offsets", c.c_int * 2), ("current", c.c_int * 3), ("target", c.c_int * 3),
        ("models", c.c_int * len(MODEL) * 5), ("actions", c.c_int * 32)]


def compare_prompt(arm, call, native):
    rng = Random(604)
    bases = [CTX + 0xB54 + n for n in (0, 752, 1504, 2256, 0xE08)]
    fields = dict(stage=(CTX+0x1C84, "B"), resume=(CTX+0xB18, "B"),
                  remaining=(CTX+0x4C4, "i"), save=(SAVE+0x1636, "H"),
                  changed=(CTX+0x1EBC, "I"), alternate=(CTX+0x1E28, "I"),
                  mode=(CTX+0x4D0, "H"), counter=(0x020E0AD0, "H"),
                  step=(CTX+0x1C5E, "H"), keys=(0x020845FC+6, "H"),
                  period=(CTX+0x1E1C, "i"))
    services = [0x10A88, 0x275C8, 0x964A0, 0x966F8, 0x96480,
                0xA0870, 0xA23B4, 0xA1D5C, 0xA0F48, 0x9653C]

    def intercept(uc, pc, size, data):
        instruction = int.from_bytes(uc.mem_read(pc, 4), "little")
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xFFFFFF
        if target == 0x5EEF0:
            return  # Run the cartridge's signed division.
        results = {0x966E8: p.after if 4000000 in events else p.active,
                   0x966D8: p.expanded, 0x9654C: p.complete, 0x1101C: p.touch}
        if target in services:
            value = (services.index(target) + 1) * 1000000
            if target in (0x275C8, 0x964A0, 0x96480, 0x9653C):
                value += uc.reg_read(UC_ARM_REG_R0) * 100
            if target in (0x275C8, 0x964A0):
                value += uc.reg_read(UC_ARM_REG_R1)
            events.append(value)
        else:
            uc.reg_write(UC_ARM_REG_R0, results[target])
        uc.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x0209E3B4, end=0x0209E940)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for i in range(768):
        events = []
        p = PromptProbe()
        p.stage = 4 if i < 512 else 5 + i % 2
        p.resume, p.mode, p.counter, p.step = 4, 1, 57, 20
        p.remaining = rng.choice([166, 167, 168, 770166, 770167, 800000])
        p.save, p.keys = rng.randrange(6), rng.choice([0, 1, 2, 8])
        p.touch, p.active, p.after, p.expanded, p.complete, p.alternate, p.changed = (
            rng.randrange(2) for _ in range(7))
        p.period, p.attachments = rng.randrange(1, 50), rng.randrange(4)
        for key, (address, fmt) in fields.items():
            arm.mem_write(address, pack("<"+fmt, getattr(p, key)))
        for j, offset in enumerate([0xAE8, 0xAEC]):
            values = p.target if j else p.current
            values[:] = [3, 4, 5]
            arm.mem_write(CTX+offset, bytes(list(values)))
            ptr = SAVE + j * 64
            arm.mem_write(CTX+0xA78+j*4, pack("<I", ptr if p.attachments & (1 << j) else 0))
            arm.mem_write(ptr+24, bytes(4))
        for base, model in zip(bases, p.models):
            model[:] = [rng.randrange(9000) for _ in MODEL]
            model[3] = rng.choice([4096, 4097, 8192, 8193, 16380, 20479])
            model[5] = rng.choice([135, 136, 137, 1919, 1920, 1921, 81918])
            for offset, value in zip(MODEL, model):
                arm.mem_write(base+offset, pack("<i", value))
        call({4: 0x0209E544, 5: 0x0209E480, 6: 0x0209E3B4}[p.stage], CTX)
        native.promptTest(c.byref(p))
        assert p.actions[:] == events + [0]*(32-len(events)), (i, p.actions[:], events)
        for key, (address, fmt) in fields.items():
            expected = unpack("<"+fmt, arm.mem_read(address, calcsize(fmt)))[0]
            assert getattr(p, key) == expected, (i, key, getattr(p, key), expected)
        for j in range(2):
            assert p.offsets[j] == unpack("<i", arm.mem_read(SAVE+j*64+24, 4))[0]
        assert p.current[:] == list(arm.mem_read(CTX+0xAE8, 3))
        assert p.target[:] == list(arm.mem_read(CTX+0xAEC, 3))
        for base, model in zip(bases, p.models):
            for offset, value in zip(MODEL, model):
                original = unpack("<i", arm.mem_read(base+offset, 4))[0]
                assert value == original, (i, hex(base), hex(offset), value, original)
    arm.hook_del(hook)
    print("Matched 768 title prompt, growth and shrink updates")


class MenuProbe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "page requestedPage request rotation back returnFlag choice dialog display "
        "revealFrame menuEntry pendingDialog polygon blend weights "
        "ready motion selected focused velocity direction tapDirection frames "
        "steps speed x y penX penY pending dragging animation backX backY "
        "held released hit inputX inputY count").split()] + [("slots", c.c_int * 5 * 3)]


MENU_FIELDS = {
    "page": (0x1E14, "B"), "requestedPage": (0x1E15, "B"), "request": (0x1E17, "B"),
    "back": (0xA44, "i"), "returnFlag": (0x1C88, "H"), "choice": (0x1C96, "B"),
    "dialog": (0x1C94, "B"), "display": (0xB20, "B"), "revealFrame": (0x1C85, "B"),
    "menuEntry": (0x1E30, "i"), "pendingDialog": (0x1EC4, "i"),
    "motion": (0x1C86, "B"), "selected": (0x1C58, "B"), "focused": (0xAF4, "B"),
    "velocity": (0x1C5C, "h"), "direction": (0x1C60, "h"), "tapDirection": (0x1C62, "h"),
    "frames": (0x1C64, "h"), "steps": (0x1C66, "h"), "speed": (0x1C68, "h"),
    "rotation": (0x1C6A, "h"), "x": (0x1C6C, "i"), "y": (0x1C70, "i"),
    "penX": (0x1C74, "i"), "penY": (0x1C78, "i"), "pending": (0x1C7C, "i"),
    "dragging": (0x1C80, "i"), "animation": (0x1C8C, "i"), "count": (0x1E1C, "i")
}
PROMPT_FIELDS = {"stage": (0x1C84, "B"), "resume": (0xB18, "B"), "mode": (0x4D0, "H"),
                 "step": (0x1C5E, "H"), "alternate": (0x1E28, "i")}
SLOT_FIELDS = [(0x272, "h"), (0x270, "H"), (0xFC, "i"), (0x284, "i"), (0x298, "i")]


def compare_menu(arm, call, native):
    rng = Random(621)
    actions = {0x964A0: 3, 0x966F8: 4, 0x96480: 5, 0xA0870: 6, 0xA23B4: 7,
               0xA1D5C: 8, 0xA0F48: 9, 0x9653C: 10, 0xA0770: 11,
               0x982D8: 13, 0x96674: 14, 0x95834: 15, 0x96490: 16, 0x963D8: 17,
               0x1E3C4: 18, 0xA23E4: 19, 0x10AAC: 20, 0x9F9FC: 21, 0xA1420: 22, 0x95808: 23, 0x2752C: 24}

    def intercept(uc, pc, size, data):
        instruction = int.from_bytes(uc.mem_read(pc, 4), "little")
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xFFFFFF
        if target in (0x5EEF0, 0x9F8FC, 0x9E0A4, 0x9F1C0, 0x9F348, 0xA01BC):
            return
        a, b, d = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        result = 0
        if target in (0x19568, 0xA03AC, 0xA0248):
            action = {0x19568: 25, 0xA03AC: 30, 0xA0248: 12}[target]
            events.append(action * 1000000 + (m.page*100 if action == 12 else 0))
        elif target in (0x1DB2C, 0x1E184):
            asset = uc.reg_read(UC_ARM_REG_R3)
            if asset in (0x5D5, 0x5D7, 0x5D6):
                slot = (0x5D5, 0x5D7, 0x5D6).index(asset) + 6
                action = 26
            elif asset == 0x5C8:
                slot, action = 6 + sum(e // 1000000 == 28 for e in events) - 1, 28
            else:
                slot, action = {0x5D8: (3, 26), 0x691: (3, 29), 0x5C9: (3, 28),
                                0x5D4: (4, 26), 0x5CE: (4, 27), 0x5CF: (4, 27),
                                0x5D3: (5, 26), 0x5CD: (5, 27)}[asset]
            events.append(action * 1000000 + slot*100 + asset)
            result = SAVE + 0x300
        elif target in (0x1A594, 0x1A3F0, 0x196C4, 0x1A188, 0x197CC):
            pass
        elif target in actions:
            action = actions[target]
            if action in (5, 10, 16):
                b = 0
            elif action == 13:
                result = SAVE + 0x200 + a*16
                a, b = uc.mem_read(CTX+0x1E14, 1)[0], a
            elif action == 18:
                a, b = 0x6A4, 20
            elif action == 24:
                b = d
            elif action not in (3, 14):
                a = b = 0
            events.append(action * 1000000 + a*100 + b)
        elif target == 0x96664:
            result = m.ready
        elif target in (0x10F74, 0x10EB4):
            uc.mem_write(a, pack("<ii", m.inputX, m.inputY))
        elif target == 0x98814:
            result = a == m.hit + 1
        elif target == 0x1101C:
            result = p.touch
        elif target == 0x10FE0:
            result = m.released
        else:
            raise AssertionError(hex(target))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x0209DDD0, end=0x0209F9EC)
    frames = 0
    for i in range(480):
        p, m = PromptProbe(), MenuProbe()
        stage = 2 if i < 96 else rng.choice([0, 1, 13, 14, 3, 3, 7, 7, 8, 9, 10, 11, 12])
        p.stage, p.step, p.counter, p.attachments = stage, 12, i % 3, 3
        p.alternate = rng.randrange(2)
        m.page = rng.randrange(3) if stage != 2 else i % 2
        m.rotation, m.count = 225, 1 if m.page == 2 else 3
        m.ready, m.menuEntry, m.pendingDialog, m.back = (rng.randrange(2) for _ in range(4))
        m.revealFrame = rng.choice([0, 1, 2, 2, 255])
        m.polygon, m.blend, m.weights = 0x12544, 123, 456
        buf = bytearray(0x1EC8)
        for probe, fields in [(p, PROMPT_FIELDS), (m, MENU_FIELDS)]:
            for key, (offset, fmt) in fields.items():
                pack_into("<"+fmt, buf, offset, getattr(probe, key))
        for j, base in enumerate([0xB54, 0xE44, 0x1134, 0x1424, 0x195C]):
            model = p.models[j]
            model[:] = [rng.randrange(9000) for _ in MODEL]
            for offset, value in zip(MODEL, model):
                pack_into("<i", buf, base+offset, value)
            if j < 3:
                index = j if stage == 2 else rng.choice([-9, -1, 0, 2, 4, 255, 258])
                m.slots[j][:] = [index, (40950 + j*21845) % 65536, i % 2, 0, 63]
                for (offset, fmt), value in zip(SLOT_FIELDS, m.slots[j]):
                    pack_into("<"+fmt, buf, base+offset, value)
                pack_into("<i", buf, base+0x28C, j+1)
        pack_into("<II", buf, 0xA78, SAVE, SAVE+64)
        pack_into("<I", buf, 0xB1C, SAVE+128)
        arm.mem_write(CTX, bytes(buf))
        arm.mem_write(SAVE, bytes(256))
        arm.mem_write(0x020E0AD0, pack("<H", p.counter))
        arm.mem_write(0x02089C80, pack("<I", m.polygon))
        arm.mem_write(0x02089CD0, pack("<HH", m.blend, m.weights))
        for frame in range(180):
            frames += 1
            events = []
            p.actions[:] = [0]*32
            if stage == 2:
                kind = (i // 2) % 8
                m.hit = (i // 3) % 3
                p.touch = int(frame == 0 and kind < 4)
                m.released = int(frame == 1 and kind < 4)
                m.held = [16, 32][kind-4] if frame == 0 and kind in (4, 5) else 0
                p.keys = (1 if kind == 6 else 2) if frame == 0 and kind >= 6 else 0
                m.inputX = 15 if i % 2 else 240
                m.inputY = 72 + (i // 4) % 2
                if frame and kind < 4:
                    m.inputX += [0, 35, 70, 180][kind] * (1 if i % 2 else -1)
                arm.mem_write(0x02084600, pack("<HH", m.held, p.keys))
            call(0x0209DFB0, CTX)
            native.titleTest(c.byref(p), c.byref(m))
            state = arm.mem_read(CTX, len(buf))
            assert p.actions[:] == events + [0]*(32-len(events)), (i, frame, stage, events, p.actions[:])
            for probe, fields in [(p, PROMPT_FIELDS), (m, MENU_FIELDS)]:
                for key, (offset, fmt) in fields.items():
                    expected = unpack_from("<"+fmt, state, offset)[0]
                    assert expected == getattr(probe, key), (i, frame, stage, key, expected, getattr(probe, key))
            for j, base in enumerate([0xB54, 0xE44, 0x1134, 0x1424, 0x195C]):
                for offset, value in zip(MODEL, p.models[j]):
                    expected = unpack_from("<i", state, base+offset)[0]
                    assert expected == value, (i, stage, j, hex(offset), expected, value)
                if j < 3:
                    for (offset, fmt), value in zip(SLOT_FIELDS, m.slots[j]):
                        expected = unpack_from("<"+fmt, state, base+offset)[0]
                        assert expected == value, (i, frame, stage, j, hex(offset), expected, value)
            assert p.current[:] == list(state[0xAE8:0xAEB])
            assert p.target[:] == list(state[0xAEC:0xAEF])
            assert unpack("<H", arm.mem_read(0x020E0AD0, 2))[0] == p.counter
            assert unpack("<I", arm.mem_read(0x02089C80, 4))[0] == m.polygon
            assert unpack("<HH", arm.mem_read(0x02089CD0, 4)) == (m.blend, m.weights)
            assert unpack("<ii", arm.mem_read(SAVE+148, 8)) == (m.backX, m.backY)
            for j in range(2):
                assert unpack("<i", arm.mem_read(SAVE+j*64+24, 4))[0] == p.offsets[j]
            if stage != 2 or p.stage != 2 or (frame and not (m.frames or m.pending)):
                break
        else:
            raise AssertionError("carousel did not settle")
    arm.hook_del(hook)
    print(f"Matched {frames} title menu input, rotation, page and exit frames")


def compare_intro(arm, call, native):
    display = 0x02089C10
    sprites = [SAVE+0x400+i*64 for i in range(5)]

    def read(address, size=4):
        return int.from_bytes(arm.mem_read(address, size), "little", signed=size == 4)

    def intercept(uc, pc, size, data):
        target = (pc + 8 + read(pc) * 4) & 0xFFFFFF
        assert target in (0xA3840, 0xA35B0, 0xA3A3C), hex(target)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    hooks = [arm.hook_add(UC_HOOK_CODE, intercept, begin=pc, end=pc)
             for pc in (0x020A2164, 0x020A2168, 0x020A178C)]
    for save in range(3):
        for pending in range(2):
            out = (c.c_int * (95*29))()
            native.introTest(save, pending, out)
            arm.mem_write(CTX, bytes(0x1EC8))
            arm.mem_write(SAVE, bytes(0x2000))
            arm.mem_write(SAVE+0x1636, pack("<H", save))
            arm.mem_write(0x02089AF4, pack("<I", SAVE))
            arm.mem_write(CTX+0x1EC4, pack("<I", pending))
            arm.mem_write(CTX+0xA50, pack("<5I", *sprites))
            arm.mem_write(CTX+0x1C84, bytes([13]))
            arm.mem_write(CTX+0xB18, bytes([3]))
            arm.mem_write(CTX+0x1424, pack("<I", 4))
            arm.mem_write(display+0x70, bytes(4))
            arm.mem_write(display+192, pack("<HHH", 0xC4, 0, 16))
            for j, sprite in enumerate(sprites):
                x, y = unpack("<ii", arm.mem_read(0x020D90DC+20*j, 8))
                arm.mem_write(sprite+20, pack("<ii", x*65536, y*65536))
            for frame in range(95):
                call(0x020A1720, CTX)
                actual = []
                for sprite in sprites:
                    actual.extend([read(sprite+20), read(sprite+24), read(sprite+36, 2)])
                actual.extend([read(CTX+0xA74, 1), read(CTX+0xA75, 1), read(CTX+0xA6C),
                               read(CTX+0xA64), read(CTX+0xA68), read(display+196, 2),
                               read(display+192, 2), read(display+194, 2), read(display+0x70),
                               read(CTX+0x4C4), read(CTX+0x1C84, 1), read(CTX+0xB18, 1),
                               read(CTX+0x1424), read(SAVE+0x1B64)])
                expected = out[frame*29:(frame+1)*29]
                assert actual == expected, (save, pending, frame, actual, expected)
    for hook in hooks:
        arm.hook_del(hook)
    print("Matched 570 title sprite, brightness and crossfade frames")


def compare_checks(arm, call, native):
    tasks = [0x0209A088, 0x0209AAB4, 0x0209AB80, 0x0209ACB4]

    def intercept(uc, pc, size, data):
        instruction = int.from_bytes(uc.mem_read(pc, 4), "little")
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xFFFFFF
        if target in (0x13EE0, 0x1436C, 0x14048):
            uc.reg_write(UC_ARM_REG_R0, status)
        elif target == 0x10A88:
            stack.pop()
        elif target == 0x10AAC:
            stack.append(uc.reg_read(UC_ARM_REG_R0))
        elif target == 0x9AEC0:
            uc.mem_write(CTX+0x1EC0, pack("<I", accepted))
        else:
            assert target in (0x15200, 0x1FB50), hex(target)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    def read(address, size=4):
        return int.from_bytes(arm.mem_read(address, size), "little")

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=tasks[1], end=0x0209AEAC)
    cases = 0
    for variant, save, found, backup, accepted, task, status in product(
            range(2), range(3), range(2), range(2), range(2), range(1, 4), range(5)):
        stack = [tasks[0], tasks[task]]
        arm.mem_write(CTX, bytes(0x1EC8))
        arm.mem_write(CTX+0x1E14, bytes([variant]))
        arm.mem_write(CTX+0x1E1C, pack("<I", 3))
        arm.mem_write(CTX+0x1E2C, pack("<II", found, variant))
        arm.mem_write(CTX+0x1EB8, pack("<I", 1))
        arm.mem_write(CTX+0x1C84, bytes([13]))
        arm.mem_write(0x020D891C, pack("<I", 3))
        arm.mem_write(0x020D8DB0, pack("<I", 10))
        arm.mem_write(0x02089AF4, pack("<I", SAVE))
        arm.mem_write(SAVE+0x1636, pack("<H", save))
        arm.mem_write(SAVE+0x1120, pack("<I", backup))
        call(tasks[task], CTX)
        p = (c.c_int * 12)(variant, save, found, backup, accepted, task+9, status)
        native.checkTest(p)
        expected = [tasks.index(stack[-1])+9, read(SAVE+0x1636, 2), read(CTX+0x1E1C),
                    read(0x020D8DB0), read(0x020D891C), read(CTX+0x1C88, 2),
                    read(CTX+0x1E28), read(CTX+0x1EC4), read(CTX+0x1EB8),
                    read(CTX+0x1C84, 1), read(SAVE+0x1120), read(CTX+0x1C98)]
        assert p[:] == expected, (cases, task, status, expected, p[:])
        cases += 1
    arm.hook_del(hook)
    print(f"Matched {cases} title save-check paths")


def compare_logos(arm, call, native):
    entries = [0, 0x020995E4, 0x020A478C, 0x020A482C, 0x02099654,
               0x02099DE0, 0x02099E74, 0x0209A070]
    stack = [0, entries[2], entries[1]]

    def intercept(uc, pc, size, data):
        instruction = int.from_bytes(uc.mem_read(pc, 4), "little")
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xFFFFFF
        if target == 0x99710:
            return
        if target == 0x10A88:
            stack.pop()
        elif target == 0x10AAC:
            stack.append(uc.reg_read(UC_ARM_REG_R0))
        elif target == 0x13D6C:
            uc.reg_write(UC_ARM_REG_R0, 1)
        else:
            assert target in (0x15200, 0x1DFE0, 0x98298), hex(target)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    top, bottom = 0x02089C10+108, 0x02089C10+220
    arm.mem_write(CTX, bytes(0x1EC8))
    arm.mem_write(CTX+0x4C4, pack("<I", 10000))
    arm.mem_write(CTX+0x1C84, bytes([13]))
    for address in (top, bottom):
        arm.mem_write(address, pack("<H", 0x401F))
    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=entries[1], end=0x020A4930)
    out = (c.c_int * (600*9))()
    frames = native.logoTest(out)
    for i in range(frames):
        call(stack[-1], CTX)
        expected = [entries.index(stack[-1]), len(stack),
                    unpack("<H", arm.mem_read(top, 2))[0], unpack("<H", arm.mem_read(bottom, 2))[0],
                    unpack("<i", arm.mem_read(CTX+0x4CC, 4))[0],
                    unpack("<i", arm.mem_read(CTX+0x4C4, 4))[0],
                    arm.mem_read(CTX+0x1E17, 1)[0], arm.mem_read(CTX+0xB20, 1)[0],
                    arm.mem_read(CTX+0x1C84, 1)[0]]
        assert out[i*9:i*9+9] == expected, (i, expected, out[i*9:i*9+9])
    assert stack == [0]
    arm.hook_del(hook)
    print(f"Matched {frames} copyright and logo task frames")
