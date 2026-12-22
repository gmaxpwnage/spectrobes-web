"""The shared scene camera: projection types, debug controls and every scene that sets one up."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP

VIEW, PROJECTION, BUTTONS, TRIG = 0x0208CFBC, 0x0208CF78, 0x02084540, 0x0206F47C
RECORD, SIZE = 0x02100030, 0x68
DEFAULTS, APPLY, LIGHTS, ORBIT = 0x02019590, 0x02019568, 0x02017E0C, 0x02018D98


def compare_scene_cameras(arm, call, native, rom):
    native.sceneCameraApply.restype = native.sceneCameraSetup.restype = c.c_bool
    trig = bytes(arm.mem_read(TRIG, 16384))
    rng = Random(0x75CC0)
    saved = bytes(arm.mem_read(BUTTONS, 2))
    count = 0
    while count < 4000:
        kind = count % 8
        vectors = [rng.randrange(-60000, 60000) for _ in range(6)]+[rng.randrange(-900, 900), 4096, rng.randrange(-900, 900)]
        record = pack('<IH3hi6i7i9i', kind, 0, rng.randrange(-16128, 16129), rng.randrange(-32768, 32768),
                      rng.choice((0, rng.randrange(-3000, 3000))), rng.randrange(4096, 614401),
                      rng.randint(1000, 3000), 3547, rng.randint(3000, 8192), rng.randint(300, 8192),
                      rng.randint(10000, 8388608), rng.choice((2048, 5120, 9830)),
                      rng.randint(5000, 50000), rng.randint(-40000, -3000), rng.randint(-50000, -3000),
                      rng.randint(5000, 60000), rng.randint(300, 8192), rng.randint(10000, 8388608),
                      rng.choice((2048, 5120, 9830)), *vectors)
        assert len(record) == SIZE
        held = rng.getrandbits(10)
        mine, out = (c.c_uint8*SIZE).from_buffer_copy(record), (c.c_int32*28)()
        if not native.sceneCameraApply(mine, trig, held, out):
            continue  # the native builder also inverts the matrices and rejects singular ones
        arm.mem_write(RECORD, record)
        arm.mem_write(BUTTONS, pack('<H', held))
        call(APPLY, RECORD-0x30)
        assert bytes(mine) == bytes(arm.mem_read(RECORD, SIZE)), (kind, held)
        expected = [*unpack('<12i', arm.mem_read(VIEW, 48)), *unpack('<16i', arm.mem_read(PROJECTION, 64))]
        assert out[:] == expected, (kind, out[:], expected)
        count += 1
    arm.mem_write(BUTTONS, saved)
    scenes = compare_setups(native, rom, trig)
    print(f'Matched {count:,} scene camera projections of 8 types and the starting camera of {scenes} scenes')


def branch_target(word, pc):
    if word >> 24 == 0xEB:
        return pc+8+4*((word & 0xFFFFFF)-((word & 0x800000) << 1))


def compare_setups(native, rom, trig):
    """Find every function that takes the default camera and compare the one it leaves."""
    main, scenes = rom.loadArm9().sections[0], 0
    stop, context = 0x023F0000, 0x02200000
    for number, overlay in rom.loadArm9Overlays().items():
        image = bytes(overlay.data)
        sites = [at for at in range(0, len(image)-3, 4)
                 if branch_target(unpack_from('<I', image, at)[0], overlay.ramAddress+at) == DEFAULTS]
        for site in sites:
            start = site
            while unpack_from('<I', image, start)[0] & 0xFFFF4000 != 0xE92D4000:  # push with lr
                start -= 4
            start += overlay.ramAddress
            if number == 4:
                continue  # battles replace the defaults with their own orbit
            arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
            arm.mem_map(0, 0x100000)  # unset scene pointers
            arm.mem_map(0x02000000, 0x400000)
            arm.mem_map(0x04000000, 0x10000)
            arm.mem_write(main.ramAddress, bytes(main.data))
            arm.mem_write(overlay.ramAddress, image)
            found = []

            def step(uc, pc, size, user):
                if pc == stop:
                    uc.emu_stop()
                target = branch_target(unpack('<I', uc.mem_read(pc, 4))[0], pc)
                if target == DEFAULTS:
                    found.append(uc.reg_read(UC_ARM_REG_R0)+0x30)
                elif found and target in (APPLY, LIGHTS):
                    uc.emu_stop()
                elif target not in (None, ORBIT):  # loading, sprites and sound
                    uc.reg_write(UC_ARM_REG_R0, 0)
                    uc.reg_write(UC_ARM_REG_PC, pc+4)

            arm.hook_add(UC_HOOK_CODE, step)
            for register, value in ((UC_ARM_REG_R0, context), (UC_ARM_REG_R1, 0x02270000),
                                    (UC_ARM_REG_SP, 0x023E0000), (UC_ARM_REG_LR, stop)):
                arm.reg_write(register, value)
            arm.emu_start(start, stop, count=2000000)
            assert len(found) == 1, (number, hex(start))
            mine = (c.c_uint8*SIZE)()
            assert native.sceneCameraSetup(number, start, trig, mine), (number, hex(start))
            expected = bytes(arm.mem_read(found[0], SIZE))
            # Bytes 4 and 5 are padding.
            assert bytes(mine)[:4]+bytes(mine)[6:] == expected[:4]+expected[6:], \
                (number, hex(start), unpack('<IH3h23i', bytes(mine)), unpack('<IH3h23i', expected))
            scenes += 1
    return scenes+compare_own_setups(native, rom, trig)


# Functions that store a camera themselves. The defaults come from elsewhere or
# are never used, so the record starts out with them.
OWN_SETUPS = {5: (0x020971A4, 0x020A727C, 0x020AA238),
              6: (0x0209F3C8, 0x020A5238, 0x020AB0E8, 0x020AF380, 0x020B4F74, 0x020B8D88,
                  0x020BEB50, 0x020C236C, 0x020CA370),
              8: (0x02096808, 0x020AAD88, 0x020ACF14),
              11: (0x0209BA98,)}
# Where the record is, for functions that return without applying it.
KNOWN_RECORDS = {0x020971A4: 0x2508, 0x02096808: 0x11A6C, 0x020AAD88: 0x11A6C, 0x020ACF14: 0x11A6C}
BUILD_SLABS = 0x0209C57C  # called after the excavation camera is complete


def compare_own_setups(native, rom, trig):
    main, scenes = rom.loadArm9().sections[0], 0
    context = 0x02200000
    defaults = pack('<IH3hi6i7i9i', 0, 0, 8960, 0, 0, 8192, 2048, 3547, 5461, 409, 1 << 22, 4096,
                    12288, -12288, -16384, 16384, 409, 1 << 22, 4096, *[0]*7, 4096, 0)
    for number, entries in OWN_SETUPS.items():
        overlay = rom.loadArm9Overlays()[number]
        for start in entries:
            record = context+KNOWN_RECORDS[start] if start in KNOWN_RECORDS else None
            for fill in (False, True):  # the first run only finds the record
                arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
                arm.mem_map(0, 0x100000)
                arm.mem_map(0x02000000, 0x400000)
                arm.mem_map(0x04000000, 0x10000)
                arm.mem_write(main.ramAddress, bytes(main.data))
                arm.mem_write(overlay.ramAddress, bytes(overlay.data))
                if fill:
                    arm.mem_write(record, defaults)
                reached = []

                def step(uc, pc, size, user):
                    target = branch_target(unpack('<I', uc.mem_read(pc, 4))[0], pc)
                    if target in (APPLY, BUILD_SLABS):
                        reached.append(uc.reg_read(UC_ARM_REG_R0)+0x30)
                        uc.emu_stop()
                    elif target is not None:
                        uc.reg_write(UC_ARM_REG_R0, context if start == 0x020971A4 else 0)
                        uc.reg_write(UC_ARM_REG_PC, pc+4)

                arm.hook_add(UC_HOOK_CODE, step)
                for register, value in ((UC_ARM_REG_R0, context), (UC_ARM_REG_R1, 0x02270000),
                                        (UC_ARM_REG_SP, 0x023E0000)):
                    arm.reg_write(register, value)
                arm.reg_write(UC_ARM_REG_LR, 0x023F0000)
                arm.emu_start(start, 0x023F0000, count=2000000)
                assert reached or number == 8, (number, hex(start))
                record = record or reached[0]
            mine, expected = (c.c_uint8*SIZE)(), bytes(arm.mem_read(record, SIZE))
            assert native.sceneCameraSetup(number, start, trig, mine), (number, hex(start))
            # The excavation's lens is never set, and its type does not use it.
            assert bytes(mine)[:4]+bytes(mine)[6:] == expected[:4]+expected[6:], \
                (number, hex(start), unpack('<IH3h23i', bytes(mine)), unpack('<IH3h23i', expected))
            scenes += 1
    return scenes


def compare_page_scroll(arm, call, native):
    """Camera movement between pages of the lab and mobile lists."""
    context, view, loading = 0x02200000, 0x02210000, 0x020E0ADC
    rng, count, events = Random(6), 0, [0]*4
    for enter, turn, table, phase, busy, refresh, models in (
            (0x020AE1A0, 0x020AE288, 0x020D9BBC, 0x13BC, 0x13BF, (0x020AE7EC, 0x020AFCA0), 0x020AFEEC),
            (0x020B3E0C, 0x020B3EF4, 0x020D9FA0, 0x13B8, 0x13BB, (0x020B43E0, 0x020B5898), 0x020B5AE4)):
        handlers = unpack('<4I', arm.mem_read(table, 16))
        called = []

        def stub(uc, pc, size, user):
            called.append(pc)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (*handlers, *refresh, models, APPLY)]
        arm.mem_write(context, bytes(0x2000))
        arm.mem_write(context+0x13AC, pack('<I', view))
        for slot in range(5):
            for at in (0x13C, 0x92C):
                arm.mem_write(context+at+400*slot, pack('<I', 0x02220000+256*slot))
        for case in range(3000):
            first = case % 4 == 0
            direction = rng.choice((1, -1, 1, -1, 0))
            edge = rng.choice((-262144, -98304, -36864, 4096))
            eye = edge+rng.choice((0, 1, -1, 4915, -4915, 4914, 4916, -4914, -4916, 9830, -9830, 9831, rng.randrange(-30000, 30000)))
            target, resting, busy_loading = eye+rng.choice((46080, 0)), rng.randrange(2), rng.random() < 0.4
            arm.mem_write(view, bytes(0x200))
            arm.mem_write(view+60+0x44, pack('<2i', resting, eye))
            arm.mem_write(view+60+0x54, pack('<i', target))
            arm.mem_write(view+0x152, pack('<h', direction))
            arm.mem_write(view+0x158, pack('<I', 64 if direction > 0 else 0))
            arm.mem_write(context+phase, b'\x09')
            arm.mem_write(context+busy, b'\x01')
            arm.mem_write(loading, pack('<I', busy_loading))
            called.clear()
            call(enter if first else turn, context)
            state = (c.c_int*3)(eye, target, resting)
            event = native.scrollPage(state, first, direction > 0 if first else direction, busy_loading)
            actual_eye, = unpack('<i', arm.mem_read(view+60+0x48, 4))
            actual_target, = unpack('<i', arm.mem_read(view+60+0x54, 4))
            flag, = unpack('<i', arm.mem_read(view+60+0x44, 4))
            assert list(state) == [actual_eye, actual_target, flag], (case, first, direction, eye, list(state))
            arrived = arm.mem_read(context+phase, 1)[0] != 9
            assert arrived == (event == 3) and (called.count(models) == 5) == (event == 2), (case, event)
            assert (arm.mem_read(context+busy, 1)[0] == 0) == (event in (1, 2)), (case, event)
            events[event] += 1
            count += 1
        for hook in hooks:
            arm.hook_del(hook)
    assert min(events) > 100, events
    print(f'Matched {count:,} camera steps between list pages, {events[2]:,} page changes')


def compare_moving_cameras(arm, call, native):
    """The title background and the eight cameras of the staff roll."""
    context, view, rng, count = 0x02200000, 0x02210000, Random(8), 0
    record, shots = view+0x3C, context+0x1814
    applied = []

    def apply(uc, pc, size, user):
        applied.append(bytes(uc.mem_read(record, SIZE)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, apply, begin=APPLY, end=APPLY)
    modes = unpack('<8I', arm.mem_read(0x020DAF90, 32))
    sin_cos = bytes(arm.mem_read(0x0206F47C, 16384))
    start = pack('<IH3hi6i7i9i', 1, 0, 100, 200, 300, 8192, *range(1, 23))
    reach = lambda: rng.choice((0, 1, -1, 4096, -4096, rng.randrange(-900000, 900000)))
    for case in range(4000):
        mode, close = case % 8, rng.randrange(2)
        yaw, pitch, turn = (rng.choice((0, 16384, 32768, 49152, 15, 16, rng.randrange(65536))) for _ in range(3))
        values = [yaw, *(reach() for _ in range(16)), close, *(reach() for _ in range(3)), pitch, turn]
        arm.mem_write(context+0x1858, pack('<I', view))
        arm.mem_write(view+0x14C, pack('<I', rng.getrandbits(32) & ~1 | close))
        arm.mem_write(record, start)
        arm.mem_write(shots, pack('<2H6i', 7, yaw, *values[1:7]))
        arm.mem_write(shots+0x1C, pack('<3i', *values[10:13]))
        arm.mem_write(shots+0x28, pack('<4i', values[16], *values[13:16]))
        arm.mem_write(shots+0x38, pack('<3i', *values[7:10]))
        arm.mem_write(context+0x1A4, pack('<3i4x2H', *values[18:21], pitch, turn))
        applied.clear()
        call(modes[mode], context)
        state, mine = (c.c_int*23)(*values), c.create_string_buffer(start, SIZE)
        native.placeStaffCamera(mode, state, sin_cos, mine)
        assert applied == [mine.raw], (mode, close, values, unpack('<IH3h23i', applied[0]), unpack('<IH3h23i', mine.raw))
        assert arm.mem_read(shots+2, 2) == pack('<H', state[0])
        assert arm.mem_read(shots+4, 24) == pack('<6i', *state[1:7]), (mode, close)
        assert arm.mem_read(shots+0x38, 12) == pack('<3i', *state[7:10]), (mode, close)
        up = unpack('<3i', arm.mem_read(record+0x5C, 12))
        assert up == ((0, 4096, 0) if mode == 5 else unpack_from('<3i', start, 0x5C))
        count += 1
    for case in range(2000):
        x, y = (rng.choice((0.0, 0.5, 7.5, 15.0, 11.0, rng.uniform(-40, 40))) for _ in range(2))
        arm.mem_write(context+0x30, start)
        arm.mem_write(context+0x178, pack('<2f', x, y))
        record = context+0x30
        applied.clear()
        call(0x02096CD4, context)
        mine = c.create_string_buffer(start, SIZE)
        native.placeBackground(c.c_float(x), c.c_float(y), mine)
        assert applied == [mine.raw], (x, y, unpack('<IH3h23i', applied[0]), unpack('<IH3h23i', mine.raw))
    arm.hook_del(hook)
    print(f'Matched {count:,} staff roll cameras in 8 modes and 2,000 background positions')


def compare_viewer_camera(arm, call, native):
    """Buttons that pan and zoom the first Spectrobe viewer in overlay 8."""
    context, record, rng = 0x02200000, 0x02200000+0x11A6C, Random(88)
    start = pack('<IH3hi6i7i9i', 0, 0, 1, 2, 3, 8192, *range(1, 23))
    for case in range(3000):
        held = rng.choice((0, 4, 1024, 2048, 3072, 4 | 64, 4 | 128, 4 | 192, 4 | 32, 4 | 16, 4 | 48, rng.randrange(4096)))
        place = [rng.randrange(-900000, 900000) for _ in range(6)]
        data = start[:0x44]+pack('<6i', *place)+start[0x5C:]
        arm.mem_write(record, data)
        arm.mem_write(0x02089B70, pack('<8H', *(held if i == 5 else rng.randrange(65536) for i in range(8))))
        call(0x020AAC6C, context)
        mine = c.create_string_buffer(data, SIZE)
        native.steerViewer(held, mine)
        expected = bytes(arm.mem_read(record, SIZE))
        assert mine.raw == expected, (held, unpack('<IH3h23i', expected), unpack('<IH3h23i', mine.raw))
    print('Matched 3,000 viewer camera steps')
