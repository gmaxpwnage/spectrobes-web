"""Overlay 9, 02095844 and 02095F04: the Ultimate attacks. The original scene runs with the cartridge's files and the app beside it,
from the white screen to the way back into the battle. After each frame both screens, all commands for the 3D and the weights for
the display's capture are the same."""
import ctypes as c
from struct import pack, unpack_from

import battle_scene_reference as battle
from battle_scene_reference import STATE, BattleMachine, state_for
from map_scene_reference import new_game
from scene_harness import SAVE, Compared

BATTLE = 0x02074E0C
THREAD = 0x0203F690


class UltimateMachine(BattleMachine):
    START, FRAME, OVERLAY = 0x02095844, 0x02095F04, 9

    def more_stubs(self):
        return {**dict.fromkeys((0x0203F344, 0x0203F664, 0x0203F008), lambda: 0),
                0x0202007C: lambda scene, step, argument: setattr(self, 'left', (scene, argument))}

    def clean(self):
        super().clean()
        # The thread that unpacks the animations runs when it is made: mov r0,r2; b 02097A50
        self.write(THREAD, pack('<2I', 0xE1A00002, 0xEA000000 | (0x02097A50 - (THREAD + 4) - 8 >> 2) & 0xFFFFFF))

    def blank(self):
        self.write(0x020896B8, pack('<I', self.work))  # what the running scene keeps, for its routine at the blank
        super().blank()

    @property
    def capture(self):
        return self.long(0x04000064)


# The attack, and who stands in the arena: the kind, the number, the color and the part of three fighters
ENEMIES = ((3, 1, 0, 0), (3, 2, 0, 0), (3, 1, 0, 0))
CASES = {
    **{f'equipment {i}': (0x100 | i, ENEMIES) for i in range(7)},
    **{f'partners {i}': (0x200 | i, ((3, (1, 20, 33, 5, 10, 12)[i % 6], 0, 0), (3, 2 + i, 0, 0), (3, 21, 0, 0))[:3 - i % 3 % 2]) for i in range(11)},
    'against another player': (0x203, ((1, 1, 0, 0), (2, 101, 1, 1), (2, 210, 2, 0))),
}


def lineup(state, side, fighters, gear=(1, 12, 21, 67, 55, 34)):
    record = 0x990 + 888 * side
    state[record:record + 888] = bytes(888)
    for i, (kind, species, color, part) in enumerate(fighters):
        at = record + 112 * i
        state[at + 44:at + 52] = pack('<4H', kind, species, 100, 100)
        state[at + 0x42:at + 0x44] = bytes((color, part))
        if kind == 1:
            state[at + 60:at + 66] = bytes(gear)
    state[record + 818:record + 820] = pack('<H', 1)


def compare_ultimate_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), UltimateMachine(rom)
    base = new_game(app, True)
    overlay = rom.loadArm9Overlays([9])[9]
    table = lambda at, count: unpack_from(f'<{count}H', overlay.data, at - overlay.ramAddress)
    native.gameState.restype = c.c_void_p
    trail = (c.c_uint32 * 2)()
    for name, (combo, fighters) in list(CASES.items())[part]:
        state = bytearray(state_for(base, 0, 0, (1, 2, 1)))
        lineup(state, 1, fighters)
        state[0x10DC:0x10E0], state[0x10AC:0x10B0] = pack('<2H', 0, combo), pack('<I', BATTLE)
        if combo >= 0x200:
            # A battle names no models for the two attackers. The original then reads an empty file. This takes a pair of its test.
            kind, _, *first = table(0x0209962C + 8 * (combo & 15), 4)
            state[0x10BC:0x10C4] = pack('<4H', *first, *table(0x020994D0 + 4 * (kind == 320), 2))
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = state[:STATE]
        app.done(native.gameOpenUltimate())
        machine.begin(bytes(state))
        native.gameCommands(app.sent, len(app.sent))
        rests, count, going = 3 if combo < 0x200 else 2, 0, True
        while going:
            app.check(machine, name, count, textures=True)
            assert native.gameTrail(trail), (name, count)
            assert machine.capture == 0xC0330000 | trail[1] << 8 | trail[0], (name, count, hex(machine.capture), *trail)
            machine.frame()
            before = native.gamePictures()
            for _ in range(rests):  # The original waits inside a frame of the models, but not while it fades.
                going = app.done(native.gameFrame(0, 0, 0, 0, 0, 0, 0))
                if not going or native.gamePictures() != before or not machine.commands.done:
                    break
            count += 1
            assert bool(going) == (not machine.left), (name, count, going, machine.left)
            if going:
                app.check_commands(machine, name, count)
        assert machine.left == (BATTLE, 2), (name, machine.left)
        print(f'  {name}: {count} frames match', flush=True)
