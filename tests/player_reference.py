"""Field player, input, environmental damage and event contact."""
import ctypes as c
from random import Random
from struct import pack
from unicorn.arm_const import UC_ARM_REG_R2
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_interactions(arm, call, native):
    rng = Random(0x9FD64)
    arm.mem_write(0x020D8DF4, pack('<I',FIELD))
    for i in range(2048):
        count = i % 9
        x, y, z, last = [rng.randrange(-40000,40000) for _ in range(4)]
        heading = i%8 * 8190
        arm.mem_write(CTX+100, pack('<3i', x,y,z))
        arm.mem_write(CTX+156, pack('<H',heading))
        arm.mem_write(FIELD+0x37E8, pack('<i',last))
        arm.mem_write(FIELD+0x37A4, pack('<I', CTX+256 if count else 0))
        call(0x0209FEB8, CTX, CTX+192)
        cx = x + read(arm,CTX+192,'i')
        cz = z + read(arm,CTX+200,'i')
        values = [x,y,z,heading,last]
        for j in range(count):
            address = CTX+256*(j+1)
            def edge(bound):
                return rng.choice((-1,1))*rng.choice((0,bound-1,bound,bound+1))
            pos = cx+edge(6144), last+edge(20480), cz+edge(6144)
            actor = rng.randrange(5)
            target = rng.choice((65535,65535,rng.randrange(6)))
            removed = int(rng.randrange(5)==0)
            values.extend((*pos,actor,target,removed))
            link = address+256 if j+1<count else 0
            arm.mem_write(address, pack('<I4xII4x3i52xI20xIHH',address,link,removed*2,*pos,0,0,actor,target))
        call(0x0209FD64,CTX)
        expected = [read(arm,CTX+256*(j+1)+off) for j in range(count) for off in (84,108)]
        data = (c.c_int*len(values))(*values)
        native.fieldInteract(data,count)
        assert data[:2*count] == expected, (i,values,expected,data[:2*count])
    arm.mem_write(FIELD+0x37A4,bytes(4))
    print("Matched 2,048 field interactions including actor redirects and reach boundaries")


def compare_dialogue(arm,call,native):
    rng = Random(0xA9A2C)
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    def project(fn,a,b):
        if fn == 0x2EC4C:
            arm.mem_write(b,bytes(4))
            arm.mem_write(arm.reg_read(UC_ARM_REG_R2),bytes(4))
    handles = hooks(arm,(0x2EC4C,0x17140,0xAB264,0xAB17C),project)
    try:
        for i in range(2048):
            special,heading = i%2,rng.randrange(11)
            pos = [rng.randrange(-50000,50000) for _ in range(3)]
            player = [v+rng.randrange(-8192,8193) for v in pos] if i%17 else pos
            request,arg,scripted,alternate = int(i%3!=0),i//3%3,i>>1&1,i>>2&1
            values = [special,heading,*pos,*player,request,arg,scripted,alternate]
            arm.mem_write(CTX,bytes(512))
            arm.mem_write(CTX+20,pack('<3i',*pos))
            arm.mem_write(CTX+84,pack('<I',request))
            arm.mem_write(CTX+108,pack('<I6xH2xH',1,arg,1))
            arm.mem_write(FIELD+0x1064,pack('<II12xIII',heading,0,45,291,633))
            arm.mem_write(FIELD+0x37E4,pack('<3i',*player))
            arm.mem_write(FIELD+0x38BC,bytes(12))
            arm.mem_write(FIELD+0x4820,pack('<I12xII',scripted,1,alternate))
            arm.mem_write(FIELD+0x4890,pack('<H',65535))
            arm.mem_write(0x020847B4,pack('<I',31))
            call(0x020AADCC if special else 0x020A9A2C,CTX)
            expected = [read(arm,CTX+off,'H') for off in (124,122)]
            expected += [read(arm,CTX+84),read(arm,CTX+108),read(arm,FIELD+0x4890,'H')]
            expected += [read(arm,FIELD+off) for off in (0x4820,0x4834,0x4830)]
            expected += [read(arm,0x020847B4)]+[read(arm,FIELD+0x38BC+4*j,'i') for j in range(3)]
            data = (c.c_int*12)(*values)
            native.actorDialogue(data)
            assert data[:] == expected, (i,values,data[:],expected)
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print("Matched 2,048 actor dialogue requests, facing changes and camera targets")


def compare_actor_motion(arm,call,native):
    rng = Random(0xA9D5C)
    table = bytes(arm.mem_read(0x0206F47C,16384))
    def service(fn,a,b):
        nonlocal seed
        if fn == 0x7A88:
            seed = (seed*1664525+1013904223) & 0xffffffff
            return (seed >> 8) % a
        arm.mem_write(arm.reg_read(UC_ARM_REG_R2)+4,pack('<i',depth))
        return int(depth >= 0)
    arm.ctl_remove_cache(0x02095CF4,0x02095DC4)
    handles = hooks(arm,(0x7A88,0x95CF4),service)
    try:
        for i in range(4096):
            seed = rng.getrandbits(32)
            tick,depth,height = i//2,rng.choice([-1,0,1500,4096]),rng.choice([0,1024,6837])
            behavior = i%3+1
            r = behavior*20480
            pos = [rng.choice([-r,r,rng.randint(-r,r)]) for _ in range(3)]
            goal = [rng.randint(-100000,100000) for _ in range(3)]
            facing = rng.choice([9,11,12,14,1,3,4,6]) if i%2 else rng.randrange(10)
            timer = rng.choice([0,0,1,10,125])
            remaining,final = rng.choice([0,1,2,84]),rng.randrange(10)
            scripted,slot = 1-i%2,rng.randrange(32)
            if i >= 3072:
                scripted,facing = 2,rng.randrange(12)
            values = [seed,tick,depth,height,*pos,*goal,facing,timer,remaining,final,scripted,slot,behavior]
            arm.mem_write(0x020D8DF0,pack('<I',tick))
            arm.mem_write(CTX,bytes(256))
            arm.mem_write(CTX+20,pack('<9i',*pos,111,222,333,*goal))
            arm.mem_write(CTX+80,pack('<I8xI4xI',timer,int(scripted == 1),slot))
            arm.mem_write(CTX+124,pack('<HHH',facing,remaining,final))
            if height:
                arm.mem_write(CTX+132,pack('<I',CTX+256))
                arm.mem_write(CTX+280,pack('<I',height))
            call((0x020A9D5C,0x020A9C8C,0x020AAF50)[scripted],CTX,behavior-1)
            expected = [c.c_int(seed).value]
            expected += [read(arm,CTX+j,'i') for j in (20,24,28,32,36,40,68,80,92)]
            expected += [read(arm,CTX+j,'H') for j in (116,122,124,126)]
            data = (c.c_int*17)(*values)
            native.moveFieldActor(data,table)
            assert data[:14] == expected, (i,values,data[:14],expected)
    finally:
        for handle in handles:
            arm.hook_del(handle)
        arm.ctl_remove_cache(0x02095CF4,0x02095DC4)
    print("Matched 4,096 scripted, roaming and special field actor updates")


def compare_player(arm, call, native):
    compare_actor_motion(arm,call,native)
    compare_interactions(arm, call, native)
    compare_dialogue(arm, call, native)
    # Interaction was executed above. Recompile its entry with the hook
    # that records button presses in the isolated player comparison.
    arm.ctl_remove_cache(0x0209FD64,0x0209FEB8)
    rng = Random(0x9E284)
    model, shadow = CTX + 512, CTX + 768
    marks = {0x9FD64: 4, 0x17FF0: 16, 0x17FC0: 512, 0xA1140: 32, 0x9F0EC: 64}

    def service(fn, a, b):
        nonlocal effects
        if fn == 0x2752C:
            effects |= {35: 1, 24: 2, 21: 8, 22: 256}[arm.reg_read(UC_ARM_REG_R2)]
        if fn == 0x17344:
            return 1
        if fn == 0x1715C:
            return 0xfffe
        effects |= marks.get(fn, 0)

    handles = hooks(arm, [*marks, 0x2752C, 0x17344, 0x1715C], service)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    arm.mem_write(FIELD+0x5F4, pack("<4i", -30000, 30000, -30000, 30000))
    base = FIELD + 0x4800
    for i in range(2400):
        effects = 0
        held = i % 16 * 16 + (i >> 4 & 1)*2
        edge = rng.choice([0, 1, 0x200, 0x400, 0x600])
        map_id = rng.choice([0xfffe, 30, 12])
        flags = rng.choice([0, 0x2400, 0x2408])
        scene = rng.choice([2, 2, 5])
        vectors = [rng.randint(-31000, 31000) for _ in range(6)]
        speed = rng.choice([0, 42, 84, 336, 337, 672, 675, 756])
        heading = rng.randrange(8)*8190
        height = rng.randint(0, 10000)
        timer = rng.choice([0, 0, 63, 9])
        flash = rng.randint(-17, 18)
        locked = int(i % 17 == 0)
        slide = rng.randrange(1, 9) if i % 4 == 0 else 0
        # Supply a valid alternate heading after the slide step.
        slide_heading = (3*8190 - (-1 if slide % 2 == 0 else 1)*slide*8190) & 65535
        if slide == 1 and heading == 7*8190:
            heading = 0
        trigger = i >> 3 & 1
        event, contact, resume = rng.choice([-1, 13, 620]), rng.choice([0, 1, 8, 9]), rng.randrange(2)
        equipment = rng.choice([0, 36, 42])
        hp = [rng.choice([0, 1, 7, 8, 20, 125, 400]) for _ in range(8)]
        slots = [rng.choice([1, 255, 3, 4]) for _ in range(7)]
        frame, pitch = i % 8, rng.randrange(90)
        automatic, reverse = int(i % 5 == 0), int(i % 10 == 0)
        x, _, z = vectors[:3]
        line = [x-9000, z+rng.randint(-4000, 4000), x+9000, z+rng.randint(-4000, 4000)]
        data = (c.c_int*47)(held, edge, map_id, flags, scene, *vectors, speed, heading, height,
                             timer, flash, locked, slide, slide_heading, trigger, event, contact,
                             resume, equipment, *hp, *slots, frame, pitch, automatic, reverse, *line)
        arm.mem_write(CTX, bytes(1024))
        arm.mem_write(CTX, pack("<II", model, shadow))
        arm.mem_write(model+24, pack("<i", height))
        arm.mem_write(model+94, pack("<HH", 1, frame))
        arm.mem_write(FIELD+0x63A, pack("<H", pitch))
        arm.mem_write(0x020D8DF0, pack("<I", 1))
        arm.mem_write(CTX+64, pack("<i", speed))
        arm.mem_write(CTX+100, pack("<6i", *vectors))
        arm.mem_write(CTX+156, pack("<H10xHxBHH", heading, locked, timer, slide, slide_heading))
        arm.mem_write(0x02084600, pack("<HH", held, edge))
        arm.mem_write(0x020847B4, pack("<I", 15))
        arm.mem_write(0x020847C8, pack("<i44xi", 16, 16))
        arm.mem_write(SAVE+4, pack("<H", map_id))
        arm.mem_write(SAVE+120, pack("<HH", flags, scene))
        arm.mem_write(SAVE+0x1577, bytes([equipment]))
        arm.mem_write(SAVE+0x15FC, pack("<H", hp[0]))
        for j in range(7):
            arm.mem_write(SAVE+0x1126+64*j, pack("<H", hp[j+1]))
        arm.mem_write(FIELD+0x646, pack("<H", trigger*32))
        arm.mem_write(FIELD+0x3418, pack("<7i", 1, line[0], 0, line[1], line[2], 0, line[3]))
        arm.mem_write(FIELD+0x3434, pack("<5i", -2896, 0, 2896, event, contact))
        arm.mem_write(FIELD+0x375C, pack("<I", 1))
        arm.mem_write(FIELD+0x37E4, bytes(12))
        arm.mem_write(base, bytes(256))
        arm.mem_write(base+40, pack("<I4xI", resume, 1))
        arm.mem_write(base+60, pack("<II", automatic, reverse))
        arm.mem_write(base+76, pack("<I", 1))
        arm.mem_write(base+144, pack("<H", 65535))
        arm.mem_write(base+170, pack("<7HbB", *slots, flash, 1))
        # The direction switch leaves its scratch vector untouched for
        # out-of-range slide angles. Specify zeroed scratch for this case.
        arm.mem_write(0x023FF000 - 24, bytes(12))
        call(0x0209E284, CTX)
        if not read(arm, FIELD+0x375C):
            effects |= 128
        expected = [read(arm, base+150, "H"), read(arm, base+32), read(arm, base+152, "H"),
                    *[read(arm, FIELD+0x37E4+4*j, "i") for j in range(3)], read(arm, CTX+64, "i"),
                    read(arm, CTX+156, "H"), read(arm, base+44), read(arm, CTX+76),
                    read(arm, CTX+162, "H"), read(arm, CTX+170, "B"), read(arm, CTX+171, "B"),
                    read(arm, base+184, "b"), read(arm, CTX+174, "H"), read(arm, base+60),
                    read(arm, base+40), read(arm, base+144, "H"), read(arm, 0x020847C8, "i"),
                    read(arm, 0x020847F8, "i"), read(arm, 0x020847B4), read(arm, base+48),
                    read(arm, model+12, "i"), read(arm, shadow+12, "i"), read(arm, shadow+16, "i"),
                    effects, read(arm, SAVE+0x15FC, "H"),
                    *[read(arm, SAVE+0x1126+64*j, "H") for j in range(7)],
                    read(arm, CTX+80, "h"), read(arm, CTX+158, "H"), read(arm, model+2, "H"),
                    read(arm, CTX+168, "H"), read(arm, base+64)]
        before = data[:]
        native.fieldPlayer(data)
        assert data[:39] == expected, (i, before, data[:39], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 2,400 field player updates, trigger contacts and party HP changes")
    compare_walk(arm, call, native)
    compare_ground(arm, call, native)
    compare_portals(arm, call, native)


def compare_walk(arm, call, native):
    rng = Random(0x9EA6C)
    model, shadow = CTX+512, CTX+768

    def service(fn, a, b):
        nonlocal effects
        if fn == 0x1715C:
            return event
        effects |= {0x2752C: 2, 0x9F0EC: 64, 0x17FF0: 16, 0x17FC0: 512}[fn]

    handles = hooks(arm, (0x1715C, 0x2752C, 0x9F0EC, 0x17FF0, 0x17FC0), service)
    for i in range(1536):
        effects = 0
        origin = [rng.randrange(-500000, 500000) for _ in range(3)]
        target = [rng.randrange(-500000, 500000) for _ in range(3)]
        if i % 6 == 0:
            target = origin[:]
        if i % 6 == 1:
            target[0] = origin[0]+4096
            target[2] = origin[2]+1728+(i//6)%5-2
        ticks = rng.choice([0, 0, 1, 2, 32, 90, 65535])
        run, facing, ignore = i&1, i%12, i>>1&1
        height, delay, slot = rng.randrange(12500), rng.choice([0, 0, 8, 16]), i%16
        resume, event, scene = i>>2&1, rng.choice([618, 65534]), rng.choice([2, 5])
        state = (c.c_int*27)(*origin, *target, ticks, run, facing, ignore, height,
                              delay, slot, resume, event, scene)
        arm.mem_write(CTX, bytes(1024))
        arm.mem_write(CTX, pack('<II', model, shadow))
        arm.mem_write(CTX+100, pack('<3i', *origin))
        arm.mem_write(CTX+76, pack('<I', delay))
        arm.mem_write(CTX+162, pack('<H', slot))
        arm.mem_write(model+24, pack('<I', height))
        arm.mem_write(model+94, pack('<H', 1))
        arm.mem_write(SAVE+122, pack('<H', scene))
        arm.mem_write(FIELD+0x37C0, pack('<2I3iHH', 1, run, *target, ticks, facing))
        arm.mem_write(FIELD+0x37E4, pack('<3i', *origin))
        arm.mem_write(FIELD+0x37FC, bytes(192))
        arm.mem_write(FIELD+0x489A, bytes(16))
        arm.mem_write(FIELD+0x4828, pack('<I', resume))
        arm.mem_write(FIELD+0x4844, pack('<I', ignore))
        initial = call(0x0209E000, FIELD+0x37C8, FIELD+0x37E4)
        arm.mem_write(SAVE+0x87C, pack('<H', initial))
        call(0x0209EA6C, CTX)
        def vector(addr):
            return [read(arm, addr+j, 'i') for j in (0, 4, 8)]
        expected = [initial, read(arm, FIELD+0x37C0), read(arm, FIELD+0x37C4),
                    *vector(FIELD+0x37C8), read(arm, FIELD+0x37D4, 'H'), read(arm, FIELD+0x37D6, 'H'),
                    *vector(FIELD+0x37E4), read(arm, FIELD+0x4898, 'H'), read(arm, SAVE+0x87C, 'H'),
                    read(arm, CTX+64), read(arm, CTX+80, 'h'), read(arm, CTX+158, 'H'),
                    read(arm, model+12, 'i'), read(arm, shadow+12, 'i'), read(arm, shadow+16, 'i'),
                    read(arm, CTX+76), read(arm, CTX+162, 'H'), read(arm, FIELD+0x489A+slot, 'B'),
                    *vector(FIELD+0x37FC+slot*12), read(arm, FIELD+0x4828), effects]
        before = state[:16]
        native.walkPlayer(state)
        assert state[:] == expected, (i, before, state[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,536 scripted walks, arrival poses and trail updates")


def compare_ground(arm, call, native):
    rng = Random(0x9F0EC)
    mesh, vertices, region, faces, material = [FIELD+n for n in (0x6000, 0x6100, 0x6200, 0x6300, 0x6400)]
    model = CTX+512
    angles = bytes(arm.mem_read(0x0207347C, 258))
    arm.mem_write(FIELD+876, pack('<III', mesh, vertices, region))
    arm.mem_write(mesh, pack('<I', 1))
    arm.mem_write(FIELD+0x5B4, pack('<II', material, material+16))
    arm.mem_write(faces, pack('<4H4x4H4x', 0,1,2,0,3,4,5,1))

    def surface(fn, a, b):
        nonlocal effects
        if fn == 0x1715C:
            return 65534
        if fn == 0x17344:
            return 0
        effects |= 1024

    handles = hooks(arm, (0x1715C, 0x17344, 0x2752C), surface)
    for i in range(2048):
        effects = 0
        count = 1 if i % 4 else 2
        vertices_data = []
        for j in range(2):
            y = [rng.randrange(-2048, 2048) for _ in range(3)] if i%3 else [0]*3
            corners = [[-8192,y[0],-8192], [8192,y[1],-8192], [-8192,y[2],8192]]
            rng.shuffle(corners)
            for v in corners:
                vertices_data.extend(v)
        action, arg, effect = i%3, i%127, i%8
        point = [rng.randrange(-12000, 12001), rng.randrange(-1000, 10001), rng.randrange(-12000, 12001)]
        previous = [-4000, 1500, -4000]
        speed, heading = rng.choice([337, 675, 2048]), rng.randrange(8)*8190
        if i%5 == 0:
            previous[0] = -8192+rng.randrange(300)
            point = [previous[0]-speed, 2400, -4000]
            heading = 49140
        height, slide, scripted = rng.randrange(2000, 10000), rng.randrange(9), i>>3&1
        state = (c.c_int*33)(count, *vertices_data, action, arg, effect, *point, *previous,
                              heading, speed, height, slide, scripted)
        arm.mem_write(vertices, pack('<18i', *vertices_data))
        arm.mem_write(region, pack('<4iII', -16384, -16384, 16384, 16384, count, faces))
        arm.mem_write(material, pack('<IHHII', 0, action, arg, 0, effect)*2)
        arm.mem_write(CTX, bytes(1024))
        arm.mem_write(CTX, pack('<I', model))
        arm.mem_write(model+24, pack('<I', height))
        arm.mem_write(CTX+100, pack('<3i12x3i', *point, *previous))
        arm.mem_write(CTX+64, pack('<i', speed))
        arm.mem_write(CTX+156, pack('<H', heading))
        arm.mem_write(CTX+172, pack('<H', slide))
        arm.mem_write(SAVE+0x87F, bytes(1))
        arm.mem_write(FIELD+0x4820, pack('<I', scripted))
        arm.mem_write(FIELD+0x4890, pack('<H', 65535))
        call(0x0209F0EC, CTX)
        expected = [read(arm, CTX+n, 'i') for n in (100,104,108,124,128,132,112,116,120)]
        expected += [read(arm, CTX+n, 'H') for n in (56,58,60,172)]
        expected += [read(arm, model+6, 'H'), read(arm, CTX+170, 'B'), read(arm, SAVE+0x87F, 'B'),
                     read(arm, FIELD+0x4820), read(arm, FIELD+0x4890, 'H'), effects]
        before = state[:]
        native.groundPlayer(state, angles)
        assert state[:19] == expected, (i, before, state[:19], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 2,048 ground probes, slopes, edge corrections and material actions")


def compare_meshes(arm, call, native, rom):
    from struct import unpack_from
    from ndspy.lz10 import decompress

    def entry(data, index):
        offset, length = unpack_from('<II', data, 32+8*index)
        return data[32+offset:32+offset+length]

    angles = bytes(arm.mem_read(0x0207347C, 258))
    native.mapGround.restype = c.c_bool
    native.symbolHeights.restype = c.c_bool
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    arm.mem_write(FIELD+0x37E4,bytes(12))
    constructors = hooks(arm,(0xA7E28,0xA844C),lambda *_: 0)
    rng = Random(0x96ADC)
    data, mesh = 0x02200000, FIELD+876
    point, uv, normal, ray, contact = [CTX+32*j for j in range(5)]
    arm.mem_write(ray, pack('<3i', 0,-4096,0))
    arm.mem_write(0x023FF000, pack('<II', ray, contact))
    meshes = samples = hits = 0
    for file_id, file in enumerate(rom.files):
        name = rom.filenames.filenameOf(file_id)
        if not name or not name.startswith('Apl_Kan/P'):
            continue
        file = bytes(file)
        directory = decompress(entry(file, 3))
        for variant in range(unpack_from('<I', entry(directory, 0))[0]-1):
            raw = entry(directory, variant+1)
            arm.mem_write(data, bytes(raw))
            call(0x02096ADC, data, mesh)
            start = read(arm, mesh+4)
            candidates = []
            for j in range(read(arm, data)):
                region = read(arm, mesh+8+j*4)
                faces = read(arm, region+16)
                if not faces:
                    continue
                tri = read(arm, region+20) + rng.randrange(faces)*12
                ids = unpack_from('<3H', arm.mem_read(tri, 6))
                vertices = [unpack_from('<3i', arm.mem_read(start+12*k, 12)) for k in ids]
                center = [sum(axis)//3 for axis in zip(*vertices)]
                center[1] += 4096
                candidates.extend([center, [vertices[0][0], vertices[0][1]+4096, vertices[0][2]]])
            rng.shuffle(candidates)
            candidates = candidates[:24]
            assert candidates
            candidates += [[v[0]+rng.randint(-12000,12000), v[1]+rng.randint(-6000,6000),
                            v[2]+rng.randint(-12000,12000)] for v in candidates]
            points = (c.c_int*(10*len(candidates)))()
            for i, pos in enumerate(candidates):
                points[i*10:i*10+3] = pos
            assert native.mapGround(file, len(file), variant, angles, points, len(candidates)), (name, variant)
            heights = (c.c_int*(3*len(candidates)))(*(v for p in candidates for v in p))
            assert native.symbolHeights(file,len(file),variant,angles,heights,len(candidates))
            for i, pos in enumerate(candidates):
                symbol = CTX+512
                arm.mem_write(symbol,bytes(768))
                arm.mem_write(point,pack('<3i4xH',*pos,i%16))
                call(0x020A82B8 if i%2 else 0x020A7C8C,symbol,point)
                init = [read(arm,symbol+704,'i'),read(arm,symbol+724),read(arm,symbol+762,'h')]
                assert heights[3*i:3*i+3] == init, (name,variant,pos,heights[3*i:3*i+3],init)
                arm.mem_write(point, pack('<3i', *pos))
                hit = call(0x02095CF4, mesh, point, uv, normal)
                expected = [0]*10
                if hit:
                    expected = [1, *unpack_from('<3H', arm.mem_read(contact, 6)),
                                *unpack_from('<3i', arm.mem_read(uv, 12)),
                                *unpack_from('<3i', arm.mem_read(normal, 12))]
                    hits += 1
                actual = points[i*10:i*10+10]
                assert actual == expected, (name, variant, pos, actual, expected)
                samples += 1
            meshes += 1
    for handle in constructors:
        arm.hook_del(handle)
    assert meshes == 73 and hits
    print(f"Matched {samples} encounter symbol initializations across {meshes} ground meshes")
    print(f"Matched {samples} probes across {meshes} cartridge ground meshes ({hits} hits)")


def compare_portals(arm, call, native):
    rng = Random(0xA0700)
    sources = (0x100, 0x108, 0x1100, 0x2200, 0x3100, 0x3300, 0x4100, 0x4108, 0x4128,
               0x4208, 0x4300, 0x4308, 0x4400, 0x4408, 0x5100, 0x5200, 0x5300, 0x6100,
               0x6108, 0x6110, 0x6200, 0x6208, 0x7100, 0x8000)
    targets = (0x100, 0x108, 0x4118, 0x4400, 0x4408, 0x7400, 0x1218, 0x1200, 0x1208, 0x1210)

    def service(fn, a, b):
        nonlocal sound
        if fn == 0x1715C:
            return event
        if fn == 0x17344:
            return int(bool(flags & {228: 1, 220: 2, 253: 4}[a]))
        sound = arm.reg_read(UC_ARM_REG_R2)

    handles = hooks(arm, (0x1715C, 0x17344, 0x2752C), service)
    for i in range(1920):
        source, target = sources[i%24], targets[i//24%10]
        flags = i//240
        effect = rng.choice([0, 5, 5, 7])
        if target == 0x4408 and flags & 1:
            effect = 5
        enabled = int(i%7 != 0 or target == 0x4408)
        event = 618 if i%13 == 0 else 65534
        ignore = int(i%11 == 0)
        sound = 0
        position = [rng.randrange(-400000, 400000) for _ in range(3)]
        state = (c.c_int*23)(source,target,effect,enabled,flags,event,ignore,*position)
        arm.mem_write(CTX, pack('<IHHII', 1,1,target,65,effect))
        arm.mem_write(SAVE, bytes(0x900))
        arm.mem_write(SAVE+104, pack('<4IH', 99,99,99,99,source))
        arm.mem_write(SAVE+0x87F, bytes([enabled]))
        arm.mem_write(FIELD+0x37C0, bytes(24))
        arm.mem_write(FIELD+0x37E4, pack('<3i', *position))
        arm.mem_write(FIELD+0x4844, pack('<II', ignore,0))
        arm.mem_write(FIELD+0x4896, bytes(40))
        call(0x020A0700, CTX+256, CTX)
        expected = [read(arm, SAVE+120, 'H'), read(arm, CTX+6, 'H'), read(arm, SAVE+128),
                    read(arm, SAVE+0x874, 'H'), read(arm, SAVE+0x888, 'H'), read(arm, SAVE+4, 'H'),
                    read(arm, SAVE+0x87C, 'H'), *[read(arm, SAVE+n, 'i') for n in (132,136,140)],
                    read(arm, FIELD+0x4896, 'H'), read(arm, FIELD+0x48BC, 'B'), sound, read(arm, SAVE+104),
                    *[read(arm, FIELD+0x37C0+n, 'i') for n in (0,4,8,12,16)],
                    read(arm, FIELD+0x37D4, 'H'), read(arm, FIELD+0x37D6, 'H'),
                    read(arm, FIELD+0x4844), read(arm, FIELD+0x4848)]
        before = state[:10]
        native.exitSurface(state)
        assert state[:] == expected, (i, before, state[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,920 ground transfers, departure walks and special reloads")
