"""Resident code 02013D6C to 02016734: whole sessions with the save file on one chip, compared after every step."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn.arm_const import UC_ARM_REG_R1

from screen_harness import Screen

CONTEXT, SAVE_POINTER, SAVE, SECONDS, SOURCE = 0x02089AF8, 0x02089AF4, 0x02240000, 0x02250000, 0x02260000
BUFFERS, HALF, STATE_SIZE = 0x02270000, 0x8000, 0x1C6C
# The order of `Job`
POLLS = [0x02013D6C, 0x02013EE0, 0x02014048, 0x020142A8, 0x02014304, 0x0201436C, 0x0201541C, 0x02015490, 0x020153B8, 0x02015258]
MAGIC, OPTIONS, TITLE, BOXES, PROGRESS, ALL, SAVING, SAVING_ALL, SAVING_OPTIONS, CREATING = range(10)


class Card:
    def __init__(self, rom):
        self.screen = screen = Screen(rom, 6)
        self.data, self.status, self.fail, self.operations, self.now = bytearray(b'\xff' * 2 * HALF), 0, -1, 0, 0
        self.live, self.strict = {}, False
        screen.install({
            0x0203E108: lambda: 5, 0x0204A7CC: self.lock, 0x0204A7BC: self.lock,
            0x0204AD5C: self.identify, 0x0204A81C: lambda: self.status, 0x0204AEA4: lambda: 2 * HALF, 0x0204AEB8: lambda: 1,
            0x0204AECC: self.transfer, 0x0204AD50: lambda: 0,
            0x0204A268: lambda: 0, 0x0204A018: lambda a, b: 0, 0x0204A694: self.clock,
            0x0201FBD0: self.allocate, 0x0201FB50: self.free,
            0x02042738: lambda source, to, size: screen.write(to, screen.read(source, size))})
        screen.write(SAVE_POINTER, pack('<I', SAVE))

    def lock(self, number):
        assert number in (0, 5)  # Saving the options alone takes no number of its own.

    def fails(self):
        self.operations += 1
        return self.operations - 1 == self.fail

    def identify(self, kind):
        assert kind == 0x1001
        self.status = int(self.fails())

    def transfer(self, source, to, size, callback):
        write = self.screen.stack(2) == 8
        assert self.screen.stack(2) in (6, 8) and callback == 0
        failing, place = self.fails(), source % HALF
        self.status = 0
        if write:
            assert size <= 256 and to + size <= 2 * HALF
            self.status = int(failing)
            if not failing:
                self.data[to:to + size] = self.screen.read(source, size)
        else:
            assert source + size <= 2 * HALF
            self.status = int(failing and (self.strict or not place or place >= 0x5B4 or (place >= 12 and size > 3)))
            if not self.status:
                self.screen.write(to, bytes(self.data[source:source + size]))

    def clock(self):
        self.screen.arm.reg_write(UC_ARM_REG_R1, self.now >> 32)
        return self.now & 0xFFFFFFFF

    def allocate(self, heap, size):
        at = next(BUFFERS + 0x5000 * i for i in range(24) if BUFFERS + 0x5000 * i not in self.live)
        self.screen.write(at, b'\0' * size)
        self.live[at] = size
        return at

    def free(self, heap, at):
        del self.live[at]


def compare_save_file(rom, native, chains=60, sessions=14, seed=0x02013D6C):
    rng, card = Random(seed), Card(rom)
    few = lambda *values: rng.choice(values)
    screen, counts = card.screen, Counter()
    for chain in range(chains):
        card.data[:] = b'\xff' * len(card.data)
        card.live.clear()
        screen.write(CONTEXT, bytes(0x44))
        state = bytearray(rng.randbytes(STATE_SIZE))
        state[0x1118:0x1120] = pack('<q', rng.randrange(1 << 30))
        state = (c.c_uint8 * STATE_SIZE)(*state)
        screen.write(SAVE, bytes(state))
        out, seconds, taken, operations = (c.c_uint32 * 13)(), c.c_uint32(), (c.c_uint8 * 0x4002)(), c.c_int()
        mine = (c.c_uint8 * len(card.data))(*card.data)

        def native_step(what, job=0, piece=0, measure=0, boxes=None):
            native.saveFileStep(what, job, mine, c.c_uint64(card.now), card.fail, c.byref(operations), state, boxes, piece, measure, c.byref(seconds), out, taken)

        native_step(0)
        for number in range(sessions):
            job = CREATING if number == 0 else few(*range(10), SAVING, SAVING, SAVING_ALL, SAVING_ALL, ALL, ALL)
            card.now = few(rng.randrange(1 << 31), rng.randrange(1 << 33))
            card.fail = few(-1, -1, -1, 0, rng.randrange(12), rng.randrange(400)) if number else -1
            card.operations = operations.value = 0
            source = None
            if job >= SAVING:  # the game goes on between the saves
                for _ in range(40):
                    at = rng.randrange(STATE_SIZE)
                    if not 0x1114 <= at < 0x1124:
                        state[at] = rng.randrange(256)
                if rng.random() < .2:
                    clock = few(-1, -rng.randrange(1 << 40), card.now - rng.randrange(4000000), card.now + 5)
                    state[0x1118:0x1120] = list(pack('<q', clock))
                screen.write(SAVE, bytes(state))
                records = rng.randbytes(0x4002)
                screen.write(SOURCE, records)
                source = (c.c_uint8 * 0x4002)(*records)
                piece = few(0, 0, 1, 32, 100, 128, 200, 256, 1000)
                measure = few({SAVING: 0, SAVING_ALL: 1, SAVING_OPTIONS: 2, CREATING: 4}[job], 3, 5)
                screen.call(0x020165B0, SOURCE, piece, measure)
                native_step(2, 0, piece, measure, source)
            else:
                if rng.random() < .15:  # damage
                    at = few(0, 2, few(0, HALF) + rng.randrange(0x5B4), few(0, HALF) + rng.randrange(0x5B4, 0x45FE))
                    card.data[at] ^= 1 << rng.randrange(8)
                    mine[at] = card.data[at]
                screen.call(0x02015200, 7)
                native_step(1)
            for polls in range(3000):
                native_step(3, job)
                theirs = screen.call(POLLS[job], SECONDS)
                place = chain, number, job, polls, card.fail
                w = lambda at: screen.word(CONTEXT + at)
                b = lambda at: screen.read(CONTEXT + at, 1)[0]
                buffer = w(0x2C)
                got = [theirs, w(0), w(4), w(8), w(12), w(16), w(24), b(0x1E), w(32), w(40), w(56), w(60), int(buffer != 0)]
                expected = list(out)
                if got[6] == 2:  # The flags come from a word that was never read.
                    got[5] = expected[5] = 0
                assert got == expected, (place, [hex(v) for v in got], [hex(v) for v in expected])
                assert bytes(mine) == card.data and operations.value == card.operations, place
                actual, own = screen.read(SAVE, STATE_SIZE), bytes(state)
                assert actual[:0x1120] == own[:0x1120] and actual[0x1124:] == own[0x1124:], (place, [hex(i) for i in range(STATE_SIZE) if actual[i] != own[i]][:9])
                if theirs:
                    break
            else:
                raise AssertionError((place, 'no end'))
            counts[job, theirs] += 1
            counts['polls'] += polls + 1
            if theirs == 1:
                if job in (BOXES, ALL):
                    at = screen.word(SAVE + 0x1120)
                    assert screen.read(at, 0x4002) == bytes(taken), place
                    del card.live[at]
                if job == TITLE:
                    assert screen.word(SECONDS) == seconds.value, place
                assert not card.live, (place, card.live)
            if theirs == 2:
                screen.write(CONTEXT + 0x10, pack('<I', out[5]))
            if theirs != 1:  # as after the restart the message asks for
                card.live.clear()
                screen.write(CONTEXT, bytes(0x44))
                native_step(0)
            screen.write(SAVE, bytes(state))
    for job in range(10):
        assert counts[job, 1] > 5, (job, counts)
    assert counts[MAGIC, 4] and counts[ALL, 3] and counts[SAVING, 3] and counts[SAVING, 2]
    print(f"Save file: {counts['polls']:,} steps of {chains * sessions} sessions match")


def compare_save_blocks(rom, native, cases=300, seed=0x02012E6C):
    rng, card = Random(seed), Card(rom)
    screen, kinds, card.strict = card.screen, Counter(), True
    for case in range(cases):
        card.live.clear()
        index = 3 if case % 2 else rng.randrange(4)
        data = bytearray(rng.randbytes(2 * HALF))
        for half in (0, HALF):
            if rng.random() < .5:
                at = 0x5B4 + half
                total = sum(unpack('>8192H', data[at:at + 16384]))
                while total >> 16:
                    total = (total & 0xFFFF) + (total >> 16)
                data[at + 16384:at + 16386] = pack('>H', ~total & 0xFFFF)
        failing = rng.choice((-1, -1, -1, 0, 1))
        # The first operation asks for the kind of chip, which works here.
        card.data[:], card.operations, card.fail, card.status = data, 0, failing + 1 if failing >= 0 else -1, 0
        out = (c.c_uint8 * 0x4002)()
        size = native.saveFileBlock((c.c_uint8 * len(data))(*data), index, failing, out)
        at = screen.call(0x02012E6C, 4, index, count=20000000)
        assert bool(at) == bool(size), (case, index, failing, at, size)
        if at:
            assert screen.read(at, size) == bytes(out[:size]), case
        kinds[index == 3, bool(at)] += 1
    assert len(kinds) == 4, kinds
    print(f'Save file: {cases} single blocks match')
