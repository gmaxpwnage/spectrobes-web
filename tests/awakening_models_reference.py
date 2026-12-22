"""Compare the awakening machine's models, locators and shutters with overlay 5."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_SP)

CTX, SAVE, SOURCE, JOINT = 0x02100000, 0x02130000, 0x02140000, 0x02148000
OBJECT, STATE, WORLD = 0x02149000, 0x0214A000, 0x0214B000
FILES = 0x02300000  # a loaded file is represented by this base plus its number
PARTS = {0x1878: 0, 0x1748: 1, 0x19B4: 2, 0x1B50: 3, 0x1CB0: 4, 0x1DC8: 5, 0x1618: 6, 0x1F04: 7}
STAGES = ((0x020A7120,), (0x020A6A6C,), (0x020A62B8, 0x020A66EC), (0x020A6050, 0x020A3404))
LOAD, LOAD_TEXTURE = 0x0201E184, 0x0201DB2C
BIND, SET_MODEL = 0x0201A188, (0x0201A300, 0x0201A594, 0x0201A378)
SET_TEXTURE = 0x0201A3F0
SELECT_CLIP = 0x02019DE8
IGNORED = (0x0201A144, 0x0201A2E0, 0x0201A288, 0x0201FB50, 0x0202AF60, 0x0202AF74, 0x020196C4)
CHECK, FLAG = 0x02012750, 0x02017344


def compare_awakening_models(arm, call, native):
    rng, models, clips, textures, selected, results = Random(5), {}, [], [], [], {}

    def stub(uc, pc, size, user):
        args = [uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        stack = unpack('<2I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 8))
        result = results.get(pc, 0)
        if pc in (LOAD, LOAD_TEXTURE):
            result = FILES+args[3]
        elif pc in SET_MODEL:
            # Models with their own textures come on the stack.
            file = stack[0] if pc != 0x0201A594 else args[3]
            models[PARTS.get(args[1]-CTX, args[1]-CTX)] = file-FILES
        elif pc == BIND:
            clips.append((PARTS.get(args[1]-CTX, args[1]-CTX), args[3]-FILES, args[2]))
        elif pc == SELECT_CLIP:
            selected.append(c.c_int32(args[2]).value)
        elif pc == SET_TEXTURE:
            textures.append(args[2]-FILES)
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = (LOAD, LOAD_TEXTURE, BIND, SET_TEXTURE, SELECT_CLIP, CHECK, FLAG, 0x0202F518, 0x0202752C,
               0x0203B7F8, 0x02006424, 0x0201E294, *SET_MODEL, *IGNORED)
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    saved = bytes(arm.mem_read(0x02089AF4, 4))
    arm.mem_write(0x02089AF4, pack('<I', SAVE))

    arm.mem_write(CTX, bytes(0x4000))
    total = 0
    for stage, entries in enumerate(STAGES):
        models.clear(), clips.clear()
        # Random flags show which bits each stage sets and clears.
        arm.mem_write(CTX+0x1600, bytes(rng.randrange(256) for _ in range(0xC00)))
        for entry in entries:
            call(entry, CTX)
        expected = []
        for part in sorted({*models, *(clip[0] for clip in clips)}):
            own = [clip for clip in clips if clip[0] == part]
            expected.append((part, models.get(part, 0), [
                (file, unpack('<I', arm.mem_read(slot+16, 4))[0], unpack('<i', arm.mem_read(slot+24, 4))[0])
                for _, file, slot in own]))
        out, mine, at = (c.c_int*200)(), [], 0
        size = native.machineModelsFor(stage, out)
        while at < size:
            part, model, count = out[at:at+3]
            at += 3
            mine.append((part, model, [tuple(out[at+3*i:at+3*i+3]) for i in range(count)]))
            at += 3*count
        assert [(p, m, [(f, r) for f, _, r in cs]) for p, m, cs in mine] == \
            [(p, m, [(f, r) for f, _, r in cs]) for p, m, cs in expected], (stage, mine, expected)
        for (_, _, own), (_, _, theirs) in zip(mine, expected):
            for (file, looped, _), (_, flags, _) in zip(own, theirs):
                # Bit 0 plays the clip and bit 1 repeats it.
                assert flags & 1, hex(file)
                assert flags >> 1 & 1 == looped or stage == 1 and not looped, (hex(file), flags)
                total += 1
    # The opening leaves the repeat bit of single clips as it was after clearing.
    arm.mem_write(CTX, bytes(0x4000))
    clips.clear()
    for entry in STAGES[1]:
        call(entry, CTX)
    size = native.machineModelsFor(1, out)
    flags = {file: unpack('<I', arm.mem_read(slot+16, 4))[0] for _, file, slot in clips}
    at = 0
    while at < size:
        for i in range(out[at+2]):
            file, looped, _ = out[at+3+3*i:at+6+3*i]
            assert flags[file] == 1+2*looped, (hex(file), flags[file])
        at += 3+3*out[at+2]

    for fossil in range(501, 523):
        textures.clear(), models.clear()
        arm.mem_write(CTX+0x330A, pack('<h', fossil))
        call(0x020A5D50, CTX)
        mine = (c.c_int*7)()
        native.fossilModelFor(fossil, mine)
        pitch, *_ = unpack('<3H', arm.mem_read(CTX+0x2082, 6))
        assert [*mine] == [models[0x2078], textures[0], pitch, unpack('<i', arm.mem_read(CTX+0x2088, 4))[0],
                           *unpack('<3i', arm.mem_read(CTX+0x20B8, 12))], fossil

    # All 22 awakened Spectrobes with every color, then records with other tracks.
    spectrobes = 0
    records = [None]*22+[pack('<100H', *(rng.choice((0, rng.randrange(1, 3000))) if 8 <= i < 12 else
                                         rng.randrange(1, 65536) for i in range(100))) for _ in range(100)]
    for index, record in enumerate(records):
        fossil = 501+index % 22
        species = native.awakenedSpecies(fossil)
        address, = unpack('<I', arm.mem_read(0x020837F4+4*(species-1), 4))
        original = bytes(arm.mem_read(address, 200))
        record = record or original
        arm.mem_write(address, record)
        for color in range(3):
            textures.clear(), models.clear()
            arm.mem_write(CTX, bytes(0x4000))
            arm.mem_write(CTX+0x330A, pack('<h', fossil))
            arm.mem_write(CTX+0x3316, pack('<H', color))
            call(0x020A31E4, CTX)
            assert unpack('<3i', arm.mem_read(CTX+0x2210, 12)) == (512,)*3
            assert unpack('<3i', arm.mem_read(CTX+0x2240, 12)) == (0, 0x144CC, 0)
            for pose, entry in ((6, 0x020A30CC), (3, 0x020A2F68)):
                clips.clear(), selected.clear()
                call(entry, CTX)
                assert unpack('<3i', arm.mem_read(CTX+0x2240, 12)) == (0, 0x4CC, 0)
                mine = (c.c_int*32)()
                size = native.awakenedSpectrobe(record, color, pose, mine)
                expected = [models[0x2200], textures[0]]
                for (_, file, slot), number in zip(clips, selected, strict=True):
                    flags, _, rate = unpack('<IIi', arm.mem_read(slot+16, 12))
                    assert flags & 1
                    expected += [(slot-CTX-0x230C)//28, file, number, flags >> 1 & 1, rate]
                assert mine[:size] == expected, (index, color, pose, mine[:size], expected)
                spectrobes += 1
        arm.mem_write(address, original)

    for case in range(1000):
        matrix = [rng.randrange(-4096, 4097) for _ in range(9)]+[rng.randrange(-300000, 300000) for _ in range(3)]
        arm.mem_write(OBJECT, bytes(0x200)), arm.mem_write(WORLD, bytes(0x200))
        arm.mem_write(OBJECT+4, pack('<I', STATE))
        arm.mem_write(STATE+4, pack('<I', 0x0214C000))
        arm.mem_write(STATE+0x2C, pack('<I', WORLD))
        index = results[0x0202F518] = rng.randrange(8)
        current = index if case % 4 else index+1
        arm.mem_write(OBJECT+8, pack('<I', 16))
        arm.mem_write(OBJECT+0xAE, bytes([current]))
        arm.mem_write(OBJECT+0xB4, pack('<I', JOINT))
        arm.mem_write(JOINT+0x28, pack('<12i', *matrix))
        call(0x020A75A4, OBJECT)
        place = unpack('<3i', arm.mem_read(WORLD+0x40, 12))
        call(0x020A7620, OBJECT)
        camera = unpack('<3i3i3i', arm.mem_read(WORLD+0x74, 12)+arm.mem_read(WORLD+0x80, 12)+arm.mem_read(WORLD+0x8C, 12))
        mine = (c.c_int*12)()
        native.followLocators((c.c_int*12)(*matrix), mine)
        # Other joints leave everything alone.
        assert (*place, *camera) == (tuple(mine) if case % 4 else (0,)*12), (case, matrix, place, camera, [*mine])

    for stored in (0, 255, 256):
        for flag in (0, 1):
            for milestone in (0, 1):
                results[CHECK], results[FLAG] = stored, flag
                arm.mem_write(SAVE+0x58, bytes([milestone]))
                arm.mem_write(CTX+0x31AA, b'\x09\x09')
                ready = call(0x020A8804, CTX)
                reason, = unpack('<H', arm.mem_read(CTX+0x31AA, 2))
                assert native.awakeningCheck(stored, flag, milestone) == (2 if ready else reason)

    source = pack('<1024H', *(rng.randrange(1, 65536) for _ in range(1024)))
    arm.mem_write(SOURCE, source)
    arm.mem_write(CTX+0x296C, pack('<I', SOURCE))
    for entry, edge in ((0x020AF3DC, 17), (0x020AF5B4, 17), (0x020AF73C, 18), (0x020AF914, 18)):
        for step in range(8):
            arm.mem_write(CTX+0x2970, bytes(rng.randrange(256) for _ in range(1536)))
            call(entry, CTX, step)
            mine = c.create_string_buffer(1536)
            native.drawShutters(source, step, edge, mine)
            assert mine.raw == arm.mem_read(CTX+0x2970, 1536), (hex(entry), step)
    for hook in hooks:
        arm.hook_del(hook)
    arm.mem_write(0x02089AF4, saved)
    print(f'Matched {total} awakening clips in 4 stages, 22 fossil models, {spectrobes} poses of awakened Spectrobes, 1,000 locator joints and 32 shutter maps')


SCENE, OBJECTS, NODES, CLIPS = CTX+0x14D0, 0x02160000, 0x02168000, 0x02170000
UNBIND, UNSET_MODEL = 0x0201A144, 0x0201A2E0
FIND_CLIP, START_CLIP, ADVANCE = 0x0202F8B0, 0x0202B294, 0x020198A4
PLACES = {**PARTS, 0x2078: 8, 0x2200: 9}
# The operations of stageRun with the original functions.
OPERATIONS = {0: (0x020A7120,), 1: (0x020A5D50,), 2: (0x020A6A6C,), 3: (0x020A62B8, 0x020A66EC), 4: (0x020A6050,),
              5: (0x020A5CCC,), 6: (0x020A3404,), 7: (0x020A332C,), 8: (0x020A5C6C,), 9: (0x020A31E4,), 10: (0x020A30CC,),
              11: (0x020A2F68,), 12: (0x020A6490,), 14: (0x020A35D0,), 15: (0x020A9DB0,)}


def compare_awakening_stage(arm, call, native):
    """Play the scene from the carousel to the Spectrobe, or back after a cancel."""
    rng = Random(0xA5B30)
    models, textures, bound, loaded = {}, {}, {}, {}
    count = lambda file: file % 4+1
    visibility = lambda file: file % 5 == 4
    length = lambda file, clip: int(not visibility(file)) if clip < 0 else \
        (file*7+clip*13) % 30+2 if clip < count(file) else 0
    records = {}
    length_callback = c.CFUNCTYPE(c.c_int, c.c_int, c.c_int)(length)
    record_callback = c.CFUNCTYPE(c.c_void_p, c.c_int)(lambda species: c.addressof(records[species]))
    native.stageCreate.restype = c.c_void_p
    for name in ('stageDestroy', 'stageRun', 'stageRead'):
        getattr(native, name).argtypes = [c.c_void_p]+{'stageRun': [c.c_int]*3, 'stageRead': [c.c_void_p]}.get(name, [])
    tag = bytes(arm.mem_read(0x0206ED0C, 4))

    def clip_record(file, clip):
        """A clip header: the tag of joint or visibility animations and the length."""
        address = CLIPS+(file*8+clip)*8
        arm.mem_write(address, (b'V\0AV' if visibility(file) else tag)+pack('<HH', length(file, clip), 0))
        return address

    def stub(uc, pc, size, user):
        args = [uc.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
        stack = unpack('<2I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 8))
        result, place = 0, args[1]-CTX
        if pc in (LOAD, LOAD_TEXTURE):
            result = FILES+args[3]
        elif pc in SET_MODEL:
            models[place] = (stack[0] if pc != 0x0201A594 else args[3])-FILES
        elif pc == SET_TEXTURE:
            textures[place] = args[2]-FILES
        elif pc == UNSET_MODEL:
            models.pop(place, None)
        elif pc == BIND:
            file, slot = args[3]-FILES, args[2]
            thing = OBJECTS+(slot-CTX)
            uc.mem_write(slot, pack('<IHHIIIII', file, count(file), 0, thing, 0, 0, 0, 0))
            uc.mem_write(thing, pack('<3I', 0, 0, clip_record(file, 0)))
            bound[slot] = (place, file)
        elif pc == UNBIND:
            bound.pop(args[2], None)
        elif pc == FIND_CLIP:
            result = clip_record(args[0], args[1])
        elif pc == START_CLIP:
            uc.mem_write(args[0], pack('<3I', 0, 0, args[1]))
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    stubbed = {LOAD, LOAD_TEXTURE, BIND, SET_TEXTURE, UNBIND, UNSET_MODEL, FIND_CLIP, START_CLIP, *SET_MODEL, *IGNORED}
    hooks = [arm.hook_add(UC_HOOK_CODE, stub, begin=at, end=at) for at in stubbed]
    arm.ctl_flush_tb()
    total = ends = 0

    def check(stage, where):
        nonlocal total
        mine = (c.c_int*400)()
        size = native.stageRead(stage, mine)
        expected = []
        for address, place in sorted(PLACES.items(), key=lambda item: item[1]):
            if address not in models:
                continue
            own = [(slot, file) for slot, (model, file) in sorted(bound.items()) if model == address]
            position = unpack('<3i', arm.mem_read(CTX+address+0x40, 12)) if place > 7 else (0, 0, 0)
            texture = {8: textures.get(0x2174), 9: textures.get(0x22FC)}.get(place, 0)
            expected += [place, models[address], texture, *position, len(own)]
            for slot, file in own:
                thing, status = unpack('<2I', arm.mem_read(slot+8, 8))
                frame, _, header = unpack('<3I', arm.mem_read(thing, 12))
                expected += [file, frame, unpack('<H', arm.mem_read(header+4, 2))[0], status >> 1 & 1]
        assert mine[:size] == expected, (where, mine[:size], expected)
        total += 1

    for case in range(66):
        fossil, color = 501+case % 22, case % 3
        species = native.awakenedSpecies(fossil)
        address, = unpack('<I', arm.mem_read(0x020837F4+4*(species-1), 4))
        original = bytes(arm.mem_read(address, 200))
        record = original
        if case >= 22:  # Other tracks and clip numbers than the game uses.
            halves = [*unpack('<100H', original)]
            halves[8:12] = [rng.choice((0, rng.randrange(1, 3000))) for _ in range(4)]
            halves[12:100] = [rng.choice((0, 1, 2, 3, 9, 0xFFFF)) for _ in range(88)]
            record = pack('<100H', *halves)
        arm.mem_write(address, record)
        records[species] = c.create_string_buffer(record, 200)
        models.clear(), textures.clear(), bound.clear()
        arm.mem_write(CTX, bytes(0x4000))
        arm.mem_write(CTX+0x330A, pack('<h', fossil))
        arm.mem_write(CTX+0x3316, pack('<H', color))
        stage = native.stageCreate(length_callback, record_callback)
        canceled = case % 4 == 3
        scene = [0, 1, 2, 'wait 4', 3, 'ticks', 8, 12, 13] if canceled else \
            [0, 1, 2, 'wait 4', 3, 'ticks', 4, 5, 6, 'ticks', 14, 14, 'ticks', 7, 8, 9, 'ticks', 10, 'wait 9', 11, 'ticks',
             15, 12, 13]

        def advance():
            nonlocal ends
            slots = sorted(bound)
            for i, slot in enumerate(slots):
                arm.mem_write(NODES+8*i, pack('<2I', slot, NODES+8*i+8 if i+1 < len(slots) else 0))
            arm.mem_write(SCENE+0x24, pack('<I', NODES if slots else 0))
            call(ADVANCE, SCENE)
            native.stageRun(stage, 16, 0, 0)
            check(stage, (case, 'advance'))
            ends += sum(unpack('<I', arm.mem_read(slot+12, 4))[0] >> 1 & 1 for slot in slots)

        for step in scene:
            if step == 'ticks':
                for _ in range(rng.randrange(1, 12)):
                    advance()
            elif step in ('wait 4', 'wait 9'):
                # The scene goes on when the first clip of the path or the Spectrobe ends.
                first = 0x1EC4 if step == 'wait 4' else 0x230C
                for _ in range(80):
                    advance()
                    if CTX+first not in bound or unpack('<I', arm.mem_read(CTX+first+12, 4))[0] & 2:
                        break
                else:
                    raise AssertionError((case, step))
            else:
                for entry in OPERATIONS.get(step) or (0x020A5F64 if canceled else 0x020A5E6C,):
                    call(entry, CTX)
                native.stageRun(stage, step, fossil, color)
                check(stage, (case, step))
        assert [*models] == [0x1618], case  # Only the tube stays for the carousel.
        native.stageDestroy(stage)
        arm.mem_write(address, original)
    for hook in hooks:
        arm.hook_del(hook)
    print(f'Matched 66 awakening scenes in {total:,} states with {ends:,} clip ends')
