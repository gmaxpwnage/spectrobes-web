"""Overlay 0, 02095820, 02096CDC and 02098210: the machine with the ball and the ring. The original scene runs with the cartridge's
files and the app beside it. After each frame both screens, the commands for the 3D and the side of the display are the same."""
import ctypes as c
from struct import pack

from battle_scene_reference import STATE, BattleMachine
import map_scene_reference as field
from map_scene_reference import FieldMachine, new_game
from scene_harness import SAVE, Compared

SELECT, B, L = 4, 2, 0x200


class PuzzleMachine(BattleMachine):
    START, FRAME, OVERLAY = 0x02095820, 0x02096CDC, 0

    def more_stubs(self):
        return {**dict.fromkeys((0x020074D4, 0x0202751C, 0x02027584, 0x02002F2C, 0x02033774, 0x020336E8, 0x020336D0), lambda: 0), 0x020274E0: lambda channel: self.native.gameEffect(channel) & 0xFFFFFFFF,
                0x02020054: lambda: setattr(self, 'left', True)}

    def frame(self, keys, new):
        self.keys(keys)
        start, field.FRAME = field.FRAME, self.FRAME
        try:
            FieldMachine.frame(self, keys, new)
        finally:
            field.FRAME = start


def drag(points, each=1):
    return [(point, 0) for point in points for _ in range(each)] + [(None, 0)]


rest = lambda n, keys=0: [(None, keys)] * n
roll = lambda n: [step for _ in range(n) for step in drag([(128 - 28 + 7 * i, 96) for i in range(9)])]
WAYS = {
    'given up with the button': rest(45) + roll(2) + drag([(128 + 40, 96), (128 + 38, 104), (128 + 30, 120), (128 + 10, 136), (128 - 20, 132)]) + drag([(230, 10)], 3) + rest(75),
    'solved': rest(45) + roll(4) + drag([(128 - 23 + 6 * i, 96) for i in range(8)]) + rest(700),
    'opened, lost, and skipped': rest(45) + rest(1, L) + roll(4) + drag([(128 - 23 + 6 * i, 96) for i in range(8)]) + rest(20) + roll(1) + rest(5)
    + drag([(128 + 28 - 7 * i, 96) for i in range(9)]) + rest(10) + rest(1, SELECT) + rest(40),
    'given up with B': rest(45) + rest(3) + rest(1, B) + rest(75),
}


def compare_puzzle_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), PuzzleMachine(rom)
    machine.native = native
    state = bytearray(new_game(app, True))
    native.gameState.restype = c.c_void_p
    lines = (c.c_uint8 * 192)()
    for name, way in list(WAYS.items())[part]:
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = bytes(state[:STATE])
        app.done(native.gameOpenPuzzle())
        machine.at = 0, 0, 0
        machine.begin(bytes(state))
        native.gameCommands(app.sent, len(app.sent))
        machine.commands.done.clear()

        def check(*where):
            app.check(machine, *where, textures=True)
            assert native.gameMainBelow() == 1 - (machine.half(0x04000304) >> 15), where
            if native.gameSway(lines):
                assert bytes(lines) == machine.get(0x0209E8F4, 192), (where, 'sway', list(lines), list(machine.get(0x0209E8F4, 192)))
        check(name, 0)
        last, held, count, going = (0, 0), 0, 0, True
        down = False
        for pen, keys in way:
            x, y = last = pen or last
            machine.at = x, y, int(pen is not None)
            machine.frame(keys, keys & ~held)
            going = app.done(native.gameFrame(pen is not None and not down, pen is None and down, pen is not None, x, y, keys, keys & ~held))
            down, held, count = pen is not None, keys, count + 1
            assert going == (not machine.left), (name, count, going)
            check(name, count)
            app.check_commands(machine, name, count)
            if not going:
                break
        assert not going, (name, 'still there')
        app.check_sounds(machine, name, 'the end')
        theirs = machine.get(SAVE, STATE)
        mine = bytes((c.c_uint8 * STATE).from_address(native.gameState()))
        wrong = [(hex(i), mine[i], theirs[i]) for i in range(STATE) if mine[i] != theirs[i] and i not in range(0x1120, 0x1124)]
        assert not wrong, (name, wrong[:12])
        print(f'  {name}: {count} frames match, and out', flush=True)
