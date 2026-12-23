"""Overlay 2, 020A4888 and 020A3FA4: the light of a chamber."""
from chamber_scene_reference import ChamberMachine
from chambers_scene_reference import A, B, INSIDE, LEFT, RIGHT, follow, key, people, state_with, tap, wait
from parts_scene_reference import swipe
from scene_harness import Compared


class LightsMachine(ChamberMachine):
    START, FRAME, EXIT = 0x020A4888, 0x020A3FA4, 0x020A51D8


VISITS = {
    'another light': ((0, 2), wait(50) + key(RIGHT) + wait(20) + key(LEFT) + key(A) + wait(20) + tap(184, 86) + wait(20) + key(A) + wait(8) + key(A)),
    'with the pen': ((2, 1), wait(50) + tap(128, 46) + wait(40) + tap(72, 86) + wait(20) + swipe(128, 108, 5) + wait(20) + swipe(130, 100, -8) + wait(20)
                     + tap(128, 108) + wait(4) + tap(20, 20) + wait(9) + tap(128, 100) + wait(9) + tap(200, 130)),
    'nothing new': ((1, 0), wait(40) + key(RIGHT) + wait(3) + key(B) + wait(20) + key(A) + wait(6) + key(B) + wait(4) + tap(230, 10)),
}


def compare_lights_scene(rom, native, part=slice(None), most=700):
    app, scene = Compared(rom, native), LightsMachine(rom)
    for name, ((chamber, side), steps) in list(VISITS.items())[part]:
        follow(app, scene, native, name, native.gameOpenLights, state_with(last=(chamber, side, 1)), people(), steps, INSIDE, most)
    print('The lights: both screens and the 3D commands match')
