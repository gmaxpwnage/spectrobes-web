"""The Wi-Fi scene's setup, frames, storage steps and film player in overlay 11, with decoder and devices as stubs."""
import ctypes as c
from random import Random
from struct import pack, unpack

from wifi_scene_reference import LINK, SAVE, SCENE, STACK, WINDOWS, Scene, words

SETUP = (0x020A2398, 0x020A2424, 0x020A3904, 0x020A3CB8, 0x020A3DA8, 0x020A4694, 0x020A4738, 0x020A4768, 0x020A7F94, 0x020A7F40, 0x020A7FB8,
         0x020A7C7C, 0x020A7D28, 0x020A7E30, 0x020A7E98, 0x020A7F24, 0x020A7CC8, 0x020A7D6C)
ADDRESSES = SETUP
FILM = SCENE + 0x6790
FADES = {3: 0x020A507C, 4: 0x020A52FC, 5: 0x020A502C, 6: 0x020A52A0, 7: 0x020A5168}


def machine(rom, stubs):
    scene = Scene(rom, stubs)
    arm = scene.screen.arm
    mapped = lambda at: any(a <= at <= b for a, b, _ in arm.mem_regions())
    for page in (0x04000000, 0x027FF000):
        if not mapped(page): arm.mem_map(page, 0x1000)
    return scene


def compare_wifi_system(rom, native, each=200, seed=0x020F4D38, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    values = {}
    log = lambda *items: scene.log.extend(items)

    def free(heap, what):
        for at, tag in ((SAVE + 0x1120, 38), (SCENE + 0x6C98, 40), (0x02089B24, 36)):
            if what and what == screen.word(at):
                assert heap == (tag == 40)
                return log(tag)
        assert heap == 0 and what in WINDOWS.values()

    def allocate(heap, size, name):
        assert (heap, size) == (0, 0x8000)
        if name == 0x020F51E8: log(30)
        return {0x020F51E8: WINDOWS[1], 0x020F5200: WINDOWS[0]}[name]

    def stored(at, count, on):
        assert (at, on) == (screen.word(SAVE + 0x1120), 1)
        log(37, count)

    scene = machine(rom, {
        0x02020D3C: lambda: values['address'] == 0x020A7F24 and log(42), 0x02021810: lambda a, b: screen.check((a, b) == (0, 1)), 0x0201FB50: free, 0x0201FBD0: allocate,
        0x020075EC: lambda *a: log(32), 0x0200770C: lambda: None, 0x0201FD5C: lambda: None, 0x0201E7EC: lambda: None,
        0x0201E56C: lambda *a: screen.check(a == (255, 0xFFFF, 255, 0xFFFF)) or log(31), 0x020A5E3C: lambda *a: log(33), 0x020A5320: lambda *a: None, 0x020A6ED4: lambda *a: None,
        0x0201CF04: lambda work: screen.check(work == SCENE + 0x7DC8), 0x0201CE48: lambda work: None, 0x0201CC70: lambda work: log(34),
        0x020198A4: lambda work: screen.check(work == SCENE + 0x7DD4), 0x02019B7C: lambda work: None, 0x0202E934: lambda: log(35),
        0x020165B0: stored, 0x02015200: lambda zero: log(39), 0x02020054: lambda *a: log(41), 0x02006CDC: lambda heap: None,
        0x02015490: lambda: values['storage'], 0x020142A8: lambda: values['storage']})
    screen, result, runs = scene.screen, c.c_int(), 0
    native.wifiSystem.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32] + [c.c_void_p] * 3
    for address in only or SETUP:
        for _ in range(each):
            values.update(address=address, storage=rng.randrange(4))
            frame, dark, texts = rng.randrange(1 << 32), few(rng.randrange(17), 1, 15), few(0, 1)
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6))), screen.write(LINK, scene.scripts(rng, rng.randrange(5)))
            screen.write(SCENE + 0x5CC, words(few(0, 1))), screen.write(0x02089C10, rng.randbytes(0xE0)), screen.write(SCENE + 0x7F24, pack('<H', dark))
            screen.write(SCENE + 0x668, words(*((WINDOWS[1], WINDOWS[0]) if texts else (0, 0)))), screen.write(SCENE + 0x6C98, words(few(0, 0x9000)))
            screen.write(SAVE + 0x1120, words(few(0, 0x9100))), screen.write(0x02089B24, words(few(0, 0x9200))), screen.write(0x02089B30, words(5))
            screen.arm.mem_write(0x027FFC3C, words(frame)), screen.arm.mem_write(0x04000304, pack('<H', rng.randrange(65536)))
            held = {38: screen.word(SAVE + 0x1120), 40: screen.word(SCENE + 0x6C98), 36: screen.word(0x02089B24)}

            def mine(ram, events):
                put = lambda at, v: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + 4), list(words(v)))
                count = native.wifiSystem(address, ram, SCENE, (c.c_int * 2)(c.c_int32(frame).value, values['storage']), events, c.byref(result))
                assert count >= 0, hex(address)
                out, i = [], 0
                while i < count:
                    size = {1: 3, 9: 2, 37: 2}.get(events[i], 1)
                    if events[i] == 38: put(SAVE + 0x1120, 0)
                    if events[i] == 40: put(SCENE + 0x6C98, 0)
                    if events[i] == 30: put(SCENE + 0x668, WINDOWS[1]), put(SCENE + 0x66C, WINDOWS[0])
                    if held.get(events[i], 1): out += events[i:i + size]
                    i += size
                events[:len(out)] = out
                return len(out), result.value

            def theirs():
                value = screen.call(address, STACK, SCENE)
                assert address != 0x020A7C7C or not screen.word(0x02089B24)
                return value

            scene.compare(theirs, mine, (hex(address), values, frame, dark))
            runs += 1
    print(f'Matched {runs:,} runs of {len(only or SETUP)} system callbacks of the Wi-Fi scene')


def compare_wifi_films(rom, native, films=40, seed=0x020F4DA4):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    values, buffers = {}, (0x02260000, 0x02280000)
    log = lambda *items: scene.log.extend(items)

    def allocate(heap, size):
        assert heap == 0x02084500 and size == screen.word(FILM + 0x80) * 256
        values['buffers'] += 1
        return buffers[values['buffers'] - 1]

    def block(tag):
        def call(address, other):
            at, size = (other, 256) if tag == 2 else (address, other)
            channel = int(at >= buffers[1])
            if tag == 3 and size != 256:  # Both buffers at the start of the sound
                return screen.check((at, size) == (buffers[channel], 256 * screen.word(FILM + 0x80)))
            log(tag, channel, (at - buffers[channel]) // 2)
        return call

    def channel(number, one, buffer, last):
        assert (one, last, buffer, screen.stack(), screen.stack(2), screen.stack(3)) == (1, 1, buffers[number], 0, 127, 0)
        values['sound'].append((screen.stack(4), screen.stack(1), screen.stack(5)))

    def present(stream, bank, width):
        assert width == 256
        log(6, bank)

    none = lambda: None
    scene = machine(rom, {
        0x020336E8: lambda on: None, 0x020336D0: none, 0x020014DC: lambda *a: screen.check(a[2:] == (4, 0)) or 0x9000, 0x02001348: lambda s: values['channels'],
        0x0200136C: lambda s: values['sample'], 0x02001324: lambda s: values['video'], 0x02007114: allocate, 0x02006E08: lambda *a: None, 0x02041520: lambda t: None,
        0x02040F50: lambda: 1000, 0x020412F4: lambda timer, low, high, period: values.update(period=period), 0x02006CDC: lambda heap: None,
        0x020012F4: lambda s: int(values['packet']), 0x020012C4: lambda s: log(1), 0x02001240: lambda s: values['blocks'], 0x02001210: lambda s, to: block(2)(s, to),
        0x020402E0: block(3), 0x02042598: lambda zero, to, size: screen.check((zero, size) == (0, 256 * screen.word(FILM + 0x80))), 0x02042ED0: lambda *a: None,
        0x02042DEC: channel, 0x02042F28: lambda zero, first, period, call: screen.check(first == period and call == 0x020A55E8) or values.update(alarm=period),
        0x02042FDC: lambda *a: None, 0x020434D0: lambda on: values['address'] == 0x020A48B4 and log(4), 0x02001264: lambda s: log(5), 0x02001294: present,
        0x02042F6C: lambda *a: None, 0x02042EA4: lambda *a: None, 0x02006E44: lambda heap, what: values['freed'].append(what), 0x02001390: lambda s: values['freed'].append(s),
        0x0204125C: lambda t: None, 0x02040290: none, 0x0203D6F8: lambda *a: None, 0x0203D690: lambda *a: None, 0x0201E51C: none, 0x0201FD5C: none, 0x0200667C: none,
        0x0203A024: lambda mode, a, b: values.update(mode=mode), 0x0203AA48: lambda layer: None, 0x020075EC: lambda *a: None})
    screen, native_info, out, events = scene.screen, (c.c_uint * 6)(), (c.c_int * 15)(), (c.c_int * 1024)()
    native.filmStep.argtypes = [c.c_int] * 4 + [c.c_uint32, c.c_void_p, c.c_void_p]
    done = lambda: screen.half(STACK + 4)

    def original(address, *args):
        values['address'] = address
        screen.write(STACK, scene.scripts(rng, 0)), screen.write(STACK + 4, pack('<H', 0))
        return screen.call(address, *(args or (STACK, SCENE)))

    def state(answer):
        word = lambda at: screen.word(FILM + at)
        return [answer, word(0x5C), word(0x60), word(0x64), word(0x7C), word(0x80), word(0x90), word(0x94), word(0x98), word(0x9C), screen.half(FILM + 0xD2),
                screen.word(0x020F809C), screen.word(0x020F3FCC), screen.half(0x02089C7C), screen.half(0x02089CEC)]

    # The native player starts anew, and the original's memory with it.
    frames, checks, lid = 0, 0, lambda on: screen.arm.mem_write(0x04000304, pack('<H', 0x8202 | on))
    native.filmStep(7, 1, 1, 0, 0, out, events)
    screen.write(FILM, bytes(0xE0)), screen.write(0x02089C10, bytes(0xE0))
    screen.write(0x020F3FCC, words(out[12])), screen.write(FILM + 0x94, words(out[7])), screen.write(FILM + 0xD2, pack('<H', out[10]))
    for number in range(films):
        fixed = number < 4
        on = 1
        values.update(channels=1 + number % 2, sample=48000 if fixed else few(8000, 16000, 22050, 32000, 44100, 48000), video=(24 if fixed else rng.randrange(10, 31)) << 16,
                      buffers=0, sound=[], freed=[], packet=True, blocks=0)
        lid(on)
        screen.write(FILM + 0x8C, words(values['channels']))
        native.filmStep(7, on, 1, 0, 0, out, events), original(FADES[7])
        assert out[13:] == state(0)[13:]
        original(0x020A4E10)
        assert done() == 1
        native.filmBegin(values['channels'], values['sample'], values['video'], on, native_info)
        assert values['period'] == native_info[0], (values, native_info[:])
        capacity, per = screen.word(FILM + 0x80), screen.word(FILM + 0x60)
        length, faded = rng.randrange(6, 60), 0
        for frame in range(length + 3):
            values['packet'], values['blocks'] = frame < length, rng.randrange(per + 1)
            written = screen.word(FILM + 0x64)
            used = max(0, written - rng.randrange(capacity - per)) if screen.word(FILM + 0x90) else 0
            screen.write(0x020F80A8, words(used, 0)), screen.write(0x020F8094, words(1))
            what = 1 if screen.word(0x020F3FCC) == 0 else few(1, 2)
            values['mode'] = 0
            original(0x020A51D8 if what == 1 else 0x020A50E4)
            native.filmStep(what, on, 1, 0, 0, out, events)
            assert out[:] == state(values['mode']), (values, what, out[:], state(values['mode']))
            if rng.randrange(6) == 0: on ^= 1
            lid(on)
            scene.log.clear()
            original(0x020A48B4)
            count = native.filmStep(0, on, values['packet'], values['blocks'], used, out, events)
            assert out[:] == state(done()) and events[:count] == scene.log, (values, frame, used, out[:], state(done()), events[:count], scene.log)
            frames += 1
        if values['sound']:
            assert values['sound'] == [(native_info[1], native_info[2], native_info[4 + i]) for i in range(2)] and values['alarm'] == native_info[3], (values, native_info[:])
            checks += 1
        original(0x020A4820)
        assert sorted(values['freed']) == sorted((*buffers, 0x9000))
        for what, times in ((few(3, 4), 1), (few(5, 6), 16)):
            for _ in range(times):
                original(FADES[what]), native.filmStep(what, on, 1, 0, 0, out, events)
                expected = state(done() if times > 1 else 0)
                assert out[:] == expected, (what, out[:], expected)
    assert checks > films // 2
    print(f'Matched {frames:,} frames of {films} films of the Wi-Fi scene and {checks} setups of the sound')
