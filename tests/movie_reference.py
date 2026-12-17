"""Drive the original movie scene with synthetic decoder and clock services."""
import ctypes as c
from struct import pack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1

CTX, SAVE, BUFFER = 0x02110000, 0x02130000, 0x02140000
DATA = CTX + 0x13B00
BRIGHTNESS = 0x02084798
STREAM = 0x02150000


def compare_movies(arm, call, native, rom):
    def word(addr):
        return unpack_from("<I", arm.mem_read(addr, 4))[0]

    def put(addr, value):
        arm.mem_write(addr, pack("<I", value))

    def service(uc, pc, size, data):
        nonlocal target, started, skipped, presented, drawn, reads, flushes, offsets, allocations
        fn = pc - 0x02000000
        arg = uc.reg_read(UC_ARM_REG_R0)
        second = uc.reg_read(UC_ARM_REG_R1)
        result = 0
        if fn == 0x45DD8:
            assert bytes(uc.mem_read(second, len(path) + 1)) == path + b"\0"
            result = 1
        elif fn == 0x13B4:
            result = STREAM
        elif fn == 0x7114:
            result = BUFFER + allocations * 0x8000
            allocations += 1
        elif fn == 0x12F4:
            result = int(blocks >= 0)
        elif fn == 0x1240:
            result = blocks
        elif fn == 0x1210:
            channel, offset = divmod(second - BUFFER, 0x8000)
            offsets = c.c_int(offsets * 31 + offset // 2 + channel).value
            reads += 1
        elif fn == 0x402E0:
            assert second == 256
            flushes += 1
        elif fn in (0xB140C, 0xB12AC):
            assert fn == (0xB140C if channels == 1 else 0xB12AC)
            started = True
        elif fn == 0x1264:
            skipped = True
        elif fn == 0x1294:
            assert second == 0x06820000
            presented = True
        elif fn == 0xA8AC:
            drawn = True
        elif fn == 0x200F4:
            target = [0, 0x02074EFC, 0x02074F38, 0x02074AC4].index(arg)
        elif fn == 0x20054:
            target = 4
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    entries = (0x46128, 0x45DD8, 0x13B4, 0x7114, 0x6E08, 0x41520, 0x40F50, 0x412F4,
               0x6CDC, 0x11080, 0x12F4, 0x12C4, 0x1240, 0x1210, 0x402E0, 0xB140C,
               0xB12AC, 0x1264, 0x1294, 0xA8AC, 0x200F4, 0x20054)
    hooks = [arm.hook_add(UC_HOOK_CODE, service, begin=0x02000000 + fn, end=0x02000000 + fn)
             for fn in entries]
    put(0x02089AF4, SAVE)
    native.startMovie.restype = c.c_char_p
    out = (c.c_int * 24)()
    frames = 0
    for scene in (0, 17, 20, 3):
        for channels in (1, 2):
            for key in (0, 1, 8, 2):
                allocations = 0
                path = native.startMovie(scene, channels, 48000, 24 << 16)
                video = rom.getFileByName(path.decode())
                assert unpack_from("<3I", video, 8) == (256, 192, 24 << 16)
                assert unpack_from("<I", video, 24)[0] == 48000
                arm.mem_write(CTX, bytes(0x13B94))
                arm.mem_write(SAVE, bytes(0x900))
                arm.mem_write(SAVE + 122, pack("<H", scene))
                put(STREAM + 0x14, 24 << 16)
                put(STREAM + 0x1C, 48000)
                put(STREAM + 0x20, channels)
                call(0x020B0C0C, CTX)
                assert (word(DATA + 44), word(DATA + 76)) == (16, 80)
                put(BRIGHTNESS + 48, 16)
                put(BRIGHTNESS + 96, 16)
                call(0x02010ADC)
                for task in (0x020B1084, 0x020B1020, 0x020B1180):
                    call(0x02010AAC, task, CTX, 0)
                for frame in range(100):
                    reads = flushes = offsets = target = 0
                    skipped = presented = drawn = started = False
                    blocks = (frame * 7) % 17 if frame < 48 else -1
                    consumed = max(0, word(DATA + 48) - (frame * 11) % 60)
                    put(0x020D8F04, consumed)
                    put(0x020D49A0, 1)
                    put(0x020D8F00, 1)
                    arm.mem_write(0x02084602, pack("<H", key))
                    call(0x020B0434, CTX)
                    native.stepMovie(key, blocks, consumed, out)
                    expected = [target, word(BRIGHTNESS + 48), word(BRIGHTNESS + 96),
                                word(0x0208929C), word(DATA + 40), word(DATA + 48),
                                word(DATA + 72), word(DATA + 92), word(DATA + 96),
                                word(DATA + 100), reads, flushes, offsets, started, skipped,
                                presented, drawn, *unpack_from("<3H6x3i", arm.mem_read(SAVE + 120, 24)),
                                unpack_from("<H", arm.mem_read(SAVE + 0x87C, 2))[0]]
                    assert expected == out[:], (scene, channels, key, frame, expected, out[:])
                    frames += 1
                    if target:
                        break
                assert target
    for hook in hooks:
        arm.hook_del(hook)
    print(f"Matched {frames} movie frames including skip, packet scheduling and return routes")
