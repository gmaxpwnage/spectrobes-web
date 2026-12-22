"""A pair's way back from its battle to the organiser of a wireless game of 16 in overlay 7."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack

from screen_harness import ITEM, Screen

SCENE, SAVE, BUFFER, PACKET = 0x02200000, 0x02230000, 0x02240000, 0x0224F000
RUNNER, PROGRAM = SCENE + 0x614, 0x020E4EE8
words = lambda *v: pack(f'<{len(v)}I', *(x & 0xFFFFFFFF for x in v))
signed = lambda v: c.c_int32(v).value


def compare_tournament_return(rom, native, cases=400, seed=0x020ABA4C):
    rng = Random(seed)
    screen, log, state, texts = Screen(rom, 7, SCENE), [], {}, []

    def note(*values, expected=()):
        def stub(a, b, d):
            assert (a, b, d)[:len(expected)] == expected, (values, a, b, d)
            log.extend(values)
        return stub

    def constant(value):
        def stub(a):
            assert a == value
        return stub

    def report(a, size, kind):
        at = screen.arm.reg_read(66)  # UC_ARM_REG_R0
        log.extend((22, kind, screen.half(at), screen.half(at + 2)))
        assert size == 4

    def scan(callback, address):
        assert (callback, address) == (0x020CA5F8, SAVE + 0x1696)
        log.append(20)

    def text(source, mode, columns, lines):
        """Both windows on layer 8, from the title's and the text's own buffer."""
        at = {17: (0x2A80, 788, 2), 28: (0x1900, 864, 5)}[columns]
        assert mode == 0 and lines == at[2] and [screen.stack(i) for i in range(5)] == [
            0, 0, BUFFER + at[0], 0x06000000 + 32 * at[1], 32 * lines * columns]
        texts.append(source)
        if len(texts) == 2:
            log.extend((23, *texts)), texts.clear()

    nothing = lambda: 0
    screen.stubs.pop(0x02020E98), screen.stubs.pop(0x02020E08)
    screen.install({
        0x02024520: note(0), 0x02025058: note(7), 0x020252C4: note(8, expected=(0,)), 0x020268DC: scan, 0x02026670: note(21),
        0x02025280: constant(0x020CA174), 0x02024C80: report, 0x02024D28: lambda limit: log.append(limit),
        0x02024D08: constant(4), 0x02024CF8: constant(32), 0x02024CE8: constant(2), 0x02024CD8: constant(0), 0x02024CC8: constant(1),
        0x02026960: note(4, expected=(5, SAVE + 0x1696, 0)),
        0x02025D64: lambda: state['wireless'], 0x02025D74: lambda: 1 if state['alone'] else 3, 0x0201FBD0: lambda: BUFFER,
        0x0201FB50: nothing, 0x0201E294: nothing, 0x0201E3C4: nothing, 0x020CAC98: nothing, 0x020CB614: text, 0x020CB4E0: nothing,
        0x020CB44C: nothing, 0x020CB6A0: nothing, 0x0201D068: lambda: ITEM, 0x0201CFF4: lambda: ITEM, 0x020B4034: nothing})
    screen.write(0x02089AF4, words(SAVE)), screen.write(0x020E9A50, words(SCENE))
    screen.write(0x02089CF0 + 0xE0, words(0x06000000, 32))
    native.returnCreate.restype = c.c_void_p
    native.returnUpdate.argtypes = [c.c_void_p, *[c.c_int] * 5, c.c_void_p, c.c_void_p]
    native.returnHear.argtypes, native.returnDestroy.argtypes = [c.c_void_p, c.c_char_p], [c.c_void_p]
    got, out, ends, frames = (c.c_int * 32)(), (c.c_int * 9)(), Counter(), 0
    for case in range(cases):
        hosted, number, outcome, round_ = rng.randrange(2), rng.randrange(16), rng.choice((0, 1, 0xFFFF)), rng.randrange(7)
        screen.write(SCENE, bytes(0x1400)), screen.write(BUFFER, bytes(0x4800)), screen.write(SAVE + 0x1630, bytes(16))
        screen.write(SAVE + 0x1640, rng.randbytes(0x530)), screen.write(SAVE + 0x1948, words(2)), screen.write(SAVE + 0x1B60, words(0))
        for at, value in ((0x164A, hosted), (0x1906, number), (0x10E4, outcome), (0x1902, 9), (0x1904, 9)):
            screen.write(SAVE + at, pack('<H', value))
        screen.write(SAVE + 0x167D, bytes([round_]))
        screen.write(RUNNER, words(PROGRAM, 0, 0, 0, 0, 0))
        mine = native.returnCreate(hosted, number, outcome)
        stuck, wireless, pending = rng.random() < 0.15 and rng.randrange(3, 7), 5, None
        late = rng.random() < 0.3
        for frame in range(9000):
            step = screen.word(RUNNER + 8)
            if pending and frame >= pending[0]:
                wireless, pending = pending[1], None
            elif rng.random() < 0.002:
                wireless = rng.choice((0, 1, 2, 3, 5, 8))
            state.update(wireless=99 if stuck == step else wireless, alone=rng.random() < 0.3)
            if step == 4 and wireless == 2 and rng.random() < 0.05:
                beacon = bytearray(rng.randbytes(192))
                beacon[0x4A], beacon[0x4B] = rng.choice((4, 4, 26)), rng.choice((beacon[0x4B], beacon[0x4B] | 1))
                beacon[80:84] = pack('<2H', late and rng.randrange(3), rng.choice((round_, round_ + 256)) if late else round_)
                screen.write(PACKET, beacon)
                screen.call(0x020CA5F8, PACKET)
                native.returnHear(mine, bytes(beacon))
            shown = [rng.choice((62, 62, 61, 0)) for _ in range(2)]
            screen.write(SCENE + 0x12A2, pack('<4H', shown[0], 0, shown[1], 0))
            log.clear()
            screen.call(0x020CBD60, SCENE, RUNNER)
            events = got[:native.returnUpdate(mine, state['wireless'], state['alone'], *shown, round_, got, out)]
            assert events == log and not texts, (case, frame, step, events, log)
            gone = screen.word(SCENE)
            if gone:
                assert (screen.word(SCENE + 4), screen.word(SAVE + 0x1640)) == (0x02074614, 0x020E57E8)
            now = screen.word(RUNNER + 8)
            theirs = [now, gone, screen.word(SCENE + 0x638), screen.half(SCENE + 0x12E8), max(0, signed(screen.word(SCENE + 0x62C))),
                      screen.word(BUFFER + 0x47D8), screen.word(SAVE + 0x1B60), screen.half(SAVE + 0x1902), screen.half(SAVE + 0x1904)]
            assert out[:] == theirs, (case, frame, step, state, out[:], theirs)
            frames += 1
            if gone:
                ends['late' if out[4] else 'lost'] += 1
                break
            if now == 7:
                assert screen.word(RUNNER + 12) == 0x020E59B0
                ends['back'] += 1
                break
            if not pending:
                reply = 1 if 7 in log[:1] or 21 in log[:1] else 2 if 20 in log[:1] else 5 if 22 in log else None
                if reply:
                    pending = frame + rng.randrange(2, 30), reply
        native.returnDestroy(mine)
    assert all(ends[k] > 20 for k in ('late', 'lost', 'back')) and sum(ends.values()) == cases, ends
    print(f'Matched {frames:,} frames of {cases} pairs on their way back to the organiser: {ends["back"]} back at the table, '
          f'{ends["late"]} after the round had closed and {ends["lost"]} lost links')
