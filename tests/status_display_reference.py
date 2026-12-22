"""The status display of a battle in overlay 4: its layout and every callback of its windows, on both sides."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import Screen

LIST, SAVE, UNITS, ITEM, FIGHTER, MAP = 0x02200000, 0x02230000, 0x02240000, 0x02250000, 0x02251000, 0x02252000
NAMES = 0x02254000
TILES = (0x0209A4F0, 0x02098FA8, 0x02099074, 0x0209912C, 0x02099250, 0x0209933C, 0x02099328, 0x02099578, 0x02099884, 0x02099A44, 0x02099ACC, 0x02099A90,
         0x02099CD0, 0x02099C88, 0x0209A490, 0x0209A42C)
PICTURES = (0x02099D98, 0x0209A134, 0x0209A294)
ADDRESSES = TILES + PICTURES
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
signed = lambda v: c.c_int32(v & 0xFFFFFFFF).value


def compare_status_layout(rom, native):
    """020987D8 for every pair of sides, against the native table"""
    screen, made = Screen(rom, 4), []
    screen.stubs.clear()

    def place(kind):
        def add(owner, layer, x, y):
            data = screen.stack(1)
            assert owner == LIST + (0x11E00 if kind != 'tiles' else 0x11DF8)
            assert (kind == 'tiles') == (layer == 8)
            made.extend((screen.stack(), layer, x, y, -2 if kind == 'plain' else -1 if data == SAVE + 0x10D0 else (data - UNITS) // 0x46C))
        return add

    screen.install({0x02021828: lambda a, b: screen.check((a, b) == (2, 0)), 0x02022638: lambda *a: screen.check((*a, screen.stack()) == (0, 0, 4, 2, 9)),
                    0x0201BF34: place('map'), 0x0201C868: place('tiles'), 0x0201BFA8: place('plain'), 0x02020D3C: lambda: None})
    screen.write(0x02089AF4, words(SAVE)), screen.write(LIST + 0x12140, words(UNITS))
    out = (c.c_int * 400)()
    count = native.statusLayout(out)
    for own, foe in ((0, 1), (1, 0)):
        made.clear()
        screen.write(SAVE + 0x10A8 + 36, pack('<HH', own, foe))
        screen.call(0x020987D8, LIST)
        for i in range(4, len(made), 5):
            if made[i] >= 0: made[i] = made[i] - 3 * (own if made[i] // 3 == own else foe) + (0 if made[i] // 3 == own else 3)
        assert made == out[:count], [(i // 5, a, b) for i, (a, b) in enumerate(zip(made, out[:count])) if a != b][:4] or (len(made), count)
    print(f'Matched the {count // 5} places of the battle status display')


def compare_status_display(rom, native, each=600, seed=0x020987D8, only=None):
    rng = Random(seed)
    few = lambda *values: rng.choice(values)
    screen, runs, limit = Screen(rom, 4), 0, 0
    log = screen.events.extend

    def text(buffer, source, mode, columns):
        assert (buffer, mode) == (screen.word(ITEM + 0x2C), 2) and [screen.stack(i) for i in range(5)] == [1, 0, 0, 256, 256]
        if source in (SAVE + 0x164C, SAVE + 0x1662): return log((23, int(source != SAVE + 0x164C), columns))
        if source in (NAMES + 0x44, NAMES + 0x1018, NAMES + 0x1002):
            return log((22, {NAMES + 0x44: 2, NAMES + 0x1018: 3, NAMES + 0x1002: 0}[source], columns))
        assert screen.read(source, 22) == b'\0' * 20 + b'\xff\xff'
        log((20, columns))

    def message(buffer, number, mode, columns):
        assert (buffer, mode) == (screen.word(ITEM + 0x2C), 2) and [screen.stack(i) for i in range(5)] == [1, 0, 0, 256, 256]
        log((21, number, columns))

    def record(bank, number, on):
        screen.write(NAMES + 0x3000 + 78, pack('<H', number & 0xFFFF | 0xFF8 & 8 * number))
        return NAMES + 0x3000

    def upload(channel, buffer, target, size):
        assert (channel, buffer) == (3, screen.word(ITEM + 0x2C))
        log((24, target, size))

    def clear(channel, target, value, size):
        assert (channel, value, size) == (3, 0, 512)
        layer = screen.word(ITEM + 0x14)
        log((28, layer, (target - screen.word(0x02089CF0 + 28 * layer)) // 32))

    screen.install({
        0x02020E98: text, 0x02020E08: message, 0x020420C4: upload, 0x02040290: lambda: None, 0x02042140: clear, 0x020237B8: record,
        0x02022718: lambda bank, number, on, layer: screen.check((bank, on) == (0, 1)) or log((25, number, layer, screen.stack())),
        0x02022048: lambda bank, number, on, layer: screen.check((bank, on) == (0, 1)) or log((26, number, layer, screen.stack())),
        0x02022B60: lambda number: number, 0x02021FFC: lambda bank, number, on, kind: screen.check((bank, on, kind) == (0, 1, 2)) or log((27, number, screen.stack())),
        0x0203B904: lambda: MAP, 0x02012064: lambda which: 99 if limit else 10, 0x02041C90: lambda: screen.check(False)})
    native.statusDisplay.argtypes = [c.c_uint32, c.c_void_p] + [c.c_uint32] * 4 + [c.c_int, c.c_void_p]
    events = (c.c_int * 256)()
    screen.write(0x02089AF4, words(SAVE))
    for i in range(8): screen.write(0x02089CF0 + 28 * i, words(0x06000000 + 0x10000 * i))
    screen.write(NAMES, words(0, NAMES + 0x1000))
    for address in only or ADDRESSES:
        for _ in range(each):
            limit = few(0, 1)
            screen.write(SAVE + 0x10AA, pack('<H', few(0, 1, 2, 2, 0, 1, 3))), screen.write(SAVE + 0x10B2, pack('<H', few(0, 32, 33, 40)))
            screen.write(SAVE + 0x10A8 + 36, pack('<HH', *few((0, 1), (1, 0)))), screen.write(SAVE + 0x10D0, bytes(few(rng.randrange(256), rng.randrange(60)) for _ in range(4)))
            screen.write(SAVE + 0x1B71, bytes([few(rng.randrange(100), 99, 98)])), screen.write(SAVE + 0x164A, pack('<H', few(0, 1)))
            screen.write(SAVE + 0x1679, bytes([0, 0, rng.randrange(9), rng.randrange(9), rng.randrange(100)]))
            for side in range(2):
                at = SAVE + 0x990 + 888 * side
                screen.write(at + 0x314, pack('4b', *(rng.randrange(-3, 4) for _ in range(4))))
                for i in range(3, 7): screen.write(at + 112 * i + 44, pack('<HHH', few(0, 1, 2, 2, 2, 3), 0, few(0, 0, 1, 300)))
            most = few(1, 100, 999, rng.randrange(1, 1200))
            health = few(0, most, rng.randrange(most + 1), rng.randrange(most + 1))
            kind = few(0, 1, 2, 3)
            starting = address in (0x02099CD0, 0x0209A490, 0x0209A42C, 0x02099A90, 0x02099ACC)
            screen.write(FIGHTER, bytes(0x80)), screen.write(FIGHTER + 0x0C, words(NAMES))
            screen.write(FIGHTER + 0x58, pack('<4H', kind, rng.randrange(1, 300), 0, most))
            screen.write(FIGHTER + 0x64, pack('<h', few(health, health, -5) if starting and address != 0x02099CD0 else health))
            item = bytearray(rng.randbytes(0x44))
            data = {0x02099328: SAVE + 0x10D0, 0x0209933C: SAVE + 0x10D0, 0x02099CD0: few(0, FIGHTER, FIGHTER)}.get(address, FIGHTER)
            if address in PICTURES:
                item[0x14:0x18] = words(few(4, 8 % 8))
                item[0x20:0x22] = pack('<H', few(626, 658) if address == 0x02099D98 else 672 + 16 * rng.randrange(6))
            else:
                item[0x1C:0x20] = pack('<HH', *few((23, 19), (1, 1), (27, 17), (1, 5), (25, 15), (3, 7), (16, 3), (23, 3), (6, 19), (13, 19)))
            item[0x2C:0x34] = words(ITEM + 0x100, data)
            item[0x3E:0x40] = pack('<H', few(rng.randrange(most + 1), health, min(health + 1, most)))
            item[0x40] = few(0, 1)
            screen.write(ITEM, bytes(item)), screen.write(ITEM + 0x100, bytes(64)), screen.write(MAP, rng.randbytes(2048))
            screen.next = NAMES + 0x8000
            screen.sizes.clear(), screen.events.clear()
            screen.write(screen.next, rng.randbytes(320))
            ram = (c.c_uint8 * len(screen.ram)).from_buffer_copy(screen.ram)
            count = native.statusDisplay(address, ram, ITEM, SAVE, MAP, screen.next, limit, events)
            screen.call(address, LIST, ITEM)
            theirs = [signed(v) for v in screen.events]
            name = hex(address), item.hex(), kind, health, most
            assert events[:count] == theirs, (name, events[:count], theirs)
            for at, size in ((ITEM, 0x140), (MAP, 2048), (NAMES + 0x8000, 320), (FIGHTER, 0x80)):
                a, b = bytes(ram[at - 0x02000000:at - 0x02000000 + size]), screen.read(at, size)
                assert a == b, (name, hex(at), [(hex(i), a[i], b[i]) for i in range(size) if a[i] != b[i]][:8])
            runs += 1
    print(f'Matched {runs:,} runs of {len(only or ADDRESSES)} callbacks of the battle status display')
