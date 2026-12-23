"""Overlay 1, 020BEB7C and 020BF100: the briefing before the first battle of the story, with the cartridge's files, beside the app.
The scene has no 3D (bit 3 of its first control register), so nothing compares its settings."""
import ctypes as c
from struct import pack

import map_scene_reference as field
from map_scene_reference import STATE, FieldMachine, check_display, new_game
from scene_harness import SAVE, Compared

START, FRAME = 0x020BEB7C, 0x020BF100
TOUCHED = 0x0201101C
VISITS = {'with a key': 'key', 'with the pen': 'pen'}


class BriefingMachine(FieldMachine):
    touched = False

    def install(self):
        self.stubs[TOUCHED] = lambda: int(self.touched)
        super().install()


def compare_briefing_scene(rom, native, most=400):
    app, machine = Compared(rom, native), BriefingMachine(rom)
    state = bytearray(new_game(app, True))
    state[4:6], state[0x7A:0x7E] = pack('<H', 157), pack('<2H', 27, 4)
    begin, step = field.START, field.FRAME
    field.START, field.FRAME = START, FRAME
    try:
        for name, how in VISITS.items():
            (c.c_uint8 * STATE).from_address(native.gameState())[:] = state
            machine.begin(bytes(state))
            app.done(native.gameOpenBriefing())
            check_display(app, machine, name, 'start', space=False)
            for frame in range(most):
                now = frame in (40, 60, 200)  # the second comes too early
                machine.touched = now and how == 'pen'
                key = int(now and how == 'key')
                machine.frame(key, key)
                running = app.done(native.gameFrame(machine.touched, 0, machine.touched, 128, 96, key, key))
                assert running == (not machine.left), (name, frame, running, machine.left)
                if not running:
                    break
                check_display(app, machine, name, frame, space=False)
            assert machine.left == 0x02074E48, (name, machine.left)
            app.check_sounds(machine, 'the end')
            ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), machine.get(SAVE, STATE)
            wrong = [hex(i) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
            assert not wrong, (name, 'state', wrong[:20])
            print(f'Briefing {name}: both screens match in {frame + 1} frames, and the battle comes next')
    finally:
        field.START, field.FRAME = begin, step
