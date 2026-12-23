"""Overlay 6, 02098FB0 and 020993A8: the logos after the console is turned on, from the first frame to the title."""
import ctypes as c

from scene_harness import SAVE, Chip, Compared, Machine, settle_boxes


class Logos(Machine):
    def __init__(self, rom):
        super().__init__(rom, 6)
        nothing = lambda: 0
        self.stubs.update(dict.fromkeys((0x0204A268, 0x020418B4, 0x020A495C, 0x02011080, 0x02011210, 0x02099560, 0x02027630, 0x02027584), nothing))
        self.chip = Chip(self)
        self.install()

    def start(self):
        self.clean()
        self.load_fonts()
        self.write(SAVE + 0x1C60, b'\1')  # English: 02011930 runs before this scene
        self.call(0x02098FB0, 0, count=8000000)
        self.work = self.word(0x020E0B34)
        self.blank()

    def frame(self):
        self.call(0x020993A8, self.work, count=30000000)
        self.blank()


def damage(chip):
    """Another magic number than that of this game"""
    chip[0:4] = chip[0x8000:0x8004] = b'WHAT'


def compare_logo_scene(rom, native, most=2500):
    app = Compared(rom, native)
    native.gameChip.restype = c.c_void_p
    for name, saved, change in ('a good save', True, None), ('an empty card', False, None), ('the save of another game', True, damage):
        scene = Logos(rom)
        if saved:
            scene.chip.fill(bytes(0x1C6C), bytes(0x4000), 0)
        if change:
            change(scene.chip.data)
        c.memmove(native.gameChip(), bytes(scene.chip.data), 0x10000)
        scene.start()
        app.done(native.gameTurnOn())
        app.check(scene, name, -1)
        for frame in range(most):
            scene.frame()
            settle_boxes(scene, scene.work)
            running = app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0))
            app.check(scene, name, frame)
            assert bytes((c.c_uint8 * 0x10000).from_address(native.gameChip())) == scene.chip.data, (name, frame, 'chip')
            assert bool(running) == (scene.word(scene.work) == 0), (name, frame, running)
            if not running:
                break
        assert not running
        print(f'Logos with {name}: both screens match in all {frame + 2} frames')
