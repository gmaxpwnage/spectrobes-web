"""The connection's scripts and downloads in the Wi-Fi scene of overlay 11, with the library as stubs, on both sides."""
import ctypes as c
from random import Random
from struct import pack

from wifi_scene_reference import LINK, SAVE, SCENE, STACK, Scene, signed, words

SCREENS = (0x0209EE10, 0x020A168C, 0x0209E818, 0x0209F024, 0x0209F0B4, 0x0209F588, 0x0209EE78, 0x0209F600, 0x0209F624, 0x0209F648, 0x0209F660,
           0x0209F678, 0x0209F690, 0x0209BD70, 0x020A0244, 0x020A0268, 0x0209CB8C, 0x020A3724, 0x020A3794, 0x0209982C, 0x020997C8, 0x020A20F4,
           0x020A2098, 0x020A21F8, 0x020A028C)
DOWNLOADS = (0x020A565C, 0x020A5630, 0x020A569C, 0x020A5714, 0x020A57BC, 0x020A5884, 0x020A58EC, 0x020A5964)
ADDRESSES = SCREENS + DOWNLOADS
MESSAGE, MAP, MODEL, FILE, DONE, NAME = 0x02270000, 0x02260000, 0x02262000, 0x02271000, 0x020F807C, 0x02272000
RECORDS = SCENE + 0x1944


def compare_wifi_session(rom, native, each=120, seed=0x020F49E0, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    log = lambda *items: scene.log.extend(items)
    values = {}

    def clear(buffer):
        log(7, 0)

    def answer(*items):
        log(*items)
        return values['answer']

    def request(record, buffer, room, *rest):
        if buffer == SCENE + 0x5E18:
            assert (record, room) == (SCENE + 0x6618, screen.word(SCENE + 0x66C4))
            return answer(5)
        assert (record, buffer) == (SCENE + 0x66D0, 0x9000)
        return answer(4, room, screen.word(SCENE + 0x677C))

    def copy(source, to, size):
        if size != 176:  # The script stack
            return screen.write(to, screen.read(source, size))
        assert to == (SCENE + 0x66D0 if values['address'] == 0x020A57BC else SCENE + 0x6618)
        log(2, (source - RECORDS) // 176)

    def same(a, b):
        entry = ((a if RECORDS <= a < RECORDS + 176 * 100 else b) - RECORDS) // 176
        return int(entry == values['fits'])

    def free(heap, what):
        assert (heap, what) == (1, FILE)
        log(70)

    def error(to, *kind):
        screen.write(to, words(values['code']))

    def allocate(heap, bytes_, name):
        assert (heap, name) == (1, 0x020F5230)
        log(3, bytes_)
        return 0x9000

    scene = Scene(rom, {
        0x020A4340: lambda buffer, text: log(20, text), 0x0201FB50: free, 0x020AFF60: lambda code, kind: log(71), 0x020336E8: lambda on: screen.check(on == 1),
        0x020336D0: lambda: log(73), 0x02027584: lambda zero: None, 0x020275C8: lambda zero, number: log(59, number), 0x02006424: lambda *a: log(7, 0),
        0x0203B750: lambda: 0x1000, 0x02042598: lambda *a: None, 0x020B09B8: lambda: answer(6), 0x020B09E0: request, 0x0201FBD0: allocate, 0x020425E4: copy,
        0x020A5EF4: same, 0x020B0050: error, 0x020B0980: lambda a, b: screen.write(a, words(values['loaded'])) or screen.write(b, words(values['all'])),
        0x0209D2A8: lambda work: log(72)})
    screen, result, runs = scene.screen, c.c_int(), 0
    native.wifiSession.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32] + [c.c_void_p] * 3
    screen.write(SCENE + 0x65C, words(SCENE + 0x53C, MODEL)), screen.write(0x02089E9C, words(MAP))
    screen.write(SCENE + 0x6E34, words(MESSAGE)), screen.write(SCENE + 0x66C8, words(NAME))
    state, counters = (c.c_int * 8)(), {0: 0x5E04, 1: 0x5E08, 2: 0x5E10, 4: 0x66C4, 5: 0x677C, 6: 0x6780, 7: 0x6784}
    for address in only or ADDRESSES:
        for _ in range(each):
            keys, touched, lines = few(0, 0, 1, 2, 3), few(0, 1), rng.randrange(1, 5)
            values.update(address=address, answer=few(0, 1, 1), code=few(0, 0, -20101), fits=rng.randrange(-1, 7), loaded=rng.randrange(1 << 20), all=rng.randrange(1 << 20))
            scene.input[:] = [keys, touched, 0, 0, rng.randrange(200), rng.randrange(1, 6), few(0, 1)]
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6))), screen.write(LINK, scene.scripts(rng, rng.randrange(1, 5)))
            screen.write(SCENE + 0x53C, scene.scripts(rng, rng.randrange(5)))
            screen.write(SCENE + 0x7BC8, words(*(few(0, 0x90000 + i) for i in range(117)))), screen.write(SCENE + 0x7BC4, words(few(0, 1)))
            screen.write(MESSAGE, words(*(rng.randrange(1, 0x600) for _ in range(lines)), 0xFFFFFFFF))
            page = rng.randrange(1, lines + 1) if address == 0x020A21F8 else rng.randrange(lines + 1)
            screen.write(SCENE + 0x7DA0, pack('<H', page)), screen.write(SCENE + 0x69C, words(few(0, 1))), screen.write(SCENE + 0x63D8, words(few(0, 1)))
            screen.write(SCENE + 0x6C98, words(few(0, FILE))), screen.write(MODEL + 0x154, words(7)), screen.write(SAVE + 0x1C60, words(rng.randrange(6)))
            screen.write(0x02089C10, rng.randbytes(16)), screen.write(0x02084542, pack('<H', keys))
            screen.write(DONE, words(few(0, 1)))
            state[:] = [rng.randrange(9), rng.randrange(7), few(0, 1), screen.word(DONE), few(0, 256, 512, 100), few(0, 100, 255, 256, 257, 70000), 5, 6]
            for i, at in counters.items():
                screen.write(SCENE + at, words(state[i]))
            before = state[:]

            def mine(ram, events):
                put = lambda at, v: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + 4), list(words(v)))
                if address in DOWNLOADS:
                    count = native.wifiDownload(address, state, (c.c_int * 5)(values['fits'], values['answer'], values['code'], values['loaded'], values['all']), events, c.byref(result))
                    out, i = [], 0
                    while i < count:  # The step on the stack is not an event of the original.
                        size = {2: 2, 3: 2, 4: 3}.get(events[i], 1)
                        if events[i] == 1:
                            step = STACK + 8 * screen.half(STACK + 0x78) + 4
                            ram[step - 0x02000000:step - 0x02000000 + 2] = list(pack('<H', screen.half(step) + 1))
                        else:
                            out += events[i:i + size]
                        i += size
                    events[:len(out)] = out
                    for i, at in counters.items():
                        put(SCENE + at, state[i])
                    if address == 0x020A5714: put(SCENE + 0x66CC, 0x9000)
                    return len(out), result.value
                count = native.wifiSession(address, ram, SCENE, SAVE, (c.c_int * 5)(keys, touched, *scene.input[4:]), events, c.byref(result))
                assert count >= 0, hex(address)
                out, i, sizes = [], 0, {1: 3, 2: 5, 3: 2, 4: 6, 5: 4, 7: 2, 8: 2, 9: 2, 20: 2, 22: 2, 59: 2}
                mine.model = 7
                while i < count:
                    size = sizes.get(events[i], 1)
                    if events[i] == 22: mine.model = events[i + 1]
                    elif events[i] == 70:
                        if screen.word(SCENE + 0x6C98): out.append(70)
                        put(SCENE + 0x6C98, 0)
                    else: out += events[i:i + size]
                    i += size
                events[:len(out)] = out
                return len(out), result.value

            mine.model = 7
            scene.compare(lambda: screen.call(address, STACK, SCENE), mine, (hex(address), values, before))
            assert screen.word(MODEL + 0x154) == mine.model and bool(screen.word(DONE)) == bool(state[3]), (hex(address), values, before, state[:])
            runs += 1
    print(f'Matched {runs:,} runs of {len(only or ADDRESSES)} callbacks of the Wi-Fi connection and downloads')
