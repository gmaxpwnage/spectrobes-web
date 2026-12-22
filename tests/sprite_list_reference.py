"""ARM9: the sprite lists of the resident library (0201CE48) and their animation commands."""
import ctypes as c
from collections import Counter
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3

RUN_LIST, SOUND, ADD, SETTLE = 0x0201CE48, 0x0202752C, 0x0201CFF4, 0x0201CF04
TEMPLATE, SETUP = 0x02358200, 0x02358300
DRAW, PICTURES, OAM, OAM_END = 0x0201CC70, 0x02360000, 0x02089F58, 0x0208A758
UPPER_CURSOR, LOWER_CURSOR = 0x02089B68, 0x02089B60
LIST, SPRITES, SCRIPTS = 0x02350000, 0x02351000, 0x02352000
CALLBACK, COMMAND = 0x02358000, 0x02358100
NOTHING, PLAY, FRAME, UPDATE, JUMP, WAIT, STOP, HIDE = (0x0201D2F4, 0x0201D2FC, 0x0201D32C, 0x0201D364, 0x0201D384,
                                                       0x0201D398, 0x0201D3BC, 0x0201D3D0)
WORDS = 1024
FADE_STEP, FADE_START, FADE_WAIT = 0x0201CB8C, 0x0201CBF8, 0x0201CC60
FADING, BRIGHTNESS_UPPER, BRIGHTNESS_LOWER = 0x02089BA0, 0x02089C10 + 0x6C, 0x02089C80 + 0x6C


WINDOW_COMMANDS = {'nothing': 0x0201CAB0, 'size': 0x0201CAB4, 'update': 0x0201CAD4, 'jump': 0x0201CAF4,
                   'frame': 0x0201CB08, 'wait': 0x0201CB40, 'stop': 0x0201CB64, 'hide': 0x0201CB78}
RUN_WINDOWS, SETTLE_WINDOWS, ADD_WINDOW, LAYERS = 0x0201C740, 0x0201C7FC, 0x0201C868, 0x02089CF0
DRAW_WINDOWS, DMA_COPY = 0x0201C6C4, 0x020420C4


def random_scripts(rng, windows=False):
    """A run of items; jumps only land on items that end the frame, so no frame loops for ever."""
    commands = dict(zip(('frame', 'update', 'jump', 'wait', 'stop', 'hide', 'nothing'),
                        (FRAME, UPDATE, JUMP, WAIT, STOP, HIDE, NOTHING)))
    if windows:
        commands = WINDOW_COMMANDS
    items, enders = [], []
    while sum(len(i) for i in items) < WORDS - 16:
        kind = rng.choice(('frame', 'frame', 'frame', 'sound', 'update', 'jump', 'wait', 'stop', 'hide',
                           'nothing', 'command', 'cell') + (() if windows else ('fade step', 'fade start', 'fade wait')))
        if kind.startswith('fade'):
            item = {'fade step': [FADE_STEP, None], 'fade start': [FADE_START], 'fade wait': [FADE_WAIT]}[kind]
            if kind == 'fade wait':
                enders.append(sum(len(i) for i in items))
            items.append(item)
            continue
        if windows and kind == 'sound':
            kind = 'size'
        if kind == 'size':
            item = [commands['size'], rng.randrange(1 << 32)]
            items.append(item)
            continue
        if kind in ('frame', 'cell'):
            wait = rng.choice((1, 1, 2, 3, 5, 0, rng.randrange(1 << 15)))
            item = [0x80000000 | wait | (rng.randrange(1 << 15) << 16 if rng.random() < 0.2 else 0),
                    rng.randrange(1 << 32)]
            if kind == 'cell':
                item = [commands['frame']] + item
        elif kind == 'sound':
            item = [PLAY, rng.randrange(4), rng.randrange(1 << 16)]
        elif kind == 'update':
            item = [commands['update'], rng.choice((CALLBACK, commands['nothing']))]
        elif kind == 'jump':
            item = [commands['jump'], None]
        elif kind == 'wait':
            item = [commands['wait'], rng.choice((1, 2, 3, 0, rng.randrange(1 << 32)))]
        elif kind in ('stop', 'hide', 'nothing'):
            item = [commands[kind]]
        else:
            item = [COMMAND]
        if kind in ('frame', 'cell', 'wait', 'stop', 'hide'):
            enders.append(sum(len(i) for i in items))
        items.append(item)
    words = [w for item in items for w in item] + [commands['stop']]
    enders.append(len(words) - 1)
    for i, w in enumerate(words):
        if w is None:
            words[i] = SCRIPTS + 4 * rng.choice(enders)
    starts = [0]
    at = 0
    for item in items:
        at += len(item)
        starts.append(at)
    return words + [commands['stop']] * (WORDS - len(words)), starts


def compare_sprite_list(arm, call, native):
    rng = Random(0x201CE48)
    events, answers, asked = [], [], [0]

    def stub(uc, pc, size, user):
        sprite = (uc.reg_read(UC_ARM_REG_R1) - SPRITES) // 76
        if pc == CALLBACK:
            assert uc.reg_read(UC_ARM_REG_R0) == LIST
            events.extend((1, sprite))
        elif pc == COMMAND:
            events.extend((2, sprite, COMMAND))
            uc.reg_write(UC_ARM_REG_R0, answers[asked[0]])
            asked[0] += 1
        else:
            assert uc.reg_read(UC_ARM_REG_R1) == 0
            events.extend((3, uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R2)))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def wrote(uc, access, address, size, value, user):
        if address == FADING:
            events.extend((4, value & 1))
        else:
            events.extend((5, int(address == BRIGHTNESS_LOWER), value & 0xFFFF))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in (CALLBACK, COMMAND, SOUND)]
    hooks += [arm.hook_add(UC_HOOK_MEM_WRITE, wrote, begin=a, end=a + 1)
              for a in (FADING, BRIGHTNESS_UPPER, BRIGHTNESS_LOWER)]
    kept_fade = [bytes(arm.mem_read(a, 2)) for a in (FADING, BRIGHTNESS_UPPER, BRIGHTNESS_LOWER)]
    arm.ctl_flush_tb()
    counts = Counter()
    for case in range(400):
        words, starts = random_scripts(rng)
        arm.mem_write(SCRIPTS, pack(f'<{WORDS}I', *words))
        count = rng.randrange(1, 24)
        sprites = []
        for _ in range(count):
            sprites.append([rng.choice((1, 1, 1, 0, rng.randrange(1 << 32))), rng.choice((CALLBACK, NOTHING)),
                            SCRIPTS + 4 * rng.choice(starts[:-1]), rng.randrange(1 << 32),
                            rng.choice((1, 1, 2, 0, rng.randrange(1 << 16))),
                            rng.choice((0, 0, 0, 1, 2, 3, 128, 130)), rng.randrange(1 << 32),
                            rng.choice((16 << 16 | rng.randrange(1 << 16), rng.randrange(1 << 32))),
                            rng.randrange(1 << 16), rng.randrange(256)])
        arm.mem_write(LIST, pack('<2I', count, SPRITES))
        arm.mem_write(SPRITES, bytes(76 * count))
        for i, (active, update, script, cell, wait, flags, x, y, counter, fade_wait) in enumerate(sprites):
            base = SPRITES + 76 * i
            arm.mem_write(base, pack('<3I', active, update, script))
            arm.mem_write(base + 0x10, pack('<3I', cell, x, y))
            arm.mem_write(base + 36, pack('<HB', wait, flags))
            arm.mem_write(base + 64, pack('<H', counter))
            arm.mem_write(base + 0x48, bytes([fade_wait]))
        frames = rng.randrange(1, 60)
        answers[:] = [rng.choice((0, 1)) for _ in range(5000)]
        asked[0] = 0
        events.clear()
        for _ in range(frames):
            call(RUN_LIST, LIST, count=2000000)
            events.append(-1)
        expected = []
        for i in range(count):
            base = SPRITES + 76 * i
            active, update, script = unpack('<3I', arm.mem_read(base, 12))
            cell, x, y = unpack('<3I', arm.mem_read(base + 0x10, 12))
            wait, flags = unpack('<HB', arm.mem_read(base + 36, 3))
            counter, fade_wait = unpack('<H', arm.mem_read(base + 64, 2))[0], arm.mem_read(base + 0x48, 1)[0]
            expected.append([active, update, script, cell, wait, flags, x, y, counter, fade_wait])
        mine = (c.c_uint * (10 * count))(*(w for s in sprites for w in s))
        out = (c.c_int * 200000)()
        n = native.spriteListRun(mine, count, (c.c_uint32 * WORDS)(*words), SCRIPTS, WORDS, frames, CALLBACK,
                                 (c.c_int * 5000)(*answers), out)
        got_events = [v & 0xFFFFFFFF if v != -1 else -1 for v in out[:n]]
        want_events = [v & 0xFFFFFFFF if v != -1 else -1 for v in events]
        got = [list(mine[10 * i:10 * i + 10]) for i in range(count)]
        if got != expected or got_events != want_events:
            first = next((i for i, (a, b) in enumerate(zip(got_events, want_events)) if a != b), None)
            raise AssertionError((case, [(i, a, b) for i, (a, b) in enumerate(zip(got, expected)) if a != b][:3],
                                  len(got_events), len(want_events), first,
                                  got_events[first - 5:first + 5] if first else None,
                                  want_events[first - 5:first + 5] if first else None))
        counts['frames'] += frames
        counts['sprites'] += count * frames
        counts['callbacks'] += events.count(1)
        counts['sounds'] += sum(1 for i in range(len(events) - 2) if events[i] == 3)
        counts['commands'] += asked[0]
        counts['hidden'] += sum(1 for s, e in zip(sprites, expected) if e[5] & 2 and not s[5] & 2)
        counts['fades'] += sum(1 for i in range(len(events) - 2) if events[i] == 5 and events[i - 1] != 5)
    for hook in hooks:
        arm.hook_del(hook)
    for a, kept in zip((FADING, BRIGHTNESS_UPPER, BRIGHTNESS_LOWER), kept_fade):
        arm.mem_write(a, kept)
    arm.ctl_flush_tb()
    print(f"Matched {counts['frames']:,} frames of 400 sprite lists ({counts['sprites']:,} sprite frames) with "
          f"random scripts: {counts['commands']:,} outside commands, {counts['sounds']:,} sounds, "
          f"{counts['hidden']:,} sprites hidden by their scripts and {counts['fades']:,} brightness writes of fades")


def compare_sprite_add(arm, call, native):
    """Three sprite constructors, deferred removal and settling."""
    rng = Random(0x201CFF4)
    setups = []

    def setup(uc, pc, size, user):
        assert uc.reg_read(UC_ARM_REG_R0) == LIST
        setups.append((uc.reg_read(UC_ARM_REG_R1) - SPRITES) // 76)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, setup, begin=SETUP, end=SETUP)
    arm.ctl_flush_tb()
    counts = Counter()
    for case in range(15000):
        count = rng.randrange(0, 24)
        records = bytearray(rng.randrange(256) for _ in range(76 * count))
        for i in range(count):
            if rng.random() < 0.4:
                records[76 * i:76 * i + 4] = bytes(4)
            if rng.random() < 0.5:
                records[76 * i + 38] = rng.choice((0, 1, 2, 3, 129, 130))
        arm.mem_write(LIST, pack('<2I', count, SPRITES))
        arm.mem_write(SPRITES, bytes(records))
        operation = case % 5
        words = [SETUP, rng.randrange(1 << 32), rng.randrange(1 << 32)]
        arm.mem_write(TEMPLATE, pack('<3I', *words))
        screen = rng.choice((0x07000000, 0x07000400, rng.randrange(1 << 32)))
        x, y, data = rng.randrange(-(1 << 31), 1 << 31), rng.randrange(-0x8000, 0x8000), rng.randrange(1 << 32)
        setups.clear()
        if operation in (0, 2, 3):
            # y goes in r3 (read back as a signed halfword); the template and the data on the stack.
            y_word = rng.choice((y & 0xFFFFFFFF, (y & 0xFFFF) | rng.randrange(1 << 16) << 16))
            entry, args = {
                0: (ADD, (TEMPLATE, data)),
                2: (0x0201CF70, (data & 0xFFFF, data >> 16, TEMPLATE)),
                3: (0x0201D068, (TEMPLATE,)),
            }[operation]
            result = call_with_stack(arm, entry, (LIST, screen, x & 0xFFFFFFFF, y_word), args)
            expected_result = -1 if result == 0 else (result - SPRITES) // 76
        else:
            call(SETTLE if operation == 1 else 0x0201D1C8, LIST, count=200000)
            expected_result = 0
        expected = bytes(arm.mem_read(SPRITES, 76 * count))
        mine = (c.c_uint8 * max(1, 76 * count))(*records)
        mine_setups = c.c_int()
        got = native.spriteAddRun(mine, count, operation, screen, x, y, TEMPLATE, data,
                                  (c.c_uint32 * 3)(*words), c.byref(mine_setups))
        if bytes(mine[:76 * count]) != expected or got != expected_result or mine_setups.value != len(setups):
            first = next((i for i in range(76 * count) if mine[i] != expected[i]), None)
            raise AssertionError((case, operation, got, expected_result, first, mine_setups.value, setups))
        if operation in (0, 2, 3):
            assert setups == ([] if got < 0 else [got])
            counts['added' if got >= 0 else 'full'] += 1
        else:
            counts['settled' if operation == 1 else 'hidden'] += 1
    arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched 15,000 changes of sprite lists: {counts['added']:,} sprites added, {counts['full']:,} on a "
          f"full list, {counts['hidden']:,} lists hidden and {counts['settled']:,} lists settled")


def call_with_stack(arm, entry, registers, stacked):
    """Calls `entry` with r0 to r3 and word arguments on an aligned stack."""
    from unicorn.arm_const import UC_ARM_REG_R3, UC_ARM_REG_SP
    stop, sp = 0x023F0000, 0x023FF000 - 16
    for reg, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), registers):
        arm.reg_write(reg, value)
    arm.mem_write(sp, pack(f'<{len(stacked)}I', *stacked))
    arm.reg_write(UC_ARM_REG_SP, sp)
    arm.reg_write(UC_ARM_REG_LR, stop)
    arm.emu_start(entry, stop, count=200000)
    assert arm.reg_read(UC_ARM_REG_PC) == stop
    return arm.reg_read(UC_ARM_REG_R0)


def compare_sprite_draw(arm, call, native):
    """0201CC70: sprites into the OAM buffers of both screens."""
    rng = Random(0x201CC70)
    kept = bytes(arm.mem_read(OAM, OAM_END - OAM)), bytes(arm.mem_read(LOWER_CURSOR, 12))
    counts = Counter()
    for case in range(3000):
        pictures, starts = bytearray(), []
        for _ in range(16):
            starts.append(len(pictures))
            parts = rng.choice((0, 1, 2, 4, 9, 30))
            pictures += pack('<H', parts)
            for _ in range(parts):
                pictures += pack('<3H', rng.randrange(1 << 16), rng.randrange(1 << 16), rng.randrange(1 << 16))
        arm.mem_write(PICTURES, bytes(pictures))
        count = rng.randrange(0, 24)
        records = bytearray(rng.randrange(256) for _ in range(76 * count))
        for i in range(count):
            at = 76 * i
            if rng.random() < 0.15:
                records[at:at + 4] = bytes(4)
            records[at + 16:at + 20] = pack('<I', rng.choice((0, PICTURES + starts[rng.randrange(16)],
                                                              PICTURES + starts[rng.randrange(16)])))
            records[at + 20:at + 28] = pack('<2i', rng.randrange(-80, 330) << 16 | rng.randrange(1 << 16),
                                            rng.randrange(-80, 260) << 16 | rng.randrange(1 << 16))
            records[at + 38] = rng.choice((0, 128, 1, 129, rng.randrange(256)))
            records[at + 43] = rng.choice((0, 128, 129, 131, rng.randrange(256)))
            records[at + 44:at + 48] = pack('<2H', rng.randrange(16) << 12, rng.randrange(16) << 12)
        scroll = (rng.choice((0, rng.randrange(-300, 300))), rng.choice((0, rng.randrange(-300, 300))))
        arm.mem_write(LIST, pack('<2I2h', count, SPRITES, *scroll))
        arm.mem_write(SPRITES, bytes(records))
        oam = bytearray(rng.randrange(256) for _ in range(OAM_END - OAM))
        arm.mem_write(OAM, bytes(oam))
        upper = OAM + 8 * rng.choice((0, rng.randrange(128), 127, 128))
        lower = 0x0208A358 + 8 * rng.choice((0, rng.randrange(128), 127, 128))
        arm.mem_write(LOWER_CURSOR, pack('<I', lower))
        arm.mem_write(UPPER_CURSOR, pack('<I', upper))
        call(DRAW, LIST, count=2000000)
        expected = bytes(arm.mem_read(OAM, OAM_END - OAM))
        expected_cursors = (unpack('<I', arm.mem_read(UPPER_CURSOR, 4))[0], unpack('<I', arm.mem_read(LOWER_CURSOR, 4))[0])
        mine = (c.c_uint8 * len(oam))(*oam)
        cursors = (c.c_uint * 2)(upper, lower)
        native.spriteDrawRun((c.c_uint8 * max(1, len(records)))(*records), count, scroll[0], scroll[1],
                             (c.c_uint8 * len(pictures))(*pictures), PICTURES, len(pictures), mine, cursors)
        if bytes(mine) != expected or tuple(cursors) != expected_cursors:
            first = next((i for i in range(len(oam)) if mine[i] != expected[i]), None)
            raise AssertionError((case, first, hex(OAM + first) if first is not None else None,
                                  [hex(x) for x in cursors], [hex(x) for x in expected_cursors]))
        counts['entries'] += (expected_cursors[0] - upper + expected_cursors[1] - lower) // 8
        counts['full'] += expected_cursors[0] == 0x0208A358 or expected_cursors[1] == OAM_END
    arm.mem_write(OAM, kept[0])
    arm.mem_write(LOWER_CURSOR, kept[1])
    print(f"Matched 3,000 drawings of sprite lists into OAM: {counts['entries']:,} entries written, "
          f"{counts['full']:,} filling a screen's buffer")


def compare_windows(arm, call, native):
    """0201C740, 0201C7FC and 0201C868: window lists run, settle and take new windows."""
    rng = Random(0x201C740)
    events, answers, asked, setups = [], [], [0], []

    def stub(uc, pc, size, user):
        window = (uc.reg_read(UC_ARM_REG_R1) - SPRITES) // 68
        if pc == CALLBACK:
            assert uc.reg_read(UC_ARM_REG_R0) == LIST
            events.extend((1, window))
        elif pc == COMMAND:
            events.extend((2, window, COMMAND))
            uc.reg_write(UC_ARM_REG_R0, answers[asked[0]])
            asked[0] += 1
        else:
            setups.append(window)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def copy(uc, pc, size, user):
        events.extend(uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=a, end=a) for a in (CALLBACK, COMMAND, SETUP)]
    hooks.append(arm.hook_add(UC_HOOK_CODE, copy, begin=DMA_COPY, end=DMA_COPY))
    arm.ctl_flush_tb()
    kept_layers = bytes(arm.mem_read(LAYERS, 28 * 16))
    counts = Counter()
    for case in range(2000):
        operation = case % 4
        count = rng.randrange(0, 20)
        records = bytearray(rng.randrange(256) for _ in range(68 * count))
        if operation == 0:
            words, starts = random_scripts(rng, windows=True)
            for i in range(count):
                at = 68 * i
                records[at:at + 12] = pack('<3I', rng.choice((1, 1, 0)), rng.choice((CALLBACK, 0x0201CAB0)),
                                           SCRIPTS + 4 * rng.choice(starts[:-1]))
                records[at + 36:at + 39] = pack('<HB', rng.choice((1, 1, 2, 0)), rng.choice((0, 0, 1, 2)))
            arm.mem_write(SCRIPTS, pack(f'<{WORDS}I', *words))
        else:
            words = []
            for i in range(count):
                if rng.random() < 0.4:
                    records[68 * i:68 * i + 4] = bytes(4)
                if rng.random() < 0.5:
                    records[68 * i + 38] = rng.choice((0, 1, 2, 3))
                if rng.random() < 0.3:
                    records[68 * i + 34:68 * i + 36] = bytes(2)
            layers = [rng.randrange(1 << 32) for _ in range(7 * 16)]
            arm.mem_write(LAYERS, pack('<112I', *layers))
            template = [SETUP, rng.randrange(1 << 32), rng.randrange(1 << 32)]
            arm.mem_write(TEMPLATE, pack('<3I', *template))
        arm.mem_write(LIST, pack('<2I', count, SPRITES))
        arm.mem_write(SPRITES, bytes(records))
        frames = rng.randrange(1, 40)
        answers[:] = [rng.choice((0, 1)) for _ in range(5000)]
        asked[0] = 0
        events.clear()
        setups.clear()
        layer, source, row = rng.randrange(16), rng.randrange(1 << 32), rng.randrange(1 << 16)
        data = rng.randrange(1 << 32)
        result = 0
        if operation == 0:
            for _ in range(frames):
                call(RUN_WINDOWS, LIST, count=2000000)
                events.append(-1)
        elif operation == 1:
            call(SETTLE_WINDOWS, LIST, count=200000)
        elif operation == 3:
            call(DRAW_WINDOWS, LIST, count=200000)
        else:
            got = call_with_stack(arm, ADD_WINDOW, (LIST, layer, source, row | rng.randrange(1 << 16) << 16),
                                  (TEMPLATE, data))
            result = -1 if got == 0 else (got - SPRITES) // 68
        expected = bytes(arm.mem_read(SPRITES, 68 * count))
        layer_words = (c.c_uint32 * 112)(*unpack('<112I', arm.mem_read(LAYERS, 448)))
        block, block_base = (words, SCRIPTS) if operation == 0 else (template, TEMPLATE)
        mine = (c.c_uint8 * max(1, 68 * count))(*records)
        out = (c.c_int * 100000)()
        got = native.windowRun(mine, count, operation, (c.c_uint32 * len(block))(*block), block_base, len(block),
                               frames, CALLBACK, (c.c_int * 5000)(*answers), out, layer, source, row, TEMPLATE, data,
                               layer_words)
        n = list(out).index(-2)
        got_events = [v & 0xFFFFFFFF if v != -1 else -1 for v in out[:n]]
        want = [v & 0xFFFFFFFF if v != -1 else -1 for v in events]
        if bytes(mine[:68 * count]) != expected or got_events != want or got != result:
            first = next((i for i in range(68 * count) if mine[i] != expected[i]), None)
            raise AssertionError((case, operation, first, got, result, len(got_events), len(want)))
        if operation == 2 and result >= 0 and len(setups) != 1:
            raise AssertionError((case, setups))
        counts[('frames', 'settled', 'added', 'drawn')[operation]] += frames if operation == 0 else 1
        counts['copies'] += len(events) // 4 if operation == 3 else 0
        counts['commands'] += asked[0]
    arm.mem_write(LAYERS, kept_layers)
    for hook in hooks:
        arm.hook_del(hook)
    arm.ctl_flush_tb()
    print(f"Matched {counts['frames']:,} frames of 500 window lists with random scripts ({counts['commands']:,} "
          f"outside commands), 500 lists settled, 500 windows added on random layer tables and 500 lists drawn "
          f"({counts['copies']:,} copies)")
