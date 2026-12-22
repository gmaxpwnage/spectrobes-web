"""Overlay 7: the list of the trade screen (020BCC54): its two layers, the icons of the 20 entries in view and their palettes."""
import ctypes as c
from random import Random

from screen_harness import Screen
from trade_pictures_reference import SAVE, SCENE, WORK, layers, maps, tiles, words


def compare_trade_list_pictures(rom, native, cases=1200, seed=0x020BCC54):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, WORK)
    log = []

    def icon(kind):
        return lambda heap, number, one, to: screen.check((heap, one) == (0, 1)) or log.append((kind, number & 0xFFFF, to))

    screen.install({0x020225F8: lambda heap, first, count, to: log.append(('palettes', 'form', first, count, to)),
                    0x020224B4: lambda heap, first, count, to: log.append(('palettes', 'fossil', first, count, to)),
                    0x020226C0: icon('form'), 0x02022540: icon('fossil'),
                    0x02042520: lambda value, to, size: log.append(('clear', value, to, size)),
                    0x02006424: lambda channel, to, source, size: log.append(('queue', channel, to, source, size))})
    layers(screen)
    palettes = screen.word(0x02089D30) + 384
    out, blanks = (c.c_int * 40)(), 0
    for case in range(cases):
        category = case % 3
        count = few(100, 150, 256, rng.randrange(1, 257))
        limit = 48 * (count + 4) // 5 + 1
        scroll = rng.randrange(limit)
        selected = few(-1, rng.randrange(count), min(count - 1, scroll // 48 * 5 + rng.randrange(20)))
        entries = [v for _ in range(count) for v in (few(0, rng.randrange(1, 500)), rng.randrange(6))]
        screen.write(SAVE + 6936, words(category)), screen.write(WORK + 9604, words(count))
        screen.write(WORK + 9616, words(selected)), screen.write(WORK + 9632, words(scroll))
        screen.write(WORK + 2436, b''.join(words(entries[2 * i], entries[2 * i + 1], 0, 0, 0, 0, 0) for i in range(count)))
        old = rng.randbytes(2048), rng.randbytes(2048)
        screen.write(maps(20), old[0]), screen.write(maps(21), old[1])
        mine = [(c.c_uint16 * 1024).from_buffer_copy(o) for o in old]
        log.clear()
        screen.call(0x020BCC54, SCENE)
        native.tradeListPicture(category, scroll, selected, count, (c.c_int * len(entries))(*entries), screen.ram, *mine, out)
        assert screen.read(maps(21), 2048) == bytes(mine[1]), (category, scroll, selected)
        assert screen.read(maps(20), 2048) == bytes(mine[0]), (category, scroll, count)
        kind = 'fossil' if category == 2 else 'form'
        want = [('palettes', kind, 0, 2 if category == 2 else 4, palettes)]
        for i in range(20):
            number, tile = out[2 * i:2 * i + 2]
            buffer = WORK + 0x54EC + 512 * i
            blanks += number < 0
            want += [('clear', 0, buffer, 512) if number < 0 else (kind, number, buffer), ('queue', 7, tiles(10, tile), buffer, 512)]
        assert log == want, (category, scroll, selected, [p for p in zip(log, want) if p[0] != p[1]][:3])
    assert blanks > cases // 5
    print(f'Matched {cases:,} drawings of the list of the trade screen')
