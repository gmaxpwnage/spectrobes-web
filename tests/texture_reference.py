"""Video memory, texture files and their binding to models."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3
from joint_reference import model_files, pattern_file, table_values
from render_reference import (ANIMATIONS, CAMERA, CLIPS, MODEL, OBJECT, Clip, Stage, check_commands, names,
                              random_scene)
from scene_reference import read

NODES, FILES, SLOT, SLOTS = 0x02310000, 0x09000000, 0x100000, 24
TEXELS, COLORS = (0x02028900, 0x02028870), (0x02028B1C, 0x02028AC4)


def start_memory(arm, call, native, texels, colors, nodes):
    """Set up both pools like a scene does. The fifth argument goes on the stack."""
    arm.mem_write(NODES, bytes(32*nodes))
    arm.mem_write(0x023FF000, pack('<I', 1))
    call(0x020289B4, texels, 0, NODES, 16*nodes)
    call(0x02028C00, colors, NODES+16*nodes, 16*nodes, 1)
    return c.c_void_p(native.textureSession(texels, colors, nodes))


def compare_memory(arm, call, native):
    rng = Random(0x2842C)
    operations = failures = 0
    for case in range(60):
        texels, colors = ((0x80000, 0x10000), (0x20000, 0x8000))[case % 2]
        nodes = (256, 12, 6)[case % 3]
        session = start_memory(arm, call, native, texels, colors, nodes)
        held = [], []
        for _ in range(300):
            kind = rng.randrange(2)
            allocate, release = (TEXELS, COLORS)[kind]
            if held[kind] and rng.random() < 0.45:
                key = held[kind].pop(rng.randrange(len(held[kind])))
                start, size = (key & 0xFFFF) << 3, (key >> 16) << (3 if kind else 4)
                assert native.textureRelease(session, kind, start, size) == (call(release, key) == 0), (case, kind)
            else:
                size = rng.choice((0, rng.randrange(1, 300), rng.randrange(1, 0x9000 >> kind*3), 0x7FFFF*(1-kind)))
                key = call(allocate, size, 0)
                assert native.textureAllocate(session, kind, size) == key, (case, kind, size, hex(key))
                if key:
                    held[kind].append(key)
                failures += not key
            operations += 1
        native.textureClose(session)
    print(f'Matched {operations:,} video memory operations, {failures:,} without enough room')


def compare_textures(arm, call, native, rom):
    native.textureSession.restype = c.c_void_p
    native.textureAllocate.restype = c.c_uint32
    native.textureRelease.restype = c.c_bool
    compare_memory(arm, call, native)
    rng = Random(0x2AA30)
    models, *_, textures = model_files(native, rom)
    arm.mem_map(MODEL, 0x800000)
    arm.mem_map(FILES, SLOTS*SLOT)
    camera = bytes(arm.mem_read(CAMERA, 0x100))
    uploads = []

    def upload(uc, pc, size, user):
        uploads.extend(uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, upload, begin=0x02006424, end=0x02006424)
    stage = Stage(arm, call)

    wearers = []  # every model with the texture and palette names it asks for
    for file in models:
        block_at = unpack_from('<I', file, 16)[0]
        for index, start in enumerate(table_values(file[block_at:], 8)):
            model = file[block_at+start:]
            materials = unpack_from('<I', model, 8)[0]
            lists = [names(model, materials+unpack_from('<H', model, materials+2*i)[0]) for i in range(2)]
            wearers.append((file, index, block_at+start, materials, *map(set, lists)))

    sets = textures+[file for file in models if unpack_from('<H', file, 14)[0] == 2]
    # Dress models in textures of other sizes too.
    def resized(file):
        data = bytearray(file)
        directory = unpack_from('<H', data, 12)[0]
        block = unpack_from('<I', data, directory+4*(unpack_from('<H', data, 14)[0]-1))[0]
        entries = block+60+unpack_from('<H', data, block+66)[0]
        for i in range(data[block+61]):
            at = entries+4+8*i+4
            size = unpack_from('<I', data, at)[0] & ~0x3FFFFF
            data[at:at+4] = pack('<I', size | 8 << rng.randrange(8) | (8 << rng.randrange(8)) << 11)
        return bytes(data)

    sets = [resized(file) if rng.random() < 0.2 else file for file in sets]
    rng.shuffle(sets)
    loaded = {}  # slot: (native number, file, block address)
    session, fragile, broken = None, False, 0

    def restart(room):
        nonlocal session, fragile
        if session:
            native.textureClose(session)
        loaded.clear()
        session, fragile = start_memory(arm, call, native, *room, 256), False

    out = (c.c_uint32*200000)()
    complete = c.c_bool()
    refused = dressed = partial = drawn = 0
    for number, file in enumerate(sets):
        if number % 400 == 0:  # most scenes, the smallest one, and one that runs out of palettes first
            room = ((0x80000, 0x10000), (0x20000, 0x8000), (0x80000, 0x800))[number//400]
            restart(room)
        slot = number % SLOTS
        if slot in loaded:
            old, _, block = loaded.pop(slot)
            native.textureUnload(session, old)
            for at, function in ((8, TEXELS[1]), (0x2C, COLORS[1])):
                if read(arm, block+at):
                    call(function, read(arm, block+at))
        address = FILES+SLOT*slot
        assert len(file) <= SLOT
        arm.mem_write(address, file)
        uploads.clear()
        result = native.textureLoad(session, file, len(file), out)
        if result < 0 and fragile:
            # A second palette failure in one scene breaks the original. It
            # unlinks the empty region of the first one twice and loses all
            # free memory.
            restart(room)
            broken += 1
            continue
        accepted = call(0x02017C00, address)
        assert (result >= 0) == bool(accepted), (number, result, accepted)
        if not accepted:
            refused += 1
            fragile = read(arm, read(arm, 0x0208CF5C)+4) == 0
            continue
        block = call(0x0202F4C8, address)
        for i in range(2, len(uploads), 4):
            uploads[i] -= address
        assert out[:2] == [read(arm, block+8), read(arm, block+0x2C)]
        assert out[2:2+len(uploads)] == uploads, (number, out[2:10], uploads)
        loaded[slot] = result, file, block

        tex = file[block-address:]
        texture_names = names(tex, 60)
        palette_names = names(tex, unpack_from('<H', tex, 52)[0])
        fitting = [w for w in wearers if w[4] & set(texture_names)]
        for model, index, at, materials, *_ in rng.sample(fitting, min(3, len(fitting))):
            arm.mem_write(MODEL, model)
            arm.mem_write(CAMERA, bytes(0x100))
            arm.mem_write(OBJECT, bytes(0x400))
            # Binding covers the whole file, so look only at this model.
            whole = call(0x0202AA30, MODEL+unpack_from('<I', model, 16)[0], block)
            records = [MODEL+at+materials+v for v in table_values(model[at+materials:], 4)]

            def state():
                return [n for r in records for n in (read(arm, r+20), read(arm, r+28, 'H'),
                                                     read(arm, r+36), read(arm, r+40))]

            def dress(release, pattern=None, scene=None):
                return native.textureDress(session, result, model, len(model), index, release, c.byref(complete),
                                           pattern, scene, out, len(out))

            assert dress(False) == len(records)
            assert out[:4*len(records)] == state(), (number, index, out[:8], state()[:8])
            if model[unpack_from('<I', model, 16)[0]+9] == 1:
                assert complete.value == bool(whole)
            partial += not complete.value
            dressed += 1

            # Swap textures over time while drawing.
            material_names = names(model[at:], materials+4)
            clip = pattern_file(rng, material_names, rng.sample(texture_names, min(len(texture_names), 200)),
                                rng.sample(palette_names, min(len(palette_names), 200)) or None) \
                if palette_names else None
            if clip:
                scene, view = random_scene(rng)
                arm.mem_write(CAMERA+0x94, pack('<3I', *scene))
                arm.mem_write(CLIPS, clip)
                clip_block = unpack_from('<I', clip, 16)[0]
                start = clip_block+table_values(clip[clip_block:], 8)[0]
                time = rng.randrange(unpack_from('<H', clip, start+4)[0])*4096
                call(0x0202B234, OBJECT, MODEL+at)
                call(0x0202B294, ANIMATIONS, CLIPS+start, MODEL+at, block)
                arm.mem_write(ANIMATIONS, pack('<i', time))
                call(0x0202B064, OBJECT, ANIMATIONS)
                expected = stage.draw(view)
                size = dress(False, c.byref(Clip(clip, len(clip), 0, time)),
                             (c.c_uint32*15)(*scene, *(v & 0xFFFFFFFF for v in view)))
                check_commands(out, size, expected, f'set {number} model {index}')
                drawn += 1

            for function in (0x0202AC50, 0x0202AAB0):
                call(function, MODEL+at)
            dress(True)
            assert out[:4*len(records)] == state(), (number, index, 'release')
    native.textureClose(session)
    stage.close()
    arm.hook_del(hook)
    arm.mem_write(CAMERA, camera)
    arm.mem_unmap(MODEL, 0x800000)
    arm.mem_unmap(FILES, SLOTS*SLOT)
    print(f'Matched {len(sets):,} texture files, {refused+broken} refused for lack of memory, on {dressed:,} models, '
          f'{partial} with missing names, and {drawn:,} drawings with changing textures')
