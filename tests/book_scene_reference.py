"""Overlay 3, 020A2E94 and 020A27CC: the picture book as a whole. The original scene runs with the cartridge's files and
the app beside it. After each frame the colors, tiles, maps, sprites and display registers of both screens are the same."""
import ctypes as c
from random import Random
from struct import pack

from scene_harness import KEYS, PEN, SAVE, Compared, Machine


class Scene(Machine):
    def __init__(self, rom):
        super().__init__(rom, 3)
        nothing = lambda: 0
        self.stubs.update(dict.fromkeys((0x020A4498, 0x020A263C, 0x020A4070, 0x020A3FF4), nothing))
        self.install()

    def start(self, known, owned, last):
        self.clean()
        self.write(SAVE + 0x157C, pack('<3I', *known)), self.write(SAVE + 0x155C, owned)
        self.write(SAVE + 0x1BFD, bytes((last[0], last != (0, 0, 0)))), self.write(SAVE + 0x1C00, pack('<2h', *last[1:]))
        self.work = self.take(0x11ED0)
        self.call(0x020A2E94, self.work, count=8000000)
        self.blank()

    def frame(self, pressed, released, x, y, back):
        self.write(PEN + 2, pack('<H', pressed << 2 | released << 3)), self.write(PEN + 40, pack('<2h', x, y))
        self.write(KEYS + 6, pack('<H', back << 1))
        self.call(0x020A27CC, self.work, count=8000000)
        self.blank()


def pen(rng, held, x, y):
    """The next state of a pen that likes the entries, the box, the tabs, the bar and the arrows."""
    if held:
        if rng.random() < 0.12:
            return 0, 1, x, y
        if rng.random() < 0.3:
            x, y = rng.choice(((128, 16), (rng.randrange(256), rng.randrange(192)), (x, max(0, min(191, y + rng.randrange(-20, 21))))))
        return 0, 0, x, y
    if rng.random() > 0.1:
        return 0, 0, x, y
    x, y = rng.choice(((rng.randrange(240), rng.randrange(48, 192)),) * 5 + (
        (250, rng.randrange(48, 180)), (248, 42), (248, 186), (12, rng.choice((24, 38))), (36, rng.choice((24, 38)))))
    return 1, 0, x, y


def compare_book_scene(rom, native, visits=40, frames=300, seed=0x020A2E94):
    rng, scene = Random(seed), Scene(rom)
    app = Compared(rom, native)
    done = app.done
    count, ends, pages, moved = 0, 0, set(), 0
    for visit in range(visits):
        density = rng.choice((0.15, 0.5, 1))
        known = [sum((rng.random() < density) << bit for bit in range(32)) for _ in range(3)]
        owned = bytes(rng.random() < 0.6 for _ in range(7)) if visit % 4 else bytes(7)
        last = (0, 0, 0)
        if visit % 3 == 2:
            last = (1, rng.randrange(121), 0) if any(owned) else (0, rng.randrange(841), rng.randrange(109))
        scene.start(known, owned, last)
        done(native.gameOpenBook(*map(c.c_uint32, known), sum(bool(v) << i for i, v in enumerate(owned)), last[0], 0, *last[1:]))
        held, x, y = False, 0, 0
        for frame in range(-1, frames):
            if frame >= 0:
                pressed, released, x, y = pen(rng, held, x, y) if frame > 30 else (0, 0, 0, 0)
                held = bool(pressed) or held and not released
                back = int(visit % 2 == 0 and frame > frames - 90)
                scene.frame(pressed, released, x, y, back)
                running = done(native.gameFrame(pressed, released, int(held), x, y, 2 * back, 2 * back))
                assert bool(running) == (scene.word(0x0208929C) > 1 or scene.left is not None), (visit, frame, running)
            app.check(scene, visit, frame, last, held, (x, y))
            count += 1
            pages.add(scene.word(scene.work + 0x11BC0) >> 8 & 255)
            if frame >= 0 and not running:
                ends += 1
                break
    assert ends and pages == {0, 1}, (ends, pages)
    print(f'Picture book: both screens match in {count:,} frames of {visits} visits, {ends} of them to the end')
