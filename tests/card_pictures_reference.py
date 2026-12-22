"""Overlay 6: the texts, the backdrop and the models of the card scene."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, pack_into, unpack

from screen_harness import Screen

SAVE, SCENE, ROW, PART, FILES, BLOCK = 0x02260000, 0x02240000, 0x02250000, 0x02251000, 0x02280000, 0x02089C10
CARD, PANEL, BACKDROP = SCENE + 0x149C, SCENE + 0x1770, SCENE + 0x1940
UPPER, LOWER, TILES = 0x02290000, 0x022A0000, (0x06000000, 0x06200000)
MAPS, RUNNING, MODEL = 0x022B0000, 0x0208928C, SCENE + 0x4B8
CASES = 6000


def compare_card_pictures(rom, native, cases=CASES, seed=0x020A8C50):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    few, counts = lambda *values: rng.choice(values), Counter()
    lines, log, state = [], [], {'width': 0, 'size': 0}
    signed = lambda v: v - (1 << 32) if v >> 31 else v

    def area(at):
        for lower, base in enumerate((UPPER, LOWER)):
            if base <= at < base + 0x10000:
                return lower, at - base
        for lower, base in enumerate(TILES):
            if base <= at < base + 0x10000:
                return lower, at - base
        raise AssertionError(hex(at))

    def clear(at, value, size):
        screen.check(value == 0)
        log.extend((1, *area(at), size))

    def queue(kind, to, source, size):
        screen.check(kind == 7 and area(to) == area(source) and to >= TILES[0])
        log.extend((2, *area(to), size))

    def name(to, source, mode, columns):
        screen.check((mode, *(screen.stack(i) for i in range(5))) == (2, 1, 0, 0, 8 * columns, 8))
        screen.check(area(to)[0] == 0)
        log.extend((4, area(to)[1], columns, screen.half(source), screen.half(source + 2)))

    def message(to, number, mode, columns):
        rows, x, y, wide, high = (screen.stack(i) for i in range(5))
        lower, at = area(to)
        screen.check((mode, columns, rows, wide, high, at) == (0, 26, 5, 208, 40, 0x6C00 if lower else 0x6800))
        log.extend((3, lower, texts.index(number), x, y))

    def copy(source, to, size):
        if source == FILES or to >= TILES[0] and source == 0:  # a picture that comes with the scene
            return
        if to == TILES[0] + 0x8000:
            log.extend((5, (source - MAPS) // 0x1000))
            screen.check(size == 0x800 + (source - MAPS) // 0x1000)
        else:
            screen.write(to, screen.read(source, size))

    def load(heap, pack_, table, number):
        log.extend((1, number))
        return FILES

    def bone(model, clip, number):
        second = model == MODEL + 420
        first = MODEL + (696 if second else 292)
        screen.check(model in (MODEL + 16, MODEL + 420))
        log.extend((2, second, (clip - first) // 32, signed(number)))

    def line(a, b, d, e):
        screen.check(screen.stack(0) == 0x7ABC)
        lines.append(pack('<IhIh', a, signed(b << 16 & 0xFFFFFFFF) >> 16, d, signed(e << 16 & 0xFFFFFFFF) >> 16))

    def stand(x, y, model, depth):
        screen.check(model == MODEL + 420)
        log.extend((5, x, y, depth))

    skip = lambda *a: 0
    screen.install({
        0x020426A4: clear, 0x02006424: queue, 0x02020E98: name, 0x02020E08: message, 0x02042738: copy,
        0x020215E4: lambda font: screen.check(font in (2, 4)), 0x0201E184: load, 0x0201DB2C: load,
        0x02021C3C: lambda *a: state['width'], 0x0201FB50: skip, 0x02022EAC: lambda *a: ROW, 0x02022E44: lambda *a: state['size'],
        0x0201A594: skip, 0x0201A378: skip, 0x0201A3F0: skip, 0x020196C4: skip, 0x0201A188: skip, 0x02019DE8: bone, 0x020A66C4: stand,
        0x020A8500: skip, 0x02027584: skip, 0x020275C8: lambda bank, number: log.extend((3, number)), 0x02010AAC: skip, 0x02010A88: skip,
        0x02007114: lambda *a: FILES, 0x02006E08: skip, 0x020069E4: skip, 0x0202F4C8: lambda *a: rng.randrange(2),
        0x020A5194: skip, 0x02018C54: line,
    })
    texts = [screen.word(0x020D96E4 + 4 * i) for i in range(28)]
    out = (c.c_int * 256)()
    screen.write(0x02089AF4, pack('<I', SAVE)), screen.write(SAVE + 7268, pack('<II', 1, 2))
    # The panel and the backdrop
    panel, card = bytearray(400), bytearray(724)
    tiles = bytearray(0x400)
    for case in range(cases):
        kind = case % 4
        panel[:], card[:] = rng.randbytes(400), rng.randbytes(724)
        pack_into('<II', panel, 0, UPPER, FILES), pack_into('<I', panel, 168, LOWER)
        pack_into('<I', panel, 20, 0x6800), pack_into('<I', panel, 188, 0x6C00)
        for i in range(3):
            pack_into('<II', panel, 336 + 8 * i, MAPS + 0x1000 * i, 0x800 + i)
        pack_into('<I', panel, 360, CARD)
        for i in range(4):
            for group in (0, 168):
                panel[group + 16 + i] = few(29, 29, 28, rng.randrange(28), rng.randrange(28))
        step = panel[364] = few(1, 2, 2, 3, 3, 3, 4)
        start = case % 16 == 5
        card[380] = kind
        for at in (386, 388, 390):
            pack_into('<H', card, at, few(0, 7, 65, 140, 999, rng.randrange(65536)))
        pack_into('<H', card, 560, few(36, 40, 41, 60, 61, rng.randrange(80)))
        if start:
            pack_into('<I', card, 372, rng.randrange(5))
        tiles[:] = rng.randbytes(0x400)
        waiting, state['width'] = int(rng.randrange(8) == 0), rng.randrange(209)
        screen.write(PANEL, panel), screen.write(CARD, card), screen.write(MAPS, tiles)
        screen.write(RUNNING + 4, pack('<I', 0x020A9F24 if waiting else 0))
        screen.write(0x02089CF0 + 140, pack('<I', TILES[0])), screen.write(0x02089CF0 + 252, pack('<I', TILES[1]))
        screen.write(0x02089EB8, pack('<I', TILES[0] + 0x8000))
        mine = [(c.c_uint8 * len(b)).from_buffer_copy(b) for b in (panel, card, tiles)]
        count = native.cardPanelRun(int(start), mine[0], mine[1], c.cast(mine[2], c.POINTER(c.c_uint16)), state['width'], waiting, out)
        log.clear()
        if start:
            pack_into('<I', panel, 0, 0)
            screen.call(0x020A8EDC, PANEL)
            log.clear()
            theirs = bytearray(screen.read(PANEL, 400))
            for at, size in ((0, 16), (20, 4), (168, 16), (188, 4), (336, 24)):  # the files
                theirs[at:at + size] = bytes(mine[0])[at:at + size]
        else:
            screen.call(0x020A8C50, PANEL)
            theirs = screen.read(PANEL, 400)
        for what, a, b in (('panel', bytes(mine[0]), theirs), ('card', bytes(mine[1]), screen.read(CARD, 724)),
                           ('map', bytes(mine[2]), screen.read(MAPS, 0x400)), ('log', out[:count], [int(v) for v in log])):
            assert a == b, (case, what, step, start, kind, [(i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y][:10], out[:count], log)
        counts['panel'] += 1

    block, work = bytearray(96), bytearray(44)
    for case in range(cases):
        if case % 60 == 0:  # a new one, or the next frame of the last one
            block[:], work[:] = rng.randbytes(96), rng.randbytes(44)
            work[40] = few(1, 2, 2, 2, 5, 6)
            for i in range(3):
                pack_into('<II', work, 8 + 8 * i, MAPS + 0x1000 * i, 0x800 + i)
            pack_into('<I', work, 44 - 4, work[40])
            screen.write(BACKDROP, work), screen.write(BACKDROP + 44, pack('<I', CARD)), screen.write(BLOCK, block)
            screen.write(0x02089E9C, pack('<I', TILES[0] + 0x8000))
            kind = rng.randrange(4)
            screen.write(CARD + 380, bytes((kind,)))
        block, work = bytearray(screen.read(BLOCK, 96)), bytearray(screen.read(BACKDROP, 44))
        mine = (c.c_uint8 * 44).from_buffer(work), (c.c_uint8 * 96).from_buffer(block)
        shown = native.cardBackdropRun(*mine)
        log.clear()
        screen.call(0x020A97B8, BACKDROP)
        assert (bytes(mine[0]), bytes(mine[1])) == (screen.read(BACKDROP, 44), screen.read(BLOCK, 96)), (case, work[40])
        assert log == ([5, min(kind, 2)] if shown else [])
        del mine
        counts['backdrop'] += 1

    # The ribbons
    table = screen.read(0x0206F47C, 16384)
    for case in range(cases // 40):
        speed = few(0, 0x58F0, 0x7FE6, 0x7FE7, 0x7FE8, rng.randrange(0x8000))
        values = []
        for i in range(2):
            flat = few(0, 0, 0, 1)
            values.append([rng.randrange(-0x8000, 0x8000) for _ in range(3)] + [rng.randrange(-4000, 4000) if flat else rng.randrange(-30000, 30000) for _ in range(2)]
                          + [rng.randrange(-8000, 8000), rng.randrange(-20000, 20000)])
            screen.write(MODEL + 0xF0C + 12 * i, pack('<3i', *values[i][:3])), screen.write(MODEL + 0xF68 + 12 * i, pack('<3i', *values[i][3:6]))
            screen.write(MODEL + 0xFBC + 4 * i, pack('<i', values[i][6]))
        screen.write(MODEL + 0xF62, pack('<HI', speed, 0x7ABC))
        pieces = (c.c_int16 * (168 * 6))()
        speed = native.cardRibbonsRun(speed, (c.c_int * 14)(*values[0], *values[1]), table, pieces)
        lines.clear()
        screen.call(0x020A8764, SCENE)
        assert speed == screen.half(MODEL + 0xF62) and bytes(pieces) == b''.join(lines), (case, values, list(pieces)[:12], [v.hex() for v in lines[:2]])
        counts['ribbons'] += 1

    # The models
    for case in range(cases):
        kind = case % 4
        rows = []
        for _ in range(2):
            row = bytearray(rng.randbytes(200))
            for i in range(12):
                pack_into('<H', row, 2 * i, few(0, rng.randrange(1, 2000)) if i else rng.randrange(1, 2000))
            for i in range(4):
                pack_into('<h', row, 48 + 2 * i, few(-1, rng.randrange(40)))
            rows.append(row)
        entry = bytearray(rng.randbytes(48))
        number = rng.randrange(3)
        entry[4], entry[8] = kind, rng.randrange(5)
        pack_into('<H', entry, 6, few(0, 20))
        mineral, ultimate, state['size'] = few(*range(34, 64)), rng.randrange(55, 62), rng.randrange(-30000, 30000)
        known = kind == 2 or rng.randrange(4)
        pack_into('<I', rows[0], 152 + 16 * number, PART if known else 0)
        screen.write(ROW, rows[0]), screen.write(PART, rows[1])
        screen.write(CARD + 376, entry), screen.write(CARD + 556, pack('<HH', number << 1 | rng.randrange(2) | few(0, 8), 0))
        screen.write(CARD + 560, pack('<H', mineral)), screen.write(CARD + 640, pack('<H', ultimate))
        screen.write(RUNNING + 4, bytes(4)), screen.write(MODEL, bytes(1400))
        log.clear()
        screen.call(0x020A7AF0 - 4, SCENE)
        # A body of a form logs where it stands, then the two models.
        theirs, at = [], 0
        if kind == 1:
            form = ultimate - 55
            names = [screen.word(screen.word(0x020D93B4 + 4 * form) + 4 * i) for i in range(18)]
            for i in range(3):
                if names[i] == 0xFFFFFFFF:
                    continue
                n = 1 + sum(v != 0xFFFFFFFF for v in names[3 + 4 * i:7 + 4 * i])
                theirs += log[at:at + 2 * n]
                at += 2 * n
                body = MODEL + 824 + 384 * i
                scale = [signed(screen.word(body + 16 + 4 * j)) for j in range(3)]
                assert len(set(scale)) == 1
                theirs += [4, i, scale[0], signed(screen.word(body + 68)), signed(screen.word(body + 72))]
        theirs += log[at:]
        mine = []
        count = native.cardModelsRun(bytes(entry), mineral, ultimate, bytes(rows[0]), bytes(rows[1]) if known else None, state['size'], out)
        for body, present in ((MODEL + 16, kind != 1 and (kind != 3 or mineral in (36, 37, 38, 49, 57, 58, 59))),
                              (MODEL + 420, kind == 1 or kind == 0 and unpack('<H', entry[6:8])[0] and known)):
            if present:
                scale = [signed(screen.word(body + 16 + 4 * j)) for j in range(3)]
                assert len(set(scale)) == 1
                theirs += [6, scale[0], signed(screen.word(body + 68)), signed(screen.word(body + 72))]
        assert out[:count] == [int(v) for v in theirs], (case, kind, mineral, ultimate, known, out[:count], theirs)
        assert screen.read(PANEL + 364, 1) == b'\3' and screen.read(BACKDROP + 40, 1) == b'\5'
        counts['models'] += 1
    print(f'Matched {counts["panel"]:,} frames of the card scene\'s texts, {counts["backdrop"]:,} of its backdrop, {counts["ribbons"]:,} of the ribbons and the models of {counts["models"]:,} prizes')
