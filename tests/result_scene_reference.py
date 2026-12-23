"""Overlay 8, 020A1CA0 and 020A19C4: the scene after a won battle. The original scene runs with the cartridge's files and the app
beside it, with the same pen and keys. After each frame both screens are the same, and at the end the state of the game too."""
import ctypes as c
from struct import pack

from unicorn import UC_HOOK_CODE

from map_scene_reference import new_game
from scene_harness import SAVE, Compared
from team_scene_reference import FIRST, Pair, TeamMachine, frames

TEAMS, SIDE, PLACE = 0x990, 888, 112
A, RIGHT, LEFT = 1, 16, 32
FIELD, COURSE = 0x02074F38, 0x020744AC
OK = (128, 100)


def won(base, partners, enemies, last=0, leader=(700, 900), money=1234, item=None, course=None):
    """partners: (species, health, most, level, points); enemies: their numbers; last: which of them fell last"""
    state = bytearray(base)
    state[TEAMS:TEAMS + 2 * SIDE] = bytes(2 * SIDE)

    def place(side, at, kind, number, health, most, category=0):
        to = TEAMS + SIDE * side + PLACE * at
        state[to + 36:to + 38], state[to + 44:to + 52] = pack('<H', category), pack('<4H', kind, number, health, most)
    place(0, 0, 1, 0, *leader)
    for i in range(2):
        species, health, most, level, points = partners[i] if i < len(partners) else (0,) * 5
        record = bytearray(64)
        record[:16] = pack('<8H', species, most, most, points, 200 + i, points // 2, 180 + i, points // 3)
        record[16:19], record[32:46] = bytes((i, level, 2 * i)), pack('<7H', 11, 12, 13, 14 + i, 0xFFFF, 0, 0)
        state[0x1164 + 64 * i:0x11A4 + 64 * i] = record
        if species:
            place(0, i + 1, 2, species, health, most, 1 + i)
    for i, number in enumerate(enemies):
        if number:
            place(1, i, 3, number, 0, 400, 2)
    if last is not None:  # the app keeps the place in the state, the original its address
        state[TEAMS + SIDE + 0x358:TEAMS + SIDE + 0x35C] = pack('<I', TEAMS + SIDE + PLACE * last)
    if item:
        state[TEAMS + 0x312], state[0x1579], state[0x1554 + item - 47] = 1, item, 3
    state[0x10CC:0x10D0], state[0x12E4:0x12E8], state[0x15FC:0x15FE] = pack('<2H', 0, 1), pack('<I', money), pack('<H', 900)
    if course:  # its number, and the battles won
        state[0x10AA:0x10AC], state[0x1B7C], state[0x1B71] = pack('<H', 1), *course
    return bytes(state)


PLAYS = {
    'both grow': (dict(partners=((101, 300, 600, 5, 90), (201, 55, 80, 9, 70)), enemies=(1, 2, 3), last=2), [400, ('key', A), 60, ('key', A), 30, ('key', A), 200]),
    'one fell, faster': (dict(partners=((105, 0, 600, 5, 40), (110, 400, 400, 127, 99)), enemies=(20, 0, 21), last=0, leader=(0, 900), item=50),
                         [100, ('key', A), 20, dict(keys=A, new=A), *[dict(keys=A)] * 40, 90, *[OK, 40] * 6, 100]),
    'a course goes on': (dict(partners=((103, 200, 600, 30, 60), (203, 200, 600, 30, 10)), enemies=(5, 6, 0), last=1, course=(5, 2)),
                         [200, ('key', A), 60, OK, 60, OK, 60, OK, 60, OK, 60, OK, 60, (170, 188), 20, (90, 188), 20, (90, 188), 100]),
    'a course is left': (dict(partners=((103, 0, 600, 30, 60), (203, 0, 600, 30, 10)), enemies=(45, 46, 44), last=0, course=(5, 4)),
                         [200, ('key', A), 60, OK, 60, OK, 60, OK, 60, OK, 60, OK, 60, ('key', RIGHT), 20, ('key', LEFT), 20, ('key', RIGHT), 20, ('key', A), 100]),
    'a course ends': (dict(partners=((103, 1, 600, 30, 60),), enemies=(101, 0, 0), last=0, course=(5, 70)),
                      [200, ('key', A), 60, OK, 60, OK, 60, OK, 60, OK, 60, OK, 60, OK, 100]),
    'alone': (dict(partners=(), enemies=(33,), last=None, money=9999990), [160, OK, 300, OK, 60, OK, 100]),
}


class ResultMachine(TeamMachine):
    MICROPHONE = ()  # this scene has other code there

    def install(self):
        self.stubs[0x0202007C] = lambda scene, *a: setattr(self, 'left', scene) or 0
        self.arm.hook_add(UC_HOOK_CODE, lambda *a: setattr(self, 'left', 0), begin=0x02010B1C, end=0x02010B1C)  # the scene's next part
        super().install()


class Result(Pair):
    START, FRAME, LEAVE = 0x020A1CA0, 0x020A19C4, 0x020A0830
    ADDRESSES = *range(0x1120, 0x1124), *range(TEAMS + SIDE + 0x358, TEAMS + SIDE + 0x35C)

    def open(self):
        return self.native.gameOpenResult()

    def check(self, *where):
        """No 3D here: its settings are left as the start-up made them, and nothing may show or draw it."""
        app, machine = self.app, self.machine
        app.check(machine, *where, textures=True)
        machine.forget_places()
        app.check_commands(machine, *where)
        assert not machine.display(False)[0] & 8, (*where, 'the scene shows 3D')


def steps(acts):
    for act in acts:
        yield from [act] if isinstance(act, dict) else frames([act])


def compare_result_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), ResultMachine(rom)
    base = new_game(app, True)
    write, place = machine.write, TEAMS + SIDE + 0x358

    def with_address(at, data):
        if at == SAVE and len(data) > place:
            last = int.from_bytes(data[place:place + 4], 'little')
            data = data[:place] + pack('<I', last and SAVE + last) + data[place + 4:]
        write(at, data)
    machine.write = with_address
    for name, (battle, acts) in list(PLAYS.items())[part]:
        pair = None
        try:
            pair = Result(app, machine, won(base, **battle), FIRST)
            for do in steps(acts):
                if not pair.frame(**do):
                    break
            else:
                raise AssertionError('still there')
        except AssertionError as problem:
            raise AssertionError(name, pair and pair.count, *problem.args) from None
        exits = FIELD, COURSE, 0
        assert exits[native.gameResultExit()] == machine.left, (name, native.gameResultExit(), hex(machine.left))
        print(f'  {name}: {pair.count} frames match, and out', flush=True)
