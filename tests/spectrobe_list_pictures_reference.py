"""Overlay 7: the sprites, the list, the numbers, the texts, the files and the models of the Spectrobe list."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

WORK, SAVE, RECORDS, PAPER, FRAMES, TILES, TEXT = 0x02200000, 0x02260000, 0x02250000, 0x02270000, 0x02271000, 0x02272000, 0x02290000
STATE, TRAITS, SCREEN = WORK + 1256, WORK + 35936, 0x020E9644
CALLBACKS = (0x0209D8D8, 0x0209D8DC, 0x0209D900, 0x0209DAAC, 0x0209DBB8, 0x0209DD08, 0x0209DE68, 0x0209DF58, 0x0209E048, 0x0209E138, 0x0209E17C,
             0x0209E220, 0x0209E268, 0x0209E3DC, 0x0209E448, 0x0209E46C, 0x0209E4C4, 0x0209E5C4, 0x0209E60C, 0x0209E654, 0x0209E6DC, 0x0209E73C,
             0x0209E7A8, 0x0209E800, 0x0209E824, 0x0209E85C)
DATA = {0x0209D900: 4, 0x0209DE68: 20, 0x0209DF58: 20, 0x0209E048: 20, 0x0209E268: 3, 0x0209E4C4: 4, 0x0209E6DC: 32, 0x0209E824: 4}
LOOKS = {0x0209DAAC: (0x020E3D30, 0x020E3A0C), 0x0209DBB8: (0x020E3A90, 0x020E3A84), 0x0209DD08: (0x020E3C10, 0x020E3AB4), 0x0209E85C: (0x020E3A3C, 0x020E3A30)}
signed = lambda v: c.c_int32(v).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def compare_spectrobe_list_sprites(rom, native, cases=60000, seed=0x0209CDA0):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, STATE)
    screen.install({0x020A0208: lambda: screen.events.append(51), 0x020A0590: lambda: turning or screen.events.extend((50, screen.half(0x02089C9E)))})
    screen.write(0x02089AF4, words(SAVE)), screen.write(SCREEN, words(WORK))
    out = (c.c_int * 1024)()
    placed = 0
    for purpose in range(3):
        screen.write(WORK + 1256, words(purpose))
        count = native.listSprites(purpose, out)
        mine = [tuple(v & 0xFFFFFFFF if i in (3, 4) else v for i, v in enumerate(out[6 * n:6 * n + 6])) for n in range(count)]
        theirs = [(int(p[1] == 0x07000400), p[2], p[3], p[4], p[6]) for p in screen.placements(0x0209CDA0, WORK, 1256, {0x0201CFF4: 0x4BC, 0x0201D068: 0x4BC})]
        assert [(*r[:4], r[5]) for r in mine] == theirs, (purpose, [p for p in zip(mine, theirs) if (*p[0][:4], p[0][5]) != p[1]][:3], count, len(theirs))
        last = {r[3]: r[4] for r in mine}
        assert not (wrong := [(hex(look), hex(screen.word(look + 4)), hex(callback)) for look, callback in last.items() if screen.word(look + 4) != callback]), (purpose, wrong)
        placed += count
    tabs = [screen.word(at + 4 * i) for at in (0x020E3D48, 0x020E3D68) for i in range(4)]
    others = [screen.word(at + 4 * i) for at, n in ((0x020E3DE4, 10), (0x020E3D78, 5), (0x020E3D58, 4)) for i in range(n)]
    others = [look for look in others if look]
    state = bytearray(8488 - 1256)
    for case in range(cases):
        callback = CALLBACKS[case % len(CALLBACKS)]
        setup = callback == 0x0209D900 and rng.randrange(3) == 0
        if case % 26 == 0:
            for i in range(100):
                state[16 + 28 * i:44 + 28 * i] = words(few(rng.randrange(1, 23), rng.randrange(95, 230)), rng.randrange(5), 0, few(0, 5, 10, 99, 100, rng.randrange(256)),
                                                       rng.randrange(3), RECORDS, i)
        limit = few(1192, 2344)
        count = rng.randrange(1, 101)
        state[0:16] = words(rng.randrange(3), rng.randrange(4), few(6, 6, rng.randrange(8)), rng.randrange(4))
        state[8440 - 1256:8488 - 1256] = words(count, 100, 0, rng.randrange(100), rng.randrange(256), rng.randrange(192), rng.randrange(110),
                                               few(rng.randrange(limit), rng.randrange(900)), limit, 0, few(0, 0, 1, 5, 8), 0)
        if callback in (0x0209D900, 0x0209DAAC, 0x0209DBB8, 0x0209DD08):
            state[8:12] = words(few(0, 1, 2, 3, 4, 5, 5))
        text = bytearray(rng.randbytes(80))
        text[6:10] = pack('<4b', *(few(-2, -1, 0, 1, 2, 3, -3) for _ in range(4)))
        traits = rng.randrange(1, 4) | few(0, rng.randrange(8)) << 3 | rng.randrange(10) << 7 | rng.randrange(32) << 11
        text[14:16], text[72:76] = pack('<H', traits), words(rng.randrange(2))
        screen.write(TRAITS, text), screen.write(0x02089BD6, pack('<H', few(0, 1, 4, 5))), screen.write(0x02089B7A, pack('<H', few(0, 256, 512, 1)))
        screen.write(0x02089BE4, pack('<2H', few(rng.randrange(256), rng.randrange(110)), rng.randrange(192)))
        look = few(*LOOKS[callback]) if callback in LOOKS else few(*tabs) if callback == 0x0209D900 else few(*others)
        item = bytearray(rng.randbytes(76))
        item[0:12] = words(look, callback, screen.word(look + 8) + few(0, 8))
        item[24:28] = words(rng.randrange(-20 << 16, 1 << 16))
        item[36:40] = pack('<H2B', rng.randrange(10), few(0, 128), few(1, 2, 20))
        item[52:56] = words(rng.randrange(DATA.get(callback, 1)))
        turning = callback == 0x0209D900
        screen.compare(native.listPicture, int(setup), 0x0209DA38 if setup else callback, bytes(item), bytes(state), 'list', [(TRAITS, 80)])
    print(f'Matched {placed} sprites of the Spectrobe list and {cases:,} updates of its {len(CALLBACKS) + 1} callbacks')


def compare_spectrobe_list_pictures(rom, native, cases=1200, seed=0x020A0590):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, STATE)
    log, texts, bones = [], [], []
    layer = lambda number: 0x02089CF0 + 28 * number

    def load(heap, name, table, number):
        log.append(('load', number))
        return 0x02280000 + 16 * number

    file = lambda at: (at - 0x02280000) // 16
    text = lambda to, source, mode, columns: texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))
    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        0x020225F8: lambda heap, first, count, to: log.append(('palettes', first, count, to)),
        0x020226C0: lambda heap, number, one, to: screen.check((heap, one) == (0, 1)) or log.append(('icon', number, to)),
        0x02042520: lambda value, to, size: screen.write(to, bytes(size)) or log.append(('clear', to, size)),
        0x02042738: lambda source, to, size: (screen.write(to, screen.read(source, size)) if to < 0x02800000 else log.append(('queue', to, source, size))),
        0x020426A4: lambda to, value, size: log.append(('fill', to, value, size)),
        0x02006424: lambda channel, to, source, size: log.append(('queue', to, source, size)),
        0x02020E98: text, 0x02020E08: text,
        0x0201E294: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x0201E3C4: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x020CAC98: lambda owner, number, to: log.append(('file', number, to)),
        0x0201DB2C: load, 0x0201E184: load, 0x0201FB50: lambda: 0, 0x020196C4: lambda: 0, 0x02021C3C: lambda: widths[len(texts) - 1], 0x0201FBD0: lambda: TEXT,
        0x020236CC: lambda: 0, 0x020215D0: lambda a, b: log.append(('ink', a, b)),
        0x0201A594: lambda owner, model, zero, at: log.append(('model', file(at))), 0x0201A3F0: lambda owner, to, at: log.append(('texture', file(at))),
        0x0201A188: lambda owner, model, to, at: log.append(('clip', file(at))), 0x02019DE8: lambda model, to, bone: bones.append(signed(bone))})
    screen.write(0x02089AF4, words(SAVE)), screen.write(SCREEN, words(WORK)), screen.write(SAVE + 7268, words(1, 2))
    for i in range(22):  # tiles and their size, and the map
        screen.write(layer(i), words(0x06000000 + 0x10000 * i, 32, TILES + 0x800 * i))
    screen.write(layer(20) + 8, words(PAPER)), screen.write(layer(21) + 8, words(FRAMES))
    out = (c.c_int * 512)()
    tiles, maps = (lambda i, tile=0: 0x06000000 + 0x10000 * i + 32 * tile), (lambda i: TILES + 0x800 * i)

    def panel(which, buffer, text=True, others=0):
        native.listPanel(which, out)
        number, tile, rows, columns, paper, mode, x, y, size = out[:9]
        assert ('fill', buffer, paper, size) in log, (which, log, out[:9])
        queued = [entry for entry in log if entry[0] == 'queue' and buffer <= entry[2] < buffer + size and entry[1] >> 16 == 0x600 + number]
        assert queued == [('queue', tiles(number, tile + 32 * i), buffer + 32 * columns * i, 32 * columns) for i in range(rows)], (which, queued, out[:9])
        if text:
            found = [t for t in texts if t[0] == buffer][0]
            assert found[2:] == (mode, columns, rows, x, y, 256, 256), (which, found, out[:9])

    for purpose in range(3):
        screen.write(WORK + 1256, words(purpose))
        log.clear(), texts.clear()
        screen.call(0x0209E8A4, WORK)
        got = [entry for entry in log if entry[0] == 'file']
        shared = [('file', out[2 * i], out[2 * i + 1]) for i in range(native.listFiles(3, out))]
        assert got[-8:] == shared, (got, shared)
        if purpose == 2:
            assert got[:-8] == [('file', out[2 * i], out[2 * i + 1]) for i in range(native.listFiles(2, out))]
        else:
            native.listFiles(4, out)
            assert got[0] == ('file', out[0], tiles(5, out[1]))
        assert texts[0][1] == (0x440 if purpose == 2 else 0x43F)
        panel(0, TEXT)
    for grown, entry in enumerate((0x0209FCE4, 0x0209FBC0)):
        log.clear()
        screen.call(entry, WORK)
        native.listFiles(grown, out)
        assert log == [('file', v, to) for v, to in zip(out[:6], (maps(0), tiles(5), tiles(5, 576), maps(15), maps(16), maps(17)))], (log, out[:6])
    log.clear(), screen.call(0x020A0CBC, WORK), panel(1, WORK + 0x5F20, False)
    log.clear(), texts.clear(), screen.call(0x020A0DE4, WORK, 0x500), panel(1, WORK + 0x5F20)
    log.clear(), texts.clear()
    widths = [rng.randrange(100) for _ in range(3)]
    screen.call(0x020A0F50, WORK), panel(1, WORK + 0x5F20)
    assert [(t[5], t[6]) for t in texts[1:]] == [(native.listAnswer(i, widths[i]), 28) for i in range(2)], (texts, widths)
    log.clear(), texts.clear(), screen.call(0x020A16CC, WORK)
    panel(2, WORK + 0x5760), panel(3, WORK + 0x5860), panel(4, WORK + 0x5B60)
    log.clear(), texts.clear(), screen.call(0x020A11C8, WORK)
    assert texts == [(WORK + 0x7420, TEXT, 0, 24, 8, 0, 0, 256, 256)]
    assert [e for e in log if e[0] == 'queue'] == [('queue', tiles(12, native.listTile(0, line, block)), WORK + 0x7420 + 768 * line + 256 * block, 256)
                                                   for block in range(3) for line in range(8)]

    for case in range(cases):
        # The list
        limit, count = 2344, rng.randrange(1, 240)
        scroll, selected = rng.randrange(limit), few(-1, rng.randrange(count))
        first = scroll // 48 * 5
        screen.write(WORK + 1256, words(0)), screen.write(WORK + 8440, words(count, 240)), screen.write(WORK + 8452, words(selected, 0, 0, 0, scroll, limit))
        entries = [(few(0, rng.randrange(1, 23), rng.randrange(101, 123), rng.randrange(201, 223)), rng.randrange(4)) for _ in range(count)]
        for i, entry in enumerate(entries):
            screen.write(WORK + 1272 + 28 * i, words(*entry))
        old = rng.randbytes(2048), rng.randbytes(2048)
        screen.write(PAPER, old[0]), screen.write(FRAMES, old[1])
        mine = [(c.c_uint16 * 1024).from_buffer_copy(o) for o in old]
        get = lambda i: entries[i] if i < count else (0, 0)
        elements = [get(first + i)[1] if get(first + i)[0] else -1 for i in range(20)]
        log.clear()
        screen.call(0x020A0590, WORK)
        native.listDraw(scroll, selected, (c.c_int * 20)(*elements), screen.ram, *mine, out)
        assert screen.read(FRAMES, 2048) == bytes(mine[1]), (scroll, selected)
        assert screen.read(PAPER, 2048) == bytes(mine[0]), (scroll, elements)
        expected = []
        for i in range(20):
            entry, tile = out[2 * i:2 * i + 2]
            buffer = WORK + 0x2EA0 + 512 * i
            expected += [('clear', buffer, 512) if entry == selected else ('icon', get(entry)[0], buffer), ('queue', tiles(10, tile), buffer, 512)]
        assert [e for e in log if e[0] != 'palettes'] == expected, (scroll, log[:4], expected[:4])

        # One entry: its numbers, names, portrait and models
        purpose, part, color = rng.randrange(3), rng.randrange(3), rng.randrange(3)
        species = few(rng.randrange(1, 23), rng.randrange(101, 123), rng.randrange(201, 223)) if purpose < 2 else few(rng.randrange(101, 123), rng.randrange(201, 223))
        record = [species, *(few(0, 9, 10, rng.randrange(1000)) for _ in range(5))]
        record[1] %= 256
        first, second = rng.randrange(10), rng.randrange(10)
        screen.write(RECORDS, pack('<8H', species, record[2], record[3], 0, record[4], 0, record[5], 0) + bytes([color, record[1], part << 1 | few(0, 128, 1), 0]))
        screen.write(WORK + 1256, words(purpose)), screen.write(WORK + 8452, words(0)), screen.write(WORK + 1272, words(species, rng.randrange(4), color, 0, part, RECORDS))
        screen.write(TRAITS + 4, bytes([first, second])), screen.write(WORK + 8448, words(few(0, RECORDS + 64)))
        blank = rng.randbytes(2048)
        screen.write(maps(15), blank)
        map_ = (c.c_uint16 * 1024).from_buffer_copy(blank)
        screen.call(0x020A0AA8, WORK)
        native.listNumbers((c.c_int * 6)(*record), first, second, map_)
        assert screen.read(maps(15), 2048) == bytes(map_), record
        log.clear(), texts.clear()
        friend = screen.word(WORK + 8448)
        screen.call(0x020A18C4, WORK)
        panel(5, WORK + 0x56A0), panel(6, WORK + 0x56A0), panel(7, WORK + 0x2BA0), panel(8, WORK + 0x2AA0), panel(9, WORK + 0x5E60, friend != 0)
        assert texts[0][1] == RECORDS + 32 and len(texts) == 3 + (friend != 0) and (not friend or texts[3][1] == friend + 32)
        log.clear()
        screen.call(0x020A1B2C, WORK)
        assert ('icon', species, WORK + 0x2CA0) in log
        assert [e for e in log if e[0] == 'queue'] == [('queue', tiles(13 - page, native.listTile(1 + page, i, 0)), WORK + 0x2CA0 + 128 * i, 128)
                                                       for page in range(2) for i in range(4)]
        for i in range(5):
            screen.write(WORK + 0x226C + 420 * i, bytes(420))
        log.clear(), bones.clear()
        screen.call(0x020A1E0C, WORK)
        row = screen.word(0x020837F4 + 4 * (species - (1 if species < 101 else 79 if species < 201 else 157)))
        expected, joints = [], []
        shown = [k for k in range(4) if screen.word(row + 152 + 16 * part + 4 * k)]
        number = native.listModels(purpose, row, part, screen.ram, out)
        height = screen.word(0x0206F1DC + 4 * (species - (1 if species < 101 else 79 if species < 201 else 157)))
        for i in range(number):
            at, joint, y = (v & 0xFFFFFFFF for v in out[3 * i:3 * i + 3])
            files = [screen.half(at), screen.half(at + 2 + 2 * color)]
            clips = [(screen.half(at + 16 + 2 * k), c.c_int16(screen.half(joint + 2 * k)).value) for k in range(4)]
            clips = [entry for entry in clips if entry[0]]
            expected += [('load', v) for v in files + [clip for clip, _ in clips]] + [('model', files[0]), ('texture', files[1])] + [('clip', clip) for clip, _ in clips]
            joints += [bone for _, bone in clips if bone >= 0]
            slot = WORK + (0x226C if purpose < 2 and i == 0 else 0x2410 + 420 * shown[i - (purpose < 2)])
            assert screen.read(slot + 56, 12) == words(*(height,) * 3) and screen.read(slot + 104, 12) == words(0, y, 0)
            assert all(screen.word(slot + 332 + 28 * k) == 2048 for k in range(4) if screen.half(at + 16 + 2 * k))
        assert log == expected and bones == joints, (purpose, species, part, log, expected)
    print(f'Matched {cases:,} Spectrobe lists and entries with their numbers, portraits and models')
