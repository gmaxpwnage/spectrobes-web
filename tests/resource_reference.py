"""Compare battle model and clip selection against the cartridge dictionaries."""
import ctypes as c
from struct import pack as struct_pack, unpack_from
from scene_reference import hooks, read
from script_reference import BASE


def compare_battle_models(arm, call, native, rom):
    main = bytes(rom.loadArm9().sections[0].data)
    overlay = bytes(rom.loadArm9Overlays()[4].data)
    pack = bytes(rom.getFileByName("PackData/_out.pck"))
    queries = [(1, 0)]
    queries += [(2, base+i) for base, count in [(1, 22), (101, 22), (201, 25)] for i in range(count)]
    queries += [(3, i) for i in range(1, 47)]
    queries += [(3, 100*group+i) for group in range(1, 8) for i in range(1, 4)]
    compare_stages(arm, call, native, main, overlay)
    compare_deployment(arm, call, native, queries, overlay)
    queries += [(0, i) for i in range(178)]
    values = (c.c_int*(len(queries)*2))(*(v for pair in queries for v in pair))
    result = (c.c_int*(len(queries)*90))()
    native.inspectModels(main, len(main), overlay, len(overlay), pack, len(pack), values, result, len(queries))

    # Each file is relocated to the same unused memory before the ARM
    # dictionary routines run. Cache only the resulting frame counts.
    banks = {}
    def clips(file):
        if file not in banks:
            start, end = unpack_from("<II", main, 0x69584+4*file)
            address = 0x02200000
            arm.mem_write(address, pack[start:end])
            count = call(0x0201A274, address)
            banks[file] = [read(arm, call(0x0202F8B0, address, i)+4, "H") for i in range(count)]
        return banks[file]

    # Let the original select each clip, and read the length of what it binds.
    slot = 0x023E0000
    selected = {}
    def select(file, clip):
        if not file:
            return -1
        if (file, clip) not in selected:
            frames = clips(file)
            start, end = unpack_from("<II", main, 0x69584+4*file)
            arm.mem_write(0x02200000, pack[start:end])
            arm.mem_write(slot, bytes(512))
            arm.mem_write(slot, struct_pack("<IHHI", 0x02200000, len(frames), 0, slot+64))
            call(0x02019BC0, slot+128, slot, clip & 0xffffffff)
            header = read(arm, slot+72)
            selected[file, clip] = read(arm, header+4, "H") if header else -1
        return selected[file, clip]

    def bind(pc, animation, header):
        arm.mem_write(animation+8, struct_pack("<I", header))

    handles = hooks(arm, (0x2B294,), bind)
    arm.ctl_flush_tb()
    cursor = 0
    for kind, species in queries:
        definition = 0
        if kind == 0:
            model = 0x020FDD30 + 84*species
        elif kind == 1:
            model = 0x020813C0
            definition = read(arm, 0x0209CA3C)
        else:
            model = call(0x02022EAC if kind == 2 else 0x02022E78, species)
            row = call(0x02022DE8 if kind == 2 else 0x02022C2C, species)
            definition = read(arm, (0x020E9DC8 if kind == 2 else 0x020E9CBC)+4*row)
        expected = [model-(0x02000000 if kind else BASE), definition]
        table = model+(16 if kind else 12)
        files = [read(arm, table+2*t, "H") for t in range(4)]
        for row in range(22 if kind else 8):
            for track, file in enumerate(files):
                expected.append(select(file, read(arm, table+8+row*8+track*2, "h")))
        actual = result[cursor:cursor+len(expected)]
        assert actual == expected, (kind, species, [(i, a, b) for i, (a, b) in
                                    enumerate(zip(actual, expected)) if a != b][:4])
        cursor += len(expected)
    for handle in handles:
        arm.hook_del(handle)
    neutral = sum(clip < 0 for _, clip in selected)
    print(f"Matched {len(queries)} model records and {cursor-2*len(queries):,} clip selections across {len(banks)} files, "
          f"{neutral} of them with a neutral pose")


def compare_deployment(arm, call, native, queries, overlay):
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_PC
    from struct import pack
    from scene_reference import FIELD, SAVE, hooks
    from script_reference import CTX

    def skip(uc, pc, size, destination):
        uc.reg_write(UC_ARM_REG_PC, destination)

    handles = [arm.hook_add(UC_HOOK_CODE, skip, user_data=end, begin=start, end=start)
               for start, end in [(0x0209B4A8, 0x0209B5A4), (0x0209B5B4, 0x0209B8EC)]]
    handles += hooks(arm, [0x9F8B0], lambda pc, pool, definition: spawned.append(definition))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    roster, state = SAVE+8192, SAVE+0x10A8
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, pack("<II36xII", 6, FIELD, 0x020E9DC8, 0x020E9CBC))
    for i in range(len(queries)*24):
        kind, species = queries[i % len(queries)]
        case = i // len(queries)
        side = case % 2
        slot = side*3 + (case//2 % 3 if kind != 1 else 0)
        hp = 0 if case >= 21 and kind != 1 else 100
        stage = case % 5 - 2
        flags = (0, 2, 16, 18, 50, 48)[case//2 % 6]
        combo = (0, 0x101, 0x201, 0x202)[case//6]
        encounter = 32 + side
        unit = FIELD+1132*slot
        own, other = SAVE+2448+888*side, SAVE+2448+888*(1-side)
        arm.mem_write(FIELD, bytes(6*1132))
        arm.mem_write(FIELD+3396*side+208, pack("<ii", 37490, -27360))
        arm.mem_write(SAVE, bytes(8192))
        arm.mem_write(state, pack("<H8xH44xH", 2 if combo else 0, encounter, combo))
        arm.mem_write(own+790, pack("<b", stage))
        arm.mem_write(other+786, pack("<H", flags))
        arm.mem_write(roster+36, pack("<H6x6H", 1, kind, species, hp, 100, 200, 10))
        arm.mem_write(0x023FF000, pack("<iiI", 300, 301, roster))
        spawned = []
        call(0x0209C818, CTX, unit, side, 42)
        result = (c.c_int*23)(slot, kind, species, hp, stage, flags, encounter, combo)
        assert native.deployUnit(overlay, len(overlay), sine, scales, result)
        expected = [read(arm, unit+j) for j in (8, 16, 20)]
        expected.extend(read(arm, unit+j, "H") for j in (110, 118, 120, 122, 116))
        expected.extend([read(arm, unit+180), read(arm, unit+106, "H"), read(arm, unit+824, "H")])
        expected.extend(read(arm, unit+j, "i") for j in (208, 212, 204, 140))
        expected.extend([read(arm, own+852), read(arm, other+786, "H")])
        expected.extend(read(arm, unit+j, "H") for j in (1116, 1118, 1120, 1122))
        expected.extend([read(arm, unit+1131, "B"), * (spawned or [0])])
        assert result[:] == expected, (kind, species, case, [(j, a, b) for j, (a, b)
                                       in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {len(queries)*24:,} unit deployments including formation and Ultimate returns")


def compare_stages(arm, call, native, main, overlay):
    from struct import pack
    from unicorn import UC_HOOK_CODE
    from unicorn.arm_const import UC_ARM_REG_PC
    from scene_reference import FIELD, SAVE, hooks
    from script_reference import CTX

    def skip(uc, pc, size, destination):
        uc.reg_write(UC_ARM_REG_PC, destination)

    handles = [arm.hook_add(UC_HOOK_CODE, skip, user_data=end, begin=start, end=start)
               for start, end in [(0x0209B4A8, 0x0209B5A4), (0x0209B5B4, 0x0209B8EC)]]
    # Renderer and allocation calls only. Keep stage selection, placement,
    # both constructors and roster callbacks in the reference run.
    handles += hooks(arm, [0x1DB2C, 0x1A594, 0x1A3F0, 0x196C4, 0x667C, 0x1FB50,
                           0x1A528, 0x9F8B0], lambda *_: 0)
    stage = CTX+0x11E0C
    state = SAVE+0x10A8
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, pack("<II24xI8xII", 6, FIELD, stage, 0x020E9DC8, 0x020E9CBC))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    for i in range(41*30):
        encounter, case = i % 41, i // 41
        mode, local, returning, caster = case % 3, case % 2, 2*(case//3 % 2), case//6 % 2
        arm.mem_write(stage, bytes(816))
        arm.mem_write(SAVE, bytes(8192))
        arm.mem_write(FIELD, bytes(6*1132))
        arm.mem_write(state, pack("<HH6xH24xH14xH", returning, mode, encounter, local, caster))
        for side in range(2):
            team = SAVE+2448+888*side
            arm.mem_write(team+784, pack("<H", (case+side) % 5))
            for slot in range(3):
                kind, species = [(1, 0), (2, 102), (3, 7)][slot]
                if case % 7 == 0 and slot == 1:
                    continue
                record = team+112*slot
                arm.mem_write(record+36, pack("<H6x6H", 1, kind, species, 25, 100, 80, 10))
                arm.mem_write(record+100, pack("<3i", 7, 8, 9))
        records = bytes(arm.mem_read(SAVE+2448, 1776))
        call(0x020981D4, CTX)
        call(0x0209C5C0, CTX)
        actual = (c.c_int*64)(encounter, local, mode, returning, caster)
        assert native.prepareStage(main, len(main), overlay, len(overlay), records, sine, scales, actual)
        expected = [read(arm, stage+j, "i") for j in (16, 20, 24, 28, 32, 36, 44, 48)]
        for layer in range(2):
            expected.extend(read(arm, state+20+4*layer+j, "H") for j in (0, 2))
            expected.extend([read(arm, stage+64+380*layer, "H"), read(arm, stage+68+380*layer)])
        for j in range(6):
            unit = FIELD+1132*j
            expected.extend(read(arm, unit+k, "i") for k in (8, 12, 208, 212, 280, 220, 224, 228))
        assert actual[:] == expected, (i, [(j, a, b) for j, (a, b)
                                           in enumerate(zip(actual, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,230 two-team setups across all 41 arena selections")
