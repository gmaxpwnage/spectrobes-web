"""Compare contact predicates, child effects, sound order and status changes."""
import ctypes as c
from random import Random
from struct import pack

from unicorn.arm_const import UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP
from scene_reference import FIELD, SAVE, hooks, read
from script_reference import BASE, CTX, actor_definitions


def compare_followups(arm, call, native):
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    definitions = list(actor_definitions(image))
    predicates = {read(arm, a+8) for a, _ in definitions}
    actions = {read(arm, a+16) for a, _ in definitions}
    actions = sorted(tag for tag in actions if read(arm, tag) != 0xE12FFF1E)
    assert len(predicates) == 4 and len(actions) == 165
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    random = Random(0xA1BD8)
    actor, definition = FIELD+8192, FIELD+9216
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX, pack("<II36xI", 1, actor, CTX+128))
    arm.mem_write(CTX+128, pack("<II", 6, FIELD))
    arm.mem_write(definition+98, pack("<H", 71))
    arm.mem_write(definition+116, pack("<i", 7654))

    def service(pc, first, second):
        if pc == 0x2752C:
            events[0] = 10*events[0]+1
            events[1] = arm.reg_read(UC_ARM_REG_R2)
        elif pc == 0xACF7C:
            events[0] = 10*events[0]+2
            events[2] = arm.reg_read(UC_ARM_REG_R3)
        elif pc == 0x9F8B0:
            events[0] = 10*events[0]+3
            events[3] = second
            assert arm.reg_read(UC_ARM_REG_R2) == unit
        elif pc == 0xA0558:
            sp = arm.reg_read(UC_ARM_REG_SP)
            events[0] = 10*events[0]+4
            events[4:] = [read(arm, sp+16), second, c.c_int(arm.reg_read(UC_ARM_REG_R2)).value,
                          c.c_int(arm.reg_read(UC_ARM_REG_R3)).value, read(arm, sp, "i"),
                          read(arm, sp+4, "i"), (read(arm, sp+8)-FIELD)//1132]

    handles = hooks(arm, [0x2752C, 0xACF7C, 0x9F8B0, 0xA0558], service)
    for i in range(48):
        index, caster = i % 6, i//6 % 6
        unit, owner = FIELD+1132*index, FIELD+1132*caster
        flags, action = (64 if i%7 == 0 else 16), [0, 8, 10, 7, 1][i%5]
        timers = [i%2, 19 if i%8 == 1 else 0, 47 if i%8 == 2 else 0]
        yaw, direction, angle = [random.randint(-0xFFFFFFF, 0xFFFFFFF) for _ in range(3)]
        encounter, mode = 32 + (i//3 % 2), i//6 % 3
        team_flags = 16 if i%5 == 4 else 0
        count = -1 if i%3 == 0 else 0
        arm.mem_write(SAVE+0x10A8, pack("<2H6xH", 0, mode, encounter))
        arm.mem_write(SAVE+2448+888*(caster//3)+786, pack("<H", team_flags))
        arm.mem_write(FIELD, bytes(6*1132))
        arm.mem_write(owner+280, pack("<i", yaw))
        arm.mem_write(unit+100, pack("<HBBH", 567, index, index%3, index//3))
        arm.mem_write(unit+110, pack("<H8xH4x3h", flags, action, *timers))
        for offset, value in [(144, 879), (148, -456), (192, 3072), (208, 123456), (212, 234567),
                              (216, 34789), (256, 222), (280, 789), (284, 111)]:
            arm.mem_write(unit+offset, pack("<i", value))
        arm.mem_write(actor, bytes(788))
        for offset, value in [(0, definition), (72, direction), (84, 234), (88, 567), (132, 112233),
                              (136, 223344), (140, 8300), (204, angle), (244, 1234), (248, 5678),
                              (748, owner), (756, unit), (764, count)]:
            arm.mem_write(actor+offset, pack("<i", value))
        arm.mem_write(actor+48, pack("<HH10xH", caster//3, 123, i & 4))
        for tag in predicates:
            assert call(tag, CTX, actor, unit) == native.predicate(tag, caster, index, timers[0]), hex(tag)
        original = bytes(arm.mem_read(unit, 1132))
        initial = bytes(arm.mem_read(actor, 788))
        for tag in actions:
            events = [0]*10+[-1]
            arm.mem_write(unit, original)
            arm.mem_write(actor, initial)
            call(tag, CTX, actor, unit)
            result = (c.c_int*29)(index, flags, action, *timers, yaw, caster, i & 4, direction, angle,
                                  encounter, mode, team_flags, count)
            assert native.contactAction(tag, atan, sine, result), hex(tag)
            expected = [read(arm, actor+j, "i") for j in (84, 88, 140, 244)]
            expected.extend([read(arm, actor+46, "B") >> 1, read(arm, actor+50, "H"),
                             read(arm, actor+248, "i"), read(arm, actor+764, "i")])
            expected.extend(read(arm, unit+j, "h") for j in (100, 118, 126, 128, 130))
            expected.extend(read(arm, unit+j, "i") for j in (144, 148, 280, 284, 256))
            expected.extend(events)
            assert result[:] == expected, (i, hex(tag), [(j, a, b) for j, (a, b)
                                           in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {48*len(predicates)} contact checks and {48*len(actions):,} post-contact updates")


def compare_initializers(arm, call, native):
    random = Random(0xA0840)
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    tags = [read(arm, a) for a, _ in actor_definitions(image)]
    assert len(tags) == 394
    atan = bytes(arm.mem_read(0x02075D80, 512))
    sine = bytes(arm.mem_read(0x02075F84, 4096))
    scales = bytes(arm.mem_read(0x020C9A9C, 128))
    actor, owner, target = FIELD, FIELD+1024, FIELD+2156
    camera = CTX+512
    arm.mem_write(0x02089AF4, pack("<I", SAVE))
    arm.mem_write(CTX+16, pack("<I", camera))
    arm.mem_write(owner, bytes(2264))
    arm.mem_write(owner+196, pack("<6i", 22, 44, 33, 100000, 200000, 4096))
    arm.mem_write(target+8, pack("<I", 1))
    arm.mem_write(target+208, pack("<ii", 23888, 456001))

    def service(pc, first, second):
        if pc == 0x2752C:
            events[0] = arm.reg_read(UC_ARM_REG_R2)
        elif pc == 0x2751C:
            events[0] = -second
        else:
            events[1:] = [second, read(arm, arm.reg_read(UC_ARM_REG_SP)+4, "i")]

    handles = hooks(arm, [0x2752C, 0x2751C, 0x9F4D0], service)
    for i in range(16):
        radius = random.randint(1, 31)*4096
        hp, argument, flags = i%2, i%4, (i & 2)*8
        pitch, yaw = [random.randrange(-32768, 32768) for _ in range(2)]
        direction = random.randrange(-0x10000000, 0x10000000)
        arm.mem_write(camera+54, pack("<hh", pitch, yaw))
        arm.mem_write(owner+180, pack("<i", radius))
        arm.mem_write(owner+1116, pack("<H", i))
        arm.mem_write(target+100, pack("<H", hp))
        arm.mem_write(SAVE+2448+786, pack("<H", flags))
        arm.mem_write(actor, bytes(788))
        arm.mem_write(actor+20, pack("<I4xi", target, 45678))
        arm.mem_write(actor+56, pack("<H4xH", 1, 2))
        arm.mem_write(actor+72, pack("<i", direction))
        arm.mem_write(actor+120, pack("<6i", 21, 23, 22, 113355, 224466, 7890))
        arm.mem_write(actor+248, pack("<i", 555))
        arm.mem_write(actor+748, pack("<I12xI16xI", owner, 35, argument))
        initial = bytes(arm.mem_read(actor, 788))
        for tag in tags:
            events = [0, 0, 0]
            arm.mem_write(actor, initial)
            call(tag, CTX, actor)
            result = (c.c_int*24)(tag, radius, hp, pitch, yaw, direction, argument, flags, i)
            assert native.setupActor(image, len(image), atan, sine, scales, result), hex(tag)
            expected = [read(arm, actor+j, "i") for j in (72, 112, 120, 124, 128, 132, 136, 140,
                                                          204, 208, 220, 224, 228, 244, 248, 764)]
            expected.extend(read(arm, actor+j, "h") for j in (52, 54, 56, 62, 232))
            expected.extend(events)
            assert result[:] == expected, (i, hex(tag), [(j, a, b) for j, (a, b)
                                           in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {16*len(tags):,} initializers across {len(tags)} actor definitions")


def compare_interruptions(arm, call, native):
    from script_reference import unit_definitions
    image = bytes(arm.mem_read(BASE, CTX-BASE))
    tags = [read(arm, a+104) for a, _ in unit_definitions(image)]
    unit, actor = FIELD, FIELD+8192
    arm.mem_write(0x02089AF4, pack("<I", SAVE))

    def service(pc, first, second):
        if pc == 0x2751C:
            events[0] = second
        else:
            events[1 if not events[1] else 2] = second

    handles = hooks(arm, [0x2751C, 0x9F8B0], service)
    for i in range(48):
        side, phase = i%2, i%3
        flags, shown, linked = 17 + (i//2 % 2)*64, i//4 % 2, i//8 % 2
        combo, opponent = (0x101 if i//16 else 0x202), 2*(i//8 % 2)
        arm.mem_write(SAVE+0x10E0, pack("<H", combo))
        arm.mem_write(SAVE+2448+(1-side)*888+786, pack("<H", opponent))
        arm.mem_write(unit, bytes(1132))
        arm.mem_write(unit+104, pack("<H2xHH", side, 7, flags))
        arm.mem_write(unit+1128, pack("<B2xB", shown, phase))
        arm.mem_write(unit+816, pack("<I", actor if linked else 0))
        offsets = (216, 172, 204, 284, 264, 272, 288, 144, 148)
        for value, offset in enumerate(offsets, 51):
            arm.mem_write(unit+offset, pack("<i", value))
        initial = bytes(arm.mem_read(unit, 1132))
        for tag in tags:
            arm.mem_write(unit, initial)
            arm.mem_write(actor+46, bytes(1))
            arm.mem_write(SAVE+2448+side*888+868, pack("<H", 60))
            events = [0, 0, 0]
            call(tag, CTX, unit, actor)
            result = (c.c_int*19)(tag, flags, phase, shown, linked, combo, opponent)
            assert native.unitContact(image, len(image), result), hex(tag)
            expected = [read(arm, unit+j, "H") for j in (108, 110)]
            expected.extend(read(arm, unit+j, "i") for j in (*offsets, 140))
            expected.extend([read(arm, SAVE+2448+side*888+868, "H"), read(arm, unit+1128, "B"),
                             bool(read(arm, unit+816)), read(arm, actor+46, "B") >> 1, *events])
            assert result[:] == expected, (i, hex(tag), [(j, a, b) for j, (a, b)
                                           in enumerate(zip(result, expected)) if a != b])
    for handle in handles:
        arm.hook_del(handle)
    print(f"Matched {len(tags)*48:,} unit contact interruptions")
