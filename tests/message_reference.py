"""FieldMsg task sequencing and tile wipe timing."""
import ctypes as c
from itertools import product
from random import Random
from struct import pack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)
from scene_reference import CTX, SAVE, FIELD, hooks, read



def unlz10(data):
    """BIOS LZ77UnComp, for resources the replay loads into memory."""
    assert data[0] == 0x10
    length = int.from_bytes(data[1:4],'little')
    out = bytearray()
    pos = 4
    while len(out) < length:
        flags = data[pos]
        pos += 1
        for bit in range(7,-1,-1):
            if len(out) >= length:
                break
            if flags >> bit & 1:
                pair = data[pos] << 8 | data[pos+1]
                pos += 2
                for _ in range((pair >> 12) + 3):
                    out.append(out[-(pair & 0xfff) - 1])
            else:
                out.append(data[pos])
                pos += 1
    return bytes(out[:length])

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
        replay_events(arm,call,native,overlay,offsets,localized,scripts,rom)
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


def replay_events(arm,call,native,overlay,offsets,localized,scripts,rom):
    # Every command except 28 and 31, which no script uses.
    supported = set(range(56)) - {28,31}
    main = bytes(rom.loadArm9().sections[0].data)
    pack_data = bytes(rom.getFileByName('PackData/_out.pck'))
    pack_index = main[0x69584:0x6EEF4]
    fonts = bytes(arm.mem_read(0x0208A80C,0x80))
    # Install the two pages of font 0: widths at 0208A80C, offsets at 0208A84C.
    for table,files in ((0x0208A80C,(0x7A5,0x7A7)),(0x0208A84C,(0x7B4,0x7B6))):
        for page,resource in enumerate(files):
            first,last = unpack_from('<II',pack_index,4*resource)
            address = CTX+0x10000+(table-0x0208A80C)*16+page*512
            assert last-first <= 512
            arm.mem_write(address,pack_data[first:last])
            arm.mem_write(table+4*page,pack('<I',address))
    def dispatch(uc,pc,size,data):
        nonlocal external
        opcode = uc.reg_read(UC_ARM_REG_R0)
        if opcode not in supported:
            external = True
            uc.reg_write(UC_ARM_REG_R0,1)
            uc.reg_write(UC_ARM_REG_PC,0x020C1378)
    def mark(kind,a=0,b=0,c=0):
        nonlocal text
        text = (((text*31 + kind)*31 + a)*31 + b) & 0xffffffff
        text = (text*31 + c) & 0xffffffff
    def stack(index):
        return read(arm,arm.reg_read(UC_ARM_REG_SP)+4*index)
    def signed(value):
        return value - (1 << 32) if value & 0x80000000 else value
    def portrait_service(fn,a,b,r2,r3):
        # Portrait resources get handles that identify their slot.
        if fn == 0x1DFE0:
            destination = read(arm,0x02089CF0+0x1C)
            if destination != 0x05000200:
                mark(6,r3,(destination-0x05000200)//32)
            return
        if fn == 0x1DB2C:
            if 0x020C5970 <= arm.reg_read(UC_ARM_REG_LR) < 0x020C5BAC:
                # 020C5970 loads into the first vacant slot.
                slot = [read(arm,CTX+0xE60+60*n,'B') for n in range(2)].index(255)
                mark(9,slot,r3)
                return 0x02380000 + r3*0x100
            return
        if fn == 0x1FBD0:
            # Script loads keep the outer allocator. Portrait fades get their own buffer.
            if 0x020C4000 <= arm.reg_read(UC_ARM_REG_LR) < 0x020C4C20:
                return CTX+0x20000
            if 0x020127E8 <= arm.reg_read(UC_ARM_REG_LR) < 0x02012930:
                return CTX+0x20100  # blank record for the fossil search
            return CTX+0x8000
        if fn == 0x1FB50:
            for slot in range(2):
                if b and read(arm,CTX+0xE48+4*slot) == b:
                    mark(10,slot)
            return
        if fn == 0x1DC7C:
            first,last = unpack_from('<II',pack_index,4*r3)
            arm.mem_write(stack(0),unlz10(pack_data[first:last]))
            return
        if fn in (0x1ADD0,0x1AE4C):
            assert (r2,r3,stack(0)) == (0xffffff9c,0xffffff9c,192)
            mark(7,stack(1),int(fn == 0x1ADD0))
            sprite = 0x023A0000 if fn == 0x1ADD0 else a
            arm.mem_write(sprite+0x14,pack('<ii',-100 << 16,-100 << 16))
            return sprite
        if fn == 0x1B0F8:
            return mark(8)
        if fn == 0x1B880:
            row,x,y = stack(1),signed(r3),signed(stack(0))
            slot = (row-8)//4
            assert r2 == read(arm,CTX+0xE48+4*slot)
            portrait = read(arm,CTX+0xE60+60*slot,'B')
            expression = read(arm,CTX+0xE61+60*slot,'B')
            assert stack(3) == read(arm,read(arm,0x020D5788+4*portrait)+8*expression)
            mark(11,slot,x & 0xffffffff,y & 0xffffffff)
            return 0x02390000 + slot*0x100
        if fn == 0x1B8F4:
            slot = (a-0x02390000)//0x100
            assert r2 == read(arm,CTX+0xE48+4*slot) and stack(1) == 8+4*slot
            record = CTX+0xE5C+60*slot
            portrait,expression,talking = unpack_from('<3B',arm.mem_read(record+4,3))
            animation = read(arm,read(arm,0x020D5788+4*portrait)+4*(2*expression+(talking != 0)))
            assert stack(3) == animation
            mark(17,slot,r3,stack(0))
            return mark(17,int(talking != 0))
        if fn == 0x1B728:
            mark(12,(a-0x02390000)//0x100,b,r2)
            return mark(12,r3)
        if fn == 0x1BB94:
            return mark(15,(a-0x02390000)//0x100)
        if fn == 0x6424:
            if b >= 0x05000300:  # (channel, destination, source, size)
                assert (a,r3) == (7,128)
                h = 0
                for color in unpack_from('<64H',arm.mem_read(r2,128)):
                    h = (h*31 + color) & 0xffffffff
                mark(14,(b-0x05000200)//32,h)
            return
        if fn == 0x41C90:
            raise AssertionError('portrait panic')
    portrait_fns = (0x1DFE0,0x1DB2C,0x1FBD0,0x1FB50,0x1DC7C,0x1ADD0,0x1AE4C,0x1B0F8,0x1B880,
                    0x1B8F4,0x1B728,0x1BB94,0x6424,0x41C90)
    def service(fn,a,b):
        nonlocal audio
        r2,r3 = arm.reg_read(UC_ARM_REG_R2),arm.reg_read(UC_ARM_REG_R3)
        if fn in portrait_fns:
            return portrait_service(fn,a,b,r2,r3)
        if fn == 0x203E4:
            return mark(1,b,r2,r3)
        if fn == 0x201A4:
            return mark(2)
        if fn == 0xC75E4:
            return mark(3,b,r2,r3)
        if fn == 0xC750C:
            return mark(4,b)
        if fn == 0xC6CC0:
            if b == 0:
                return mark(5)
            # 020C4C6C draws the name of the portrait whose record is in r1.
            assert r3 == 1 and r2 == 0x023B0000
            return mark(16,(b-CTX-0xE5C)//60)
        if fn in (0xC6410,0xC6490):
            assert b in (0,1) or r2 == 0x023B0000
            return
        if fn == 0xC6E64:
            return 0x023B0000
        if fn == 0x1101C:  # no touch
            return 0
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
        elif fn == 0x2751C:
            a,b = b,0
        elif fn == 0x27584:
            b = 0
        audio = (audio*31 + audio_ids[fn]*65537 + a*257 + b) & 0xffffffff
    audio_ids = {0x2752C:1,0x27510:2,0x2751C:2,0x27544:3,0x27584:4,0x275C8:5,0x27630:6}
    handles = hooks(arm,(*audio_ids,0x274F8,0x7A88,0xC701C,0xC69A0,0xC7E10,
                          0x1BA10,0x1AF48,0xC787C,0xC85A8,0xC6A50,
                          0x40290,0x420C4,0x3B650,0xC8520,0xC6A74,
                          0x203E4,0x201A4,0xC75E4,0xC750C,0xC6CC0,0xC6410,0xC6490,0xC6E64,0x1101C,
                          *portrait_fns),service)
    handles.append(arm.hook_add(UC_HOOK_CODE,dispatch,begin=0x020C1368,end=0x020C1368))
    arm.ctl_remove_cache(0x020C12C4,0x020C13D4)
    arm.mem_write(0x020D8DF4,pack('<I',FIELD))
    width = 89
    out = (c.c_uint32*(4096*width))()
    total = finished = jumps = lines = drawn = entered = left = 0
    answers = [0,0]
    shaken = 0
    try:
        for event,script in enumerate(scripts):
            for flags in (0,0xffffffff):
                count = native.replayFieldEvent(overlay,len(overlay),offsets,len(offsets),
                                                localized,len(localized),pack_index,len(pack_index),
                                                pack_data,len(pack_data),event,flags,out)
                assert count > 0, (event,flags,count)
                arm.mem_write(CTX,bytes(0x1000))
                arm.mem_write(CTX+0xDE8,pack('<I',CTX+0x8000))
                arm.mem_write(CTX+0xF44,pack('<H',event))
                arm.mem_write(CTX+0x8000,script)
                arm.mem_write(CTX+0xF18,pack('<I',2))
                for slot in range(2):  # 020C5C98 marks both portrait slots vacant
                    arm.mem_write(CTX+0xE60+60*slot,b'\xff\xff')
                arm.mem_write(CTX+0xE50,pack('<I',0x7000))  # 020C6B4C slide speed
                arm.mem_write(0x020D8F14,bytes(8))  # portrait jitter
                arm.mem_write(SAVE,bytes(0x900))
                arm.mem_write(SAVE+4,pack("<H",0xFFFE))  # 020C005C sets it before the script
                arm.mem_write(SAVE+8,pack('<I',flags)*20)
                arm.mem_write(SAVE+0x58,bytes([int(flags != 0)])*8)
                arm.mem_write(SAVE+0x1504,bytes([2])*(80+35))
                arm.mem_write(SAVE+0x12E8,b''.join(
                    pack('<HBB',i+1,i,i & 1) if i < (99 if flags else 5) else bytes(4)
                    for i in range(99)))
                arm.mem_write(SAVE+0x154C,bytes(8))
                for record in range(7):
                    arm.mem_write(SAVE+0x1126+64*record,pack('<HH',1,9))
                arm.mem_write(SAVE+0x1578,bytes(1))
                arm.mem_write(SAVE+0x15FC,pack('<HH',3,7))
                arm.mem_write(FIELD+0x48BB,bytes(1))
                arm.mem_write(SAVE+120,pack('<H',5))
                arm.mem_write(SAVE+132,pack('<3i',11,12,13))
                arm.mem_write(SAVE+0x87C,pack('<H',14))
                arm.mem_write(SAVE+0x888,pack('<H',15))
                arm.mem_write(FIELD+0x37A4,bytes(128))
                arm.mem_write(FIELD+0x4838,bytes(100))
                arm.mem_write(FIELD+0x37E4,pack('<3i',0x12345,-0x2345,0x3456))  # player
                arm.mem_write(FIELD+0x4898,pack('<H',0x4567))
                arm.mem_write(0x020847C8,bytes(4))
                arm.mem_write(0x020847F8,bytes(4))
                alpha = 0
                text = previous_text = 0
                bound = False
                shown = [255,255]
                waiting = None
                for i in range(count):
                    external = False
                    audio = 0
                    # A every fifth frame and right on the pad every seventh.
                    arm.mem_write(0x02084542,pack('<H',int(i % 5 == 2) | 16*int(i % 7 == 3)))
                    # Fossil records take four flag bits from uninitialised stack.
                    # Clear it to match the native version's zeros.
                    arm.mem_write(0x023FE000,bytes(0x1000))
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
                    cursor = expected[-1]
                    expected.extend(unpack_from('<2I',arm.mem_read(CTX+0xF04,8)))
                    expected.extend([read(arm,CTX+0xF1C),read(arm,CTX+0xF20),read(arm,CTX+0xE04),
                                     read(arm,CTX+0xE0C),text])
                    for slot in range(2):
                        record = CTX+60*slot
                        expected.extend([read(arm,record+0xE60,'B'),read(arm,record+0xE61,'B'),
                                         read(arm,record+0xE68),read(arm,record+0xE70),
                                         read(arm,record+0xE74),
                                         int(read(arm,CTX+0xE48+4*slot) != 0),
                                         int(read(arm,record+0xE5C) != 0),
                                         read(arm,CTX+0xED4+16*slot,'H')])
                        sprite = read(arm,record+0xE5C)
                        position = unpack_from('<ii',arm.mem_read(sprite+0x34,8)) if sprite else (0,0)
                        expected.extend((v >> 16) & 0xffffffff for v in position)
                    expected.extend(unpack_from('<2I',arm.mem_read(CTX+0xF30,8)))
                    expected.extend(read(arm,CTX+0xDD2+4*n,'H') for n in range(4))
                    stock = 0
                    for count in arm.mem_read(SAVE+0x1504,72) + arm.mem_read(SAVE+0x1554,35):
                        stock = (stock*31 + count) & 0xffffffff
                    for fossil in range(99):
                        for value in unpack_from('<HBB',arm.mem_read(SAVE+0x12E8+4*fossil,4)):
                            stock = (stock*31 + value) & 0xffffffff
                    for bits in unpack_from('<2I',arm.mem_read(SAVE+0x154C,8)):
                        stock = (stock*31 + bits) & 0xffffffff
                    for record in range(7):
                        for value in unpack_from('<HH',arm.mem_read(SAVE+0x1126+64*record,4)):
                            stock = (stock*31 + value) & 0xffffffff
                    for value in (*unpack_from('<HH',arm.mem_read(SAVE+0x15FC,4)),
                                  read(arm,SAVE+0x1578,'B'),read(arm,FIELD+0x48BB,'B'),
                                  read(arm,SAVE+120,'H'),*unpack_from('<3I',arm.mem_read(SAVE+132,12)),
                                  read(arm,SAVE+0x87C,'H'),read(arm,SAVE+0x888,'H')):
                        stock = (stock*31 + value) & 0xffffffff
                    expected.append(stock)
                    flash = read(arm,CTX+0xDE4)
                    if flash:
                        x,y = unpack_from('<ii',arm.mem_read(flash+0x14,8))
                        expected.extend([1,(x >> 16) & 0xffffffff,(y >> 16) & 0xffffffff])
                    else:
                        expected.extend([0,0,0])
                    if flash and read(arm,CTX+0xDF8) > 12:
                        # The slide reads its last three offsets from the stack.
                        expected[-2:] = out[width*i+width-2:width*(i+1)]
                    actual = out[width*i:width*(i+1)]
                    assert actual == expected, (event,flags,i,[(j,a,b) for j,(a,b) in
                                                enumerate(zip(actual,expected)) if a!=b])
                    if expected[10] == 1:
                        alpha += (alpha < expected[11]) - (alpha > expected[11])
                        arm.mem_write(FIELD+0x4894,pack('<H',alpha))
                    total += 1
                    drawn += int(text != previous_text)
                    previous_text = text
                    lines += int(bound and not cursor)
                    bound = bool(cursor)
                    ids = [read(arm,CTX+0xE60+60*slot,'B') for slot in range(2)]
                    entered += sum(a == 255 != b for a,b in zip(shown,ids))
                    left += sum(a != 255 == b for a,b in zip(shown,ids))
                    shown = ids
                    shaken += any(read(arm,CTX+0xED4+16*n,'H') and ids[n] != 255 for n in range(2))
                    # A prompt waits in phase 15 and answers by loading another event.
                    if waiting is not None and expected[0] != waiting[0]:
                        answers[waiting[1]] += 1
                    waiting = (expected[0],expected[3]) if expected[2] == 15 else None
                finished += int(not live or expected[5] != 0)
                jumps += int(expected[0] != event)
    finally:
        for handle in handles:
            arm.hook_del(handle)
        arm.ctl_remove_cache(0x020C12C4,0x020C13D4)
        arm.mem_write(0x0208A80C,fonts)
    print(f"Matched {total} field script frames, {finished} endings or exits, {jumps} redirected runs")
    print(f"Matched {lines} completed dialogue lines and {drawn} frames of typed text")
    print(f"Matched {entered} portrait entrances, {left} exits and {shaken} frames of shaking")
    print(f"Matched {answers[0]} first and {answers[1]} second answers to prompts")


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
