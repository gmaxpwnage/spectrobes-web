"""Overlay 7: the sprites, the tabs, the list, the numbers, the texts, the files and the models of the equipment screen."""
import ctypes as c
from random import Random
from struct import pack, unpack_from

from screen_harness import Screen

WORK, SAVE, PAPER, FRAMES, TILES, TEXT = 0x02200000, 0x02260000, 0x02270000, 0x02271000, 0x02272000, 0x02290000
STATE, SCREEN = WORK + 1256, 0x020E9848
CALLBACKS = (0x020A301C, 0x020A3054, 0x020A309C, 0x020A30C0, 0x020A3150, 0x020A34C8, 0x020A35EC, 0x020A376C, 0x020A38D4, 0x020A395C, 0x020A39E4,
             0x020A3A94, 0x020A3AF0, 0x020A3B30, 0x020A3B74, 0x020A3C98, 0x020A3CF8, 0x020A3D44, 0x020A3DD4, 0x020A3E08, 0x020A3E2C)
DATA = {0x020A301C: 6, 0x020A3150: 6, 0x020A3B74: 2}
LOOKS = {0x020A3054: (0x020E45AC, 0x020E45F4), 0x020A30C0: (0x020E4714, 0x020E448C), 0x020A34C8: (0x020E44F8, 0x020E4540),
         0x020A35EC: (0x020E4534, 0x020E4528), 0x020A376C: (0x020E45A0, 0x020E4600)}
signed = lambda v: c.c_int32(v).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def compare_equipment_sprites(rom, native, cases=60000, seed=0x020A28F8):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, STATE)
    signal = [0]
    nothing = lambda: 0
    screen.install({0x020A5094: nothing, 0x020A6F60: nothing, 0x020A66DC: nothing, 0x020A5B70: nothing, 0x020A33CC: nothing, 0x0204CA74: lambda: signal[0],
                    0x020A536C: lambda: turning and screen.events.append(51) or screen.events.extend(() if turning else (50, screen.half(0x02089C9E)))})
    screen.write(0x02089AF4, words(SAVE)), screen.write(SCREEN, words(WORK))
    out = (c.c_int * 1024)()
    placed = 0
    for connected in range(2):
        for ultimates in range(2):
            screen.write(WORK + 4, words(0x2074650 if connected else 0x20748A8)), screen.write(WORK + 1412, words(ultimates))
            count = native.equipmentSprites(connected, ultimates, out)
            mine = [tuple(v & 0xFFFFFFFF if i in (3, 4) else v for i, v in enumerate(out[6 * n:6 * n + 6])) for n in range(count)]
            theirs = [(int(p[1] == 0x07000400), p[2], p[3], p[4], p[6]) for p in screen.placements(0x020A28F8, WORK, 1256, {0x0201CFF4: 0x4BC, 0x0201D068: 0x4BC})]
            assert [(*r[:4], r[5]) for r in mine] == theirs, (connected, mine, theirs)
            last = {r[3]: r[4] for r in mine}
            assert not (wrong := [(hex(look), hex(update)) for look, update in last.items() if screen.word(look + 4) != update]), wrong
            placed += count
    tabs = [screen.word(0x020E47B0 + 4 * i) for i in range(12)]
    others = [screen.word(at + 4 * i) for at, n in ((0x020E4788, 10), (0x020D8EE8, 4), (0x020D8E18, 4)) for i in range(n)]
    state = bytearray(1452 - 1256)
    for case in range(cases):
        callback = CALLBACKS[case % len(CALLBACKS)]
        setup = callback == 0x020A3150 and rng.randrange(3) == 0
        turning = callback == 0x020A3150
        slot, tab = few(3, rng.randrange(6)), rng.randrange(6)
        worn, selected = few(-1, rng.randrange(17)), few(-1, rng.randrange(17))
        selected = few(selected, worn)
        pen = few(6, 6, rng.randrange(8))
        if callback in (0x020A3150, 0x020A34C8, 0x020A35EC, 0x020A376C):
            pen = few(0, 1, 2, 3, 4, 5, 5)
        if callback in (0x020A3B74, 0x020A3A94):
            selected = max(selected, 0)
        state[0:16] = words(0, slot, few(0, 0, 1, 2), pen)
        for i in range(17):
            state[16 + 8 * i:24 + 8 * i] = words(i + 1, few(1, 9, 10, 99, 100, rng.randrange(256)))
        state[152:196] = words(worn, few(0, 1), selected, rng.randrange(256), rng.randrange(192), rng.randrange(111), rng.randrange(40), tab,
                               few(0, 0, 1, 5, 8), few(0, 1, 2, 60), few(0, 1))
        screen.write(0x02089BD6, pack('<H', few(0, 1, 4, 5)))
        screen.write(0x02089BE4, pack('<2H', few(rng.randrange(256), rng.randrange(150)), few(rng.randrange(192), rng.randrange(40))))
        signal[0] = rng.randrange(4)
        look = few(*LOOKS[callback]) if callback in LOOKS else few(*tabs) if turning else few(*others)
        item = bytearray(rng.randbytes(76))
        item[0:12] = words(look, callback, screen.word(look + 8) + few(0, 8))
        item[24:28] = words(rng.randrange(-20 << 16, 1 << 16))
        item[36:40] = pack('<H2B', rng.randrange(10), few(0, 128), few(1, 2, 20))
        item[52:56] = words(rng.randrange(DATA.get(callback, 1)))
        screen.write(TEXT, words(signal[0]))
        screen.compare(native.equipmentPicture, int(setup), 0x020A3318 if setup else callback, bytes(item), bytes(state), 'equipment', [(TEXT, 4)])
    print(f'Matched {placed} sprites of the equipment screen and {cases:,} updates of its {len(CALLBACKS) + 1} callbacks')


def compare_equipment_pictures(rom, native, cases=1200, seed=0x020A536C):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, STATE)
    main, localized = bytes(rom.loadArm9().sections[0].data), bytes(rom.getFileByName('PackData/_out_US.pck'))
    begin, end = unpack_from('<2I', main, 0x5F8B8 + 4 * 0x7CB)
    items = localized[begin:end]
    row = lambda number: items[80 * (number - 1):80 * number]
    log, texts, bones = [], [], []
    layer = lambda number: 0x02089CF0 + 28 * number

    def load(heap, name, table, number):
        log.append(('load', number))
        return 0x02280000 + 16 * number

    file = lambda at: (at - 0x02280000) // 16
    text = lambda to, source, mode, columns: texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))
    copy = lambda source, to, size: screen.write(to, screen.read(source, size))
    draw = lambda name: lambda heap, number, one, to: screen.check((heap, one) == (0, 1)) or log.append((name, number, to))
    maps = lambda i: TILES + 0x800 * i if i < 20 else (PAPER, FRAMES)[i - 20]
    whole = lambda i: range(maps(i), maps(i) + 2048)

    def fill(to, value, size):
        if any(to in whole(i) for i in (15, 16)):
            screen.write(to, bytes([value]) * size)
        else:
            log.append(('fill', to, value, size))

    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        0x020220A8: lambda heap, first, count, to: log.append(('palettes', first, count, to)), 0x02022234: lambda heap, first, count, to: log.append(('palettes', first, count, to)),
        0x02022144: draw('gear'), 0x020222B8: draw('item'),
        0x02042520: lambda value, to, size: screen.write(to, bytes(size)) or log.append(('clear', to, size)),
        0x02042738: copy, 0x02042538: copy, 0x020426A4: fill,
        0x02006424: lambda channel, to, source, size: log.append(('queue', to, source, size)),
        0x02020E98: text, 0x02020E08: text,
        0x0201E294: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x0201E3C4: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x020CAC98: lambda owner, number, to: log.append(('file', number, to)),
        0x02023614: lambda heap, number, one, to: screen.write(to, row(number)), 0x02023588: lambda: 0,
        0x0201DB2C: load, 0x0201E184: load, 0x0201FB50: lambda: 0, 0x020196C4: lambda: 0, 0x0201FBD0: lambda: TEXT,
        0x0201A594: lambda owner, model, zero, at: log.append(('model', file(at))), 0x0201A3F0: lambda owner, to, at: log.append(('texture', file(at))),
        0x0201A188: lambda owner, model, to, at: log.append(('clip', file(at))), 0x02019DE8: lambda model, to, bone: bones.append(signed(bone))})
    screen.write(0x02089AF4, words(SAVE)), screen.write(SCREEN, words(WORK)), screen.write(SAVE + 7268, words(1, 2))
    tiles = lambda i, tile=0: 0x06000000 + 0x10000 * i + 32 * tile
    for i in range(22):
        screen.write(layer(i), words(tiles(i), 32, maps(i)))
    out = (c.c_int * 512)()
    array = lambda data: (c.c_uint16 * 1024).from_buffer_copy(data)

    def panel(which, buffer, source=None):
        native.equipmentPanel(which, out)
        number, tile, rows, columns, paper, mode, x, y, size = out[:9]
        assert ('fill', buffer, paper, size) in log, (which, log, out[:9])
        queued = [entry for entry in log if entry[0] == 'queue' and buffer <= entry[2] < buffer + size]
        assert queued == [('queue', tiles(number, tile + 32 * i), buffer + 32 * columns * i, 32 * columns) for i in range(rows)], (which, queued, out[:9])
        found = [t for t in texts if t[0] == buffer][0]
        assert found[2:] == (mode, columns, rows, x, y, 256, 256) and (source is None or found[1] == source), (which, found, out[:9])

    for ultimates in range(2):
        screen.write(WORK + 1412, words(ultimates))
        before = {i: rng.randbytes(2048) for i in (15, 19)}
        for i, data in before.items():
            screen.write(maps(i), data)
        log.clear()
        screen.write(SAVE + 5496, bytes([70, 48]))
        screen.call(0x020A3E50, WORK)
        native.equipmentFiles(0, out)
        first = [('file', v, to) for v, to in zip(out[:7], (maps(0), tiles(5), maps(15), maps(16), maps(17), maps(1), tiles(12)))]
        native.equipmentFiles(2, out)
        assert [e for e in log if e[0] == 'file'] == first + [('file', out[2 * i], out[2 * i + 1]) for i in range(5)], log
        assert [e for e in log if e[0] in ('item', 'queue')] == [e for i, (number, at) in enumerate(((48, 0xA34), (70, 0xC34)))
            for e in (('item', number, WORK + at), ('queue', tiles(12, native.equipmentTile(1 + i, 0)), WORK + at, 512))], log
        for i, data in before.items():
            mine = array(data)
            if not ultimates:
                native.equipmentCover(i, mine)
            assert screen.read(maps(i), 2048) == bytes(mine), (ultimates, i)
    for slot in range(6):
        screen.write(WORK + 1260, words(slot))
        before = {i: rng.randbytes(2048) for i in (15, 16)}
        for i, data in before.items():
            screen.write(maps(i), data)
        log.clear(), screen.call(0x020A4AD0, WORK)
        native.equipmentFiles(1, out)
        expected = [('file', v, to) for v, to in zip(out[:7], (maps(0), tiles(5), maps(15), maps(16), maps(17), maps(1), tiles(12)))]
        assert log == expected[:2] + [('file', native.equipmentTile(3, 0), tiles(6))] + expected[2:], (log, expected)
        for i, data in before.items():
            mine = array(data)
            if slot > 3:
                native.equipmentClear(i, mine)
            assert screen.read(maps(i), 2048) == bytes(mine), (slot, i)
        log.clear(), texts.clear(), screen.call(0x020A5B70, WORK), panel(0, WORK + 0x55B4, screen.word(0x020D902C + 4 * slot))
        for ultimates in range(2):
            screen.write(WORK + 1412, words(ultimates)), screen.write(WORK + 1436, words(slot))
            before = rng.randbytes(2048)
            screen.write(maps(19), before), screen.call(0x020A33CC, WORK)
            mine = array(before)
            native.equipmentTabs(slot, ultimates, screen.ram, mine)
            assert screen.read(maps(19), 2048) == bytes(mine), (slot, ultimates)
    log.clear(), texts.clear(), screen.call(0x020A5C0C, WORK), panel(1, WORK + 0x43B4, TEXT)
    log.clear(), texts.clear(), screen.call(0x020A5DAC, WORK), panel(2, WORK + 0x3834), panel(3, WORK + 0x3934)

    groups = [[n for n in range(1, len(items) // 80 + 1) if unpack_from('<I', row(n), 76)[0] >> (9 + slot) & 1] for slot in range(6)]
    for case in range(cases):
        # The list
        slot, count = rng.randrange(6), rng.randrange(1, 17)
        entries = [few(*groups[slot]) for _ in range(count)]
        scroll, selected = rng.randrange(40) if slot == 3 else 0, few(-1, rng.randrange(count))
        gear = [few(0, *groups[i]) for i in range(4)]
        ultimate, battle = few(0, *groups[5]), few(0, *groups[4])
        ultimates = rng.randrange(2)
        screen.write(SAVE + 5492, bytes([*gear, ultimate, battle]))
        screen.write(WORK + 1260, words(slot, 0, few(0, 6)))
        screen.write(WORK + 1272, b''.join(words(n, 1) for n in entries)), screen.write(WORK + 1400, words(count))
        screen.write(WORK + 1408, words(0, ultimates, selected, 0, 0, 0, scroll, slot))
        old = rng.randbytes(2048), rng.randbytes(2048)
        screen.write(PAPER, old[0]), screen.write(FRAMES, old[1])
        mine = [array(o) for o in old]
        first = scroll // 48 * 5
        kinds = [screen.call(0x02022D14, entries[first + i] if first + i < count else 0) for i in range(20)]
        log.clear()
        screen.call(0x020A536C, WORK)
        native.equipmentDraw(scroll, selected, (c.c_int * 20)(*kinds), screen.ram, *mine, out)
        assert screen.read(FRAMES, 2048) == bytes(mine[1]), (scroll, selected)
        assert screen.read(PAPER, 2048) == bytes(mine[0]), (scroll, kinds)
        expected = []
        for i in range(20):
            entry, tile = out[2 * i:2 * i + 2]
            buffer = WORK + 0x1034 + 512 * i
            expected += [('clear', buffer, 512) if entry == selected else ('item' if slot > 3 else 'gear', entries[entry] if entry < count else 0, buffer),
                         ('queue', tiles(10, tile), buffer, 512)]
        assert [e for e in log if e[0] != 'palettes'] == expected, (scroll, log[:4], expected[:4])

        # What the player has on, with the sums
        before = rng.randbytes(2048)
        minerals = few(0, 9999999, 10000000, rng.randrange(1000000))
        screen.write(SAVE + 4836, words(minerals)), screen.write(SAVE + 4334, pack('<H', rng.randrange(3000))), screen.write(maps(15), before)
        half = lambda number, at: unpack_from('<H', row(number), at)[0]
        bonus = [half(n, at) if n else -1 for n, at in zip(gear, (62, 60, 68, 64))] + [0 if n else -1 for n in (battle, ultimate)]
        total = [minerals, 100 + max(bonus[3], 0), 15 + max(bonus[1], 0), 30 + max(bonus[0], 0), screen.call(0x02013A68)]
        log.clear(), texts.clear()
        screen.call(0x020A5F2C, WORK)
        map_ = array(before)
        native.equipmentNumbers((c.c_int * 6)(*bonus), ultimates, (c.c_int * 5)(*total), map_)
        assert screen.read(maps(15), 2048) == bytes(map_), (gear, battle, ultimate, bonus, total)
        assert len(texts) == sum(1 for b in bonus if b >= 0)
        for i, b in enumerate(bonus):
            if b >= 0:
                panel(4 + i, WORK + 0x3DB4 + 256 * i)

        # The selected entry
        values = [rng.randrange(1000) if rng.randrange(3) else few(0, 9, 10, 65535 & rng.randrange(1000)) for _ in range(3)]
        screen.write(WORK + 1260, words(slot)), screen.write(WORK + 22256, pack('<3H', values[1], values[2], values[0])), screen.write(maps(15), before)
        screen.call(0x020A5A10, WORK)
        map_, four = array(before), (c.c_uint16 * 4)()
        for line, value in zip((6, 9, 12), values):
            if slot <= 3:
                native.equipmentSmall(value, four)
                for i in range(4):
                    map_[32 * line + 6 - i] = four[i]
        assert screen.read(maps(15), 2048) == bytes(map_), (slot, values)
        value = few(rng.randrange(-999, 1000), rng.randrange(-20, 20))
        screen.write(maps(15), before), screen.call(0x020A5A88, WORK, value & 0xFFFFFFFF, 6, 6)
        native.equipmentSmall(value, four)
        assert screen.read(maps(15) + 2 * (32 * 6 + 3), 8) == b''.join(pack('<H', v) for v in reversed(four)), value
        chosen = max(selected, 0)
        screen.write(WORK + 1416, words(chosen)), log.clear()
        screen.call(0x020A64A8, WORK)
        assert ('item' if slot > 3 else 'gear', entries[chosen], WORK + 0xE34) in log
        assert [e for e in log if e[0] == 'queue'] == [('queue', tiles(13, native.equipmentTile(0, i)), WORK + 0xE34 + 128 * i, 128) for i in range(4)]

        # The models
        holding = rng.randrange(2)
        turned = rng.randrange(65536)
        screen.write(WORK + 1268, words(6 if holding else 0))
        gear[0], gear[3] = gear[0] or groups[0][0], gear[3] or groups[3][0]
        screen.write(SAVE + 5492, bytes(gear))
        for at in (0x6EC, 0x890):
            screen.write(WORK + at, bytes(420)), screen.write(WORK + at + 52, pack('<H', turned))
        log.clear(), bones.clear()
        screen.call(0x020A66DC, WORK)
        native.equipmentShown(slot, bytes(gear), entries[chosen] if holding else 0, out)
        body, held, alone, y = out[:4]
        expected, joints = [], []
        for number, at in ((body, 0x890), (held, 0x6EC)):
            if not number:
                assert screen.word(WORK + at) == 0
                continue
            if alone:
                model, texture, clips = 0x696 + number - 47, 0x678 + number - 47, []
            else:
                native.wornModel(row(number), out)
                model, texture = out[:2]
                clips = [(out[2 + 2 * i], out[3 + 2 * i]) for i in range(4) if out[2 + 2 * i]]
            expected += [('load', model), ('load', texture)] + [('load', clip) for clip, _ in clips] + [('model', model), ('texture', texture)]
            expected += [('clip', clip) for clip, _ in clips]
            joints += [bone for _, bone in clips if bone >= 0]
            place = WORK + at
            assert screen.read(place + 56, 12) == words(8192, 8192, 8192) and screen.read(place + 104, 12) == words(0, y, 0) and screen.half(place + 52) == turned
            assert all(screen.word(place + 332 + 28 * i) == 2048 for i in range(len(clips)))
        assert log == expected and bones == joints, (slot, gear, holding, log, expected)
    print(f'Matched {cases:,} equipment lists, pages and models of the equipment screen, with its files and texts')
