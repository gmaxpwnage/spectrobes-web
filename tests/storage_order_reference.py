"""Resident code 02012224 (sorting the storage and the fossils) and 020120BC (characters from the network)."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from screen_harness import Screen

RECORDS, WORK, TEXT, TABLE = 0x02240000, 0x02250000, 0x02260000, 0x02075380


def compare_storage_order(rom, native, cases=80, seed=0x02012224):
    rng, screen = Random(seed), Screen(rom, 6)
    screen.install({0x0201FBD0: lambda heap, size: WORK, 0x0201FB50: lambda heap, at: screen.check(at == WORK)})
    for case in range(cases):
        kind, order, records = case // 4 % 2, case % 4, bytearray()
        filled = rng.random()
        for i in range(256 if kind else 99):
            number = rng.choice((1, 2, 3)) * 100 + rng.randrange(1, 40) if kind else rng.randrange(1, 400)
            if rng.random() > filled:
                number = 0
            records += pack('<H', number) + rng.randbytes(62 if kind else 2)
            if kind and rng.random() < .5:  # the same number in the tail as another
                records[-36:-34] = pack('<H', rng.randrange(8))
        mine = (c.c_uint8 * len(records))(*records)
        screen.write(RECORDS, bytes(records))
        screen.call(0x02012224, RECORDS, kind, order, count=20000000)
        native.storageOrderSort(kind, order, mine)
        assert screen.read(RECORDS, len(records)) == bytes(mine), (case, kind, order)
    table = screen.read(TABLE, 521 * 4)
    known = [unpack_from('<H', table, 4 * i)[0] for i in range(521)]
    text = [*known, *range(0x3000, 0x3100), *range(256), *(rng.randrange(1 << 16) for _ in range(3000))]
    screen.write(TEXT, pack(f'<{len(text)}H', *text))
    screen.call(0x020120BC, TEXT, len(text), count=20000000)
    mine = (c.c_uint16 * len(text))(*text)
    native.characterCodesConvert(table, mine, len(text))
    assert screen.read(TEXT, 2 * len(text)) == bytes(mine)
    print(f'Storage order: {cases} sorted lists and {len(text):,} characters match')
