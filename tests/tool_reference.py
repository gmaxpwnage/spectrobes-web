"""Run the excavation tools, gauges and rating against overlay 5."""
import ctypes as c
from random import Random
from struct import pack, unpack

from debris_reference import field_camera
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_SP

CTX, MASK, SAVE = 0x02100000, 0x02120000, 0x02130000
OFFSETS, COLORS, TEXTURE = 0x02140000, 0x02180000, 0x021A0000
DROPS, SPRITES = 0x021C0000, 0x021D0000
TOUCH, SEEDS, SCREEN = 0x02089BD4, (0x02075070, 0x02075074), 0x02089C7C
CELLS, SOIL = 224 * 192, CTX + 0xC03C
HANDLE = 0xABCD0123

GAUGES = (("h", 0x16902), ("H", 0x16908), ("H", 0x1690A), ("H", 0x16912),
          ("h", 0x16938), ("H", 0x16910), ("I", 0x16C1C), ("H", 0x16A88))


class Machine:
    """The excavation scene in ARM memory, with sounds and drawing stubbed."""
    def __init__(self, arm, call):
        self.arm, self.call, self.events, self.calls = arm, call, [], []
        arm.mem_write(CTX, bytes(0x16C2C))
        arm.mem_write(SAVE, bytes(0x2000))
        self.put("I", CTX + 0x1683C, MASK)
        self.put("I", CTX + 0x27D0, HANDLE)
        self.put("I", CTX + 0x27CC, TEXTURE)
        self.put("I", TEXTURE + 20, 64)
        self.put("I", 0x02089AF4, SAVE)
        self.put("I", 0x020BC774, OFFSETS)
        self.put("I", 0x020BC764, COLORS)
        self.put("I", CTX + 0x27EC, DROPS)
        self.put("I", DROPS + 20, 64)
        self.put("I", 0x020BC778, DROPS + 64)
        stubs = {0x0202752C: lambda a: self.events.append(a[0] * 1000 + a[2]),
                 0x02027584: lambda a: self.events.append(-a[0]),
                 0x02013AC0: lambda a: 5}
        # Model loading, sprites and drawing.
        for entry in (0x02096F78, 0x02097910, 0x020978BC, 0x0209A748, 0x0209D99C, 0x0202E748,
                      0x0203C244, 0x0203C280, 0x0203C2BC):
            stubs[entry] = None

        def stub(machine, pc, size, handler):
            self.calls.append(pc)
            if handler:
                args = [machine.reg_read(UC_ARM_REG_R0 + i) for i in range(3)]
                machine.reg_write(UC_ARM_REG_R0, handler(args) or 0)
            machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))
        self.hooks = [arm.hook_add(UC_HOOK_CODE, stub, handler, begin=entry, end=entry)
                      for entry, handler in stubs.items()]

    def close(self):
        for hook in self.hooks:
            self.arm.hook_del(hook)

    def put(self, kind, address, *values):
        self.arm.mem_write(address, pack(f"<{len(values)}{kind}", *values))

    def get(self, kind, address, count=1):
        size = {"b": 1, "B": 1, "h": 2, "H": 2, "i": 4, "I": 4}[kind]
        values = unpack(f"<{count}{kind}", self.arm.mem_read(address, size * count))
        return values[0] if count == 1 else list(values)

    def seed(self, rng):
        seeds = rng.randrange(65536), rng.randrange(65536)
        for address, value in zip(SEEDS, seeds):
            self.put("H", address, value)
        return (c.c_uint16 * 2)(*seeds)

    def seeds(self):
        return [self.get("H", address) for address in SEEDS]

    def state(self, tool):
        get = self.get
        values = [get(kind, CTX + at) for kind, at in GAUGES]
        if tool < 3:
            values += [get("H", CTX + 0x16A86)]
        if tool == 3:
            values += [get("H", CTX + 0x16A82), get("h", CTX + 0x16C16), get("I", 0x020BC76C)]
        if tool == 4:
            values += [get("H", CTX + 0x16A82), get("h", CTX + 0x16B64), get("H", CTX + 0x16A86),
                       get("H", CTX + 0x16B38), get("H", CTX + 0x16B3A)]
            frames, places = get("H", CTX + 0x16B3C, 20), get("i", CTX + 0x16B68, 40)
            for i, frame in enumerate(frames):
                values += [frame, *places[2 * i:2 * i + 2]]
        if tool == 5:
            values += [get("H", CTX + 0x16A82), get("I", CTX + 0x16AA4), get("i", CTX + 0x16AA8),
                       get("H", SCREEN) & 31, get("H", CTX + 0x29C8), get("I", 0x020BC768)]
            frames = get("H", CTX + 0x16AAC, 10)
            places, speeds = get("i", CTX + 0x16AC0, 20), get("i", CTX + 0x16B10, 10)
            for i, frame in enumerate(frames):
                values += [frame, *places[2 * i:2 * i + 2], speeds[i]]
        if tool == 6:
            values += [get("H", CTX + 0x16C08), get("H", CTX + 0x16C0A), get("H", CTX + 0x16A86),
                       get("i", CTX + 0x16C0C), get("i", CTX + 0x16C10)]
        if tool == 7:
            values += [get("H", CTX + at) for at in (0x16A82, 0x16A9C, 0x16A9E, 0x16AA0)]
            values += get("i", CTX + 0x16A8C, 4)
        if tool == 8:
            values += [get("H", CTX + 0x16A82), get("H", CTX + 0x16A8A)]
        return values


def touches(rng, ticks):
    """A stylus that is sometimes lifted and sometimes leaves the field."""
    x, y, held = rng.randrange(224), rng.randrange(192), False
    for _ in range(ticks):
        before, previous = held, (x, y)
        held = rng.random() < (0.93 if held else 0.3)
        tapped = held and not before
        if tapped:
            x, y = rng.choice((rng.randrange(232), 223, 224, 225)), rng.randrange(192)
        elif held:
            x = min(max(x + rng.randrange(-9, 10), 0), 255)
            y = min(max(y + rng.randrange(-9, 10), 0), 191)
        yield held, tapped, x, y, *previous


def compare_tool_session(machine, native, rng, tool, ticks, camera, tables, counts):
    arm, put, get = machine.arm, machine.put, machine.get
    mode = rng.choice((0, 6))
    if rng.random() < 0.5:
        mask = bytes(rng.randrange(20, 70) if (x - 112) ** 2 + (y - 96) ** 2 < 70 ** 2 else 0
                     for y in range(192) for x in range(256))
        soil = bytes(rng.choice((80, 80, 72, 61)) for _ in range(CELLS))
    else:
        mask, soil = rng.randbytes(256 * 192), rng.randbytes(CELLS)
    texture = rng.randbytes(256 * 192 * 2)
    debris = b"".join(pack("<6i6HI", rng.randrange(-52428, 52019), rng.randrange(-40140, 39731),
                           rng.randrange(20000), *(rng.randrange(-900, 900) for _ in range(3)),
                           *(rng.randrange(65536) for _ in range(6)), rng.randrange(3))
                      for _ in range(256))
    arm.mem_write(MASK, mask)
    arm.mem_write(SOIL, soil)
    arm.mem_write(TEXTURE + 64, texture)
    arm.mem_write(CTX + 0x983C, debris)
    arm.mem_write(DROPS + 64, bytes(0x3000))
    arm.mem_write(CTX + 0x16A80, bytes(0x1A0))
    arm.mem_write(CTX + 0x16C00, bytes(0x2C))
    for address in (0x020BC768, 0x020BC76C, SCREEN):
        put("I", address, 0)
    put("H", SAVE + 120, mode << 12)
    put("H", CTX + 0x16A80, tool)
    put("h", CTX + 0x16B64, -1)
    put("H", CTX + 0x16A9C, 16)
    put("H", CTX + 0x29C8, 1)
    sturdy, mineral, collected = (rng.random() < 0.3 for _ in range(3))
    item = rng.randrange(1, 65)
    put("h", CTX + 0x16858, sturdy)
    put("h", CTX + 0x16850, mineral)
    put("H", CTX + 0x1684C, item)
    put("Q", SAVE + 0x1544, 1 << item - 1 if collected else 0)
    put("B", SAVE + 0x1559, 200)
    certain = 1 if sturdy else 2 if mineral and collected else 0
    pressure, damage, shown, percent = rng.randrange(9000), rng.randrange(15), rng.randrange(80), rng.randrange(100)
    uses = rng.randrange(4)
    for (kind, at), value in zip(GAUGES, (pressure, damage, shown, percent, uses, 0, 0, 0)):
        put(kind, CTX + at, value)

    session = native.openTools(*tables, camera)
    native.setToolField(session, mask, soil, texture, HANDLE, mode, debris)
    native.setGauges(session, (c.c_int * 5)(pressure, damage, shown, percent, uses))
    offsets, colors = (c.c_uint * 60000)(), (c.c_uint16 * 60000)()
    result, values = (c.c_int * 64)(), (c.c_int * 80)()
    weights = bytes(arm.mem_read(0x020B0084 + 225 * min(tool, 2), 225))
    strength, contact = get("H", 0x020AFB20 + 2 * min(tool, 2)), get("H", 0x020AFB18 + 2 * min(tool, 2))
    column = rng.randrange(-20, 5)
    for tick, touch in enumerate(touches(rng, ticks)):
        held, tapped, x, y, px, py = touch
        put("H", TOUCH + 2, held | tapped << 2)
        put("HH"[0], TOUCH + 20, px, py)
        put("H", TOUCH + 40, x, y)
        start = rng.choice((0, 0, 0, CELLS - 40)) if tool in (4, 7) else 0
        put("H", 0x020BC760, start)
        flag, done = 0, False
        if tool == 3:
            if get("H", CTX + 0x16A82) == 1:
                column += rng.randrange(0, 12)
                done = column > 230
            flag = column
            put("I", CTX + 0x2984, done << 1)
        if tool == 7:
            flag = rng.random() < 0.6
            put("I", CTX + 0x16C20, flag)
        if tool == 8:
            flag = get("H", CTX + 0x16A8A)
            if flag:
                flag += rng.randrange(1, 30)
                put("H", CTX + 0x16A8A, flag)
        put("H", CTX + 0x16A84, 99)
        seeds = machine.seed(rng)
        machine.events.clear()
        machine.calls.clear()
        if tool == 3 and get("H", CTX + 0x16A82) == 1:
            put("h", CTX + 0x16C14, column)
        machine.call(0x02097FD8, CTX, count=40_000_000)
        busy = native.tickTool(session, tool, (c.c_int * 12)(*touch, flag, done, certain, start, strength, contact),
                        weights, seeds, result)
        where = tool, tick
        assert list(result[3:3 + result[2]]) == machine.events, (where, result[3:3 + result[2]], machine.events)
        assert list(seeds) == machine.seeds(), where
        expected = machine.state(tool)
        native.readTool(session, tool, values)
        actual = list(values[:len(expected)])
        assert actual == expected, (where, [(i, a, b) for i, (a, b) in enumerate(zip(actual, expected)) if a != b])
        assert c.string_at(native.toolSoil(session), CELLS) == arm.mem_read(SOIL, CELLS), where
        assert c.string_at(native.toolDebris(session), 10240) == arm.mem_read(CTX + 0x983C, 10240), where
        count = get("H", 0x020BC760)
        assert count == result[1] & 0xFFFF, (where, count, result[1])
        native.toolUploads(session, offsets, colors)
        if count > start:
            assert [0x06820000 + n & 0xFFFFFFFF for n in offsets[start:count]] == \
                get("I", OFFSETS + 4 * start, count - start + 1)[:-1], where
            assert bytes(colors)[2 * start:2 * count] == arm.mem_read(COLORS + 2 * start, 2 * (count - start)), where
        used, broke, spent = result[0] & 1, result[0] >> 1 & 1, result[0] >> 2
        assert used == (get("H", CTX + 0x16A84) == tool) and broke == (0x02096F78 in machine.calls), where
        assert spent == (0x02013AC0 in machine.calls), where
        if tool > 2 and tool != 6:
            assert busy == bool(get("H", CTX + 0x16A82)), where
        if tool == 4:
            words = arm.mem_read(DROPS + 64, 0x3000)
            drops = c.string_at(native.toolDrops(session), CELLS)
            for row in range(192):
                packed = int.from_bytes(words[row * 64:row * 64 + 56], "little")
                line = drops[row * 224:(row + 1) * 224]
                assert packed == sum(drop << 2 * i for i, drop in enumerate(line) if drop), (where, row)
        counts[tool] += 1
    assert get("B", SAVE + 0x1559) == 200 - (uses - get("h", CTX + 0x16938))
    native.closeTools(session)


def compare_tools(arm, call, native):
    machine, rng = Machine(arm, call), Random(58)
    camera = field_camera(arm)
    tables = bytes(arm.mem_read(0x02073580, 258)), bytes(arm.mem_read(0x0206F47C, 16384))
    native.openTools.restype = native.toolSoil.restype = native.toolDrops.restype = c.c_void_p
    native.toolDebris.restype = c.c_void_p
    for name in ("openTools", "closeTools", "setToolField", "tickTool", "setGauges", "readTool",
                 "toolSoil", "toolDrops", "toolDebris", "toolUploads"):
        getattr(native, name).argtypes = None
    wrap = c.c_void_p

    class Native:  # Passes session handles as pointers.
        def __getattr__(self, name):
            function = getattr(native, name)
            if name == "openTools":
                return lambda *a: wrap(function(*a))
            return function
    counts = [0] * 9
    for tool, sessions, ticks in ((0, 4, 150), (1, 4, 150), (2, 4, 150), (3, 40, 60), (4, 6, 170),
                                  (5, 40, 190), (6, 8, 80), (7, 4, 200), (8, 20, 60)):
        for _ in range(sessions):
            compare_tool_session(machine, Native(), rng, tool, ticks, camera, tables, counts)
    for percent in range(100):
        for _ in range(40):
            seeds = machine.seed(rng)
            assert call(0x02098370, percent) == native.extractionOdds(percent, seeds), percent
    machine.close()
    print(f"Matched {sum(counts):,} ticks of the nine excavation tools")


def compare_gauges(arm, call, native):
    machine, rng = Machine(arm, call), Random(59)
    put, get = machine.put, machine.get
    sprites = {}
    for slot, base in enumerate((*(0x16948 + 4 * i for i in range(10)), *(0x169A4 + 4 * i for i in range(3)),
                                 0x169A0, *(0x169D0 + 4 * i for i in range(9)), 0x169B4, 0x16A30,
                                 0x169B0, 0x169F4, 0x16994, 0x16998)):
        sprites[base] = SPRITES + 64 * slot
        put("I", CTX + base, sprites[base])
    art = lambda base: get("I", sprites[base] + 8)
    words = lambda address, count: get("I", address, count)
    created = []

    def create(machine_, pc, size, data):
        created.append(pc)
        machine_.reg_write(UC_ARM_REG_R0, SPRITES + 0x1000 + 64 * len(created))
        machine_.reg_write(UC_ARM_REG_PC, machine_.reg_read(UC_ARM_REG_LR))
    hook = arm.hook_add(UC_HOOK_CODE, create, None, begin=0x0201D068, end=0x0201D068)

    groups = [words(0x020BB078, 5)] * 3 + [words(0x020BB270, 8)] * 3 + [words(0x020BB290, 8)] * 3
    faces, ranks = words(0x020BAF6C, 4), words(0x020BAF4C, 4)
    out = (c.c_int * 16)()
    cracks, steps = 0, get("H", 0x020B1858, 9)
    # Many rolls on both sides of every step in the table of chances.
    rolls = [(step - side, level) for step in steps for side in (0, 1) for level in range(6)] * 120
    for case in range(6000 + len(rolls)):
        value = rng.choice((rng.randrange(18000), rng.randrange(9900, 10100), rng.randrange(16000, 16200)))
        shown, level = rng.randrange(16128), rng.randrange(6)
        damage, sturdy = rng.choice((0, 3, 14, 15)), rng.random() < 0.1
        tool = rng.choice((0, 1, 5))
        alarm, ticks = rng.randrange(2), rng.randrange(4)
        if case >= 6000:
            value, level = rolls[case - 6000]
            damage, sturdy, tool, ticks = 0, 0, 0, 3
        for at, kind, number in ((0x16902, "h", value), (0x16904, "h", shown), (0x16906, "H", alarm),
                                 (0x16908, "H", damage), (0x1690C, "H", ticks), (0x1690E, "H", 99),
                                 (0x16858, "h", sturdy), (0x16880, "H", level), (0x16A80, "H", tool)):
            put(kind, CTX + at, number)
        seeds = machine.seed(rng)
        machine.events.clear()
        call(0x020A124C, CTX)
        state = (c.c_int * 7)(value, shown, alarm, ticks, 0, damage != 15 and not sturdy and tool != 5, level)
        count = native.tickPressure(state, seeds, out)
        assert list(out[11:11 + count]) == machine.events, case
        assert list(seeds) == machine.seeds(), case
        assert get("H", CTX + 0x16908) == damage + out[0], case
        assert list(state[:5]) == [get("h", CTX + 0x16902), get("h", CTX + 0x16904), get("H", CTX + 0x16906),
                                   get("H", CTX + 0x1690C), get("H", CTX + 0x1690E)], (case, list(state))
        assert art(0x169B4) == faces[out[1]], case
        for i in range(9):
            assert art(0x169D0 + 4 * i) == groups[i][out[2 + i]], (case, i)
        cracks += out[0]
    assert cracks > 100

    cells = words(0x020BB250, 8)
    for damage in range(16):
        for shown in range(80):
            for repaired in (0, 1):
                put("H", CTX + 0x16908, damage, shown)
                put("H", CTX + 0x16910, repaired)
                call(0x020A10F4, CTX)
                state = (c.c_int * 3)(damage, shown, repaired)
                native.tickDamage(state, out)
                assert list(state[:2]) == get("H", CTX + 0x16908, 2) and get("H", CTX + 0x16910) == state[2]
                for i in range(10):
                    hidden = get("i", sprites[0x16948 + 4 * i] + 20) == -64 << 16
                    assert hidden == (out[i] == 8) and (hidden or art(0x16948 + 4 * i) == cells[out[i]]), (damage, shown, i)

    digits = words(0x020BB53C, 10)
    for percent in range(101):
        for ready in (0, 1):
            put("H", CTX + 0x16912, percent, ready)
            machine.events.clear()
            call(0x020A0F40, CTX)
            appeared = native.tickCleaning(percent, ready, out)
            assert machine.events == [5131] * appeared and get("H", CTX + 0x16914) == out[4]
            assert [art(0x169A4 + 4 * i) for i in range(3)] == [digits[n] for n in out[:3]]
            assert art(0x169A0) == ranks[out[3]], percent

    counts = words(0x020BB514, 10)
    for uses in range(-1, 100):
        call(0x020A0E00, CTX + 0x16994, uses & 0xFFFFFFFF)
        if uses < 0:
            assert art(0x16994) == 0x020B0E04 and get("i", sprites[0x16998] + 20) == -64 << 16
        else:
            assert (art(0x16994), art(0x16998)) == (counts[uses // 10], counts[uses % 10])

    for prompt in range(4):
        for visible in (0, 1):
            created.clear()
            put("H", CTX + 0x16916, prompt)
            put("I", 0x020BC780, visible)
            put("I", CTX + 0x169B0, sprites[0x169B0])
            put("I", CTX + 0x169F4, sprites[0x169F4])
            call(0x020A0188, CTX)
            state = (c.c_int * 2)(prompt, visible)
            native.tickPrompt(state)
            assert list(state) == [get("H", CTX + 0x16916), get("I", 0x020BC780)] and len(created) == 2 * (prompt == 1)

    native.rateExcavation.restype = c.c_uint
    for case in range(4000):
        damage, minutes, seconds = rng.randrange(16), rng.choice((0, 0, 1, 2, 50)), rng.randrange(60)
        scans = rng.choice((0, 1, 300, 301, 1800, 1801, 3600, 3601, 32766, 32767, 50000))
        percent, last, active = rng.randrange(95, 101), rng.randrange(9), rng.randrange(9)
        for at, number in ((0x16908, damage), (0x16922, minutes), (0x16924, seconds), (0x16912, percent),
                           (0x16A84, last), (0x16A80, active)):
            put("H", CTX + at, number)
        put("I", CTX + 0x1691C, scans)
        values = (c.c_uint * 7)(damage, minutes, seconds, scans, percent, last, active)
        assert call(0x020A18F8, CTX) == native.rateExcavation(values), list(values)
        rare, color = rng.randrange(2), rng.randrange(2)
        put("h", CTX + 0x16852, rare, 0, color, 0, 77)
        call(0x0209F9C4, CTX)
        fossil = (c.c_int * 3)(rare, color, 77)
        native.gradeFossil(fossil, damage, last, active)
        assert list(fossil) == [get("h", CTX + at) for at in (0x16852, 0x16856, 0x1685A)], (case, list(fossil))
        total = rng.choice((1499, 1500, 4999, 5000, 49999, 50000, 60000, rng.randrange(60001)))
        assert call(0x0209F7D0, total) == native.levelFor(total)
    arm.hook_del(hook)
    machine.close()
    print(f"Matched {6000 + len(rolls):,} pressure updates with {cracks:,} cracks, the damage, cleaning and "
          "counter gauges, and 4,000 ratings")


def compare_slabs(arm, call, native):
    machine, rng = Machine(arm, call), Random(60)
    put, get = machine.put, machine.get
    camera = field_camera(arm)
    tables = bytes(arm.mem_read(0x02073580, 258)), bytes(arm.mem_read(0x0206F47C, 16384))
    native.openSlabs.restype = c.c_void_p
    for _ in range(1500):
        seeds = machine.seed(rng)
        assert call(0x0209F5E0) == native.slabCount(seeds)

    corners, centers = (c.c_int16 * 2880)(), (c.c_int16 * 960)()
    texture, motion, state = (c.c_int * 1920)(), (c.c_int * 4160)(), (c.c_int * 17)()
    frames = finished = 0
    for session in range(20):
        arm.mem_write(CTX + 0x29C8, bytes(0x983C - 0x29C8))
        count = session % 9
        put("H", CTX + 0x1693A, count)
        put("H", CTX + 0x16920, 0)
        seeds = machine.seed(rng)
        call(0x0209C57C, CTX)
        rock = c.c_void_p(native.openSlabs(count, seeds))
        assert list(seeds) == machine.seeds(), count
        for tick in range(150):
            native.readSlabs(rock, corners, texture, centers, motion, state)
            assert get("H", CTX + 0x29CA) == state[16]
            assert get("H", CTX + 0x29CC, 8) == state[0:16:2], (session, tick)
            assert [call(0x02097E88, CTX)] == [not any(state[0:16:2])]
            if tick == 0:
                for i in range(count):
                    assert get("i", CTX + 0x65DC + 12 * i, 3) == [0, 0, state[2 * i + 1]]
                    assert bytes(corners)[720 * i:720 * (i + 1)] == arm.mem_read(CTX + 0x29DC + 720 * i, 720), i
                    assert bytes(texture)[960 * i:960 * (i + 1)] == arm.mem_read(CTX + 0x47DC + 960 * i, 960), i
                    assert bytes(centers)[240 * i:240 * (i + 1)] == arm.mem_read(CTX + 0x405C + 240 * i, 240), i
            packed = b"".join(pack("<6i6HI", *motion[i:i + 13]) for i in range(0, 4160, 13))
            assert packed == arm.mem_read(CTX + 0x663C, 12800), (session, tick)
            tapped, x, y = rng.random() < 0.15, rng.choice((rng.randrange(232), 223, 224)), rng.randrange(192)
            put("H", TOUCH + 2, 5 * tapped)
            put("H", TOUCH + 40, x, y)
            put("H", CTX + 0x16920, 0)
            seeds = machine.seed(rng)
            machine.events.clear()
            call(0x02097EBC, CTX)
            result = native.tickSlabs(rock, tapped, x, y, seeds, *tables, camera)
            assert result & 3 == get("H", CTX + 0x16920) + 2 * (machine.events == [1132]), (session, tick)
            assert list(seeds) == machine.seeds()
            frames += 1
        finished += result >> 2
        native.closeSlabs(rock)
    assert finished > 10
    arm.mem_write(CTX + 0x405C, bytes(0x983C - 0x405C))
    for x in (-55501, -55500, 0, 42394, 42395):
        for y in (-41985, -41984, 0, 42803, 42804):
            put("i", CTX + 0x663C, x, y, 0, 0, 0, 0)
            put("I", CTX + 0x6660, 1)
            call(0x02099E90, CTX)
            assert get("I", CTX + 0x6660) == native.shardState(x, y), (x, y)

    pool = c.create_string_buffer(10240)
    for tool in (0, 7):
        for breath in (0, 1):
            pool.raw = b"".join(pack("<6i6HI", *(rng.randrange(-60000, 60000) for _ in range(6)),
                                     *(rng.randrange(65536) for _ in range(6)), i % 3) for i in range(256))
            arm.mem_write(CTX + 0x983C, pool.raw)
            put("H", CTX + 0x16A80, tool)
            put("I", CTX + 0x16C20, breath)
            call(0x0209CC74, CTX)
            if breath and tool != 7:
                native.blowDebris(pool)
            assert pool.raw == arm.mem_read(CTX + 0x983C, 10240), (tool, breath)
    for entry, counter, blower in ((0x020A1B08, 0x020BC788, 1), (0x020A1B64, 0x020BC784, 0)):
        loud = c.c_uint(0)
        put("I", counter, 0)
        for tick in range(400):
            samples = bytearray(rng.randrange(120) for _ in range(64))
            samples[rng.randrange(64)] = rng.choice((136, 137, 208, 209, 250)) if tick % 9 else 100
            arm.mem_write(0x020BC7C0, bytes(samples))
            assert call(entry) == native.hearBreath(c.byref(loud), bytes(samples), blower), (blower, tick)
            assert get("I", counter) == loud.value
    machine.close()
    print(f"Matched {frames:,} ticks of 20 rock covers, the slab counts, gusts and breath detection")


def compare_finds(arm, call, native):
    """Stores finds in the save data and lays out the experience numbers."""
    rng = Random(39)
    texts, cube = [], [0]
    heap, record = 0x021E0000, 0x021E8000
    digit_texts = unpack("<10I", arm.mem_read(0x020BB5B4, 40))

    def stub(machine, pc, size, handler):
        args = [machine.reg_read(UC_ARM_REG_R0 + i) for i in range(4)]
        machine.reg_write(UC_ARM_REG_R0, handler(args) or 0)
        machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))

    def show_text(args):
        text, = unpack("<I", arm.mem_read(arm.reg_read(UC_ARM_REG_SP), 4))
        texts.append((args[2] - (1 << 32) if args[2] >> 31 else args[2], args[3], text))
        return 0x021F0000

    def load_mineral(args):
        arm.mem_write(record + 0x4C, pack("<I", rng.getrandbits(32) & ~4 | cube[0] << 2))
        return record

    stubs = {0x0201FBD0: lambda a: heap, 0x0201FB50: lambda a: 0, 0x02023530: load_mineral,
             0x0201D068: show_text}
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, handler, begin=entry, end=entry) for entry, handler in stubs.items()]
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, bytes(0x16C2C))
    for case in range(3000):
        values = [rng.choice((0xFFFE, 12)), rng.choice((0, 1, 2, 3, 4, 7)), rng.randrange(2),
                  rng.choice((0, 1, 14, 15)), rng.choice((1, 32, 33, 39, 40, 64, rng.randrange(1, 65))),
                  rng.randrange(2), rng.randrange(2), rng.randrange(2), rng.randrange(2), rng.randrange(4),
                  rng.choice((0, 25, 50, 80)), 0, 0]
        event, count, seen, damage, item, mineral, cube[0], variant, rare, color, quality, *_ = values
        minerals = bytes(rng.randrange(256) for _ in range(8))
        counts = bytes(rng.choice((0, 5, 98, 99, 100)) for _ in range(72))
        used = rng.choice((0, 1, 5, 6, 7, 98, 99, rng.randrange(100)))
        fossils = b"".join(pack("<HBB", rng.randrange(1, 60), 25, 1) for _ in range(used)).ljust(396, b"\0")
        arm.mem_write(SAVE, bytes(0x1600))
        for offset, data in ((4, pack("<HH", event, count)), (8 + 4 * (167 // 32), pack("<I", seen << 167 % 32)),
                             (0x1544, minerals), (0x1504, counts[:64]), (0x12E8, fossils)):
            arm.mem_write(SAVE + offset, data)
        for offset, value in ((0x16908, damage), (0x1684C, item), (0x16850, mineral), (0x16852, rare),
                              (0x16854, variant), (0x16856, color), (0x1685A, quality)):
            arm.mem_write(CTX + offset, pack("<H", value))
        arm.mem_write(0x023FE000, bytes(0x1000))  # four flag bits come from the stack
        call(0x0209F808, CTX)
        state = (c.c_int * 13)(*values)
        buffers = [c.create_string_buffer(data, len(data)) for data in (minerals, counts, fossils)]
        native.storeFindTest(state, *buffers)
        assert arm.mem_read(SAVE + 4, 4) == pack("<HH", state[0], state[1]), (case, values)
        for offset, buffer, size in ((0x1544, buffers[0], 8), (0x1504, buffers[1], 64), (0x12E8, buffers[2], 396)):
            assert arm.mem_read(SAVE + offset, size) == buffer.raw[:size], (case, values, hex(offset))
        assert arm.mem_read(SAVE + 0x59, 1)[0] == state[11]
        assert unpack("<I", arm.mem_read(SAVE + 8 + 4 * (0x267 // 32), 4))[0] >> 0x267 % 32 & 1 == state[12]

    for case in range(600):
        earned, total = rng.choice((1, 9, 10, 29)), rng.choice((0, 9, 99, 100, 10000, 59990, 60000, 65530,
                                                               rng.randrange(60001)))
        arm.mem_write(SAVE + 0x10EE, pack("<H", total))
        arm.mem_write(SAVE + 0x1C60, pack("<I", case % 6))  # language
        arm.mem_write(CTX + 0x16880, pack("<H", case % 6))
        # A broken find earns one point. Gambling earns nothing.
        arm.mem_write(CTX + 0x16A84, pack("<H", 3 if case % 2 else 0))
        arm.mem_write(CTX + 0x16A80, pack("<H", 0))
        arm.mem_write(CTX + 0x16908, pack("<H", 15))
        texts.clear()
        call(0x0209E768, CTX)
        earned = 0 if case % 2 else 1
        total = min((total + earned) & 0xFFFF, 60000)
        assert unpack("<H", arm.mem_read(SAVE + 0x10EE, 2))[0] == total
        for value, line, start in ((earned, 56, 3), (total, 80, 9)):
            row = (c.c_int * 11)()
            native.numberRow(value, row)
            expected = [(row[5 + i], line, digit_texts[row[i]]) for i in range(5)]
            assert texts[start:start + 5] == expected, (value, texts, expected)
            if line == 56:
                assert texts[8][:2] == (row[10], 56), (value, texts[8])
    for hook in hooks:
        arm.hook_del(hook)

    # Every combination of the flags, with items across the 10-bit range.
    loaders = [arm.hook_add(UC_HOOK_CODE, stub, lambda a: record, begin=entry, end=entry)
               for entry in (0x02023530, 0x02023870)]
    arm.ctl_flush_tb()
    codes = [flags << 11 | item for flags in range(32) for item in (0, 1, 39, 100, 101, 250, 1023)]
    for code in codes:
        arm.mem_write(CTX + 0x1684C, bytes(16))
        arm.mem_write(SAVE + 0x10EC, pack("<H", code))
        call(0x0209F65C, CTX)
        parts = (c.c_int * 6)()
        repacked = native.openFind(code, parts)
        rare = not code >> 14 & 1 and code >> 13 & 1
        assert repacked == code & (0xFFFF if rare else 0xC3FF), hex(code)
        expected = [unpack("<H", arm.mem_read(CTX + at, 2))[0]
                    for at in (0x1684C, 0x16850, 0x16852, 0x16854, 0x16856, 0x16858)]
        assert list(parts) == expected, (hex(code), list(parts), expected)
    for hook in loaders:
        arm.hook_del(hook)
    print(f"Matched 3,000 stored finds, 600 experience summaries and {len(codes)} packed finds")
