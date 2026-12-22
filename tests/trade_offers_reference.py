"""The trade decision step (020B4854) and its pen and message handlers."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
from trade_menu_reference import WORK, SAVE, DISPLAY, PEN, KEYS, SOUND, SAVE_POINTER, WORK_POINTER
from spectrobe_list_reference import PART_ROW, SPECIES_ROW, _record

BUFFER, PACKET, SOURCE = 0x02160000, 0x020E9BA0, 0x021A0000
MAIN, SEND, MESSAGE, QUESTION, REBUILD = 0x020B4854, 0x0202521C, 0x020B8B44, 0x020B8CB0, 0x020BD2D8
DRAW = (0x020B9390, 0x020BA138, 0x020BAEAC, 0x020B922C, 0x020BACE8, 0x020B90E0, 0x020BABF8, 0x020BCC54,
        0x020B982C, 0x020B8F28, 0x020BA044, 0x020B9EA4, 0x020B9CC8, 0x020B9A8C, 0x020BA4B4, 0x0201E294)
FIELDS = (BUFFER, BUFFER+4, BUFFER+0x2590, BUFFER+0x2594, BUFFER+0x2598, BUFFER+0x25A0, BUFFER+0x25A8,
          BUFFER+0x9964, WORK+0x1374, WORK+0x1300, WORK+0x1304, WORK+0x1308, WORK+0x1310, WORK+0x1314)


def compare_trade_offers(arm, call, native):
    rng = Random(0xB4854)
    events, hits = [], Counter()
    read = lambda at: unpack('<i', arm.mem_read(at, 4))[0]

    def stub(uc, pc, size, user):
        result = 0
        if pc == SOUND:
            events.append(uc.reg_read(UC_ARM_REG_R2))
        elif pc == MESSAGE:
            events.append(uc.reg_read(UC_ARM_REG_R1))
        elif pc == QUESTION:
            events.append(100)
        elif pc == REBUILD:
            events.append(101)
        elif pc == SEND:
            assert (uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1), uc.reg_read(UC_ARM_REG_R2)) == (PACKET, 64, 0x020CA148)
            events.append(102)
            result = taken
        elif pc in (0x02012930, 0x020125E8):
            events.append(103)
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=pc, end=pc) for pc in
             (*DRAW, SOUND, MESSAGE, QUESTION, REBUILD, SEND, SPECIES_ROW, PART_ROW, 0x02023810, 0x02012558, 0x020BC8C0,
              0x02012930, 0x020125E8, 0x0201269C, 0x020127E8, 0x0209F474, 0x020CBE64)]
    arm.ctl_flush_tb()
    saved = [(at, bytes(arm.mem_read(at, n))) for at, n in
             ((SAVE_POINTER, 4), (WORK_POINTER, 4), (DISPLAY, 224), (PEN, 24), (KEYS, 16), (PACKET, 64))]
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    arm.mem_write(WORK_POINTER, pack('<I', WORK))
    arm.mem_write(WORK+0x618, pack('<I', BUFFER))
    arm.mem_write(SAVE+0x1120, pack('<I', SOURCE))
    arm.mem_write(SOURCE, _record(rng, 100, 0))
    native.tradeOfferStep.argtypes = [c.c_void_p]*3
    for case in range(16000):
        category, hosting, taken = rng.randrange(3), rng.randrange(2), rng.randrange(2)
        phase = rng.choice((0, 0, 0, 0, 1, 2, 2, 3, 4, 5, 6, 7))
        pen = rng.choice((0, 0, 0, 2, 3, 4, 5, 6, 6)) if phase == 0 else 0
        count = rng.randrange(1, (257, 139, 100)[category])
        scroll = rng.randrange((2345, 1193, 809)[category])
        selected = rng.randrange(count) if pen == 6 else -1
        flags = [rng.randrange(2) for _ in range(6)]
        initial = [phase, pen, selected, 0, 0, scroll, rng.randrange(4), rng.choice((1, 2, 99)), *flags]
        for at, value in zip(FIELDS, initial):
            arm.mem_write(at, pack('<i', value))
        arm.mem_write(WORK+0x62C, pack('<iii', -1, 2, 0))
        arm.mem_write(WORK+0x130C, pack('<I', SOURCE))
        arm.mem_write(BUFFER+0x2584, pack('<I', count))
        if selected >= 0:
            arm.mem_write(BUFFER+0x994+28*selected, pack('<3I', SOURCE if not category else 1, 0, SOURCE))
        arm.mem_write(SAVE+0x164A, pack('<H', hosting))
        arm.mem_write(SAVE+0x1B18, pack('<i', category))
        pressed, held, released = rng.randrange(2), rng.randrange(2), rng.randrange(2)
        x = rng.choice((0, 47, 48, 95, 96, 159, 160, 191, 192, 207, 208, 239, 240, 255))
        y = rng.choice((0, 19, 20, 31, 32, 35, 37, 38, 47, 48, 100, 171, 172, 181, 182, 183, 184, 191))
        last_x, last_y = rng.choice((116, 117, 129, 141, 142)), rng.choice((5, 17, 22))
        keys, down = rng.choice((0, 1, 2, 3, 16, 32)), rng.choice((0, 0, 0, 256, 512))
        if phase == 2 and rng.randrange(2):
            x, y = rng.choice((48, 95, 160, 207)), rng.choice((172, 183))
        words = [rng.randrange(36, 43), rng.randrange(36, 43)]
        if phase in (3, 4) and rng.randrange(2):
            words = [rng.choice((39, 40)), rng.choice((39, 40))]
        if phase == 7 and rng.randrange(2):
            words = [41, 41]
        arm.mem_write(WORK+0x12A2, pack('<3H', words[0], 0, words[1]))
        arm.mem_write(PEN+2, pack('<H12x4H', held | pressed << 2 | released << 3, x, y, last_x, last_y))
        arm.mem_write(KEYS+10, pack('<H2xH', down, keys))
        inputs = [pressed, held, released, x, y, last_x, last_y, keys, down, *words, hosting, category, count, taken]
        events.clear()
        call(MAIN, WORK)
        data, got = (c.c_int*17)(*initial), (c.c_int*16)()
        n = native.tradeOfferStep(data, (c.c_int*15)(*inputs), got)
        expected = [read(at) for at in FIELDS] + [read(WORK+0x12E8) & 65535, read(WORK+0x62C), read(WORK+0x634)]
        assert got[:n] == events and data[:] == expected, (case, initial, inputs, got[:n], events, data[:], expected)
        hits.update(events)
    for hook in hooks:
        arm.hook_del(hook)
    for at, value in saved:
        arm.mem_write(at, value)
    arm.ctl_flush_tb()
    assert all(hits[k] for k in (100, 101, 102, 103)), hits
    print(f'Matched 16,000 trade offer steps with {hits[102]} sends, {hits[103]} exchanges and {hits[101]} returns')


def compare_trade_exchange(arm, call, native, rom):
    """Run the release and the final exchange frame with the real save routines."""
    from collection_reference import Services, HEAP, RAW, STORED, STORAGE, load, read, storage
    rng = Random(0xB4954)
    bank = rom.getFileByName('PackData/_out_US.pck')
    def table(number):
        start, end = unpack('<2I', arm.mem_read(0x0205F8B8+4*number, 8))
        return bytes(bank[start:end])
    species, parts = table(0x7D2), table(2000)
    service = Services(arm)
    # The collection service uses a different save area from the menu fixtures.
    from collection_reference import SAVE as base
    saved = [(at, bytes(arm.mem_read(at, n))) for at, n in
             ((WORK_POINTER, 4), (KEYS, 16), (PEN, 24), (PACKET, 64))]
    def stub(uc, pc, size, user):
        if pc == PART_ROW:
            number = uc.reg_read(UC_ARM_REG_R1)
            uc.mem_write(uc.reg_read(UC_ARM_REG_R3), parts[54*(number-1):54*number])
        uc.reg_write(UC_ARM_REG_R0, int(pc == SEND))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in
             (PART_ROW, SEND, SOUND, 0x020B889C, 0x020CBE64, 0x02023810)]
    arm.ctl_flush_tb()
    # Keep the work area outside the collection allocator.
    work = 0x021B0000
    arm.mem_write(WORK_POINTER, pack('<I', work))
    arm.mem_write(PEN+2, pack('<H16x2H', 0, 129, 17))
    arm.mem_write(KEYS, bytes(16))
    native.tradeApply.argtypes = [c.c_int]*3 + [c.c_void_p]*6 + [c.c_int, c.c_void_p]
    for case in range(360):
        category = case % 3
        arm.mem_write(work, bytes(0x1400))
        arm.mem_write(work+0x618, pack('<I', BUFFER))
        arm.mem_write(base+0x1120, pack('<I', STORAGE))
        arm.mem_write(base+0x1B18, pack('<I', category))
        count = rng.choice((1, 2, 6, 7, 18, 90, 255, 256))
        n = rng.randrange(1, 100)
        index = rng.randrange((count, 138, n)[category])
        raw = storage(rng, count)+rng.randbytes(RAW-STORED)
        mine = load(arm, raw)
        fossils = b''.join(pack('<HBB', rng.randrange(501, 523), rng.randrange(101), rng.randrange(16))
                           for _ in range(n)) + bytes(4*(99-n))
        team = bytearray(rng.randbytes(448))
        if category == 0:
            team[30:32] = raw[64*index+28:64*index+30]
        team = bytes(team)
        arm.mem_write(base+0x1124, team)
        arm.mem_write(base+0x12E8, fossils)
        service.timer, service.heap = rng.randrange(65536), HEAP
        kind = rng.choice((1, 12, 101, 115, 201, 222))
        row = kind - (1 if kind < 101 else 79 if kind < 201 else 157)
        service.row = species[80*row:80*row+80]
        incoming = pack('<H', kind)+rng.randbytes(14)+bytes([rng.randrange(3), rng.randrange(100), rng.randrange(6), 0])+rng.randbytes(44)
        if category == 1:
            incoming = pack('<I', rng.randrange(1, 139))+rng.randbytes(60)
        elif category == 2:
            incoming = pack('<HBB', rng.randrange(501, 523), rng.randrange(101), rng.randrange(16))+rng.randbytes(60)
        outgoing = rng.randbytes(64)
        arm.mem_write(PACKET, outgoing)
        arm.mem_write(BUFFER+0x2590, bytes(4))
        arm.mem_write(BUFFER+0x994, pack('<3I', STORAGE+index*64 if category == 0 else index, 0, base+0x12E8+4*index))
        call(0x020B8624, work)
        assert unpack('<I', arm.mem_read(work+0x1300, 4))[0] == 1
        call(0x020CA148, 1)
        arm.mem_write(SOURCE, incoming)
        call(0x020CA0F0, 0, SOURCE, 64)
        assert arm.mem_read(base+0x1B20, 64) == incoming
        assert arm.mem_read(work+0x1304, 4) == arm.mem_read(work+0x1310, 4) == pack('<I', 1)
        arm.mem_write(work+0x1304, bytes(4))
        arm.mem_write(work+0x1310, bytes(4))
        arm.mem_write(BUFFER, pack('<2I', 5, 0))
        arm.mem_write(BUFFER+0x9964, pack('<i', 1))
        call(MAIN, work)
        ours, ours_team, ours_fossils = (c.create_string_buffer(data, len(data)) for data in (outgoing, team, fossils))
        native.tradeApply(category, index, service.timer, mine, ours_team, ours_fossils, incoming, ours,
                          species, len(species), parts)
        assert ours.raw == arm.mem_read(PACKET, 64), (case, index, 'outbound')
        assert ours_team.raw == arm.mem_read(base+0x1124, 448), (case, 'team')
        theirs = read(arm)
        assert mine.raw == theirs, (case, index, [i for i in range(RAW) if mine.raw[i] != theirs[i]][:12])
        actual = arm.mem_read(base+0x12E8, 396)
        assert ours_fossils.raw == actual, (case, index, n, [(i,a,b) for i,(a,b) in enumerate(zip(ours_fossils.raw, actual)) if a != b][:10])
    for hook in hooks:
        arm.hook_del(hook)
    for at, data in saved:
        arm.mem_write(at, data)
    service.close()
    print('Matched 360 trade packets and the resulting storage, team, fossil and part records')
