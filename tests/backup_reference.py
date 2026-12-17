"""Exercise the title's default-roster detection with synthetic save records."""
from struct import pack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_R0


def compare_backup(arm, call, native):
    scene, save, data, temp = 0x02110000, 0x02120000, 0x02130000, 0x02140000
    arm.mem_write(0x02089AF4, pack("<I", save))
    arm.mem_write(save + 0x1120, pack("<I", data))
    names = [bytes(arm.mem_read(address, 14)) for address in (0x020CC9C0, 0x020CC9E0)]
    blank = bytes(32) + b"\xff\xff" + bytes(30)
    records = [
        pack("<8H4BI8x", 104, 140, 140, 0, 155, 0, 95, 0, 0, 10, 0, 2, 1800),
        pack("<8H4BI8x", 112, 120, 120, 0, 125, 0, 101, 0, 0, 8, 0, 3, 1800)]
    pair = b"".join(record + name + b"\xff" * 18 for record, name in zip(records, names))

    def allocation(uc, pc, size, data):
        uc.reg_write(UC_ARM_REG_R0, temp)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, allocation, begin=pc, end=pc)
             for pc in (0x0201FBD0, 0x0201FB50)]

    def check(roster, case):
        arm.mem_write(data, roster)
        arm.mem_write(scene + 0x1EC0, bytes(4))
        count = call(0x02012750, data, 1)
        call(0x0209AEC0, scene)
        prompt = arm.mem_read(scene + 0x1EC0, 1)[0]
        actual = native.backupTest(roster, b"".join(names))
        assert (count, prompt) == divmod(actual, 2), (case, count, prompt, actual)
        return prompt

    for size in range(257):
        roster = (pair * 128)[:size * 64] + blank * (256 - size)
        assert check(roster, size) == (size != 2)
    for bit in range(1024):
        changed = bytearray(pair)
        changed[bit // 8] ^= 1 << (bit % 8)
        check(bytes(changed) + blank * 254, bit)
    for slot in range(2, 256):
        check(pair + blank * (slot - 2) + pair[:64] + blank * (255 - slot), slot)
    for hook in hooks:
        arm.hook_del(hook)
    print("Matched 1,535 title roster checks including every bit of both initial records")
