"""The screens of the Wi-Fi scene in overlay 11: every callback of the tables on random states, on both sides."""
import ctypes as c
import re
from pathlib import Path
from random import Random
from struct import pack

from screen_harness import Screen

SCENE, SAVE, SPRITES = 0x02200000, 0x02230000, 0x020F8070
STACK, LINK = SCENE + 0x4B4, SCENE + 0x5D0
WINDOWS = {0: 0x02240000, 1: 0x02250000}  # Above and below
OBJECT = {0x07000000: 0, 0x07000400: 1}
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value
half = lambda v: c.c_int16(v & 0xFFFF).value


def callbacks():
    """The addresses that wifi_scene.hpp has in its tables and cases."""
    source = (Path(__file__).parent.parent / 'game/wifi/wifi_scene.hpp').read_text(encoding='utf8')
    found = re.findall(r'(?:\{|case )0x(020[9A][0-9A-F]{4})(?=[,:])', source)
    return sorted({int(a, 16) for a in found})


class Scene:
    def __init__(self, rom, stubs={}):
        self.screen, self.log, self.made = Screen(rom, 11), [], 0
        self.input = [0] * 7
        screen, log = self.screen, self.log.extend

        def window(which):
            def check(buffer):
                assert buffer == WINDOWS[which], hex(buffer)
                return which
            return check

        above, below = window(0), window(1)

        def subject():
            name = screen.word(0x0208A7B8)
            screen.write(0x0208A7B8, words(0))
            assert name in (0, SCENE + 0x6E68 + 0x110 * screen.half(SCENE + 0x6E3C))
            return int(name != 0)

        def add(owner, oam, x, y):
            assert owner == 0x55
            log((2, OBJECT[oam], signed(x), signed(y), screen.stack()))
            self.made += 1
            return 0xFF + self.made

        def end(to_x, to_y, text):
            log((8, text))
            screen.write(to_x, pack('<h', self.input[4] + 3)), screen.write(to_y, pack('<h', 12 * self.input[5] - 12))

        def touch(to):
            screen.write(to, words(self.input[2], self.input[3]))

        def queue(channel, to, source, size):
            assert (channel, to, source) == (7, 0x777, WINDOWS[1])
            log((7, 1))

        def load(heap, table, names, number):
            assert (heap, table, names) == (0, 0x111, 0x222)
            log((1, number, screen.stack()))

        none = lambda: None
        self.halted = []
        screen.stubs.clear()
        screen.install({
            0x0201DFE0: load, 0x0201D068: add, 0x0201D3D0: lambda owner, sprite: log((3, sprite)),
            0x0201D0D4: lambda owner, sprite, oam, x: log((4, sprite, OBJECT[oam], signed(x), half(screen.stack()), screen.stack(1))),
            0x020A42AC: lambda b, text: log((5, above(b), text, subject())), 0x020A43D4: lambda b, text: log((5, below(b), text, subject())),
            0x020A41DC: lambda b, line: log((6, above(b), line)), 0x020A410C: lambda b, line: log((6, below(b), line)),
            0x020A44C4: lambda b: log((7, 0)), 0x020A4468: lambda b: log((7, below(b))), 0x020A4538: lambda: 0x777, 0x02006E20: none,
            0x02042598: lambda value, to: screen.check((value, to) == (0, WINDOWS[1])), 0x02006424: queue, 0x020A4550: end,
            0x0202752C: lambda bank, zero, number: log((9, number)), 0x02011C88: lambda stack: screen.check(stack == LINK) or log((10,)) or self.input[6],
            0x0201101C: lambda: self.input[1], 0x02010F74: touch, 0x02041C90: lambda: self.halted.append(1), 0x020AFF38: lambda: log((12,)),
            0x020AFF60: self.status, **stubs})
        screen.write(0x02089AF4, words(SAVE)), screen.write(SPRITES, words(0x55))
        screen.write(SAVE + 0x1C64, words(0x111, 0x222)), screen.write(SCENE + 0x658, words(STACK, LINK))
        screen.write(SCENE + 0x668, words(WINDOWS[1], WINDOWS[0]))
        self.error = 0, 0

    def status(self, code, kind):
        self.screen.write(code, words(self.error[0])), self.screen.write(kind, words(self.error[1]))

    def scripts(self, rng, level):
        table = b''.join(pack('<IHH', rng.randrange(1 << 20), rng.randrange(20), 0) for _ in range(15))
        return table + pack('<4H2I', level, 0xFFFF, 0xFFFF, 0, 0, 0)

    def compare(self, call, native, name):
        """`native(ram, events)` on a copy of the memory and `call()` on the memory itself"""
        screen, events = self.screen, (c.c_int * 1024)()
        copy = (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram)
        self.log.clear(), self.halted.clear()
        self.made = 0
        count, result = native(copy, events)
        got = call()
        theirs = [signed(v) for v in self.log]
        assert events[:count] == theirs and result == got, (name, self.input, result, got, events[:count], theirs)
        for at, size in ((SCENE, 0x8000), (0x02089C10, 0xE0), (SAVE + 0x1000, 0xE00)):
            a, b = bytes(copy[at - 0x02000000:at - 0x02000000 + size]), screen.read(at, size)
            assert a == b, (name, self.input, [(hex(i), a[i], b[i]) for i in range(size) if a[i] != b[i]][:8])


def compare_wifi_scene(rom, native, each=60, seed=0x020F3FC0, only=None, shared=1500):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    scene, addresses = Scene(rom), only or callbacks()
    screen, result, runs = scene.screen, c.c_int(), 0
    native.wifiScene.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32, c.c_void_p, c.c_void_p, c.c_void_p]
    row = 0x02260000
    for address in addresses:
        for _ in range(each):
            scene.input[:] = [few(0, 0, 1, 16, 32, 17, 33, 2), few(0, 1), few(rng.randrange(256), 55, 56, 120, 121, 134, 142, 198, 199, 206, 207),
                              few(rng.randrange(192), 64, 65, 70, 97, 98, 100, 126, 127, 130, 162, 163), rng.randrange(200), rng.randrange(1, 6), few(0, 1)]
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6))), screen.write(LINK, scene.scripts(rng, rng.randrange(5)))
            screen.write(SCENE + 0x5CC, words(few(0, 1))), screen.write(SCENE + 0x680, words(rng.randrange(4)))
            screen.write(SCENE + 0x7BC8, words(*(few(0, 0, 0x90000 + i) for i in range(117))))
            screen.write(SCENE + 0x7DA0, pack('<H', few(0, 1, 1, 30))), screen.write(SCENE + 0x7DAC, words(rng.randrange(99)))
            screen.write(SCENE + 0x7DC4, pack('<h', few(0, 1, 1, 14, 15, 15, 16, rng.randrange(17)))), screen.write(SCENE + 0x6E3C, pack('<H', rng.randrange(5)))
            screen.write(0x02089C10, rng.randbytes(0xE0)), screen.write(0x02089BC8, words(few(0, 0, 1, 2)))
            screen.write(0x02089CF0 + 28 * 2 + 8, words(row)), screen.write(row, b'\x55\x55')
            screen.write(SAVE + 0x1C60, words(rng.randrange(6))), screen.write(0x02084542, pack('<H', scene.input[0]))

            def mine(ram, events):
                count = native.wifiScene(address, ram, SCENE, SAVE, (c.c_int * 7)(*scene.input), events, c.byref(result))
                assert count >= 0, hex(address)
                return count, result.value

            def theirs():
                value = screen.call(address, STACK, SCENE)
                if screen.half(row) == 0:
                    # Layer 2 is cleared after the files.
                    scene.log.insert(33, 11)
                return value

            scene.compare(theirs, mine, hex(address))
            runs += 1

    # The error reports
    out, kinds = (c.c_int * 5)(), 0
    codes = (0, 20101, 20108, 20110, 23001, 31001, 50001, 51103, 51201, 52001, 52300, 80430, 99999)
    for _ in range(shared):
        kind, code = few(0, 1, 2, 5, 6, 7, 2, 5, 6, 3, 9), -few(*codes) - few(0, 0, 1)
        screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6)))
        scene.error = code, kind

        def mine(ram, events):
            count = native.wifiReport(code, kind, ram, SCENE, events, out)
            put = lambda at, v: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + 4), list(words(v)))
            put(SCENE + 0x674 + 0x18, out[1]), put(SCENE + 0x674 + 0x20, out[2])
            if out[0]:
                put(SCENE + 0x674 + 0x14, 1), put(SCENE + 0x6E34, screen.word(0x020F4E44 + 4 * out[3]))
            return count, 0

        def theirs():
            screen.call(0x02095E3C, SCENE)
            if scene.log and out[0]:
                scene.log[:0] = (13, screen.half(0x0208A78C))
            assert bool(out[4]) == bool(scene.halted)
            return 0

        scene.compare(theirs, mine, (code, kind))
        kinds += 1

    # The frame after the scripts
    state = {}
    scene = Scene(rom, {0x020B0278: lambda: state['now'], 0x020B038C: lambda: state['library'], 0x020B00F4: lambda: state['error'],
                        0x02095E3C: lambda at: scene.log.append(20)})
    screen, events = scene.screen, (c.c_int * 64)()
    for _ in range(shared):
        state.update(now=rng.randrange(4), library=rng.randrange(10), error=rng.randrange(2))
        sprites, strength, language = (few(0, 7), few(0, 8)), few(state['now'], rng.randrange(4)), rng.randrange(6)
        idle = few(0, 0, 0, 1), few(0, 0, 0, 1)
        screen.write(SCENE + 0x7CC8, words(sprites[0])), screen.write(SCENE + 0x7C14, words(sprites[1]))
        screen.write(SCENE + 0x680, words(strength)), screen.write(SAVE + 0x1C60, words(language))
        screen.write(SCENE + 0x688, words(idle[0])), screen.write(SCENE + 0xDB8, words(idle[1]))
        scene.log.clear()
        screen.call(0x02095C2C, SCENE)
        mine = events[:native.wifiSignal(*sprites, strength, state['now'], language, events)]
        if sprites[0] and not any(idle) and native.wifiReports(state['library'], state['error']):
            mine.append(20)
        assert mine == [signed(v) for v in scene.log], (state, sprites, strength, language, idle, mine, scene.log)
        assert screen.word(SCENE + 0x680) == (state['now'] if sprites[0] else strength)
    print(f'Matched {runs:,} runs of {len(addresses)} callbacks of the Wi-Fi scene, {kinds:,} error reports and 1,500 looks at the connection')
