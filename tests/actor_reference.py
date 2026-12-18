"""Compare all five battle actor passes, from lifetime update to release."""
import ctypes as c
from random import Random
from struct import pack
from scene_reference import CTX, FIELD, hooks, read


def compare_actors(arm, call, native):
    rng = Random(0x9FE5C)
    arena, owner, info, script = (CTX+i for i in (512, 1024, 3072, 4096))
    sine = bytes(arm.mem_read(0x02075F84, 4096))

    def service(fn, a, b):
        nonlocal releases
        if fn == 0xA04B8:
            releases += 1

    handles = hooks(arm, [0xA04B8, 0x9EAE8], service)
    arm.mem_write(CTX, pack("<II32xI", 1, FIELD, arena))
    arm.mem_write(arena+20, pack("<5i", -4, 5, 2, 70, 60))
    arm.mem_write(owner+196, pack("<6i", 7, 8, 9, 123456, 456789, 512))
    arm.mem_write(owner+280, pack("<3i", 12345, 24690, 37035))
    for i in range(8):
        arm.mem_write(info+120+4*i, pack("<I", script+8*i))
        arm.mem_write(script+8*i, pack("<II", 0x80000003+i, 100+i))

    def jitter(n):
        return rng.randint(-n, n)

    for i in range(2048):
        releases = 0
        lifetime, flags = rng.choice([0, 1, 2, 60]), i % 2 + ((i//2 % 8) << 8)
        state, pending, wait = rng.randrange(2), rng.choice([0, 0x101, 0x302]), rng.randrange(4)
        motion = [jitter(1 << 27), rng.choice([0, jitter(5000)]), rng.randrange(4097),
                  jitter(20000), jitter(20000), rng.randrange(500, 32000), rng.randrange(25000),
                  jitter(1500), -256, rng.randrange(4097), jitter(4000)]
        pose = [jitter(1000) for _ in range(3)]
        pose.extend([291*4096+jitter(850000), 286*4096+jitter(850000), rng.choice([0, 9000])])
        axes = []
        for _ in range(3):
            axes.extend([rng.choice([0, jitter(500)]), rng.randrange(4097), jitter(100000), 50000])
        angles = [jitter(1 << 27) for _ in range(3)]
        arm.mem_write(FIELD, bytes(788))
        arm.mem_write(FIELD, pack("<III", info, 0x0209EAE8, script))
        arm.mem_write(FIELD+44, pack("<H6xh6xHH2xH", wait, lifetime, state, flags, pending))
        arm.mem_write(FIELD+72, pack("<11i", *motion))
        arm.mem_write(FIELD+120, pack("<6i", *pose))
        arm.mem_write(FIELD+156, pack("<15i", *axes, *angles))
        arm.mem_write(FIELD+748, pack("<I", owner))
        for entry in (0xA03B0, 0x9FE5C, 0x9FCB0, 0x9FBA4, 0xA0440):
            call(0x02000000+entry, CTX)
        data = (c.c_int*37)(lifetime, flags, state, pending, wait, *motion, *pose, *axes, *angles)
        native.actorFrame(data, sine)
        expected = [read(arm, FIELD+52, "h"), read(arm, FIELD+60, "H")]
        expected.extend(read(arm, FIELD+j, "i") for j in (84, 88, 96, 112, 132, 136, 140, 316, 320, 324))
        expected.extend([read(arm, FIELD+68, "H"), read(arm, FIELD+44, "H"),
                         read(arm, FIELD+16), int(bool(read(arm, FIELD))), releases])
        expected.extend(read(arm, FIELD+j, "i") for j in (204, 164, 208, 180, 212, 196))
        assert data[:23] == expected, (i, data[:23], expected)
    for handle in handles:
        arm.hook_del(handle)
    print("Matched 2,048 actor lifetime, movement, attachment, script and release updates")
