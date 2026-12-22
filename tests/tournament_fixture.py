"""Shared initial state for the two screens after a tournament round."""
from struct import pack
from tournament_organiser_reference import (START, RUNNER, WORK, SAVE, DISPLAY, SPRITE_LIST, SPRITES, BUFFER,
                                           RECORD, RECORD_SIZE)


def start_screen(arm, call, rng, case, role, program, idle):
    arm.mem_write(WORK, bytes(0x1400))
    arm.mem_write(BUFFER, bytes(0x4800))
    arm.mem_write(SPRITES, bytes(0x1000))
    for i, (_, picture) in enumerate(SPRITE_LIST):
        arm.mem_write(SPRITES+76*i, pack('<I', picture))
    record = bytearray(rng.randbytes(RECORD_SIZE))
    guests = rng.sample(range(1, 16), rng.randrange(2, 16))
    members = 1 | sum(1 << s for s in guests)
    rounds = rng.randrange(1, 8)
    record[0x38], record[0x3D] = rounds, rng.randrange(rounds)
    record[0x3E:0x40] = pack('<H', members & rng.randrange(65536) | 1)
    record[0x2C6:0x2C8] = pack('<H', guests[0] if not role else 0)
    record[0x308:0x30C] = pack('<I', case//2 % 2)
    record[0x314:0x316] = pack('<H', members)
    record[0x280:0x2C0] = bytes(64)
    for i, slot in enumerate(guests):
        at = 0x40+36*slot
        record[at+28:at+36] = pack('<4H', slot, rng.randrange(8), rng.randrange(3), i+1)
        record[0x280+4*i:0x284+4*i] = pack('<I', RECORD+at)
    arm.mem_write(RECORD, bytes(record))
    initial = [role, rng.randrange(120), rng.randrange(120), rng.randrange(102),
               rng.randrange(32), rng.randrange(32), idle, members]
    arm.mem_write(WORK+0x1350, pack('<3i', *initial[1:4]))
    arm.mem_write(WORK+0x12E8, pack('<2H', *initial[6:]))
    arm.mem_write(DISPLAY+26, bytes(6))
    for at, level in zip((108, 220), initial[4:6]):
        arm.mem_write(DISPLAY+at, pack('<H', level))
    call(START, RUNNER, program)
    arm.mem_write(WORK+0x618, pack('<I', BUFFER))
    return bytes(record), initial, members, guests
