"""Overlay 6, 020B23C8 and 020B2A5C: the menu of the Mobile, from its set-up to the scene behind an entry."""
import ctypes as c
from struct import pack, unpack_from

from lab_scene_reference import A, B, BACK, LEAVING, LEFT, NAME, RIGHT, Lab, drag, key, tap
from scene_harness import SAVE, Compared


class Mobile(Lab):
    START, FRAME, LISTENS = 0x020B23C8, 0x020B2A5C, 0x164


# The number of the entry of last time, and what the player does as soon as the menu takes it
VISITS = {
    'first visit, and out again': (1003, [key(B)]),
    'to the second page and an entry': (1003, [key(LEFT), key(LEFT), key(A), key(RIGHT), key(A)]),
    'the fossils': (3, [key(RIGHT), key(A)]),
    'back to the second page': (6, [key(LEFT), tap(*NAME)]),
    'out of the second page': (5, [key(B), key(RIGHT), tap(*BACK)]),
    'entries under the pen': (1, [tap(60, 90), tap(200, 90), tap(128, 40), drag(128, 120, 8), drag(128, 120, -8), drag(128, 172, 9), tap(128, 120)]),
}


def compare_mobile_scene(rom, native, frames=1500, part=slice(None)):
    scene, app = Mobile(rom), Compared(rom, native)
    native.gameState.restype = c.c_void_p
    for name, (last, steps, *stays) in list(VISITS.items())[part]:
        state = bytearray(0x1C6C)
        state[0x1110:0x1112] = pack('<H', last)
        app.done(native.gameTurnOn())
        scene.start(bytes(state))
        c.memmove(native.gameState(), scene.read(SAVE, 0x1C6C), 0x1C6C)
        app.done(native.gameOpenMobile())
        app.check(scene, name, -1, textures=True)
        native.gameCommands(app.sent, 0), scene.commands.done.clear()
        steps, doing, rest, x, y, before = list(steps), [], 0, 0, 0, 0
        for frame in range(frames):
            rest += 1
            if not doing and steps and rest > 3 and (scene.listens() or rest > 250):
                doing = list(steps.pop(0))
            down, new = 0, 0
            if doing:
                down, a, b, new = doing.pop(0)
                x, y, rest = a if down else x, b if down else y, 0
            scene.frame(down, x, y, new, new)
            running = app.done(native.gameFrame(down & ~before, before & ~down, down, x, y, new, new))
            before = down
            assert running == (not scene.left), (name, frame, running, scene.left)
            if not running:
                app.check_sounds(scene, 'the end')
                mine, theirs = bytes((c.c_uint8 * 0x1C6C).from_address(native.gameState())), scene.read(SAVE, 0x1C6C)
                wrong = [hex(i) for i in range(0x1C60) if mine[i] != theirs[i] and not 0x1120 <= i < 0x1124]
                assert not wrong, (name, 'state', wrong)
                break
            app.check_commands(scene, name, frame)
            app.check(scene, name, frame, textures=True)
            if not steps and rest > 400:
                break
        choice = unpack_from('<h', scene.read(LEAVING, 2))[0]
        assert bool(stays) == bool(running), (name, 'over', running, choice, len(steps))
        print(f'  {name}: {frame + 1} frames, then entry {choice}, number', unpack_from('<h', scene.read(SAVE + 0x1110, 2))[0], flush=True)
    print("The Mobile's menu: both screens and the 3D commands match")
