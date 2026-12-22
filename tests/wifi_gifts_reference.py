"""The gifts of the Wi-Fi scene in overlay 11: their files, pictures, texts and the way into the save, on both sides."""
import ctypes as c
from random import Random
from struct import pack, unpack

from wifi_scene_reference import SAVE, SCENE, STACK, WINDOWS, Scene, signed, words

ADDRESSES = (0x0209B834, 0x0209AAFC, 0x0209A678, 0x0209A244, 0x0209B74C, 0x0209A5F0, 0x0209A1D8, 0x02099C50, 0x02099BB0, 0x02099AD8, 0x0209AAD0,
             0x0209B124, 0x0209B164, 0x0209BA98, 0x02099DD0, 0x02099E68, 0x02099F00, 0x02099878, 0x020998D0, 0x02099F98, 0x020999C0, 0x02099A1C)
MODELS, FILE, ROWS, PARTS, WORLD, PALETTE = SCENE + 0x5CC, 0x02270000, 0x02290000, 0x02292000, 0x02294000, 0x02296000
NAMES = {0x7724: 1, 0x778E: 2, 0x7778: 2, 0x7802: 3}
SCRATCH = ((SCENE + 0x7720, 0xE0), (SCENE + 0x7858, 0x36C))  # Records of the ROM's tables, and the models


def compare_wifi_gifts(rom, native, each=150, seed=0x020F4FCC, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    values, bones = {}, {}
    log = lambda *items: scene.log.extend(items)
    species_of = lambda part: (101 + part % 100, part % 3)

    def part_record(bank, number, on, to):
        species, index = species_of(number)
        screen.write(to + 2, pack('<H', species)), screen.write(to + 0x34, pack('<H', index << 1 | 0xF8 * (number & 1)))

    def species_record(bank, species, on, to):
        screen.write(to + 0x4E, pack('<H', 1 + species % 3 | 0xFFF8 * (species & 1)))

    def load(heap, table, names, number):
        if heap == 0:
            assert (table, names, number) == (0x111, 0x222, 0x799)
            return 0x3000000
        assert (heap, table, names) == (1, 0x020F51C8, 0x02069584)
        return 0x1000000 | number

    def draw(buffer, text, colour, width):
        assert (width, screen.stack(), screen.stack(3), screen.stack(4)) == (32, 32, 0xFFFF, 0xFFFF)
        x, y = screen.stack(1), screen.stack(2)
        if buffer == WINDOWS[1]:
            assert (text, colour, x, y) == (SCENE + 0x6E68 + 0x110 * screen.half(SCENE + 0x6E3C), 0, 1, 65)
            return
        assert (buffer, colour) == (0x3000000, 2)
        if screen.half(text) == 0xFFFA and not SCENE <= text < SCENE + 0x8000:
            log(55, screen.half(0x0208A78C), x, y)
        else:
            own = SCENE + 0x76CC + 14 * screen.word(SAVE + 0x1C60)
            log(54, 0 if text == own else NAMES[text - SCENE], x, y)

    def story(buffer, text):
        assert buffer == WINDOWS[1]
        names = [screen.word(at) for at in (0x0208A7B8, 0x0208A7BC)]
        log(56, text, *(NAMES[n - SCENE] if n else -1 for n in names)), screen.write(0x0208A7B8, words(0, 0))

    def store(place, record, on):
        assert (place, on) == (0x777, 1)
        r = unpack('<8H4B2I2H16H', screen.read(record, 64))
        log(57, *r[:10], r[10] & 6, r[11], 0, *r[16:])

    def font(a, b):
        log(*{(2, 0): (52,), (0, 1): (53,)}[a, b])

    def free(heap, what):
        if what == 0x3000000:
            log(62)

    def copy(source, to, size):
        if to != PALETTE + 0x1E0:  # The script stack copies its levels with it.
            return screen.write(to, screen.read(source, size))
        assert size == 30
        log(50, source - 0x500 + 1)

    def picture(bank, attribute, on):
        assert (bank, on) == (3, 1)
        return 0x500 + attribute

    def bone(model, clip, number):
        bones[clip] = signed(number << 16) >> 16

    ok = lambda *a: 1
    scene = Scene(rom, {
        0x020238C8: lambda species, part: species % 97 * 3 + part, 0x02023394: part_record, 0x02023758: species_record, 0x020234D0: lambda *a: None,
        0x02022EAC: lambda species: ROWS + 0x100 * (species % 8), 0x02022E44: lambda species: values['size'], 0x02022684: picture,
        0x02040290: lambda: None, 0x020425E4: copy, 0x0201FB50: free, 0x02022718: lambda bank, species, on, layer: log(51, species), 0x02020D3C: lambda: None,
        0x02021810: font, 0x0201DB2C: load, 0x0201E184: lambda heap, table, names, number: 0x2000000 | number, 0x0201A594: ok, 0x0201A3F0: ok, 0x020196C4: ok,
        0x0201A188: ok, 0x02019DE8: bone, 0x02020E98: draw, 0x0203B770: lambda: 5, 0x02006424: ok, 0x020A4340: story, 0x020127E8: store,
        0x0201269C: lambda species, part: log(58, species, part), 0x020A45F8: lambda: values['full'], 0x02027584: ok, 0x020275C8: lambda zero, number: log(59, number),
        0x020274F8: lambda zero: values['track'], 0x0209A0A0: lambda work, model: log(61), 0x02006CDC: ok, 0x02099A78: lambda work: log(21),
        0x0201FBD0: lambda *a: 0x9000, 0x0201A7DC: ok, 0x02017A2C: ok, 0x02019568: lambda *a: log(60)})
    screen, result, runs = scene.screen, c.c_int(), 0
    native.wifiGifts.argtypes = [c.c_uint32, c.c_void_p, c.c_uint32, c.c_uint32, c.c_void_p, c.c_uint32, c.c_void_p, c.c_void_p]
    screen.write(SCENE + 0x660, words(WORLD)), screen.write(SCENE + 0x6C98, words(FILE)), screen.write(0x02089D14, words(PALETTE)), screen.write(SAVE + 0x1120, words(0x777))
    names = lambda: b''.join(pack('<6HH', *(rng.randrange(1, 200) for _ in range(6)), 0xFFFF) for _ in range(6))

    def clean(write):
        for at, size in SCRATCH:
            write(at, bytes(size))

    for address in only or ADDRESSES:
        for _ in range(each):
            language = rng.randrange(6 if address != 0x0209B74C else 4)
            values.update(size=few(4096, rng.randrange(1, 20000)), full=few(0, 0, 1), track=few(0, 5, 48, 53))
            keys, touched = few(0, 0, 1, 2, 33), few(0, 1)
            scene.input[:2] = keys, touched
            row = rng.randrange(8)
            screen.write(SCENE + 0x4B4, scene.scripts(rng, rng.randrange(1, 6)))
            screen.write(SCENE + 0x7BC8, words(*(few(0, 0x90000 + i) for i in range(117)))), screen.write(SCENE + 0x7BC4, words(few(0, 1)))
            screen.write(SCENE + 0x6E3C, pack('<H', row)), screen.write(SCENE + 0x6E56 + 0x110 * row, bytes([few(1, 2, 3, 4)]))
            number = few(rng.randrange(1, 60), rng.randrange(1, 60))
            file = bytearray(rng.randbytes(256))
            file[1], file[2], file[3] = number, rng.randrange(4) % 3, rng.randrange(3)
            for at in (5, 7, 9):
                file[at:at + 2] = pack('<H', few(rng.randrange(10), rng.randrange(1000), rng.randrange(65536)))
            screen.write(FILE, bytes(file)), clean(screen.write)
            screen.write(SCENE + 0x76C0, bytes([1, number, rng.randrange(3), rng.randrange(3), rng.randrange(100), 0]) + pack('<3H', few(0, 9, 10, 512), few(5, 99, 100), few(1, 12345))
                         + names())
            screen.write(SCENE + 0x7850, words(few(0, 0x3000000), 0)), screen.write(SCENE + 0x77FD, bytes([number])), screen.write(SCENE + 0x7773, bytes([number]))
            species, index = species_of(number)
            screen.write(SCENE + 0x7776, pack('<H', species)), screen.write(SCENE + 0x77A8, pack('<H', index << 1))
            screen.write(SAVE + 0x1C60, words(language)), screen.write(0x02084542, pack('<H', keys)), screen.write(0x0208A7B8, words(0, 0))
            screen.write(SAVE + 0x1478, bytes(few(0, 98, 99, 100, 101) for _ in range(256 + 0x8C)))
            for i in range(8):
                body = [few(0, rng.randrange(1, 0x700), rng.randrange(1, 0x700)) for _ in range(0x4C)]
                screen.write(ROWS + 0x100 * i, pack('<76H', *body))
                screen.write(ROWS + 0x100 * i + 0x98, b''.join(words(few(0, PARTS + 0x100 * k, PARTS + 0x100 * k) if address != 0x0209A678 else PARTS + 0x100 * k, 0, 0, 0) for k in range(3)))
                screen.write(PARTS + 0x100 * i, pack('<76H', *(few(0, rng.randrange(1, 0x700), 0xFFFF if j >= 24 else 7) for j in range(0x4C))))

            def mine(ram, events):
                count = native.wifiGifts(address, ram, SCENE, SAVE, (c.c_int * 5)(keys, touched, values['full'], values['track'], values['size']), ROWS, events, c.byref(result))
                assert count >= 0, hex(address)
                clean(lambda at, data: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + len(data)), list(data)))
                if address in (0x0209AAFC, 0x0209A678, 0x0209A244):  # The buffer of the texts, and the number
                    ram[SCENE + 0x7850 - 0x02000000:SCENE + 0x7854 - 0x02000000] = list(words(0x3000000))
                    if address == 0x0209A244: ram[SCENE + 0x77FC - 0x02000000:SCENE + 0x77FE - 0x02000000] = list(file[:2])
                    clean(lambda at, data: ram.__setitem__(slice(at - 0x02000000, at - 0x02000000 + len(data)), list(data)))
                return count, result.value

            def theirs():
                bones.clear()
                value = screen.call(address, STACK, SCENE)
                for slot, at in enumerate((MODELS + 0x728C, MODELS + 0x7440)):
                    if not screen.word(at + 0xFC):
                        continue
                    log(40, slot, screen.word(at + 0xFC) & 0xFFFFFF, screen.word(at + 0x110) & 0xFFFFFF, *(screen.word(at + 0x10 + 4 * i) for i in range(3)),
                        *(screen.word(at + 0x40 + 4 * i) for i in range(3)))
                    for i in range(4):
                        clip = at + 0x114 + 0x20 * i
                        if screen.word(clip + 0x1C):
                            log(41, slot, i, screen.word(clip + 0x1C) & 0xFFFFFF, bones.get(clip, -1), screen.word(clip + 0x18))
                clean(screen.write)
                return value

            scene.compare(theirs, mine, (hex(address), values, number, language))
            runs += 1
    print(f'Matched {runs:,} runs of {len(only or ADDRESSES)} callbacks of the Wi-Fi gifts')
