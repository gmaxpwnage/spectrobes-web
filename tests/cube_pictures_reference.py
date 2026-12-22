"""Overlay 6: the pictures of the cube list."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from

from joint_reference import model_files
from screen_harness import Screen

SCENE, ITEMS, TILES, MAP, LETTERS = 0x02240000, 0x02250000, 0x02260000, 0x02270000, 0x02272000
VIEW, SPRITES, TEXT, MODELS, SAVE = SCENE + 0xDEC, SCENE + 0x714, SCENE + 0x4B8, SCENE + 0x7C0, 0x02274000
FILE, COPY = 0x02280000, 0x022C0000
PARTS = (12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64)  # the pointers in the order of the native side
CASES = 4000


def compare_cube_pictures(rom, native, cases=CASES, seed=0x020BFA00):
    rng = Random(seed)
    screen = Screen(rom, 6, SCENE)
    items, texts, files, names, widths = [], [], [], [], []

    def sprite(owner, on, x, y):
        screen.check((owner, on) == (VIEW, 0x07000400))
        items.append((screen.stack(), c.c_int32(x).value, c.c_int32(y).value))
        return ITEMS + 76 * (len(items) - 1)

    def text(to, source, mode, columns):
        texts.append((to, source, mode, columns, *(screen.stack(i) for i in range(5))))

    def width(source, font):
        widths.append(rng.choice((rng.randrange(256), rng.getrandbits(18))))
        return widths[-1]

    skip = lambda *a: 0
    loads = lambda heap, pack_, table, number: files.append(number) or 0x02300000
    name = lambda heap, number, one, to: names.append(number)
    screen.install({0x0201D068: sprite, 0x02020E98: text, 0x02021C3C: width, 0x0201DB2C: loads, 0x0201E184: loads, 0x020234D0: name,
                    0x02023614: name, 0x0201DFE0: skip, 0x02006424: skip, 0x020426A4: skip, 0x020215E4: skip, 0x02022CA0: skip,
                    0x020223B0: skip, 0x02022454: skip, 0x02022D14: skip, 0x02022270: skip, 0x02022310: skip, 0x0201A594: skip,
                    0x0201A3F0: skip, 0x020196C4: skip, 0x0201A188: skip, 0x0202F084: skip, 0x0201FB50: skip, 0x0201A144: skip,
                    0x0201A288: skip, 0x0201A2E0: skip, 0x0201FBD0: lambda *a: COPY,
                    0x02042738: lambda a, b, n: screen.write(b, screen.read(a, n))})
    words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x02089C96, pack('<H', 218))
    out = (c.c_int * 64)()
    screen.write(SPRITES, words(VIEW))
    screen.call(0x020BFA00, SPRITES)
    native.cubeSprites(out)
    layout = [tuple(out[3 * i:3 * i + 3]) for i in range(14)]
    order = [(screen.word(SPRITES + at) - ITEMS) // 76 for at in PARTS]
    assert [items[i] for i in order] == layout, (layout, items)
    assert items[14:] == [layout[10]] * 20 and sorted(order) == list(range(14))
    pointers = [screen.word(SPRITES + at) for at in PARTS]
    for case in range(cases):
        # What is left out of a frame, and the arrow: 020BF62C
        flags = rng.getrandbits(8)
        for at in pointers:
            screen.write(at + 38, b'\0')
        bob = (c.c_uint8 * 2)(rng.randrange(4), rng.randrange(18))
        above = rng.randrange(60, 170)
        screen.write(VIEW + 332, words(flags)), screen.write(VIEW + 368, words(above)), screen.write(SPRITES + 160, bytes(bob))
        screen.write(pointers[12] + 24, words(0x12345678))
        screen.call(0x020BF62C, SPRITES)
        mine = (c.c_uint8 * 14)()
        native.cubeLeftOut(flags & 1, flags & 2, flags & 4, flags & 8, flags & 128, mine)
        assert list(mine) == [screen.read(at + 38, 1)[0] for at in pointers], (flags, list(mine))
        if flags & 128 or not flags & 2:
            y = native.cubeBob(bob)
            assert screen.word(pointers[12] + 24) == (0x12345678 if y == 0x7FFF else above - 28 + y << 16)
        assert screen.read(SPRITES + 160, 2) == bytes(bob)

        # The bubble over a cube: 020BDA90
        cube, unread = rng.randrange(22), rng.randrange(1 << 22)
        screen.write(0x020E0CA0, words(0xFFFFFFFF)), screen.write(SAVE + 5632, words(unread))
        screen.write(VIEW + 351, bytes([rng.randrange(20), cube])), screen.write(VIEW + 356, words(cube % 5, 1))
        screen.write(VIEW + 338, b'\5'), screen.write(VIEW + 354, b'\0\0'), screen.write(VIEW + 339, b'\0'), screen.write(SCENE + 1816, words(TILES))
        screen.write(0x02089C96, pack('<H', 218))
        names.clear()
        screen.call(0x020BDA90, SCENE)
        new = unread >> cube & 1
        native.cubeBubble(new, out)
        x, y = unpack('<2i', screen.read(VIEW + 364, 8))
        assert screen.word(pointers[9] + 8) == out[0] & 0xFFFFFFFF
        for i in range(5):
            place = unpack('<2i', screen.read(pointers[9 + i] + 20, 8))
            right = (256 << 16,) * 2 if i == 1 and not new else (x + out[1 + 2 * i] << 16, y + out[2 + 2 * i] << 16)
            assert place == right, (cube, new, i, place, right)
        # Its files: 020BE848 and the names
        screen.write(MODELS + 1576, words(VIEW)), screen.write(MODELS + 252, bytes(4)), screen.write(MODELS + 272, bytes(4)), screen.write(MODELS + 304, bytes(4))
        files.clear()
        CENTER = 0x020BF3A0
        screen.stubs.pop(CENTER, None)
        screen.write(0x02300000, bytes(64))
        screen.write(CENTER, b'\x1e\xff\x2f\xe1') if case == 0 else None  # returns at once here
        screen.call(0x020BE848, MODELS)
        count = native.cubeFiles(cube, 0, out)
        assert (names, files) == ([out[0]], out[1:count]), (cube, names, files, out[:count])
        files.clear()
        pose = rng.randrange(4)
        for ring in (0, 412):
            for at in range(284, 384, 32):
                screen.write(MODELS + 748 + ring + at, words(ITEMS + 0x8000))
        screen.call(0x020BEDAC, MODELS, rng.randrange(5), pose)
        assert files == out[:native.cubeFiles(-1, pose, out)], (pose, files)

        # The fields of cubes that the player lacks: 020C0D44
        if case % 8 == 0:
            found, map_ = rng.getrandbits(22), rng.randbytes(0x800)
            screen.write(0x020E0CA0, words(found)), screen.write(0x02089F0C, words(MAP)), screen.write(MAP, map_)
            screen.call(0x020C0D44, TEXT)
            mine = (c.c_uint8 * 0x800).from_buffer_copy(map_)
            native.cubeCover(mine, c.c_uint32(found))
            assert screen.read(MAP, 0x800) == bytes(mine)

        # The texts: 020C0454 and the start of a page, 020C0240
        letters = pack('<200H', *(rng.choice((0xFFFE, 5, 6, 7, 9)) for _ in range(200)))
        page = rng.randrange(8)
        index = rng.randrange(3)
        screen.write(LETTERS, letters)
        texts.clear(), widths.clear()
        screen.write(TEXT, words(TILES)), screen.write(TEXT + 600, words(VIEW)), screen.write(VIEW + 353, bytes([page]))
        start = 0
        screen.write(0x020DACD8 + 24 * index + 16, words(LETTERS, 0)), screen.write(TEXT + 48, words(index))
        if index == 2:
            screen.call(0x020C0240, TEXT)
            start = native.cubePage(letters, page)
        else:
            screen.call(0x020C0454, TEXT)
        native.cubeText(index, c.c_uint32(widths[0]), out)
        offset, columns, rows, x, top, high = out[:6]
        assert texts == [(TILES + offset, LETTERS + 2 * start, 0, columns, rows, x, top, 8 * columns, high)], (index, texts, out[:6])

    # The middle of a model: 020BF3A0 on every model file of the cartridge
    centered = moved = 0
    other = Screen(rom, 6, SCENE)
    other.install({0x0201FBD0: lambda *a: COPY, 0x0201FB50: lambda *a: 0, 0x02042738: lambda a, b, n: other.write(b, other.read(a, n))})
    for file in model_files(native, rom)[0]:
        if len(file) > 0x20000 or centered >= 400:
            continue
        set_ = unpack_from('<H', file, 12)[0]
        set_ = unpack_from('<I', file, set_)[0]
        model = set_ + unpack_from('<I', file, set_ + unpack_from('<H', file, set_ + 14)[0] + 12)[0]
        node = rng.randrange(min(file[model + 65], 3) or 1)
        other.write(FILE, file), other.write(COPY, bytes(len(file) + 16)), other.write(SCENE + 0x100, words(FILE))
        other.call(0x020BF3A0, SCENE, SCENE + 0x100, node)
        at = other.word(SCENE + 0x100)
        mine = (c.c_uint8 * (len(file) + 12))()
        size = native.cubeCenter(file, len(file), node, mine)
        assert (at == COPY) == (size > len(file)), (at, size)
        theirs = other.read(at, size)
        assert bytes(mine[:size]) == theirs, [i for i in range(size) if mine[i] != theirs[i]][:8]
        centered, moved = centered + 1, moved + (at == COPY)
    assert centered and moved
    print(f'Matched {cases:,} frames of the cube list with their texts and files, and {centered} centered models')
