"""Overlay 6: the title screen's search for a nearby wireless game."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from screen_harness import Screen

SAVE, SCENE, EVENT, HEAP = 0x02260000, 0x02240000, 0x02250000, 0x02300000
CONFIG = 0x020D8F04
STATE, GOAL, GUEST, HOSTED, ERROR = 0x020E0B14, 0x020E0B24, 0x020E0AF8, 0x020E0AE8, 0x020E0B4C
SCAN, SETTINGS, STATION, SIZES, BUFFERS = 0x020E0B28, 0x020E0B50, 0x020E0B2C, (0x020E0B40, 0x020E0B08), (0x020E0B10, 0x020E0B44)
WORK = 0x020E0B18
CASES = 60000
# The library's functions in the order of GameSearch::Request, with the callback that each names.
REQUESTS = ((0x0204D7D4, 0x020A3358), (0x0204D744, 0x020A31E0), (0x0204CEF4, 0x020A3148), (0x0204D2EC, 0x020A2C9C),
            (0x0204D124, 0x020A2BE4), (0x0204D048, 0x020A2A80), (0x0204D504, 0x020A2FC4), (0x0204D434, 0x020A2E6C),
            (0x0204CE14, 0x020A27CC), (0x0204DA48, 0x020A2934), (0x0204D654, 0x020A3064), (0x0204D6FC, 0x020A3170),
            (0x0204D78C, 0x020A32BC), (0x0204CE14, 0), (0x0204C4AC, None))


def compare_game_search(rom, native, cases=CASES, seed=0x020A2428):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    log, freed, given, results, values = [], [], [], [], [0] * 3

    def answer(kind, arguments):
        """The arguments of a request are fixed, or name memory that the start set up."""
        if REQUESTS[kind][1]:
            place = 1 if kind == 8 else 0
            screen.check(arguments[place] == REQUESTS[kind][1])
        if kind == 3:
            screen.check(arguments[1] == screen.word(SCAN))
        elif kind == 5:
            screen.check(arguments[1:] == [screen.word(STATION), 0, 1] and screen.stack(0) == 0)
        elif kind == 6:
            screen.check(arguments[1] == screen.word(SETTINGS))
        elif kind == 9:
            screen.check(arguments[1:] == [screen.word(BUFFERS[0]), screen.word(SIZES[0]), screen.word(BUFFERS[1])])
            quiet = screen.half(screen.word(SETTINGS) + 22) == 0
            screen.check((screen.stack(0), screen.stack(1)) == (screen.word(SIZES[1]), quiet))
        log.append(kind)
        return results[len(log) - 1]

    def request(kind):
        return lambda a, b, d, e: answer(kind, [a, b, d, e])

    def port(number, callback, argument):
        screen.check((number, argument) == (4, 0))
        return answer(8 if callback else 13, [number, callback])

    def allocate(heap, name, size):
        screen.check((heap, name) == (0, 0xFFFFFFFF))
        given.append(size)
        return HEAP + 0x1000 * len(given)

    stubs = {address: request(kind) for kind, (address, _) in enumerate(REQUESTS) if address != 0x0204CE14}
    screen.install(stubs | {
        0x0204CE14: port, 0x0204CB1C: lambda: values[0], 0x0204C92C: lambda: values[1], 0x0204C9D0: lambda: values[2],
        0x02040A54: allocate, 0x020409E0: lambda heap, name, at: freed.append(at),
        0x0204C714: lambda work, channel: screen.check((work, channel) == (screen.word(WORK), 2)),
        0x020402C4: lambda at, size: screen.check((at, size) == (screen.word(STATION), 192)),
        0x02042568: lambda source, to, size: screen.write(to, screen.read(source, size)),
    })
    screen.write(0x02089AF4, pack('<I', SAVE))
    config = screen.read(CONFIG, 64)
    most, theirs, own = unpack('<H', config[16:18])[0], *unpack('<HH', config[52:56])
    assert unpack('<H', config[50:52])[0] == 1
    screen.call(0x020A3840, CONFIG, 0, 0, 1)
    sizes = [2 * ((own + 14) * most + 41 & ~31), 2 * (theirs + 85 & ~31)], [theirs + 35 & ~31, own + 33 & ~31]
    assert given == [3840, 64, 32, 192, max(sizes[1]), max(sizes[0])], given
    blocks = {HEAP + 0x1000 * (i + 1) for i in range(6)}
    scan, settings, station = (screen.word(at) for at in (SCAN, SETTINGS, STATION))
    games, counts = (0x40120, 18, 0x3FFF80), Counter()
    signature = c.c_uint32 * 10
    out = (c.c_int * 8)()
    for case in range(cases):
        what = case % 17
        what = {13: 100, 14: 101, 15: 102, 16: 103}.get(what, what)
        state = rng.randrange(5)
        goal = rng.choice((0, 1, 3, 4, 4))
        error = 0 if rng.randrange(4) else rng.choice((1, 8, 9, 13, 15))
        event = (c.c_uint16 * 4)(error, rng.choice((7, 9, 10, 10, 11, 12, 21, 30)), rng.choice((0, 2, 4, 5, 5, *range(12), 26, 27)), rng.randrange(1, 16))
        if what == 3 and rng.randrange(2):
            goal, event[0], event[2] = 4, 0, 5
        length, game = rng.choice((0, 7, 8, 112)), rng.choice((*games, 17, rng.getrandbits(22)))
        values[:] = rng.choice((0, 0x2082, 1 << rng.randrange(16), rng.randrange(65536))), rng.randrange(30, 40), rng.randrange(200, 210)
        results[:] = [rng.choice((0, 2, 2, 2, 3)) if rng.randrange(3) else 2 for _ in range(8)]
        if rng.randrange(2):  # the two that answer at once succeed
            results[0] = 0 if what in (1, 5, 7, 102) else results[0]
        fields = [state, goal, rng.randrange(65536), rng.randrange(65536), rng.randrange(2), rng.randrange(1, 17),
                  rng.randrange(65536), rng.randrange(65536), 1, 0]
        for at, value, form in ((STATE, state, 'I'), (GOAL, goal, 'I'), (GUEST, fields[2], 'H'), (HOSTED, fields[3], 'H'),
                                (ERROR, fields[4], 'I'), (scan + 4, fields[5], 'H'), (scan + 6, fields[6], 'H'),
                                (settings + 24, fields[7], 'H'), (SAVE + 5686, 1, 'H'), (station + 60, length, 'H'),
                                (station + 68, game, 'I')):
            screen.write(at, pack('<' + form, value))
        screen.write(EVENT, pack('<HHHHHH', 0, event[0], event[1], 0, event[2], event[3]))
        log.clear(), freed.clear(), given.clear()
        if what == 103:
            screen.call(0x020A3840, CONFIG, 0, 0, 1)
            result = 0
        elif what >= 100:
            result = screen.call({100: 0x020A35B0, 101: 0x020A363C, 102: 0x020A3534}[what])
        else:
            result = screen.call(REQUESTS[what][1], EVENT)
        after = [screen.word(STATE), screen.word(GOAL), screen.half(GUEST), screen.half(HOSTED), screen.word(ERROR),
                 screen.half(scan + 4), screen.half(scan + 6), screen.half(settings + 24), screen.half(SAVE + 5686),
                 result if what == 102 else 0]
        mine = signature(*fields)
        count = native.gameSearchRun(what, mine, event, length, game, (c.c_uint16 * 3)(*values), (c.c_int * 8)(*results), out)
        assert (list(mine), out[:count]) == (after, log), (what, fields, list(event), length, game, values, results, list(mine), after, out[:count], log)
        if 6 in log:
            block = bytearray(config)
            block[24:26], block[12:14] = pack('<H', values[2]), pack('<H', after[3])
            assert screen.read(settings, 64) == block
        if what in (1, 10) and 3 in log:
            assert screen.read(scan, 4) == pack('<I', station) and screen.read(scan + 8, 6) == b'\xff' * 6
        if what == 102 and state == 0:
            assert set(freed) == (set() if results[1] else blocks)
        counts['found'] += after[8] == 2
        counts['asked'] += len(log)
    print(f'Matched {cases:,} events of the search for a nearby game: {counts["asked"]:,} requests, {counts["found"]:,} games found')
