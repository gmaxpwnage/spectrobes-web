"""The ARM9's script stack with random scripts. Their callbacks are small ARM functions that move the stack."""
import ctypes as c
from random import Random
from struct import pack, unpack

from screen_harness import Screen

STACK, SCRIPTS, CODE = 0x02200000, 0x02201000, 0x02210000
MOVES = {1: 0x02011B44, 2: 0x02011C50, 3: 0x02011B8C, 4: 0x02011BDC, 5: 0x02011B78}
WIDTH, COUNT = 6, 8


def compare_script_stack(rom, native, cases=1500, seed=0x02011C88):
    rng = Random(seed)
    screen, seen = Screen(rom, 11), []
    halted = []
    screen.install({0x02041C90: lambda: halted.append(1), 0x02042598: lambda: None})
    branch = lambda at, to: 0xEB000000 | (to - at - 8 >> 2 & 0xFFFFFF)
    script = lambda number: SCRIPTS + 4 * WIDTH * number
    where = lambda number, step: CODE + 32 * (WIDTH * number + step)
    screen.arm.hook_add(4, lambda uc, pc, size, user: seen.append((pc - CODE) // 32) if pc % 32 == 0 else None,
                        begin=CODE, end=CODE + 32 * WIDTH * COUNT - 1)
    runs = 0
    for case in range(cases):
        entries, target = [], lambda: rng.randrange(COUNT)
        for number in range(COUNT):
            for step in range(WIDTH):
                # The last callback of a script never asks for the next one, and those that stay do not run on.
                move = rng.choice((0, 5)) if step == WIDTH - 1 else rng.choice((0, 1, 1, 1, 1, 2, 3, 3, 4))
                result = rng.choice((0, 1)) if move != 1 else rng.choice((0, 1, 2, 2, 2))
                entry = move, target(), result
                entries.append(entry)
                at = where(number, step)
                words = [0xE92D4000, 0xE59F100C, branch(at + 8, MOVES.get(move, 0)) if move else 0xE1A00000,
                         0xE3A00000 | result, 0xE8BD4000, 0xE12FFF1E, script(entry[1]), 0]
                screen.write(at, pack('<8I', *words)), screen.write(script(number) + 4 * step, pack('<I', at))
        screen.arm.ctl_remove_cache(CODE, CODE + 32 * WIDTH * COUNT)
        flat = [v for entry in entries for v in entry] + [-1]
        level = rng.choice((0xFFFF, 0, 1, rng.randrange(13)))
        levels = [(target(), rng.randrange(WIDTH - 1)) for _ in range(15)]
        screen.write(STACK, b''.join(pack('<IHH', script(n), step, 0) for n, step in levels))
        screen.write(STACK + 120, pack('<4H2I', level, 0xFFFF, 0xFFFF, 0, 0, 0))
        state = (c.c_int * 35)(*(v for pair in levels for v in pair), level, 0xFFFF, 0xFFFF, 0)
        trace = (c.c_int * 256)()
        for _ in range(12):
            kind = rng.choice((0, 0, 0, 2, 3, 4, 5))
            if kind == 3 and state[30] == 0xFFFF or kind == 5 and state[30] == 0xFFFF:
                kind = 2
            number = target()
            seen.clear(), halted.clear()
            if kind:
                screen.call(MOVES[kind], STACK, script(number))
                result = 0
            else:
                result = screen.call(0x02011C88, STACK, 0)
                runs += 1
            got = native.scriptStack(kind, number, (c.c_int * len(flat))(*flat), WIDTH, state, trace)
            assert trace[:len(seen) + 1] == seen + [-1] and bool(state[34]) == bool(halted), (case, kind, seen, trace[:8], halted)
            if halted:
                break  # The original stops here.
            theirs = [v for n in range(15) for v in unpack('<IH', screen.read(STACK + 8 * n, 6))]
            theirs[::2] = [(v - SCRIPTS) // (4 * WIDTH) for v in theirs[::2]]
            theirs += [screen.half(STACK + at) for at in (120, 122, 124)] + [screen.word(STACK + 132)]
            assert (got, state[:34]) == (result, theirs), (case, kind, got, result, state[:34], theirs)
    print(f'Matched {runs:,} frames of random scripts on the stack of the ARM9')
