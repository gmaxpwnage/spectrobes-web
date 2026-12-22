"""Draw every model on the cartridge and compare the geometry commands."""
import ctypes as c
from random import Random
from struct import pack, pack_into, unpack, unpack_from
from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1
from joint_reference import model_files, table_values

OBJECT, ANIMATIONS = 0x02300000, 0x02300100
MODEL, CLIPS = 0x08000000, 0x08400000
CAMERA = 0x0208CF70
MESH = 0xFF
# Parameters of the hardware commands that the library itself sends.
PARAMETERS = {0x10: 1, 0x11: 0, 0x12: 1, 0x13: 1, 0x14: 1, 0x15: 0, 0x16: 16, 0x17: 12, 0x18: 16, 0x19: 12,
              0x1A: 9, 0x1B: 3, 0x1C: 3, 0x22: 1, 0x29: 1, 0x2A: 1, 0x2B: 1, 0x30: 1, 0x31: 1}


class Clip(c.Structure):
    _fields_ = [('data', c.c_char_p), ('size', c.c_uint32), ('index', c.c_uint32), ('time', c.c_int32)]


def wrap(value):
    return (value+0x80000000 & 0xFFFFFFFF)-0x80000000


class GeometryEngine:
    """Decodes the command queue and keeps the matrices that the CPU can read back."""

    def __init__(self, view):
        self.commands, self.pending, self.values = [], [], []
        self.mode, self.stack = 2, {}
        self.position = [list(view[3*r:3*r+3]) for r in range(4)]
        self.normal = [row[:] for row in self.position[:3]]

    def queue(self, word):
        if not self.pending:
            self.pending = [op for op in pack('<I', word) if op]
        else:
            self.values.append(word)
        while self.pending and len(self.values) == PARAMETERS[self.pending[0]]:
            self.run(self.pending.pop(0), self.values)
            self.values = []

    def run(self, op, values):
        self.commands.append((op, tuple(values)))
        if op == 0x10:
            self.mode = values[0] & 3
        if self.mode not in (1, 2):
            return
        v = [wrap(x) for x in values]
        both = self.mode == 2
        identity = [[4096*(r == k) for k in range(3)] for r in range(4)]
        if op == 0x13:
            self.stack[v[0]] = [r[:] for r in self.position], [r[:] for r in self.normal]
        elif op == 0x14:
            saved = self.stack.get(v[0], (identity, identity[:3]))
            self.position, self.normal = ([r[:] for r in m] for m in saved)
        elif op == 0x15:
            self.position = identity
            if both:
                self.normal = [r[:] for r in identity[:3]]
        elif op == 0x17:
            self.position = [v[3*r:3*r+3] for r in range(4)]
            if both:
                self.normal = [r[:] for r in self.position[:3]]
        elif op in (0x19, 0x1A, 0x1B, 0x1C):
            if op == 0x1B:
                m = [[v[r]*(r == k) for k in range(3)] for r in range(3)]+[[0, 0, 0]]
            elif op == 0x1C:
                m = identity[:3]+[v]
            else:
                m = [v[3*r:3*r+3] for r in range(len(v)//3)]+([[0, 0, 0]] if op == 0x1A else [])
            old = self.position
            self.position = [[wrap(sum(row[i]*old[i][k] for i in range(3)) + 4096*(r == 3)*old[3][k] >> 12)
                              for k in range(3)] for r, row in enumerate(m)]
            if both and op in (0x19, 0x1A):
                old = self.normal
                self.normal = [[wrap(sum(row[i]*old[i][k] for i in range(3)) >> 12) for k in range(3)]
                               for row in m[:3]]


def repeat_script(file, start, rng):
    """Run a model's script twice in one drawing, so that kept materials get reused.

    No model sets the wireframe flag, so some materials get it here."""
    block_at = unpack_from('<I', file, 16)[0]
    at = block_at+start
    data = bytearray(file)
    begin = at+unpack_from('<I', file, at+4)[0]
    end = begin
    sizes = {0: 1, 2: 3, 3: 2, 4: 2, 5: 2, 6: 4, 7: 2, 11: 1, 12: 3}
    while file[end] & 31 != 1:
        op = file[end] & 31
        end += 3+3*file[end+2] if op == 9 else sizes[op]+(bin(file[end] >> 5 & 3).count('1') if op in (6, 7) else 0)
    pack_into('<I', data, at+4, len(data)-at)
    data += file[begin:end]*2+b'\x01'
    data += bytes(-len(data) % 4)
    pack_into('<I', data, block_at+4, len(data)-block_at)
    table = at+unpack_from('<I', file, at+8)[0]
    for offset in table_values(file[table:], 4):
        if rng.random() < 0.3:
            data[table+offset+30] |= 32
    return bytes(data)


def compare_texture_matrix(arm, call, native):
    """Every combination of scale, rotation and movement, also for replaced textures."""
    rng = Random(0x31BC8)
    state, out = 0x02300000, (c.c_uint32*16)()
    engine = []
    hook = arm.hook_add(UC_HOOK_MEM_WRITE, lambda uc, access, address, size, value, user:
                        engine.append(value & 0xFFFFFFFF), begin=0x04000400, end=0x0400043F)
    for case in range(4000):
        unit_scale, unit_turn, still = case & 1, case & 2, case & 4
        limit = 1 << rng.randrange(6, 16)
        scale = [4096]*2 if unit_scale else [rng.randrange(-limit, limit) for _ in range(2)]
        turn = (0, 4096) if unit_turn else (rng.randrange(-4096, 4097), rng.randrange(-4096, 4097))
        move = [0]*2 if still else [rng.randrange(-limit*8, limit*8) for _ in range(2)]
        size = [8 << rng.randrange(8) if case & 8 else rng.randrange(8, 1025) for _ in range(2)]
        ratio = [rng.choice((4096, 2048, 8192, rng.randrange(1, 40000))) for _ in range(2)]
        arm.mem_write(state, pack('<I20x2i2h2i2H2i', bool(unit_scale) | bool(unit_turn)*2 | bool(still)*4 | 8,
                                  *scale, *turn, *move, *size, *ratio))
        engine.clear()
        call(0x02031BC8, state)
        native.textureMatrix((c.c_int32*10)(*scale, *turn, *move, *size, *ratio), out)
        assert engine[0] == 0x101610 and engine[1] == 3 and engine[-1] == 2
        assert out[:] == engine[2:18], (case, scale, turn, move, size, ratio, out[:], engine[2:18])
    arm.hook_del(hook)


class Stage:
    """Draws models with the original library and records the geometry commands."""

    def __init__(self, arm, call):
        self.arm, self.call, self.engine = arm, call, None
        self.hooks = [arm.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=0x04000400, end=0x0400047F),
                      arm.hook_add(UC_HOOK_CODE, self.mesh, begin=0x0202E844, end=0x0202E844),
                      arm.hook_add(UC_HOOK_CODE, self.readback, begin=0x0203BE34, end=0x0203BE34),
                      arm.hook_add(UC_HOOK_CODE, self.readback, begin=0x0203BDEC, end=0x0203BDEC)]
        for pointer in (0x0208D1D4, 0x0208FED8, 0x0208FEDC):
            arm.mem_write(pointer, bytes(4))

    def close(self):
        for hook in self.hooks:
            self.arm.hook_del(hook)

    def write(self, uc, access, address, size, value, user):
        value &= 0xFFFFFFFF
        engine = self.engine
        if address < 0x04000440:
            engine.queue(value)
            return
        op = 0x10 + (address-0x04000440 >> 2)
        if not PARAMETERS[op]:
            engine.run(op, [])
        else:
            engine.values.append(value)
            if len(engine.values) == PARAMETERS[op]:
                values, engine.values = engine.values, []
                engine.run(op, values)

    def mesh(self, uc, pc, size, user):
        self.engine.commands.append((MESH, (uc.reg_read(UC_ARM_REG_R0)-MODEL, uc.reg_read(UC_ARM_REG_R1))))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def readback(self, uc, pc, size, user):
        uc.mem_write(0x04000600, bytes(4))
        rows = [[*row, 4096*(r == 3)] for r, row in enumerate(self.engine.position)]
        uc.mem_write(0x04000640, pack('<16i', *sum(rows, [])))
        uc.mem_write(0x04000680, pack('<9i', *sum(self.engine.normal, [])))

    def draw(self, view):
        self.engine = engine = GeometryEngine(view)
        self.call(0x0202E1FC, OBJECT, count=20000000)
        assert not engine.pending and not engine.values
        # Blended normals go out with stack garbage as their position, which
        # the very next matrix replaces.
        for i, (a, b, d) in enumerate(zip(engine.commands, engine.commands[1:], engine.commands[2:])):
            if a[0] == d[0] == 0x17 and b == (0x10, (1,)):
                engine.commands[i] = (0x17, a[1][:9]+(0, 0, 0))
        return engine.commands


def check_commands(out, size, expected, label):
    """Compare the flat native list with the original commands."""
    assert size >= 0, (size, label)
    actual, at = [], 0
    while at < size:
        length = out[at] >> 8
        actual.append((out[at] & 255, tuple(out[at+1:at+1+length])))
        at += 1+length
    if actual != expected:
        first = next((i for i, (a, b) in enumerate(zip(actual, expected)) if a != b), min(len(actual), len(expected)))
        raise AssertionError(f'{label} command {first} of {len(expected)}:\n'
                             f'native {actual[max(first-2, 0):first+3]}\noriginal {expected[max(first-2, 0):first+3]}')
    return actual


def random_scene(rng):
    """Three scene material words and a view matrix."""
    return ([rng.getrandbits(32) for _ in range(3)],
            [rng.randrange(-4096, 4097) for _ in range(9)]+[rng.randrange(-90000, 90000) for _ in range(3)])


def names(block, at):
    """Entries of a library name table, in order."""
    start = at+unpack_from('<H', block, at+6)[0]
    start += unpack_from('<H', block, start+2)[0]
    return [block[start+16*i:start+16*i+16] for i in range(block[at+1])]


def clips(files, summary):
    found = []
    for file in files:
        block = file[unpack_from('<I', file, 16)[0]:]
        for index, start in enumerate(table_values(block, 8)):
            found.append((file, index, start, unpack_from('<H', block, start+4)[0], summary(block[start:])))
    return found


def compare_render(arm, call, native, rom):
    rng = Random(0x2E4E4)
    models, joints, colors, textures, patterns, visibility, _ = model_files(native, rom)
    compare_texture_matrix(arm, call, native)
    arm.mem_map(MODEL, 0x800000)
    saved = bytes(arm.mem_read(CAMERA, 0x100))
    stage = Stage(arm, call)

    def last_joint(clip):
        return max(clip[unpack_from('<H', clip, 20+2*i)[0]+3] for i in range(unpack_from('<H', clip, 6)[0]))

    joint_clips = clips(joints, last_joint)
    color_clips = clips(colors, lambda clip: set(names(clip, 8)))
    texture_clips = clips(textures, lambda clip: set(names(clip, 8)))
    visibility_clips = clips(visibility, lambda clip: unpack_from('<H', clip, 6)[0])
    out = (c.c_uint32*200000)()
    drawn = commands = meshes = 0
    used = [0]*4
    for file in models:
        block_at = unpack_from('<I', file, 16)[0]
        block = file[block_at:]
        original = file
        for index, start in enumerate(table_values(block, 8)):
            model = block[start:]
            count = model[23]
            materials = set(names(model, unpack_from('<I', model, 8)[0]+4))
            choices = [[clip for clip in joint_clips if clip[4] < count],
                       [clip for clip in color_clips if clip[4] & materials],
                       [clip for clip in texture_clips if clip[4] & materials],
                       [clip for clip in visibility_clips if clip[4] == count]]
            for case in range(5):
                file = repeat_script(original, start, rng) if case == 4 else original
                arm.mem_write(MODEL, file)
                scene, view = random_scene(rng)
                arm.mem_write(CAMERA, bytes(0x100))
                arm.mem_write(CAMERA+0x94, pack('<3I', *scene))
                arm.mem_write(OBJECT, bytes(0x200))
                call(0x0202B234, OBJECT, MODEL+block_at+start)
                native_clips = (Clip*4)()
                address = CLIPS
                for kind, options in enumerate(choices):
                    if not case or not options or (kind and rng.random() < 0.2):
                        continue
                    clip_file, clip_index, offset, frames, _ = rng.choice(options)
                    time = rng.randrange(frames*4096) if kind == 0 else rng.randrange(frames)*4096
                    native_clips[kind] = Clip(clip_file, len(clip_file), clip_index, time)
                    arm.mem_write(address, clip_file)
                    animation = ANIMATIONS+0x200*kind
                    arm.mem_write(animation, bytes(0x200))
                    call(0x0202B294, animation, address+unpack_from('<I', clip_file, 16)[0]+offset,
                         MODEL+block_at+start, 0)
                    arm.mem_write(animation, pack('<i', time))
                    call(0x0202B064, OBJECT, animation)
                    address += len(clip_file)+63 & ~63
                    used[kind] += 1
                expected = stage.draw(view)
                size = native.renderModel(file, len(file), index, native_clips,
                                          (c.c_uint32*15)(*scene, *(v & 0xFFFFFFFF for v in view)), out, len(out))
                actual = check_commands(out, size, expected, f'model {index} case {case}')
                drawn += 1
                commands += len(actual)
                meshes += sum(op == MESH for op, _ in actual)
    stage.close()
    arm.mem_write(CAMERA, saved)
    arm.mem_unmap(MODEL, 0x800000)
    print(f'Matched {drawn:,} drawings of {len(models)} models: {commands:,} geometry commands and {meshes:,} meshes, '
          f'4,000 texture matrices, '
          f'with {used[0]:,} joint, {used[1]:,} color, {used[2]:,} texture and {used[3]:,} visibility clips')
