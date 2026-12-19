"""Overlay 1 encounter symbols, chase decisions and battle requests."""
import ctypes as c
from random import Random
from struct import pack
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_SP
from scene_reference import CTX, FIELD, SAVE, hooks, read


def compare_placements(arm, call, native):
    rng = Random(0x99110)
    arm.mem_write(0x02089AF4,pack('<I',SAVE))
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    def service(fn,a,b):
        nonlocal seed
        if fn == 0x7A88:
            seed = (seed*1664525+1013904223) & 0xffffffff
            return (seed >> 8) % a
        if fn == 0xA60C:
            record = read(arm,arm.reg_read(UC_ARM_REG_SP)+4)
            kind = (0x020C8AFC,0x020C8B38).index(b)
            spawned.extend([kind,read(arm,record+16,'H')])
            spawned.extend(read(arm,record+j,'i') for j in (0,4,8))
    handles = hooks(arm,(0x7A88,0xA60C,0x99514),service)
    try:
        for i in range(1024):
            count = i%17
            special = i%3 == 0 and count > 0
            limit = rng.randint(1,max(1,count-int(special)))
            restored = limit if i%4 == 1 else 0
            seed = rng.getrandbits(32)
            player = [rng.randint(-20000,20000) for _ in range(3)]
            records = [(rng.randint(-24,24),rng.randint(-24,24),rng.randrange(3)) for _ in range(count)]
            if special:
                records[-1] = (0,0,4)
                player[0],player[2] = rng.choice([16793,16794,25000,50000]),0
            spawned = []
            data = (c.c_int*230)(seed,*player,limit,restored,count,*(n for row in records for n in row))
            arm.mem_write(FIELD+0x37E4,pack('<3i',*player))
            arm.mem_write(FIELD+0x654,pack('<HH',limit,count))
            for slot,record in enumerate(records):
                arm.mem_write(FIELD+0x65C+8*slot,pack('<hhB',*record))
            arm.mem_write(SAVE+0x88A,pack('<H',restored))
            for j in range(16):
                arm.mem_write(SAVE+0x88C+16*j,pack('<4i',1234+j,-321*j,4567-j,j))
            call(0x02099110,CTX,count=100000)
            expected = [c.c_int(seed).value,read(arm,SAVE+0x88A,'H')]
            expected.extend(read(arm,SAVE+0x88C+4*j,'i') for j in range(64))
            expected.extend(spawned)
            length = native.placeSymbols(data)
            assert length == len(expected) and data[:length] == expected, (i,data[66:length],spawned)
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print("Matched 1,024 fresh and restored encounter placements")


def compare_symbols(arm, call, native):
    compare_placements(arm,call,native)
    rng = Random(0xA70B4)
    table = bytes(arm.mem_read(0x0206F47C, 16384))
    native.fieldSymbol.restype = c.c_bool
    model = CTX+0x400
    arm.mem_write(0x02089AF4, pack('<I', SAVE))
    arm.mem_write(0x020D8DF4, pack('<I', FIELD))
    for i in range(16):
        arm.mem_write(FIELD+0x6DC+6*i, pack('<3H', i+1, i+2, i+3))

    def service(fn, a, b):
        nonlocal seed, music
        if fn == 0x7A88:
            seed = (seed*1664525+1013904223) & 0xffffffff
            return (seed >> 8) % a
        if fn == 0x95CF4:
            arm.mem_write(arm.reg_read(UC_ARM_REG_R2)+4, pack('<i', depth))
            return int(depth >= 0)
        if fn == 0xAB770:
            arm.mem_write(b, pack('<i', 100))
            arm.mem_write(arm.reg_read(UC_ARM_REG_R2), pack('<i', -200))
        if fn == 0x275C8:
            music = b

    handles = hooks(arm, (0x7A88,0x95CF4,0xAB770,0x27584,0x275C8,0x11F98), service)
    for i in range(3072):
        special = i >= 2048
        music = 0
        slot, tick = i%16, i//3
        seed = rng.getrandbits(32)
        pos = [rng.randrange(-200000,200000) for _ in range(3)]
        radius = rng.choice([2000,8000,23000,110000,220000])
        player = [v+rng.randrange(-radius,radius) for v in pos]
        if i % 6 == 0:
            player = [pos[0]+10, pos[1]+4096, pos[2]]
        height, pitch = rng.randrange(9000), rng.randrange(90)
        opacity, visible, pursuit = rng.choice([1,2,12,30,31]), i&1, i>>1&1
        speed, cooldown, depth = rng.choice([0, 336]), rng.choice([0,1,30]), rng.choice([-1,0,1024,2048])
        rules = [i%3, rng.randrange(5), rng.randrange(5), rng.randrange(5)]
        scripted = int(i%7 == 0)
        room = rng.choice([0x2310,0x2300,0x6100,0x6110,0x6120,rng.randrange(0x8000)])
        choices = [rng.choice([0,0,2,5,9,100,115]) for _ in range(7)] + [3]
        if special:
            rules[0] = 4
            if i%4 == 0:
                player = [pos[0],pos[1]+16384+(i>>2&1),pos[2]]
        state = (c.c_int*37)(slot,*pos,*player,height,opacity,visible,pursuit,speed,cooldown,
                             *rules,tick,pitch,depth,seed,scripted,room,*choices)
        arm.mem_write(CTX,bytes(0x600))
        arm.mem_write(CTX,pack('<I',slot))
        arm.mem_write(CTX+0x1FC,pack('<I',model))
        arm.mem_write(model+24,pack('<I',height))
        arm.mem_write(CTX+700,pack('<8i',*pos,1000,2000,3000,0,speed))
        arm.mem_write(CTX+748,pack('<II6xHI',pursuit,visible,opacity,cooldown))
        arm.mem_write(FIELD+0x63A,pack('<H',pitch))
        arm.mem_write(FIELD+0x65C+slot*8,pack('<I4B',0,*rules))
        arm.mem_write(FIELD+0x73C+slot*16,pack('<8H',*choices))
        arm.mem_write(FIELD+0x37E4,pack('<3i',*player))
        arm.mem_write(FIELD+0x4820,pack('<I',scripted))
        arm.mem_write(FIELD+0x4896,bytes(2))
        arm.mem_write(SAVE+120,pack('<H',room))
        arm.mem_write(SAVE+0x1080,bytes(40))
        arm.mem_write(0x020D8DF0,pack('<I',tick))
        arm.mem_write(SAVE+0x1B7C,bytes(1))
        arm.mem_write(SAVE+0x88C+16*slot,bytes(16))
        call(0x020A7F58 if special else 0x020A70B4,CTX)
        goal = read(arm,CTX+684)
        expected = [read(arm,CTX+n,'i') for n in (700,704,708,712,716,720,688,696)]
        expected += [[0,FIELD+0x37E4,CTX+688].index(goal)]
        expected += [read(arm,CTX+n,'i') for n in (728,748,764,724)]
        expected += [read(arm,CTX+762,'h'),read(arm,CTX+752),read(arm,model,'H'),read(arm,CTX+568)&1]
        expected += [read(arm,model+n,'i') for n in (8,12,16)] + [read(arm,model+2,'H')]
        expected += [read(arm,CTX+n,'i') for n in (68,72,76)]
        expected += [read(arm,CTX+268,'H'),read(arm,FIELD+0x4896,'H'),c.c_int(seed).value,music]
        expected += [read(arm,SAVE+0x1080+n,'H') for n in (0,4,8,28,30)]
        expected += [read(arm,SAVE+0x88C+16*slot+n,'i') for n in (0,4,8)]
        expected.append(read(arm,SAVE+0x1B7C,'B'))
        before = state[:31]
        assert native.fieldSymbol(state, table)
        assert expected == state[:], (i,before,[(j,a,b) for j,(a,b) in enumerate(zip(state,expected)) if a!=b])
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 3,072 encounter symbol updates including battle variants")


def compare_archives(arm, call, native, rom):
    native.fieldArchive.restype = c.c_bool
    arm.mem_write(0x02089AF4, pack('<I', SAVE))
    path = c.create_string_buffer(64)
    state = (c.c_uint*2)()
    matched = 0
    maps = []
    for i in range(len(rom.files)):
        name = rom.filenames.filenameOf(i)
        if not name or not name.startswith('Apl_Kan/P'):
            continue
        base = int(name[9])*4096 + int(name[11])*256 + (ord(name[12])-97)*8
        maps.append(base)
        if base == 0x7310:
            name = 'Apl_Kan/P4A2a.bin'
        for location in range(base, base+8):
            for flags in (location, 0x8100):
                state[:] = 0x1300, 65
                arm.mem_write(SAVE+120, pack('<H6xI', *state))
                arm.mem_write(SAVE+0x874, pack('<H', location))
                descriptor = call(0x020957E0, flags)
                address = read(arm, descriptor+4)
                expected = bytes(arm.mem_read(address, len(name)+1))
                assert native.fieldArchive(flags, location, state, path), (flags, location)
                assert path.value == name.encode() and expected == path.value+b'\0'
                assert state[:] == [read(arm,SAVE+120,'H'), read(arm,SAVE+128)]
                matched += 1
    for flags in (0, 0x1500, 0x4130, 0x9000, 0x8000):
        assert not native.fieldArchive(flags, 0, state, path)
    assert matched == 57*16
    print(f"Matched {matched} direct and restored field archive lookups")

    arm.mem_write(0x020D8DF4, pack('<I', FIELD))
    rng = Random(0x9B9DC)
    handles = hooks(arm, (0x17344,), lambda fn, a, b: progress[a])
    checks = 0
    try:
        for base in maps:
            for i in range(128):
                flags = base + i%8 if i%2 else 0x8100
                progress = bytes([i])*640 if i < 2 else bytes(rng.getrandbits(1) for _ in range(640))
                arm.mem_write(SAVE+0x874, pack('<H', base))
                arm.mem_write(0x020D8DE0, b'\xff')
                call(0x0209B9DC, flags)
                expected = (read(arm, FIELD+0x4798), read(arm, 0x020D8DE0, 'B'))
                actual = divmod(native.fieldRoom(flags, base, progress), 256)
                assert actual == expected, (hex(base), i, actual, expected)
                checks += 1
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print(f"Matched {checks} progress-dependent room selections")


def compare_room_actors(arm, call, native, directory):
    from struct import unpack_from
    spawns = []
    def service(fn, a, b):
        if fn != 0xA60C:
            return
        params = read(arm,arm.reg_read(UC_ARM_REG_SP)+4)
        x,y,z,active,actor,target,slot,model = unpack_from('<3iIHHIH', arm.mem_read(params,26))
        assert active == 1 and slot == len(spawns)
        kind = (0x020C8B84,0x020C8D54,0x020C8EA8).index(b)
        spawns.append([kind,model,x,y,z,actor,target])
    handles = hooks(arm,(0xAA9D0,0xA60C),service)
    try:
        call(0x0209BB58)
        call(0x02098FA0,CTX)
    finally:
        for handle in handles:
            arm.hook_del(handle)
    models = read(arm,FIELD+0x1004)
    expected = [models]+[read(arm,FIELD+0x1008+4*i,'i') for i in range(models)]
    assert len(spawns) == read(arm,FIELD+0x1000)
    expected.append(len(spawns))
    for i,spawn in enumerate(spawns):
        base = FIELD+0x1058+96*i
        expected.extend(spawn)
        expected.extend(unpack_from('<3i',arm.mem_read(base+12,12)))
        args = read(arm,base+28)
        expected.append(args)
        expected.extend(read(arm,base+32+4*j,'i') for j in range(args))
    result = (c.c_int*900)()
    length = native.roomActors(bytes(directory),len(directory),result)
    assert length == len(expected) and result[:length] == expected, (length,expected[:30],result[:30])
    return len(spawns)


def compare_rooms(arm, call, native, rom):
    compare_archives(arm, call, native, rom)
    from struct import unpack_from
    from ndspy.lz10 import decompress

    def entry(data, index):
        start, length = unpack_from('<II', data, 32+8*index)
        return data[32+start:32+start+length]

    result = (c.c_int*(3+16*62))()
    native.roomEncounters.restype = c.c_bool
    assert not native.roomEncounters(b'', 0, 4, result)
    arm.mem_write(0x020D8DF4, pack('<I', FIELD))
    arm.mem_write(FIELD+12, pack('<I', CTX))
    arm.mem_write(CTX+8, pack('<I', 0x02200000))
    rooms = symbols = trigger_rooms = triggers = 0
    actors = actor_rooms = 0
    integrated = [0]*5
    angles = bytes(arm.mem_read(0x0207347C,258))
    trig = bytes(arm.mem_read(0x0206F47C,16384))
    native.runRoom.restype = c.c_bool
    for i, file in enumerate(rom.files):
        name = rom.filenames.filenameOf(i)
        if not name or not name.startswith('Apl_Kan/P'):
            continue
        file = bytes(file)
        for index in range(4, unpack_from('<I', entry(file, 0))[0]):
            raw = entry(file, index)
            if not raw or raw[0] != 16:
                continue
            directory = decompress(raw)
            header = entry(directory, 1)
            if len(header) == 56:
                assert native.runRoom(file,len(file),index,angles,trig,result), (name,index,result[:4])
                integrated[0] += 1
                for j in range(4):
                    integrated[1+j] += result[j]
            if len(header) == 56 and header[42] & 1:
                arm.mem_write(0x02200000, bytes(directory))
                arm.mem_write(FIELD+0x61C, bytes(header))
                actors += compare_room_actors(arm,call,native,directory)
                actor_rooms += 1
            if len(header) == 56 and header[42] & 32:
                arm.mem_write(0x02200000, bytes(directory))
                arm.mem_write(FIELD+0x61C, bytes(header))
                arm.mem_write(FIELD+0x3418, bytes(0x384))
                handles = hooks(arm, (0x17344,), lambda fn,a,b: int(a%3 == 1))
                try:
                    call(0x020AD128)
                finally:
                    for handle in handles:
                        arm.hook_del(handle)
                count = read(arm, FIELD+0x3418)
                assert native.roomTriggers(bytes(directory),len(directory),result) == count, (name,index,count)
                for slot in range(count):
                    expected = list(unpack_from('<13i',arm.mem_read(FIELD+0x341C+52*slot,52)))
                    expected.append(read(arm,FIELD+0x375C+4*slot))
                    assert result[14*slot:14*slot+14] == expected, (name,index,slot)
                trigger_rooms += 1
                triggers += count
            if len(header) != 56 or not header[42] & 16:
                continue
            arm.mem_write(0x02200000, bytes(directory))
            arm.mem_write(FIELD+0x654, bytes(0x1E8))
            call(0x0209C1E8)
            count = read(arm, FIELD+0x656, 'H')
            expected = [unpack_from('<H',header,52)[0], read(arm, FIELD+0x654, 'H'), count]
            for slot in range(count):
                expected.extend(unpack_from('<2h4B', arm.mem_read(FIELD+0x65C+8*slot, 8)))
                expected.extend(unpack_from('<8H', arm.mem_read(FIELD+0x73C+16*slot, 16)))
                expected.extend(unpack_from('<48H', arm.mem_read(FIELD+0x6DC, 96)))
            assert native.roomEncounters(file, len(file), index, result), (name,index)
            assert result[:len(expected)] == expected, (name,index)
            rooms += 1
            symbols += count
    assert (rooms, symbols) == (99,805)
    assert integrated[:4] == [180,411,415,805], integrated
    print(f"Ran 60 symbol frames in {integrated[0]} rooms with {integrated[4]} placements")
    print(f"Matched {actors} actor spawns across {actor_rooms} room entries")
    print(f"Matched {triggers} trigger records across {trigger_rooms} room entries")
    print(f"Matched {symbols} encounter definitions across {rooms} cartridge room entries")
