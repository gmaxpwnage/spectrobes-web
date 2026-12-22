"""Compare the lab and mobile list carousel with overlay 6 of the ARM9 code."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0

CONTEXT, VIEW, FRAMES, IMAGES = 0x02200000, 0x02210000, 0x02220000, 0x02230000
SUBSCREENS = 0x02240000
TOUCH, PAD = 0x02075100, 0x020845FC
SLOT, FRONT_LAYER = 400, 0x7D0

# Functions, tables and the offset of the phase byte in each list.
LAB = dict(open=0x020AE874, arrive=0x020AE630, leave=0x020AE0A0, input=0x020AE9AC, roll=0x020AEFD4,
           appear=0x020AE798, close=0x020AE540, models=(0x020AFEEC, 0x020AE7EC),
           unrolled=24576, links=0x020D19A8, items=0x020D9D60, counts=0x020D9AF0, pages=3, phase=0x13BC)
MOBILE = dict(open=0x020B4468, arrive=0x020B422C, leave=0x020B3D0C, input=0x020B45A0, roll=0x020B4BC8,
              appear=0x020B438C, close=0x020B41AC, models=(0x020B5AE4, 0x020B43E0),
              unrolled=32768, links=0x020D22CC, items=0x020DA0D8, counts=0x020D9EC0, pages=2, phase=0x13B8)
SHARED = dict(hit=0x02098814, sound=0x0202752C, system_pen=0x02010EB4, refresh=0x02010A88)


def fields(layout):
    """Address and format of every field, in the order of `visitList`."""
    result = []
    for slot in range(5):
        at = CONTEXT+SLOT*slot
        result += [(at+0x182, 'h'), (at+0x180, 'H'), (at+0x18C, 'i'), (at+0x124, 'bit'), (at+0x12C, 'i'),
                   (FRAMES+16*slot, 'i')]
    phase = CONTEXT+layout['phase']
    return result+[(phase+2, 'B')]+[(CONTEXT+at, 'h') for at in (0xFB4, 0xFB6, 0xFBE, 0xFBC, 0xFB8, 0xFBA, 0xFC0, 0xFC2)] + \
        [(CONTEXT+at, 'b') for at in (0xFB0, 0xFB2, 0xFB1)]+[(CONTEXT+0xFC4, 'i'), (CONTEXT+0xFC8, 'i')] + \
        [(VIEW+0x150, 'b'), (phase+1, 'b'), (CONTEXT+0x10FC, 'i')] + \
        [(CONTEXT+at, 'i') for at in (0xFCC, 0xFD0, 0xFD4, 0xFD8, 0xFE0, 0xFDC)] + \
        [(VIEW+0x158, 'bit3'), (CONTEXT+0xFAC, 'i')]


def compare_lists(arm, call, native):
    """Opens pages, then turns, drags and taps the models at random."""
    rng, ticks, turns, chosen = Random(9), 0, 0, 0
    sizes = {'b': 1, 'B': 1, 'h': 2, 'H': 2, 'i': 4}
    for mobile, layout in enumerate((LAB, MOBILE)):
        state, phase_at = fields(layout), CONTEXT+layout['phase']
        sounds, hits, asked = [], [0], []

        def read(address, kind):
            if kind.startswith('bit'):
                return unpack('<I', arm.mem_read(address, 4))[0] >> int(kind[3:] or 0) & 1
            return unpack('<'+kind, arm.mem_read(address, sizes[kind]))[0]

        def write(address, kind, value):
            if kind.startswith('bit'):
                bit, old = int(kind[3:] or 0), read(address, 'i') & 0xFFFFFFFF
                arm.mem_write(address, pack('<I', old & ~(1 << bit) | value << bit))
            else:
                arm.mem_write(address, pack('<'+kind, value))

        def stub(uc, pc, size, user):
            result = 0
            if pc == SHARED['hit']:
                # Only slots with a model are tested, in order.
                result = hits[0] >> present[len(asked) % len(present)] & 1
                asked.append(pc)
            elif pc == SHARED['sound']:
                sounds.append(pc)
            elif pc == SHARED['system_pen']:
                uc.mem_write(uc.reg_read(UC_ARM_REG_R0), pack('<2i', 255, 255))
            elif pc == layout['models'][0]:
                result = IMAGES+0x800
            uc.reg_write(UC_ARM_REG_R0, result)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at)
                 for at in (*SHARED.values(), *layout['models'])]
        arm.ctl_flush_tb()  # code that ran before has no hooks in it

        def sync():
            native.listState((c.c_int*len(state))(*(read(*field) for field in state)), 1)

        def animate_labels():
            for slot in present:
                frame = max(0, read(FRAMES+16*slot, 'i')+read(CONTEXT+SLOT*slot+0x12C, 'i'))
                write(FRAMES+16*slot, 'i', min(frame, layout['unrolled']))
            sync()

        def check(phase, argument=0, probe=()):
            """Runs one tick on both sides and compares every field."""
            nonlocal ticks
            sounds.clear(), asked.clear()
            entry = layout[('open', 'arrive', 'leave', 'input', 'roll')[phase]]
            call(entry, CONTEXT)
            result = native.listTick(phase, argument, (c.c_int*8)(*probe))
            mine = (c.c_int*len(state))()
            native.listState(mine, 0)
            expected = [read(*field) for field in state]
            assert list(mine) == expected, (mobile, page, phase, argument, probe, [
                (i, a, b) for i, (a, b) in enumerate(zip(mine, expected)) if a != b])
            assert (result & 15 == 1) == bool(sounds), (mobile, phase, result)
            for slot in range(5):  # both layers move together
                at = CONTEXT+SLOT*slot
                if slot in present:
                    assert arm.mem_read(at+0x180, 4) == arm.mem_read(at+FRONT_LAYER+0x180, 4)
                    assert arm.mem_read(at+0x18C, 4) == arm.mem_read(at+FRONT_LAYER+0x18C, 4)
            ticks += 1
            return result

        for session in range(150):
            page = rng.randrange(layout['pages'])
            items = unpack('<5i', arm.mem_read(layout['items']+20*page, 20))
            links = unpack('<5i', arm.mem_read(layout['links']+20*page, 20))
            count, = unpack('<i', arm.mem_read(layout['counts']+4*page, 4))
            present = [slot for slot in range(5) if items[slot] >= 0]
            arm.mem_write(CONTEXT, bytes(0x2000)), arm.mem_write(VIEW, bytes(0x200))
            for slot in range(6):
                arm.mem_write(CONTEXT+SLOT*slot+0x11C, pack('<I', FRAMES+16*slot))
                arm.mem_write(CONTEXT+SLOT*slot+0x92C, pack('<I', IMAGES+16*slot))
            arm.mem_write(CONTEXT+0x13AC, pack('<3I', VIEW, SUBSCREENS, SUBSCREENS+16))
            write(VIEW+0x14E, 'h', page)
            native.listPage((c.c_int*5)(*(item >= 0 for item in items)), (c.c_int*5)(*links), mobile)
            # Slots without a model keep whatever the last page left there.
            sync()
            check(0, count)

            if session % 5 == 0:  # item 0 never arrives on a page that starts half a step off
                check(1, 0)
                write(CONTEXT+0xFB4, 'h', 0)
                sync()
                check(0, count)
            start = rng.randrange(1, count+1)
            write(VIEW+0x15C, 'i', start)
            for tick in range(200):
                done = check(1, start) & 16
                assert bool(done) == (read(phase_at, 'B') == 8)
                if done:
                    break
            assert done

            pen, pressed, idle = (255, 255), False, 0
            for tick in range(rng.randrange(40, 250)):
                write(phase_at, 'B', 8)
                animate_labels()
                # With no model in front, the game would write through the ring's speed
                # as if it were a pointer. That needs this state, so it never happens.
                if rng.random() < 0.04 and read(CONTEXT+0xFB2, 'b') != 5:
                    write(CONTEXT+0xFC2, 'h', rng.choice((225, 270)))
                if rng.random() < 0.05:
                    slot, angle = rng.choice(present), rng.choice((0x3FFB, 0x3FFC, 0x3FFD, 0xBFF3, 0xBFF4, 0xBFF5))
                    write(CONTEXT+SLOT*slot+0x180, 'H', angle)
                    write(CONTEXT+SLOT*slot+FRONT_LAYER+0x180, 'H', angle)
                sync()
                touched = released = False
                if not pressed and rng.random() < 0.4:
                    touched = pressed = True
                    pen = rng.randrange(256), rng.choice((71, 72, 73, rng.randrange(192)))
                    start_pen, limit = pen, rng.choice((0, 0, 20, 21, 36, 60))
                elif pressed and rng.random() < 0.35:
                    released, pressed = True, False
                elif pressed and limit:
                    reach = rng.choice((1, 8, 20, 21, 35, 36, 69, 70, 71, 139, 140, limit))
                    pen = (min(255, max(0, start_pen[0]+rng.choice((-1, 0, 1))*(reach if limit == 60 else min(reach, limit)))),
                           min(191, max(0, start_pen[1]+rng.choice((-1, 0, 1))*rng.choice((1, 20, 21)))))
                held = rng.choice((0, 0, 0, 0, 0, 16, 32, 48, 15))
                blocked = rng.random() < 0.1
                remote = rng.randrange(1, 5) if blocked and rng.random() < 0.3 else 5
                hits[0] = rng.choice((0, 2, 4, 8, 16, 2, 4, 8, 16, 6, 30))
                arm.mem_write(TOUCH, pack('<I', 1))
                arm.mem_write(TOUCH+0x14, pack('<2I', *((1, 0) if touched else (0, 1) if released else (1, 1))))
                arm.mem_write(TOUCH+0x2C, pack('<2i', *pen))
                arm.mem_write(PAD+4, pack('<4H', held, *(rng.randrange(1 << 16) for _ in range(3))))
                flags = unpack('<I', arm.mem_read(VIEW+0x158, 4))[0] & 8
                if remote != 5:
                    flags |= 1
                elif blocked:
                    flags |= rng.choice((4, 16, 0))
                opened = 4 if not blocked or flags & 21 else 3
                arm.mem_write(VIEW+0x158, pack('<I', flags))
                arm.mem_write(VIEW+0x151, pack('<b', remote if remote != 5 else 0))
                arm.mem_write(SUBSCREENS, bytes([opened])), arm.mem_write(SUBSCREENS+16, b'\0')
                if rng.random() < 0.05 and read(phase_at+2, 'B') == 1 and read(CONTEXT+0xFB4, 'h') > 1:
                    # A fast turn needs a longer drag than the arithmetic allows.
                    speed = rng.choice((2, 3))
                    revolution = count*read(CONTEXT+0xFC0, 'h')
                    for at, value in ((0xFBC, speed), (0xFB4, revolution+rng.randrange(3)), (0xFB6, 1820*speed)):
                        write(CONTEXT+at, 'h', value)
                    write(CONTEXT+0xFBE, 'h', rng.randrange(1, 2*count+1))
                    sync()
                result = check(3, probe=(*pen, touched, released, held, not blocked, remote, hits[0]))
                flags, = unpack('<I', arm.mem_read(VIEW+0x158, 4))
                assert bool(flags & 2) == (result & 15 == 2)
                turns, chosen = turns+(result & 15 == 1), chosen+(result & 15 == 2)

            if read(phase_at+2, 'B') == 0 and not read(CONTEXT+0xFB4, 'h'):
                if rng.random() < 0.2:  # a page that has not turned into place yet
                    write(CONTEXT+0xFC2, 'h', 225)
                    sync()
                for tick in range(400):
                    write(phase_at, 'B', rng.choice((6, 8)) if tick % 2 else 8)
                    fast = read(phase_at, 'B') == 6
                    write(phase_at+3, 'B', 9)
                    if fast and read(phase_at+2, 'B') == 2:
                        check(4, 1)
                        continue
                    write(phase_at, 'B', 8)
                    animate_labels()
                    done = check(2) & 16
                    assert bool(done) == (read(phase_at+3, 'B') == 2)
                    if done:
                        break
                assert done

        for case in range(1500):
            page = rng.randrange(layout['pages'])
            items = unpack('<5i', arm.mem_read(layout['items']+20*page, 20))
            present = [slot for slot in range(5) if items[slot] >= 0]
            write(VIEW+0x14E, 'h', page)
            depth = rng.choice((0, 17656, 17657, 17658, 18832, 18833, 18834, rng.randrange(18834)))
            ring = rng.choice((0, 1112, 1113, 1114, 1183, 1184, 1185, rng.randrange(1188)))
            appear = case % 2
            for slot in range(5):
                write(CONTEXT+SLOT*slot+0x48, 'i', depth), write(CONTEXT+SLOT*slot+0x818, 'i', depth)
            arm.mem_write(CONTEXT+0xFF4, pack('<3i', ring, ring, ring))
            write(phase_at, 'B', 99), write(phase_at+3, 'B', 99)
            arm.mem_write(0x020E0ADC, bytes(4))  # nothing is loading
            call(layout['appear' if appear else 'close'], CONTEXT)
            values = (c.c_int*2)(depth, ring)
            done = native.listEntranceTick(values, appear)
            assert [*unpack('<3i', arm.mem_read(CONTEXT+0xFF4, 12))] == [values[1]]*3
            for slot in present:
                assert read(CONTEXT+SLOT*slot+0x48, 'i') == values[0] == read(CONTEXT+SLOT*slot+0x818, 'i')
            assert bool(done) == (read(phase_at, 'B') != 99 or read(phase_at+3, 'B') != 99), (case, done)
        for hook in hooks:
            arm.hook_del(hook)
    assert turns > 400 and chosen > 50, (turns, chosen)
    print(f'Matched {ticks:,} list carousel ticks with {turns:,} turns and {chosen:,} choices, and 3,000 entrance steps')
