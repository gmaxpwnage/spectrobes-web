"""Replay overlay 4 action programs with a deterministic model clock."""
import ctypes as c
from struct import pack, unpack_from
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from scene_reference import FIELD, hooks, read

CTX = 0x02110000
BASE = 0x020957E0


def compare_programs(arm, call, native):
    from scene_reference import SAVE
    atan = bytes(arm.mem_read(0x02075D80, 512))
    guard = 0x020E9EDC
    programs = [(definition, entry) for definition, entries in unit_definitions(bytes(arm.mem_read(BASE, CTX-BASE)))
                for entry in entries if entry]
    assert len(programs) == 1659
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(SAVE+3268, pack("<I", FIELD))
    arm.mem_write(FIELD, bytes(6*1132))

    # Exercise counted branches, a tagged frame and polling in the same burst.
    start = CTX+4096
    words = [0x0209D8FC, 3, 0x0209D794, 0xFFFFFFFE, 0x0209D774, 87,
             0x0209D7FC, 7, 0x0209D828, 2, 0x0209D7B4, 1,
             0x0209DC40, -4 & 0xffffffff, 0x0209DC64, 7, 0x0209DC8C, 3,
             0x0209DA6C, 0, 0x0209DC00, 0x10001, 0x0209DAA8, 4,
             0x0209DAF0, 7*4096, 0x80000002, 0xABCD, 0x0209D8C8, start+8,
             0x0209D91C, 0x020C6960]
    arm.mem_write(start, pack(f"<{len(words)}I", *words))
    programs.append((guard, start))
    image = bytes(arm.mem_read(BASE, start+4*len(words)-BASE))
    actor, clips = FIELD+8192, FIELD+9216
    tracks = [FIELD+684+i*28 for i in range(4)]
    arm.mem_write(CTX, pack("<II", 1, FIELD))

    def service(pc, first, second):
        if pc == 0x19BC0:
            arm.mem_write(read(arm, second+8), bytes(4))
            arm.mem_write(second+12, bytes(4))
        elif pc == 0x2752C:
            events[:2] = [first, arm.reg_read(UC_ARM_REG_R2)]
        elif pc == 0x2751C:
            events[3] = (events[3]*31*31 + first*31 + second) & 0xffffffff
        else:
            events[2] = second
            return actor

    handles = hooks(arm, (0x19BC0, 0x2752C, 0x2751C, 0x9F8B0), service)
    frames, stride, count = 160, 52, 0
    for definition, entry in programs:
        events = [0, 0, 0, 0]
        result = (c.c_uint32 * (stride * frames))()
        native.replayUnit(image, len(image), definition, entry, frames, result, sine, atan)
        arm.mem_write(FIELD, bytes(1132))
        arm.mem_write(actor, bytes(64))
        for offset, value in ((8, definition), (24, entry), (84, 1), (100, 1), (122, 8), (140, 987),
                              (180, 4096), (292, 3584), (300, clips), (816, actor)):
            arm.mem_write(FIELD+offset, pack("<I", value))
        for i, track in enumerate(tracks):
            if i != 2:
                arm.mem_write(track+8, pack("<I", FIELD+40+i*4))

        for tick in range(frames):
            actual = result[tick*stride:(tick+1)*stride]
            assert not actual[0], (hex(entry), tick, actual[0], hex(actual[1]))
            for track in tracks:
                ptr = read(arm, track+8)
                if ptr and read(arm, track+16) & 1:
                    frame = read(arm, ptr)+4096
                    arm.mem_write(ptr, pack("<I", frame))
                    if frame >= 40*4096:
                        arm.mem_write(track+12, pack("<I", 2))
            call(0x0209AA80, CTX)

            def field(offset, fmt="I"):
                return read(arm, FIELD+offset, fmt)

            expected = [0, field(24), field(16), field(20)]
            expected.extend(field(j, "H") for j in (120, 116, 84, 108, 112, 122))
            expected.extend([field(32), field(140), field(836, "H"), field(838, "H"),
                             int(bool(field(816))), read(arm, actor+46, "B") >> 1,
                             field(828, "H"), field(830, "H"), field(832, "H"), *events[:3],
                             field(180), field(106, "H"), field(824, "H"), 2 if read(arm, definition+100) == 0x0209E548 else 1,
                             field(144), field(148), field(110, "H"), field(87, "B"),
                             field(204), field(284), field(288), field(280), field(132), field(156),
                             field(172), field(216), field(164), events[3]])
            for i, track in enumerate(tracks):
                expected.extend([field(40+i*4), read(arm, track+24), read(arm, track+16)])
            assert actual == expected, (hex(entry), tick, [(i, hex(a), hex(b))
                                        for i, (a, b) in enumerate(zip(actual, expected)) if a != b])
            count += 1
            if not actual[6]:
                break
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {count:,} unit script frames across {len(programs)} programs")


def actor_definitions(image):
    # The 152-byte records are interleaved with other tables. Identify them
    # from the target predicate and validate every non-null action pointer.
    checks = {0x020A0F28, 0x020A1850, 0x020A1878, 0x020A18A0, 0x020A18B4, 0x020A18DC}
    for offset in range(0x020E0000-BASE, len(image)-151, 4):
        if unpack_from("<I", image, offset+4)[0] not in checks:
            continue
        record = unpack_from("<38I", image, offset)
        if not all(0x020957E0 <= addr < 0x020C0000 for addr in record[:5]):
            continue
        entries = record[30:]
        if entries[0] and all(not p or 0x020C0000 <= p < 0x020E7344 for p in entries):
            yield BASE+offset, entries


def compare_actor_programs(arm, call, native):
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    tracks = [FIELD+632+i*28 for i in range(4)]
    arm.mem_write(CTX, pack("<III", 1, FIELD, FIELD+4096))

    def service(pc, first, second):
        nonlocal trace
        if pc == 0x19BC0:
            arm.mem_write(read(arm, second+8), bytes(4))
            arm.mem_write(second+12, bytes(4))
        elif pc == 0x2752C:
            sound[:] = [first, arm.reg_read(UC_ARM_REG_R2)]
        elif pc == 0x2751C:
            trace = (trace*31*31 + first*31 + second) & 0xffffffff
        elif pc == 0xA0558:
            sp = arm.reg_read(UC_ARM_REG_SP)
            for value in (read(arm, sp+16), read(arm, sp+12), second, arm.reg_read(UC_ARM_REG_R2),
                          arm.reg_read(UC_ARM_REG_R3), read(arm, sp), read(arm, sp+4)):
                trace = (trace*31+value) & 0xffffffff

    handles = hooks(arm, (0x19BC0, 0x2752C, 0x2751C, 0xA0558, 0x9EFE4), service)
    frames, stride, header = 64, 23, 39
    result = (c.c_uint32 * (header + stride * frames))()
    programs = set()
    count = 0
    definitions = list(actor_definitions(image))
    for definition, entries in definitions:
        arm.mem_write(FIELD, bytes(788))
        arm.mem_write(0x023FF000, pack("<iiiI", 51, -25, 12, definition))
        call(0x020A0840, CTX, FIELD, 1, -69 & 0xffffffff)
        initial = bytes(arm.mem_read(FIELD, 788))

        def field(offset, fmt="I"):
            return unpack_from("<"+fmt, initial, offset)[0] & 0xffffffff

        expected = [0, field(8), field(4), field(44, "H"), field(46, "B"), field(48, "H"),
                    field(52, "h"), field(56, "H"), field(62, "H"), field(64, "H"), field(66, "H")]
        expected.extend(field(j) for j in (72, 80, 92, 104, 108, 244, 132, 136, 140, 204, 216, 220, 224, 228))
        expected.extend([field(232, "h"), field(234, "H"), field(236), read(arm, definition+34, "H"),
                         read(arm, definition+96, "H"), read(arm, definition+98, "H"), field(248),
                         int(bool(entries[7]))])
        expected.extend(field(j) for j in (160, 168, 176, 184, 192, 200))
        native.replayActor(image, len(image), definition, 0, 0, result)
        assert result[:header] == expected, (hex(definition), result[:header], expected)
        for action, entry in enumerate(entries):
            if not entry or entry in programs:
                continue
            programs.add(entry)
            sound, trace = [0, 0], 0
            native.replayActor(image, len(image), definition, action, frames, result)
            arm.mem_write(FIELD, initial)
            arm.mem_write(FIELD+46, bytes(1))
            arm.mem_write(FIELD+66, pack("<H", 256+action))
            for i, track in enumerate(tracks):
                arm.mem_write(track+8, pack("<I", FIELD+16+4*(i+1)))
            for tick in range(frames):
                index = header + stride*tick
                actual = result[index:index+stride]
                assert not actual[0], (hex(entry), tick, actual[0], hex(actual[1]), hex(read(arm, actual[1])))
                for i, track in enumerate(tracks):
                    if read(arm, track+16) & 1:
                        ptr = FIELD+20+i*4
                        frame = read(arm, ptr)+4096
                        arm.mem_write(ptr, pack("<I", frame))
                        if frame >= 48*4096:
                            arm.mem_write(track+12, pack("<I", 2))
                call(0x0209FCB0, CTX)
                arm.mem_write(FIELD+66, bytes(2))
                state = arm.mem_read(FIELD, 788)

                def value(j, fmt="I"):
                    return unpack_from("<"+fmt, state, j)[0]

                wanted = [0, value(8), value(4), value(44, "H"), value(68, "H"), value(64, "H"),
                          value(16), value(46, "B") >> 1, *sound, trace]
                for i in range(4):
                    wanted.extend([value(20+i*4), value(656+i*28), value(648+i*28)])
                assert actual == wanted, (hex(entry), tick, [(i, hex(a), hex(b))
                                          for i, (a, b) in enumerate(zip(actual, wanted)) if a != b])
                count += 1
                if wanted[7] or not wanted[3]:
                    break
    for handle in handles:
        arm.hook_del(handle)
    assert len(definitions) >= 394 and len(programs) >= 621
    print(f"Matched {len(definitions)} actor definitions and {count:,} frames of {len(programs)} programs")


def compare_launches(arm, call, native):
    from random import Random
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_PC
    from scene_reference import SAVE

    rng = Random(0x9F9B0)
    commands = [0x0209DD70, 0x0209DDF4, 0x0209DE98, 0x0209DF8C, 0x0209E04C]
    actor, pool = FIELD+8192, CTX+1024
    program = CTX-64
    image = bytearray(arm.mem_read(BASE, CTX-BASE))
    raw_image = (c.c_uint8 * len(image)).from_buffer(image)
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    arm.mem_write(CTX, pack("<II32xI", 6, FIELD, pool))
    arm.mem_write(pool, pack("<II", 1, actor))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for side in (0, 1):
        arm.mem_write(SAVE+3268+888*side, pack("<I", FIELD+side*3396))

    # Keep the original gameplay constructor, skipping model resource binding.
    def skip_model(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_PC, 0x020A0840)

    handles = hooks(arm, (0x9EFE4, 0xAEE64), lambda *_: 0)
    handles.append(arm.hook_add(UC_HOOK_CODE, skip_model, begin=0x020A0688, end=0x020A0688))
    for i in range(1536):
        command = commands[i % len(commands)]
        caster, target = rng.randrange(6), rng.randrange(-1, 6)
        missing, dead = rng.randrange(-1, 6), rng.randrange(-1, 6)
        x, z, height = [rng.randint(-120000, 120000) for _ in range(3)]
        angles = [rng.randint(-0x10000000, 0x10000000) for _ in range(3)]
        for slot in range(6):
            address = FIELD+slot*1132
            arm.mem_write(address, bytes(1132))
            arm.mem_write(address+8, pack("<I", int(slot != missing)))
            arm.mem_write(address+92, pack("<H2xH2xH2xH", slot % 4, 400+slot, int(slot != dead), slot//3))
            arm.mem_write(address+120, pack("<H", 5+slot))
            arm.mem_write(address+196, pack("<6i", 31, -22, 88, x+41*slot, z-32*slot, height+slot))
            arm.mem_write(address+280, pack("<3i", *(a+131073*slot for a in angles)))
        unit = FIELD+caster*1132
        arm.mem_write(unit+60, pack("<I", FIELD+target*1132 if target >= 0 else 0))
        arm.mem_write(unit+24, pack("<I", program+4))
        arm.mem_write(actor, bytes(788))
        words = pack("<II5iII", command, 0x020FA9F8, rng.randint(-65535, 65535), rng.randint(-40, 40),
                     *(rng.randint(-65535, 65535) for _ in range(3)), i, rng.randrange(3))
        arm.mem_write(program, words)
        image[-64:-64+len(words)] = words
        call(command, CTX, unit)
        result = (c.c_int*12)(caster, target, missing, dead, x, z, height, *angles, program)
        native.replayLaunch(raw_image, len(image), sine, result)
        expected = [read(arm, unit+24), int(bool(read(arm, actor))), int(bool(read(arm, unit+816)))]
        if expected[1]:
            expected.append((read(arm, actor+748)-FIELD)//1132)
            expected.extend(read(arm, actor+j, "i") for j in (132, 136, 140, 72))
            expected.extend(read(arm, actor+j, "H") for j in (232, 54, 760))
            expected.append(read(arm, actor+784))
        assert result[:len(expected)] == expected, (i, result[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,536 attack launches, target transforms and ownership transfers")


def compare_aim(arm, call, native):
    from random import Random
    rng = Random(0x9F1A8)
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    program = CTX+256
    arm.mem_write(CTX, pack("<II", 6, FIELD))
    for i in range(3072):
        index = rng.randrange(6)
        unit = FIELD+index*1132
        side = index//3
        arm.mem_write(FIELD, bytes(6*1132))
        arc = rng.choice([0, 1, 8192, 16384, 32768, 65535, rng.randrange(65536)])
        command = [[0x0209E0CC, rng.randrange(3)], [0x0209E144, arc],
                   [0x0209E100, arc, rng.randrange(60000)]][i % 3]
        command.extend([0x0209E310, rng.randrange(22), 0x0209E3B0, rng.randint(-9000, 9000),
                        0x80000003, 12])
        code = pack(f"<{len(command)}i", *[c.c_int(v).value for v in command])
        arm.mem_write(program, code)
        angle = rng.choice([0, 65535 << 12, rng.randint(-0x10000000, 0x10000000)])
        parameter, hp = rng.randrange(4), rng.randrange(1, 9)
        data = [index, angle, parameter, hp]
        arm.mem_write(unit+8, pack("<I", 1))
        arm.mem_write(unit+24, pack("<I", program))
        arm.mem_write(unit+72, pack("<3i", 1, 2, 3))
        arm.mem_write(unit+84, pack("<H", 1))
        arm.mem_write(unit+100, pack("<H2xH6xH", hp, side, parameter))
        arm.mem_write(unit+180, pack("<I", 5000))
        arm.mem_write(unit+280, pack("<i", angle))
        for j in range(3):
            enemy = FIELD+((1-side)*3+j)*1132
            present, alive = rng.randrange(3) != 0, rng.randrange(4) != 0
            x, z = rng.randint(-90000, 90000), rng.randint(-90000, 90000)
            if i % 11 == 0:
                x, z = 0, 0
            if i % 17 == 0:
                x, z = 40960, 40960
            arm.mem_write(enemy+8, pack("<I", present))
            arm.mem_write(enemy+100, pack("<H", alive))
            arm.mem_write(enemy+180, pack("<I", 4096))
            arm.mem_write(enemy+208, pack("<3i", x, z, j+78))
            data.extend([present, alive, x, z])
        call(0x0209AA80, CTX)
        result = (c.c_int*16)(*data)
        native.replayAim(code.ljust(40, b"\0"), atan, sine, result)
        ptr = read(arm, unit+60)
        expected = [(ptr-FIELD)//1132 if ptr else -1]
        expected.extend(read(arm, unit+j, "i") for j in range(64, 84, 4))
        expected.extend([read(arm, unit+112, "H"), read(arm, unit+84, "H"), read(arm, unit+144, "i"),
                         read(arm, unit+148, "i"), read(arm, unit+24)-program])
        assert result[:11] == expected, (i, data, command, result[:11], expected)
    print("Matched 3,072 explicit and nearest target searches, range waits and recoil updates")


def unit_definitions(image):
    for offset in range(0x020E0000-BASE, len(image)-287, 4):
        if unpack_from("<I", image, offset+100)[0] not in (0x0209E458, 0x0209E548):
            continue
        entries = unpack_from("<32I", image, offset+108)
        if all(0x020C0000 <= p < 0x020E7344 for p in entries[:3]):
            yield BASE+offset, entries


def compare_roster(arm, call, native):
    from random import Random
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_PC
    from scene_reference import SAVE

    rng = Random(0x9B1E8)
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    entries = list(unit_definitions(image))
    assert len(entries) == 107
    arm.mem_write(CTX, pack("<II", 6, FIELD))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    roster = SAVE+8192

    def skip_binding(uc, pc, size, dest):
        uc.reg_write(UC_ARM_REG_PC, dest)

    handles = [arm.hook_add(UC_HOOK_CODE, skip_binding, user_data=end, begin=start, end=start)
               for start, end in [(0x0209B4A8, 0x0209B5A4), (0x0209B5B4, 0x0209B8EC)]]
    for i in range(24 * len(entries)):
        definition = entries[i % len(entries)][0]
        slot, resume = i // len(entries) % 6, i // (6 * len(entries)) % 2
        unit = FIELD+slot*1132
        kind, species, affinity = rng.randrange(1, 4), rng.randrange(1024), rng.randrange(4)
        hp, attack, maximum, defense = [rng.randrange(1000) for _ in range(4)]
        direction, x, z, height = [rng.randint(-1024, 1024) for _ in range(4)]
        arm.mem_write(unit, bytes(1132))
        arm.mem_write(SAVE+0x10A8, pack("<H", resume*2))
        arm.mem_write(roster+36, pack("<H6x6H", affinity, kind, species, hp, maximum, attack, defense))
        arm.mem_write(roster+100, pack("<3i", 1, 2, 3))
        arm.mem_write(0x023FF000, pack("<3iII", x, z, height, roster, definition))
        call(0x0209B1E8, CTX, unit, slot//3, direction & 0xffffffff)
        data = (c.c_int*49)(definition, roster, kind, species, affinity, hp, attack, maximum,
                            defense, slot, direction, x, z, height, resume)
        native.createUnit(image, len(image), scales, data)
        expected = [1]
        expected.extend(read(arm, unit+j) for j in (12, 16, 20, 24))
        expected.extend([read(arm, unit+84, "H"), read(arm, unit+86, "B")])
        expected.extend(read(arm, unit+j, "H") for j in range(88, 102, 2))
        expected.extend([read(arm, unit+102, "B"), read(arm, unit+103, "B")])
        expected.extend(read(arm, unit+j, "H") for j in (104, 106, 110, 116, 118))
        expected.extend(read(arm, unit+j, "i") for j in (132, 140, 152, 164, 168, 180, 192, 208,
                                                        212, 216, 220, 224, 228, 280, 292, 296, 820))
        expected.extend([read(arm, unit+824, "H"), read(arm, unit+826, "H")])
        expected.extend(read(arm, roster+j, "i") for j in (100, 104, 108))
        expected.extend(read(arm, unit+j, "i") for j in (236, 244, 252, 260, 268, 276))
        assert data[:] == expected, (i, [(j, a, b) for j, (a, b) in enumerate(zip(data, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {24*len(entries)} normal and resumed unit constructions across {len(entries)} definitions")


def compare_techniques(arm, call, native):
    from random import Random
    tags = [
        0x020A3BAC, 0x020A3BB4, 0x020A3BC4, 0x020A3BCC, 0x020A3D70, 0x020A3F50, 0x020A3F70,
        0x020A4048, 0x020A4068, 0x020A436C, 0x020A437C, 0x020A443C, 0x020A4510, 0x020A4558,
        0x020A467C, 0x020A46A8, 0x020A4778, 0x020A4830, 0x020A4858, 0x020A4B00, 0x020A4D1C,
        0x020A501C, 0x020A51C8, 0x020A51E4, 0x020A52A8, 0x020A52C4, 0x020A54D4, 0x020A54E4,
        0x020A559C, 0x020A55AC, 0x020A57CC, 0x020A57EC, 0x020A58E4, 0x020A5908, 0x020A5A40,
        0x020A5B0C, 0x020A5B28, 0x020A5D6C, 0x020A9D90, 0x020A9DE4, 0x020A9F00, 0x020A9FD4,
        0x020AA0E8, 0x020AA264, 0x020AA378, 0x020AA394, 0x020AA468, 0x020AA480, 0x020AA660,
        0x020AA688, 0x020AA75C, 0x020AA7A8, 0x020AA7B8, 0x020AA980, 0x020AA9A0, 0x020AA9C4,
        0x020AA9DC, 0x020AAA84, 0x020AAC8C, 0x020AAD40, 0x020AADF8, 0x020AAF74, 0x020AB098,
        0x020AB0B8, 0x020AB108, 0x020AB2E4, 0x020AB2FC,
        0x020B6D14, 0x020B70CC, 0x020B70DC, 0x020B70F4, 0x020B71E8, 0x020B71F8, 0x020B73A0,
        0x020B73C0, 0x020B73D0, 0x020B7408, 0x020B7420, 0x020B7440, 0x020B7458, 0x020B7460,
        0x020B7528, 0x020B7550, 0x020B7558, 0x020B7560, 0x020B76B8, 0x020B779C, 0x020B77C4,
        0x020B78D0, 0x020B7AD0, 0x020B7EE4, 0x020B7FDC, 0x020B83C8, 0x020B84CC, 0x020B86CC,
        0x020B86D4, 0x020B86E4, 0x020B86EC, 0x020B88E4, 0x020B8AB4, 0x020B8ADC, 0x020B8AE4,
        0x020B8AF4, 0x020B8AFC, 0x020B8CF4, 0x020B8EC4, 0x020B8FE8, 0x020B90F4, 0x020B92F4,
        0x020B98F8, 0x020B9A18, 0x020B9B10, 0x020B9EF4, 0x020B9F04, 0x020BA444, 0x020BA468,
        0x020BA470, 0x020BA480, 0x020BA488, 0x020BA6CC, 0x020BA6F0, 0x020BA7E8, 0x020BB278,
        0x020BB810, 0x020BBA1C, 0x020BBA3C, 0x020BBB60, 0x020BBB80, 0x020BBBA0, 0x020BBBC4,
        0x020BBCE8, 0x020BBD08, 0x020BBD2C, 0x020BBFE8, 0x020BC00C, 0x020BC020, 0x020BC04C,
        0x020BC054, 0x020BC05C, 0x020BC07C, 0x020BC09C, 0x020BC1B4, 0x020BC1DC, 0x020BC1FC,
        0x020BC3B4, 0x020BC674, 0x020BC788, 0x020BC810, 0x020BC8F4, 0x020BD18C, 0x020BD330,
        0x020BD338, 0x020BD340, 0x020BD7C8, 0x020BD890, 0x020BE730, 0x020BE740, 0x020BE748,
        0x020BE880, 0x020BEA80, 0x020BEAD4, 0x020BEB18, 0x020BEC68, 0x020BEC78, 0x020BEC80,
        0x020BEC88, 0x020BECF4, 0x020BF2BC, 0x020BF2D4, 0x020BF2F4, 0x020BF318, 0x020BF338,
        0x020BF388, 0x020BF388, 0x020BF4C8, 0x020BF7FC, 0x020BF81C, 0x020BF834, 0x020BF948,
        0x020BF95C, 0x020BFA98, 0x020BFAB0, 0x020BFBC4, 0x020BFBD8, 0x020BFBD8, 0x020BFE04,
        0x020BFE18, 0x020C0144, 0x020C015C, 0x020C0268, 0x020C0280, 0x020C038C, 0x020C0498,
        0x020C0730, 0x020C0748, 0x020C0B6C,
        0x020B760C, 0x020B77E4, 0x020B78F0, 0x020B7EF4, 0x020B7FEC, 0x020B83E0, 0x020B84E4,
        0x020B8820, 0x020B8900, 0x020B8C30, 0x020B8D10, 0x020B9008, 0x020B9114, 0x020B9A30,
        0x020B9B28, 0x020BA700, 0x020BA7F8, 0x020BC3D0, 0x020BC494, 0x020BCA18, 0x020BCAF0,
        0x020BCB38, 0x020BCB78, 0x020BCC4C, 0x020BCC4C, 0x020BCE34, 0x020BCE64, 0x020BCF4C,
        0x020BCF7C, 0x020BD090, 0x020BD090, 0x020BD19C, 0x020BD264, 0x020BD7E0, 0x020BE99C,
        0x020BE9BC, 0x020BEE00, 0x020BEF34, 0x020BF074, 0x020BF3E0, 0x020BFC14, 0x020BFE60,
        0x020C05A4, 0x020C0888, 0x020C0888, 0x020C09F8,
        0x020BB298, 0x020BE780, 0x020B7208,
    ]
    rng = Random(0xA5D6C)
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    arm.mem_write(CTX, pack("<II", 6, FIELD))
    definition = CTX+1024
    arm.mem_write(definition+44, pack("<i", -512))

    def service(pc, first, second):
        if pc == 0x2751C:
            events[2] = first*31 + second
        else:
            events[:2] = [first, arm.reg_read(UC_ARM_REG_R2)]

    handles = hooks(arm, (0x2751C, 0x2752C), service)
    for i in range(24):
        index = i % 6
        unit = FIELD+1132*index
        angles = [rng.randint(-0x10000000, 0x10000000) for _ in range(3)]
        for j in range(6):
            address = FIELD+j*1132
            arm.mem_write(address, bytes(1132))
            arm.mem_write(address+8, pack("<I", definition))
            arm.mem_write(address+100, pack("<HBBH", 1, j, j % 3, j//3))
            arm.mem_write(address+208, pack("<ii", 10000*j, 20000*j))
        for offset, value in [(68, angles[0]), (132, angles[1]), (280, angles[2]), (284, 7),
                              (256, 9), (248, 11), (164, -192), (172, 13), (216, 15), (204, 17),
                              (144, 19), (148, 21), (136, 23), (1108, 25), (1112, 27)]:
            arm.mem_write(unit+offset, pack("<i", value))
        initial = bytes(arm.mem_read(unit, 1132))
        for tag in tags:
            events = [0, 0, 0]
            arm.mem_write(unit, initial)
            assert call(tag, CTX, unit) == 1
            result = (c.c_int*36)(index, *angles)
            assert native.techniqueTest(tag, atan, sine, result), hex(tag)
            expected = [read(arm, unit+j, "i") for j in (132, 280, 284, 256, 248, 164, 172, 216, 204,
                                                          144, 148, 136, 156, 1108, 1112, 1124)]
            expected.insert(13, read(arm, unit+108, "H"))
            target = read(arm, unit+60)
            expected.extend([*events, (target-FIELD)//1132 if target else -1, read(arm, unit+68, "i"),
                             read(arm, unit+64, "i")])
            expected.extend(read(arm, unit+j, "i") for j in (232, 240, 272, 288, 140, 208, 212))
            expected.extend(read(arm, unit+j, "H") for j in (110, 112, 1116, 1118, 1120, 1122))
            assert result[:] == expected, (i, hex(tag), [(j, a, b) for j, (a, b)
                                            in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {24*len(tags):,} technique updates across {len(tags)} unit-specific handlers")


def compare_children(arm, call, native):
    from random import Random
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_PC
    random = Random(0x9F4D0)
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    pool, parent, child = CTX+1024, FIELD+8192, FIELD+8192+788

    def skip_model(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_PC, 0x020A0840)

    handles = hooks(arm, [0x9EFE4], lambda *_: 0)
    handles.append(arm.hook_add(UC_HOOK_CODE, skip_model, begin=0x020A0688, end=0x020A0688))
    arm.mem_write(pool, pack("<II", 2, parent))
    arm.mem_write(parent, bytes(788))
    arm.mem_write(parent, pack("<I", 0x020FA9F8))
    arm.mem_write(parent+20, pack("<6I", FIELD+1132, 345, 6789, 11, 12, 13))
    arm.mem_write(parent+48, pack("<H4xH12xH", 1, 3, 5))
    arm.mem_write(parent+120, pack("<3i", 123, 345, 234))
    arm.mem_write(parent+232, pack("<H", 346))
    arm.mem_write(parent+748, pack("<I4xI", FIELD+1132*4, FIELD+1132*2))
    for i in range(1024):
        position = [random.randrange(-200000, 200000) for _ in range(3)]
        angles = [random.randrange(-0x10000000, 0x10000000) for _ in range(6)]
        facing, distance = random.randrange(-65535, 65536), random.randrange(-60, 61)
        arm.mem_write(child, bytes(788))
        arm.mem_write(parent+132, pack("<3i", *position))
        arm.mem_write(parent+204, pack("<3i", *angles[:3]))
        arm.mem_write(CTX+96, pack("<3i", *angles[3:]))
        arm.mem_write(0x023FF000, pack("<Iii", CTX+96, distance, i))
        call(0x0209F4D0, pool, 0x020FA9F8, parent, facing & 0xffffffff)
        result = (c.c_int*17)(*position, *angles, facing, distance, i)
        assert native.launchChild(image, len(image), sine, result)
        expected = [read(arm, child+j, "i") for j in (132, 136, 140, 72)]
        expected.append((read(arm, child+744)-parent)//788)
        expected.extend((read(arm, child+j)-FIELD)//1132 for j in (748, 756, 20))
        expected.extend(read(arm, child+j) for j in (24, 28, 32, 36, 40))
        expected.extend(read(arm, child+j, "H") for j in (232, 54, 760))
        expected.append(read(arm, child+784))
        assert result[:] == expected, (i, [(j, a, b) for j, (a, b)
                                       in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,024 parent-to-child actor transforms and inherited attack values")
