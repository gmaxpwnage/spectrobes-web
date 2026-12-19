"""Overlay 9 scene routing, independent screen fades and timed cue streams."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC
from scene_reference import SAVE, hooks, read
from script_reference import CTX


def compare_ultimate(arm, call, native, image, rom):
    native.ultimateTrace.restype = native.ultimateScene.restype = c.c_bool
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    compare_scene(arm, call, native)
    compare_preview(arm, call, native)
    data = bytes(image)
    compare_schedule(arm, call, native)
    compare_advance(arm, call, native)
    compare_model_stream(arm, call, native, data)
    block = CTX + 0x6000
    frames = 640
    result = (c.c_uint32*(frames*9))()
    assert not native.ultimateTrace(data, 4, 0, frames, result)
    assert not native.ultimateTrace(data, len(data), 18, frames, result)

    def audio(fn, a, b):
        nonlocal trace
        r2 = arm.reg_read(UC_ARM_REG_R2)
        kind, first, second = {
            0x7A88: (1, a, 0), 0x2752C: (2, a, r2), 0x2751C: (3, a, b),
            0x3415C: (4, b, r2), 0x37E00: (5, b, 0), 0x37DD4: (6, b, 0),
        }[fn]
        trace = (((trace*37 + kind)*37 + first)*37 + second) & 0xffffffff
        if fn == 0x7A88:
            return a-1

    handles = hooks(arm, (0x7A88, 0x2752C, 0x2751C, 0x3415C, 0x37E00, 0x37DD4), audio)
    for sequence in range(18):
        assert native.ultimateTrace(data, len(data), sequence, frames, result), sequence
        arm.mem_write(block+3764, bytes(64))
        arm.mem_write(block+3764, pack("<I", sequence))
        trace = 0
        for i in range(frames):
            arm.mem_write(block+3800, pack("<I", i % 320))
            call(0x020970D8 if i else 0x020970B4, CTX)
            call(0x02096F0C if i else 0x02096EE8, CTX)
            expected = [*unpack("<5I4x2I", arm.mem_read(block+3780, 32)), read(arm, block+3812), trace]
            actual = result[9*i:9*(i+1)]
            assert actual == expected, (sequence, i, actual, expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 11,520 Ultimate timeline updates across all 18 sequences")
    compare_playback(arm, call, native, data, rom)


def compare_scene(arm, call, native):
    rng = Random(0x95934)
    def service(fn, a, b):
        nonlocal complete, destination
        if fn == 0x10B48:
            return step
        if fn == 0x10A40:
            return finished
        if fn == 0x10A88:
            complete = 1
        if fn == 0x2007C:
            destination = [2, a, arm.reg_read(UC_ARM_REG_R2)]
        if fn == 0x200F4:
            destination = [1, a, 0]
        if fn == 0x10B30:
            destination[2] = a

    handles = hooks(arm, (0x10B48, 0x95A2C, 0x37F8C, 0x37EB0, 0x37D80, 0x984D0,
                          0x11080, 0x10A2C, 0x10A40, 0x10A88, 0x2007C, 0x200F4, 0x10B30,
                          0x34244, 0x37DD4), service)
    block = CTX+0x6000
    brightness = 0x02089C7C
    for i in range(1024):
        step = (0xFF000000 | rng.randrange(18) << 8 | rng.randrange(25) << 16) if i%2 else 0
        combo = rng.choice([0, 0x100+rng.randrange(7), 0x200+rng.randrange(11)])
        finished, interrupt, fade = i >> 1 & 1, i >> 2 & 1, i >> 3 & 1
        sequence, stage = rng.randrange(18), rng.randrange(25)
        top, bottom = [rng.randrange(65536) for _ in range(2)] if i%5 else [31*fade]*2
        previous, *keys = [rng.randrange(4096) for _ in range(5)]
        descriptor = 0x02074608
        complete, destination = 0, [0, 0, 0]
        arm.mem_write(SAVE+0x10AC, pack("<I", descriptor))
        arm.mem_write(SAVE+0x10DE, pack("<H", combo))
        arm.mem_write(block+3764, bytes(20))
        call(0x02095934, CTX)
        arm.mem_write(block+3768, pack("<I", sequence))
        arm.mem_write(block+3776, pack("<I", stage))
        arm.mem_write(CTX+0x73E8, pack("<I", interrupt))
        arm.mem_write(CTX+4, pack("<H", previous))
        arm.mem_write(0x02084600, pack("<4H", *keys))
        call(0x02095F04, CTX)
        arm.mem_write(brightness, pack("<H", top))
        arm.mem_write(brightness+112, pack("<H", bottom))
        call(0x02096894 if fade else 0x0209694C, CTX)
        expected = [read(arm, block+3764), read(arm, block+3772), read(arm, CTX+0x73F4),
                    *unpack("<6H", arm.mem_read(CTX+4, 12)), read(arm, brightness, "H"),
                    read(arm, brightness+112, "H"), complete, *destination]
        state = (c.c_uint32*15)(step, combo, sequence, stage, finished, interrupt,
                                previous, *keys, top, bottom, fade, descriptor)
        assert native.ultimateScene(state)
        assert state[:] == expected, (i, state[:], expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 1,024 Ultimate entry, preview, fade and battle return cases")


def compare_preview(arm, call, native):
    # Stop after the input branch, before the diagnostic display writes.
    def skip_display(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_PC, 0x020966CC)

    def service(fn, a, b):
        nonlocal count, descriptor
        if fn == 0x10A88:
            count += 1
        if fn == 0x200F4:
            descriptor = a

    handles = hooks(arm, (0x10A88, 0x200F4, 0x3C060, 0x3BED0, 0x972EC, 0x96B3C,
                          0x970D8, 0x96F0C, 0x96728), service)
    handles.append(arm.hook_add(UC_HOOK_CODE, skip_display, begin=0x02096500, end=0x02096500))
    rng = Random(0x9631C)
    state = CTX+0x6000
    arm.mem_write(CTX+0x73F4, pack("<I", 1))
    for i in range(1024):
        count = descriptor = 0
        held, pressed = (i % 4) << 10, rng.randrange(1024)
        sequence, stage = rng.randrange(18), rng.randrange(25)
        next_id, next_stage = rng.randrange(18), rng.randrange(25)
        a, b = rng.randrange(17), rng.randrange(17)
        arm.mem_write(CTX+4, pack("<HH", held, pressed))
        arm.mem_write(state+3764, pack("<4I", sequence, next_id, stage, next_stage))
        arm.mem_write(state+3804, pack("<II", a, b))
        call(0x0209631C, CTX)
        expected = [read(arm, state+3768), read(arm, state+3776), count, descriptor,
                    read(arm, state+3804), read(arm, state+3808)]
        values = (c.c_uint32*8)(sequence, stage, next_id, next_stage, held, pressed, a, b)
        native.previewControls(values)
        assert values[:4]+values[6:] == expected, (i, values[:], expected)
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 1,024 Ultimate preview controls and sequence changes")

def compare_model_stream(arm, call, native, data):
    native.ultimateModels.restype = c.c_bool
    result = (c.c_uint32 * (26 * (7 + 24*12)))()
    slots = CTX + 0x5D0C
    control = CTX + 0x6B4C

    def push(kind, a=0, b=0):
        nonlocal trace
        trace = (((trace*37 + kind)*37 + a)*37 + b) & 0xffffffff

    def service(fn, a, b):
        nonlocal allocation
        r2 = arm.reg_read(UC_ARM_REG_R2)
        if fn == 0x98968:
            push(7)
        elif fn == 0x979B0:
            push(8, b, r2)
            return tick % 5 != 0
        elif fn == 0x97B98:
            return b
        elif fn == 0x18D44:
            allocation += 4
            return allocation
        elif fn == 0x1A094:
            index, offset = divmod(r2-slots-24, 152)
            push(9, read(arm, slots+index*152), offset//28)
            push(10, arm.reg_read(UC_ARM_REG_R3))
        elif fn in (0x98F14, 0x98C38):
            push(0x02000000+fn, read(arm, b), r2)
            push(1, 65536)
            push(1, 65536)
        elif fn == 0x7A88:
            push(1, a)
            return a-1
        elif fn == 0x10A88:
            push(11)

    services = (0x98968, 0x979B0, 0x97B98, 0x2F8B0, 0x2B340, 0x18D44,
                0x1A094, 0x98F14, 0x98C38, 0x7A88, 0x10A88)
    handles = hooks(arm, services, service)
    for sequence in range(18):
        start = read(arm, 0x02099C80 + sequence*4)
        for preview in (0, 1):
            assert native.ultimateModels(data, len(data), sequence, preview, result)
            arm.mem_write(CTX, bytes(0x7400))
            arm.mem_write(CTX+0x73F4, pack('<I', preview))
            arm.mem_write(CTX+0x6EB4, pack('<I', sequence))
            arm.mem_write(control, pack('<4I', start, 0, start, 0))
            arm.mem_write(slots, pack('<6I', 123, 0, 0, 1, 1, 1))
            # Populate the model registry while leaving animation slots vacant.
            cursor = start
            registry = set()
            while read(arm, cursor) != 0xfffffffd:
                registry.add(read(arm, cursor+4))
                cursor += 20
            for i, model in enumerate(sorted(registry)):
                arm.mem_write(CTX+0x294C+276*i, pack('<I', model))
            allocation = CTX + 0x7500
            trace = pos = 0
            frame = 100
            for tick in range(26):
                arm.mem_write(CTX+0x6ED8, pack('<I', frame))
                if tick in (21, 22, 24, 25):
                    for i in range(24):
                        slot = slots+i*152
                        if read(arm, slot):
                            for j in range(4):
                                arm.mem_write(slot+36+j*28, pack('<I', 2 if tick in (21, 24) else 0))
                call(0x020972EC, CTX)
                frame = read(arm, CTX+0x6ED8)
                expected = [*unpack('<4I', arm.mem_read(control, 16)), frame,
                            read(arm, CTX+0x6B78), trace]
                for i in range(24):
                    slot = slots+i*152
                    if not read(arm, slot):
                        continue
                    for j in range(4):
                        ptr = read(arm, slot+32+j*28)
                        expected.extend((read(arm, slot+8+j*4), read(arm, slot+136+j*4),
                                         read(arm, ptr) if ptr else 0))
                actual = result[pos:pos+len(expected)]
                assert actual == expected, (sequence, preview, tick, actual, expected)
                pos += len(expected)
                frame += 1
    for hook in handles:
        arm.hook_del(hook)
    print("Matched 936 Ultimate model updates across normal and preview playback")


def compare_schedule(arm, call, native):
    arm.mem_map(0x04000000, 0x1000)
    rng = Random(0x96028)
    counter = 0x02084558

    def push(kind, value=0):
        nonlocal trace
        trace = ((trace*37+kind)*37+value)*37 & 0xffffffff

    def service(fn, a, b):
        if fn == 0x19650:
            arm.mem_write(counter, pack('<I', (before+elapsed) & 0xffffffff))
        if fn == 0x24D38:
            push(0x540, read(arm, 0x04000540))
            push(fn)
            return status
        push(fn, read(arm, a) if fn == 0x969E8 else a if fn == 0x3F008 else 0)

    handles = hooks(arm, (0x9631C, 0x969E8, 0x19650, 0x17E0C,
                          0x19568, 0x770C, 0x3F008, 0x24D38), service)
    for i in range(1052):
        sequence, preview, held = i % 18, (i//3) % 2, i % 4
        before, elapsed = 0xffffffff if i%7 else 99, i//263
        scanline, mask, status = i % 263, rng.getrandbits(24), i % 3
        frame = rng.getrandbits(32)
        priorities = [rng.getrandbits(32) if i % 2 else rng.randrange(4) for _ in range(24)]
        state = (c.c_uint32*33)(sequence, preview, held, before, elapsed,
                                 scanline, mask, status, frame, *priorities)
        arm.mem_write(counter, pack('<I', before))
        arm.mem_write(0x04000006, pack('<H', scanline))
        arm.mem_write(0x04000540, bytes(4))
        arm.mem_write(CTX, pack('<IH', 0, held))
        arm.mem_write(CTX+0x73F4, pack('<I', preview))
        arm.mem_write(CTX+0x6EB4, pack('<I', sequence))
        arm.mem_write(CTX+0x6ED8, pack('<I', frame))
        for slot, priority in enumerate(priorities):
            arm.mem_write(CTX+0x294C+slot*276, pack('<III', mask & (1 << slot), priority, slot))
        trace = 0
        call(0x02096028, CTX)
        native.ultimateSchedule(state)
        expected = [read(arm, CTX+offset) for offset in (0x6ED8, 0x73EC, 0x73E8, 0)]
        assert state[:5] == expected+[trace], (i, state[:5], expected, trace)
    for handle in handles:
        arm.hook_del(handle)
    arm.mem_unmap(0x04000000, 0x1000)
    print("Matched 1,052 Ultimate scheduler updates across all scanlines")


def compare_advance(arm, call, native):
    rng = Random(0x98968)
    slots, registry = CTX+0x5D0C, CTX+0x294C

    def service(fn, a, b):
        nonlocal trace
        kind, x, y = {0x7A88: (1, a, 0), 0x2752C: (2, a, arm.reg_read(UC_ARM_REG_R2)),
                      0x3415C: (4, b, arm.reg_read(UC_ARM_REG_R2))}[fn]
        trace = (((trace*37+kind)*37+x)*37+y) & 0xffffffff
        if fn == 0x7A88:
            return next(samples)

    handles = hooks(arm, (0x7A88, 0x2752C, 0x3415C), service)
    for case in range(512):
        frame = 80+case%24
        initial = case % 7 == 0
        values = [rng.randrange(65536) for _ in range(4)]
        samples = iter(values)
        trace = 0
        arm.mem_write(slots, bytes(152*24))
        arm.mem_write(CTX+0x6ED8, pack('<I', frame))
        rows = []
        ids = list(range(25, 31))
        rng.shuffle(ids)
        for i, model in enumerate(ids+[8, 9]):
            slot, obj, ptr = slots+152*i, registry+276*i, CTX+0x7800+32*i
            callback = (0x02098F14 if i == 6 else 0x02098C38) if i >= 6 else 0
            radius, length = rng.choice((30, 60, 90)), rng.randrange(2, 100)
            pos = rng.choice([0, length*4096-1, 4096, 0xfffff000])
            speed, threshold = rng.choice((0, 4096, 8192)), rng.randrange(length)*4096
            flags, mode = rng.getrandbits(32), rng.randrange(4)
            row = [model << 16, radius, callback, pos, flags, mode, threshold, speed,
                   length, 12345, 0, 0]
            arm.mem_write(obj, pack('<I', row[0])+bytes(272))
            arm.mem_write(slot, pack('<IH', row[0], radius))
            arm.mem_write(slot+32, pack('<5I', ptr, flags, mode, threshold, speed))
            arm.mem_write(slot+60, pack('<I', ptr+24))
            arm.mem_write(ptr, pack('<I4xI8xH2xI', pos, ptr+16, length, row[9]))
            arm.mem_write(slot+136, pack('<I', callback))
            if initial and callback:
                call(callback, registry, slot, 0, 1)
            rows.extend(row)
        if not initial:
            call(0x02098968, CTX)
        state = (c.c_uint32*102)(frame, initial, *values, *rows)
        native.ultimateAdvance(state)
        for i in range(8):
            slot, obj, ptr = slots+152*i, registry+276*i, CTX+0x7800+32*i
            expected = [read(arm, slot+4, 'H'), read(arm, ptr), read(arm, slot+36),
                        read(arm, ptr+24), read(arm, obj+72), read(arm, obj+80)]
            actual = [state[6+12*i+j] for j in (1, 3, 4, 9, 10, 11)]
            assert actual == expected, (case, i, rows[i*12:i*12+12], actual, expected, values)
        assert state[0] == trace, (case, state[0], trace)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 512 Ultimate animation batches including paired loops and scatter callbacks")


def compare_playback(arm, call, native, data, rom, sequences=range(18)):
    offsets = bytes(rom.loadArm9().sections[0].data[0x69584:0x69584+3156*4])
    archive = bytes(rom.getFileByName("PackData/_out.pck"))
    src, heap = 0x023A0000, 0x02200000
    limit = 640
    result = (c.c_uint32*(limit*10))()
    seen = set()
    compressed = resource = target = None
    decoded = (c.c_uint8*0x20000)()

    # Run the worker at thread startup so the ARM9 reads, decompresses,
    # caches and consumes every animation before the next task dispatch.
    def start(uc, pc, size, user):
        uc.reg_write(UC_ARM_REG_R0, CTX)
        uc.reg_write(UC_ARM_REG_PC, 0x02097A50)

    def service(fn, a, b):
        nonlocal allocation, animator, finished, trace, compressed, resource, target
        if fn == 0x1E184:
            resource = arm.reg_read(UC_ARM_REG_R3)
            begin, end = unpack_from('<II', offsets, 4*resource)
            compressed = archive[begin:end]
            assert len(compressed) < 0x40000
            arm.mem_write(src, compressed)
            return src
        if fn == 0x7114:
            target = allocation
            allocation += (b+3) & ~3
            assert allocation < src
            return target
        if fn == 0x1FB50:
            assert b == src
            n = native.unpackAnimation(compressed, len(compressed), decoded, len(decoded))
            assert n == read(arm, src) >> 8
            assert bytes(decoded)[:n] == bytes(arm.mem_read(target, n)), resource
            seen.add(resource)
        if fn == 0x18D44:
            animator += 16
            return animator
        if fn == 0x2B294:
            arm.mem_write(a, pack('<I4xI', 0, b))
        if fn == 0x10A88:
            finished = True
        if fn in (0x7A88, 0x2752C, 0x2751C, 0x3415C, 0x37E00, 0x37DD4):
            r2 = arm.reg_read(UC_ARM_REG_R2)
            kind, x, y = {
                0x7A88: (1, a, 0), 0x2752C: (2, a, r2), 0x2751C: (3, a, b),
                0x3415C: (4, b, r2), 0x37E00: (5, b, 0), 0x37DD4: (6, b, 0),
            }[fn]
            trace = (((trace*37 + kind)*37 + x)*37 + y) & 0xffffffff
            if fn == 0x7A88:
                return a-1

    handles = hooks(arm, (0x3F690, 0x3F664, 0x1E184, 0x7114, 0x6E08, 0x1FB50,
                          0x2B340, 0x18D44, 0x2B294, 0x19FB0, 0x1A600, 0x10A88,
                          0x7A88, 0x2752C, 0x2751C, 0x3415C, 0x37E00, 0x37DD4), service)
    handles.append(arm.hook_add(UC_HOOK_CODE, start, begin=0x0203F344, end=0x0203F344))
    durations = []
    for sequence in sequences:
        ticks = native.ultimatePlayback(data, len(data), sequence, offsets, archive, len(archive),
                                        result, limit)
        assert 0 < ticks <= limit, (sequence, ticks)
        allocation, animator, trace, finished = heap, CTX+0x7800, 0, False
        arm.mem_write(CTX, bytes(0x8000))
        arm.mem_write(CTX+0x6EB4, pack('<I', sequence))
        cursor = read(arm, 0x02099C80+sequence*4)
        registry = set()
        while read(arm, cursor) != 0xfffffffd:
            registry.add(read(arm, cursor+4))
            cursor += 20
        for i, model in enumerate(sorted(registry)):
            arm.mem_write(CTX+0x294C+276*i, pack('<I', model))
        call(0x02097840, CTX, count=20000000)
        call(0x020970B4, CTX)
        call(0x02096EE8, CTX)
        for tick in range(ticks):
            call(0x020972EC, CTX, count=3000000)
            call(0x020970D8, CTX)
            call(0x02096F0C, CTX)
            frame = read(arm, CTX+0x6ED8)+1
            arm.mem_write(CTX+0x6ED8, pack('<I', frame))
            checksum = 0
            slots = arm.mem_read(CTX+0x5D0C, 24*152)
            for i in range(24):
                if not unpack_from('<I', slots, i*152)[0]:
                    continue
                for j in range(4):
                    ready = unpack_from('<I', slots, i*152+8+j*4)[0]
                    ptr, flags = unpack_from('<II', slots, i*152+32+j*28)
                    pos = read(arm, ptr) if ptr else 0
                    checksum = (((checksum*37+ready)*37+pos)*37+flags) & 0xffffffff
            expected = [frame, *unpack('<4I', arm.mem_read(CTX+0x6B4C, 16)),
                        read(arm, CTX+0x6D04), *unpack('<2I', arm.mem_read(CTX+0x6EDC, 8)),
                        trace, checksum]
            actual = result[tick*10:tick*10+10]
            assert actual == expected, (sequence, tick, actual, expected)
            assert finished == (tick+1 == ticks), (sequence, tick, ticks)
        durations.append(ticks)
    for handle in handles:
        arm.hook_del(handle)
    if len(sequences) == 18:
        print(f"Matched {len(seen)} decompressed animations and {sum(durations)} Ultimate playback frames")
    return durations
