"""FieldMsg task sequencing and tile wipe timing."""
import ctypes as c
from itertools import product
from random import Random
from struct import pack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_R3
from scene_reference import CTX, SAVE, FIELD, hooks, read


def compare_wipe(arm, call, native):
    patterns = bytes(arm.mem_read(0x020D1BF4, 192))
    frames = pack("<176H", *range(176))
    handles = hooks(arm, [0x40290, 0x3BA10, 0x420C4], lambda *_: 0)
    arm.mem_write(CTX + 0x764, pack("<II", FIELD, FIELD+1024))
    arm.mem_write(FIELD, frames)
    for pattern, orientation in product(range(4), range(4)):
        variant = pattern + 64*orientation + (4 if orientation % 2 else 0)
        call(0x020C109C, CTX)
        for frame in range(128):
            done = call(0x020C0F08, CTX, variant, frame)
            call(0x020C0E10, CTX, int(bool(variant & 4)))
            tiles, state = (c.c_uint16*768)(), (c.c_uint8*145)()
            native.wipeTest(variant, frame, patterns, frames, tiles, state)
            assert bytes(state) == bytes(arm.mem_read(CTX+0x76C, 144)) + bytes([done]), (variant, frame)
            assert bytes(tiles) == arm.mem_read(FIELD+1024, 1536), (variant, frame)
            if done:
                break
        assert done
    for handle in handles:
        arm.hook_del(handle)
    print("Matched all 16 field-message wipe patterns and orientations through completion")


def compare_event_scripts(arm, call, native, rom):
    overlay = bytes(rom.loadArm9Overlays()[1].data)
    offsets = bytes(rom.loadArm9().sections[0].data[0x5F8B8:])
    localized = bytes(rom.getFileByName('PackData/_out_US.pck'))
    dest = CTX+0x8000
    def service(fn,a,b):
        if fn == 0x1E184:
            index = arm.reg_read(UC_ARM_REG_R3)
            start, end = unpack_from('<II',offsets,4*index)
            if read(arm,CTX+0xDF0) == 3:
                arm.mem_write(CTX+0xC000,localized[start:end])
                return CTX+0xC000
            arm.mem_write(CTX+0x4000,localized[start:end])
            return CTX+0x4000
        if fn == 0x1FBD0:
            assert 0 < b <= 0x4000
            return dest
        if fn == 0x790:  # BIOS RLUnComp
            length = read(arm,a) >> 8
            assert read(arm,a,'B') == 48 and b == dest
            pos = a+4
            data = bytearray()
            while len(data) < length:
                code = read(arm,pos,'B')
                pos += 1
                if code >= 128:
                    data.extend(arm.mem_read(pos,1)*(code-125))
                    pos += 1
                else:
                    data.extend(arm.mem_read(pos,code+1))
                    pos += code+1
            assert len(data) == length
            arm.mem_write(dest,bytes(data))
    handles = hooks(arm,(0x1E184,0x1FBD0,0x790,0x1FB50,0xC0AF0,0x2F5C),service)
    arm.mem_write(0x02089AF4,pack('<I',SAVE))
    arm.mem_write(SAVE+0x1C60,bytes(4))
    out = (c.c_uint8*0x4000)()
    def load(event, source=localized):
        return native.loadFieldScript(overlay,len(overlay),offsets,len(offsets),
                                      source,len(source),event,out,len(out))
    scripts = []
    try:
        for event in range(627):
            arm.mem_write(CTX,bytes(0x1000))
            arm.mem_write(CTX+12,pack('<H',event))
            call(0x020C0104,CTX)
            size = load(event)
            assert size == read(arm,CTX+0x4000)>>8 and size > 0
            script = bytes(out[:size])
            assert script == arm.mem_read(read(arm,CTX+0xDE8),size), event
            scripts.append(script)
        assert not load(627) and not load(0,b'')
        compare_lines(arm,call,native,overlay,offsets,localized,rom)
        replay_events(arm,call,native,overlay,offsets,localized,scripts)
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print(f"Matched {len(scripts)} field event scripts ({sum(map(len,scripts))} bytes)")
    return scripts


def compare_lines(arm,call,native,overlay,offsets,localized,rom):
    main = bytes(rom.loadArm9().sections[0].data)
    pack_data = bytes(rom.getFileByName('PackData/_out.pck'))
    pack_index = main[0x69584:0x6EEF4]
    native.measureDialogue.restype = c.c_bool
    metrics = (c.c_uint32*3)()
    previous = bytes(arm.mem_read(0x0208A80C,8))
    for page in range(2):
        resource = unpack_from('<I',main,0x6EEF4+4*page)[0]
        first,last = unpack_from('<II',pack_index,4*resource)
        address = CTX+0x10000+page*512
        arm.mem_write(address,pack_data[first:last])
        arm.mem_write(0x0208A80C+4*page,pack('<I',address))
    # Run the original text selector in window mode 3 to skip portrait setup.
    arm.mem_write(CTX,bytes(0x1000))
    arm.mem_write(CTX+0xDB0,pack('<I',3))
    arm.mem_write(CTX+0xDE8,pack('<I',CTX+0x2000))
    start = c.c_uint32()
    banks = lines = 0
    for event in range(627):
        file = read(arm,0x020D2F24 + 4*event)
        arm.mem_write(CTX+0xF44,pack('<H',event))
        def select(index):
            return native.fieldLine(overlay,len(overlay),offsets,len(offsets),localized,
                                    len(localized),event,index,c.byref(start))
        if file == 0xffffffff:
            assert select(0) == -1
            continue
        banks += 1
        begin,end = unpack_from('<II',offsets,4*file)
        codes = unpack_from(f'<{(end-begin)//2}H',localized,begin)
        position = index = 0
        while position < len(codes):
            arm.mem_write(CTX+0xDF0,pack('<I',3))
            arm.mem_write(CTX+0x2000,pack('<II',0,index))
            call(0x020C6010,CTX)
            # Unindexed trailing strings can follow the last referenced line.
            if read(arm,CTX+0xEF8,'H') != position:
                break
            length = codes.index(0xffff,position) - position
            assert select(index) == length and start.value == position, (event,index)
            raw = localized[begin+2*position:begin+2*(position+length)]
            assert native.measureDialogue(pack_index,len(pack_index),pack_data,len(pack_data),
                                          raw,len(raw),metrics), (event,index)
            text = read(arm,CTX+0xEF4)+position*2
            expected = [call(fn,text) for fn in (0x020C6F4C,0x020C6E20,0x020C6F00)]
            assert metrics[:] == expected, (event,index,metrics[:],expected)
            position += length + 1
            index += 1
            lines += 1
        assert select(index) == -1, event
    arm.mem_write(0x0208A80C,previous)
    print(f"Matched {lines} indexed dialogue lines and font metrics in {banks} event files")


def replay_events(arm,call,native,overlay,offsets,localized,scripts):
    supported = {7,8,9,10,12,13,14,15,16,17,18,19,20,21,32,33,37,38,39,41,42,43,44,45,49,50,51,52,53,54}
    def dispatch(uc,pc,size,data):
        nonlocal external
        opcode = uc.reg_read(UC_ARM_REG_R0)
        if opcode in (0,1) and read(arm,CTX+0xDF0) < 4:
            return
        if opcode not in supported:
            external = True
            uc.reg_write(UC_ARM_REG_R0,1)
            uc.reg_write(UC_ARM_REG_PC,0x020C1378)
    def service(fn,a,b):
        nonlocal audio
        if fn == 0x7A88:
            return 17
        if fn == 0x274F8:
            return 0xffffffff
        if fn not in audio_ids:
            return
        if fn == 0x2752C:
            a,b = arm.reg_read(UC_ARM_REG_R2),0
        elif fn == 0x27510:
            a,b = b,arm.reg_read(UC_ARM_REG_R2)
        elif fn == 0x27584:
            b = 0
        audio = (audio*31 + audio_ids[fn]*65537 + a*257 + b) & 0xffffffff
    audio_ids = {0x2752C:1,0x27510:2,0x27544:3,0x27584:4,0x275C8:5,0x27630:6}
    handles = hooks(arm,(*audio_ids,0x274F8,0xC532C,0x7A88,0xC701C,0xC69A0,0xC7E10,
                          0x1BA10,0x1AF48,0xC787C,0xC85A8,0xC6A50,0xC6FE4,
                          0x1DB2C,0x40290,0x420C4,0x3B650,0x1DFE0,0xC8520,0xC6A74),service)
    handles.append(arm.hook_add(UC_HOOK_CODE,dispatch,begin=0x020C1368,end=0x020C1368))
    arm.ctl_remove_cache(0x020C12C4,0x020C13D4)
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    out = (c.c_uint32*(1024*52))()
    total = finished = jumps = lines = 0
    dialogue_states = set()
    try:
        for event,script in enumerate(scripts):
            for flags in (0,0xffffffff):
                count = native.replayFieldEvent(overlay,len(overlay),offsets,len(offsets),
                                                localized,len(localized),event,flags,out)
                assert count > 0, (event,flags,count)
                arm.mem_write(CTX,bytes(0x1000))
                arm.mem_write(CTX+0xDE8,pack('<I',CTX+0x8000))
                arm.mem_write(CTX+0xF44,pack('<H',event))
                arm.mem_write(CTX+0x8000,script)
                arm.mem_write(CTX+0xF18,pack('<I',2))
                arm.mem_write(SAVE,bytes(0x900))
                arm.mem_write(SAVE+8,pack('<I',flags)*20)
                arm.mem_write(FIELD+0x37A4,bytes(128))
                arm.mem_write(FIELD+0x4838,bytes(100))
                arm.mem_write(0x020847C8,bytes(4))
                arm.mem_write(0x020847F8,bytes(4))
                alpha = 0
                for i in range(count):
                    external = False
                    audio = 0
                    live = call(0x020C12C4,CTX)
                    expected = [read(arm,CTX+0xF44,'H')]
                    expected.extend(unpack_from('<II4xII',arm.mem_read(CTX+0xDEC,20)))
                    expected += [read(arm,FIELD+0x4896,'H'),read(arm,SAVE+4,'H'),
                                 int(not live),int(external),audio,read(arm,FIELD+0x4838),
                                 read(arm,FIELD+0x4892,'H')]
                    expected.extend(unpack_from('<20I',arm.mem_read(SAVE+8,80)))
                    layout = arm.mem_read(CTX+0xD90,0x1A0)
                    expected.extend(unpack_from('<I',layout,n-0xD90)[0] for n in (
                        0xDB0,0xDAC,0xDC4,0xDB8,0xDC8,0xDCC,0xF2C,0xEFC,0xDB4,0xF28,0xD90,0xD94))
                    expected.extend(unpack_from('<h',layout,n-0xD90)[0] & 0xffffffff
                                    for n in (0xE3C,0xE40,0xE3E,0xE3A))
                    expected.extend([read(arm,0x020847C8),read(arm,0x020847F8)])
                    expected.append(read(arm,CTX+0xF18))
                    expected.append(read(arm,CTX+0xEF8,'H')+1 if read(arm,CTX+0xEF4) else 0)
                    actual = out[52*i:52*(i+1)]
                    assert actual == expected, (event,flags,i,[(j,a,b) for j,(a,b) in
                                                enumerate(zip(actual,expected)) if a!=b])
                    if expected[10] == 1:
                        alpha += (alpha < expected[11]) - (alpha > expected[11])
                        arm.mem_write(FIELD+0x4894,pack('<H',alpha))
                    total += 1
                finished += int(not live or expected[5] != 0)
                lines += int(bool(expected[-1]))
                if expected[-1] and external and expected[2] == 4:
                    dialogue_states.add(bytes(arm.mem_read(CTX,0x1000)))
                jumps += int(expected[0] != event)
    finally:
        for handle in handles:
            arm.hook_del(handle)
        arm.ctl_remove_cache(0x020C12C4,0x020C13D4)
    print(f"Matched {total} field script frames, {finished} endings or exits, {jumps} redirected runs")
    print(f"Matched {lines} dialogue line selections")
    check_portrait_skips(arm,call,dialogue_states)


def check_portrait_skips(arm,call,states):
    # Probe the handlers individually. Intervening drawing phases still
    # belong to the host, so this does not advance the replay's frame count.
    assert states
    handlers = [(4,0x020C55A8),(6,0x020C4C6C),(9,0x020C288C)]
    for state in states:
        arm.mem_write(CTX,state)
        assert read(arm,CTX+0xDB0) == 3 or read(arm,CTX+0xDB4) == 1
        for phase,handler in handlers:
            arm.mem_write(CTX+0xDF0,pack('<I',phase))
            assert call(handler,CTX) == 0xffffffff
            assert read(arm,CTX+0xDF0) == phase+1
    print(f"Checked immediate portrait transitions in {len(states)} dialogue states")


def compare_field_commands(arm,call,native):
    overlay = bytes(arm.mem_read(0x020957E0,0x403CC))
    actor,stream = CTX+0x2000,CTX+0x2200
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    arm.mem_write(0x02089AF4,pack('<I',SAVE))
    def service(fn,a,b):
        nonlocal log
        if fn == 0x7A88:
            return 17
        if fn == 0x27544:
            log = log*100+a*31+b
        if fn == 0x172F8:
            log = log*100+a%100
    handles = hooks(arm,(0x27544,0x172F8,0xC532C,0x7A88,0xC701C,0xC13D4,
                         0xC69A0,0xC7E10,0x1FB50,0x1BA10,0x1AF48,0x274F8,0x275C8,0x27630),service)
    total = 0
    try:
        for op,limit in [(54,11),(49,16),(50,25),(53,2),(32,4),(33,1),(10,32),
                         (51,2),(19,1),(12,256),(52,64)]:
            for arg in range(limit):
                ident = unpack_from('<H',overlay,0x020D1D7C-0x020957E0+arg*32)[0] if op == 54 else 3
                param = ident+(arg<<16) if op == 53 else arg
                data = pack('<6I',9,0,op,param,33,0)
                if op == 52:
                    if arg < 32:
                        data = pack('<4I',52,arg+1,33,0)
                    else:
                        data = pack('<8I',52,1<<24,10,arg-32,52,2<<24,33,0)
                arm.mem_write(FIELD+0xD8,pack('<iii',1234,-4567,8901))
                arm.mem_write(FIELD+0x620,pack('<i',19))
                arm.mem_write(CTX,bytes(0x1000))
                arm.mem_write(CTX+0xDE8,pack('<I',stream))
                arm.mem_write(CTX+0xF44,pack('<H',156))
                arm.mem_write(CTX+0xF18,pack('<I',2))
                arm.mem_write(stream,data)
                arm.mem_write(actor,bytes(160))
                arm.mem_write(actor,pack('<I',actor))
                arm.mem_write(actor+96,pack('<I12xH',1,ident))
                arm.mem_write(FIELD+0x37A4,pack('<I',actor))
                arm.mem_write(FIELD+0x37AC,bytes(80))
                arm.mem_write(FIELD+0x4896,bytes(2))
                arm.mem_write(FIELD+0x4838,bytes(4))
                arm.mem_write(FIELD+0x4892,bytes(4))
                arm.mem_write(SAVE+4,bytes(2))
                arm.mem_write(SAVE+0x87C,bytes(2))
                out = (c.c_int*(1024*35))()
                frames = native.fieldCommands(data,len(data),overlay,len(overlay),ident,1024,out)
                assert frames > 0, (op,arg,frames)
                for i in range(frames):
                    log = 0
                    live = call(0x020C12C4,CTX)
                    expected = [read(arm,CTX+n,'i') for n in (0xDEC,0xDF0,0xDF8,0xDFC,0xE1C)]
                    expected += [read(arm,FIELD+0x4896,'H'),read(arm,SAVE+4,'H'),log]
                    expected += [read(arm,actor+n,'i') for n in (96,92,44,48,52)]
                    expected += [read(arm,actor+n,'H') for n in (116,126,128)]
                    expected += list(unpack_from('<4iH',arm.mem_read(FIELD+0x37AC,18)))
                    expected += list(unpack_from('<5iHH',arm.mem_read(FIELD+0x37C0,24)))
                    expected += [read(arm,SAVE+0x87C,'H')]
                    expected += [read(arm,FIELD+0x4838),read(arm,FIELD+0x4892,'H'),int(not live)]
                    expected.append(read(arm,CTX+0xF18))
                    expected.extend([read(arm,CTX+0xE24),read(arm,CTX+0xE38,'H')])
                    actual = out[i*35:i*35+35]
                    assert actual == expected, (op,arg,i,[(j,a,b) for j,(a,b) in enumerate(zip(actual,expected)) if a!=b])
                    total += 1
                assert expected[5] or not live
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print(f"Matched {total} nested field command frames through camera, actor and battle requests")


def compare_messages(arm, call, native, rom):
    compare_event_scripts(arm,call,native,rom)
    compare_field_commands(arm,call,native)
    rng = Random(0xBF6F4)
    patterns = bytes(arm.mem_read(0x020D1BF4, 192))
    marks = {0x99844: 1, 0x997D4: 2, 0xC0850: 3, 0x9A27C: 4, 0xC0264: 5, 0xC01E0: 6,
             0xC0104: 7, 0xC00CC: 8, 0xC00A4: 9, 0xC007C: 10, 0xBFD2C: 13,
             0xBFCD4: 14, 0xBFCB4: 15, 0xBFC94: 16, 0xBFC68: 17}

    def service(fn, a, b):
        nonlocal trace
        if fn == 0x7A88:
            return 17
        if fn == 0x2C1C:
            return
        mark = (11 if b else 12) if fn == 0xC0E10 else marks[fn]
        if mark in (5, 6, 7, 8, 9, 10, 13, 14, 15, 16, 17):
            arm.mem_write(CTX+32, pack("<I", step+1))
        trace = trace * 31 + mark
        return 1

    handles = hooks(arm, [*marks, 0x7A88, 0x2C1C, 0xC0E10], service)
    arm.mem_write(0x020D8DF4, pack("<I", FIELD))
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(FIELD+24, pack("<I", CTX))
    for i in range(1230):
        scene, step = (5, i % 41) if i % 41 < 27 else (12, i % 41 - 27)
        frame = rng.choice([0, 1, 16, 17])
        light = rng.choice([0, -16, -1, -4, -14])
        top, bars, keep = [rng.randrange(2) for _ in range(3)]
        delay = int(rng.randrange(8) == 0)
        event = rng.choice([65535, 65534]) if step == 0 else 123
        trace = 0
        arm.mem_write(CTX, bytes(0xf48))
        arm.mem_write(CTX, pack("<IIIH", 0x02099844, 0x020997D4, FIELD, event))
        arm.mem_write(CTX+28, pack("<iI4xI", light, step, delay))
        arm.mem_write(CTX+84, pack("<I", keep))
        arm.mem_write(CTX+0xDF8, pack("<II", frame, 3))
        arm.mem_write(CTX+0xE42, pack("<H", bars))
        arm.mem_write(CTX+0xF38, pack("<III", 0x02099844, 0x020997D4, FIELD))
        arm.mem_write(SAVE+122, pack("<H", scene))
        arm.mem_write(FIELD+0x4838, pack("<I", bars))
        arm.mem_write(FIELD+0x4892, pack("<HH", 0, 12))
        arm.mem_write(0x020847B4, pack("<I", 12))
        arm.mem_write(0x020847C8, pack("<i44xi", 16, 16))
        arm.mem_write(0x020D8DF0, pack("<I", top))
        live = call(0x020BF6F4, 0, FIELD)
        data = (c.c_int*14)(scene, step, frame, light, top, bars, keep, delay, event)
        native.fieldMessage(data, patterns)
        expected = [live, read(arm, CTX+32), read(arm, CTX+0xDF8), read(arm, CTX+28, "i"),
                    read(arm, 0x020847C8, "i"), read(arm, 0x020847F8, "i"),
                    read(arm, FIELD+0x4838), read(arm, FIELD+0x4892, "H"),
                    read(arm, FIELD+0x4894, "H"), read(arm, CTX+40), read(arm, 0x020847B4),
                    trace, read(arm, CTX+0xDFC), read(arm, SAVE+122, "H")]
        assert data[:] == expected, (i, scene, step, data[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,230 FieldMsg updates across both routes")
