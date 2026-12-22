"""Compare all three background map formats and the tile rectangle scripts."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2
from sprite_list_reference import call_with_stack


def compare_tiles(arm, call, native):
    rng = Random(0x201BBA8)
    header, records, base, target = 0x02350000, 0x02351000, 0x02352000, 0x02360000
    layers, counter = 0x02089CF0, 0x02089B4C
    allocator, error = 0x0201FBD0, 0x02041C90
    callback, command = 0x02358000, 0x02358100
    entries = (0x0201C24C, 0x0201BE0C, 0x0201BBA8, 0x0201BEC8, 0x0201BF34, 0x0201BFA8)
    saved = [(a, bytes(arm.mem_read(a, n))) for a, n in ((counter, 2), (layers, 224))]
    events = []

    def stub(uc, pc, size, user):
        arg = uc.reg_read(UC_ARM_REG_R1)
        if pc == allocator:
            assert arg == count * 68 and uc.reg_read(UC_ARM_REG_R2) == 0x02077394
            uc.reg_write(UC_ARM_REG_R0, records)
        elif pc == error:
            events.append(pc)
        else:
            assert uc.reg_read(UC_ARM_REG_R0) == header
            events.extend((pc, (arg - records) // 68, *unpack('<I8xI', uc.mem_read(arg + 8, 16))))
            uc.reg_write(UC_ARM_REG_R0, int(pc == command + 4))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def write(uc, access, address, size, value, user):
        events.extend((address, size, value))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
             for a in (allocator, error, callback, command, command + 4)]
    hooks.append(arm.hook_add(UC_HOOK_MEM_WRITE, write, begin=target, end=target + 0xFFFF))
    arm.ctl_flush_tb()
    writes = added = errors = 0
    try:
        for case in range(6000):
            op = case % 6
            count = rng.randrange(13)
            data = bytearray(rng.getrandbits(8) for _ in range(68 * count))
            block = bytearray(rng.getrandbits(8) for _ in range(1024))
            table = bytearray()
            for i in range(8):
                fmt = rng.choice((0, 0, 1, 2, 2, 3))
                table.extend(pack('<6I2H', 0, 1 if fmt == 1 else 2, target if rng.randrange(10) else 0,
                                  rng.choice((256, 2048, 16384)), fmt, 0, rng.choice((32, 64)), rng.choice((32, 64))))
            for i in range(count):
                off = i * 68
                pack_into('<III', data, off, rng.randrange(4), callback, base + 64 * i)
                pack_into('<III', data, off + 16, base + i * 64 if rng.randrange(5) else 0,
                          target + i * 1024, rng.randrange(8))
                pack_into('<HHH', data, off + 32, rng.randrange(9), rng.randrange(9), rng.choice((0, 1, 1, 2)))
                data[off + 38] &= rng.choice((0xFE, 0xFF))
                pack_into('<HH', data, off + 40, rng.randrange(16) << 12, rng.randrange(16) << 12)
                if op == 1:
                    script = [0x0201C334, base + i * 64 + 8, 0x0201C348, rng.getrandbits(32)]
                    script += [rng.choice((command, command + 4, 0x0201C32C, 0x0201C330))]
                    script += [rng.choice((0x0201C37C, 0x0201C3B4, 0x0201C3D8, 0x0201C3EC, 0x80000001)),
                               rng.getrandbits(32), rng.getrandbits(32)]
                    pack_into(f'<{len(script)}I', block, 64 * i, *script)
            if op >= 4:
                pack_into('<III', block, 0, callback, rng.getrandbits(32), rng.getrandbits(32))
            layer = rng.randrange(8)
            x, y = (rng.choice((0, 31, 32, 63, 64, 65535, rng.randrange(64))) for _ in range(2))
            extra = rng.getrandbits(32)
            args = (c.c_uint32 * 5)(base, layer, x, y, extra)
            events.clear()
            arm.mem_write(header, pack('<3I', count, records, 0xFFFFFFFF) if op else b'\xff' * 12)
            arm.mem_write(records, bytes(data))
            arm.mem_write(base, bytes(block))
            arm.mem_write(layers, bytes(table))
            arm.mem_write(counter, b'\x01\x00')
            if op == 0:
                call(entries[op], 1, header, count)
            elif op >= 4:
                result = call_with_stack(arm, entries[op], (header, layer, x, y), (base, extra) if op == 4 else (base,))
                added += int(result != 0)
            else:
                call(entries[op], header)
            mine = (c.c_uint8 * max(1, len(data)))(*data)
            words = (c.c_uint32 * 256).from_buffer_copy(block)
            out = (c.c_uint32 * (12 * 64 * 3))()
            n = native.tileRun(op, mine, count, args, words, (c.c_uint8 * 224).from_buffer_copy(table), out)
            assert bytes(mine[:len(data)]) == arm.mem_read(records, len(data)), (case, 'records')
            assert events == out[:n], (case, events[:12], out[:12])
            if op == 0:
                assert arm.mem_read(header, 12) == pack('<3I', count, records, args[1])
                assert arm.mem_read(counter, 2) == pack('<H', args[2])
            if op >= 4:
                assert args[1] == ((result - records) // 68 if result else 0xFFFFFFFF)
            errors += events.count(error)
            if op == 2:
                writes += (n - events.count(error)) // 3
    finally:
        for a, data in saved:
            arm.mem_write(a, data)
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print(f'Matched 6,000 tile lists with {added:,} rectangles added, {writes:,} writes and {errors:,} error calls')
