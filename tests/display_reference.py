"""Compare the four-list frame blocks with synthetic list headers at the resident calls."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack

from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP
from sprite_list_reference import OAM, OAM_END, UPPER_CURSOR, LOWER_CURSOR


def compare_display(rom, native):
    rng = Random(0x20989FC)
    overlays = rom.loadArm9Overlays()
    resident = rom.loadArm9().sections[0]
    blocks = {7: (0x020989FC, 0x0209EF4C, 0x020A41F0, 0x020CE1BC, 0x020CE318),
              8: (0x02095B00, 0x020A1A0C, 0x020A800C, 0x020A9D10, 0x020ABF28)}
    lists = ((0x0201CE48, 0x0201CC70, 0x0201CF04), (0x0201C740, 0x0201C7FC),
             (0x0201C490, 0x0201C400, 0x0201C54C), (0x0201BE0C, 0x0201BBA8, 0x0201BEC8))
    headers, records, src, target, callback = 0x02350000, 0x02351000, 0x02352000, 0x02353000, 0x02354000
    offsets = (0, 76, 144, 208)
    events = []
    calls = []

    def redirect(uc, pc, size, index):
        calls.append(pc)
        uc.reg_write(UC_ARM_REG_R0, headers + 16 * index)

    def stub(uc, pc, size, user):
        if pc == 0x0201FBD0:
            assert uc.reg_read(UC_ARM_REG_R1) == (76 if op == 0 else 68)
            uc.reg_write(UC_ARM_REG_R0, records + offsets[op])
        else:
            events.append(pc)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def write(uc, access, address, size, value, user):
        assert size == 2
        events.extend((address, value))

    for index, starts in blocks.items():
        arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        arm.mem_map(0x02000000, 0x400000)
        for image in (resident, overlays[index]):
            arm.mem_write(image.ramAddress, bytes(image.data))
        for i, group in enumerate(lists):
            for a in group:
                arm.hook_add(UC_HOOK_CODE, redirect, i, begin=a, end=a)
        arm.hook_add(UC_HOOK_CODE, stub, begin=callback, end=callback + 12)
        arm.hook_add(UC_HOOK_CODE, stub, begin=0x0201FBD0, end=0x0201FBD0)
        arm.hook_add(UC_HOOK_MEM_WRITE, write, begin=target, end=target + 255)
        arm.hook_add(UC_HOOK_MEM_WRITE, write, begin=OAM, end=OAM_END - 1)
        arm.mem_write(0x02089CF0, bytes(28))
        for case in range(700):
            op = case // 100
            if op >= 2:
                start = starts[op - 2]
                op = 2 if index == 7 and op < 5 else 3
            data = bytearray(rng.getrandbits(8) for _ in range(276))
            source = bytearray(rng.getrandbits(8) for _ in range(64))
            pack_into('<4H', source, 0, 1, 0, 0, 0x123)
            x, y = rng.randrange(32), rng.randrange(32)
            upper, lower = OAM, OAM + 1024
            args = (c.c_uint32 * 6)(x, y, 77, upper, lower, src)
            for i, off in enumerate(offsets):
                arm.mem_write(headers + i * 16, pack('<IIHH', 1, records + off, x, y))
                if op < 2:
                    continue
                pack_into('<II', data, off, rng.choice((0, 1, 1, 1)), callback + i * 4)
                pack_into('<HB', data, off + (32 if i == 2 else 36), 2, rng.choice((0, 1, 2, 128, 130)))
            if op >= 2:
                pack_into('<III', data, 16, src, 50 << 16, 60 << 16)
                pack_into('<II', data, 144 + 16, src + 16, target)
                data[144 + 36] = 4
                pack_into('<III', data, 208 + 16, src + 32, target, 0)
                pack_into('<HH', data, 208 + 32, 2, 2)
            arm.mem_write(records, bytes(data))
            arm.mem_write(src, bytes(source))
            arm.mem_write(UPPER_CURSOR, pack('<I', upper))
            arm.mem_write(LOWER_CURSOR, pack('<I', lower))
            arm.reg_write(UC_ARM_REG_SP, 0x023FF000)
            calls.clear()
            events.clear()
            if op < 2:
                counter = (0x02089B40, 0x02089B50)[op]
                arm.mem_write(counter, pack('<H', 77))
                arm.mem_write(headers, bytes(8) + pack('<HH', x, y))
                arm.reg_write(UC_ARM_REG_R0, 1)
                arm.reg_write(UC_ARM_REG_R1, headers)
                arm.reg_write(UC_ARM_REG_R2, 1)
                arm.reg_write(UC_ARM_REG_LR, 0x023F0000)
                start, end = (0x0201D204, 0x0201C9E0)[op], 0x023F0000
            else:
                end = start + (0x70 if op == 2 else 0x7C)
            arm.emu_start(start, end, count=50000)
            assert arm.reg_read(UC_ARM_REG_PC) == end
            mine = (c.c_uint8 * 276).from_buffer_copy(data)
            out = (c.c_uint32 * 64)()
            n = native.displayRun(op, mine, args, (c.c_uint8 * 64).from_buffer_copy(source), out)
            assert bytes(mine) == arm.mem_read(records, 276), (index, case, 'records')
            assert out[:n] == events, (index, case, out[:n], events)
            if op < 2:
                assert arm.mem_read(headers, 12) == pack('<IIHH', 1, records + offsets[op], args[0], args[1])
                assert arm.mem_read(counter, 2) == pack('<H', args[2])
            else:
                order = (0, 1, 2, 3) if op == 2 else (0, 3, 1, 2)
                assert calls == ([lists[i][0] for i in order] + [lists[i][1] for i in order if i != 1]
                                 + [lists[i][-1] for i in order])
                assert [unpack('<I', arm.mem_read(a, 4))[0] for a in (UPPER_CURSOR, LOWER_CURSOR)] == args[3:5]
    print('Matched 400 sprite and window initializations and 1,000 frames across ten overlay 7 and 8 blocks')
