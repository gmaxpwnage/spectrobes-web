"""Resident ARM9 transfer lists used by overlays 7 and 8."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2


def compare_transfers(arm, call, native):
    rng = Random(0x201C490)
    header, records, base = 0x02350000, 0x02351000, 0x02352000
    allocator, counter = 0x0201FBD0, 0x02089B44
    update, command = 0x02358000, 0x02358100
    entries = (0x0201C5B8, 0x0201C490, 0x0201C400, 0x0201C54C)
    saved = bytes(arm.mem_read(counter, 2))
    events = []

    def stub(uc, pc, size, user):
        arg = uc.reg_read(UC_ARM_REG_R1)
        if pc == allocator:
            assert arg == count * 64 and uc.reg_read(UC_ARM_REG_R2) == 0x0207739C
            uc.reg_write(UC_ARM_REG_R0, records)
        else:
            assert uc.reg_read(UC_ARM_REG_R0) == header
            events.extend((pc, (arg - records) // 64, unpack('<I', uc.mem_read(arg + 8, 4))[0]))
            uc.reg_write(UC_ARM_REG_R0, int(pc == command + 4))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def write(uc, access, address, size, value, user):
        assert size == 2
        events.extend((address, value))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a)
             for a in (allocator, update, command, command + 4)]
    hooks.append(arm.hook_add(UC_HOOK_MEM_WRITE, write, begin=base, end=base + 2047))
    arm.ctl_flush_tb()
    copies = callbacks = 0
    try:
        for case in range(4000):
            op = case % 4
            count = rng.randrange(17)
            data = bytearray(rng.getrandbits(8) for _ in range(64 * count))
            block = bytearray(rng.getrandbits(8) for _ in range(2048))
            for i in range(count):
                off = i * 64
                src = rng.choice((0, base + 2 * rng.randrange(760)))
                dst = src + 2 if src and i % 3 == 0 else base + 2 * rng.randrange(760)
                pack_into('<III', data, off, rng.randrange(4), rng.choice((update, 0x0201C688)), base + off)
                pack_into('<II', data, off + 16, src, dst)
                pack_into('<H', data, off + 32, rng.choice((0, 1, 1, 1, 2, 65535)))
                data[off + 34] &= rng.choice((0xFE, 0xFF))
                data[off + 36] = rng.choice((0, 1, 16, 255, rng.randrange(256)))
                script = [rng.choice((0x0201C688, command, command + 4)) for _ in range(rng.randrange(5))]
                wait = rng.getrandbits(32)
                script.extend([0x0201C68C, wait] if i % 2 else [wait | 0x80000000])
                script.append(rng.getrandbits(32))
                pack_into(f'<{len(script)}I', block, off, *script)

            events.clear()
            arm.mem_write(header, bytes(8) if op == 0 else pack('<II', count, records))
            arm.mem_write(records, bytes(data))
            arm.mem_write(base, bytes(block))
            arm.mem_write(counter, b'\x55\xaa')
            if op == 0:
                call(entries[op], 1, header, count)
            else:
                call(entries[op], header)
            assert arm.mem_read(header, 8) == pack('<II', count, records)
            mine = (c.c_uint8 * max(1, len(data)))(*data)
            value = c.c_uint16(0xAA55)
            words = (c.c_uint32 * 512).from_buffer_copy(block)
            buffer = (c.c_uint16 * 1024).from_buffer_copy(block)
            out = (c.c_uint32 * (16 * 255 * 2))()
            n = native.transferRun(op, mine, count, c.byref(value), base, words, buffer, out)
            assert bytes(mine[:len(data)]) == arm.mem_read(records, len(data)), (case, 'records')
            assert bytes(value) == arm.mem_read(counter, 2), (case, 'counter')
            assert bytes(buffer) == arm.mem_read(base, 2048), (case, 'buffer')
            assert out[:n] == events, (case, 'events', n, len(events))
            if op == 2:
                copies += n // 2
            if op == 1:
                callbacks += n // 3
    finally:
        arm.mem_write(counter, saved)
        for hook in hooks:
            arm.hook_del(hook)
        arm.ctl_flush_tb()
    print(f'Matched 4,000 transfer lists with {callbacks:,} callbacks and commands and {copies:,} halfword writes')
