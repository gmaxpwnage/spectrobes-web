"""Run the five overlay 6 backup programs with the resident task stack."""

import ctypes as c
from random import Random
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_SP)

WORK, SAVE, ROSTER = 0x02100000, 0x02110000, 0x02120000
DISPLAY, KEYS, ROUTE = 0x02089C10, 0x020845FC, 0x020E0AD0
ENTRIES = (0x020AA358, 0x020AA4E0, 0x020AA664, 0x020AA7E8, 0x020AA95C)


def compare_backup_scene(arm, call, native):
    rng = Random(0xAACF8)
    events = []
    polls = {0x14304: 2000, 0x142A8: 2001, 0x1541C: 3000, 0x15490: 3001}
    half = lambda p: unpack('<H', arm.mem_read(p, 2))[0]

    def service(uc, pc, size, data):
        fn = pc - 0x02000000
        r0, r1 = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
        result = 0
        if fn == 0x15200:
            events.append(r0)
        elif fn == 0x165B0:
            assert r1 == 128 and r0 in (0, ROSTER)
            events.append(1000 + int(r0 == ROSTER))
        elif fn in polls:
            events.append(polls[fn])
            result = status
        elif fn == 0xABC1C:
            events.append(4000 + r0)
        elif fn == 0x2752C:
            events.append(5000 + uc.reg_read(UC_ARM_REG_R2))
        elif fn == 0x984BC:
            events.append(6000 + r1)
        elif fn == 0x24494:
            events.append(7000)
        elif fn == 0x1101C:
            result = touch
        elif fn in (0x98348, 0x20054):
            assert [uc.mem_read(WORK + p, 1)[0] for p in (0x4C0, 0x500, 0x638)] == [2, 2, 4]
            events.extend((8000, 9000 if fn == 0x98348 else 10000))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    # Stub resources, rendering, device input, storage and the outer scene.
    services = (0xAAC80, 0xAAB98, 0xABDE4, 0x1FCA4, 0xAABE0, 0x418B4, 0x1FD5C,
                0x1E56C, 0xAAAC4, 0x11210, 0x98444, 0x983F0, 0x15200, 0x165B0,
                0x06CDC, 0x10B1C, 0x40F50, 0x11080, 0xAB56C, 0xAB148, 0xAB07C,
                0xAAE94, 0xAAE6C, 0xABC84, 0xABC1C, 0xABC04, 0x2752C, 0x984BC,
                0x24494, 0x1101C, 0x98348, 0x20054, *polls)
    hooks = [arm.hook_add(UC_HOOK_CODE, service, begin=0x02000000+p, end=0x02000000+p) for p in services]
    out, trace = (c.c_int*10)(), (c.c_int*8)()
    frames = exits = 0
    try:
        for visit in range(150):
            mode, final = visit % 5, 1 + visit // 5 % 3
            initial = rng.randrange(65536)
            levels = [rng.randrange(32), rng.randrange(32)]
            arm.mem_write(WORK, bytes(0x79C))
            arm.mem_write(0x02089AF4, pack('<I', SAVE))
            arm.mem_write(SAVE + 0x1120, pack('<I', ROSTER))
            arm.mem_write(SAVE + 4, pack('<H', initial))
            busy = rng.randrange(15)
            for frame in range(101):
                events.clear()
                key, touch, resume = rng.randrange(4) == 0, rng.randrange(5) == 0, visit % 2
                status = final if busy == 0 else 0
                value = initial if frame == 0 else rng.randrange(65536)
                arm.mem_write(SAVE + 4, pack('<H', value))
                if frame == 0:
                    call(ENTRIES[mode], WORK)
                    for offset, level in zip((108, 220), levels):
                        arm.mem_write(DISPLAY + offset, pack('<H', 0x8000 | level))
                else:
                    arm.mem_write(KEYS + 6, pack('<H', key))
                    arm.mem_write(ROUTE + 12, pack('<I', resume))
                    call(0x020AACF8, WORK)
                    frames += 1
                if busy and any(2000 <= event < 4000 for event in events):
                    busy -= 1
                args = (c.c_int*6)(status, value, *levels, key or touch, resume)
                n = native.backupSceneStep(mode if frame == 0 else -1, args, out, trace)
                expected = [*unpack('<IiBBbxH', arm.mem_read(WORK + 0x78C, 14)),
                            half(DISPLAY+108) & 31, half(DISPLAY+220) & 31, half(SAVE+4),
                            arm.mem_read(WORK, 1)[0]]
                assert list(out) == expected and trace[:n] == events, (
                    visit, frame, list(out), expected, trace[:n], events)
                if expected[-1]:
                    exits += 1
                    break
            assert bool(expected[-1]) == (final == 1)
    finally:
        for hook in hooks:
            arm.hook_del(hook)
    print(f"Matched {frames:,} backup frames with {exits} exits and {150-exits} error visits")
    compare_display(arm, call, native)
    compare_context(arm, call, native)


def compare_display(arm, call, native):
    rng = Random(0x984BC)
    slots = [WORK + 0x2000 + 64*i for i in range(11)]
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    scripts = unpack('<10I', arm.mem_read(0x020D9A18, 40))
    out = (c.c_int * 35)()
    arm.mem_write(WORK, pack('<5I', *slots[:5]))
    for i in range(1200):
        total = 80 if i < 81 else rng.randrange(512)
        done = i if i < 81 else rng.randrange(550)
        origin = rng.randrange(100, 160)
        arm.mem_write(0x02089B30, pack('<II', done, total))
        arm.mem_write(slots[0], bytes(320))
        call(0x020984BC, WORK, origin, 0x020D9A18)
        native.backupProgress(done, total, origin, out)
        for j, slot in enumerate(slots[:5]):
            expected = [word(slot+20) >> 16, scripts.index(word(slot+8)) if word(slot+36) else -1]
            assert out[2*j:2*j+2] == expected, (i, done, total, origin, j, out[:10], expected)

    # The two palettes have independent source data but share a timer.
    data = (c.c_uint16 * 256)(*(rng.randrange(65536) for _ in range(256)))
    arm.mem_write(0x02089CF8, pack('<I', ROSTER))
    arm.mem_write(0x02089D30, pack('<I', ROSTER+256))
    arm.mem_write(ROSTER, bytes(data))
    arm.mem_write(WORK+9, bytes(1))
    ticks = 0
    for i in range(128):
        call(0x020AB5BC, WORK)
        ticks = native.backupPalette(ticks, data)
        assert ticks == arm.mem_read(WORK+9, 1)[0] and arm.mem_read(ROSTER, 512) == bytes(data)

    def spawn(uc, pc, size, data):
        result = 0
        if pc == 0x0201D068:
            result = slots[len(created)]
            descriptor = word(uc.reg_read(UC_ARM_REG_SP))
            created[result] = [uc.reg_read(UC_ARM_REG_R2), uc.reg_read(UC_ARM_REG_R3), word(descriptor+8)]
        elif pc == 0x0204CA74:
            result = level
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, spawn, begin=p, end=p)
             for p in (0x0201DFE0, 0x0201E3C4, 0x0201D068, 0x0204CA74)]
    try:
        for i in range(192):
            language, flags = i % 6, (i // 6) * 2
            level, previous = rng.randrange(4), rng.randrange(4)
            created = {}
            arm.mem_write(WORK, pack('<I', WORK+0x640) + bytes(60))
            arm.mem_write(WORK+0x78C, pack('<I', flags))
            arm.mem_write(slots[0], bytes(64*11))
            arm.mem_write(SAVE+0x1C60, pack('<I', language))
            call(0x020AB2D8, WORK)
            native.backupSprites(language, flags, level, previous, out)
            for j in range(11):
                sprite = word(WORK+4+4*j)
                assert out[2+3*j:5+3*j] == created.get(sprite, [0, 0, 0]), (i, j, created)
            call(0x020AB1D4, WORK)
            hidden = sum((arm.mem_read(word(WORK+4+4*j)+38, 1)[0] & 1) << j for j in range(10))
            assert out[0] == hidden
            if flags & 32:
                arm.mem_write(WORK+48, pack('<I', previous))
                call(0x020AB194, WORK)
                assert out[1] == word(slots[10]+8)
    finally:
        for hook in hooks:
            arm.hook_del(hook)
    print("Matched 1,200 save progress layouts, 128 palette frames and 192 backup sprite configurations")


def compare_context(arm, call, native):
    rng = Random(0xAAC80)
    resident, external, power = 0x02084798, 0x04000204, 0x04000304
    read = lambda p: unpack('<H', arm.mem_read(p, 2))[0]
    getters = (0x75B0, 0x7498, 0x739C)
    setters = (0x75C4, 0x74AC, 0x73B0)

    def service(uc, pc, size, data):
        fn = pc - 0x02000000
        if fn in getters:
            uc.reg_write(UC_ARM_REG_R0, inputs[getters.index(fn)])
        elif fn in setters:
            restored[setters.index(fn)] = uc.reg_read(UC_ARM_REG_R0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    services = (*getters, *setters, 0x20D3C, 0x1A734, 0x1FB50, 0x11074, 0x983A8,
                0x1E7EC, 0x06E44, 0x10B5C, 0x987D4, 0x075EC, 0x06CDC)
    hooks = [arm.hook_add(UC_HOOK_CODE, service, begin=0x02000000+p, end=0x02000000+p) for p in services]
    try:
        for i in range(128):
            restored = [0]*3
            inputs = (c.c_uint32*6)(*(rng.getrandbits(bits) for bits in (32, 32, 32, 16, 16, 16)))
            state = (c.c_uint8*0x4A4).from_buffer_copy(rng.randbytes(0x4A4))
            out = (c.c_uint32*18)()
            arm.mem_write(WORK, bytes(0x79C))
            arm.mem_write(resident, bytes(state))
            arm.mem_write(external, pack('<H', inputs[3]))
            arm.mem_write(power, pack('<H', inputs[4]))
            call(0x020AAC80, WORK)
            call(0x020AABE0, WORK)
            expected = [read(external), read(power)]
            for base in (DISPLAY, DISPLAY+112):
                expected.extend([unpack('<I', arm.mem_read(base, 4))[0],
                                 *unpack('<4H', arm.mem_read(base+8, 8)), read(base+108)])
            arm.mem_write(resident, bytes(0x4A4))
            arm.mem_write(external, pack('<H', inputs[5]))
            call(0x020ABC98, WORK)
            expected.extend([read(external), *restored])
            native.backupContext(state, inputs, out)
            assert out[:] == expected and bytes(state) == arm.mem_read(resident, len(state)), (i, out[:], expected)
    finally:
        for hook in hooks:
            arm.hook_del(hook)
    print("Matched 128 backup display setups and resident state restorations")
