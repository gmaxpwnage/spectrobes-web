"""Render the US pack's actual glyphs and the complete planet prompts."""
import ctypes as c
from struct import pack, unpack_from

from ndspy.lz10 import decompress
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

from sprite_list_reference import call_with_stack


def compare_font_pack(arm, call, native, rom):
    main = bytes(rom.loadArm9().sections[0].data)
    index = main[0x69584:0x6eef4]
    localized_index = main[0x5f8b8:0x69584]
    payload = bytes(rom.getFileByName('PackData/_out.pck'))
    localized = bytes(rom.getFileByName('PackData/_out_US.pck'))

    def resource(offsets, data, i):
        a, b = unpack_from('<II', offsets, 4*i)
        return data[a:b]

    base, src, dst, panel = 0x02200000, 0x02280000, 0x02281000, 0x02284000
    state = bytes(arm.mem_read(0x0208a758, 0x300))
    saved = bytes(arm.mem_read(base, 0x86000))
    root, flag = 0x2089af4, 0x02084798
    restore = [(p, bytes(arm.mem_read(p, 4))) for p in (root, flag+28, flag+76)]
    native.renderFontPages.restype = c.c_uint
    pages = c.create_string_buffer(3200 * 194)
    total = native.renderFontPages(index, payload, len(payload), pages)
    assert total == 2460, total
    pixels = pages.raw
    arm.mem_write(0x0208a758, pack('<I', 2))
    count = 0
    for f in range(4):
        for page in range(2):
            offset = 16*f + 4*page
            if unpack_from('<I', main, 0x6eeb4+offset)[0] == 0xffffffff:
                continue
            address = base + (2*f+page)*65536
            for table, pointers in [(0x6eeb4, 0x208a88c), (0x6eef4, 0x208a80c), (0x6ef34, 0x208a84c)]:
                file = unpack_from('<I', main, table+offset)[0]
                data = resource(index, payload, file)
                if table == 0x6eeb4:
                    data = bytes(decompress(data))
                arm.mem_write(address, data)
                arm.mem_write(pointers+offset, pack('<I', address))
                address += len(data)
            for i in range(len(data)):
                arm.mem_write(src, pack('<HH', 400*page+i, 0xffff))
                arm.mem_write(dst, bytes(192))
                call_with_stack(arm, 0x2020e98, (dst, src, f, 3), (2, 0, 0, 24, 16))
                result = bytes(arm.mem_read(dst, 192)) + pack('<H', call(0x2021c3c, src, f))
                assert result == pixels[194*count:194*(count+1)], (f, page, i)
                count += 1
    assert count == total
    print(f'Matched all {count:,} stored glyphs and widths in seven US font pages')

    for i in range(4):
        arm.mem_write(src+256*i, resource(localized_index, localized, 1246+i))
    # Font 0 occupies the first two 64 KiB slots. Use the unused last page.
    obj, records, rows, places, descriptions = (base+0x70000+x for x in (0, 0x3000, 0x4000, 0x5000, 0x6000))
    arm.mem_write(root, pack('<I', obj))
    arm.mem_write(obj+0x1cbc, pack('<20I', *(records+76*i for i in range(20))))
    arm.mem_write(obj+0x1d70, pack('<7I', *(rows+52*i for i in range(7))))
    arm.mem_write(obj+0x1e90, pack('<I', dst))
    for i, address in enumerate((rows, places, descriptions)):
        arm.mem_write(address, resource(localized_index, localized, 0x7c7+i))
    uploaded = bytearray()

    def service(uc, pc, size, user):
        a, b, d, e = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        result = 0
        if pc == 0x201e184:
            assert 1246 <= e <= 1249
            result = src+256*(e-1246)
        elif pc == 0x201fbd0:
            assert b in (4992, 4160, 128)
            result = dst
        elif pc == 0x2042598:
            assert a == 0 and ((b == dst and d in (4992, 4160, 384, 128)) or
                               (records <= b < records+1520 and d <= 76)), (a, hex(b), d)
            uc.mem_write(b, bytes(d))
        elif pc in (0x203b770, 0x203b750):
            result = panel-1024
        elif pc == 0x20425e4:
            assert a == dst and ((b == panel and d in (4160, 4992)) or
                                 (b in (0x6401a00, 0x6404c80, 0x6404d00) and d == 128))
            uploaded.extend(uc.mem_read(a, d))
        elif pc == 0x2006424:
            assert a == 7 and d == dst and e in (128, 384)
            uploaded.extend(uc.mem_read(d, e))
        elif pc == 0x2023270:
            result = places+28*b
        elif pc == 0x202322c:
            result = descriptions+b
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, service, begin=p, end=p)
             for p in (0x201e184, 0x201fbd0, 0x201fb50, 0x2042598, 0x203b770, 0x20425e4,
                       0x203b750, 0x2006424, 0x2023270, 0x202322c)]
    arm.ctl_flush_tb()
    native.planetPanels.restype = c.c_bool
    try:
        for ink in range(16):
            spacing = ink % 4
            arm.mem_write(0x208a758, pack('<I', ink))
            arm.mem_write(0x208a784, pack('<H', spacing))
            uploaded.clear()
            buffers = c.create_string_buffer(9984+19*4160+7*384+12*128)
            assert native.planetPanels(index, payload, len(payload), localized_index, localized, len(localized),
                                       ink, spacing, buffers)
            for entry in (0x20b3408, 0x20b38e0):
                call(entry, obj, count=3000000)
            for row in range(7):
                arm.mem_write(obj+0x1fa4, pack('<H2xH', row, 0))
                for entry in (0x20b3f30, 0x20b3b54, 0x20b36f0):
                    call(entry, obj, count=3000000)
                for j, area in enumerate(arm.mem_read(rows+52*row+48, 3)):
                    if area != 255:
                        arm.mem_write(obj+0x1f9c, pack('<H', j))
                        call(0x20b35f8, obj, count=3000000)
            assert len(uploaded) == len(buffers)
            assert uploaded == buffers.raw, (ink, next(i for i, (a,b) in enumerate(zip(uploaded, buffers.raw)) if a != b))
    finally:
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
        arm.mem_write(0x0208a758, state)
        arm.mem_write(base, saved)
        for p, data in restore:
            arm.mem_write(p, data)
    print('Matched 640 planet panel and label uploads including seven planets and twelve landing areas')
