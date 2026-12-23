"""Overlay 8, 020A8754, 020A7FC4 and 020A77CC: the score after a course of battles. The original scene runs with the cartridge's
files and the app beside it. After each frame both screens are the same, and at the end the state of the game too."""
from struct import pack

from map_scene_reference import new_game
from result_scene_reference import FIELD, ResultMachine, Result, steps
from scene_harness import Compared
from team_scene_reference import FIRST

A = 1
OK = (128, 100)
FASTER = [40, OK] * 12


def course(base, number, layers, clock, dealt, taken, team, members, won, best=None, owned=()):
    state = bytearray(base)
    state[0x1B70:0x1B7D] = bytes((members, layers, *clock)) + pack('<2I', dealt, taken) + bytes((number,))
    if best:
        state[0x1B7D + number], state[0x1B84 + 4 * number:0x1B88 + 4 * number] = best[0], pack('<I', best[1])
    for i in range(6):
        state[0x1166 + 64 * i:0x116A + 64 * i] = pack('<2H', *(team[i] if i < len(team) else (0, 0)))
    for item in owned:
        state[0x1554 + item - 47] = 1
    state[0x10AA:0x10AC], state[0x10E4:0x10E6], state[0x15FC:0x1600] = pack('<H', 1), pack('<H', won), pack('<2H', 300, 900)
    return bytes(state)


SCORES = {
    'given up': (dict(number=0, layers=7, clock=(12, 34), dealt=7654, taken=1234, team=((0, 500), (20, 600), (0, 400)), members=3, won=1), [1500, ('key', A), 80]),
    'a defeat, faster': (dict(number=3, layers=33, clock=(99, 59), dealt=999999, taken=65432, team=((0, 500),), members=6, won=0, best=(40, 100)), [600, OK, *FASTER, 100]),
    'the first one done': (dict(number=0, layers=30, clock=(20, 0), dealt=54321, taken=100, team=((500, 500), (1, 600)), members=2, won=1), [600, *FASTER, 300, OK, 60, OK, 60]),
    'the last one done': (dict(number=6, layers=70, clock=(45, 1), dealt=240008, taken=80000, team=((1, 500), (0, 600)), members=2, won=1), [900, *FASTER, 300, ('key', A), 60, OK, 60]),
    'done again': (dict(number=2, layers=55, clock=(3, 9), dealt=1, taken=0, team=((1, 500),), members=1, won=1, best=(55, 999999), owned=(57,)), [800, *FASTER, 300, OK, 60, OK, 60]),
    'nothing at all': (dict(number=1, layers=0, clock=(0, 5), dealt=0, taken=900, team=(), members=6, won=0), [100, *FASTER, 100]),
}


class Score(Result):
    START, FRAME, LEAVE = 0x020A8754, 0x020A7FC4, 0x020A77CC

    def open(self):
        return self.native.gameOpenCourse()


def compare_course_scene(rom, native, part=slice(None)):
    app, machine = Compared(rom, native), ResultMachine(rom)
    base = new_game(app, True)
    for name, (battle, acts) in list(SCORES.items())[part]:
        pair = None
        try:
            pair = Score(app, machine, course(base, **battle), FIRST)
            for do in steps(acts):
                if not pair.frame(**do):
                    break
            else:
                raise AssertionError('still there')
        except AssertionError as problem:
            raise AssertionError(name, pair and pair.count, *problem.args) from None
        assert machine.left == FIELD, (name, hex(machine.left))
        print(f'  {name}: {pair.count} frames match, and out', flush=True)
