"""02001CC8 to 01FFE893, the films: the original library reads each film from memory beside the native decoder. Every picture, its
colors on the screen and every sample of the sound are the same."""
import ctypes as c
from struct import unpack

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc
from unicorn.arm_const import UC_ARM_REG_C1_C0_2, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP

FILMS = 'Apl_Kan/AviDemoMn_25.vx', 'Apl_Kan/AviInGameMn_25.vx', 'Apl_Kan/AviOpeningMn_25.vx'
FAST, MAIN, DATA, STOP = 0x01FF8000, 0x02000000, 0x027E0000, 0x02300000
FILM, HEAP, SHOWN, SOUND = 0x03000000, 0x02400000, 0x02310000, 0x02340000


class Library:
    def __init__(self, sections):
        self.arm = arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        for at, size in ((FAST, 0x8000), (MAIN, 0x800000), (FILM, 0x400000), (0x04000000, 0x1000)):
            arm.mem_map(at, size)
        for at, data in sections.items():
            arm.mem_write(at, data)
        self.heap = HEAP
        arm.hook_add(UC_HOOK_CODE, self.allocate, begin=0x02021EB4, end=0x02021EB4)
        arm.hook_add(UC_HOOK_CODE, self.release, begin=0x02021E9C, end=0x02021E9C)

    def leave(self, value=0):
        self.arm.reg_write(UC_ARM_REG_R0, value)
        self.arm.reg_write(UC_ARM_REG_PC, self.arm.reg_read(UC_ARM_REG_LR))

    def allocate(self, *_):
        at, self.heap = self.heap, self.heap + (self.arm.reg_read(UC_ARM_REG_R0) + 63 & ~31)
        assert self.heap < DATA
        self.leave(at)

    def release(self, *_):
        self.leave()

    def call(self, entry, *values):
        for register, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), values):
            self.arm.reg_write(register, value)
        self.arm.reg_write(UC_ARM_REG_SP, 0x027F0000)
        self.arm.reg_write(UC_ARM_REG_LR, STOP)
        self.arm.emu_start(entry, STOP)
        return self.arm.reg_read(UC_ARM_REG_R0)

    def word(self, at):
        return unpack('<I', self.arm.mem_read(at, 4))[0]

    def open(self, film):
        self.arm.mem_write(FILM, film)
        self.heap = HEAP
        self.film = self.call(0x020014DC, FILM, len(film), 4, 0)
        assert self.film


def compare_movie_decoder(native, rom, films=FILMS):
    sections = {s.ramAddress: bytes(s.data) for s in rom.loadArm9().sections}
    library = Library(sections)
    luma, colors, shown = (c.c_uint8 * 49152)(), (c.c_uint8 * 24576)(), (c.c_uint8 * 98304)()
    samples = (c.c_int16 * 8192)()
    for name in films:
        film = bytes(rom.getFileByName(name))
        library.open(film)
        frames = native.openFilm(film, len(film), sections[DATA][:0xA00], sections[MAIN][0x6C6D4:0x6C6D4 + 192], sections[FAST][0x5160:0x5180])
        assert frames == library.word(library.film + 8)
        heard = 0
        for frame in range(frames):
            assert library.call(0x020012F4, library.film) == 1, frame
            index = library.word(library.film + 0x124)
            assert library.call(0x020012C4, library.film) == 1, frame
            count = native.nextFilmPicture(luma, colors, shown, samples)
            assert count >= 0, (name, frame)
            for which, mine, size in ((0xB8, luma, 49152), (0xBC, colors, 24576)):
                theirs = bytes(library.arm.mem_read(library.word(library.word(library.film + which) + 4 * index), size))
                if theirs != bytes(mine):
                    wrong = [i for i in range(size) if theirs[i] != mine[i]]
                    raise AssertionError((name, frame, hex(which), len(wrong), [(i % 256, i // 256, mine[i], theirs[i]) for i in wrong[:8]]))
            blocks = library.call(0x02001240, library.film)
            assert blocks * 128 == count, (name, frame, blocks, count)
            for block in range(blocks):
                assert library.call(0x02001210, library.film, SOUND)
                theirs, mine = unpack('<128h', library.arm.mem_read(SOUND, 256)), tuple(samples[block * 128:block * 128 + 128])
                assert theirs == mine, (name, frame, block, mine[:10], theirs[:10])
                heard = max(heard, max(map(abs, mine)))
            assert library.call(0x02001294, library.film, SHOWN, 256) == 1, frame
            assert bytes(library.arm.mem_read(SHOWN, 98304)) == bytes(shown), (name, frame, 'colors')
        assert library.call(0x020012F4, library.film) == 0
        print(f'  {name}: {frames} pictures match, loudest sample {heard}', flush=True)
