"""Consecutive frames from a field encounter with menu input and two partners."""
import ctypes as c
from struct import pack, pack_into, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_PC, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP
from scene_reference import FIELD, SAVE, hooks, read
from script_reference import CTX
from lineup_reference import install_catalog
from ultimate_reference import compare_playback


def compare_field_replay(arm, call, native, rom):
    compare_variant_setup(arm,call,native)
    scenarios = {
        "commands": [0]*5 + [64]*135 + [0]*5 + [512, 0] + [0]*91 + [256, 0, 1024] + [0]*290,
        "victory": [0]*5 + [64]*190 + [512, 0] + [0]*250,
        "retreat": [0]*5 + [2, 0, 2, 0, 2, 0, 1024] + [4]*154,
        "ultimate": [0]*5 + [1]*460 + [0, 2048, 0, 1024] + [0]*60,
        "combo": [0]*5 + [1]*460 + [0, 2048, 0, 768] + [0]*60,
        "room": [0]*5 + [64]*96 + [0]*154,
        "variant": [0]*5 + [64]*190 + [512, 0] + [0]*250,
    }
    for case, keys in scenarios.items():
        run_field(arm, call, native, rom, case, keys)


def compare_variant_setup(arm,call,native):
    native.variantBattle.restype = c.c_bool
    arm.mem_write(0x02089AF4,pack('<I',SAVE))
    for mask in range(64):
        save = bytearray(0x1B80)
        save[0x1B70:0x1B7D] = bytes([255])*13
        for i in range(6):
            pack_into('<H',save,0x1166+64*i, (300+i) if mask & (1<<i) else 0)
        arm.mem_write(SAVE,bytes(save))
        call(0x02011F98)
        assert native.variantBattle((c.c_uint8*len(save)).from_buffer(save),len(save),mask)
        assert save[0x1B70:0x1B7C] == arm.mem_read(SAVE+0x1B70,12)
        assert save[0x1B7C] == mask and unpack_from('<HH',save,122) == (28,2)
        assert unpack_from('<H',save,0x10AA)[0] == 1
    print("Matched 64 partner survival masks for variant battle setup")


def run_field(arm, call, native, rom, case, keys):
    main = bytes(rom.loadArm9().sections[0].data)
    overlay = bytes(rom.loadArm9Overlays()[4].data)
    archive = bytes(rom.getFileByName("PackData/_out.pck"))
    localized = bytes(rom.getFileByName("PackData/_out_US.pck"))
    save = bytearray(0x1B80)
    pack_into("<HH", save, 0x10CC, 0, 1)
    pack_into("<I", save, 0x10AC, 0x02074608)
    pack_into("<H", save, 0x1080, 7)
    pack_into("<HH", save, 0x109C, 0, 1)
    pack_into("<HH", save, 0x15FC, 777, 1200)
    save[0x1574:0x157A] = bytes([1, 12, 21, 34, 55, 67])
    for i, species in enumerate([102, 103, 1, 2, 3, 4]):
        pack_into("<3H2xH2xH", save, 0x1164+i*64, species, 500, 600, 200, 100)

    save[0x1554+67-47] = 3
    if case == "room":
        file = bytes(rom.getFileByName("Apl_Kan/P2A3b.bin"))
        native.roomBattle.restype = c.c_bool
        assert native.roomBattle(file,len(file),main,(c.c_uint8*len(save)).from_buffer(save),len(save))
        assert unpack_from("<HHH",save,120) == (0x2308,4,2)
        assert unpack_from("<HH",save,0x109C) == (3,4)
    enemies = [n for n in unpack_from("<H2xH2xH",save,0x1080) if n]
    if case == "room":
        assert len(enemies) == 3 and set(enemies) <= {7,11}, enemies
    if case == "variant":
        native.variantBattle.restype = c.c_bool
        assert native.variantBattle((c.c_uint8*len(save)).from_buffer(save),len(save),1)
    if case in ("victory","variant"):
        pack_into("<H", save, 0x1164+8, 999)
    if case in ("ultimate", "combo"):
        keys += [0]*120
    ultimate = bytes(rom.loadArm9Overlays()[9].data)
    summary = (c.c_int*21)()
    stride = 12+16*(3+len(enemies))
    result = (c.c_int*(len(keys)*stride))()
    error = native.fieldReplay(main, len(main), overlay, len(overlay), archive, len(archive),
                               localized, len(localized), bytes(save), (c.c_uint16*len(keys))(*keys),
                               len(keys), result, summary, ultimate, len(ultimate))
    assert not error, (case, hex(error), summary[0])

    arena, pool, model = CTX+1024, CTX+2048, CTX+5000
    frame, menu, keys_state = CTX+0x11C84, CTX+0x1213C, CTX+400
    team, actor = SAVE+2448, FIELD+8192
    units = [FIELD+i*1132 for i in range(3+len(enemies))]
    models = [0x020813C0, call(0x02022EAC, 102), call(0x02022EAC, 103)]
    models.extend(call(0x02022E78,n) for n in enemies)
    arm.mem_write(SAVE, bytes(save))
    banks = {}
    address = 0x02240000
    for location in [m+16 for m in models] + [0x020FDD30+84*i+12 for i in range(178)]:
        file = read(arm, location, "H")
        if not file or file in banks:
            continue
        start, end = unpack_from("<II", main, 0x69584+4*file)
        assert address + end-start < 0x023E0000
        arm.mem_write(address, archive[start:end])
        banks[file] = (address, call(0x0201A274, address), call(0x0202F8B0, address, 0))
        address += (end-start+3) & ~3

    def bind(track, index, location):
        state = model+512+index*64
        file = read(arm, location, "H")
        if file:
            bank, count, first_clip = banks[file]
            arm.mem_write(track, pack("<IHHI", bank, count, 0, state))
            arm.mem_write(state, pack("<I4xI", 0, first_clip))

    def skip(uc, pc, size, dest):
        if pc == 0x020A0688:
            slot = uc.reg_read(UC_ARM_REG_R1)
            arm.mem_write(slot+632, bytes(28))
            definition = read(arm, uc.reg_read(UC_ARM_REG_SP)+12)
            model_id = read(arm, definition+34, "H")
            if model_id:
                bind(slot+632, len(units)+(slot-actor)//788, 0x020FDD30+84*model_id+12)
        uc.reg_write(UC_ARM_REG_PC, dest)

    step = destination = cleanups = 0
    transition = [0, 0, 0]

    def service(pc, a, b):
        nonlocal step, destination, cleanups
        if pc == 0x10B1C:
            step += 1
        if pc == 0x96D80:
            cleanups += 1
        if pc == 0x2007C and destination == 3:
            transition[1:] = [a, arm.reg_read(UC_ARM_REG_R2)]
        elif pc in (0x2007C, 0x20054, 0x200F4):
            destination = {0x2007C: 1, 0x20054: 2, 0x200F4: 3}[pc]
        if pc == 0x2B294:
            arm.mem_write(a, pack("<I4xI", 0, b))

    handles, _ = install_catalog(arm, main, localized)
    shared = (0x2B294, 0x2752C, 0x37DD4, 0x37E00)
    battle_hooks = hooks(arm, shared, service)
    handles += hooks(arm, [0xA1C28, 0xA04B8,
                           0x1DDEC, 0x1CFF4, 0x1D068, 0x10B1C, 0x96D80, 0x2007C, 0x20054, 0x200F4], service)
    for start, end in [(0x0209B4A8, 0x0209B5A4), (0x0209B5B4, 0x0209B8EC),
                       (0x020A0688, 0x020A0840)]:
        handles.append(arm.hook_add(UC_HOOK_CODE, skip, user_data=end, begin=start, end=start))

    def deploy(resume):
        arm.mem_write(CTX, bytes(0x13000))
        arm.mem_write(FIELD, bytes(8192+788*48))
        arm.mem_write(0x02089AF4, pack("<I", SAVE))
        arm.mem_write(menu, pack("<II4xIH2xI8xI4xIII", 6, FIELD, CTX, 0, keys_state, arena,
                                 pool, 0x020E9DC8, 0x020E9CBC))
        arm.mem_write(pool, pack("<III4xI20xII", 48, actor, 0x020FDD30, CTX+3000, arena, menu))
        arm.mem_write(CTX+3000+54, pack("<hh", 7168, -32768))
        arm.mem_write(arena+20, pack("<8i", -128, -128, 0, 256, 256, 0, 128*4096, 4096))
        arm.mem_write(arena+812, pack("<I", 0x020776D8))
        arm.mem_write(0x02089C7C, bytes(2))
        arm.mem_write(0x02089CEC, bytes(2))
        arm.mem_write(frame+8, pack("<I", 3))
        arm.mem_write(CTX+0x6E0, pack("<I", 0x02096160))
        arm.mem_write(read(arm, 0x0201DACC)+24, bytes(2))
        for side in range(2):
            call(0x0201DAF0, keys_state+side*24, 30, 15)
        arm.mem_write(SAVE+0x10E4, pack("<HH", 0xFFFF, 0xFFFF))
        call(0x0209CD30 if resume else 0x0209CDB8)
        call(0x020A36D4 if resume else 0x020A3708, CTX)
        call(0x0209C5C0, menu)
        for side in range(2):
            arm.mem_write(team+888*side+820, pack("<II", units[side*3], units[side*3]))
        for i, unit in enumerate(units):
            arm.mem_write(unit+300, pack("<I", models[i]))
            bind(unit+684, i, models[i]+16)
        if resume:
            arm.mem_write(SAVE+0x10CC, pack("<HH", 0, 1))  # the two sides, as the scene sets them
            # The Ultimate's blast. It looks for the pool where the battle has it, not where this test does.
            arm.mem_write(CTX+0x1219C, bytes(arm.mem_read(pool, 0x40)))
            call(0x020975F4, CTX)
            arm.mem_write(pool, bytes(arm.mem_read(CTX+0x1219C, 0x40)))

    deploy(False)
    resumed = False
    phases = [0x02096160, 0x02096618, 0x0209654C, 0x02096480, 0x02096024, 0x0209670C, 0x020968FC]
    for tick, buttons in enumerate(keys):
        call(0x0201D9F0, keys_state, buttons)
        call(read(arm, CTX+0x6E0), CTX)
        phase = phases.index(read(arm, CTX+0x6E0))
        if read(arm, frame+8) & 1:
            call(0x0209C2F8)
            call(0x0209BC04, menu)
            call(0x0209E968, menu)
        call(0x0209B054, menu)
        call(0x020A03B0, pool)
        call(0x0209ABA4, menu)
        call(0x0209FE5C, pool)
        call(0x0209EC40, menu)
        if read(arm, frame+8) & 2:
            call(0x020A18F4, pool)
        call(0x0209AA80, menu)
        call(0x0209FCB0, pool)
        call(0x0209A794, menu)
        call(0x0209FBA4, pool)
        call(0x0209B180, menu)
        call(0x020A0440, pool)
        tracks = [unit+684 for unit in units]
        for slot in range(actor, actor+48*788, 788):
            if read(arm, slot) and read(arm, slot+640):
                tracks.append(slot+632)
        head = 0
        for i, track in enumerate(tracks):
            node = model+64+i*8
            arm.mem_write(node, pack("<II", track, head))
            head = node
        arm.mem_write(model+36, pack("<I", head))
        call(0x020198A4, model)
        if phase == 4 or (phase == 6 and case == "victory"):
            call(0x0209825C, CTX)
        expected = []
        for unit in units:
            expected.append(read(arm, unit+24))
            expected.extend(read(arm, unit+j, "H") for j in (120, 118, 84, 108))
            expected.extend(read(arm, unit+j, "i") for j in (208, 212, 144, 148, 280))
            expected.append(read(arm, read(arm, unit+692)))
            expected.extend(read(arm, unit+j, "H") for j in (100, 122, 0))
            expected.extend(read(arm, unit+j) for j in (16, 20))
        expected.extend(read(arm, team+j) for j in (792, 796, 804))
        expected.extend(read(arm, team+j, "H") for j in (810, 812, 818, 846))
        expected.extend([read(arm, SAVE+0x10DE, "H"), read(arm, frame+8), phase,
                         read(arm, frame+4), read(arm, frame+12)])
        actual = result[tick*stride:(tick+1)*stride]
        assert actual == expected, (tick, [(i, a, b) for i, (a, b) in enumerate(zip(actual, expected)) if a != b])
        if step:
            call(0x02096D20 if case == "variant" else 0x02096C58, CTX)
            final = [tick+1, destination, cleanups]
            final.extend(read(arm, SAVE+n, "H") for n in (0x15FC, 0x1166, 0x11A6))
            final.extend(read(arm, SAVE+n, "B") for n in (0x1579, 0x1554+67-47))
            for side in range(2):
                base = team+888*side
                final.extend(read(arm, base+48+112*j, "H") if destination != 1 else 0 for j in range(3))
                final.append(read(arm, base+864))
            assert summary[:16] == final, (case, summary[:16], final)
            if destination != 3:
                break
            assert not resumed
            for handle in battle_hooks:
                arm.hook_del(handle)
            transition[0], duration = present(arm, call, native, rom, overlay)
            battle_hooks = hooks(arm, shared, service)
            call(0x0209E898, 0, transition[2])
            transition.append(read(arm, SAVE+0x10E0, "H"))
            transition.append(duration)
            assert summary[16:] == transition, (case, summary[16:], transition)
            deploy(True)
            step = 0
            resumed = True
    assert destination == {"commands": 0, "victory": 2, "retreat": 1, "ultimate": 3,
                           "combo": 3, "room": 0, "variant": 2}[case]
    assert resumed == (destination == 3)
    for h in handles + battle_hooks:
        arm.hook_del(h)
    print(f"Matched {tick+1} field battle frames through {case}" + (" and re-entry" if resumed else ""))


def present(arm, call, native, rom, battle):
    # Both images occupy the same addresses. Discard translated blocks
    # before crossing either boundary, retaining the shared save context.
    image = rom.loadArm9Overlays()[9]
    base = image.ramAddress
    previous = bytes(arm.mem_read(base, len(image.data)))
    # The headless overlay fixtures reuse the same test heap.
    banks = bytes(arm.mem_read(0x02200000, 0x1E0000))
    assert previous[:16] == battle[:16]
    arm.mem_write(base, bytes(image.data))
    arm.ctl_remove_cache(base, base+len(image.data))
    arm.mem_write(CTX, bytes(0x7400))

    duration = 0

    def service(fn, a, b):
        if fn == 0x10A40:
            return int(duration > 0)

    handles = hooks(arm, (0x10B48, 0x95A2C, 0x37F8C, 0x37EB0, 0x37D80, 0x984D0,
                          0x11080, 0x10A2C, 0x10A40, 0x34244), service)
    try:
        call(0x02095934, CTX)
        sequence = read(arm, CTX+0x6EB4)
        duration, = compare_playback(arm, call, native, bytes(image.data), rom, [sequence])
        call(0x02095F04, CTX)
    finally:
        for handle in handles:
            arm.hook_del(handle)
        arm.mem_write(base, previous)
        arm.mem_write(0x02200000, banks)
        arm.ctl_remove_cache(base, base+len(previous))
    return sequence, duration
