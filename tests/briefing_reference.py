"""Scene 27, including the resident task stack and handoff to overlay 4."""
import ctypes as c
from random import Random
from struct import pack
from scene_reference import CTX, SAVE, hooks, read


def compare_briefing(arm, call, native):
    rng = Random(0xBF100)
    arm.mem_write(0x02089AF4,pack('<I',SAVE))
    def service(fn,a,b):
        nonlocal effects, handoff
        if fn == 0x1101C:
            return (buttons >> 1) & 1
        if fn == 0x2752C:
            effects |= 1
        if fn == 0xBE1EC:
            effects |= 2
        if fn == 0x1E184:
            effects |= 4
        if fn == 0x200F4:
            assert a == 0x02074E48
            handoff = 1
    services = (0x42140,0x11080,0x1101C,0x2752C,0x200F4,0xBE1EC,0x1E184,
                0x1FBD0,0x42598,0x20E98,0x3B7A4,0x425E4,0x1FB50)
    handles = hooks(arm,services,service)
    total = 0
    try:
        for scenario in range(48):
            top,bottom = rng.randint(-16,16),rng.randint(-16,16)
            arm.mem_write(SAVE+122,pack('<HH',27,0))
            arm.mem_write(CTX,bytes(0x8600))
            arm.mem_write(0x020847C8,pack('<i44xi',top,bottom))
            call(0x020BEC80,CTX)
            for j in range(6):
                sprite = CTX+0x100+32*j
                arm.mem_write(CTX+0x859C+4*j,pack('<I',sprite))
                arm.mem_write(sprite+20,pack('<i',(108 if j == 5 else 128)<<16))
            call(0x02010ADC)
            for task in (0x020BF2C4,0x020BF230,0x020BF3C0):
                call(0x02010AAC,task,CTX,0)
            inputs = (c.c_int*120)(*(rng.choice([0,0,0,1,2,3]) for _ in range(120)))
            output = (c.c_int*(22*120))()
            native.briefingFrames(top,bottom,120,inputs,output)
            for frame,buttons in enumerate(inputs):
                effects = handoff = 0
                arm.mem_write(0x02084602,pack('<H',buttons & 1))
                call(0x020BF100,CTX)
                state = [read(arm,p,'i') for p in (0x020847C8,0x020847F8,CTX+0x8564,
                                                    CTX+0x8550,CTX+0x8568,CTX+0x856C)]
                state += [effects,read(arm,SAVE+122,'H'),read(arm,SAVE+124,'H'),handoff]
                state += [read(arm,CTX+0x114+j*32,'i') for j in range(6)]
                state += [read(arm,CTX+0x85BC+2*j,'H') for j in range(6)]
                actual = output[22*frame:22*frame+22]
                assert state == actual, (scenario,frame,state,actual)
                total += 1
                if handoff:
                    break
            assert handoff
    finally:
        for handle in handles:
            arm.hook_del(handle)
    print(f"Matched {total} briefing frames across 48 battle handoffs")
