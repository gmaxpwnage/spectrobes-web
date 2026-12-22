"""ASUE overlay 7, host and guest pictures of the trade and pre-round menus."""
import ctypes as c
from random import Random

from duel_result_reference import SCENE, WORK, SAVE, layer, tiles, maps, words
from screen_harness import ITEM, Screen


def compare_trade_menu_pictures(rom, native):
    for menu in range(5):
        compare_menu(rom, native, menu)


def compare_menu(rom, native, menu):
    duel, hosts, room = menu == 1, menu == 2, menu == 3
    screen = Screen(rom, 7, SCENE)
    screen.write(0x02089AF4, words(SAVE))
    screen.write(0x020E9A50, words(SCENE))
    screen.write(SCENE + 1560, words(WORK))
    for i in range(22):
        screen.write(layer(i), words(tiles(i), 32, maps(i)))

    log, callbacks = [], {}

    def place(owner, lists, x, y):
        look = screen.stack()
        callback = screen.word(look + 4)
        callbacks[callback] = look
        log.extend((int(lists == 0x07000400), x, y, look, callback))
        return ITEM

    def panel(source, mode, columns, lines):
        log.extend((source, mode, columns, lines, *(screen.stack(i) for i in range(5))))

    def count_panel(source, mode, columns, lines):
        assert (screen.stack(5), screen.stack(6)) == (screen.half(SAVE + 0x1954).bit_count(), limit)
        panel(source, mode, columns, lines)

    settings = []

    def number(base, x, y, width):
        assert (base, width, screen.stack(), screen.stack(1)) == (maps(16), 1, 2, 0x2180)
        settings.extend((x, y, screen.stack(2), screen.stack(3)))

    def toggle(base, x, y, width):
        assert (base, width, screen.stack()) == (maps(16), 3, 2)
        settings.extend((x, y, screen.stack(1)))

    screen.install({
        0x0201D068: place, 0x020CB614: panel, 0x020CB44C: panel,
        0x0201E294: lambda heap, name, table, number: log.extend((number, screen.stack())),
        0x020CAC98: lambda owner, number, to: log.extend((number, to)),
        0x020426A4: lambda to, value, size: log.extend((to, value, size)),
        0x020BE4C4: lambda: 0, 0x020C2BE4: lambda: 0,
        0x020C808C: lambda: 0,
        0x020C7E28: lambda: 0, 0x020CB4E0: count_panel, 0x02057054: lambda bits: bits.bit_count(),
        0x020CB050: lambda: 0, 0x020CB3B8: lambda: 0, 0x02041AB4: lambda: 0,
        0x020CB128: number, 0x020CB1E0: toggle,
        0x020CBE64: lambda: 0, 0x0204CA74: lambda: signal,
    })
    entries = ((0x020BD9C4, 0x020BE0F8), (0x020C1D4C, 0x020C2AC0),
               (0x020C78A0, 0x020C78A0), (0x020C5A28, 0x020C6E0C), (0x020C39F8, 0x020C4324))[menu]
    # Finish with choice 0 on the host so every callback is installed.
    cases = ((0, 1), (2, 3, 4, 5, 0, 1), (0, 2, 4), range(6), (0, 1, 4, 5))[menu]
    for case in cases:
        choice, host = divmod(case, 2)
        screen.write(SAVE + 0x1948, words(choice))
        limit = 16 if choice == 2 else 2
        screen.write(SAVE + 0x1950, words(limit))
        screen.write(SCENE + 0x127C, words(WORK + 0x5000))
        log.clear()
        callbacks.clear()
        screen.call(entries[host], SCENE)
        out = (c.c_int * 128)()
        n = native.wirelessMenuSetup(menu, host, choice, out, limit)
        end = out[0]
        expected = []
        for i in range(1, end, 3):
            number, tile, dest = out[i:i+3]
            expected.extend((number, tiles(dest) if tile else maps(dest)))
        if out[end] >= 0:
            expected.extend((maps(out[end]), 0, 2048))
        for i in range(end + 1, end + 31, 10):
            expected.extend((*out[i:i+6], WORK + out[i+6], tiles(out[i+7], out[i+8]), out[i+9]))
        expected.extend(out[end + 31:n])
        assert log == expected, (host, log, expected)

    rng = Random(0x020BE0F8)
    count = 0
    for kind, (callback, initial) in enumerate(callbacks.items()):
        if menu in (2, 3) and 3 <= kind <= 5:  # link_scroll_pictures_reference
            continue
        item = words(initial) + rng.randbytes(72)
        for i in range(2000):
            if i % 4 == 0:
                item = words(initial) + rng.randbytes(72)
            signal = rng.randrange(4)
            opened = i % 8 != 7
            result = rng.randrange(-1, 4 if duel else 3 if hosts else 2)
            selected = rng.randrange(-1, 16) if hosts else rng.randrange(3)
            scroll = rng.randrange(368) if menu >= 2 else 0
            if menu == 4:
                selected = rng.choice((0, 2))
                scroll = rng.randrange(4)
                screen.write(WORK + 0x1A00, words(scroll))
            if room or menu == 4:
                screen.write(WORK + 0x3098, words(scroll))
                screen.write(SAVE + 0x1948, words(selected))
                if kind == (2 if room else 4):
                    signal = rng.randrange(17)
                    screen.write(SAVE + 0x1954, words((1 << signal) - 1))
            if hosts:
                screen.write(WORK, words(selected))
                screen.write(WORK + 0x1684, words(scroll))
            screen.write(ITEM, item)
            screen.write(SCENE + 1560, words(WORK if opened else 0))
            screen.write(SCENE + 1580, words(result))
            screen.write(SAVE + 0x1B18, words(selected))
            mine = (c.c_uint8 * 76).from_buffer_copy(item)
            native.wirelessMenuUpdate(menu, mine, kind, opened, result, selected, signal, screen.ram, scroll)
            screen.call(callback, 0, ITEM)
            item = screen.read(ITEM, 76)
            assert bytes(mine) == item, (hex(callback), i, opened, result, selected, signal)
            count += 1
    name = ('trade menus', 'pre-round menus', 'nearby host lists', 'waiting rooms', 'rules rooms')[menu]
    print(f'Matched {len(cases)} {name} and {count:,} sprite updates')
    if menu == 4:
        for rounds in range(1, 8):
            for time in range(6):
                for flags in range(4):
                    settings.clear()
                    screen.write(SAVE + 0x1678, bytes((rounds, time, flags)))
                    screen.call(0x020C4EE0)
                    native.roomSettings(rounds, time, flags, out)
                    assert settings == out[:18], (settings, out[:18])
        print('Matched 168 round, timer and switch displays')


def compare_nearby_rows(rom, native):
    from screen_harness import STACK
    s = Screen(rom, 7, SCENE)
    for i in range(22):
        s.write(layer(i), words(tiles(i), 32, maps(i)))
    log = []
    stations = SCENE + 0x63C

    def clear(value, to, size):
        assert value == 0
        log.extend((16, (to - maps(16)) // 64, size))

    def block(base, x, y, width):
        assert base == maps(16) and s.stack() == 2
        assert width == (15 if x in (7, 10) else 1)
        log.extend((16, x, y, s.stack(1)))

    def name(source, mode, width, height):
        assert (mode, width, height, s.stack(), s.stack(1), s.stack(4)) == (0, 15, 2, 0, 0, 960)
        log.extend((source - stations, s.stack(2) - WORK - 4, (s.stack(3) - tiles(5)) // 32))

    def copy(source, to, size):
        log.extend((17, (to - maps(17)) // 64, source, size))

    s.install({0x02042520: clear, 0x02042538: copy, 0x020CB25C: block, 0x020CB1E0: block, 0x020CB44C: name})
    out = (c.c_int * 256)()
    rng = Random(0x020C808C)
    for choice in range(3):
        for scroll in range(368):
            mask = rng.choice((0xffff, 0, rng.randrange(65536)))
            limit = rng.choice((2, 4, 8, 16))
            data = rng.randbytes(16 * 192)
            s.write(stations, data)
            s.write(STACK, words(WORK + 4, limit))
            log.clear()
            s.call(0x020C808C, choice, scroll, mask, stations)
            n = native.nearbyRows(choice, scroll, mask, data, limit, out)
            assert log == out[:n], (choice, scroll, mask, [(i, a, b) for i, (a, b) in enumerate(zip(log, out)) if a != b][:8])
    print('Matched 1,104 nearby host lists across every scroll position')
    for choice in range(3):
        for scroll in range(368 if choice == 2 else 1):
            for mask in (0, 65535, rng.randrange(65536)):
                s.write(STACK, words(WORK + 4))
                log.clear()
                s.call(0x020C7E28, choice, scroll, mask, stations)
                n = native.roomRows(choice, scroll, mask, out)
                assert log == out[:n], (choice, scroll, mask, log, out[:n])
    print('Matched 1,110 wireless room lists with empty, full and mixed attendance')
