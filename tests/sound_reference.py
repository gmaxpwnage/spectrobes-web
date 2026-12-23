"""037FF5AC to 038026D3, the sound driver of the second processor: the original reads the same songs and effects beside the native
one. After each tick all channels of the hardware have the same registers."""
import ctypes as c
from struct import pack, unpack, unpack_from

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

ARCHIVE, FAST, STOP, REGISTERS = 0x02000000, 0x037F8000, 0x02F00000, 0x04000400
PLAYERS, SEED = 0x03808FD4, 0x0380818C


class Driver:
    def __init__(self, rom, archive, volume, pitch):
        self.archive = archive
        self.arm = arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        arm.mem_map(ARCHIVE, 0x1000000)
        arm.mem_map(FAST, 0x18000)
        arm.mem_map(0x04000000, 0x1000)
        self.program = next(bytes(s.data) for s in rom.loadArm7().sections if s.ramAddress == FAST)
        arm.mem_write(FAST, self.program)
        arm.mem_write(ARCHIVE, archive)
        self.volume, self.pitch = volume, pitch
        arm.hook_add(UC_HOOK_CODE, self.volumes, begin=0x037FF46C, end=0x037FF46C)
        arm.hook_add(UC_HOOK_CODE, self.pitches, begin=0x037FF5A0, end=0x037FF5A0)
        arm.hook_add(UC_HOOK_CODE, lambda *_: self.leave(0), begin=0x037FF6AC, end=0x037FF6AC)
        self.reset()

    def reset(self):
        self.arm.mem_write(FAST, self.program.ljust(0x18000, b"\0"))
        self.arm.mem_write(REGISTERS, bytes(256))
        self.tables()
        for entry in 0x038006DC, 0x03802334:
            self.call(entry)

    def leave(self, value):
        self.arm.reg_write(UC_ARM_REG_R0, value)
        self.arm.reg_write(UC_ARM_REG_PC, self.arm.reg_read(UC_ARM_REG_LR))

    def volumes(self, *_):
        self.leave(self.volume[self.arm.reg_read(UC_ARM_REG_R0)])

    def pitches(self, *_):
        self.leave(self.pitch[self.arm.reg_read(UC_ARM_REG_R0)])

    def word(self, at):
        return unpack_from('<I', self.archive, at)[0]

    def entry(self, kind, number):
        info = self.word(24)
        return info + self.word(info + self.word(info + 8 + 4 * kind) + 4 + 4 * number)

    def file(self, number):
        return self.word(self.word(32) + 12 + 16 * number)

    def tables(self):
        # The first processor leaves the places of the waves in each bank.
        info = self.word(24)
        self.banks = []
        for number in range(self.word(info + self.word(info + 8 + 8))):
            entry = self.entry(2, number)
            file, _, *waves = unpack_from('<6H', self.archive, entry)
            at = self.file(file)
            self.banks.append(ARCHIVE + at)
            for i, wave in enumerate(waves):
                place = ARCHIVE + self.file(unpack_from('<H', self.archive, self.entry(3, wave))[0]) if wave != 0xFFFF else 0
                self.arm.mem_write(ARCHIVE + at + 0x18 + 8 * i, pack('<I', place))

    def call(self, entry, *values):
        for register, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), values):
            self.arm.reg_write(register, value & 0xFFFFFFFF)
        self.arm.reg_write(UC_ARM_REG_SP, 0x02EF0000)
        self.arm.reg_write(UC_ARM_REG_LR, STOP)
        self.arm.emu_start(entry, STOP)

    def tick(self, over):
        for i in range(16):
            if over >> i & 1:
                at = REGISTERS + 16 * i + 3
                self.arm.mem_write(at, bytes([self.arm.mem_read(at, 1)[0] & 127]))
        for entry, *values in (0x038004F0,), (0x03802294, 1), (0x038001D8, 1), (0x037FF354,):
            self.call(entry, *values)
        out = []
        for control, place, timer, loop, length in (unpack('<IIHHI', self.arm.mem_read(REGISTERS + 16 * i, 16)) for i in range(16)):
            out.append((control, timer, loop, length, place - ARCHIVE if place else 0))
        return out


def compare_sound(native, rom, only=None, longest=4000):
    archive = bytes(rom.getFileByName('Sound/sound_data.sdat'))
    program = next(bytes(s.data) for s in rom.loadArm7().sections if s.ramAddress == FAST)
    part = lambda at, size: program[at - FAST:at - FAST + size]
    volume, pitch = (c.c_uint8 * 724)(), (c.c_uint16 * 768)()
    registers, sound, where = (c.c_uint32 * 80)(), (c.c_float * 500)(), (c.c_uint32 * 5)()
    sounds = [(-1, i) for i in range(54)] + [(0, i) for i in range(211)]
    notes, driver = 0, None
    for which, number in sounds if only is None else [sounds[i] for i in only]:
        native.openSound(archive, len(archive), part(0x03807AD8, 36), part(0x03807AFC, 256), part(0x03807C10, 19), volume, pitch)
        driver = driver or Driver(rom, archive, volume, pitch)
        driver.reset()
        # An effect over a song shares its channels, and one song stops in the middle.
        for player, pair in enumerate([(which, number), (0, number % 211)] if which < 0 else [(which, number)]):
            bank = native.startSound(player, *pair, where)
            assert bank >= 0
            driver.call(0x03802140, player, ARCHIVE + where[0] + where[2], where[3], driver.banks[bank])
            driver.call(0x03802120, player)
            driver.arm.mem_write(PLAYERS + 36 * player + 4, bytes([where[4]]))
        last = None
        for tick in range(longest):
            if tick == 1500 and which < 0:
                native.fadeSound(0, -200)
                driver.arm.mem_write(PLAYERS + 6, pack('<h', -200))
            if tick == longest - 200:
                native.stopSound(0)
                driver.call(0x038020A8, 0)
            over = native.tickSound(registers, sound)
            theirs = driver.tick(over)
            for i, (control, timer, loop, length, place) in enumerate(theirs):
                mine = tuple(registers[5 * i:5 * i + 5])
                if not control >> 31 and not mine[0]:
                    continue
                kind = control >> 29
                if over >> i & 1 and not control >> 31:
                    continue
                shown = (control, timer, loop, length, place) if kind < 3 else (control, timer)
                assert mine[:len(shown)] == shown, (which, number, tick, i, [hex(v) for v in mine], [hex(v) for v in shown])
                notes += last is not None and place != last[i][4]
            last = theirs
            if tick % 200 == 199 and not any(native.soundPlays(i) for i in (0, 1)) and not any(v[0] >> 31 for v in theirs):
                break
        assert unpack('<I', driver.arm.mem_read(SEED, 4))[0]
    return notes
