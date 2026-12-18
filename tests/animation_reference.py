"""ARM9 model clip lookup and playback."""
import ctypes as c
from random import Random
from struct import pack

from scene_reference import CTX, FIELD, read


def compare_tracks(arm, call, native):
    rng = Random(0x198A4)
    # Assemble a linked list of disjoint playing, looping and paused tracks.
    count = 32
    for trial in range(128):
        data = []
        for i in range(count):
            length = rng.choice([0, 1, 20, 60, 65535])
            limit = length << 12
            speed = rng.choice([-4096, 0, 1, 4096, 7400])
            frame = rng.choice([0, 1, limit-1, limit-speed, limit+3000, -2048])
            marker = rng.choice([0, frame, limit//2, frame+speed])
            flags, events = rng.randrange(4), rng.randrange(256)
            data.extend([frame, length, marker, speed, flags, events])
            node = FIELD+128*i
            arm.mem_write(node, pack("<II", node+8, node+128 if i+1 < count else 0))
            arm.mem_write(node+16, pack("<IIIii", node+48, events, flags, marker, speed))
            arm.mem_write(node+48, pack("<i4xI", frame, node+80))
            arm.mem_write(node+84, pack("<H", length))
        arm.mem_write(CTX+36, pack("<I", FIELD))
        records = (c.c_int*len(data))(*data)
        for step in range(3):
            native.stepTracks(records, count)
            call(0x020198A4, CTX)
            for i in range(count):
                node = FIELD+128*i
                expected = (read(arm, node+48, "i"), read(arm, node+20))
                actual = records[6*i], records[6*i+5]
                assert actual == expected, (trial, i, step, data[6*i:6*i+6], actual, expected)
    print("Matched 12,288 clip time, loop, end and threshold transitions")
