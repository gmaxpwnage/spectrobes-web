"""Model setup and teardown for both three-choice wireless menus."""
import ctypes as c

from duel_result_reference import SCENE, WORK, words, signed
from screen_harness import Screen


def compare_wireless_menu_models(rom, native):
    screen = Screen(rom, 7, SCENE)
    screen.write(SCENE + 1560, words(WORK))
    log = []
    clocks = WORK + 0x3000

    def slot(model):
        rear, offset = divmod(model - WORK, 0x42C)
        assert rear < 2 and offset % 324 == 0
        return offset // 324, rear

    def load(scene, model, number, texture):
        assert scene == SCENE and screen.word(model) == 0
        log.extend((*slot(model), number, signed(texture), *(signed(screen.stack(i)) for i in range(3))))

    def animate(scene, model, animation, number):
        i, rear = slot(model)
        assert scene == SCENE and animation == WORK + rear*0x42C + 972 + 32*i
        log.extend((number, screen.stack()))
        screen.write(animation + 12, words(clocks + 4*(2*i + rear)))

    def stop(scene, model, animation):
        i, rear = slot(model)
        assert animation == WORK + rear*0x42C + 972 + 32*i
        log.append(2*i + rear)

    def release(scene, model):
        i, rear = slot(model)
        log.append(10 + 2*i + rear)

    def camera(at):
        assert at == SCENE + 0x4D4

    screen.install({0x02019590: camera, 0x02019568: camera, 0x020CBBF8: load, 0x020C9B3C: animate,
                    0x020C9BB8: stop, 0x020CB9DC: release, 0x020CBE64: lambda: 0})
    for duel, (start, end) in enumerate(((0x020BE4C4, 0x020BDBC0), (0x020C2BE4, 0x020C2B58))):
        log.clear()
        screen.write(WORK, bytes(0x4000))
        screen.call(start, SCENE)
        actual = [screen.word(SCENE + 0x504 + off) for off in (0, 16, 20, 32, *range(68, 104, 4))]
        for i in range(3):
            actual.extend(log[18*i:18*i+18])
            first = WORK + 324*i
            for model in (first, first + 0x42C):
                actual.extend(signed(screen.word(model + off)) for off in (92, 96, 100))
            anim = WORK + 972 + 32*i
            actual.extend((screen.word(clocks + 8*i + 4), screen.half(first + 38), screen.half(first + 40),
                           screen.word(first + 320), screen.word(first + 312), screen.word(anim + 28), screen.word(anim + 20)))
        log.clear()
        screen.call(end, SCENE)
        actual.extend(log)
        out = (c.c_int * 128)()
        n = native.wirelessMenuModels(duel, out)
        assert actual == out[:n], (duel, [(i, a, b) for i, (a, b) in enumerate(zip(actual, out)) if a != b])
    print('Matched trade and pre-round cameras, six model pairs and release order')
