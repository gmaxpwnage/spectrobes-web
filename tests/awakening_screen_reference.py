"""Files, layers and first sprites of the awakening machine's screens."""
import ctypes as c
from itertools import product
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_SP

CTX, SAVE, HEAP, REGISTERS, SLOTS = 0x02140000, 0x02160000, 0x02170000, 0x02089C10, 0x02089CF0
SELECTION, LISTENING, REVEAL, SPRITES = 0x020A8118, 0x020A4094, 0x020A3DD8, 0x020A3ADC
REGISTER_SETUP, ENTRY, SHUTTERS = 0x020A2DC0, 0x020A8434, 0x020AF73C
LOAD, READ, COPY, SPRITE, FLAG = 0x0201E3C4, 0x0201E184, 0x02042568, 0x0201D068, 0x02017344
NAME, COLORS, TEXT, ALLOCATE, TAKE, TAG = 0x02023394, 0x020215F4, 0x02020E08, 0x0201FBD0, 0x02007114, 0x02006E08
# The label under the chosen fossil belongs to the carousel and has its own test.
IGNORED = (0x0201E7EC, 0x02042598, 0x0201FB50, 0x02021828, 0x020215E4, 0x020A9B14, 0x020A9C8C, 0x020A9BD0,
           # Hardware that the register setup turns on: video memory banks and the 3D engine.
           0x020418B4, 0x0203A51C, 0x0203AA48, 0x0203AD54, 0x0203AC60, 0x0203B124, 0x0203B290, 0x0203A920, 0x0203A99C)
# The sprite's description, in the order of AwakeningSprite::Part.
PARTS = (0x020BBA08, 0x020BB780, 0x020BB7F8, 0x020BB7EC, 0x020BB924, 0x020BB804, 0x020BB990, 0x020BB9D8,
         0x020BB81C, 0x020BB888, 0x020BBBE8, 0x020BC37C)
FIRST_WAVE, SECOND_WAVE, UNUSED = 0x662, 0x663, 0x666


def compare_awakening_screens(arm, call, native):
    rng = Random(0xA4094)
    files, reads, sprites, texts, colors, names = [], [], [], [], [], []
    story = heap = 0

    def stub(uc, pc, size, user):
        nonlocal heap
        r = [uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        stack = unpack('<5I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 20))
        result = 0
        if pc == LOAD:
            assert r[1:3] == [0x111, 0x222]
            files.append((r[3], stack[0]))
        elif pc == READ:
            result = HEAP+r[3]*16
            reads.append(r[3])
        elif pc == COPY:
            # Files read by hand go to the address of one of the loader's slots.
            if r[0] == HEAP:
                colors.append(r[1])
            else:
                places = [unpack('<I', uc.mem_read(SLOTS+28*i, 4))[0] for i in (5, 17)]
                files.append(((r[0]-HEAP)//16, (5, 17)[places.index(r[1])]))
        elif pc == SHUTTERS:
            assert r[1] == 0 and unpack('<I', uc.mem_read(CTX+0x296C, 4))[0] == HEAP+reads[-1]*16
        elif pc == SPRITE:
            assert r[0] == CTX+0x4B8
            assert r[1] == (0x07000000 if stack[0] == PARTS[-1] else 0x07000400)
            sprites.append((PARTS.index(stack[0]), c.c_int16(r[2]).value, c.c_int16(r[3]).value))
            result = HEAP
        elif pc == FLAG:
            assert r[0] == 329
            result = story
        elif pc == NAME:
            names.append((r[0], r[1], r[2], r[3]-CTX))
        elif pc == COLORS:
            colors.append(tuple(r[:3]))
        elif pc == TEXT:
            assert unpack('<I', uc.mem_read(0x0208A7B8, 4))[0] == CTX+0x3584
            texts.append((r[1], stack[0] & 255, *stack[1:5]))
        elif pc == ALLOCATE:
            result = HEAP
        elif pc == TAKE:
            heap += 1024
            result = HEAP+0x8000+heap
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (LOAD, READ, COPY, SPRITE, FLAG, NAME, COLORS, TEXT, ALLOCATE, TAKE, TAG, SHUTTERS, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    # The loader reads its addresses back from the registers of both screens.
    mapped = {begin: end for begin, end, _ in arm.mem_regions()}
    missing = [page for page in (0x04000000, 0x04001000) if not any(a <= page <= b for a, b in mapped.items())]
    for page in missing:
        arm.mem_map(page, 0x1000)
    saved = {at: bytes(arm.mem_read(at, size)) for at, size in
             ((0x02089AF4, 4), (REGISTERS, 0xE0), (SLOTS, 22*28), (0x0208A7B8, 4), (0x02089B64, 4))}
    arm.mem_write(0x02089AF4, pack('<I', SAVE))
    arm.mem_write(SAVE+0x1C64, pack('<2I', 0x111, 0x222))
    native.awakeningScreen.argtypes = [c.c_int, c.c_int] + [c.c_void_p]*3

    def registers():
        main, sub = (unpack('<I4x4H', arm.mem_read(REGISTERS+at, 16)) for at in (0, 0x70))
        return [main[0], sub[0], *main[1:], *sub[1:]]

    screens = messages = 0
    for story, _ in product(range(2), range(40)):
        # Each screen keeps what the last one set.
        for which, entry in ((3, ENTRY), (1, LISTENING), (2, REVEAL), (0, SELECTION)):
            for log in (files, reads, sprites, texts, colors, names):
                log.clear()
            heap = 0
            flags, picture = rng.randrange(3), rng.randrange(1, 400)
            arm.mem_write(CTX+0x330E, pack('<H', flags)), arm.mem_write(CTX+0x3322, pack('<H', picture))
            arm.mem_write(CTX+0x3328, pack('<I', story))
            if which == 3:
                arm.mem_write(REGISTERS, bytes(0xE0))
                call(REGISTER_SETUP, CTX)
            else:
                # Backgrounds that the scene leaves alone can have any tiles and maps.
                for at in (0x7A, 0x7E):
                    arm.mem_write(REGISTERS+at, pack('<H', rng.randrange(1 << 13)))
            before = registers()
            call(entry, CTX)
            mine = (c.c_int*80)()
            size = native.awakeningScreen(which, story, pack('<2I', *before[:2]), pack('<8H', *before[2:]), mine)
            assert [value & 0xFFFFFFFF for value in mine[:10]] == registers(), (which, story, mine[:10], registers())
            assert sorted(zip(mine[26:size:2], mine[27:size:2])) == sorted(files), (which, story, files)
            if which != 2:
                # The loader has worked out the places from the same registers.
                slots = [unpack('<I', arm.mem_read(SLOTS+28*i, 4))[0] for i in range(22)]
                for engine, background in product(range(2), range(4)):
                    tiles, place = mine[10+8*engine+2*background:][:2]
                    base = 0x06000000+0x200000*engine
                    assert slots[4+4*engine+background] in (base, base+tiles), (which, engine, background)
                    if (which, engine, background) != (0, 0, 0):
                        assert slots[14+4*engine+background] in (base, base+place), (which, engine, background)
            if which == 1:
                assert reads == [FIRST_WAVE, SECOND_WAVE, UNUSED]
            if which == 3:
                entry_values = (c.c_int*4)()
                native.awakeningEntry(entry_values)
                scrolls = unpack('<H2xH', arm.mem_read(REGISTERS+20, 6))
                assert entry_values[:] == [*reads, *scrolls, unpack('<H', arm.mem_read(REGISTERS+0x6C, 2))[0]]
                assert arm.mem_read(REGISTERS+0xDC, 2) == arm.mem_read(REGISTERS+0x6C, 2)
            if which == 2:
                assert sprites == [(len(PARTS)-1, 0, 0)]
                message = (c.c_int*8)()
                shown = native.partMessage(flags, message)
                assert shown == len(texts) == len(names), flags
                if shown:
                    assert names == [(0, picture, 1, 0x3580)]
                    assert texts == [tuple(message[:6])]
                    tiles = unpack('<I', arm.mem_read(SLOTS+28*5, 4))[0]
                    assert colors == [(0, 0, message[6]), tiles+message[7]], colors
                    messages += 1
            screens += 1

    placed = 0
    for descriptor, both in product(range(0, 1 << 16, 13), range(2)):
        sprites.clear()
        arm.mem_write(CTX+0x34EE, pack('<H', descriptor)), arm.mem_write(CTX+0x3328, pack('<I', both))
        call(SPRITES, CTX)
        mine = (c.c_int*80)()
        size = native.awakeningSprites(descriptor, both, mine)
        assert sorted(zip(mine[0:size:3], mine[1:size:3], mine[2:size:3])) == sorted(sprites), (descriptor, both, sprites)
        placed += len(sprites)
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    for at, data in saved.items():
        arm.mem_write(at, data)
    for page in missing:
        arm.mem_unmap(page, 0x1000)
    print(f'Matched {screens} awakening screens, {messages} part messages and {placed:,} sprites')
