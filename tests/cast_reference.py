"""Ultimate model registration, preview lineups and partner cast assembly."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack, unpack_from
from unicorn import UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from scene_reference import SAVE, hooks, read
from script_reference import CTX

RECORDS, STREAM, CAST = CTX + 0x294C, CTX + 0x5D0C, CTX + 0x6D0C
ITEMS, FILES, HANDLES = 0x02210000, 0x02300000, 0x02340000
MAIN_END = 0x020841E0
WEAPONS = (0x02077600, 0x020775F4, 0x0207760C, 0x02077618)


def compare_cast(arm, call, native, image, rom):
    main = bytes(rom.loadArm9().sections[0].data)
    localized = bytes(rom.getFileByName("PackData/_out_US.pck"))
    start, end = unpack_from("<II", main, 0x5F8B8 + 4*0x7CB)
    items = localized[start:end]
    arm.mem_write(ITEMS, items)
    species = {}
    for kind, file in ((2, 0x7D2), (3, 0x7C5)):
        begin, finish = unpack_from("<II", main, 0x5F8B8 + 4*file)
        size = 80 if kind == 2 else 64
        species[kind] = [unpack_from("<H", localized, o)[0] for o in range(begin, finish, size)]

    events = []
    files, handles = {}, {}
    state = {}

    def push(*values):
        events.extend((list(values) + [0, 0, 0])[:4])

    def slot_of(model):
        offset = model - (RECORDS + 8)
        assert offset % 276 == 0 and 0 <= offset < 24*276, hex(model)
        return offset // 276

    def texture_slot(texture):
        offset = texture - (RECORDS + 0x104)
        assert offset % 276 == 0 and 0 <= offset < 24*276, hex(texture)
        return offset // 276

    def track_of(track):
        offset = track - STREAM
        assert 0 <= offset < 24*152 and (offset % 152 - 24) % 28 == 0, hex(track)
        return (offset % 152 - 24) // 28

    def stack(index):
        return read(arm, arm.reg_read(UC_ARM_REG_SP) + 4*index)

    def handle(resource):
        address = HANDLES + 16*len(handles)
        handles[address] = resource
        return address

    def service(fn, a, b):
        r2, r3 = arm.reg_read(UC_ARM_REG_R2), arm.reg_read(UC_ARM_REG_R3)
        if fn == 0x1E184:
            address = FILES + 16*len(files)
            arm.mem_write(address, pack("<I", 0x10 | 0x100 << 8))
            files[address] = state["read"] = r3
            return address
        if fn == 0x7114:
            assert b == 0x100
            push(1, state["read"])
            return handle(state["read"])
        if fn == 0x69E4:
            assert handles[a] == files[b]
        if fn == 0x1FB50:
            assert b in files
        if fn == 0x1DB2C:
            assert a == 0
            push(2, r3)
            return handle(r3)
        if fn == 0x2F4C8:
            return handles[a] % 3 == 0
        if fn == 0x1A378:
            slot = slot_of(b)
            assert a == CTX+16 and r2 == 0 and texture_slot(r3) == slot
            push(3, slot, handles[stack(0)], stack(1))
        if fn == 0x1A594:
            assert a == CTX+16 and r2 == 0
            push(4, slot_of(b), handles[r3], stack(0))
        if fn == 0x1A4C4:
            assert a == CTX+16
            push(5, slot_of(b), slot_of(r2), r3)
        if fn == 0x1A3F0:
            assert a == CTX+16
            state["texture"] = (texture_slot(b), handles[r2])
        if fn == 0x196C4:
            slot = slot_of(a)
            assert texture_slot(b) == slot == state["texture"][0]
            push(6, slot, state["texture"][1])
        if fn == 0x23674:
            assert a == 0 and r2 == 1
            push(8, b)
            return ITEMS + 80*(b-1)
        if fn in (0x41C90, 0x1A050):
            raise AssertionError(f"unexpected call {fn:X}")
        if fn == 0x2F8B0:
            return 0x02380000
        if fn == 0x2B340:
            return 64
        if fn == 0x18D44:
            state["animators"] = state.get("animators", 0) + 1
            return 0x02390000 + 16*state["animators"]
        if fn == 0x1A094:
            assert a == CTX+16 and stack(0) == 1
            state["bound"] = (slot_of(b), track_of(r2), files[r3])
        if fn == 0x19DE8:
            slot, track = slot_of(a), track_of(b)
            assert (slot, track) == state["bound"][:2]
            push(7, slot | track << 8, state["bound"][2], r2)

    def clear(uc, access, address, size, value, user):
        offset = address - RECORDS
        if offset % 276 == 0x104 and size == 4:
            push(9, offset // 276)

    services = (0x1E184, 0x7114, 0x6E08, 0x69E4, 0x1FB50, 0x1DB2C, 0x2F4C8, 0x1A378,
                0x1A594, 0x1A4C4, 0x1A3F0, 0x196C4, 0x23674, 0x41C90, 0x1A050, 0x2F8B0,
                0x2B340, 0x18D44, 0x1A094, 0x19DE8)
    handlers = hooks(arm, services, service)
    handlers.append(arm.hook_add(UC_HOOK_MEM_WRITE, clear, begin=RECORDS, end=RECORDS + 24*276))

    def valid(address):
        return 0x02000000 <= address < MAIN_END

    def bits(item):
        return unpack_from("<I", items, 80*(item-1) + 76)[0] >> 18 & 3

    def run(save, sequence, stage=-1, resident=main):
        events.clear()
        files.clear()
        handles.clear()
        state.clear()
        arm.mem_write(CTX, bytes(0x8000))
        arm.mem_write(SAVE, bytes(save))
        arm.mem_write(CTX+0x6EB4, pack("<I", sequence))
        if stage >= 0:
            arm.mem_write(CTX+0x6EBC, pack("<I", stage))
            call(0x02095A2C, CTX)
        call(0x020984D0, CTX)
        call(0x02098770, CTX)
        if sequence >= 7:
            for entry in (0x020985F8, 0x02098064, 0x02097E6C, 0x02097C38):
                call(entry, CTX)
        expected = list(events)

        data = (c.c_uint8*len(save))(*save)
        out = (c.c_uint32*(24*5 + 8*13 + 24*13))()
        trace = (c.c_uint32*4096)()
        count = c.c_uint(0)
        assert native.ultimateCast(image, len(image), resident, len(resident), items, len(items), data,
                                   len(save), sequence, stage, trace, c.byref(count), out), sequence
        assert trace[:count.value] == expected, (sequence, stage, trace[:count.value], expected)
        assert bytes(data) == bytes(arm.mem_read(SAVE, len(save))), (sequence, stage)
        records = []
        for i in range(24):
            base = RECORDS + 276*i
            records += [read(arm, base), read(arm, base+4), *unpack("<3I", arm.mem_read(base+0x48, 12))]
        assert out[:120] == records, (sequence, stage, out[:120], records)
        if sequence >= 7:
            rows = list(unpack("<104I", arm.mem_read(CAST, 8*52)))
            assert out[120:224] == rows, (sequence, stage, out[120:224], rows)
        for i in range(24):
            slot = STREAM + 152*i
            actual = out[224 + 13*i:237 + 13*i]
            model = read(arm, slot)
            assert actual[0] == model, (sequence, stage, i)
            if not model:
                continue
            tracks = [*unpack("<4I", arm.mem_read(slot+8, 16)),
                      *[read(arm, slot+24+28*t+16) for t in range(4)],
                      *unpack("<4I", arm.mem_read(slot+0x88, 16))]
            assert actual[1:] == tracks, (sequence, stage, i, actual, tracks)
        return expected

    def lineup(rng):
        save = bytearray(0x2000)
        side = rng.randrange(2)
        pack_into("<H", save, 0x10DC, side)
        pack_into("<4H", save, 0x10BC, *[rng.randrange(900, 1100) for _ in range(4)])
        team = 2448 + 888*((side ^ 1) & 1)
        variant = rng.choice([0, 1, 2, 3, 3, 0, 1, 2, 4]) if rng.randrange(40) else 7
        pack_into("<H", save, team+818, variant)
        for i in range(3):
            member = team + 112*i
            save[member:member+112] = rng.randbytes(112)
            present = rng.choice([1, 1, 1, 1, 2, 0])
            if i == 0 or rng.randrange(6) == 0:
                kind = 1
            else:
                kind = rng.choice([2, 2, 2, 3, 3]) if rng.randrange(30) else rng.choice([0, 4])
            pack_into("<HH", save, member+44, kind, 0)
            pack_into("<H", save, member+48, present)
            if kind == 1:
                gear = [rng.randrange(len(items)//80 + 1) for _ in range(6)]
                for slot in {5, min(variant, 3)}:
                    while not gear[slot]:
                        gear[slot] = rng.randrange(1, len(items)//80 + 1)
                while variant == 3 and bits(gear[3]) == 3:
                    gear[3] = rng.randrange(1, len(items)//80 + 1)
                save[member+0x3C:member+0x42] = bytes(gear)
            elif kind in (2, 3):
                while True:
                    number = rng.choice(species[kind])
                    record = call(0x02022EAC if kind == 2 else 0x02022E78, number)
                    if not valid(record):
                        continue
                    forms = [f for f in range(3)
                             if not read(arm, record+0x98+16*f) or valid(read(arm, record+0x98+16*f))]
                    if forms:
                        break
                pack_into("<H", save, member+46, number)
                save[member+0x42] = rng.randrange(3)
                save[member+0x43] = rng.choice(forms)
        return save

    rng = Random(0x98770)
    native.ultimateCast.restype = c.c_bool
    textured = shared = attached = 0
    for sequence in range(18):
        trace = run(lineup(rng), sequence)
        kinds = trace[::4]
        textured += kinds.count(3)
        shared += kinds.count(5)
    for stage in range(25):
        run(bytes(0x2000), 7 + stage % 11, stage)
        run(lineup(rng), stage % 7, stage)
    for i in range(400):
        trace = run(lineup(rng), 7 + i % 11)
        attached += trace[::4].count(7)
    # Weapon channels are gated by the leader's channels. The cartridge
    # records agree, so move the leader's animation files to expose it.
    leader = bytes(main[0x813D0:0x813D8])
    for channels in ((0, 2159, 0, 2160), (2158, 0, 0, 0)):
        patched = bytearray(main)
        pack_into("<4H", patched, 0x813D0, *channels)
        arm.mem_write(0x020813D0, bytes(patched[0x813D0:0x813D8]))
        for i in range(20):
            run(lineup(rng), 7 + i % 11, resident=bytes(patched))
    arm.mem_write(0x020813D0, leader)
    for handle in handlers:
        arm.hook_del(handle)
    assert textured and shared and attached
    print(f"Matched 508 Ultimate model setups: {textured} textured and {shared} shared "
          f"registrations, {attached} looping cast animations, all 25 preview lineups")
