"""Overlay 6, 020C12C0 and 020C16B0: the credits. The original scene runs with the cartridge's files and the app beside it, from the
first picture to the save at the end. After each frame both screens, the commands for the 3D and the side of the display are the
same, and at the end so is the save chip."""
import ctypes as c
from struct import unpack

from battle_scene_reference import STATE
from map_scene_reference import new_game
from puzzle_scene_reference import PuzzleMachine
from scene_harness import SAVE, Chip, Compared


class CreditsMachine(PuzzleMachine):
    START, FRAME, OVERLAY = 0x020C12C0, 0x020C16B0, 6

    def more_stubs(self):
        self.chip = Chip(self)
        return {**super().more_stubs(), **dict.fromkeys((0x02041098, 0x02011080, 0x02011210, 0x020068A0, 0x02006CDC, 0x02098444, 0x020983F0), lambda *a: 0),
                0x02040F40: self.ticks, 0x02098348: lambda: setattr(self, 'left', True) or 0}

    def ticks(self):
        self.clock = (self.clock * 25173 + 13849) & 0xFFFF
        return self.clock

    def clean(self):
        super().clean()
        self.clock = 0


def compare_credits_scene(rom, native, limit=20000, look=lambda *a: None):
    app, machine = Compared(rom, native), CreditsMachine(rom)
    state = bytes(new_game(app, True))
    native.gameState.restype = native.gameChip.restype = c.c_void_p
    (c.c_uint8 * STATE).from_address(native.gameState())[:] = state[:STATE]
    app.done(native.gameOpenCredits())
    machine.begin(state)
    machine.chip.data[:] = bytes((c.c_uint8 * 0x10000).from_address(native.gameChip()))
    native.gameCommands(app.sent, len(app.sent))
    machine.commands.done.clear()
    app.check(machine, 0, textures=True)
    for count in range(1, limit):
        machine.frame(0, 0)
        going = app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0))
        look(machine, count)
        assert going == (not machine.left), (count, going)
        app.check(machine, count, textures=count % 10 == 0)
        app.check_commands(machine, count)
        assert native.gameMainBelow() == 1 - (machine.half(0x04000304) >> 15), count
        if not going:
            break
    assert not going, 'still there'
    assert bytes((c.c_uint8 * 0x10000).from_address(native.gameChip())) == bytes(machine.chip.data)
    print(f'  the credits: {count} frames match, and the save', flush=True)
