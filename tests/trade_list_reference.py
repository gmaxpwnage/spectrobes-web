"""Trade offer rows and sort order from overlay 7, including repeated tab changes."""
import ctypes as c
from random import Random
from struct import pack, unpack, iter_unpack
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R3
from spectrobe_list_reference import SPECIES_ROW, PART_ROW, STORAGE, HEAP, _record
from trade_menu_reference import WORK, BUFFER, SAVE, SAVE_POINTER, ALLOCATE, FREE


def compare_trade_list(arm, call, native, rom):
    rng = Random(0xBD2D8)
    bank = rom.getFileByName('PackData/_out_US.pck')

    def table(number):
        start, end = unpack('<2I', arm.mem_read(0x0205F8B8+4*number, 8))
        return bytes(bank[start:end])

    species, parts = table(0x7D2), table(2000)

    def stub(uc, pc, size, user):
        number = uc.reg_read(UC_ARM_REG_R1)
        dest = uc.reg_read(UC_ARM_REG_R3)
        if pc == SPECIES_ROW:
            row = 69 if not number else number-(1 if number < 101 else 79 if number < 201 else 157 if number < 301 else 232)
            uc.mem_write(dest, species[row*80:row*80+80])
        elif pc == PART_ROW:
            uc.mem_write(dest, parts[54*(number-1):54*number])
        uc.reg_write(UC_ARM_REG_R0, HEAP if pc == ALLOCATE else 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in (SPECIES_ROW, PART_ROW, ALLOCATE, FREE)]
    arm.ctl_flush_tb()
    kept = bytes(arm.mem_read(SAVE_POINTER, 4))
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK+0x618, pack('<I', BUFFER))
    native.tradeList.argtypes = [c.c_int, *([c.c_char_p]*4), c.c_int, c.c_char_p, c.c_void_p, c.c_int, c.c_void_p]
    rows = 0
    for case in range(180):
        category = case % 3
        fill = [0, 1, 0.01, 0.5, 0.95][case//3 % 5]
        stored = b''.join(_record(rng, i+1, rng.choice((0, 0, 0, 8))) if rng.random() < fill else bytes(64)
                          for i in range(256)) if case % 19 else None
        counters = bytes(rng.randrange(1, 100) if rng.random() < fill else 0 for _ in range(138))
        fossils = b''.join(pack('<HBB', rng.randrange(1, 23) if rng.random() < fill else 0,
                                rng.randrange(101), rng.randrange(256)) for _ in range(99))
        arm.mem_write(SAVE+0x1120, pack('<I', STORAGE if stored else 0))
        if stored:
            arm.mem_write(STORAGE, stored)
        arm.mem_write(SAVE+0x12E8, fossils)
        arm.mem_write(SAVE+0x1478, counters)
        arm.mem_write(SAVE+0x1B18, pack('<I', category))
        arm.mem_write(BUFFER+0x984, bytes([0xDD])*7168)
        orders = [0, *rng.sample(range(4), 4)]
        out = (c.c_int*(256*7*6))()
        count = native.tradeList(category, stored, counters, fossils, species, len(species), parts,
                                 (c.c_int*5)(*orders), len(orders), out)
        call(0x020BD2D8, WORK)
        assert count == unpack('<i', arm.mem_read(BUFFER+0x2584, 4))[0], (case, count)
        for step, order in enumerate([None, *orders]):
            if order is not None:
                arm.mem_write(BUFFER+8, pack('<I', order))
                call(0x020BC8C0, WORK)
            data = arm.mem_read(BUFFER+0x984, 7168)
            for i, entry in enumerate(iter_unpack('<7i', data[:28*count])):
                at = 7*(step*count+i)
                ours = out[at:at+7]
                if category == 0:
                    ours[4] = STORAGE+64*ours[4]
                if category == 2:
                    ours[6] = SAVE+0x12E8+4*ours[6]
                assert tuple(ours) == entry, (case, step, order, i, ours, entry)
            assert not any(data[28*count:])
            rows += count
    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(SAVE_POINTER, kept)
    arm.ctl_flush_tb()
    print(f'Matched {rows:,} trade offer rows across 180 lists and 900 sort passes')
