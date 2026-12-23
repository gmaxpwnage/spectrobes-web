"""Endless sounds end with their place, also after their handle has gone to another sound: the rain of a planet, the hum of the
awakening, and the hums of the incubator. This runs the app alone, since the original lets some of them go on."""
import ctypes as c
from struct import pack

from awakening_scene_reference import SOME, state_for
from battle_scene_reference import STATE
from map_scene_reference import new_game
from scene_harness import Compared

RAIN, HUM = 52, 148
RAINY, SHIP = 0x8000, 0x100
BACK, UP = 2, 0x40
FIELD, LAB = 4, 8  # Engine::Place


def check_left_sounds(rom, native):
    app = Compared(rom, native)
    landed = bytearray(new_game(app, True))
    native.gameState.restype = c.c_void_p

    def set_state(state):
        (c.c_uint8 * STATE).from_address(native.gameState())[:] = bytes(state[:STATE])

    def run(frames, keys=lambda frame: 0, until=False):
        """Whether the scene is over"""
        for frame in range(frames):
            now = keys(frame)
            if not app.done(native.gameFrame(0, 0, 0, 0, 0, now, now)):
                return True
        assert not until, 'the scene did not end'
        return False

    def enter(room):
        state = bytearray(landed)
        state[4:6], state[0x78:0x7E], state[0x80:0x84] = b'\xFE\xFF', pack('<3H', room, 3, 2), b'A\0\0\0'
        set_state(state)
        app.done(native.gameOpenField())

    enter(RAINY)
    run(40)
    assert native.gameHears(RAIN) == 1, 'no rain'
    app.done(native.gameSoundOf(1, 3))  # the handle of the rain goes to another sound
    run(10)
    assert native.gameHears(RAIN) == 1, 'the rain ended too early'
    enter(RAINY)
    run(40)
    assert native.gameHears(RAIN) == 1, 'no rain in the second room'
    app.done(native.gameSoundOf(1, 3))
    enter(SHIP)
    run(40)
    assert not native.gameHears(RAIN), 'rain in the ship'

    set_state(state_for(landed, SOME))
    app.done(native.gameOpenAwakening())
    run(60)
    assert native.gameHears(HUM) == 1, 'no hum in the awakening'
    run(300, lambda frame: BACK * (frame == 5), until=True)
    assert native.gameHears(HUM) == 1, 'the hum ended before the scene'
    app.done(native.gameNext())
    assert native.gamePlace() == LAB, native.gamePlace()
    run(40)
    assert not native.gameHears(HUM), 'the hum of the awakening in the lab'

    # Whatever an endless sound is, other banks end it.
    app.done(native.gameSoundOf(1, HUM)), app.done(native.gameSoundOf(1, 3))
    run(10)
    assert native.gameHears(HUM) == 1
    enter(SHIP)
    run(10)
    assert not native.gameHears(HUM), 'a hum of the lab in the ship'

    set_state(landed)
    app.done(native.gameOpenChambers())
    run(60)
    assert native.gameHears(HUM) == 1, 'no hum in the incubator'
    run(400, lambda frame: BACK * (frame == 5), until=True)
    app.done(native.gameNext())
    run(10)
    assert native.gamePlace() == LAB and not native.gameHears(HUM), 'the hum of the incubator in the lab'
    print('Sounds: the rain and the hums of the lab end with their places')
