"""Two live battle units, their scripts, a spawned attack and the resulting knockout."""
import ctypes as c
from struct import pack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC

from scene_reference import FIELD, SAVE, hooks, read
from script_reference import BASE, CTX


def compare_encounter(arm, call, native, rom):
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    frames, stride = 120, 47
    result = (c.c_int*(frames*stride))()
    main = bytes(rom.loadArm9().sections[0].data)
    archive = bytes(rom.getFileByName("PackData/_out.pck"))
    native.encounter(image, len(image), atan, sine, scales, main, len(main), archive, len(archive), frames, result)

    # Relocate the Nitro banks once. The ARM clip selector reads the
    # real index, count and dictionary every time an action changes.
    models = [call(0x02022E78, 7), 0x020813C0]
    banks = {}
    address = 0x02200000
    for location in [m+16 for m in models] + [0x020FDD30+84*i+12 for i in (26, 150)]:
        file = read(arm, location, "H")
        start = read(arm, 0x02069584+file*4)
        end = read(arm, 0x02069588+file*4)
        arm.mem_write(address, archive[start:end])
        banks[location] = (address, call(0x0201A274, address), call(0x0202F8B0, address, 0))
        address += (end-start+3) & ~3
    arena, pool, actor = CTX+1024, CTX+2048, FIELD+8192
    arm.mem_write(CTX, bytes(8192))
    arm.mem_write(SAVE, bytes(8192))
    arm.mem_write(FIELD, bytes(8192+788*48))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, pack("<II24xI4xI", 6, FIELD, arena, pool))
    arm.mem_write(CTX+12, pack("<I4xI", CTX, CTX+400))
    arm.mem_write(pool, pack("<II32xII", 48, actor, arena, CTX))
    arm.mem_write(pool+8, pack("<I4xI", 0x020FDD30, CTX+3000))
    arm.mem_write(CTX+3000+54, pack("<hh", 7168, -32768))
    arm.mem_write(arena+20, pack("<8i", 0, 0, 0, 80, 80, 0, 64*4096, 0))

    phases = [0x02096160, 0x02096618, 0x0209654C, 0x02096480, 0x02096024, 0x0209670C, 0x020968FC]
    frame, camera = CTX+0x11C84, CTX+0x11CC4
    arm.mem_write(frame, bytes(512))
    arm.mem_write(CTX+0x6E0, pack("<I", phases[0]))
    arm.mem_write(CTX+0x12140, pack("<I", FIELD))
    arm.mem_write(frame+8, pack("<I", 2))
    arm.mem_write(camera+6, pack("<3hi", 7168, -32768, 0, 60*4096))
    arm.mem_write(SAVE+2448+818, pack("<H", 4))
    arm.mem_write(SAVE+0x10A8+36, pack("<HH", 0, 1))

    # Leave the interpreter, pool and simulation intact. Substitute just
    # the resource calls and supply clip lengths, keeping the original animation clock.
    model = CTX+5000

    def bind(track, index, location):
        state = model+512+index*64
        bank, count, first_clip = banks[location]
        arm.mem_write(track, pack("<IHHI", bank, count, 0, state))
        arm.mem_write(state, pack("<I4xI", 0, first_clip))

    def skip(uc, pc, size, dest):
        if pc == 0x020A0688:
            from unicorn.arm_const import UC_ARM_REG_R1, UC_ARM_REG_SP
            slot = uc.reg_read(UC_ARM_REG_R1)
            arm.mem_write(slot+632, bytes(28))
            definition = read(arm, uc.reg_read(UC_ARM_REG_SP)+12)
            model_id = read(arm, definition+34, "H")
            if model_id:
                bind(slot+632, 2+(slot-actor)//788, 0x020FDD30+84*model_id+12)
        uc.reg_write(UC_ARM_REG_PC, dest)

    releases = 0

    def service(pc, first, second):
        nonlocal releases
        if pc == 0x2B294:
            # Only substitute the renderer's model-to-skeleton binding.
            arm.mem_write(first, pack("<I4xI", 0, second))
        if pc == 0xA04B8:
            releases += 1

    handles = hooks(arm, [0x2B294, 0x2752C, 0xA1C28, 0xA04B8, 0x37DD4, 0x37E00,
                          0x1DDEC, 0x1CFF4], service)
    for start, end in [(0x0209B4A8, 0x0209B5A4), (0x0209B5B4, 0x0209B8EC),
                       (0x020A0688, 0x020A0840)]:
        handles.append(arm.hook_add(UC_HOOK_CODE, skip, user_data=end, begin=start, end=start))
    units = [FIELD, FIELD+3*1132]
    for side, unit in enumerate(units):
        roster = SAVE+8192+side*256
        arm.mem_write(roster+36, pack("<H6x6H", 1, (3, 1)[side], (7, 0)[side], (100, 25)[side],
                                      (100, 25)[side], (200, 100)[side], 10))
        arm.mem_write(CTX+44, pack("<II", 0x020E9DC8, 0x020E9CBC))
        arm.mem_write(SAVE+0x10A8+10, pack("<H", 33))
        arm.mem_write(0x023FF000, pack("<iiI", 296, (290, 303)[side], roster))
        call(0x0209C818, CTX, unit, side, 32768*side)
        arm.mem_write(unit+300, pack("<I", models[side]))
        bind(unit+684, side, models[side]+16)
    arm.mem_write(FIELD+118, pack("<H", 0x210))
    for tick in range(frames):
        call(read(arm, CTX+0x6E0), CTX)
        phase = phases.index(read(arm, CTX+0x6E0))
        call(0x0209B054, CTX)
        call(0x020A03B0, pool)
        call(0x0209ABA4, CTX)
        call(0x0209FE5C, pool)
        call(0x0209EC40, CTX)
        if read(arm, frame+8) & 2:
            call(0x020A18F4, pool)
        call(0x0209AA80, CTX)
        call(0x0209FCB0, pool)
        call(0x0209A794, CTX)
        call(0x0209FBA4, pool)
        call(0x0209B180, CTX)
        call(0x020A0440, pool)
        tracks = [unit+684 for unit in units]
        tracks.extend(slot+632 for slot in (actor, actor+788) if read(arm, slot) and read(arm, slot+640))
        head = 0
        for i, track in enumerate(tracks):
            node = model+128+i*8
            arm.mem_write(node, pack("<II", track, head))
            head = node
        arm.mem_write(model+36, pack("<I", head))
        call(0x020198A4, model)
        if phase == 4:
            call(0x0209825C, CTX)
        call(0x02098314, CTX)
        expected = []
        for unit in units:
            expected.append(read(arm, unit+24))
            expected.extend(read(arm, unit+j, "H") for j in (120, 84, 108))
            expected.extend(read(arm, unit+j, "i") for j in (208, 212, 144, 148, 280))
            expected.append(read(arm, read(arm, unit+692)))
        present = bool(read(arm, actor))
        expected.extend([read(arm, units[1]+100, "h"), read(arm, SAVE+2448+888+860), present,
                         read(arm, actor+244) if present else 0, read(arm, actor+136) if present else 0,
                         bool(read(arm, actor+788))])
        expected.extend(read(arm, actor+788+j, 'i') for j in (132, 136, 140, 204, 208))
        for slot in (actor, actor+788):
            if read(arm, slot) and read(arm, slot+640):
                expected.extend([read(arm, read(arm, slot+640)), (read(arm, slot+644) >> 1) & 1])
            else:
                expected.extend([0, 0])
        expected.extend([releases, phase])
        expected.extend(read(arm, frame+j) for j in (4, 8, 12, 0))
        expected.extend([read(arm, camera+6, "h"), read(arm, camera+12)])
        expected.extend(read(arm, camera+j, "i") for j in (68, 72, 76))
        expected.append(read(arm, FIELD+116, "H"))
        actual = result[tick*stride:(tick+1)*stride]
        assert actual == expected, (tick, [(i, a, b) for i, (a, b) in enumerate(zip(actual, expected)) if a != b])
    assert phase == 4 and releases == 2, releases
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {frames} encounter frames from unit construction to attack, defeat and actor release")


def compare_controllers(arm, call, native):
    from random import Random
    rng = Random(0xA8248)
    tags = [
        0x020A5CE8, 0x020A5B00, 0x020A42B8, 0x020A423C, 0x020A58FC, 0x020A57E0,
        0x020A41BC, 0x020A4140, 0x020A4134, 0x020A403C, 0x020A56B8, 0x020A5690,
        0x020A5668, 0x020A3E7C, 0x020A3E00, 0x020A53E0, 0x020A53B8, 0x020A5390,
        0x020A5380, 0x020A529C, 0x020A4FC4, 0x020A484C, 0x020A3C58, 0x020A3BDC,
        0x020A4CC4, 0x020A4568, 0x020A9EF4, 0x020A9EB8, 0x020A9CA8, 0x020A9DC8,
        0x020A9A20, 0x020A99A4, 0x020A9B1C, 0x020A9AA0, 0x020AA794, 0x020A9C18,
        0x020A9B9C, 0x020A4A64, 0x020A5D78, 0x020A5D84, 0x020A5D90,
        0x020B79DC, 0x020B7A58, 0x020B7AF4, 0x020B7B70, 0x020B7BF0, 0x020B7C6C,
        0x020B7CEC, 0x020B7D68, 0x020B7DE8, 0x020B7E64, 0x020B80D4, 0x020B8150,
        0x020B81D0, 0x020B824C, 0x020B82CC, 0x020B8348, 0x020B85D0, 0x020B864C,
        0x020B86FC, 0x020B8778, 0x020B89C0, 0x020B8A3C, 0x020B8B0C, 0x020B8B88,
        0x020B8DD0, 0x020B8E4C, 0x020B8EEC, 0x020B8F68, 0x020B9200, 0x020B927C,
        0x020B9318, 0x020B9394, 0x020B9414, 0x020B9490, 0x020B9510, 0x020B958C,
        0x020B960C, 0x020B9688, 0x020B9708, 0x020B9784, 0x020B9804, 0x020B9880,
        0x020B991C, 0x020B9998, 0x020B9C08, 0x020B9C84, 0x020B9D04, 0x020B9D80,
        0x020B9E00, 0x020B9E7C, 0x020B9F1C, 0x020B9F98, 0x020BA018, 0x020BA094,
        0x020BA114, 0x020BA190, 0x020BA210, 0x020BA28C, 0x020BA350, 0x020BA3CC,
        0x020BA498, 0x020BA514, 0x020BA5D8, 0x020BA654, 0x020BA8E0, 0x020BA95C,
        0x020BA9DC, 0x020BAA58, 0x020BAAD8, 0x020BAB54, 0x020BABD4, 0x020BAC50,
        0x020BACD0, 0x020BAD4C, 0x020BAE1C, 0x020BAE98, 0x020BAF18, 0x020BAF94,
        0x020BB014, 0x020BB090, 0x020BB920, 0x020BB99C,
    ]
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    arm.mem_write(CTX, pack("<II", 6, FIELD))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    for side in range(2):
        arm.mem_write(SAVE+2448+888*side+852, pack("<I", 2048))
    for iteration in range(48):
        index = [1, 2, 4, 5][iteration % 4]
        side = index//3
        unit = FIELD+index*1132
        leader = FIELD+side*3396
        arm.mem_write(FIELD, bytes(6*1132))
        for i in range(6):
            address = FIELD+i*1132
            arm.mem_write(address+8, pack("<I", 1))
            arm.mem_write(address+100, pack("<HBBH", i+1, i, i%3, i//3))
            arm.mem_write(address+180, pack("<i", 18000))
            arm.mem_write(address+208, pack("<ii", i*20000, i*15000))
        action = rng.choice([8, 9])
        arm.mem_write(leader+120, pack("<H", action))
        arm.mem_write(leader+132, pack("<ii", 4021, 101))
        arm.mem_write(leader+280, pack("<i", 2049))
        ticks = rng.randrange(40)
        direction, yaw = [rng.randint(-0x10000000, 0x10000000) for _ in range(2)]
        x, z = rng.randint(-160000, 160000), rng.randint(-160000, 160000)
        if iteration < 24:
            goal = CTX+64
            call(0x020A8248, goal, CTX, unit, leader)
            x = read(arm, goal+4, "i") + [0, 8191, 8192, 65535, 65536, 65537][iteration//4]
            z = read(arm, goal+8, "i")
        parameter = rng.randrange(3)
        target = rng.randrange(-1, 6)
        state, pending = rng.randrange(2), rng.choice([0, 0x110, 0x300])
        arm.mem_write(unit+60, pack("<I", FIELD+target*1132 if target >= 0 else 0))
        arm.mem_write(unit+108, pack("<H2xH4xH", state, parameter, pending))
        arm.mem_write(unit+132, pack("<i8xii", direction, 3, -9))
        arm.mem_write(unit+208, pack("<ii", x, z))
        arm.mem_write(unit+280, pack("<i", yaw))
        arm.mem_write(unit+1108, pack("<I", ticks))
        initial = bytes(arm.mem_read(unit, 1132))
        for tag in tags:
            arm.mem_write(unit, initial)
            call(tag, CTX, unit)
            data = (c.c_int*18)(tag, index, action, x, z, parameter, direction, yaw, target, state, pending, ticks)
            assert native.controlUnit(image, len(image), atan, sine, data)
            ptr = read(arm, unit+60)
            expected = [read(arm, unit+208, "i"), read(arm, unit+212, "i"), read(arm, unit+112, "H"),
                        read(arm, unit+132, "i"), read(arm, unit+280, "i"), (ptr-FIELD)//1132 if ptr else -1]
            expected.extend(read(arm, unit+j, "i") for j in (64, 68, 144, 148))
            expected.append(read(arm, unit+118, "H"))
            expected.extend(read(arm, unit+j, "i") for j in (136, 240, 256, 160, 172, 204, 1108))
            assert data[:] == expected, (iteration, hex(tag), [(i, a, b)
                                         for i, (a, b) in enumerate(zip(data, expected)) if a != b])

    # The generator reads a different unit and a different table word on each draw.
    arm.mem_write(0x0210A900, pack("<I", CTX))
    arm.mem_write(CTX+0x12140, pack("<I", FIELD))
    arm.mem_write(SAVE+0x10B0, bytes(2))
    arm.mem_write(SAVE+0x10D8, pack("<I", 0x87654321))
    for i in range(6):
        arm.mem_write(FIELD+i*1132+208, pack("<ii", 20000*i, -35000*i))
        arm.mem_write(FIELD+i*1132+100, pack("<H", 23+i))
    draws = (c.c_uint*512)()
    native.battleRandom(image, len(image), draws)
    for value in draws:
        assert call(0x0209E678) == value
    print(f"Matched {48*len(tags):,} pursuit, formation and technique controls plus 512 random draws")


def compare_leader_input(arm, call, native):
    from random import Random
    rng = Random(0xA70FC)
    inputs = CTX+1024
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX+12, pack("<I4xI", CTX, inputs))
    for side in range(2):
        arm.mem_write(SAVE+2448+888*side+852, pack("<I", 2210))
    for i in range(2048):
        side, moving = i % 2, i//2 % 2
        flags = 3 if i < 1024 else rng.randrange(4)
        keys = ((i//4 % 64) << 4) | (8 if i//256 % 4 == 3 else 0)
        leader = FIELD+side*3396
        arm.mem_write(CTX+0x11C8C, pack("<I", flags))
        arm.mem_write(inputs+24*side+10, pack("<H", keys))
        initial = [side, flags, moving, keys]
        for slot in range(3):
            unit = leader+1132*slot
            present, alive = rng.randrange(4) != 0, rng.randrange(4) != 0
            action, pending = rng.choice([9, 10, 11, 12]), rng.choice([0, 0x109, 0x212])
            initial.extend([present, alive, action, pending])
            arm.mem_write(unit+8, pack("<I", present))
            arm.mem_write(unit+100, pack("<H2xH", alive, side))
            arm.mem_write(unit+118, pack("<HH", pending, action))
            arm.mem_write(unit+132, pack("<ii", 100+slot, 200+slot))
            arm.mem_write(unit+280, pack("<i", 300+slot))
        call(0x020A6FE4 if moving else 0x020A706C, CTX, leader)
        result = (c.c_int*16)(*initial)
        native.leaderInput(result)
        expected = []
        for slot in range(3):
            unit = leader+1132*slot
            expected.append(read(arm, unit+118, "H"))
            expected.extend(read(arm, unit+j, "i") for j in (132, 136, 280))
        assert result[:12] == expected, (i, initial, result[:12], expected)
    print("Matched 2,048 directional input, leader movement and partner synchronization cases")


def compare_effects(arm, call, native):
    from random import Random
    rng = Random(0xA1FF0)
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    camera = CTX+256
    arm.mem_write(CTX+16, pack("<I", camera))
    tags = [
        0x020A83E4, 0x020AB49C, 0x020AB4C0, 0x020AB4E4, 0x020AB50C, 0x020AB530, 0x020AB554,
        0x020AB578, 0x020AB598, 0x020AB5B8, 0x020AB5D8, 0x020AB5F8, 0x020AB620, 0x020AB648,
        0x020AB670, 0x020AB68C, 0x020AB6B4, 0x020AB6DC, 0x020AB700, 0x020AB728, 0x020AB74C,
        0x020AB770, 0x020AB828, 0x020AB84C, 0x020AB868, 0x020ABCE0, 0x020ABEB8, 0x020ABEEC,
        0x020AC11C, 0x020AC2AC, 0x020ACFEC, 0x020AD330, 0x020AD494, 0x020AD534, 0x020ADAE0,
        0x020ADB18, 0x020AE084, 0x020AE214, 0x020AE2AC, 0x020AE344, 0x020AE7A4, 0x020AE8B4,
        0x020AEF70, 0x020AEF88, 0x020AEFEC, 0x020AF0B8, 0x020AF52C, 0x020AF588, 0x020AF6CC,
        0x020AF700, 0x020AF804, 0x020AF900, 0x020AF950, 0x020AFA84, 0x020AFB40, 0x020AFB90,
        0x020AFC14, 0x020B01F8, 0x020B0348, 0x020B0398, 0x020B03E8, 0x020B05E0, 0x020B0C08,
        0x020B0C20, 0x020B0C90, 0x020B10D4, 0x020B16F0, 0x020B1A58, 0x020B1D6C, 0x020B203C,
        0x020B2270, 0x020B22E4, 0x020B246C, 0x020B24F4, 0x020B2664, 0x020B2850, 0x020B2C34,
        0x020B2D0C, 0x020B3128, 0x020B3BAC, 0x020B3D60, 0x020B4190, 0x020B41C0, 0x020B43E0, 0x020B5518,
        0x020B57E8, 0x020B5828, 0x020B5868, 0x020B58A8, 0x020B58E8, 0x020B5928, 0x020B5968,
        0x020B59A8, 0x020B59DC, 0x020B5E88, 0x020B5EAC, 0x020B5F18,
        0x020ABA70, 0x020AF7E0, 0x020AF8D4, 0x020B0E40, 0x020B1E0C, 0x020B25D8, 0x020B29A4,
        0x020B2B94, 0x020B2FE4, 0x020B39E8, 0x020B4150, 0x020B5558, 0x020B5790,
        0x020AE9C4, 0x020AEAA4, 0x020B1014,
    ]
    native.actorEffect.restype = c.c_bool
    for tag in tags:
        for i in range(16):
            yaw, pitch = [rng.randrange(-32768, 32768) for _ in range(2)]
            direction = rng.randrange(-0x10000000, 0x10000000)
            arm.mem_write(FIELD, bytes(788))
            arm.mem_write(FIELD+72, pack("<i", direction))
            arm.mem_write(FIELD+748, pack("<I", FIELD+1024))
            arm.mem_write(FIELD+140, pack("<i", 42))
            arm.mem_write(camera+54, pack("<hh", pitch, yaw))
            call(tag, CTX, FIELD)
            result = (c.c_int*5)(tag, yaw, pitch, direction)
            assert native.actorEffect(image, len(image), sine, result)
            expected = [read(arm, FIELD+j, "i") for j in (84, 88, 140, 204, 208)]
            assert result[:] == expected, (hex(tag), i, result[:], expected)
    print(f"Matched {16*len(tags):,} camera-facing and projectile updates across {len(tags)} handlers")
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    owner = FIELD+1024
    for case in range(512):
        side, retired = case & 1, case >> 1 & 1
        hp = 100 if case & 4 else 0
        age = 359 + (case >> 3 & 1)
        radius = (case >> 4)*4096 + 2047
        arm.mem_write(SAVE+2448+side*888+846, pack("<H", age))
        arm.mem_write(owner+100, pack("<H", hp))
        arm.mem_write(owner+180, pack("<i", radius))
        arm.mem_write(FIELD+46, pack("<BxHH", retired*2, side, 15))
        arm.mem_write(FIELD+748, pack("<I", owner))
        call(0x020B41E4, CTX, FIELD)
        state = (c.c_int*4)(radius, hp, age, retired)
        native.enemyRing(scales, state)
        expected = [read(arm, FIELD+220, "i"), read(arm, FIELD+224, "i"),
                    read(arm, FIELD+50, "H"), read(arm, FIELD+46, "B") >> 1]
        assert state[:] == expected, (case, state[:], expected)
    print("Matched 512 enemy ring scale, charge and retirement updates")
