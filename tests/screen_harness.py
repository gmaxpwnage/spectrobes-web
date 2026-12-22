"""Runs the sprite, tile and window callbacks of a screen in the original code and natively.

The memory of the emulator is shared with the native side, which runs first and reads the tables of the overlay from
it. Both write into buffers of their own; allocation, the text library, transfers and sounds are recorded.
"""
import ctypes as c
from collections import Counter
from struct import pack, unpack, unpack_from

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, UC_PROT_ALL, Uc
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

from camera_reference import install_divider

BASE, SIZE, HEAP = 0x02000000, 0x400000, 0x020844F4
BUFFERS, BUFFER_SIZE = 0x02320000, 0x8000
ITEMS = 0x02270000
ITEM, STATE, STOP, STACK = 0x02300000, 0x02211BA4, 0x023F0000, 0x023FF000
ARGUMENTS = UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3


class Screen:
    def __init__(self, rom, overlay, state=STATE):
        self.state, self.limits = state, (256, 256)
        self.ram = (c.c_uint8 * SIZE)()
        self.arm = arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        arm.mem_map_ptr(BASE, SIZE, UC_PROT_ALL, self.ram)
        for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[overlay]):
            arm.mem_write(image.ramAddress, bytes(image.data))
        install_divider(arm)
        self.events, self.sizes, self.counts = [], {}, Counter()
        self.next, self.placing = BUFFERS, False
        log = self.events.extend
        block = lambda a, b, tag: log((1, self.sizes[b], tag))
        self.stubs = {
            0x02007020: self.allocate, 0x02007114: self.allocate, 0x02006E08: block,
            0x02006E20: lambda a, b: self.sizes[b],
            0x02042598: lambda a, b, n: self.clear(a, b, n), 0x02042520: lambda a, b, n: self.clear(a, b, n),
            0x02042538: lambda a, b, n: log((3, a, b, n)) or self.write(b, self.read(a, n)),
            0x020215E4: lambda a: log((4, a)), 0x020215D0: lambda a, b: log((5, a, b)),
            0x02040290: lambda: log((6,)),
            0x020420C4: lambda a, b, d, n: self.check(a == 3) or log((7, b, d, n)),
            0x02006424: lambda a, to, b, n: self.check(a == 7) or log((8, b, to, n)),
            0x02020E98: lambda *a: self.text(10, *a), 0x02020E08: lambda *a: self.text(11, *a),
            0x02023674: lambda a, item, b: self.check((a, b) == (0, 1)) or ITEMS + 256 * item,
            0x0202752C: lambda bank, a, sound: self.check(a == 0) or log((16, bank, sound)),
            0x020275C8: lambda bank, sound: log((16, bank, sound)),
        }

    def check(self, value):
        assert value

    def read(self, address, count):
        return bytes(memoryview(self.ram)[address - BASE:address - BASE + count])

    def write(self, address, data):
        self.ram[address - BASE:address - BASE + len(data)] = data

    def half(self, address):
        return unpack('<H', self.read(address, 2))[0]

    def word(self, address):
        return unpack('<I', self.read(address, 4))[0]

    def allocate(self, heap, size):
        assert heap == HEAP
        at, self.next = self.next, self.next + (size + 31 & ~31)
        assert self.next <= BUFFERS + BUFFER_SIZE
        self.sizes[at] = size
        return at

    def clear(self, value, address, size):
        assert value == 0 and size == self.sizes.get(address), (value, hex(address), size)
        self.write(address, bytes(size))

    def text(self, kind, buffer, source, mode, columns):
        """The text library's place, and the text put in for a placeholder at the time of a message."""
        rows, x, y, wide, high = unpack('<5I', self.read(self.arm.reg_read(UC_ARM_REG_SP), 20))
        assert (wide, high) == self.limits
        inserted = self.word(0x0208A7B8)
        if inserted:
            self.write(0x0208A7B8, bytes(4))
            if inserted >= STACK - 0x1000:
                digits = []
                while not digits or digits[-1] != 0xFFFF:
                    digits.append(self.half(inserted + 2 * len(digits)))
                self.events.extend((13, *digits))
            else:
                self.check(inserted - ITEMS < 1 << 20)
                self.events.extend((12, (inserted - ITEMS) // 256, (inserted - ITEMS) % 256))
        if source >= STACK - 0x1000:  # an empty text on the stack
            text = self.read(source, 32)
            assert text[:text.index(b'\xff\xff')].count(0) == text.index(b'\xff\xff')
            source = 0
        self.events.extend((kind, buffer, source, mode, columns, rows, x, y))

    def install(self, stubs=()):
        """Adds the stubs of one screen, each called with as many arguments as it takes."""
        self.stubs.update(stubs)

        def hook(uc, pc, size, user):
            if self.placing:
                return  # `placements` answers for the library
            stub, count = self.calls[pc]
            values = [uc.reg_read(r) for r in ARGUMENTS[:count]]
            result = stub(*values)
            uc.reg_write(UC_ARM_REG_R0, result or 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        self.calls = {}
        for address, stub in self.stubs.items():
            code = getattr(stub, '__func__', stub).__code__
            bound = code.co_argcount - hasattr(stub, '__func__')
            self.calls[address] = stub, 4 if code.co_flags & 4 else bound
            self.arm.hook_add(UC_HOOK_CODE, hook, begin=address, end=address)

    def stack(self, index=0):
        return self.word(self.arm.reg_read(UC_ARM_REG_SP) + 4 * index)

    def call(self, entry, *args, count=400000):
        arm = self.arm
        arm.reg_write(UC_ARM_REG_SP, STACK)
        arm.reg_write(UC_ARM_REG_LR, STOP)
        for register, value in zip(ARGUMENTS, args):
            arm.reg_write(register, value & 0xFFFFFFFF)
        arm.emu_start(entry, STOP, count=count)
        assert arm.reg_read(UC_ARM_REG_PC) == STOP, (hex(entry), hex(arm.reg_read(UC_ARM_REG_PC)))
        return arm.reg_read(UC_ARM_REG_R0)

    def compare(self, native, kind, callback, item, state, name, spans=()):
        """`native(kind, callback, item, state, ram, buffers, out)` and the original, on the memory as it is now.
        `spans` are further parts of memory that both may change, given to the native side after `out`."""
        self.write(BUFFERS, b'\xff' * 0x400)
        self.events.clear()
        self.sizes.clear()
        self.next = BUFFERS
        mine_item = (c.c_uint8 * len(item)).from_buffer_copy(item)
        mine_state = (c.c_uint8 * len(state)).from_buffer_copy(state)
        mine_spans = [(c.c_uint8 * n).from_buffer_copy(self.read(a, n)) for a, n in spans]
        buffers, out = (c.c_uint8 * BUFFER_SIZE)(*b'\xff' * 0x400), (c.c_uint32 * 512)()
        self.write(ITEM, item)
        self.write(self.state, state)
        # A buffer from an earlier setup, which every record's pointer names.
        count = native(kind, c.c_uint32(callback), mine_item, mine_state, self.ram, buffers, out, *mine_spans)
        assert count >= 0, (name, hex(callback))
        self.call(callback, 0, ITEM)
        used = self.next - BUFFERS or 0x400
        pairs = [('item', bytes(mine_item), self.read(ITEM, len(item))),
                 ('state', bytes(mine_state), self.read(self.state, len(state))),
                 ('buffers', bytes(memoryview(buffers)[:used]), self.read(BUFFERS, used)),
                 ('events', [int(v) for v in out[:count]], [v & 0xFFFFFFFF for v in self.events])]
        pairs += [(hex(a), bytes(m), self.read(a, n)) for m, (a, n) in zip(mine_spans, spans)]
        for what, mine, theirs in pairs:
            if mine != theirs:
                different = [(hex(i), hex(a), hex(b)) for i, (a, b) in enumerate(zip(mine, theirs)) if a != b][:10]
                raise AssertionError((name, hex(callback), what, different, len(mine), len(theirs),
                                      [hex(v) for v in out[:count]], [hex(v & 0xFFFFFFFF) for v in self.events]))
        self.counts['callbacks'] += 1
        self.counts['texts'] += 10 in self.events or 11 in self.events
        self.counts['sounds'] += 16 in self.events
        self.counts['changed'] += self.read(ITEM, len(item)) != bytes(item)
        self.counts[callback] += self.read(ITEM, len(item)) != bytes(item)
        return pairs[0][2], pairs[1][2]

    def compare_placements(self, native, which, entry, work, index, lists, initial=0):
        """`native(which, out)` lists the records of a routine that does not depend on the state."""
        self.write(self.state + index, pack('<I', initial))
        placed = self.placements(entry, work, index, dict(zip((0x0201CFF4, 0x0201BF34, 0x0201C868, 0x0201D068), (*lists, lists[0]))))
        kinds = {0x0201CFF4: 0, 0x0201D068: 0, 0x0201BF34: 1, 0x0201C868: 2}
        theirs = [(kinds[p[0]], *p[1:]) for p in placed]
        out = (c.c_int * 4096)()
        count = native(which, out)
        mine = [tuple(v & 0xFFFFFFFF if j in (1, 4, 5, 6) else v for j, v in enumerate(out[7 * i:7 * i + 7]))
                for i in range(count)]
        assert mine == theirs, (hex(entry), [p for p in zip(mine, theirs) if p[0] != p[1]][:4], count, len(theirs))
        return count

    def placements(self, entry, work, index, lists):
        """The records a placement routine asks for as (list, layer or screen, x, y, template, placing, data)."""
        state = self.state
        signed = lambda v: v - (1 << 32) if v >> 31 else v
        placed = []

        def add(uc, pc, size, user):
            a, b, d, e = (uc.reg_read(r) for r in ARGUMENTS)
            template, data = self.stack(0), self.stack(1)
            assert a == work + lists[pc], hex(a)
            if pc == 0x0201D068:  # a sprite without data
                data = 0
            elif 0 <= data - state < 0x4000:
                data -= state
            assert data < 0x4000, hex(data)  # an offset, or a small number in its place
            placing = self.word(state + index) if pc != 0x0201D068 else 0
            if 0 <= placing - state < 0x4000:  # it follows a value
                placing -= state
            placed.append((pc, b, signed(d), signed(e), template, placing, data))
            uc.reg_write(UC_ARM_REG_R0, ITEM)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        def skip(uc, pc, size, user):  # the rest of the resident library
            if pc not in lists:
                uc.reg_write(UC_ARM_REG_R0, 0)
                uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

        hooks = [self.arm.hook_add(UC_HOOK_CODE, add, begin=a, end=a) for a in lists]
        hooks.append(self.arm.hook_add(UC_HOOK_CODE, skip, begin=BASE, end=0x020957DC))
        self.arm.ctl_flush_tb()
        self.placing = True
        try:
            self.call(entry, work)
        finally:
            self.placing = False
            for hook in hooks:
                self.arm.hook_del(hook)
            self.arm.ctl_flush_tb()
        return placed
