"""Overlay 5, 020A1E84 and 020A25D0: the page of a stored Spectrobe with the keyboard for its name, and back to the list."""
import ctypes as c
from random import Random
from struct import pack

import items_scene_reference as items
from items_scene_reference import A, B, Items, key, rest, tap
from lab_scene_reference import Lab
from scene_harness import SAVE

LIST, L, X = 0x02073F84, 512, 2048
NOTHING = 0x021F8000
OK, EXIT = (232, 135), (238, 18)


class Rename(Items):
    START, FRAME, SIZE = 0x020A1E84, 0x020A25D0, 13760

    def __init__(self, rom, place):
        Lab.__init__(self, rom, 5)
        self.argument, self.place = 3, place

    def install(self, stubs=()):
        for sound in 0x02033774, 0x020336E8, 0x020336D0, 0x020AF178, 0x020AF210:
            self.stubs[sound] = lambda *a: 0
        send = self.stubs[0x02006424]

        def send_sheet(channel, to, a, n):
            """Some sheets of keys are shorter than what the screen sends. Nothing shows the rest: zeros here."""
            size = min(self.sizes.get(a, n), n) if n in (4096, 12288) else n
            send(channel, to, a, size)
            if size < n:
                send(channel, to + size, NOTHING, n - size)
        self.stubs[0x02006424] = send_sheet
        super().install(stubs)

    def frame(self, down, x, y, keys, new):
        self.write(items.PEN + 40, pack('<2H', x, y))  # where the keyboard looks
        super().frame(down, x, y, keys, new)

    def write(self, at, data):
        super().write(at, data)
        if at == SAVE:
            super().write(SAVE + items.CHOSEN, pack('<I', 0x021C0000 + 64 * self.place))


def letters(*places):
    return sum((tap(x, y, 2, 3) for x, y in places), [])


# The species, its color and part, the length of its name, and what the player does
VISITS = {
    'a child': (7, 1, 0, 5, letters((40, 96), (72, 112), (152, 128)) + key(B) + key(16) + key(A) + key(128) + key(A) + tap(*OK)),
    'grown': (105, 0, 1, 6, [(0, 0, 0, L)] * 6 + rest(4) + letters((56, 96), (56, 96)) + key(X) + key(A) + tap(80, 175) + key(X) + key(X) + key(X) + tap(*EXIT)),
    'evolved': (221, 2, 2, 0, letters((104, 96)) + key(B) + tap(*OK) + letters((36, 128), (104, 112), (220, 96), (44, 144), (90, 112)) + key(A) + tap(*OK)),
    'special': (224, 1, 1, 3, [(0, 0, 0, 256)] * 5 + key(64) + key(32) + key(A) + key(A) + key(A) + key(A) + key(A) + tap(*OK)),
}


def compare_rename_scene(rom, native, part=slice(None)):
    for name, (species, color, piece, size, steps) in list(VISITS.items())[part]:
        random, place = Random(name), 5
        boxes = bytearray((bytes(32) + b'\xff\xff' + bytes(30)) * 256)
        r = bytearray(64)
        r[:14] = pack('<7H', species, 45, 120, 0, 77, 0, 208)
        r[16:20] = bytes((color, 23, 1 | piece << 1, 0))
        r[32:48] = pack('<8H', *([0x21 + random.randrange(40) for _ in range(size)] + [0xFFFF] * 8)[:8])
        boxes[64 * place:64 * place + 64] = r
        scene = Rename(rom, place)
        scene.boxes = bytes(boxes)
        items.play(rom, native, scene, lambda _: native.gameOpenRename(place), {name: (items.things(1), steps, LIST)}, 1500, scene.boxes)
        ours = bytes((c.c_uint8 * 0x4000).from_address(native.gameBoxes()))
        theirs = scene.read(scene.word(SAVE + 0x1120), 0x4000)
        assert ours == theirs, (name, 'storage', ours[64 * place:][:64].hex(), theirs[64 * place:][:64].hex())
    print('The page of a stored Spectrobe: both screens and the 3D commands match')
