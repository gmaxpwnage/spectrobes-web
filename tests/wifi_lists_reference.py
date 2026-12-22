"""The lists and menus of the Wi-Fi scene in overlay 11, the points of the week and the player's code, on both sides."""
import ctypes as c
import datetime
from random import Random
from struct import pack

from wifi_scene_reference import SAVE, SCENE, STACK, WINDOWS, Scene, signed, words

ADDRESSES = (0x0209DA7C, 0x0209D79C, 0x0209D2D8, 0x0209BA30, 0x020977B8, 0x02097390, 0x02098844, 0x020A1944, 0x02098518, 0x020A175C,
             0x02098420, 0x020A16B4, 0x02097350, 0x02097370, 0x020983C8, 0x02098B90)
COURSES = 0x02280000


def compare_wifi_lists(rom, native, each=400, seed=0x020F4BD4, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    held = [0]
    which = {address: side for side, address in WINDOWS.items()}

    def heading(buffer, text):
        assert buffer == WINDOWS[1]
        code = screen.word(0x0208A7B8)
        scene.log.extend((35 if code else 20, text)), screen.write(0x0208A7B8, words(0))

    def draw(buffer, text, zero, width):
        assert (zero, width, screen.stack(), screen.stack(3), screen.stack(4)) == (0, 32, 32, 0xFFFF, 0xFFFF)
        text = text - SCENE if text < COURSES else 1_000_000 + (text - COURSES - 22) // 256
        scene.log.extend((31, which[buffer], text, screen.stack(1), screen.stack(2)))

    def queue(channel, to, source, size):
        assert channel == 7
        if scene.log[-2:] == [34, 2]:  # The colour goes back before the rows are shown.
            del scene.log[-2:]
        scene.log.extend((33, which[source]))

    scene = Scene(rom, {
        0x020A4340: heading, 0x02020E98: draw, 0x02006424: queue, 0x02042598: lambda value, to: scene.log.extend((32, which[to])),
        0x020215E4: lambda colour: scene.log.extend((34, colour)), 0x020A4520: lambda: 1, 0x0203B7C4: lambda: 1, 0x02040290: lambda: None,
        0x020232B4: lambda bank, row, on: screen.check((bank, on) == (0, 1)) or COURSES + 256 * row, 0x02011058: lambda: held[0],
        0x020A7440: lambda to: None, 0x020A3FF0: lambda source, to: None, 0x02048ED4: lambda: 0, 0x02048EF0: lambda on: scene.log.append(36)})
    screen, result, runs = scene.screen, c.c_int(), 0
    native.wifiLists.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32] + [c.c_void_p] * 3
    for i in range(20):
        screen.write(SCENE + 0x6EAA + 0x110 * i, b'\xFF\xFF')
    for address in only or ADDRESSES:
        for _ in range(each):
            count, menu = rng.randrange(1, 9), address in (0x02098518, 0x020A175C)
            held[0] = few(0, 0, 1)
            x = few(rng.randrange(256), 8, 7, 207, 208, 100, 47, 48, 208, 245, 250, 255)
            y = few(rng.randrange(192), rng.randrange(192), 0, 24, 25, 29, 40, 44, 45, 46, 50, 68, 88, 96, 116, 144, 145, 155, 170, 171)
            scene.input[:] = [few(0, 0, 0, 1, 2, 0x40, 0x80, 0xC0, 0x41, 0x81, 3), few(0, 1), x, y, 0, 1, 0]
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6)))
            screen.write(SCENE + 0x7BC8, words(*(few(0, 0x90000 + i, 0x90000 + i) for i in range(117))))
            screen.write(SCENE + 0x6E3C, pack('<2H', rng.randrange(count), count))
            screen.write(SCENE + 0x7DA0, pack('<4H', rng.randrange(4), rng.randrange(4), few(0, 5, 299, 300, 301), few(0, 1)))
            screen.write(SCENE + 0x7BC4, words(few(0, 1)))
            points = few(rng.randrange(100), rng.randrange(1300), 0, 9, 10, 100)
            screen.write(SAVE + 0x1C04, pack('<H', points)), screen.write(SAVE + 0x1C1C, words(few(0, 1))), screen.write(SAVE + 0x1C60, words(rng.randrange(6)))
            for i in range(20):
                screen.write(SCENE + 0x6E56 + 0x110 * i, bytes([rng.randrange(4 if address == 0x0209DA7C else 5)]))
                screen.write(SCENE + 0x6F4C + 0x110 * i, bytes([few(0, 5, points & 255, rng.randrange(100), rng.randrange(256))]))
            screen.write(SAVE + 0x1B7D, rng.randbytes(7)), screen.write(SAVE + 0x1B84, words(*(rng.randrange(few(100, 1 << 20, 1 << 32)) for _ in range(7))))
            screen.write(0x02084542, pack('<H', scene.input[0]))

            def mine(ram, events):
                count = native.wifiLists(address, ram, SCENE, SAVE, (c.c_int * 5)(*scene.input[:4], held[0]), events, c.byref(result))
                assert count >= 0, hex(address)
                return count, result.value

            scene.compare(lambda: screen.call(address, STACK, SCENE), mine, (hex(address), held, points))
            runs += 1
    if only:
        return

    # The player's code
    scene = Scene(rom)
    screen, out = scene.screen, (c.c_uint16 * 18)()
    for _ in range(200):
        code = bytes(rng.choice(b'0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ') for _ in range(15))
        screen.write(0x02260000, code + b'\\0')
        screen.call(0x020A3FF0, 0x02260000, 0x02260100)
        native.wifiCode(code, out)
        assert bytes(out) == screen.read(0x02260100, 36), code

    # The points of the week, with the game's own calendar
    today, state = (c.c_uint32 * 4)(), (c.c_uint32 * 8)()
    screen_date = lambda date, time: screen.write(date, words(*today)) or 0
    scene = Scene(rom, {0x0204A018: screen_date, 0x020A4550: scene_end(lambda: scene)})
    screen, paid = scene.screen, 0
    first = datetime.date(2006, 1, 1)
    for i in range(1500):
        date = first + datetime.timedelta(rng.randrange(9000))
        last = date - datetime.timedelta(rng.randrange(-9, 15))
        week = lambda d: (d.year - 2000, d.month, d.day, d.isoweekday() % 7)
        today[:] = week(date)
        award, points, extra = i % 2, few(0, 50, 69, 70, 89, 90, 98, 99, 100, 120), few(0, 0, 1, 5)
        state[:] = (*week(last), extra, points, 0, 0)
        screen.write(SAVE + 0x1C04, pack('<2H', points, 0)), screen.write(SAVE + 0x1C08, words(*week(last), extra)), screen.write(SAVE + 0x1C60, words(0))
        screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6))), screen.write(0x02260000, bytes(32))
        screen.write(SCENE + 0x7BC8 + 4 * 63, words(1))
        ram = (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram)
        native.wifiBonus(today, state, ram, SCENE, award)
        screen.call(0x020A0324 if award else 0x020A04F8, STACK, SCENE)
        assert list(state[:4]) + [state[4]] == [screen.word(SAVE + 0x1C08 + 4 * k) for k in range(5)], (date, last, points, list(state))
        assert state[5] == screen.half(SAVE + 0x1C04), (date, last, points, extra)
        assert bytes(ram[0x2004B4 - 0:0x2004B4 + 0x88]) == screen.read(STACK, 0x88), (date, last, points, extra)
        if award:
            assert (state[6], state[7]) == (screen.half(0x0208A78C), screen.half(0x0208A78E)), (points, extra)
        paid += award
    print(f'Matched {runs:,} runs of {len(ADDRESSES)} callbacks of the Wi-Fi lists, 200 codes and 1,500 visits with {paid} awards')


def scene_end(scene):
    return lambda x, y, text: scene().screen.write(x, bytes(2)) or scene().screen.write(y, bytes(2))
