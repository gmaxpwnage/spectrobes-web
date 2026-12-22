"""Resting skeletons and joint animation clips from every model file on the cartridge."""
import ctypes as c
from random import Random
from struct import pack, unpack, unpack_from
from unicorn import UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R1, UC_ARM_REG_R3)
from scene_reference import read

RENDER, OBJECT, RESULT, SCRIPT, CALLBACK = 0x02300000, 0x02300400, 0x02300800, 0x02300C00, 0x02300E00
CLIP, MODEL = 0x08000000, 0x08200000


def model_files(native, rom):
    """Find models, the five kinds of animation files and textures, also inside compressed packs."""
    main = bytes(rom.loadArm9().sections[0].data)
    found = {magic: {} for magic in (b'BMD0', b'BCA0', b'BMA0', b'BTA0', b'BTP0', b'BVA0', b'BTX0')}

    unpacked = (c.c_uint8*0x200000)()

    def scan(data):
        if data[:1] == b'\x10':
            length = native.unpackAnimation(data, len(data), unpacked, len(unpacked))
            data = bytes(unpacked)[:length] if length else data
        for magic, files in found.items():
            at = data.find(magic+b'\xff\xfe')
            while at >= 0:
                size = unpack_from('<I', data, at+8)[0]
                if 32 < size <= len(data)-at:
                    files.setdefault(bytes(data[at:at+size]))
                at = data.find(magic+b'\xff\xfe', at+4)

    pack_file = rom.getFileByName('PackData/_out.pck')
    offsets = unpack_from('<3156I', main, 0x69584)
    for data in rom.files:
        if data is not pack_file:
            scan(bytes(data))
    data = bytes(pack_file)
    assert offsets[0] == 0 and max(offsets) <= len(data)
    for start, end in zip(offsets, offsets[1:]):
        if end > start:
            scan(data[start:end])
    return [list(files) for files in found.values()]


def table_values(block, start):
    """Values of a library name table at `start`, relative to the block."""
    entries = start+unpack_from('<H', block, start+6)[0]
    step = unpack_from('<H', block, entries)[0]
    return [unpack_from('<I', block, entries+4+step*i)[0] for i in range(block[start+1])]


def compare_joints(arm, call, native, rom):
    rng = Random(0x308CC)
    native.jointSample.restype = c.c_bool
    models, clips, *surfaces, _ = model_files(native, rom)
    arm.mem_map(CLIP, 0x400000)
    scales = []

    def callback(uc, pc, size, user):
        values = unpack('<6i', uc.mem_read(uc.reg_read(UC_ARM_REG_R1), 24)) \
            if not uc.reg_read(UC_ARM_REG_R3) & 4 else None
        scales.append(values)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hook = arm.hook_add(UC_HOOK_CODE, callback, begin=CALLBACK, end=CALLBACK)
    saved = bytes(arm.mem_read(0x0208D1D4, 4))
    arm.mem_write(0x0208D1D4, pack('<I', RENDER))
    arm.mem_write(RENDER, pack('<I', SCRIPT))
    arm.mem_write(RENDER+0xE8, pack('<I', CALLBACK))

    def result():
        flags = read(arm, RESULT) & 6
        values = scales.pop()
        assert not scales
        flags |= values is None
        rotation = unpack('<9i', arm.mem_read(RESULT+0x28, 36)) if not flags & 2 \
            else (4096, 0, 0, 0, 4096, 0, 0, 0, 4096)
        translation = unpack('<3i', arm.mem_read(RESULT+0x4C, 12)) if not flags & 4 else (0, 0, 0)
        return [flags, *rotation, *translation, *(values or (4096,)*6)]

    joints = 0
    largest, most = None, 0
    for file in models:
        block = unpack_from('<I', file, 16)[0]
        for index, start in enumerate(table_values(file[block:], 8)):
            out = (c.c_int32*(19*256))()
            count = native.skeletonPoses(file, len(file), index, out)
            nodes = block+start+64
            assert count == file[nodes+1] > 0, (count, file[nodes+1])
            if count > most and index == 0:
                largest, most = file, count
            arm.mem_write(MODEL, file[nodes:nodes+0x10000])
            arm.mem_write(RENDER+0xD4, pack('<I', MODEL))
            for joint in range(count):
                arm.mem_write(SCRIPT, bytes([0, joint]))
                arm.mem_write(RESULT, bytes(0x60))
                for function in (0x02030E7C, 0x02030CB4, 0x02030E14):
                    call(function, RESULT)
                assert out[19*joint:19*joint+19] == result(), (index, joint)
            joints += count

    # Use the largest skeleton for parts that refer back to the resting pose.
    nodes = unpack_from('<I', largest, 16)[0]
    nodes += table_values(largest[nodes:], 8)[0]+64
    arm.mem_write(MODEL, largest[nodes:nodes+0x10000])
    samples = tracks_seen = 0
    kinds = set()
    step = 1
    for file in clips:
        block = unpack_from('<I', file, 16)[0]
        arm.mem_write(CLIP, file[block:])
        for index, start in enumerate(table_values(file[block:], 8)):
            out = (c.c_uint32*256)()
            count = native.jointTracks(file, len(file), index, out)
            address = CLIP+start
            frames = read(arm, address+4, 'H')
            assert count == read(arm, address+6, 'H'), (count, index)
            for track in range(count):
                # Every distinct layout gets compared, plus a share of the rest.
                offset = read(arm, address+20+2*track, 'H')
                kind = (out[track] & 0xffffff, *(read(arm, address+offset+4+8*i) >> 29 for i in range(3)))
                step += 1
                if kind in kinds and step % 7:
                    continue
                kinds.add(kind)
                tracks_seen += 1
                last = frames*4096
                times = [0, last-4096, last-1, last, -5,
                         *(rng.randrange(frames)*4096 for _ in range(3)),
                         *(rng.randrange(last) for _ in range(4))]
                joint = rng.randrange(most)
                arm.mem_write(SCRIPT, bytes([0, joint]))
                poses = (c.c_int32*(19*len(times)))()
                assert native.jointSample(file, len(file), index, track, largest, len(largest), joint,
                                          (c.c_int32*len(times))(*times), len(times), poses)
                for i, time in enumerate(times):
                    arm.mem_write(OBJECT, pack('<iII', time, 0, address))
                    arm.mem_write(RESULT, bytes(0x60))
                    call(0x02030EE4, RESULT, OBJECT, track)
                    expected = result()
                    assert poses[19*i:19*i+19] == expected, (hex(out[track]), kind, frames, time,
                                                              poses[19*i:19*i+19], expected)
                samples += len(times)
    arm.hook_del(hook)
    arm.mem_write(0x0208D1D4, saved)
    compare_surfaces(arm, call, native, surfaces)
    arm.mem_unmap(CLIP, 0x400000)
    print(f"Matched {joints:,} resting joints in {len(models)} models and {samples:,} animated joint "
          f"poses on {tracks_seen:,} tracks from {len(clips)} files")


def pattern_file(rng, materials=None, textures=None, palettes=None):
    """Build a texture pattern clip. The cartridge supports the format but has no such file.

    The lists hold padded 16-byte names, made up by default."""
    def padded(kind, count):
        return [b'%s%02d' % (kind, i) + bytes(14-len(kind)) for i in range(count)]

    material_names = materials or padded(b'material', rng.randrange(1, 9))
    texture_names = textures or padded(b'texture', rng.randrange(1, 20))
    palette_names = palettes or padded(b'palette', rng.randrange(1, 20))
    materials, textures, palettes = map(len, (material_names, texture_names, palette_names))
    frames = rng.randrange(2, 200)
    keys = []
    for _ in range(materials):
        starts = [0, *sorted(rng.sample(range(1, frames), rng.randrange(min(frames-1, 12)+1)))]
        keys.append([pack('<HBB', start, rng.randrange(textures), rng.choice((255, rng.randrange(palettes))))
                     for start in starts])
    table_size = 12+materials*24  # entries start at +8, names follow the 8-byte values
    table = pack('<BBHHH', 0, materials, table_size, 8, 8) + pack('<HH', 8, 4+8*materials)
    offset = 12+table_size
    for track in keys:
        # The library guesses a key from the average number of keys per frame.
        table += pack('<HHhH', len(track), 0, len(track)*4096//frames, offset)
        offset += 4*len(track)
    table += b''.join(material_names)
    assert len(table) == table_size
    clip = pack('<IHBBHH', 0x5450004D, frames, textures, palettes, offset, offset+16*textures)
    clip += table + b''.join(sum(keys, []))
    clip += b''.join(texture_names+palette_names)
    names = pack('<BBHHH', 0, 1, 32, 8, 8) + pack('<HHI', 4, 8, 40) + b'pattern'.ljust(16, b'\0')
    block = b'PAT0' + pack('<I', 8+len(names)+len(clip)) + names + clip
    assert len(names) == 32
    return b'BTP0\xff\xfe\0\x01' + pack('<IHHI', 20+len(block), 16, 1, 20) + block


def compare_surfaces(arm, call, native, kinds):
    """Material colors, texture transforms, texture patterns and visibility."""
    assert not kinds[2]
    patterns = Random(0x317F4)
    kinds[2] = [pattern_file(patterns) for _ in range(200)]
    native.surfaceSample.restype = c.c_bool
    texture_names = {}
    handle = arm.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: (
        texture_names.__setitem__(user, bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R1), 16))),
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))), user_data=0, begin=0x020318D4, end=0x020318D4)
    handles = [handle, arm.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: (
        texture_names.__setitem__(user, bytes(uc.mem_read(uc.reg_read(UC_ARM_REG_R1), 16))),
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))), user_data=1, begin=0x0203187C, end=0x0203187C)]
    rng = Random(0x30FC0)
    functions = (0x02030FC0, 0x020313E8, 0x020317F4, 0x02031A78)
    totals = []
    for kind, files in enumerate(kinds):
        total = 0
        for file in files:
            block = unpack_from('<I', file, 16)[0]
            arm.mem_write(CLIP, file[block:])
            for index, start in enumerate(table_values(file[block:], 8)):
                address = CLIP+start
                frames = read(arm, address+4, 'H')
                items = native.surfaceCount(file, len(file), index, kind)
                assert items == (read(arm, address+6, 'H') if kind == 3
                                 else read(arm, address+(13 if kind == 2 else 9), 'B')), (kind, items)
                for item in range(items):
                    for frame in {0, frames-1, *(rng.randrange(frames) for _ in range(6))}:
                        time = frame*4096 + rng.choice((0, 2048))
                        out = (c.c_int32*9)()
                        assert native.surfaceSample(file, len(file), index, kind, item, time, out)
                        arm.mem_write(OBJECT, pack('<iIIIII', time, 0, address, 0, 0, 0))
                        arm.mem_write(RESULT, bytes(0x60))
                        texture_names.clear()
                        call(functions[kind], RESULT, OBJECT, item)
                        if kind == 0:
                            a, b, polygon = unpack('<III', arm.mem_read(RESULT+4, 12))
                            expected = [a & 65535, a >> 16, b & 65535, b >> 16, polygon >> 16 & 31]
                        elif kind == 1:
                            flags = read(arm, RESULT) & 7
                            scale, turn, move = (unpack(f, arm.mem_read(RESULT+o, struct_size)) for f, o, struct_size
                                                 in (('<2i', 24, 8), ('<2h', 32, 4), ('<2i', 36, 8)))
                            expected = [flags, *((4096, 4096) if flags & 1 else scale),
                                        *((0, 4096) if flags & 2 else turn), *((0, 0) if flags & 4 else move)]
                        elif kind == 2:
                            palette = texture_names.get(1)
                            expected = [*unpack('<4i', texture_names[0]), palette is not None,
                                        *unpack('<4i', palette or bytes(16))]
                        else:
                            expected = [int(read(arm, RESULT) != 0)]
                        assert out[:len(expected)] == expected, (kind, index, item, time, out[:], expected)
                        total += 1
        totals.append((len(files), total))
    for handle in handles:
        arm.hook_del(handle)
    print('Matched ' + ', '.join(f'{total:,} {name} samples from {files} files' for (files, total), name in
                                 zip(totals, ('material color', 'texture transform', 'generated texture pattern', 'visibility'))))
