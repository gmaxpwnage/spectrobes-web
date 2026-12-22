"""Overlay 3: the sprite and window callbacks of the picture book and the records that show them."""
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, Screen

STATE, TEXTS, LAYERS = 0x02211BB4, 0x02281000, 0x06000000
SPRITES = (0x020A5854, 0x020A57A0, 0x020A5988, 0x020A5898, 0x020A5B3C, 0x020A59EC, 0x020A5C20, 0x020A5B84, 0x020A5DB0,
           0x020A5C8C, 0x020A5FD4, 0x020A5E7C, 0x020A63E8, 0x020A62C0, 0x020A64C8, 0x020A64B8, 0x020A6484, 0x020A6838,
           0x020A676C, 0x020A6A30, 0x020A6F00, 0x020A6EA4, 0x020A70E0, 0x020A7018, 0x020A6F74, 0x020A6F18, 0x020A6FF8,
           0x020A6F90)
WINDOWS = (0x020A7268, 0x020A71F4, 0x020A799C, 0x020A78EC, 0x020A7730, 0x020A75D8, 0x020A77C4, 0x020A7788, 0x020A7B8C,
           0x020A7C84, 0x020A7C00, 0x020AC798)
CASES = 40000


def compare_book_pictures(rom, native, cases=CASES, seed=0x020A3338):
    rng = Random(seed)
    screen = Screen(rom, 3, STATE)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)
    screen.write(0x02089CF0, b''.join(pack('<I24x', LAYERS + 0x10000 * i) for i in range(26)))
    screen.write(0x02089AF4, pack('<I', 0x02240000))
    screen.write(0x02241C64, pack('<II', 5, 6))

    def allocate(heap, size):
        at = screen.allocate(heap, size)
        screen.write(at, bytes(size))
        return at

    def name(zero, a, b, picture):
        form, size, one, buffer = (screen.stack(i) for i in range(4))
        assert (zero, a, b, picture, size, one) == (0, 5, 6, 0x5C7, 1024, 1)
        log((27, form, buffer))

    def title(zero, a, b, picture):
        start, size, one, layer, tile = (screen.stack(i) for i in range(5))
        assert (zero, a, b, picture, size, one) == (0, 5, 6, 0x5CF, 128, 1)
        log((29, start, layer, tile))

    icon = lambda which: lambda a, item, one, at: screen.check((a, one) == (0, 1)) or log((28, which, item, at))
    screen.install({
        0x02007020: allocate, 0x02007114: allocate, 0x02042554: lambda value, to, n: log((20, value, to, n)),
        0x02042568: lambda a, b, n: log((21, a, b, n)), 0x020A6150: lambda cell, palette: log((26, cell, palette)),
        0x020227C8: name, 0x020228E4: title, 0x020226C0: icon(0x020226C0), 0x020222B8: icon(0x020222B8),
    })
    placed = 0
    for which, entry in enumerate((0x020A3338, 0x020A3338, 0x020A3114)):
        screen.write(STATE, bytes(768))
        screen.write(STATE + 532, b'\xff' if which == 0 else b'\0')
        placed += screen.compare_placements(native.bookPlacementRun, which, entry, STATE - 0x11BB4, 0,
                                            (0x11B8C, 0x11B88, 0x11B98), 6 if which == 2 else 0)
    callbacks = [(0, a) for a in SPRITES] + [(1, a) for a in WINDOWS]
    for case in range(cases):
        kind, callback = callbacks[case % len(callbacks)]
        text_window = callback == 0x020AC798
        data = bytearray(rng.randbytes(768))
        page = rng.randrange(2)
        rows = 7 if page else 25
        row = rng.randrange(rows)
        pack_into('<I', data, 0, rng.randrange(75 if callback in (0x020A5DB0, 0x020A5FD4) else 7 if callback == 0x020A7730 else rows))
        data[12], data[13], data[14] = rng.randrange(32) | few(0, 1), page, few(page, page, page, 1 - page)
        for i in range(32):
            at = 24 + 20 * i
            pack_into('<3H', data, at, *(few(0xFFFF, rng.randrange(300)) for _ in range(3)))
            pack_into('<3b', data, at + 8, *(few(-2, -1, i % 7) for _ in range(3)))
            pack_into('<I', data, at + 16, few(0, TEXTS + 2 * rng.randrange(9999)))
        names = max(0, min(960, 40 * row + few(0, -40, 40, rng.randrange(-300, 300))))
        pack_into('<h', data, 664, names)
        pack_into('<h', data, 672, few(0, 0, 0, 12, -12))
        pack_into('<h2xh', data, 712, rng.randrange(109), few(0, rng.randrange(109)))
        pack_into('<hhh', data, 760, rng.randrange(256), rng.randrange(192), few(row, row, rng.randrange(rows)))
        if text_window:
            wide, high = rng.randrange(1, 33), rng.randrange(1, 9)
            pack_into('<IHBBHH', data, 0, few(0, TEXTS), rng.randrange(3), wide, high, rng.randrange(255), rng.randrange(64))
        screen.limits = (255, 64) if text_window else (256, 256)
        screen.write(0x02089BD6, pack('<H', few(0, 4, 8, 12)))
        screen.write(0x02089BFC, pack('<hh', rng.randrange(256), rng.randrange(192)))
        item = bytearray(rng.randbytes(68 if kind else 76))
        if kind:
            pack_into('<I', item, 20, rng.randrange(26))
            pack_into('<H', item, 32, rng.randrange(1000))
            pack_into('<III', item, 44, BUFFERS, STATE, 25 + row % 7 if callback == 0x020A75D8 else 40 * (row + 1))
            pack_into('<HH', item, 60, few(0, 1) if callback in (0x020A75D8, 0x020A7788) else row, few(row, row + 25))
            item[64], item[65] = rng.randrange(2), rng.randrange(2)
        else:
            by_y = callback in (0x020A57A0, 0x020A5898, 0x020A5E7C)
            pack_into('<ii', item, 20, *(rng.randrange(256) << 16 for _ in range(2)))
            pack_into('<II', item, 48, BUFFERS, STATE)
            pack_into('<II', item, 56, *((40 * row + 24, rng.randrange(256)) if by_y else (rng.randrange(256), 40 * row + 24)))
            if callback == 0x020A59EC:
                start = 88 << 16
                pack_into('<i', item, 20, start + (few(0, 20, 100, 112) << 16))
                pack_into('<II', item, 56, start, 40 * row + 24 << 16)
            words = {0x020A59EC: (row, rng.randrange(6), rng.randrange(5), 0), 0x020A7018: (rng.randrange(3), 0, few(3, 57, 58, 59), 0),
                     0x020A5B84: (row % 8, row, rng.randrange(2), 0), 0x020A5C8C: (row * 3 % 18, 1, rng.randrange(3), row),
                     0x020A5E7C: (row * 3 % 18, 1, rng.randrange(3), few(row, row, rng.randrange(25))),
                     0x020A62C0: (0, 1, 0, row)}
            pack_into('<4H', item, 64, *words.get(callback, (few(0, row % 8), row, rng.randrange(2), 0)))
            counts = {0x020A5C8C: (0, 16, 40), 0x020A5E7C: (0, 5, 40), 0x020A62C0: (40, 10, 0)}
            for i, n in enumerate(counts.get(callback, (2, 2, 2))):
                item[72 + i] = rng.randrange(n) if n else 0
        screen.compare(native.bookPictureRun, kind, callback, item, data, case)
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite and window callbacks of the picture book, "
          f"{screen.counts['changed']:,} of them changed the record, and {placed} placements")
