"""Ultimate camera and light rigs, whole sequences of both, motion blur weights, preview digits and signal icon."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from joint_reference import table_values
from scene_reference import hooks, read
from script_reference import CTX

VIEW, RECORDS = CTX+16, CTX+0x294C
STATE, OBJECT, RESULT, MATERIAL, MODEL = (0x02300000+0x1000*i for i in range(5))
JOINTS = [b'root', b'a_CameraCon1', b'a_c1', *(b'a_Light%d' % i for i in range(5)), b'a_Light']
MATERIALS = [b'lambert1', *(b'a_LightColor%d' % i for i in range(5))]


def compare_ultimate_view(arm, call, native):
    rng = Random(0x96DD4)
    native.ultimateCapture.restype = native.ultimateSignal.restype = c.c_uint32
    names = []

    def service(fn, a, b):
        if fn == 0x2F518:  # find a name in the model's joint or material list
            name = bytes(arm.mem_read(b, 16)).rstrip(b'\0')
            return names.index(name) if name in names else 0xffffffff

    handles = hooks(arm, (0x2F518,), service)
    arm.mem_write(STATE+4, pack('<I', OBJECT))
    arm.mem_write(OBJECT+4, pack('<I', MODEL))
    arm.mem_write(OBJECT+0x2C, pack('<I', VIEW))
    arm.mem_write(MODEL+8, pack('<I', 0x80))
    for case in range(600):
        lights = case % 2
        joints, materials = JOINTS[:], MATERIALS[:]
        rng.shuffle(joints), rng.shuffle(materials)
        joints = joints[:rng.randrange(1, len(joints)+1)]
        scale = rng.choice((4096, 8192, 200000))
        values = [[rng.randrange(-scale, scale+1) for _ in range(12)] for _ in joints]
        colors = [rng.getrandbits(32) for _ in materials]

        # Run the scene entry calls first. They leave the rig callbacks on
        # the render objects of the two rig models.
        arm.mem_write(CTX, bytes(0x400))
        arm.mem_write(RECORDS, bytes(24*276))
        arm.mem_write(RECORDS+276*3, pack('<I', 0x170000))
        arm.mem_write(RECORDS+276*5, pack('<I', 0x180000))
        arm.mem_write(RECORDS+276*7, pack('<I', 0x20000))

        for entry, argument in ((0x95E48, VIEW), (0x95DF4, VIEW), (0x96D78, CTX), (0x96B70, CTX)):
            call(0x02000000+entry, argument)
        camera, light = RECORDS+276*3+8+164, RECORDS+276*5+8+164
        assert read(arm, camera+0x20) == 0x02096DD4 and read(arm, camera+0x2C) == VIEW
        assert read(arm, light+0x28) == 0x02096BBC and read(arm, light+0x2C) == VIEW
        arm.mem_write(STATE+8, bytes(0x100))
        arm.mem_write(STATE+0xB0, pack('<II', MATERIAL, RESULT))
        stopped = len(joints)
        if lights:
            call(read(arm, light+0x28), STATE)
            draw_joint, draw_material = read(arm, STATE+0x24), read(arm, STATE+0x1C)
            assert (draw_joint, draw_material) == (0x02096C94, 0x02096BE4)
            names = materials
            for i, color in enumerate(colors):
                arm.mem_write(MATERIAL+4, pack('<I', color))
                arm.mem_write(STATE+8, pack('<I', 8))
                arm.mem_write(STATE+0xAD, bytes([i]))
                call(draw_material, STATE)
        names = joints
        for i, values_ in enumerate(values):
            arm.mem_write(RESULT+0x28, pack('<12i', *values_))
            arm.mem_write(STATE+8, pack('<I', 16))
            arm.mem_write(STATE+0xAE, bytes([i]))
            if lights:
                call(draw_joint, STATE)
                continue
            arm.mem_write(STATE+0x24, pack('<I', 0x02096DD4))
            call(0x02096DD4, STATE)
            if not read(arm, STATE+0x24):
                stopped = i
                break
        call(0x02017E0C, VIEW)
        expected = view_state(arm)
        out = (c.c_int32*34)()
        flat = [n for row in values for n in row]
        result = native.ultimateView(
            (c.c_char_p*len(joints))(*joints), (c.c_int32*len(flat))(*flat), len(joints),
            (c.c_char_p*len(materials))(*materials), (c.c_uint32*len(colors))(*colors),
            len(materials), bool(lights), out)
        assert result == stopped and out[:] == expected, (case, result, stopped, out[:], expected)
        call(0x02096B3C, CTX)
        assert read(arm, RECORDS+276*7+8+12, 'H') == 128
    for hook in handles:
        arm.hook_del(hook)

    compare_screen(arm, call, native)
    print("Matched 600 Ultimate camera and light rig passes, 324 preview digit sets and blur weights")


def compare_screen(arm, call, native):
    level = 0
    descriptor, tilemap, sprite = 0x02305000, 0x02306000, 0x02307000

    def service(fn, a, b):
        return level if fn == 0x4CA74 else None

    handles = hooks(arm, (0x4CA74, 0x3A024, 0x3C060, 0x3BED0, 0x972EC, 0x96B3C,
                          0x970D8, 0x96F0C, 0x96728), service)
    arm.mem_write(CTX+4, bytes(4))
    arm.mem_write(CTX+0x73F4, pack('<I', 1))
    arm.mem_write(0x02089CF0+0x200, pack('<I', tilemap))
    arm.mem_write(0x020896B0+8, pack('<I', CTX))
    arm.mem_write(0x020844E8, bytes(4))
    for case in range(324):
        first, second, sequence = case % 17, case*7 % 17, case % 18
        arm.mem_write(tilemap, bytes(2048))
        arm.mem_write(CTX+0x6EDC, pack('<II', first, second))
        arm.mem_write(CTX+0x6EB4, pack('<I', sequence))
        call(0x0209631C, CTX)
        out = (c.c_uint16*1024)()
        native.ultimateDigits(out, first, second, sequence)
        assert bytes(out) == bytes(arm.mem_read(tilemap, 2048)), case
        call(0x0209922C)
        assert native.ultimateCapture(first, second) == read(arm, 0x04000064), case
    for before in range(4):
        for after in range(4):
            level = before
            call(0x020994A8, 0, sprite)
            arm.mem_write(sprite+8, bytes(4))
            level = after
            call(0x02099468, 0, sprite)
            assert native.ultimateSignal(before, after) == read(arm, sprite+8), (before, after)
    for hook in handles:
        arm.hook_del(hook)


def view_state(arm):
    """The camera, lights, light commands and projection that the original left behind."""
    directions = [n for i in range(4) for n in unpack('<3h', arm.mem_read(VIEW+200+8*i, 6))]
    return [*unpack('<9i', arm.mem_read(VIEW+0x74, 36)), *directions,
            *unpack('<4i', arm.mem_read(0x0208CFF0, 16)), *unpack('<4i', arm.mem_read(0x0208D018, 16)),
            *unpack('<5i', arm.mem_read(VIEW+0x40, 20))]


def compare_director(arm, call, native, rom, sequences=range(18)):
    """Draw the two rig models of every sequence on every update."""
    main = bytes(rom.loadArm9().sections[0].data)
    overlay = bytes(rom.loadArm9Overlays()[9].data)
    archive = bytes(rom.getFileByName('PackData/_out.pck'))
    offsets = main[0x69584:0x69584+3156*4]
    files, limit, memory = 0x08000000, 6000, 0x400000
    arm.mem_map(files, memory)
    buffer = (c.c_uint8*0x200000)()

    def resource(index):
        start, end = unpack_from('<2I', offsets, 4*(index & 0x7FFFFFFF))
        data = archive[start:end]
        if data[:1] == b'\x10':
            length = native.unpackAnimation(data, len(data), buffer, len(buffer))
            data = bytes(buffer)[:length]
        return data, unpack_from('<I', data, 16)[0]

    def first(data, block):
        return block+table_values(data[block:], 8)[0]

    handles = hooks(arm, (0x2E844,), lambda fn, a, b: None)  # meshes of the rigs
    for pointer in (0x0208D1D4, 0x0208FED8, 0x0208FEDC):
        arm.mem_write(pointer, bytes(4))
    updates = colored = 0
    for sequence in sequences:
        out = (c.c_int32*(37*limit))()
        count = native.ultimateShots(overlay, len(overlay), sequence, offsets, archive, len(archive), limit, out)
        assert 0 < count < limit, (sequence, count)
        arm.mem_write(CTX, bytes(0x400))
        arm.mem_write(RECORDS, bytes(24*276))
        arm.mem_write(0x0208CF70, bytes(0x100))
        for entry in (0x95E48, 0x95DF4):
            call(0x02000000+entry, VIEW)
        address, models, animations = files, {}, {}

        def place(data):
            nonlocal address
            arm.mem_write(address, data)
            address += len(data)+63 & ~63
            return address-(len(data)+63 & ~63)

        row = read(arm, 0x02099C38+4*sequence)
        while read(arm, row) != 0xFFFFFFFF:
            rig = read(arm, row)
            if rig in (0x170000, 0x180000):
                data, block = resource(read(arm, row+8))
                record = RECORDS+276*(3 if rig == 0x170000 else 5)
                arm.mem_write(record, pack('<I', rig))
                models[rig] = record+8+164, place(data)+first(data, block)
                call(0x0202B234, *models[rig])
            row += 16
        assert len(models) == 2
        call(0x02096D78, CTX)
        call(0x02096B70, CTX)
        cursor = read(arm, 0x02099C80+4*sequence)
        while read(arm, cursor) < 0xFFFFFFFE:
            if read(arm, cursor) == 0xFFFFFFFD:
                cursor += 4
                continue
            rig, channel, clip = (read(arm, cursor+4*i) for i in (1, 2, 3))
            if rig in models:
                assert (rig, channel) not in animations  # every rig keeps one clip per channel
                data, block = resource(clip)
                target = 0x02310000+0x400*len(animations)
                arm.mem_write(target, bytes(0x400))
                call(0x0202B294, target, place(data)+first(data, block), models[rig][1], 0)
                call(0x0202B064, models[rig][0], target)
                animations[rig, channel] = target
            cursor += 20
        colored += (0x180000, 1) in animations
        for update in range(count):
            row = out[37*update:37*update+37]
            for key, time in zip(((0x170000, 0), (0x180000, 0), (0x180000, 1)), row[34:]):
                if key in animations:
                    arm.mem_write(animations[key], pack('<i', time))
            for model, _ in models.values():
                call(0x0202E1FC, model)
            call(0x02017E0C, VIEW)
            expected = view_state(arm)
            assert row[:34] == expected, (sequence, update, row, expected)
        updates += count
    for hook in handles:
        arm.hook_del(hook)
    arm.mem_unmap(files, memory)
    print(f'Matched the camera and lights on {updates:,} updates of {len(sequences)} Ultimate sequences, '
          f'{colored} with animated light colors')
