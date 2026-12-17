"""Overlay 6 microphone calibration and gain slider."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC, UC_ARM_REG_LR
from dialog_reference import CTX, SAVE, GLOBAL

SPRITES = 0x02150000
OPTIONS = CTX + 0x1C9C


class MeterProbe(c.Structure):
    _fields_ = [("peaks", c.c_int*8), ("next", c.c_int), ("level", c.c_int),
                ("x", c.c_int*8), ("width", c.c_int*8)]


def compare_meter(arm, call, native):
    rng = Random(612)
    meter = OPTIONS+0xDC
    widths = {0x020CC298: 32, 0x020CC1B8: 16, 0x020CC2A8: 8}
    for i in range(1,8):
        ptr = unpack("<I", arm.mem_read(0x020D8CFC+i*4, 4))[0]
        if i > 1:
            widths[ptr] = i
    arm.mem_write(meter+0x54, pack("<8I", *(SPRITES+64*j for j in range(8))))
    levels = set()
    for i in range(768):
        p = MeterProbe()
        p.next = i%8
        if i < 192:
            # Construct a history with the exact average needed for this
            # pixel. Mix silence with valid peaks where possible. Levels
            # 1–4 require synthetic history because the gate starts at 1024.
            mean = (i*5120+191)//192
            if mean < 1024:
                count = max(1, (8*mean+5118)//5119)
                value, extra = divmod(mean*8, count)
                for k in range(count):
                    p.peaks[(p.next+k+1)%8] = value + (k < extra)
                samples = [0]*128
            else:
                p.peaks[:] = [mean]*8
                samples = [mean+1024]*128
        else:
            p.peaks[:] = [rng.randrange(5120) for _ in range(8)]
            samples = [rng.choice([-8192,-1,0,1024,6144,32767]) for _ in range(128)]
            samples[i%128] = rng.choice([1025,2047,2048,2049,6143,6144])
        raw = pack("<128h", *samples)
        arm.mem_write(0x020E0BA0, raw)
        arm.mem_write(meter+30, pack("<H8i", p.next, *p.peaks))
        arm.mem_write(SPRITES, bytes(512))
        call(0x0209C94C, CTX)
        native.calibrationTest(c.byref(p), raw)
        values = unpack("<H9i", arm.mem_read(meter+30,38))
        assert values == (p.next,*p.peaks,p.level), (i, values, p.level)
        levels.add(p.level)
        buf = arm.mem_read(SPRITES, 512)
        for j in range(8):
            ptr = unpack_from("<I", buf, j*64+8)[0]
            x = unpack_from("<i", buf, j*64+20)[0] >> 16
            assert x == p.x[j], (i,j,x,p.x[j])
            if ptr:
                # A one-pixel partial tile uses the same resource as an eight-pixel tile.
                assert widths[ptr] == p.width[j] or (widths[ptr] == 8 and p.width[j] == 1)
    assert levels == set(range(192))
    print(f"Matched 768 calibration updates across {len(levels)} meter levels")


class SliderProbe(c.Structure):
    _fields_ = [(key, c.c_int) for key in (
        "x y left right gain previous dragging animating limit penX penY "
        "pressed touched released down closing").split()] + [
        ("pulses", c.c_int*5*16), ("events", c.c_int*8)]


def compare_slider(arm, call, native):
    rng = Random(613)
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    frames = list(unpack("<12I", arm.mem_read(0x020D8E68,48))) + [0x020CDB10]

    def intercept(uc, pc, size, data):
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        dest = (pc+8+ins*4) & 0xFFFFFF
        if dest in (0x988A8, 0x988C0, 0x9C444, 0x9C270, 0x5EEF0, 0x9C808, 0x9C160):
            return
        value = 0
        if dest == 0x10F74:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), pack("<ii", p.penX, p.penY))
        elif dest == 0x2752C:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif dest == 0x9CD34:
            events.append(10+uc.mem_read(SAVE+0x1594,1)[0])
        elif dest == 0x98960:
            value = int(p.touched and uc.reg_read(UC_ARM_REG_R0) == 232 and
                        208 <= p.penX < 256 and 0 <= p.penY < 24)
        else:
            value = {0x11058:p.down, 0x1101C:p.touched, 0x10FE0:p.released}[dest]
        uc.reg_write(UC_ARM_REG_R0, value)
        uc.reg_write(UC_ARM_REG_PC, pc+4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=0x0209BB90, end=0x0209C850)
    for i in range(1280):
        p = SliderProbe()
        p.gain = rng.randrange(4)
        p.x, p.y, p.left, p.right = 68+40*p.gain, 83, 95, 95
        p.previous = rng.randrange(68,189)
        p.penX, p.penY = rng.randrange(40,220), 95
        p.pressed = rng.choice([0,0,16,32,48,1])
        kind = i%5
        if kind == 0:
            p.touched = p.down = 1
            p.penX = p.x + rng.choice([-14,0,13,14])
        elif kind == 1:
            p.dragging = p.down = 1
        elif kind == 2:
            p.dragging = p.released = 1
            p.x = rng.randrange(68,189)
        elif kind == 3:
            p.animating, p.limit = 1, 5
        events = []
        buf = bytearray(0x178)
        sprites = bytearray(64*37)
        for j in range(36):
            buf[j*4:j*4+4] = pack("<I", SPRITES+64*j)
        for j, v in enumerate(p.pulses):
            v[:] = [0,0,0,0,1]
            if p.animating and rng.randrange(3) == 0:
                v[0],v[1],v[2] = rng.randrange(1,6), rng.choice([-1,1]), rng.randrange(1,9)
            offset = 0x90+j*4
            buf[offset:offset+4] = pack("<Hbb", *v[:3])
            for k in range(2):
                pos = (4+2*j+k)*64+8
                sprites[pos:pos+4] = pack("<I", frames[k])
        buf[0xD8:0xDC] = pack("<HH", p.animating,p.limit)
        buf[0x150:0x154] = pack("<I", p.dragging)
        buf[0x160:0x164] = pack("<I", SPRITES+36*64)
        for j, x, y in [(1,p.x,p.y), (2,p.x+10,p.right), (3,p.x-10,p.left)]:
            pos = j*64+20
            sprites[pos:pos+8] = pack("<ii", x<<16,y<<16)
        arm.mem_write(SPRITES, bytes(sprites))
        arm.mem_write(OPTIONS, bytes(buf))
        arm.mem_write(SAVE+0x1594, pack("<I",p.gain))
        arm.mem_write(0x020D8864, pack("<ii",p.previous,0))
        arm.mem_write(0x02084602, pack("<H",p.pressed))
        call(0x0209BB90, CTX)
        native.sliderTest(c.byref(p))
        buf = arm.mem_read(OPTIONS, len(buf))
        sprites = arm.mem_read(SPRITES, len(sprites))
        assert events+[0]*(8-len(events)) == p.events[:], (i,events,p.events[:])
        assert (p.animating,p.limit) == unpack_from("<HH",buf,0xD8)
        assert p.gain == arm.mem_read(SAVE+0x1594,1)[0]
        assert p.previous == unpack("<i",arm.mem_read(0x020D8864,4))[0]
        assert p.dragging == buf[0x150] and p.closing == buf[0x16C]
        for j, field, value in [(1,20,p.x),(1,24,p.y),(2,24,p.right),(3,24,p.left)]:
            expected = unpack_from("<i",sprites,j*64+field)[0] >> 16
            assert expected == value, (i,j,field,expected,value)
        for j,v in enumerate(p.pulses):
            assert tuple(v[:3]) == unpack_from("<Hbb",buf,0x90+j*4), (i,j,v[:3])
            for k in range(2):
                expected = unpack_from("<I",sprites,(4+2*j+k)*64+8)[0]
                assert frames[v[3+k]] == expected, (i,j,k,v[:],hex(expected))
    arm.hook_del(hook)
    print("Matched 1,280 microphone slider and pulse updates")


def replay_options(arm, call, native):
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    def intercept(uc, pc, size, data):
        nonlocal allocation, event
        ins = int.from_bytes(uc.mem_read(pc, 4), "little")
        if ins >> 24 != 0xEB:
            return
        dest = (pc+8+ins*4) & 0xFFFFFF
        if dest in (0x988A8,0x988C0,0x98960,0x9897C,0x5EEF0,0x9C808,0x9C160,
                    0x9C850,0x9C444,0x9C270,0x9CBB4,0x9CC0C,0x9B744,
                    0x11058,0x1101C,0x10FE0):
            return
        result = 0
        if dest == 0x1D068:
            result = allocation
            allocation += 64
            x, y = [uc.reg_read(reg) for reg in (UC_ARM_REG_R2, UC_ARM_REG_R3)]
            uc.mem_write(result+20,pack("<II",x << 16,y << 16))
        elif dest == 0x10F74:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0),pack("<ii",*frame[:2]))
        elif dest in (0x9CD34,0x48A28,0x48974,0x10AAC,0xA07E4):
            event = {0x9CD34:1,0x48A28:2,0x48974:3,0x10AAC:4,0xA07E4:5}[dest]
        elif dest not in (0x48BDC,0x49864,0x49300,0x27630,0x165B0,0x2752C):
            raise AssertionError(hex(dest))
        uc.reg_write(UC_ARM_REG_R0,result)
        uc.reg_write(UC_ARM_REG_PC,pc+4)

    def touch(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_R0,frame[{0x0201101C:3,0x02010FE0:4,0x02011058:5}[pc]])
        uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE,intercept,begin=0x0209B6F0,end=0x0209CD54),
             arm.hook_add(UC_HOOK_CODE,intercept,begin=0x02098960,end=0x02098A10)]
    for addr in (0x0201101C,0x02010FE0,0x02011058):
        hooks.append(arm.hook_add(UC_HOOK_CODE,touch,begin=addr,end=addr))
    total = 0
    for case in range(16):
        allocation = SPRITES+256
        arm.mem_write(CTX,bytes(0x1EC8))
        arm.mem_write(SPRITES,bytes(4096))
        arm.mem_write(CTX+0xA78,pack("<II",SPRITES,SPRITES+64))
        arm.mem_write(CTX+0xA98,pack("<I",SPRITES+128))
        arm.mem_write(CTX+0x1E14,bytes([2]))
        arm.mem_write(CTX+0x1E1C,pack("<I",1))
        arm.mem_write(CTX+0x1C84,bytes([2]))
        arm.mem_write(GLOBAL,bytes(4))
        arm.mem_write(SAVE+0x1594,pack("<I",case%4))
        sequence = [[0,0,0,0,0,0,4096] for _ in range(100)]
        sequence[3][:6] = [128,168,0,1,0,1]
        sequence[4][4] = 1
        if case & 4:
            sequence[6][2] = 32 if case%4 else 16
        if case & 8:
            sequence[40][:6] = [128,168,0,1,0,1]
            sequence[41][4] = 1
        if case%2:
            sequence[52][2] = 1
        else:
            sequence[52][:6] = [232,12,0,1,0,1]
        frames = len(sequence)
        result = (c.c_int*(frames*12))()
        native.optionsTest(case%4, pack("<%di"%(frames*7),*(x for row in sequence for x in row)),
                           frames,result)
        for i,frame in enumerate(sequence):
            if i == 1:
                arm.mem_write(OPTIONS+0x174,bytes([1]))
            arm.mem_write(0x02084602,pack("<H",frame[2]))
            arm.mem_write(0x020E0BA0,pack("<h",frame[6])*128)
            event = 0
            call(0x0209B6F0,CTX)
            buf = arm.mem_read(OPTIONS,0x178)
            expected = [buf[0x174],buf[0xF8],arm.mem_read(SAVE+0x1594,1)[0],
                        buf[0x176],buf[0x11C],buf[0xFA],buf[0x16C],buf[0x170],buf[0x172],
                        arm.mem_read(CTX+0x1E17,1)[0],arm.mem_read(CTX+0x1C84,1)[0],event]
            assert expected == result[i*12:i*12+12], (case,i,expected,result[i*12:i*12+12])
            total += 1
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {total} microphone options replay frames")
