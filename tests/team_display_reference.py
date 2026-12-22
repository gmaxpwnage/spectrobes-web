"""Overlays 7 and 8: the Spectrobe that Seq_TeamSelMB and Seq_TeamSel show on the upper screen."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

WORK, RECORD = 0x02140000, 0x02180000
VIEW = WORK + 0x11BA4
STRIDE, SLOT = 532, 28
# Update, open, the record pointer and the shown number in the view, and how far
# overlay 8 moves the models in the work area.
VARIANTS = {7: (0x020CE874, 0x020CE908, 0x58, 50, 0), 8: (0x02095CDC, 0x02095D70, 0x64, 58, 0x8F8)}
LOAD, LOAD_PACKED, FREE, BIND, SELECT = 0x0201DB2C, 0x0201E184, 0x0201FB50, 0x0201A188, 0x02019DE8
# Unbinding, attaching the texture and the joints, and the clips of the frame.
IGNORED = (0x0201A144, 0x0201A288, 0x0201A2E0, 0x0201A594, 0x0201A3F0, 0x020196C4, 0x020198A4)
RECORDS, SIZE = 0x02022EAC, 0x02022E44

RECORD_FN = c.CFUNCTYPE(c.c_void_p, c.c_int)
PART_FN = c.CFUNCTYPE(c.c_void_p, c.c_uint32)
SIZE_FN = c.CFUNCTYPE(c.c_int, c.c_int)


def compare_team_display(arm, call, native, overlay=7):
    UPDATE, OPEN, POINTER, SHOWN, delta = VARIANTS[overlay]
    MODELS = WORK + 0x12000 + delta
    CLIP_SLOTS, EXTRA_SLOTS = WORK + 0x12148 + delta, WORK + 0x121B8 + delta
    rng = Random(0x20CE874 + overlay)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    half = lambda at: unpack('<H', arm.mem_read(at, 2))[0]
    ram = lambda address: 0x02000000 <= address < 0x02400000
    # Past species 225 the table runs into other data; the team holds only real records.
    species = [s for s in range(1, 420) if ram(call(RECORDS, s))
               and all(p == 0 or ram(p) for p in unpack('<12I', arm.mem_read(call(RECORDS, s) + 0x98, 48)))]
    sizes = {s: c.c_int32(call(SIZE, s)).value for s in species}
    buffers = []

    def keep(data):
        buffers.append(c.create_string_buffer(data, len(data)))
        return c.addressof(buffers[-1])

    record_fn = RECORD_FN(lambda s: keep(bytes(arm.mem_read(call(RECORDS, s), 200))))
    part_fn = PART_FN(lambda address: keep(bytes(arm.mem_read(address, 200))))
    size_fn = SIZE_FN(lambda s: sizes[s])

    files, selected, live, freed = {}, {}, set(), [0]
    counter = [0x1000]

    def hook(uc, pc, size, user):
        if pc in (LOAD, LOAD_PACKED):
            counter[0] += 16
            files[counter[0]] = uc.reg_read(UC_ARM_REG_R3)
            live.add(counter[0])
            uc.reg_write(UC_ARM_REG_R0, counter[0])
        elif pc == FREE:
            # 020CE9F8 passes heap 0 rather than the file, once for each file it drops.
            assert uc.reg_read(UC_ARM_REG_R0) == 0
            freed[0] += 1
        elif pc == SELECT:
            selected[uc.reg_read(UC_ARM_REG_R1)] = c.c_int16(uc.reg_read(UC_ARM_REG_R2)).value
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at)
             for at in (LOAD, LOAD_PACKED, FREE, BIND, SELECT) + IGNORED]
    arm.ctl_flush_tb()

    def arm_models():
        """The same 80 values as the probe, read from the work area after a load."""
        out = []
        for k in range(5):
            base = MODELS + STRIDE * k
            model = word(base + 0x14)
            if not model:
                out += [0] * 16
                continue
            clip_files = [files[h] if (h := word(base + 0x1C + 4 * i)) else 0 for i in range(4)]
            extra_files = [files[h] if (h := word(base + 0x2C + 4 * i)) else 0 for i in range(4)]
            poses = [selected.get(CLIP_SLOTS + STRIDE * k + SLOT * i, 0) for i in range(4)]
            extra = [selected.get(EXTRA_SLOTS + STRIDE * k + SLOT * i) for i in range(4)]
            assert all(e in (None, 0) for e in extra), extra
            for i in range(4):
                assert (extra[i] is not None) == (extra_files[i] and k > 0), (k, i, extra, extra_files)
                if clip_files[i]:
                    assert word(CLIP_SLOTS + STRIDE * k + SLOT * i + 0x18) == 2048
                if extra_files[i]:
                    assert word(EXTRA_SLOTS + STRIDE * k + SLOT * i + 0x18) == 2048
            out += [1, files[model], files[word(base + 0x18)], *clip_files, *poses, *extra_files, int(k > 0)]
        return out

    def arm_view():
        """Shown, animation, turn and scale of the loaded models, which agree."""
        values = set()
        for k in range(5):
            base = MODELS + STRIDE * k
            if word(base + 0x14):
                assert half(base + 70) == 0 and half(base + 74) == 0
                scale = c.c_int32(word(base + 0x4C)).value
                assert word(base + 0x50) == word(base + 0x4C) == word(base + 0x54)
                values.add((word(base + 0x3C), half(base + 72), scale))
        assert len(values) == 1, values
        return [half(VIEW + SHOWN), *values.pop()]

    state, out = (c.c_int * 4)(), (c.c_int * 80)()
    frames, loads, parts, turns = 0, 0, 0, Counter()
    for visit in range(600):
        flags = rng.choice((0, 1, 8, 9, 0x100, 0x101, 0x10))
        arm.mem_write(VIEW, pack('<H', flags))
        selected.clear()
        live.clear()  # the screen opens with no models
        call(OPEN, WORK)
        native.teamDisplayStep(state, 1, 0, 0, 0, 0, flags, record_fn, part_fn, size_fn, out)
        assert list(out) == arm_models(), visit
        shown = rng.randrange(1 << 16)
        arm.mem_write(VIEW + SHOWN, pack('<H', shown))
        state[0] = shown
        assert list(state)[1:] == arm_view()[1:], (visit, list(state), arm_view())
        spectrobe = None
        for frame in range(rng.choice((1, 5, 30, 120))):
            if spectrobe is None or rng.random() < 0.1:
                number = rng.choice((0, rng.randrange(1, 1 << 16), state[0], shown))
                kind = 0 if number == 0 and rng.random() < 0.8 else rng.choice(species)
                spectrobe = (kind, number, rng.choice((0, 1, 2, 2, rng.randrange(256))), rng.randrange(256))
            if rng.random() < 0.1:
                flags = rng.choice((0, 1, 8, 9, 0x100, 0x101, 0x10, rng.randrange(1 << 16)))
                arm.mem_write(VIEW, pack('<H', flags))
            kind, number, color, byte = spectrobe
            arm.mem_write(RECORD, pack('<H14xBxB9xH', kind, color, byte, number))
            arm.mem_write(VIEW + POINTER, pack('<I', RECORD))
            reload = number != state[0]
            if reload:
                selected.clear()
                held = sum(1 for k in range(5) for at in range(0x14, 0x3C, 4) if word(MODELS + STRIDE * k + at))
                freed[0] = 0
            call(UPDATE, WORK)
            native.teamDisplayStep(state, 0, kind, number, color, byte >> 1 & 3, flags, record_fn, part_fn,
                                   size_fn, out)
            if reload:
                assert freed[0] == held, (freed, held)
                models = arm_models()
                assert list(out) == models, (visit, frame, spectrobe, list(out), models)
                loads += 1
                parts += sum(models[16 * k] for k in range(1, 5)) > 0
            assert list(state) == arm_view(), (visit, frame, spectrobe, list(state), arm_view())
            turns[state[1]] += 1
            frames += 1
            buffers.clear()
    for handle in hooks:
        arm.hook_del(handle)
    arm.ctl_flush_tb()
    scene = "Seq_TeamSelMB" if overlay == 7 else "Seq_TeamSel"
    print(f"Matched {frames:,} frames of the team display of {scene} with {loads:,} reloads, {parts:,} of them with a "
          f"custom part, across {len(species)} species, {turns[0]:,} frames turning")


def compare_viewer_loader(arm, call, native):
    """020AA518 of Seq_SpeViewer in overlay 8: the same loader, with a sheet and a motion."""
    LOADER, KRAWL, delta = 0x020AA518, 0x02022E78, -0x44C
    MODELS = WORK + 0x12000 + delta
    CLIP_SLOTS, EXTRA_SLOTS = WORK + 0x12148 + delta, WORK + 0x121B8 + delta
    rng = Random(0x20AA518)
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    ram = lambda address: 0x02000000 <= address < 0x02400000
    lookups = (RECORDS, KRAWL)
    whole = lambda sheet, s: ram(call(lookups[sheet], s)) and all(
        p == 0 or ram(p) for p in unpack('<12I', arm.mem_read(call(lookups[sheet], s) + 0x98, 48)))
    species = [[s for s in range(1, 420) if whole(sheet, s)] for sheet in (0, 1)]
    buffers, files, selected, sheet_now = [], {}, {}, [0]

    def keep(data):
        buffers.append(c.create_string_buffer(data, len(data)))
        return c.addressof(buffers[-1])

    record_fn = RECORD_FN(lambda s: keep(bytes(arm.mem_read(call(lookups[sheet_now[0]], s), 200))))
    part_fn = PART_FN(lambda address: keep(bytes(arm.mem_read(address, 200))))
    counter = [0x1000]

    def hook(uc, pc, size, user):
        if pc in (LOAD, LOAD_PACKED):
            counter[0] += 16
            files[counter[0]] = uc.reg_read(UC_ARM_REG_R3)
            uc.reg_write(UC_ARM_REG_R0, counter[0])
        elif pc == SELECT:
            selected[uc.reg_read(UC_ARM_REG_R1)] = c.c_int16(uc.reg_read(UC_ARM_REG_R2)).value
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at)
             for at in (LOAD, LOAD_PACKED, BIND, SELECT) + IGNORED]
    arm.ctl_flush_tb()
    out, loads, parts = (c.c_int * 80)(), 0, 0
    for case in range(4000):
        sheet = rng.choice((0, 0, 1))
        kind = rng.choice(species[sheet])
        color, part, motion = rng.choice((0, 1, 2, 3, 200)), rng.choice((0, 1, 2, 3, 255)), rng.randrange(16)
        for k in range(5):
            arm.mem_write(MODELS + STRIDE * k + 0x14, bytes(0x28))
        selected.clear()
        sheet_now[0] = sheet
        arm.mem_write(0x023FF000, pack('<II', part, motion))
        call(LOADER, WORK, sheet, kind, color)
        expected = []
        for k in range(5):
            base = MODELS + STRIDE * k
            if not (model := word(base + 0x14)):
                expected += [0] * 16
                continue
            clip_files = [files[h] if (h := word(base + 0x1C + 4 * i)) else 0 for i in range(4)]
            extra_files = [files[h] if (h := word(base + 0x2C + 4 * i)) else 0 for i in range(4)]
            poses = [selected.get(CLIP_SLOTS + STRIDE * k + SLOT * i, 0) for i in range(4)]
            extra = [selected.get(EXTRA_SLOTS + STRIDE * k + SLOT * i) for i in range(4)]
            for i in range(4):
                assert extra[i] in ((0,) if extra_files[i] and k > 0 else (None,)), (k, i, extra, extra_files)
            expected += [1, files[model], files[word(base + 0x18)], *clip_files, *poses, *extra_files, int(k > 0)]
        native.teamModelsLoad(kind, color, part, motion, record_fn, part_fn, out)
        assert list(out) == expected, (sheet, kind, color, part, motion, list(out), expected)
        loads += 1
        parts += any(expected[16 * k] for k in range(1, 5))
        buffers.clear()
    for handle in hooks:
        arm.hook_del(handle)
    arm.ctl_flush_tb()
    print(f"Matched {loads:,} loads of the model viewer, {parts:,} of them with a custom part, across "
          f"{len(species[0])} Spectrobes and {len(species[1])} Krawl numbers in all 16 motions")
