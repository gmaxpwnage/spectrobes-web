"""Overlay 6, 020AA664, 020AA95C and 020AACF8: the screen that writes the save, from the first frame to the last."""
import ctypes as c
from struct import pack

from logo_scene_reference import damage
from scene_harness import KEYS, SAVE, Chip, Compared, Machine

MODES = {'saving': (0x020AA95C, 4), 'loading': (0x020AA664, 2)}


class Backup(Machine):
    def __init__(self, rom):
        super().__init__(rom, 6)
        nothing = lambda: 0
        self.stubs.update(dict.fromkeys((0x0204A268, 0x020418B4, 0x020ABDE4, 0x02011080, 0x02011210, 0x02027630, 0x02027584, 0x0202752C,
                                         0x020AAC80, 0x02040F50, 0x0203C060, 0x0203BED0, 0x020983F0, 0x02098348, 0x02020054, 0x02006CDC), nothing))
        self.stubs[0x02010B5C] = lambda work: setattr(self, 'work', work)
        self.chip = Chip(self)
        self.install()

    def start(self, entry, state):
        self.clean()
        self.load_fonts()
        self.write(SAVE, state[:0x1C64])
        self.call(entry, 0, count=8000000)
        self.blank()

    def frame(self):
        self.call(0x020AACF8, self.work, count=30000000)
        self.blank()


def compare_backup_screen(rom, native, most=900):
    from map_scene_reference import STATE, new_game
    app = Compared(rom, native)
    native.gameChip.restype = c.c_void_p
    state = new_game(app, True)
    chip = (c.c_uint8 * 0x10000).from_address(native.gameChip())
    good = bytes(chip)
    for name, (entry, mode) in MODES.items():
        for case in 'a good card', 'the save of another game':
            scene = Backup(rom)
            scene.chip.data[:] = good
            if case != 'a good card':
                damage(scene.chip.data)
            chip[:] = scene.chip.data
            (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
            scene.start(entry, state)
            app.done(native.gameOpenBackup(mode))
            app.check(scene, name, case, -1)
            for frame in range(most):
                key = int(frame % 60 == 59)
                scene.write(KEYS + 4, pack('<2H', key, key))
                scene.frame()
                running = app.done(native.gameFrame(0, 0, 0, 0, 0, key, key))
                app.check(scene, name, case, frame)
                assert bytes(chip) == bytes(scene.chip.data), (name, case, frame, 'chip')
                over = scene.word(scene.work) != 0
                assert over != bool(running), (name, case, frame, running)
                if over:
                    break
            ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), scene.get(SAVE, STATE)
            wrong = [hex(i) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
            assert not wrong, (name, case, 'state', wrong[:20])
            print(f'Save screen, {name} with {case}: both screens match in {frame + 2} frames')
