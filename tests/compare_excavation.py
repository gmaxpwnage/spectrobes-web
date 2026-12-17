"""Compare native code with ASUE ARM9 routines. No firmware or save needed."""
import ctypes as c
from hashlib import sha1
from math import cos, sin, tau
from pathlib import Path
from random import Random
from struct import pack, unpack_from
import sys

from ndspy.rom import NintendoDSRom
from debris_reference import compare_debris, compare_scatter
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R7, UC_ARM_REG_R8
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3

data = Path(sys.argv[1]).read_bytes()
if sha1(data).hexdigest() != "114121829efdb64d4cc8cb178f0af1a32cdfe30a":
    sys.exit("Expected Spectrobes USA (ASUE)")
rom = NintendoDSRom(data)
native = c.CDLL(str(Path(sys.argv[2]).resolve()))
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
# Only the main text section is needed for signed division at 0205EEF0.
section = rom.loadArm9().sections[0]
arm.mem_write(section.ramAddress, bytes(section.data))
overlay = rom.loadArm9Overlays()[5]
arm.mem_write(overlay.ramAddress, bytes(overlay.data))

ctx, mask, info = 0x02100000, 0x02120000, 0x02130000
addresses, colors = 0x02140000, 0x02180000
arm.mem_write(ctx + 0x1683C, pack("<I", mask))
arm.mem_write(ctx + 0x27D0, pack("<I", 0xABCD0123))
arm.mem_write(0x02089AF4, pack("<I", info))
arm.mem_write(0x020BC774, pack("<I", addresses))
arm.mem_write(0x020BC764, pack("<I", colors))


def call(entry, first, second=0):
    stop = 0x023F0000
    arm.reg_write(UC_ARM_REG_SP, 0x023FF000)
    arm.reg_write(UC_ARM_REG_LR, stop)
    arm.reg_write(UC_ARM_REG_R0, first)
    arm.reg_write(UC_ARM_REG_R1, second)
    arm.emu_start(entry, stop, count=5_000_000)
    assert arm.reg_read(UC_ARM_REG_PC) == stop
    return arm.reg_read(UC_ARM_REG_R0)


rng = Random(5)
size = 224 * 192
for case in range(8):
    field = rng.randbytes(256 * 192) if case else bytes(256 * 192)
    soil = rng.randbytes(size) if case != 1 else bytes(size)
    arm.mem_write(mask, field)
    arm.mem_write(ctx + 0xC03C, soil)
    assert call(0x0209D058, ctx) == native.measure(field, soil), case
    arm.mem_write(0x020BC760, bytes(2))
    arm.mem_write(colors, b"\xff" * (size * 2))
    call(0x0209D0F4, ctx)
    depths = c.create_string_buffer(size)
    offsets = (c.c_uint * size)()
    count = native.prepare(field, depths, offsets)
    assert arm.mem_read(ctx + 0xC03C, size) == depths.raw
    assert arm.mem_read(0x020BC760, 2) == pack("<H", count)
    expected = b"".join(pack("<I", 0x06820000 + 8 * 0x123 + n) for n in offsets[:count])
    if count:
        assert arm.mem_read(addresses, count * 4) == expected
        assert arm.mem_read(colors, count * 2) == bytes(count * 2)

for mode in range(16):
    arm.mem_write(info + 120, pack("<H", mode << 12 | 0xABC))
    for depth in range(256):
        color = rng.randrange(65536)
        assert call(0x0209D2A8, color, depth) == native.tint(color, depth, mode), (color, depth, mode)
points = [(0, 0), (223, 191), (0, 191), (223, 0), (112, 96)]
points += [(rng.randrange(224), rng.randrange(192)) for _ in range(123)]
field = rng.randbytes(256 * 192)
soil = rng.randbytes(size)
arm.mem_write(mask, field)
arm.mem_write(ctx + 0xC03C, soil)
for i, (x, y) in enumerate(points):
    tool = i % 4
    weights = rng.randbytes(225)
    arm.mem_write(0x020B0084 + 225 * tool, weights)
    arm.reg_write(UC_ARM_REG_R2, x)
    arm.reg_write(UC_ARM_REG_R3, y)
    assert call(0x02099CE8, ctx, tool) == native.sample(field, soil, weights, x, y), i

# Observe the effect boundary. Leave the counter reset to ARM, then skip
# the projection and particle code which depends on the live camera.
def debris(machine, pc, length, events):
    x = machine.reg_read(UC_ARM_REG_R8)
    y = machine.reg_read(UC_ARM_REG_R7)
    depth = machine.mem_read(ctx + 0xC03C + 224 * y + x, 1)[0]
    events.append(x | y << 8 | depth << 16)
    machine.reg_write(UC_ARM_REG_PC, 0x02099C60)


observed = []
event_hook = arm.hook_add(UC_HOOK_CODE, debris, observed, begin=0x02099BBC, end=0x02099BBC)
texture = 0x021A0000
pixels = rng.randbytes(256 * 192 * 2)
arm.mem_write(ctx + 0x27CC, pack("<I", texture))
arm.mem_write(texture + 20, pack("<I", 64))
arm.mem_write(texture + 64, pixels)
offsets = (c.c_uint * size)()
shades = (c.c_uint16 * size)()
events = (c.c_uint * 1024)()


def check_stamp(state, depths, start, case):
    count, counter, emitted = state
    assert arm.mem_read(ctx + 0xC03C, size) == depths.raw, case
    assert arm.mem_read(0x020BC760, 2) == pack("<H", count), case
    assert arm.mem_read(ctx + 0x16A88, 2) == pack("<H", counter), case
    assert observed == events[:emitted], case
    if count > start:
        dest = b"".join(pack("<I", 0x06820000 + n) for n in offsets[start:count])
        assert arm.mem_read(addresses + start * 4, len(dest)) == dest, case
        expected = bytes(shades)[start * 2:count * 2]
        assert arm.mem_read(colors + start * 2, len(expected)) == expected, case


for i, (x, y) in enumerate(points):
    tool = i % 4
    mode = i % 16
    strength = rng.randrange(1, 81)
    contact = 10 + tool
    weights = rng.randbytes(225) if i % 2 else bytes([1]) * 225
    arm.mem_write(0x020B0084 + tool * 225, weights)
    arm.mem_write(0x020AFB20 + tool * 2, pack("<H", strength))
    arm.mem_write(0x020AFB18 + tool * 2, pack("<H", contact))
    arm.mem_write(info + 120, pack("<H", mode << 12))
    start = [0, 4, size - 2, size - 1, 0][i % 5]
    state = (c.c_uint * 3)(start, i % 129, 0)
    depths = c.create_string_buffer(bytes([80]) * size, size)
    pattern = bytes(256 * 192) if i % 2 == 0 else field
    arm.mem_write(mask, pattern)
    arm.mem_write(ctx + 0xC03C, depths.raw)
    arm.mem_write(ctx + 0x16A88, pack("<H", state[1]))
    arm.mem_write(0x020BC760, pack("<H", start))
    observed.clear()
    end = [(31, 12), (200, 147), (0, 191), (222, 190), (112, 96)][i % 5]
    for reference in (None, strength + 30, 0, -1):
        target = end if reference is None else (-1, -1)
        params = (c.c_int * 9)(0xABCD0123, mode, strength, contact, x, y, reference or 0, *target)
        result = native.applyStamp(pattern, depths, pixels, weights, params, state,
                                   offsets, shades, events)
        arm.reg_write(UC_ARM_REG_R2, x)
        arm.reg_write(UC_ARM_REG_R3, y)
        if reference is None:
            arm.mem_write(0x02089BD4 + 20, pack("<HH", x, y))
            arm.mem_write(0x02089BD4 + 40, pack("<HH", *end))
            actual = call(0x020996CC, ctx, tool)
        else:
            arm.mem_write(0x023FF000, pack("<i", reference))
            actual = call(0x02099A08, ctx, tool)
        assert actual == result, (i, reference, actual, result)
        check_stamp(state, depths, start, (i, reference))

# Restore actual tool tables after synthetic inputs. Keep soil and the
# particle counter across frames, draining only the texture queue.
def original(address, length):
    pos = address - overlay.ramAddress
    data = bytes(overlay.data[pos:pos + length])
    arm.mem_write(address, data)
    return data


tools = original(0x020B0084, 225 * 3)
strengths = original(0x020AFB20, 6)
contacts = original(0x020AFB18, 6)
pattern = bytes(40 if (x - 112)**2 + (y - 96)**2 < 70**2 else 0
                for y in range(192) for x in range(256))
arm.mem_write(mask, pattern)
arm.mem_write(info + 120, pack("<H", 6 << 12))
for tool in range(3):
    weights = tools[225 * tool:225 * (tool + 1)]
    strength = unpack_from("<H", strengths, 2 * tool)[0]
    contact = unpack_from("<H", contacts, 2 * tool)[0]
    depths = c.create_string_buffer(bytes([80]) * size, size)
    arm.mem_write(ctx + 0xC03C, depths.raw)
    arm.mem_write(ctx + 0x16A88, bytes(2))
    state = (c.c_uint * 3)()
    previous = (194, 96)
    for frame in range(1, 151):
        radius = 82 - 12 * ((frame - 1) // 30)
        angle = frame * tau / 15
        end = round(112 + radius * cos(angle)), round(96 + radius * sin(angle))
        observed.clear()
        state[0] = state[2] = 0
        arm.mem_write(0x020BC760, bytes(2))
        arm.mem_write(0x02089BD4 + 20, pack("<HH", *previous))
        arm.mem_write(0x02089BD4 + 40, pack("<HH", *end))
        params = (c.c_int * 9)(0xABCD0123, 6, strength, contact, *previous, 0, *end)
        result = native.applyStamp(pattern, depths, pixels, weights, params, state,
                                   offsets, shades, events)
        assert call(0x020996CC, ctx, tool) == result, (tool, frame)
        check_stamp(state, depths, 0, (tool, frame))
        previous = end

print("Matched ARM9 for 8 scans, 8 initializations, 4096 shades, 128 brush samples, "
      "384 stamps, 128 strokes and 450 circular strokes")
arm.hook_del(event_hook)
compare_scatter(arm, call, native, ctx, mask)
compare_debris(arm, call, native, ctx, mask)
