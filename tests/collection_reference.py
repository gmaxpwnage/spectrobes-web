"""Compare the storage of Spectrobes and the records of an awakening with the ARM9 code."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R4, UC_ARM_REG_SP)

CTX, SAVE, HEAP, RECORD = 0x02100000, 0x02130000, 0x02140000, 0x02150000
STORAGE = 0x02158000
STORED = 256*64
TABLES = ((0x1478, 140), (0x157C, 12), (0x1588, 12), (0x1604, 28), (0x1620, 20))
RAW = STORED+sum(size for _, size in TABLES)
ALLOCATE, FREE, TIMER_START, TIMER, SPECIES_ROW = 0x0201FBD0, 0x0201FB50, 0x02041098, 0x02040F40, 0x02023758


class Services:
    """Memory, the timer and the species table, which the test supplies."""

    def __init__(self, arm):
        self.arm, self.timer, self.row, self.rows = arm, 0, bytes(80), {}
        self.heap = HEAP
        self.saved = bytes(arm.mem_read(0x02089AF4, 4))
        arm.mem_write(0x02089AF4, pack('<I', SAVE))
        self.hooks = [arm.hook_add(UC_HOOK_CODE, self.serve, begin=at, end=at)
                      for at in (ALLOCATE, FREE, TIMER_START, TIMER, SPECIES_ROW)]
        arm.ctl_flush_tb()

    def serve(self, uc, pc, size, user):
        r = [uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        result = 0
        if pc == ALLOCATE:
            result, self.heap = self.heap, self.heap+(r[1]+31 & ~31)
            assert self.heap < RECORD
        elif pc == TIMER:
            result = self.timer
        elif pc == SPECIES_ROW:
            uc.mem_write(r[3], self.rows.get(r[1], self.row))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def close(self):
        for hook in self.hooks:
            self.arm.hook_del(hook)
        self.arm.ctl_flush_tb()
        self.arm.mem_write(0x02089AF4, self.saved)


def load(arm, raw):
    """Write the collection to the save and return a native copy."""
    arm.mem_write(STORAGE, raw[:STORED])
    at = STORED
    for offset, size in TABLES:
        arm.mem_write(SAVE+offset, raw[at:at+size])
        at += size
    return c.create_string_buffer(raw, RAW)


def read(arm):
    return bytes(arm.mem_read(STORAGE, STORED))+b''.join(bytes(arm.mem_read(SAVE+o, n)) for o, n in TABLES)


def storage(rng, count, numbers=None):
    """`count` records in use. Numbers come in runs, so that searches meet neighbors."""
    records = []
    while len(records) < count:
        first = rng.randrange(1, 65536)
        records += [first+i & 0xFFFF for i in range(min(count-len(records), rng.choice((1, 1, 3, 40))))]
    numbers = numbers or records
    rows = [pack('<14H', rng.randrange(1, 77), *(rng.randrange(65536) for _ in range(13)))+pack('<H', n or 1)
            + bytes(34) for n in numbers]
    blank = bytes(32)+b'\xff\xff'+bytes(30)
    return b''.join(rows)+blank*(256-count)


def random_word(timer):
    return (timer*0x5D588B656C078965+0x269EC3 & 2**64-1) >> 32


def candidate(timer):
    return random_word(timer)*0xFFFF >> 32 or 1


def compare_collection(arm, call, native):
    rng, services = Random(0x127E8), Services(arm)
    tables = lambda: bytes(rng.randrange(256) if rng.randrange(3) else 0 for _ in range(RAW-STORED))
    # The blank record of the game decides which places are free.
    call(0x02013970, RECORD)
    game_blank = bytes(arm.mem_read(RECORD, 64))
    species = [*range(1, 23), *range(101, 123), *range(201, 223)]
    full = collisions = 0
    # Timers whose random number is 0, which becomes 1.
    no_number = [timer for timer in range(65536) if not (random_word(timer)*0xFFFF >> 32)][:1]
    for case in range(700):
        count = rng.choice((0, 1, 5, 14, 15, 16, 100, 250, 254, 255, 256, rng.randrange(257)))
        services.timer, services.heap = rng.choice((*no_number, rng.randrange(65536))), HEAP
        numbers = None
        if case % 2 and count:
            # Put the first candidate and its neighbors in the storage.
            near = candidate(services.timer)
            start = rng.randrange(count+1)
            numbers = [near-start+i & 0xFFFF for i in range(count)]
            if case % 4 == 1:
                numbers = [rng.choice(numbers) if rng.randrange(4) == 0 else rng.randrange(1, 65536) for _ in numbers]
                numbers[0] = near
        raw = storage(rng, count, numbers)
        # Damaged saves can have holes, which the search may or may not find.
        holes = {rng.randrange(1, 256) for _ in range(rng.randrange(6))} if case % 5 == 0 else ()
        raw = b''.join(game_blank if i >= count or i in holes else raw[64*i:64*i+64] for i in range(256))+tables()
        mine = load(arm, raw)
        collisions += any(unpack_from('<H', raw, 64*i+28)[0] == candidate(services.timer) for i in range(count))
        if count < 256:
            assert call(0x02012A20, STORAGE) & 0xFFFF == native.spectrobeNumber(mine, services.timer), (case, count)
            services.heap = HEAP
        kind = rng.choice(species)
        services.row = bytes(54)+pack('<H', rng.randrange(65536))+bytes(24)
        record = pack('<8H4B2I2H16H', kind, *(rng.randrange(65536) for _ in range(7)), rng.randrange(3),
                      rng.randrange(100), rng.choice((0, 1, 2, 3, 4, 5)), rng.randrange(4),
                      *(rng.randrange(2**32) for _ in range(2)), *(rng.randrange(65536) for _ in range(18)))
        arm.mem_write(RECORD, record)
        stored = call(0x020127E8, STORAGE, RECORD, 1)
        assert stored == native.storeSpectrobe(mine, record, unpack_from('<H', services.row, 54)[0], services.timer)
        assert read(arm) == mine.raw, (case, count, kind)
        full += not stored
        for kind in rng.sample(species, 4):
            detail = rng.randrange(3)
            for query, entry in enumerate((0x02013BAC, 0x02013CD0, 0x02013C2C)):
                assert bool(call(entry, kind, detail)) == native.collectionKnows(mine, query, kind, detail)
            for part in range(3):
                call(0x0201269C, kind, part)
                native.addCustomPart(mine, kind, part)
            assert read(arm) == mine.raw, (case, kind)
    services.close()
    print(f'Matched 700 stored Spectrobes, {collisions} with a number in use and {full} refused')


def compare_awakened_records(arm, call, native, rom):
    rng, services = Random(0xA55D0), Services(arm)
    main = bytes(rom.loadArm9().sections[0].data)
    pack_file = bytes(rom.getFileByName('PackData/_out_US.pck'))
    table = lambda file: pack_file[slice(*unpack_from('<2I', main, 0x5F8B8+4*file))]
    fossils, species = table(0x7CD), table(0x7D2)
    call(0x02013970, RECORD)
    blank = bytes(arm.mem_read(RECORD, 64))
    for case in range(660):
        arm.mem_write(CTX, bytes(0x4000))
        child = case % 22+1
        row = species[80*(child-1):80*child]
        if case >= 330:  # Larger values than the game has, to see the rounding.
            row = row[:2]+bytes(rng.randrange(256) for _ in range(78))
        services.rows = {child: row}
        count = rng.choice((1, 2, 50, 98, 99))
        place = rng.choice((0, count-1, rng.randrange(count)))
        records = [(rng.randrange(501, 523), rng.randrange(101), rng.randrange(16)) for _ in range(count)]
        records[place] = 500+child, rng.choice((0, 25, 50, 80, 100)), rng.randrange(16)
        bag = b''.join(pack('<HBB', *r) for r in records)+bytes(4*(99-count))
        color, counter = rng.randrange(3), rng.choice((0, 9, 99, 998, 999, rng.randrange(1000)))
        arm.mem_write(SAVE+0x12E8, bag)
        arm.mem_write(SAVE+0x1474, pack('<H', counter))
        arm.mem_write(SAVE+8, bytes(80))
        arm.mem_write(CTX+0x330A, pack('<h', 500+child))
        arm.mem_write(CTX+0x330E, pack('<H', records[place][2] & 1))
        arm.mem_write(CTX+0x3198, pack('<H', place))
        arm.mem_write(CTX+0x3316, pack('<H', color))
        arm.mem_write(CTX+0x34D0, fossils[32*(child-1):32*child])
        call(0x020A55D0, CTX)
        mine = c.create_string_buffer(64)
        picture = native.awakenedSpectrobeRecord(pack('<HBB', *records[place]), row, color, mine)
        # The number is a placeholder until the record is stored.
        theirs = bytearray(arm.mem_read(CTX+0x3540, 64))
        assert theirs[:28] == mine.raw[:28], (case, theirs.hex(), mine.raw.hex())
        assert unpack('<H', arm.mem_read(CTX+0x3322, 2))[0] == picture, case

        services.heap = HEAP
        # The game's blank fossil keeps four bits of whatever was on the stack.
        arm.mem_write(0x023FE000, bytes(0x1000))
        call(0x020A55A0, CTX)
        left = c.create_string_buffer(bag, 396)
        native.removeFossil(left, place)
        assert arm.mem_read(SAVE+0x12E8, 396) == left.raw, (case, count, place)

        call(0x020A5440, CTX)
        name = (c.c_uint16*7)()
        assert unpack('<H', arm.mem_read(SAVE+0x1474, 2))[0] == \
            native.defaultName(fossils[32*(child-1):32*child], counter, name)
        assert arm.mem_read(CTX+0x3560, 14) == bytes(name) == arm.mem_read(CTX+0x33A8, 14), case
        assert unpack('<H', arm.mem_read(CTX+0x33A4, 2))[0] == 6

        # Confirming the name stores the record, its part and flag 626.
        services.timer, services.heap = rng.randrange(65536), HEAP
        used = rng.randrange(256)
        raw = storage(rng, used)[:64*used]+blank*(256-used)+bytes(RAW-STORED)
        collection = load(arm, raw)
        arm.mem_write(SAVE+0x1120, pack('<I', STORAGE))
        record = bytes(arm.mem_read(CTX+0x3540, 64))
        arm.reg_write(UC_ARM_REG_R4, CTX)
        arm.reg_write(UC_ARM_REG_SP, arm.reg_read(UC_ARM_REG_SP) & ~63)
        arm.emu_start(0x020AA69C, 0x020AA72C)
        flag = unpack('<I', arm.mem_read(SAVE+8+4*(626//32), 4))[0] >> 626 % 32 & 1
        assert flag == native.finishAwakeningOf(collection, record, records[place][2],
                                                unpack_from('<H', row, 54)[0], services.timer) == 1
        assert read(arm) == collection.raw, (case, records[place])
    services.close()
    print('Matched 660 awakenings from the fossil to the storage')
