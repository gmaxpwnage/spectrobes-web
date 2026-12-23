"""Overlay 1: planet selection. The original runs from its set-up (020B160C) frame by frame (020B1D50) beside the app."""
import ctypes as c
from struct import pack

from map_scene_reference import FieldMachine, STATE, check_display, new_game
from scene_harness import SAVE, Compared
import map_scene_reference as field

TOUCH = 0x02075100


class PlanetMachine(FieldMachine):
    def begin(self, state):
        start, field.START = field.START, 0x020B160C
        try:
            super().begin(state)
        finally:
            field.START = start

    def pen(self, down, x, y):
        """As 02011080 leaves it: whether it touches, now and before, and where."""
        self.write(TOUCH + 0x18, self.read(TOUCH + 0x14, 4)), self.write(TOUCH + 0x34, self.read(TOUCH + 0x2C, 8))
        self.write(TOUCH, pack('<I', 1)), self.write(TOUCH + 0x14, pack('<I', down))
        if down:
            self.write(TOUCH + 0x2C, pack('<2i', x, y))

    def call(self, entry, *args, **more):
        return super().call(0x020B1D50 if entry == field.FRAME else entry, *args, **more)


TAIL, TAIL_SIZE = 0x06012D00, 0x300  # the end of the conversation's text


def skip_tail(app, machine, *where):
    """The original never clears the last tiles of its text and uploads what the heap had there. No map may show them."""
    if machine.half(0x0400000C) >> 8 & 31 != 3:  # layer 2 has no text now
        return
    tiles = {machine.half(0x06001800 + 2 * i) & 0x3FF for i in range(1024)}
    assert max(tiles) < (TAIL - 0x06010000) // 32, (*where, 'the end of the text shows')
    app.done(app.native.gameMemory(TAIL, TAIL_SIZE, app.buffer))
    assert not any(bytes(memoryview(app.buffer)[:TAIL_SIZE])), (*where, 'the app writes the end of the text')
    machine.put(TAIL, bytes(TAIL_SIZE))


def compare_planet_scene(rom, native, frames=420, visits=None, part=slice(None)):
    app, machine = Compared(rom, native), PlanetMachine(rom)
    native.gameState.restype = c.c_void_p
    fresh = new_game(app)
    for name, event, place, last, keys, *flags in visits or VISITS[part]:
        state = bytearray(fresh)
        for flag in flags:
            state[8 + flag // 8] |= 1 << flag % 8
        state[4:6], state[0x874:0x876] = pack('<H', event), pack('<H', place)
        machine.begin(bytes(state))
        c.memmove(native.gameState(), bytes(state), STATE)
        app.done(native.gameOpenPlanets())
        native.gameCommands(app.sent, len(app.sent))
        spot, before, phase = (0, 0), False, 0
        for frame in range(last or frames):
            step = keys(frame)
            key, pen = (step, None) if isinstance(step, int) else (0, step)
            if pen:
                spot = pen
            machine.pen(bool(pen), *spot)
            machine.frame(key, key)
            down = bool(pen)
            running = app.done(native.gameFrame(down and not before, before and not down, down, *spot, key, key))
            before = down
            phase, taken = machine.read(machine.word(0x020D8F0C) + 0x1FC2, 1)[0] if not machine.left else 0, phase == 2
            if taken:  # by now the capture unit has written the 3D of the last frame there, which neither side draws here
                machine.put(0x06208000, bytes(0x18000))
            skip_tail(app, machine, name, frame)
            app.check_commands(machine, name, frame)
            check_display(app, machine, name, frame)
            assert running == (not machine.left), (name, frame, running, machine.left)
            app.check_sounds(machine, name, frame, 'the end')
            if not running:
                machine.call(0x020B1E70, machine.work)
                app.check_sounds(machine, 'the end')
                ours, theirs = bytes((c.c_uint8 * STATE).from_address(native.gameState())), machine.get(SAVE, STATE)
                wrong = [(hex(i), ours[i], theirs[i]) for i in range(0x1C64) if ours[i] != theirs[i] and not 0x1120 <= i < 0x1124]
                assert not wrong, (name, 'state', wrong[:20])
                break
        print(f'Planets, {name}: both screens and the 3D commands match in {frame + 1} frames')


VISITS = [
    ('looking at the system', 153, 0x3100, 0, lambda frame: 2 if frame == 60 else 0),
    ('a closer look', 153, 0x1100, 200, lambda frame: {40: (76, 109), 70: (105, 118)}.get(frame, 0)),
    ('back and away', 153, 0x1100, 0, lambda frame: {40: (76, 109), 70: (105, 118), 190: 2, 300: 2}.get(frame, 0)),
    ('a journey', 153, 0x1100, 2000, lambda frame: {40: (76, 109), 70: (105, 118), 200: (150, 67), 230: (150, 67), 300: 32, 310: 1}.get(frame, 0)),
    ('the first arrival', 152, 0x0100, 151, lambda frame: 0),
    ('the first conversation', 152, 0x0100, 2600, lambda frame: int(frame > 151 and frame % 8 == 0)),
    ('a conversation at the start', 153, 0x1100, 900, lambda frame: int(frame > 20 and frame % 8 == 0), 183),
    ('the late ship', 153, 0x8000, 900, lambda frame: 0, 228),
    ('a late journey', 153, 0x1100, 2000, lambda frame: {40: (76, 109), 70: (105, 118), 200: (150, 67), 230: (150, 67), 300: 32, 310: 1}.get(frame, 0), 228),
]
