"""Overlay 7: the sprites, files and texts of the wireless tournament's screens, and the callbacks that they share."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import ITEM, Screen

SCENE, WORK, SAVE, SIGNAL, MAPS = 0x02200000, 0x02210000, 0x02230000, 0x02290000, 0x02270000
STATE, PART = SCENE + 4944, SCENE + 1560
SETUPS = (0x020B2AA8, 0x020B2B28, 0x020B2CD8, 0x020B2D58, 0x020B28F0)
CALLBACKS = (0x020CB018, 0x020CAD68, 0x020CAE00, 0x020CAE98, 0x020CAF30, 0x020CAFA4, 0x020AB94C, 0x020AB9C0, 0x020A9984, 0x020A9AC8, 0x020A9B80, 0x020B2F00,
             0x020B330C, 0x020A9C10, 0x020B242C, 0x020A9CD0, 0x020B24E8, 0x020A9DD0, 0x020B3BF0, 0x020B35A0, 0x020B3710, 0x020B3880, 0x020B1E0C, 0x020B1F40,
             0x020B200C, 0x020B25E0, 0x020B2724, 0x020B27DC, 0x020B2970, 0x020B2BA8, 0x020B2DD8, 0x020B3020, 0x020B3440, 0x020B314C, 0x020B39F8, 0x020B3B00)
DATA = {0x020A9B80: 3, 0x020B2F00: 3, 0x020B330C: 3, 0x020B27DC: 8, 0x020B2970: 8, 0x020B2BA8: 8, 0x020B2DD8: 8, 0x020B3020: 8, 0x020B3440: 16, 0x020B314C: 6}
LOOKS = {0x020CAF30: (0x020E559C, 0x020E5218), 0x020AB94C: (0x020E5A58, 0x020E51F4), 0x020A9984: (0x020E5578, 0x020E556C, 0x020E4EC4),
         0x020A9AC8: (0x020E57DC, 0x020E51DC), 0x020B35A0: (0x020E5824, 0x020E4E94), 0x020B3710: (0x020E5548, 0x020E4E7C), 0x020B3880: (0x020E53D4, 0x020E4E70),
         0x020B1E0C: (0x020E5578, 0x020E556C, 0x020E4EC4), 0x020B1F40: (0x020E57DC, 0x020E51DC), 0x020B2DD8: (0x020E5D04, 0x020E51A0),
         0x020B39F8: (0x020E57AC, 0x020E520C), 0x020B3B00: (0x020E556C, 0x020E4EC4), 0x020B27DC: (0x020E51C4,), 0x020B2970: (0x020E523C,), 0x020B2BA8: (0x020E55CC,)}
COMMANDS = {0x020A9984: (0x1000, 0x1234, 71), 0x020B1E0C: (44, 42), 0x020B1F40: (45, 42), 0x020B39F8: (64, 63), 0x020B3B00: (64, 63)}
ANSWERS = {0x020A9984: 71, 0x020B1E0C: 42, 0x020B1F40: 42, 0x020B39F8: 63, 0x020B3B00: 63}
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))


def compare_tournament_screens(rom, native, cases=400, seed=0x020A7F00):
    rng = Random(seed)
    screen = Screen(rom, 7, SCENE)
    log = []
    nothing = lambda: 0
    layer = lambda number: 0x02089CF0 + 28 * number

    def add(kind):
        def placed(items, lists, x, y):
            look, data = screen.stack(), screen.stack(1) if kind else 0
            log.append(('sprite', int(lists == 0x07000400), signed(x), signed(y), look, screen.word(look + 4), data, 0 if (setup := screen.word(look)) == 0x0201D2F8 else setup))
            return ITEM
        return placed

    text = lambda name, count: lambda message, mode, columns, lines: log.append((name, message, mode, columns, lines, *(screen.stack(i) for i in range(count))))
    screen.install({
        0x0201CFF4: add(1), 0x0201D068: add(0), 0x0201D204: nothing, 0x02006424: nothing, 0x0201FBD0: lambda: 0x02280000, 0x020275C8: nothing,
        0x0201E294: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x0201E3C4: lambda heap, name, table, number: log.append(('file', number, screen.stack())),
        0x020CAC98: lambda owner, number, to: log.append(('file', number, to)),
        0x020CB614: text('text', 5), 0x020CB44C: text('name', 5), 0x020CB4E0: text('count', 7), 0x020AEF64: nothing, 0x020B4408: nothing,
        0x02023614: lambda heap, number, one, to: screen.write(to, bytes(80)),
        **{a: nothing for a in (0x02042738, 0x020426A4, 0x02042538, 0x02042598, 0x02042568, 0x02042520, 0x020CB7E0, 0x020CBA90, 0x020CBBF8, 0x02006E20, 0x02006E08,
                                0x020204B0)}, 0x02007114: lambda: 0x02290000, 0x0201E184: lambda: 0x022A0000})
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9A50, words(SCENE)), screen.write(PART, words(WORK))
    for i in range(22):
        screen.write(layer(i), words(0x06000000 + 0x10000 * i, 32, MAPS + 0x800 * i))
    out = (c.c_int * 1024)()
    placed = 0
    for case in range(cases):
        which = case % 12
        entry = native.tournamentRoutine(which) & 0xFFFFFFFF
        english, own, rounds = rng.randrange(2), rng.randrange(1, 16), rng.randrange(1, 9)
        round_ = rng.randrange(rounds)
        podium = rng.sample(range(1, 16), 3)
        if rng.randrange(2):
            podium[rng.randrange(3)] = own
        rank = podium.index(own) if own in podium else -1
        table = rng.sample(range(1, 16), 15) + [0]
        pair = table.index(own) // 2
        members = rng.randrange(65536)
        screen.write(SAVE + 7264, words(english)), screen.write(SAVE + 5752, bytes([rounds])), screen.write(SAVE + 5757, bytes([round_]))
        screen.write(SAVE + 5758, pack('<H', members)), screen.write(SAVE + 6406, pack('<H', own)), screen.write(SAVE + 6408, words(*table))
        screen.write(SCENE + 4960, words(*podium)), screen.write(SCENE + 4976, words(page := rng.randrange(2)))
        screen.write(WORK, bytes(64)), screen.write(WORK + 9600, words(0, 0, 0, *[0x022B0000] * 5))
        log.clear()
        screen.call(entry, SCENE)
        count = native.tournamentSprites(which, english, rank, pair, int(round_ == 0), out)
        mine = [('sprite', *(v & 0xFFFFFFFF if i > 2 else v for i, v in enumerate(out[7 * n:7 * n + 7]))) for n in range(count)]
        theirs = [e for e in log if e[0] == 'sprite']
        assert mine == theirs, (hex(entry), [p for p in zip(mine, theirs) if p[0] != p[1]][:3], len(mine), len(theirs))
        placed += count
        count = native.tournamentFiles(which, int(rank >= 0), out)
        at = lambda to, number: (screen.word(layer(number) + 8), screen.word(layer(number)), number)[to]
        assert [e for e in log if e[0] == 'file'] == [('file', out[3 * i], at(out[3 * i + 1], out[3 * i + 2])) for i in range(count)], (hex(entry), log)
        count = native.tournamentTexts(which, int(round_ >= rounds - 1), out)
        expected = []
        for i in range(count):
            message, number, on, tile, lines, columns, mode, x, y = out[9 * i:9 * i + 9]
            more = (bin(members).count('1'), 16) if number else ()
            expected.append(('count' if number else 'text' if message else 'name', message, mode, columns, lines, x, y, 0x06000000 + 0x10000 * on + 32 * tile, 32 * lines * columns, *more))
        got = [(*e[:7], *e[8:]) for e in log if e[0] in ('text', 'count') or e[0] == 'name' and e[1] == 0 and e[2] == 0]
        assert got == expected, (hex(entry), got, expected)
        names = [e for e in log if e[0] == 'name' and e[2] == 2 and e[8] >> 16 in (0x605, 0x608, 0x609) and e[4] == 1 and (e[8] & 0xFFFF) % 0x400 == 0 and (e[8] & 0xFFFF) < 0x5000]
        on = {0: 9, 2: 8, 5: 5, 6: 9, 10: 5, 11: 9}.get(which)
        shown = podium if which in (0, 2) else table[:8] if which in (10, 11) else table[8 * page:8 * page + 8]
        if which == 0:
            names = [e for e in names if e[8] >> 16 == 0x609]
        if on:
            expected = []
            for i, slot in enumerate(shown):
                if not slot and which not in (0, 2):
                    continue  # An empty place keeps its line clear.
                native.tournamentName(on, i, out)
                _, tile, lines, columns, mode, x, y = out[:7]
                expected.append((SAVE + 5760 + 36 * slot, mode, columns, lines, x, y, 0x06000000 + 0x10000 * on + 32 * tile, 32 * lines * columns))
            assert [(*e[1:7], *e[8:]) for e in names] == expected, (hex(entry), names, expected)
    print(f'Matched {cases} tournament screens with {placed:,} sprites, their files and texts')


def compare_tournament_pictures(rom, native, cases=60000, seed=0x020B1E0C):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen = Screen(rom, 7, STATE)
    signal = [0]
    screen.install({0x0204CA74: lambda: signal[0]})
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9A50, words(SCENE))
    table = lambda at, count: [look for i in range(count) if 0x020E4000 < (look := screen.word(at + 4 * i)) < 0x020E6100]
    others = table(0x020E6104, 17) + table(0x020DBD10, 9) + table(0x020DC054, 10) + table(0x020DCE9C, 34) + table(0x020DCF24, 34) + table(0x020DAAE8, 16)
    entrants = bytearray(36 * 16)
    for case in range(cases):
        which = case % (len(CALLBACKS) + 1)
        setup = which == len(CALLBACKS)
        callback = few(*SETUPS) if setup else CALLBACKS[which]
        if case % 37 == 0:
            order = rng.sample(range(16), 16)
            for i in range(16):
                entrants[36 * i:36 * i + 36] = rng.randbytes(30) + pack('<3H', few(0, *range(1, 9)), few(0, 1, 0xFFFF), 0)
            screen.write(SAVE + 5760, entrants), screen.write(SAVE + 6408, words(*order))
        own, members, playing = rng.randrange(1, 16), rng.randrange(65536), rng.randrange(65536)
        reported = few(playing, playing & rng.randrange(65536))
        screen.write(SAVE + 5757, bytes([rng.randrange(9)])), screen.write(SAVE + 5758, pack('<H', members))
        screen.write(SAVE + 6400, pack('<4H', playing, reported, rng.randrange(65536), own))
        pen = few(1, 1, rng.randrange(6)) if callback not in (0x020B35A0, 0x020B3710, 0x020B3880, 0x020AB9C0) else few(2, 3, 4, 5)
        places = bin(members & 0xFFFE).count('1') & ~1
        state = words(rng.randrange(120), 0, rng.randrange(102), pen, *(few(own, rng.randrange(16)) for _ in range(3)), few(0, 1), rng.randrange(2), rng.randrange(2))
        scene = bytearray(4836 - 1560)
        scene[0:4], scene[20:24] = words(few(WORK, WORK, WORK, WORK, 0)), words(rng.randrange(3))
        answer = ANSWERS.get(callback, 0)
        linked = few(0, 2, 6, rng.randrange(65536))
        for i in range(16):
            scene[4770 - 1560 + 4 * i:4774 - 1560 + 4 * i] = pack('<2H', few(answer, answer, answer, 41) if rng.randrange(3) == 0 else answer, 0)
        scene[4770 - 1560:4774 - 1560] = pack('<2H', few(*COMMANDS.get(callback, (0,))), linked)
        screen.write(WORK, words(few(places, rng.randrange(16)), rng.randrange(1, 16), rng.randrange(16)))
        screen.write(WORK + 9600, words(rng.randrange(1, 16), rng.randrange(16))), screen.write(WORK + 10472, words(few(0, 0, 1)))
        screen.write(WORK + 18188, words(few(0, 1, 2, 9, 10), rng.randrange(60), rng.randrange(60)))
        cleared = screen.word(WORK + 10472)
        screen.write(0x02089BD6, pack('<H', few(0, 4))), screen.write(0x02089BE4, pack('<2H', rng.randrange(256), rng.randrange(192)))
        signal[0] = rng.randrange(4)
        screen.write(SIGNAL, words(signal[0]))
        look = few(*LOOKS.get(callback, others))
        script = screen.word(look + 8)
        # A script is a list of pairs, whose last one holds the command 0201D3BC in place of a picture.
        length = next((i for i in range(40) if screen.word(script + 8 * i) == 0x0201D3BC), 1)
        item = bytearray(rng.randbytes(76))
        item[0:12] = words(look, callback, script + 8 * (few(rng.randrange(length + 1), length) if callback in LOOKS else 0))
        item[28:36] = words(rng.randrange(-256, 257) << 16, rng.randrange(192) << 16)
        item[36:40] = pack('<H2B', few(1, rng.randrange(1, 10)), few(0, 128), few(1, 2, 20))
        item[52:56] = words(few(0, -24) if callback == 0x020B25E0 else rng.randrange(8) if setup else rng.randrange(DATA.get(callback, 1)))
        item[72] = rng.randrange(2)
        screen.compare(native.tournamentPicture, int(setup), callback, bytes(item), state, 'tournament', [(PART, len(scene))] if screen.write(PART, scene) is None else [])
        if callback == 0x020A9AC8 and scene[0:4] != bytes(4):
            assert screen.word(WORK + 10472) == 0 and cleared in (0, 1)
    print(f'Matched {cases:,} updates of the {len(CALLBACKS) + len(SETUPS)} sprite callbacks of the wireless tournament')
