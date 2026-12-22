"""Overlay 2: the small panels of the incubator, their callbacks and the records that show them."""
from random import Random
from struct import pack, pack_into

from screen_harness import BUFFERS, STACK, Screen

STATE, CHOSEN = 0x02211F00, 0x02240000
LAYOUTS = (
    (0x020A57C4, 0x020A570C, 0x020A5958, 0x020A57F4, 0x020A59F8, 0x020A5A7C, 0x020A5990, 0x020A5A14, 0x020A5BD0, 0x020A5BE8),
    (0x020AB36C, 0x020AB2C0, 0x020AB51C, 0x020AB3D0),
    (0x020AD924, 0x020AD844, 0x020AD990, 0x020AD994),
    (0x020A5A98, 0x020A5AB4, 0x020AD958, 0x020AD974, 0x020A5AD0, 0x020A5B7C, 0x020A5B40, 0x020A5B04, 0x020AD9A4, 0x020ADA50,
     0x020ADA14, 0x020AD9D8, 0x020AB3A0, 0x02095FA0, 0x02095F54, 0x02095F30, 0x02095F04),
    (0x020A5BB8, 0x020ADA8C),
    (0x020AB654, 0x020AB5F4, 0x020AB5BC, 0x020AB568, 0x020AB544),
    (0x020A8B18, 0x020A8C24, 0x020A8D44, 0x020A8AB8, 0x020A8BC4, 0x020A8CD4),
)
CASES = 30000


def compare_panel_pictures(rom, native, cases=CASES, seed=0x020A4AF4):
    rng = Random(seed)
    screen = Screen(rom, 2, STATE)
    log = screen.events.extend
    few = lambda *values: rng.choice(values)
    library_text = screen.text

    def allocate(heap, size):
        at = screen.allocate(heap, size)
        screen.write(at, bytes(size))
        return at

    def text(buffer, source, mode, columns):
        if 0 <= source - STACK + 0x1000 < 0x1000:  # digits on the stack
            log((13, *(screen.half(source + 2 * i) for i in range(3))))
            source = 0
        library_text(10, buffer, source, mode, columns)

    screen.install({
        0x02007020: allocate, 0x02007114: allocate, 0x02020E98: text, 0x02010A88: lambda one: screen.check(one == 1) or log((23,)),
        0x020426A4: lambda at, value, n: screen.check(value == 0) or log((20, at, n)),
        0x02042738: lambda a, b, n: log((22, a, b, n)), 0x02042568: lambda a, b, n: log((21, a, b, n)),
        0x02042554: lambda value, at, n: screen.check(value == 0) or log((24, at, n)),
    })
    screen.write(0x02089CF0, b''.join(pack('<I24x', 0x06000000 + 0x10000 * i) for i in range(26)))
    screen.write(STATE, bytes(0x2000))
    screen.write(STATE + 0x13210 - 0x11F00, b'\1\0')  # the chamber has a number
    lists = 0x11B8C, 0x11B88, 0x11B98
    placed = sum(screen.compare_placements(native.panelPlacementRun, which, entry, STATE - 0x11F00, 0x2000, lists)
                 for which, entry in enumerate((0x020A4AF4, 0x020ACA94, 0x020A9FF8, 0x020A9EF0)))
    callbacks = [(layout, a) for layout, group in enumerate(LAYOUTS) for a in group]
    for case in range(cases):
        layout, callback = callbacks[case % len(callbacks)]
        data = bytearray(rng.randbytes(96))
        if layout == 0:
            data[1], data[2] = few(0, 0, 0, 1), 1 if callback == 0x020A570C and rng.randrange(4) else rng.randrange(5)
        elif layout == 1:
            pack_into('<H', data, 6, few({0x020AB2C0: 1, 0x020AB3D0: 3}.get(callback, 0), rng.randrange(6)))
        elif layout == 2:
            data[0], data[1] = few(0, 0, 1), few(0, 0, 0, 1)
        elif layout == 3:
            pack_into('<Hh', data, 0, rng.randrange(4), rng.randrange(3))
            if callback == 0x020AB3A0:
                data[3] = rng.randrange(2)
            if callback == 0x02095FA0:
                data[0] = rng.randrange(6)
            elif callback < 0x020A0000:
                data[0] = rng.randrange(2)
        elif layout == 5:
            chosen = rng.randrange(3)
            screen.write(CHOSEN, bytes((chosen,)))
            pack_into('<I', data, 0, CHOSEN)
            if callback == 0x020AB654:
                pack_into('<H', data, 0, few(16, 40))
            else:
                pack_into('<H', data, 4 + 24 * chosen, few(16, 40))
            data[76 + chosen] = few(0, 9, 10, rng.randrange(100))
        elif layout == 6:
            data[2] = few(0, 0, 1, 2)
        x, y = few((rng.randrange(256), rng.randrange(192)), (rng.randrange(212, 256), rng.randrange(24)),
                   (rng.randrange(180, 256), rng.randrange(108, 156)))
        screen.write(0x02089BD6, pack('<H', few(0, 0, 4, 4, 8)))
        screen.write(0x02089BFC, pack('<hh', x, y))
        screen.write(0x02084602, pack('<H', few(0, 0, 1, 2, 3)))
        screen.write(0x020BA428, pack('<I', 7))
        item = bytearray(rng.randbytes(68 if layout >= 5 else 76))
        if layout >= 5:
            pack_into('<I', item, 20, rng.randrange(26))
            pack_into('<H', item, 32, rng.randrange(1000))
            pack_into('<II', item, 44, BUFFERS, STATE)
        else:
            pack_into('<ii', item, 20, *(rng.randrange(256) << 16 for _ in range(2)))
            pack_into('<II', item, 48, BUFFERS, rng.randrange(3) if layout == 4 else STATE)
            pack_into('<II', item, 56, 184 if layout == 0 else 192, 120 if layout == 0 else 112)
            buttons = callback in (0x020A570C, 0x020AB2C0, 0x020AD844)
            pack_into('<4H', item, 64, *((216, 0, few(0, 28, 29, 30), few(0, 0, 1)) if buttons else (rng.randrange(3) if layout == 3 else rng.randrange(2), 0, 0, 0)))
            item[72], item[73] = rng.randrange(2), rng.randrange(3)
        screen.compare(native.panelPictureRun, layout, callback, item, data, case, ((0x020BA428, 4),))
    print(f"Matched {cases:,} updates of {len(callbacks)} sprite and window callbacks of the incubator's panels, "
          f"{screen.counts['changed']:,} of them changed the record, and {placed} placements")
