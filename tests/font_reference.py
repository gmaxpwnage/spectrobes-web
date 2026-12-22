"""Compare resident text layout and 4bpp rendering with synthetic font resources."""
import ctypes as c
from random import Random
from struct import pack

from sprite_list_reference import call_with_stack


def compare_font(arm, call, native):
    rng = Random(0x20e98)
    bank, src, names, dst = 0x2200000, 0x2220000, 0x2220200, 0x2220400
    state = bytes(arm.mem_read(0x208a758, 0x300))
    memory = bytes(arm.mem_read(bank, 0x22000))
    end = 0xffff
    for font in range(4):
        data = bytearray(rng.randbytes(29600 * 4))
        for i in range(4):
            pos = 29600*i
            data[pos+28800:pos+29600] = bytes(rng.randrange(n) for n in (4, 13) for _ in range(400))
            for table, offset in [(0x208a88c, 0), (0x208a84c, 28800), (0x208a80c, 29200)]:
                arm.mem_write(table+16*font+4*i, pack('<I', bank+pos+offset))
            arm.mem_write(0x208a7b8+4*i, pack('<I', names+16*i))
        banks = bytes(data)
        arm.mem_write(bank, banks)
        for i in range(300):
            cols, rows = rng.randrange(1, 20), rng.randrange(1, 8)
            x, y = rng.randrange(12), rng.randrange(10)
            w, h = rng.randrange(8, cols*8+16), rng.randrange(8, rows*8+16)
            if i % 5 == 0:
                cols, rows, x, y, w, h = (12, 1, 0, 0, 96, 8) if font == 2 else (26, 6, 16, 0, 208, 48)
            if i % 17 == 1:
                x = 65533
            ink, prev, spacing = rng.randrange(16), rng.randrange(16), rng.randrange(5)
            numbers = [rng.choice([0, 9, 65535, rng.randrange(65536)]) for _ in range(4)]
            args = (c.c_uint16*17)(font, cols, rows, x, y, w, h, ink, prev, spacing, *numbers)
            arm.mem_write(0x208a758, pack('<II', ink, prev))
            arm.mem_write(0x208a784+font*2, pack('<H', spacing))
            arm.mem_write(0x208a78c, pack('<4H', *numbers))
            parts = []
            for j in range(4):
                parts += [rng.choice([33, 66, 79, 85, 109]), 0xffd6, rng.randrange(1600), end, 0, 0, 0, 0]
            subs = pack('<32H', *parts)
            arm.mem_write(names, subs)
            codes = [rng.randrange(1600), 0xffd0 + rng.randrange(16), rng.randrange(1600),
                     0xfffb, 0xfffe, 0xfffd, 0xfffc, 0xfffa, 0xfffa, 0xff01]
            rng.shuffle(codes)
            text = pack('<11H', *codes, end)
            arm.mem_write(src, text)
            initial = rng.randbytes(cols*rows*32)
            arm.mem_write(dst, initial)
            output = c.create_string_buffer(initial, len(initial))
            native.drawFont(args, banks, text, subs, output)
            info = font, i, list(args), codes
            width = call(0x2021c3c, src, font)
            assert width == args[14], (info, width)
            assert call(0x2021bf8, src) == args[15], info
            assert call(0x2021b98, src, font) == args[16], info
            call_with_stack(arm, 0x2020e98, (dst, src, font, cols), (rows, x, y, w, h))
            assert arm.mem_read(0x208a758, 1)[0] == args[7], info
            assert arm.mem_read(0x208a75c, 1)[0] == args[8], info
            actual = arm.mem_read(dst, len(initial))
            if output.raw != actual:
                diffs = [(j, a, b) for j, (a, b) in enumerate(zip(output.raw, actual)) if a != b]
                raise AssertionError((info, len(diffs), diffs[:10]))
    arm.mem_write(0x208a758, state)
    arm.mem_write(bank, memory)
    print("Matched 1,200 tiled text buffers, measurements, line counts and ink changes across four fonts")
