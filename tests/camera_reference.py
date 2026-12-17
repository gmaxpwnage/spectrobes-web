"""Supply the DS divider and cached matrix inputs to the original camera."""
from struct import pack, unpack
from math import isqrt
from unicorn import UC_HOOK_MEM_READ


def install_divider(arm):
    def divide(machine, access, address, size, value, data):
        mode = machine.mem_read(0x04000280, 1)[0] & 3
        n, d = unpack("<qq", machine.mem_read(0x04000290, 16))
        if mode == 1:
            d = unpack("<i", machine.mem_read(0x04000298, 4))[0]
        if d:
            quotient = abs(n) // abs(d)
            if (n < 0) != (d < 0):
                quotient = -quotient
        else:
            quotient = -1 if n >= 0 else 1
        machine.mem_write(0x040002A0, pack("<q", quotient))

    arm.mem_map(0x04000000, 4096)
    arm.hook_add(UC_HOOK_MEM_READ, divide, begin=0x040002A0, end=0x040002A0)
    def square_root(machine, access, address, size, value, data):
        operand = unpack("<Q", machine.mem_read(0x040002B8, 8))[0]
        machine.mem_write(address, pack("<I", isqrt(operand)))
    arm.hook_add(UC_HOOK_MEM_READ, square_root, begin=0x040002B4, end=0x040002B4)


def install_camera(arm, bounds, view, projection, inverse):
    base = 0x0208CF70
    arm.mem_write(base + 0xFC, pack("<I", 64))  # inverse already cached
    arm.mem_write(base + 0xA0, bytes(bounds))
    arm.mem_write(0x0208CFBC, pack("<12i", *view))
    arm.mem_write(0x0208CF78, pack("<16i", *projection))
    arm.mem_write(0x0208D170, pack("<16i", *inverse))
    return pack("<48i", *bounds, *view, *projection, *inverse)
