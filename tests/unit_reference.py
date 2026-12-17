"""Compare unit integration and post-collision transforms."""
import ctypes as c
from random import Random
from struct import pack
from scene_reference import CTX, FIELD, read


def compare_motion(arm, call, native):
    rng = Random(0x9ABA4)
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    arena = CTX+1024
    arm.mem_write(CTX, pack("<II24xI", 1, FIELD, arena))
    arm.mem_write(arena+20, pack("<8i", -4, 5, 2, 70, 60, 0, 35*4096, 1341))

    def jitter(n):
        return rng.randint(-n, n)

    for i in range(2048):
        flags, state = i % 2, i >> 1 & 1
        motion = [jitter(1 << 27), rng.choice([0, jitter(5000)]), rng.randrange(4097),
                  jitter(20000), jitter(20000), rng.randrange(500, 32000), rng.randrange(25000),
                  jitter(1500), -256, rng.randrange(4097), jitter(4000)]
        body = [rng.randint(100, 60000), jitter(2000), jitter(2000)]
        position = [jitter(1000) for _ in range(3)]
        position.extend([291*4096+jitter(180000), 286*4096+jitter(180000), rng.choice([0, 9000])])
        axes = []
        for _ in range(3):
            axes.extend([rng.choice([0, jitter(500)]), rng.randrange(4097), jitter(100000), 50000])
        angles = [jitter(1 << 27) for _ in range(3)]
        arm.mem_write(FIELD, bytes(1132))
        arm.mem_write(FIELD+8, pack("<I", 1))
        arm.mem_write(FIELD+108, pack("<HH", state | 256, flags))
        arm.mem_write(FIELD+132, pack("<11i", *motion))
        arm.mem_write(FIELD+180, pack("<3i", *body))
        arm.mem_write(FIELD+196, pack("<6i", *position))
        arm.mem_write(FIELD+232, pack("<15i", *axes, *angles))
        call(0x0209ABA4, CTX)
        call(0x0209A794, CTX)
        data = (c.c_int*37)(flags, state | 256, *motion, *body, *position, *axes, *angles)
        native.unitMotion(data, atan, sine, scales)
        expected = [read(arm, FIELD+108, "H")]
        offsets = [144, 148, 156, 172, 208, 212, 216, 368, 372, 376, 820, 904, 908, 912,
                   280, 240, 284, 256, 288, 272]
        expected.extend(read(arm, FIELD+j, "i") for j in offsets)
        assert data[:21] == expected, (i, data[:21], expected)
    print("Matched 2,048 unit movement, bounce, rotation and arena boundary updates")


def compare_unit_scripts(arm, call, native):
    from scene_reference import hooks
    rng = Random(0x9AA80)
    info, scripts = CTX+256, CTX+1024
    arm.mem_write(CTX, pack("<II", 1, FIELD))
    programs = [(0x80000005, 100), (0x0209D9C8, 0x0209DA08, 143, 0x0209D9D8, 2),
                (0x80000007, 102), (0x0209D9A0,)]
    for i, words in enumerate(programs):
        arm.mem_write(info+108+4*i, pack("<I", scripts+64*i))
        arm.mem_write(scripts+64*i, pack("<" + "I"*len(words), *words))
    handles = hooks(arm, [0x9EAE8], lambda *_: 0)
    for i in range(1536):
        action = rng.randrange(4)
        pending = rng.choice([0, 0x101, 0x202, 0x303])
        request = rng.randrange(4)*256 + rng.randrange(4)
        effects, wait = rng.randrange(4), rng.randrange(4)
        timers = [rng.choice([0, 0, 1, 2, 30]) for _ in range(4)]
        arm.mem_write(FIELD, bytes(136))
        arm.mem_write(FIELD+8, pack("<I4xIII", info, 0x0209EAE8, 0x0209EAE8, scripts))
        arm.mem_write(FIELD+84, pack("<H", wait))
        arm.mem_write(FIELD+116, pack("<8H", effects, pending, action, 2, *timers))
        call(0x0209F410, FIELD, request)
        call(0x0209B054, CTX)
        call(0x0209AA80, CTX)
        expected = [read(arm, FIELD+j, "H") for j in (120, 118, 122, 108, 84, 112)]
        expected.append(read(arm, FIELD+32))
        expected.extend(read(arm, FIELD+j, "h") for j in (124, 126, 128, 130))
        expected.append((read(arm, FIELD+24) - scripts) // 64)
        data = (c.c_int*12)(action, pending, request, effects, wait, *timers)
        native.unitCommands(data)
        assert data[:] == expected, (i, data[:], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 1,536 unit priority, fallback and action script updates")
