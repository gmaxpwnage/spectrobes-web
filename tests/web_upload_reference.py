"""Overlay 11: the codes and the body that Seq_WiFi sends to the publisher's web site."""
import ctypes as c
from random import Random
from struct import pack, unpack

from unicorn import UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R2, UC_ARM_REG_R4, UC_ARM_REG_SP

SAVE_POINTER, SAVE = 0x02089AF4, 0x02180000
ADDRESS, CONSOLE_CODE, WEB_CODE, SHIFT = 0x02041AB4, 0x020A72E0, 0x020A7440, 0x020A75DC
PART, RANK = 0x020238C8, 0x02013A68
# 020A6190 to 020A62B4 of 020A60A0 fills the header with r4 at the scene's fields.
HEADER, HEADER_END, FIELDS = 0x020A6190, 0x020A62B4, 0x020F713C
SPECTROBES, ITEMS, BODY = 0x020A6514, 0x020A6614, 0x020A7634
ALLOCATE, HALT, BODY_SIZE = 0x0201FBD0, 0x02041C90, 0x020F8088
REPLY, FIELD, STATE, ERROR, CODE = 0x020A6A18, 0x020B581C, 0x020F8084, 0x020F8090, 0x020F8060
STATUS = 0x02191000
HEAP = 0x02300000
SPECIES = [0, 0, 1, 25, 69, 70, 99, 100, 101, 102, 125, 147, 201, 222, 223, 224, 225, 300, 301, 330, 65535]


def compare_web_upload(arm, call, native):
    rng = Random(0x20A7634)
    kept = bytes(arm.mem_read(SAVE_POINTER, 4))
    address = [bytes(6)]
    heap = [HEAP]

    def hook(uc, pc, size, user):
        if pc == ADDRESS:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R0), address[0])
        elif pc == ALLOCATE:
            uc.reg_write(UC_ARM_REG_R0, heap[0])
            heap[0] += 0x1000
        elif pc == FIELD:
            uc.mem_write(uc.reg_read(UC_ARM_REG_R2), pack('<I', STATUS))
        elif pc == HALT:
            raise AssertionError("halt at %08X" % uc.reg_read(UC_ARM_REG_LR))
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, hook, begin=at, end=at) for at in (ADDRESS, ALLOCATE, HALT, FIELD)]
    arm.ctl_flush_tb()

    codes, out = c.create_string_buffer(25), c.create_string_buffer(25)
    patterns = [bytes(6), b'\xff' * 6, b'\x80' + bytes(5), b'\x7f' + b'\xff' * 5]
    for case in range(3000):
        address[0] = patterns[case] if case < len(patterns) else bytes(rng.randrange(256) for _ in range(6))
        call(CONSOLE_CODE, 0x02190000)
        call(WEB_CODE, 0x02190010)
        expected = bytes(arm.mem_read(0x02190000, 10)) + bytes(arm.mem_read(0x02190010, 15))
        native.webUploadCodes(address[0], codes)
        assert codes.raw == expected, (address[0].hex(), codes.raw, expected)
    for value in range(256):
        assert native.webUploadShift(value) == call(SHIFT, value) & 0xFF, value
    parts = 0
    for species in range(0, 1 << 16, 1):
        if species > 400 and species % 97:
            continue
        for part in range(4):
            assert native.webUploadPart(species, part) == call(PART, species, part) & 0xFFFF, (species, part)
            parts += 1
    word = lambda at: unpack('<I', arm.mem_read(at, 4))[0]
    reply = (c.c_int * 3)()
    replies = 0
    for status in [None, b'', b'2', b'200', b'3', b'400', b'5', b'503', b'6', b'600', b'7', b'1'] + [
            bytes([b]) for b in range(1, 256)]:
        for error in (0, 0, -1, 1, -20101, rng.randrange(-(1 << 31), 1 << 31)):
            arm.mem_write(STATUS, (status or b'') + b'\0')
            arm.mem_write(CODE, pack('<I', 0xFFFF))
            arm.mem_write(ERROR, pack('<I', 0x5A5A))
            call(REPLY, error & 0xFFFFFFFF, 0 if status is None else 0x02192000)
            native.webUploadReply(error, status, reply)
            expected = [word(STATE), c.c_int32(word(ERROR)).value, word(CODE) & 0xFFFF]
            if expected[0] != 2:
                assert expected[1] == 0, expected
            if expected[0] != 3:
                expected[2] = 0
            assert list(reply) == expected, (status, error, list(reply), expected)
            replies += 1
    arm.mem_write(SAVE_POINTER, pack('<I', SAVE))
    for experience in list(range(0, 65536, 7)) + [1499, 1500, 4999, 5000, 49999, 50000, 65534, 65535]:
        arm.mem_write(SAVE + 0x10EE, pack('<H', experience))
        assert native.webUploadRank(experience) == call(RANK), experience

    body = (c.c_uint8 * 0x2000)()
    sizes, most = set(), 0
    for case in range(1500):
        save = bytearray(rng.randrange(256) for _ in range(0x1C00)) if case % 5 == 0 else bytearray(0x1C00)
        save[0x12E4:0x12E8] = pack('<I', rng.choice((0, 999999, rng.randrange(1 << 32))))
        save[0x10EE:0x10F0] = pack('<H', rng.choice((0, 1499, 1500, 30000, 65535, rng.randrange(1 << 16))))
        for i in range(35):
            save[0x1554 + i] = rng.choice((0, 0, 0, 1, rng.randrange(256)))
        save[0x154C:0x1554] = pack('<Q', rng.choice((0, (1 << 64) - 1, rng.getrandbits(64))))
        for i in range(6):
            choices = (0, 0, rng.randrange(1, 65), rng.randrange(47, 82), rng.randrange(256))
            save[0x1574 + i] = rng.choice(choices)
        for i in range(7):
            save[0x1B7D + i] = rng.randrange(256)
            save[0x1B84 + 4 * i:0x1B88 + 4 * i] = pack('<I', rng.getrandbits(32))
        for place in range(7):
            at = 0x1124 + 64 * place
            record = bytearray(rng.randrange(256) for _ in range(64))
            record[0:2] = pack('<H', rng.choice(SPECIES + [rng.randrange(1 << 16)]))
            save[at:at + 64] = record
        arm.mem_write(SAVE, bytes(save))
        arm.mem_write(FIELDS + 0xF74, bytes(0x48))
        arm.reg_write(UC_ARM_REG_SP, 0x023FF000)
        arm.reg_write(UC_ARM_REG_R4, FIELDS)
        arm.emu_start(HEADER, HEADER_END, count=200000)
        assert arm.reg_read(UC_ARM_REG_PC) == HEADER_END
        heap[0] = HEAP
        call(SPECTROBES)
        call(ITEMS)
        pointer = call(BODY)
        size = unpack('<I', arm.mem_read(BODY_SIZE, 4))[0]
        expected = bytes(arm.mem_read(pointer, size))
        length = native.webUploadBody(bytes(save), len(save), body, len(body))
        assert length == size and bytes(body[:length]) == expected, (case, length, size, [
            (i, a, b) for i, (a, b) in enumerate(zip(bytes(body[:length]), expected)) if a != b][:6])
        sizes.add(size)
        most = max(most, (size - 66 - 210) // 4)
    for handle in hooks:
        arm.hook_del(handle)
    arm.mem_write(SAVE_POINTER, kept)
    arm.ctl_flush_tb()
    print(f"Matched 3,000 console and web codes, 256 shifted letters, {parts:,} part numbers, the rank, "
          f"{replies:,} replies and "
          f"1,500 upload bodies of {len(sizes)} sizes, up to {most} items")


def compare_web_form(rom, native):
    """Run the full form builder with synthetic saves and intercept every transport call."""
    from screen_harness import Screen
    s = Screen(rom, 11)
    rng = Random(0x020A60A0)
    s.write(SAVE_POINTER, pack('<I', SAVE))
    request = 0x02250000
    data = bytearray()
    out = (c.c_uint8*2048)()

    def allocate(heap, size):
        nonlocal cursor
        result = cursor
        cursor += 0x1000
        return result

    def string(at):
        return s.read(at, 64).split(b'\0', 1)[0] + b'\0'

    def text(handle, name, value):
        assert handle == request
        data.extend(string(name) + string(value))

    def binary(handle, name, source, size):
        assert handle == request and size == s.word(BODY_SIZE)
        data.extend(string(name) + s.read(source, size))

    def complete(handle):
        assert handle == request and not s.word(STATE)
        events.append('submit')

    def create(url, method, buffer, size):
        assert size == 2048 and s.stack() == REPLY
        events.append('create')
        return request

    def finish(task):
        assert task == 0x02210000
        events.append('advance')

    nothing = lambda: 0
    s.install({
        ADDRESS: lambda to: s.write(to, address), ALLOCATE: allocate,
        0x020B0050: lambda to: s.write(to, pack('<I', error)),
        0x02006CDC: nothing, 0x020B42C0: nothing, 0x020B51BC: create, 0x020B43DC: nothing,
        0x020B44E8: text, 0x020B43F8: binary, 0x020B5024: complete, 0x02011B44: finish,
    })
    for case in range(256):
        cursor, events = HEAP, []
        error = case % 8 == 0
        save = rng.randbytes(0x1C00) if case % 3 else bytes(0x1C00)
        address = rng.randbytes(6)
        data.clear()
        s.write(SAVE, save)
        s.write(FIELDS, bytes(0x1900))
        s.write(0x020F8064, pack('<I', FIELDS))
        s.write(STATE, pack('<I', 3))
        result = s.call(0x020A60A0, 0x02210000, FIELDS-0xA8)
        if error:
            assert result == 1 and s.word(FIELDS+20) == 1 and s.read(FIELDS+28, 1) == b'\x02'
            assert not events and not data
            continue
        assert events == ['create', 'submit', 'advance'] and s.word(FIELDS+44) == 1
        n = native.webUploadForm(save, address, out, len(out))
        assert n == len(data) and bytes(out[:n]) == data, (case, n, len(data), data[:150], bytes(out[:150]))
    print('Matched 224 complete offline upload forms and 32 early connection errors')
