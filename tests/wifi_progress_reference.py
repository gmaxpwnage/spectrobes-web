"""The transfers of the Wi-Fi scene in overlay 11: setups, waits, failures, the counter and the bar, on both sides."""
import ctypes as c
from random import Random
from struct import pack

from wifi_scene_reference import LINK, SAVE, SCENE, STACK, Scene, signed, words

ADDRESSES = (0x020A06E8, 0x020A07DC, 0x020A08D4, 0x020A0DC8, 0x020A0FD4, 0x020968A8, 0x0209CC94, 0x02096D10, 0x0209FAD8, 0x0209C650, 0x0209C368,
             0x0209E48C, 0x020965C8, 0x02096DA4, 0x020A0C74, 0x020A0B24, 0x020A09C8, 0x020A1630, 0x0209ECEC, 0x0209F7F8, 0x02096BC8, 0x0209F9A4)
MAP, COUNTER, MODEL = 0x02260000, 0x02260000 + 0x4D0, 0x02262000
MESSAGES = 0x020F4E44


def compare_wifi_progress(rom, native, each=250, seed=0x020F49D0, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    values = {}

    def upload(sent, size):
        screen.write(sent, words(values['sent'])), screen.write(size, words(values['all']))

    def find(work, name):
        row = screen.half(SCENE + 0x6E3C)
        assert (work, name) == (SCENE + 0x1F08, SCENE + 0x6E41 + 0x110 * row)
        return values['size'] & 0xFFFFFFFF

    def records(work, source, count):
        assert (work, source, count) == (SCENE + 0x5CC, SCENE + 0x63E4, screen.word(SCENE + 0x6C90) >> 8)
        scene.log.append(26)

    scene = Scene(rom, {
        0x020B72E0: upload, 0x020A5E7C: find, 0x0209E61C: records, 0x020A45F8: lambda: values['full'],
        0x020A4340: lambda buffer, text: scene.log.extend((20, text)), 0x02099A78: lambda work: scene.log.append(21),
        0x02042140: lambda *a: scene.log.append(23), 0x020075EC: lambda handler, on: screen.check((handler, on) == (0x020A3D44, 1)) or scene.log.append(24)})
    screen = scene.screen
    result, state, counter = c.c_int(), (c.c_int * 12)(), (c.c_uint16 * 16)()
    native.wifiProgress.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32] + [c.c_void_p] * 5
    screen.write(SCENE + 0x65C, words(SCENE + 0x53C, MODEL)), screen.write(0x02089E9C, words(MAP))
    codes = (0, 20101, 20108, 20110, 23001, 31001, 50001, 51103, 51201, 52001, 52300, 80430, 99999, 400, 500, 600)
    amounts = lambda: few(0, 1, rng.randrange(100), rng.randrange(100_000), rng.randrange(9_999_999))
    runs = 0
    for address in only or ADDRESSES:
        for _ in range(each):
            scene.input[6] = few(0, 0, 1)
            total = amounts()
            done = min(few(amounts(), total, total * rng.randrange(101) // 100), total)
            values.update(size=-1 if done == 0 and scene.input[6] and few(0, 1) else total, sent=done, all=total, full=few(0, 1))
            scene.error = -few(*codes), few(0, 1, 2, 5, 6)
            row, kind = rng.randrange(20), rng.randrange(6)
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6))), screen.write(SCENE + 0x53C, scene.scripts(rng, rng.randrange(5)))
            screen.write(LINK, scene.scripts(rng, rng.randrange(5)))
            screen.write(SCENE + 0x7BC8, words(*(few(0, 0, 0x90000 + i) for i in range(117))))
            screen.write(SCENE + 0x7DA0, pack('<H', few(0, 1, 59, 60, 61))), screen.write(SCENE + 0x7DAC, words(done))
            screen.write(SCENE + 0x6E3C, pack('<H', row)), screen.write(SCENE + 0x6E56 + 0x110 * row, bytes([kind]))
            screen.write(SAVE + 0x1C60, words(rng.randrange(6)))
            keys = few(0, 0, 1, 2, 3)
            screen.write(0x02084542, pack('<H', keys)), screen.write(COUNTER, rng.randbytes(32))
            values_ = [few(0, 1, 1), few(*codes), few(1, 2, 2, 3, 3), few(0, 1, 2, 5, 6), few(0, 0, 0x020F1234), few(0, 1), done, done, max(total, 1), few(0, 1, 2)]
            state[:] = values_ + [1, 0]
            screen.write(SCENE + 0x688, words(*values_[:5])), screen.write(SCENE + 0x63DC, words(values_[5])), screen.write(SCENE + 0x6D4C, words(values_[6]))
            screen.write(0x02089B30, words(values_[7], values_[8])), screen.write(0x02089B10, words(values_[9]))
            screen.write(SCENE + 0x6C90, words(rng.randrange(20) << 8, 0, 0x02271000)), screen.write(SCENE + 0x6D48, words(0x1234))
            screen.write(MODEL + 0x154, words(7)), screen.write(0x0208A78C, pack('<H', 0xEEEE)), screen.write(SCENE + 0x6E34, words(0))
            counter[:] = [screen.half(COUNTER + 2 * i) for i in range(16)]
            events = (c.c_int * 1024)()
            inputs = (c.c_int * 9)(keys, scene.input[6], *scene.error, values['size'], kind, values['sent'], values['all'], values['full'])

            def mine(ram, events):
                count = native.wifiProgress(address, ram, SCENE, SAVE, inputs, state, counter, events, c.byref(result))
                assert count >= 0, hex(address)
                mine.events, out, skip = [], [], 0
                raw = events[:count]
                i = 0
                sizes = {1: 3, 2: 5, 3: 2, 4: 6, 5: 4, 6: 3, 7: 2, 8: 2, 9: 2, 13: 2, 20: 2, 22: 2}
                mine.code = 0xEEEE
                mine.model, mine.taken = 7, False
                put = lambda at, v: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + 4), list(words(v)))
                while i < count:
                    size = sizes.get(raw[i], 1)
                    if raw[i] == 13: mine.code = raw[i + 1]
                    elif raw[i] == 22: mine.model = raw[i + 1]
                    elif raw[i] == 25:
                        put(SCENE + 0x6D5C, 0x02271000), put(SCENE + 0x6D60, 0x1234)
                    else: out += raw[i:i + size]
                    if raw[i] == 26: ram[SCENE + 0x6E3E - 0x02000000] = screen.read(SCENE + 0x6C91, 1)[0]; ram[SCENE + 0x6E3F - 0x02000000] = 0
                    i += size
                events[:len(out)] = out
                put(SCENE + 0x688, state[0]), put(SCENE + 0x68C, state[1]), put(SCENE + 0x694, state[3]), put(SCENE + 0x698, state[4])
                put(SCENE + 0x6E34, state[11] if state[10] else screen.word(MESSAGES + 4 * state[11]))
                if address == 0x0209C650:  # The library reads these for the file.
                    put(SCENE + 0x63D0, row), put(SCENE + 0x6C94, SCENE + 0x6E41 + 0x110 * row)
                return len(out), result.value

            scene.compare(lambda: screen.call(address, STACK, SCENE), mine, (hex(address), values, values_, scene.error, keys, kind))
            assert bytes(counter) == screen.read(COUNTER, 32), (hex(address), values, bytes(counter).hex(), screen.read(COUNTER, 32).hex())
            assert screen.half(0x0208A78C) == mine.code and screen.word(MODEL + 0x154) == mine.model, (hex(address), mine.code, mine.model)
            runs += 1

    if not only:
        scene = Scene(rom)
        screen, got = scene.screen, (c.c_uint8 * 0x110)()
        source = 0x02271000
        for count in list(range(5)) + [20] * 5:
            file = rng.randbytes(256 * 20)
            before = rng.randbytes(0x110 * 20)
            screen.write(source, file), screen.write(SCENE + 0x6E40, before)
            screen.call(0x0209E61C, SCENE + 0x5CC, source, count)
            after = screen.read(SCENE + 0x6E40, 0x110 * 20)
            for i in range(20):
                got[:] = before[0x110 * i:0x110 * (i + 1)]
                if i < count:
                    native.wifiRecord(file[256 * i:256 * (i + 1)], got)
                assert bytes(got) == after[0x110 * i:0x110 * (i + 1)], (count, i)
    print(f'Matched {runs:,} runs of {len(only or ADDRESSES)} transfer callbacks of the Wi-Fi scene and 110 records')
