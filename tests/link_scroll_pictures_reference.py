"""Shared overlay 7 scroll sprites, including the order of the bar and arrow callbacks."""
import ctypes as c
from random import Random
from struct import pack

from screen_harness import ITEM, Screen
from duel_result_reference import SCENE, WORK, words

PEN = 0x02089BD4


def compare_link_scroll_pictures(rom, native, frames=3000):
    screen = Screen(rom, 7, SCENE)
    screen.write(0x020E9A50, words(SCENE))
    sounds = []
    screen.install({0x0202752C: lambda bank, zero, sound: sounds.append((bank, zero, sound))})
    rng = Random(0x020C8BDC)
    for room, (position, drag, callbacks) in enumerate((
        (0x1684, 0x3094, (0x020C8B68, 0x020C87B4, 0x020C85CC)),
        (0x3098, 0x30A4, (0x020C8AF4, 0x020C8740, 0x020C8558)),
    )):
        items = (c.c_uint8 * 228)()
        state = (c.c_int * 3)()
        native.linkScrollPictures(room, 1, items, state, 1, 0, 0, 0, screen.ram)
        for i, callback in enumerate(callbacks):
            screen.write(ITEM + 76*i, words((0x020E5764, 0x020E5920, 0x020E5CF8)[i], callback) + bytes(68))
        assert bytes(items) == screen.read(ITEM, 228)
        screen.write(WORK + position, bytes(12))
        for frame in range(frames):
            sounds.clear()
            opened = frame < frames - 1
            held, pressed, y = rng.randrange(5), rng.randrange(2), rng.randrange(192)
            screen.write(SCENE + 1560, words(WORK if opened else 0))
            screen.write(WORK + drag, words(held))
            screen.write(PEN + 2, pack('<H', pressed * 4))
            screen.write(PEN + 18, pack('<H', y))
            native.linkScrollPictures(room, 0, items, state, opened, held, pressed, y, screen.ram)
            for i, callback in enumerate(callbacks):
                screen.call(callback, SCENE, ITEM + 76*i)
            assert state[0] == screen.word(WORK + position) and state[1] == screen.word(WORK + position + 8)
            assert sounds == [(1, 0, 1)] * state[2], sounds
            assert bytes(items) == screen.read(ITEM, 228), (room, frame, held, pressed, y)
    print(f'Matched {2*frames:,} wireless list frames with all three scroll sprites')
