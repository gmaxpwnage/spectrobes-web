"""Run the second WakeUp update with synthetic signed microphone captures."""
import ctypes as c
from itertools import product
from random import Random
from struct import pack, unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_PC, UC_ARM_REG_R0,
                               UC_ARM_REG_R2, UC_ARM_REG_SP)


class Probe(c.Structure):
    _fields_ = [(key, c.c_int) for key in
                "phase elapsed held level mode low high duration variant next".split()] + [
        ("peaks", c.c_int * 8)] + [(key, c.c_int) for key in (
            "transition frame blend blendControl brightness scrollLeft scrollRight "
            "mainControl subControl switchX hintTicks successes unlocked "
            "id flags finished touch b x y step nameIndex nameVariant "
            "displayed indicatorHidden promptHidden hintHidden highlighted").split()] + [
        ("positions", c.c_int * 6), ("frames", c.c_int * 6), ("trace", c.c_int * 48)]


def cases():
    for frame in (6, 4, 1):
        yield Probe(phase=0, transition=2, frame=frame)
    for blend in (0x10, 0xf01):
        yield Probe(phase=0, transition=3, blend=blend)
    for mode, unlocked, count, hint in product(range(2), range(2), (0, 3), (0, 59, 60, 61)):
        for x, y in ((64, 154), (192, 186), (63, 170), (2, 160), (56, 176),
                     (222, 2), (254, 34), (255, 34), (0, 0)):
            yield Probe(phase=1, touch=1, x=x, y=y, mode=mode, unlocked=unlocked,
                        successes=count, hintTicks=hint)
        yield Probe(phase=1, b=1, mode=mode, hintTicks=hint, successes=count)
    for mode, elapsed, tap in product(range(2), (0, 3, 7, 298, 299, 1799), range(2)):
        for peak in (0, 239, 240, 319, 320, 1599, 1600, 3839, 3840, 5119):
            p = Probe(phase=2, mode=mode, elapsed=elapsed, touch=tap, x=110, y=155,
                      held=59, duration=60, low=1, high=11, variant=2)
            p.peaks[:] = [peak] * 8
            yield p
    for duration, held, high in product((60, 90), (0, 1, 59, 89), (11, 16)):
        yield Probe(phase=2, duration=duration, held=held, high=high, elapsed=7)
    for phase, frame, scroll, elapsed in product((3, 11), (0, 4, 5), (0, 32, 40), (0, 38, 39, 40)):
        yield Probe(phase=phase, transition=1, frame=frame, scrollRight=scroll, elapsed=elapsed)
    for phase, blend in product((3, 11), (0x1000, 0x010f)):
        yield Probe(phase=phase, transition=0, blend=blend, elapsed=40)
    for phase, brightness, elapsed, count in product((4, 5), (0, 1, 30, 31), (0, 1), (0, 3)):
        yield Probe(phase=phase, brightness=0x8000 | brightness, elapsed=elapsed, successes=count)
    for phase, flag, ticks in product(range(6, 10), range(2), (239, 240, 65535)):
        yield Probe(phase=phase, finished=flag, touch=flag, flags=flag, elapsed=ticks,
                    id=516, variant=2)
    for mode, x, high in product(range(2), (14, 28, 44), (9, 16)):
        yield Probe(phase=10, mode=mode, switchX=x, high=high)


def compare_voice(arm, call, native):
    ctx, save, display = 0x02100000, 0x02120000, 0x02089C10
    for profile, group in product(range(8), range(16)):
        descriptor = 0xFE03 | profile << 6 | group << 2
        arm.mem_write(ctx + 0x34EE, pack("<H", descriptor))
        call(0x020A50E4, ctx)
        out = (c.c_uint16 * 5)()
        native.profileTest(descriptor, out)
        assert arm.mem_read(ctx + 0x3312, 4) == pack("<HH", *out[:2])
        assert arm.mem_read(ctx + 0x3318, 6) == pack("<HHH", *out[2:])
    print("Matched 128 voice profile and variant combinations")
    sprites = {off: 0x02160000 + off * 16 for off in range(0x3338, 0x339C, 4)}
    arm.mem_write(0x02089AF4, pack("<I", save))
    frames = unpack("<32I", arm.mem_read(0x020BB6D0, 128))
    # The same targets can service multiple actions. Keep argument checks
    # for sound effects and track the two alternating uploads separately.
    actions = [
        0xA4390, 0xA5ADC, 0xA4094, 0xA3ADC, 0xAF5B4, 0xAF194,
        0x1D068, 0x1D068, (0x6424, 0), (0x6424, 1), 0x1D068, 0x1D068,
        (0x2752C, 11), (0x2752C, 149), (0x2752C, 3), 0xAF178, 0x1D068, 0x1FB50,
        0xA55D0, 0xA55A0, 0xA5440, 0xA6050, 0xA5CCC, 0xA3404,
        0xA332C, 0xA5C6C, (0x2752C, 156), 0xAF3DC, 0x1D1C8,
        0xA31E4, 0xA3DD8, 0xA30CC, 0x275C8, 0xA2F68, 0x20D3C, 0x27584,
        0x10B30, 0x1FB50, 0x1FB50, 0xA6490, 0xA5F64, 0x1D068, 0xA5250,
    ]
    execute = {0xA59E0, 0xA49BC, 0xA47D4, 0xA4594, 0xA4958, 0xAF124, 0xA5018,
               0xA4E9C, 0xA4EE0, 0xA4E2C, 0xA4E00, 0xA4D58, 0xA4D40, 0xA522C,
               0xA5990, 0xA57B8, 0xA51D8, 0xA516C, 0xA5878, 0xA594C, 0xA43A4}
    observed = []

    def intercept(machine, pc, length, data):
        nonlocal step
        instruction = unpack("<I", machine.mem_read(pc, 4))[0]
        if instruction >> 24 != 0xEB:
            return
        target = (pc + 8 + instruction * 4) & 0xffffff
        if target in execute:
            return
        result = 0
        if target == 0xA4390:
            result = p.unlocked
        elif target == 0x10B30:
            step = machine.reg_read(UC_ARM_REG_R0)
        elif target == 0x1D068:
            asset = unpack("<I", machine.mem_read(machine.reg_read(UC_ARM_REG_SP), 4))[0]
            if pc in (0x020A4F70, 0x020A4F98):
                assert asset == (0x020BBBDC if p.duration == 90 else 0x020BBB04)
            result = sprites[0x3394]
        elif target == 0x2752C:
            target = (target, machine.reg_read(UC_ARM_REG_R2))
        elif target == 0x6424:
            target = (target, machine.reg_read(UC_ARM_REG_R2))
        elif target == 0xA4DC4:
            # This helper tail-calls the platform copy routine.
            machine.mem_write(display + 112, pack("<I", 0x11710))
            target = (0x6424, 0)
        observed.append(target)
        machine.reg_write(UC_ARM_REG_R0, result)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x020A35E4, end=0x020A5ADC)
    rng = Random(0xA35E4)
    for count, p in enumerate(cases(), 1):
        step = 2
        phase = p.phase
        p.next = count % 8
        samples = [rng.choice((-32000, 0, 1024, 6144, 32767)) for _ in range(128)]
        samples[count % 128] = 1024 + p.peaks[0]
        if p.phase == 2 and p.duration == 90:
            p.peaks[:] = [rng.randrange(5120) for _ in range(8)]
            samples[1:4] = [1025, 4096, 3000]
        buffer = pack("<128h", *samples)
        arm.mem_write(0x020BC840, buffer)
        arm.mem_write(ctx, bytes(0x35C0))
        arm.mem_write(display, bytes(0xD0))
        for offset, obj in sprites.items():
            arm.mem_write(ctx + offset, pack("<I", obj))
            arm.mem_write(obj, bytes(48))
        arm.mem_write(sprites[0x3384] + 20, pack("<i", p.switchX << 16))
        arm.mem_write(ctx + 0x3170, pack("<HH8iHH", p.transition, p.frame, *p.peaks, p.next, phase))
        arm.mem_write(ctx + 0x3308, pack("<13H", p.mode, p.id, 0, p.flags, p.level, 0, 0,
                                         p.variant, p.low, p.high, p.duration, p.held, p.elapsed))
        arm.mem_write(ctx + 0x3326, pack("<HI", p.hintTicks, p.unlocked))
        arm.mem_write(ctx + 0x3334, pack("<I", 1))
        arm.mem_write(ctx + 0x2318, pack("<I", p.finished * 2))
        arm.mem_write(save + 0x10F7, bytes([p.successes]))
        arm.mem_write(0x02089B7E, pack("<H", p.b * 2))
        arm.mem_write(0x02089BD6, pack("<H", p.touch * 4))
        arm.mem_write(0x02089BFC, pack("<HH", p.x, p.y))
        arm.mem_write(display + 20, pack("<HHH", p.scrollLeft, 0, p.scrollRight))
        arm.mem_write(display + 108, pack("<H", p.brightness))
        arm.mem_write(display + 192, pack("<HH", p.blendControl, p.blend))
        observed.clear()
        call(0x020A35E4, ctx)
        n = native.voiceTest(c.byref(p), buffer)
        expected = [actions[i] for i in p.trace[:n]]
        assert observed == expected, (count, phase, observed, expected)

        def check(address, fmt, *values):
            raw = pack("<" + fmt, *values)
            actual = arm.mem_read(address, len(raw))
            assert actual == raw, (count, phase, hex(address), unpack("<" + fmt, actual), values)

        assert step == p.step
        check(ctx + 0x3170, "HH8iHH", p.transition, p.frame, *p.peaks, p.next, p.phase)
        check(ctx + 0x3308, "H", p.mode)
        check(ctx + 0x3310, "H", p.level)
        check(ctx + 0x3316, "H", p.variant)
        check(ctx + 0x331E, "HH", p.held, p.elapsed)
        check(ctx + 0x3326, "H", p.hintTicks)
        check(ctx + 0x339E, "HH", p.nameIndex, p.nameVariant)
        check(sprites[0x3384] + 20, "i", p.switchX << 16)
        check(save + 0x10F7, "B", p.successes)
        check(display, "I", p.mainControl)
        check(display + 20, "HHH", p.scrollLeft, 0, p.scrollRight)
        check(display + 108, "H", p.brightness)
        check(display + 112, "I", p.subControl)
        check(display + 192, "HH", p.blendControl, p.blend)
        if phase in (1, 2):
            for i, (x, frame) in enumerate(zip(p.positions, p.frames)):
                obj = sprites[0x3340 + 4 * i]
                check(obj + 20, "i", x << 16)
                if frame >= 0:
                    check(obj + 8, "I", frames[frame])
        if phase == 2:
            check(sprites[0x335C] + 38, "B", p.indicatorHidden * 2)
            check(sprites[0x3394] + 38, "B", p.promptHidden * 2)
    arm.hook_del(hook)
    print(f"Matched {count} voice challenge and reveal updates")
