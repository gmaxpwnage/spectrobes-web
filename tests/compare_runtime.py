"""Run camera and scene callbacks against the ASUE ARM9 code."""
import ctypes as c
from hashlib import sha1
from pathlib import Path
from random import Random
from struct import pack, unpack
import sys

from ndspy.rom import NintendoDSRom
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from camera_reference import install_camera, install_divider
from dialog_reference import compare_dialogs, compare_modals
from lifecycle_reference import compare_lifecycle, compare_teardown
from options_reference import compare_meter, compare_slider, replay_options
from grid_reference import compare_grids, compare_capture
from backup_reference import compare_backup
from movie_reference import compare_movies
from map_reference import compare_map
from message_reference import compare_messages, compare_wipe
from object_reference import compare_objects
from player_reference import compare_player, compare_meshes
from symbol_reference import compare_symbols, compare_rooms
from briefing_reference import compare_briefing
from scene_reference import compare_opening, compare_records, compare_tasks, compare_battles, compare_follow
from combat_reference import compare_combat, compare_battle_view
from animation_reference import compare_tracks
from resource_reference import compare_battle_models
from actor_reference import compare_actors
from encounter_reference import compare_encounter, compare_controllers, compare_leader_input, compare_effects
from script_reference import compare_children, compare_programs, compare_actor_programs, compare_launches, compare_aim, compare_roster, compare_techniques
from followup_reference import compare_followups, compare_initializers, compare_interruptions
from contact_reference import compare_contacts, compare_reactions, compare_impacts
from unit_reference import compare_motion, compare_unit_scripts
from ultimate_reference import compare_ultimate
from cast_reference import compare_cast
from field_reference import compare_field_replay
from lineup_reference import compare_lineups
from input_reference import compare_input
from command_reference import compare_commands
from action_reference import compare_actions, compare_turns, compare_collisions
from model_reference import compare_models
from title_reference import compare_prompt, compare_menu, compare_intro, compare_checks, compare_logos
from update_reference import compare_updates, compare_awakening
from voice_reference import compare_voice
from carousel_reference import compare_carousel
from name_reference import compare_keyboard, compare_filter, compare_entry
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)


def call(entry, *args, count=1000000):
    stop = 0x023F0000
    arm.reg_write(UC_ARM_REG_SP, 0x023FF000)
    arm.reg_write(UC_ARM_REG_LR, stop)
    for reg, arg in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), args):
        arm.reg_write(reg, arg)
    arm.emu_start(entry, stop, count=count)
    assert arm.reg_read(UC_ARM_REG_PC) == stop
    return arm.reg_read(UC_ARM_REG_R0)


def construction():
    rng = Random(19)
    source, view, projection = 0x02100000, 0x0208CFBC, 0x0208CF78
    native.constructCamera.restype = c.c_bool
    for i in range(256):
        pose = (0, 0, 4096, 0, 4096, 0, 0, 0, 0) if i < 2 else (
            rng.randrange(-32000, 32000), rng.randrange(-40000, 40000),
            rng.randrange(-95000, 95000), rng.randrange(-1024, 1024), 4096,
            rng.randrange(-1024, 1024), 256, -120, 41)
        vectors = pack("<9i", *pose)
        arm.mem_write(source, vectors)
        arm.mem_write(0x023FF000, pack("<I", view))
        call(0x0203C2F8, source, source + 12, source + 24, 0)
        if i % 2:
            params = (rng.randint(1000, 3000), 3547, rng.randint(3000, 8192),
                      rng.randint(1024, 8192), rng.randint(10000, 300000))
            constructor = 0x0203C78C
        else:
            params = (rng.randint(5000, 50000), -39731, -52428, rng.randint(5000, 60000),
                      rng.randint(-40960, 4096), rng.randint(10000, 300000))
            constructor = 0x0203C490
        params = (*params, (4096, 2048, 5120, 3500)[i // 64])
        args = (*params[4:], 0, projection)
        arm.mem_write(0x023FF000, pack(f"<{len(args)}i", *args))
        call(constructor, *params[:4])
        arm.mem_write(0x0208D06C, bytes(4))
        inverse = call(0x0202B3F4)
        output = (c.c_int * 48)()
        assert native.constructCamera(vectors, pack(f"<{len(params)}i", *params), i % 2, output)
        for address, start, length in [(view, 4, 12), (projection, 16, 16), (inverse, 32, 16)]:
            expected = unpack(f"<{length}i", arm.mem_read(address, length * 4))
            actual = tuple(output[start:start+length])
            assert expected == actual, (i, hex(address), expected, actual)
    print("Matched 256 view, projection and inverse matrices")


def cameras():
    rng = Random(4096)
    scratch = 0x02100000
    for i in range(1024):
        bounds = [(0, 0, 255, 191), (0, 0, 223, 191), (13, 27, 200, 155)][i % 3]
        view = [4096 if j in (0, 4, 8) else 0 for j in range(12)]
        projection = [4096 if j % 5 == 0 else 0 for j in range(16)]
        inverse = projection.copy()
        if i >= 8:
            # Independent matrices isolate each transform from inversion.
            for matrix in (view, projection, inverse):
                for j in range(len(matrix)):
                    matrix[j] += rng.randint(-512, 512)
        if i % 16 == 9:
            # Exercise the hardware divider at and behind the camera plane.
            projection[3::4] = [0, 0, 0, (0, -4096, 1, -1)[(i // 16) % 4]]
        matrices = install_camera(arm, bounds, view, projection, inverse)
        world = [rng.randint(-16384, 16384) for _ in range(3)]
        x, y = (rng.randint(-32, 288), rng.randint(-32, 224))
        if i < 8:
            x = bounds[2 if i & 1 else 0]
            y = 191 - bounds[3 if i & 2 else 1]
            world = [4096 if i & (1 << j) else -4096 for j in range(3)]
        arm.mem_write(scratch, pack("<3i", *world))
        visible = call(0x0202EC4C, scratch, scratch + 12, scratch + 16) == 0
        screen = unpack("<2i", arm.mem_read(scratch + 12, 8))
        inside = call(0x0202E9B4, x, y, scratch + 20, scratch + 32) == 0
        ray = unpack("<6i", arm.mem_read(scratch + 20, 24))
        expected = (*screen, visible, *ray, inside)
        output = (c.c_int * 10)()
        native.cameraTest(matrices,
                          (c.c_int * 5)(*world, x, y), output)
        assert tuple(output) == expected, (i, tuple(output), expected)
    print("Matched 1024 projections and 1024 pick rays")


def initialize_scene(entry, end, context, size):
    # Exercise the real null-context branch, parent step and task pushes.
    # Stand in for allocation and skip unrelated subsystem calls.
    parent = 0x020896B0
    call(0x02010E70, parent)
    call(0x02010C54, 5, entry, 0, 0)
    allocations = []

    def intercept(machine, pc, length, data):
        word = unpack("<I", machine.mem_read(pc, 4))[0]
        if word >> 24 != 0xEB:  # unconditional ARM BL
            return
        displacement = (word & 0xffffff) << 2
        if displacement & (1 << 25):
            displacement -= 1 << 26
        target = pc + 8 + displacement
        if target in (0x02010B5C, 0x02010ADC, 0x02010AAC, 0x02010B1C):
            return
        if target == 0x02007114:
            allocations.append(machine.reg_read(UC_ARM_REG_R1))
            machine.reg_write(UC_ARM_REG_R0, context)
        machine.reg_write(UC_ARM_REG_PC, pc + 4)

    hook = arm.hook_add(UC_HOOK_CODE, intercept, begin=entry, end=end)
    call(entry, 0)
    arm.hook_del(hook)
    assert allocations == [size], allocations
    assert arm.mem_read(parent + 8, 4) == pack("<I", context)
    assert call(0x02010B48) == 1


def transitions():
    stack = 0x0208928C
    context = 0x02100000
    levels = (0x02089C10 + 108, 0x02089C10 + 220)
    for scene, (entry, end, size, flag) in enumerate([
        (0x020958E8, 0x020959E0, 0x16C2C, 0x16C24),
        (0x020A231C, 0x020A2440, 0x35C0, 0x35B8),
    ]):
        for top, bottom in [(0, 0), (0x401F, 0x8007), (0xFFFF, 0x4000), (1, 2)]:
            initialize_scene(entry, end, context, size)
            for address, level in zip(levels, (top, bottom)):
                arm.mem_write(address, pack("<H", level))
            trace = (c.c_uint * 280)()
            native.transitionTest(scene, top, bottom, trace)
            for frame in range(70):
                if frame == 35:
                    call(0x02010A88)
                call(0x02010CA0, stack)
                actual = [unpack("<H", arm.mem_read(a, 2))[0] for a in levels]
                actual += [unpack("<I", arm.mem_read(a, 4))[0] for a in (context + flag, stack + 16)]
                assert actual == trace[frame*4:frame*4+4], (scene, frame, actual, trace[frame*4:frame*4+4])
    print("Matched 560 scene transition ticks")


def scene_routes():
    # In native Handler order. Stop at each selected handler's entry so
    # this checks dispatch independently of the scene's graphics and IO.
    targets = (0, 0x020958E8, 0x020963D8, 0x020961E8, 0x02096110, 0x02096054,
               0x02095F98, 0x02095EDC, 0x02095E00, 0x02095D24,
               0x020964B8, 0x020A231C, 0x020A2724, 0x020A2690, 0x020A1E84,
               0x020A1D24, 0x020A2510, 0x020A25D0, 0x020A27DC)
    observed = []

    def handler(machine, pc, length, data):
        observed.append((pc, machine.reg_read(UC_ARM_REG_R0)))
        machine.reg_write(UC_ARM_REG_PC, machine.reg_read(UC_ARM_REG_LR))

    hooks = [arm.hook_add(UC_HOOK_CODE, handler, begin=pc, end=pc) for pc in set(targets[1:])]
    stack, context = 0x020896B0, 0x02100000
    dispatchers = [(0x020958A8, 10), (0x020A1CE4, 4), (0x020A1CA4, 2), (0x020A1C64, 2)]
    for scene, (dispatcher, count) in enumerate(dispatchers):
        for step in [*range(count), 0x7fffffff]:
            for loaded in (False, True):
                observed.clear()
                arm.mem_write(0x02084548, pack("<4I", 0, 1, 2, 5 if loaded else 3))
                call(0x02010E70, stack)
                call(0x02010C54, 5, dispatcher, context, 0)
                if step == 0x7fffffff:
                    call(0x02010BC0, context + 0x100)
                    assert arm.mem_read(stack + 16, 4) == pack("<I", 1)
                else:
                    call(0x02010B30, step)
                    call(0x02010AF0)
                target = targets[native.sceneTest(scene, step, loaded)]
                expected = [(target, context)] if target else []
                assert observed == expected, (scene, step, loaded, observed, expected)
    for hook in hooks:
        arm.hook_del(hook)
    print("Matched 44 scene dispatch and shutdown cases")


def title_hits():
    rng = Random(614)
    stack = 0x023FF000
    view = [4096 if i in (0,4,8) else 0 for i in range(12)]
    projection = [4096 if i % 5 == 0 else 0 for i in range(16)]
    hits = 0
    for i in range(640):
        matrix = projection.copy()
        if i % 3:
            matrix[11] = rng.randrange(-1500,1500)
        matrices = install_camera(arm, (0,0,255,191), view, matrix, projection)
        center = [rng.randrange(-5500,5500) for _ in range(3)]
        extent = [3150,3150,16] if i % 4 else [rng.randrange(-3000,3000) for _ in range(3)]
        points = []
        for point in (center, [a+b for a,b in zip(center,extent)]):
            arm.mem_write(0x02100000, pack("<3i", *point))
            call(0x0202EC4C, 0x02100000, 0x02100010, 0x02100014)
            points.append(unpack("<2i", arm.mem_read(0x02100010, 8)))
        (x,y),(u,v) = points
        w,h = abs(u-x), abs(v-y)
        pen = [(x-w,y), (x+w,y), (x,y-h), (x,y+h), (x+w-1,y+h-1),
               (x-w-1,y), (x,y), (rng.randrange(256),rng.randrange(192))][i%8]
        args = [*center,*extent,*pen]
        arm.mem_write(stack, pack("<4i", *args[4:]))
        result = call(0x02098814, *args[:4])
        assert native.titleHitTest(matrices, pack("<8i", *args)) == result, (i, args, points)
        hits += result
    assert 0 < hits < 640
    print("Matched 640 projected title hit tests")


data = Path(sys.argv[1]).read_bytes()
if sha1(data).hexdigest() != "114121829efdb64d4cc8cb178f0af1a32cdfe30a":
    sys.exit("Expected Spectrobes USA (ASUE)")
rom = NintendoDSRom(data)
native = c.CDLL(str(Path(sys.argv[2]).resolve()))
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
install_divider(arm)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[5]):
    arm.mem_write(image.ramAddress, bytes(image.data))
construction()
cameras()
transitions()
scene_routes()
compare_updates(arm, call, native)
compare_awakening(arm, call, native)
compare_voice(arm, call, native)
compare_carousel(arm, call, native)
compare_keyboard(arm, call, native)
compare_filter(arm, call, native)
compare_entry(arm, call, native)

# The title scene replaces the lab at the same overlay address.
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[6]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
title_hits()
compare_prompt(arm, call, native)
compare_menu(arm, call, native)
compare_intro(arm, call, native)
compare_checks(arm, call, native)
compare_logos(arm, call, native)
compare_dialogs(arm, call, native)
compare_modals(arm, call, native)
compare_lifecycle(arm, call, native)
compare_teardown(arm, call, native)
compare_meter(arm, call, native)
compare_slider(arm, call, native)
replay_options(arm, call, native)
compare_grids(arm, call, native)
compare_capture(arm, call, native)
compare_backup(arm, call, native)
compare_models(arm, call, native)

# Opening, demo and in-game movies share the map overlay.
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[1]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_movies(arm, call, native, rom)
compare_map(arm, call, native)
compare_tasks(arm, call, native)
compare_follow(arm, call, native)
compare_player(arm, call, native)
compare_meshes(arm, call, native, rom)
compare_symbols(arm, call, native)
compare_rooms(arm, call, native, rom)
compare_messages(arm, call, native, rom)
compare_wipe(arm, call, native)
compare_objects(arm, call, native)
compare_briefing(arm, call, native)

# Overlay 4 replaces the map for combat.
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[4]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_battles(arm, call, native)
compare_combat(arm, call, native)
compare_actions(arm, call, native)
compare_battle_view(arm, call, native)
compare_turns(arm, call, native)
compare_collisions(arm, call, native)
compare_records(arm, call, native)
compare_opening(arm, call, native)
compare_motion(arm, call, native)
compare_unit_scripts(arm, call, native)
compare_contacts(arm, call, native)
compare_actors(arm, call, native)
compare_reactions(arm, call, native)
# Earlier scene fixtures used part of the overlay data as scratch space.
battle_image = rom.loadArm9Overlays()[4]
arm.mem_write(battle_image.ramAddress, bytes(battle_image.data))
compare_programs(arm, call, native)
compare_actor_programs(arm, call, native)
compare_impacts(arm, call, native)
compare_launches(arm, call, native)
compare_aim(arm, call, native)
compare_roster(arm, call, native)
compare_techniques(arm, call, native)
compare_children(arm, call, native)
compare_interruptions(arm, call, native)
compare_initializers(arm, call, native)
compare_followups(arm, call, native)
compare_battle_models(arm, call, native, rom)
compare_encounter(arm, call, native, rom)
compare_controllers(arm, call, native)
compare_leader_input(arm, call, native)
compare_effects(arm, call, native)
compare_commands(arm, call, native)
compare_input(arm, call, native)
compare_lineups(arm, call, native, rom)
compare_field_replay(arm, call, native, rom)
compare_tracks(arm, call, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[9]):
    arm.mem_write(image.ramAddress, bytes(image.data))
compare_ultimate(arm, call, native, image.data, rom)
compare_cast(arm, call, native, bytes(image.data), rom)
