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
from backup_scene_reference import compare_backup_scene
from movie_reference import compare_movies
from movie_decoder_reference import compare_movie_decoder
from sound_reference import compare_sound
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
from ultimate_view_reference import compare_director, compare_ultimate_view
from joint_reference import compare_joints
from render_reference import compare_render
from texture_reference import compare_textures
from awakening_models_reference import compare_awakening_models, compare_awakening_stage
from awakening_screen_reference import compare_awakening_screens
from boss_reference import compare_boss, compare_rolling_floor
from collection_reference import compare_awakened_records, compare_collection
from list_reference import compare_lists
from scene_camera_reference import (compare_moving_cameras, compare_page_scroll, compare_scene_cameras,
                                    compare_viewer_camera)
from incubator_reference import compare_incubator, compare_mineral_tray
from result_reference import compare_battle_results
from walker_reference import compare_walkers
from shop_reference import compare_money_counter, compare_shops
from ring_menu_reference import compare_custom_parts, compare_ring_menus
from team_selection_reference import compare_team_selection
from course_score_reference import compare_course_scores
from picture_book_reference import compare_picture_book
from communication_menu_reference import compare_communication_menu
from host_list_reference import compare_host_list
from guest_room_reference import compare_guest_room
from host_room_reference import compare_host_room
from rules_room_reference import compare_rules_room
from duel_setup_reference import compare_duel_setup
from tournament_bracket_reference import compare_tournament_bracket
from tournament_link_reference import compare_tournament_link
from tournament_organiser_reference import compare_tournament_organiser
from tournament_return_reference import compare_tournament_return
from script_stack_reference import compare_script_stack
from wifi_scene_reference import compare_wifi_scene
from wifi_progress_reference import compare_wifi_progress
from wifi_lists_reference import compare_wifi_lists
from wifi_gifts_reference import compare_wifi_gifts
from wifi_session_reference import compare_wifi_session
from wifi_system_reference import compare_wifi_films, compare_wifi_system
from status_display_reference import compare_status_display, compare_status_layout
from gear_reference import compare_battle_gear
from controls_reference import compare_battle_control_layout, compare_battle_controls
from opening_reference import compare_battle_opening
from effect_updates_reference import compare_effect_updates
from species_reference import compare_species_updates
from battle_parts_reference import compare_battle_parts
from tournament_spectator_reference import compare_tournament_spectator
from tournament_intermission_reference import compare_intermission, replay_intermission
from tournament_standings_reference import compare_standings
from trade_menu_reference import compare_trade_menu
from trade_list_reference import compare_trade_list
from trade_offers_reference import compare_trade_offers, compare_trade_exchange
from trade_scene_reference import compare_trade_scene
from picture_viewer_reference import compare_picture_viewer
from wireless_error_reference import compare_font_viewer, compare_wireless_error
from course_team_reference import compare_course_team
from team_list_reference import compare_team_list
from page_sprites_reference import compare_page_sprites
from result_sprites_reference import compare_result_sprites
from book_pictures_reference import compare_book_pictures
from mineral_pictures_reference import compare_mineral_pictures
from moving_pictures_reference import compare_moving_pictures
from panel_pictures_reference import compare_panel_pictures
from dialogue_box_reference import compare_dialogue_box
from partner_reference import compare_partner
from scenery_reference import compare_scenery
from weather_reference import compare_weather
from new_game_reference import compare_new_game, compare_power_on
from card_pictures_reference import compare_card_pictures
from mobile_pictures_reference import compare_mobile_pictures
from cube_pictures_reference import compare_cube_pictures
from lab_menu_pictures_reference import compare_lab_menu_pictures
from fossil_pictures_reference import compare_fossil_pictures
from name_pictures_reference import compare_name_pictures
from cleaning_pictures_reference import compare_cleaning_pictures
from cleaning_effects_reference import compare_cleaning_effects
from alignment_pictures_reference import compare_alignment_pictures
from room_pictures_reference import compare_room_pictures
from partner_panel_reference import compare_partner_panel
from ring_pictures_reference import compare_ring_pictures
from shop_rooms_reference import compare_shop_rooms
from item_pictures_reference import compare_item_list, compare_item_pictures
from spectrobe_list_pictures_reference import compare_spectrobe_list_pictures, compare_spectrobe_list_sprites
from equipment_pictures_reference import compare_equipment_pictures, compare_equipment_sprites
from tournament_pictures_reference import compare_tournament_pictures, compare_tournament_screens
from trade_list_pictures_reference import compare_trade_list_pictures
from credits_pictures_reference import compare_credits_backdrop, compare_credits_names
from incubator_details_reference import compare_incubator_details
from save_file_reference import compare_save_file, compare_save_blocks
from field_sprites_reference import compare_field_sprites
from text_window_reference import compare_text_window
from storage_order_reference import compare_storage_order
from billboards_reference import compare_billboards
from touch_input_reference import compare_touch_input
from planet_bodies_reference import compare_planet_bodies
from model_scene_reference import compare_model_scene
from book_scene_reference import compare_book_scene
from logo_scene_reference import compare_logo_scene
from backup_screen_reference import compare_backup_screen
from battle_scene_reference import compare_battle_scene, compare_interrupted_battle
from briefing_scene_reference import compare_briefing_scene
from chamber_scene_reference import compare_chamber_scene
from chambers_scene_reference import compare_chambers_scene
from evolution_scene_reference import compare_evolution_scene
from lights_scene_reference import compare_lights_scene
from minerals_scene_reference import compare_minerals_scene
from mobile_scene_reference import compare_mobile_scene
from status_scene_reference import compare_status_scene
from items_scene_reference import compare_gear_scene, compare_items_scene
from squad_scene_reference import compare_squad_scene
from stock_scene_reference import compare_stock_scene
from rename_scene_reference import compare_rename_scene
from viewer_scene_reference import compare_viewer_scene
from shop_scene_reference import compare_shop_scene
from cube_scene_reference import compare_cube_scene
from card_reader_reference import compare_card_reader_scene
from ultimate_scene_reference import compare_ultimate_scene
from moving_scene_reference import compare_moving_scene
from parts_scene_reference import compare_parts_scene
from result_scene_reference import compare_result_scene
from course_scene_reference import compare_course_scene
from puzzle_scene_reference import compare_puzzle_scene
from credits_scene_reference import compare_credits_scene
from slides_scene_reference import compare_slides_scene
from left_sounds_test import check_left_sounds
from excavation_scene_reference import compare_excavation
from lab_scene_reference import compare_lab_scene
from awakening_scene_reference import compare_awakening_scene
from team_scene_reference import compare_team_scene
from map_scene_reference import (check_steady_walks, compare_field, compare_held_walks, compare_more_field_walks, compare_field_battles, compare_field_events, compare_field_flight, compare_field_random_numbers, compare_field_rooms,
                                 compare_field_search, compare_more_field_rooms)
from planet_scene_reference import compare_planet_scene
from title_scene_reference import compare_title_scene
from trade_pictures_reference import compare_trade_pictures, compare_trade_sprites
from duel_result_reference import compare_duel_prize, compare_duel_result, compare_duel_result_link
from trade_menu_pictures_reference import compare_trade_menu_pictures, compare_nearby_rows
from link_scroll_pictures_reference import compare_link_scroll_pictures
from wireless_menu_models_reference import compare_wireless_menu_models
from menu_pictures_reference import compare_menu_pictures
from save_summary_reference import compare_save_summary
from game_search_reference import compare_game_search
from buried_reference import compare_buried
from arrival_reference import compare_arrival
from text_sparks_reference import compare_text_sparks
from shop_pictures_reference import compare_shop_pictures
from score_sprites_reference import compare_score_sprites
from roster_sprites_reference import compare_roster_sprites, compare_status_placements
from status_reference import compare_status, compare_status_windows
from font_reference import compare_font
from font_pack_reference import compare_font_pack
from transfer_reference import compare_transfers
from tile_reference import compare_tiles
from display_reference import compare_display
from sprite_list_reference import compare_sprite_list, compare_sprite_add, compare_sprite_draw, compare_windows
from team_display_reference import compare_team_display, compare_viewer_loader
from web_upload_reference import compare_web_upload, compare_web_form
from wifi_connection_reference import compare_wifi_connection
from wifi_transfer_reference import compare_wifi_transfer
from wifi_directory_reference import compare_wifi_directory
from planet_screen_reference import compare_planet_screen
from planet_text_reference import compare_planet_text
from material_fields_reference import compare_material_fields
from map_shade_reference import compare_map_shade
from model_viewer_reference import compare_model_lineup, compare_model_viewer
from planet_selection_reference import compare_planet_selection
from item_screen_reference import compare_item_screen
from spectrobe_list_reference import compare_spectrobe_list
from equipment_screen_reference import compare_equipment_screen
from moving_reference import compare_moving
from room_reference import compare_room
from evolution_reference import compare_evolution
from cube_list_reference import compare_cube_list
from language_screen_reference import compare_language_screen
from launcher_reference import compare_launcher, compare_launcher_display, compare_launcher_icons, compare_launcher_sequence
from launcher_resources_reference import compare_launcher_resources
from story_reference import compare_alignment_puzzle, compare_fossil_slides, compare_rotations
from card_scene_reference import compare_card_scene
from staff_reference import compare_staff_roll
from credits_flight_reference import compare_credits_flight, compare_credits_particles, compare_credits_swing, \
    compare_credits_nod, compare_credits_bob_and_path, compare_credits_speed, \
    compare_credits_steer, compare_credits_scenes, compare_credits_camera, \
    compare_credits_follow, compare_credits_setups, compare_credits_opening, compare_credits_draw
from credits_models_reference import compare_credits_models, compare_credits_callbacks, compare_credits_frames
from card_reference import compare_card_prizes, compare_card_reader
from mobile_status_reference import compare_mobile_status
from lab_menu_reference import compare_lab_menu, compare_mobile_menu
from search_reference import compare_search
from tool_reference import compare_finds, compare_gauges, compare_slabs, compare_tools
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
compare_gauges(arm, call, native)
compare_tools(arm, call, native)
compare_slabs(arm, call, native)
compare_finds(arm, call, native)
compare_awakening_models(arm, call, native)
compare_awakening_stage(arm, call, native)
compare_awakening_screens(arm, call, native)
compare_collection(arm, call, native)
compare_awakened_records(arm, call, native, rom)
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
compare_page_scroll(arm, call, native)
compare_moving_cameras(arm, call, native)
compare_lists(arm, call, native)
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
compare_lab_menu(arm, call, native)
compare_mobile_menu(arm, call, native)
compare_mobile_status(arm, call, native)
compare_cube_list(arm, call, native)
compare_language_screen(arm, call, native)
compare_card_reader(arm, call, native)
compare_card_prizes(arm, call, native)
compare_card_scene(arm, call, native)
compare_staff_roll(arm, call, native, rom)
compare_credits_flight(arm, call, native)
compare_credits_particles(arm, call, native)
compare_credits_swing(arm, call, native)
compare_credits_nod(arm, call, native)
compare_credits_bob_and_path(arm, call, native)
compare_credits_speed(arm, call, native)
compare_credits_steer(arm, call, native)
compare_credits_scenes(arm, call, native)
compare_credits_camera(arm, call, native)
compare_credits_follow(arm, call, native)
compare_credits_setups(arm, call, native)
compare_credits_opening(arm, call, native)
compare_credits_draw(arm, call, native)
compare_credits_models(arm, call, native)
compare_credits_callbacks(arm, call, native)
compare_credits_frames(arm, call, native)
compare_backup_scene(arm, call, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[0]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_fossil_slides(arm, call, native)
compare_rotations(arm, call, native)
compare_alignment_puzzle(arm, call, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[10]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_launcher(arm, call, native)
compare_launcher_display(rom, native)
compare_launcher_icons(rom, native)
compare_launcher_sequence(rom, native)
compare_launcher_resources(rom, native)

# Opening, demo and in-game movies share the map overlay.
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[1]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_movies(arm, call, native, rom)
compare_movie_decoder(native, rom)
compare_sound(native, rom, only=range(0, 11))
compare_sound(native, rom, only=range(11, 22))
compare_sound(native, rom, only=range(22, 33))
compare_sound(native, rom, only=range(33, 44))
compare_sound(native, rom, only=range(44, 54))
compare_sound(native, rom, only=range(54, 160))
compare_sound(native, rom, only=range(160, 265))
compare_map(arm, call, native)
compare_search(arm, call, native)
compare_boss(arm, call, native)
compare_rolling_floor(arm, call, native)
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
compare_map_shade(arm, call, native)
compare_planet_selection(arm, call, native)
compare_planet_screen(arm, call, native)
compare_planet_text(arm, call, native)
compare_font_pack(arm, call, native, rom)
compare_material_fields(arm, call, native)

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
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[8]):
    arm.mem_write(image.ramAddress, bytes(image.data))
compare_viewer_camera(arm, call, native)
install_divider(arm)
compare_battle_results(arm, call, native, rom)
compare_team_selection(arm, call, native, rom)
compare_roster_sprites(arm, call, native)
compare_course_scores(arm, call, native)
compare_model_viewer(arm, call, native)
compare_model_lineup(arm, call, native)
compare_team_display(arm, call, native, 8)
compare_viewer_loader(arm, call, native)
compare_result_sprites(rom, native)
compare_score_sprites(rom, native)
compare_shop_pictures(rom, native)
compare_book_pictures(rom, native)
compare_dialogue_box(rom, native)
compare_partner(rom, native)
compare_scenery(rom, native)
compare_weather(rom, native)
compare_new_game(rom, native)
compare_power_on(rom, native)
compare_card_pictures(rom, native)
compare_mobile_pictures(rom, native)
compare_cube_pictures(rom, native)
compare_lab_menu_pictures(rom, native)
compare_fossil_pictures(rom, native)
compare_name_pictures(rom, native)
compare_cleaning_pictures(rom, native)
compare_cleaning_effects(rom, native)
compare_alignment_pictures(rom, native)
compare_room_pictures(rom, native)
compare_partner_panel(rom, native)
compare_ring_pictures(rom, native)
compare_shop_rooms(rom, native)
compare_item_pictures(rom, native)
compare_spectrobe_list_sprites(rom, native)
compare_spectrobe_list_pictures(rom, native)
compare_equipment_sprites(rom, native)
compare_equipment_pictures(rom, native)
compare_tournament_screens(rom, native)
compare_tournament_pictures(rom, native)
compare_trade_sprites(rom, native)
compare_trade_pictures(rom, native)
compare_book_scene(rom, native)
compare_logo_scene(rom, native)
compare_title_scene(rom, native, part=slice(0, 2))
compare_title_scene(rom, native, part=slice(2, 4))
compare_title_scene(rom, native, part=slice(4, 6))
compare_title_scene(rom, native, part=slice(6, 8))
compare_title_scene(rom, native, part=slice(8, 10))
compare_title_scene(rom, native, part=slice(10, 12))
compare_backup_screen(rom, native)
compare_field(rom, native)
compare_field_rooms(rom, native)
compare_more_field_rooms(rom, native)
compare_field_events(rom, native)
compare_more_field_walks(rom, native, part=slice(0, 2))
compare_more_field_walks(rom, native, part=slice(2, 4))
compare_more_field_walks(rom, native, part=slice(4, 6))
compare_more_field_walks(rom, native, part=slice(6, 8))
compare_held_walks(rom, native, part=slice(0, 3))
compare_held_walks(rom, native, part=slice(3, 5))
check_steady_walks(rom, native)
compare_excavation(rom, native, part=slice(0, 4))
compare_excavation(rom, native, part=slice(4, 8))
compare_excavation(rom, native, part=slice(8, 11))
compare_excavation(rom, native, part=slice(11, 12))
compare_excavation(rom, native, part=slice(12, 13))
compare_excavation(rom, native, part=slice(13, 14))
compare_excavation(rom, native, part=slice(14, 15))
compare_excavation(rom, native, part=slice(15, 16))
compare_lab_scene(rom, native, part=slice(0, 4))
compare_lab_scene(rom, native, part=slice(4, 8))
compare_lab_scene(rom, native, part=slice(8, 13))
compare_battle_scene(rom, native, part=slice(0, 1))
compare_battle_scene(rom, native, part=slice(1, 2))
compare_battle_scene(rom, native, part=slice(2, 3))
compare_battle_scene(rom, native, part=slice(3, 4))
compare_battle_scene(rom, native, part=slice(4, 5))
compare_battle_scene(rom, native, part=slice(5, 6))
compare_battle_scene(rom, native, part=slice(6, 7))
compare_battle_scene(rom, native, part=slice(7, 8))
compare_battle_scene(rom, native, part=slice(8, 9))
compare_battle_scene(rom, native, part=slice(9, 10))
compare_battle_scene(rom, native, part=slice(10, 11))
compare_battle_scene(rom, native, part=slice(11, 12))
compare_interrupted_battle(rom, native, part=slice(0, 1))
compare_interrupted_battle(rom, native, part=slice(1, 2))
compare_ultimate_scene(rom, native, slice(0, 4))
compare_ultimate_scene(rom, native, slice(4, 8))
compare_ultimate_scene(rom, native, slice(8, 12))
compare_ultimate_scene(rom, native, slice(12, 16))
compare_ultimate_scene(rom, native, slice(16, 19))
compare_briefing_scene(rom, native)
compare_chambers_scene(rom, native, part=slice(0, 3))
compare_chambers_scene(rom, native, part=slice(3, 5))
compare_chamber_scene(rom, native, part=slice(0, 1))
compare_chamber_scene(rom, native, part=slice(1, 2))
compare_chamber_scene(rom, native, part=slice(2, 3))
compare_chamber_scene(rom, native, part=slice(3, 4))
compare_chamber_scene(rom, native, part=slice(4, 5))
compare_chamber_scene(rom, native, part=slice(5, 6))
compare_chamber_scene(rom, native, part=slice(6, 7))
compare_chamber_scene(rom, native, part=slice(7, 8))
compare_chamber_scene(rom, native, part=slice(8, 9))
compare_minerals_scene(rom, native, part=slice(0, 1))
compare_minerals_scene(rom, native, part=slice(1, 2))
compare_minerals_scene(rom, native, part=slice(2, 3))
compare_minerals_scene(rom, native, part=slice(3, 4))
compare_minerals_scene(rom, native, part=slice(4, 5))
compare_moving_scene(rom, native, part=slice(0, 1))
compare_moving_scene(rom, native, part=slice(1, 2))
compare_moving_scene(rom, native, part=slice(2, 3))
compare_moving_scene(rom, native, part=slice(3, 4))
compare_moving_scene(rom, native, part=slice(4, 5))
compare_evolution_scene(rom, native, part=slice(0, 1))
compare_evolution_scene(rom, native, part=slice(1, 2))
compare_evolution_scene(rom, native, part=slice(2, 3))
compare_evolution_scene(rom, native, part=slice(3, 4))
compare_evolution_scene(rom, native, part=slice(4, 5))
compare_parts_scene(rom, native, part=slice(0, 1))
compare_parts_scene(rom, native, part=slice(1, 2))
compare_parts_scene(rom, native, part=slice(2, 3))
compare_parts_scene(rom, native, part=slice(3, 4))
compare_lights_scene(rom, native, part=slice(0, 1))
compare_lights_scene(rom, native, part=slice(1, 2))
compare_lights_scene(rom, native, part=slice(2, 3))
compare_mobile_scene(rom, native, part=slice(0, 2))
compare_mobile_scene(rom, native, part=slice(2, 4))
compare_mobile_scene(rom, native, part=slice(4, 6))
compare_status_scene(rom, native, part=slice(0, 3))
compare_status_scene(rom, native, part=slice(3, 6))
compare_items_scene(rom, native, part=slice(0, 3))
compare_items_scene(rom, native, part=slice(3, 6))
compare_gear_scene(rom, native, part=slice(0, 2))
compare_gear_scene(rom, native, part=slice(2, 4))
compare_squad_scene(rom, native, part=slice(0, 2))
compare_squad_scene(rom, native, part=slice(2, 4))
compare_stock_scene(rom, native, part=slice(0, 3))
compare_stock_scene(rom, native, part=slice(3, 7))
compare_rename_scene(rom, native, part=slice(0, 2))
compare_rename_scene(rom, native, part=slice(2, 4))
compare_viewer_scene(rom, native, part=slice(0, 2))
compare_viewer_scene(rom, native, part=slice(2, 4))
compare_viewer_scene(rom, native, part=slice(4, 6))
compare_viewer_scene(rom, native, part=slice(6, 8))
compare_shop_scene(rom, native, part=slice(0, 2))
compare_shop_scene(rom, native, part=slice(2, 4))
compare_shop_scene(rom, native, part=slice(4, 6))
compare_shop_scene(rom, native, part=slice(6, 8))
compare_cube_scene(rom, native, part=slice(0, 1))
compare_cube_scene(rom, native, part=slice(1, 2))
compare_cube_scene(rom, native, part=slice(2, 3))
compare_card_reader_scene(rom, native, part=slice(0, 2))
compare_card_reader_scene(rom, native, part=slice(2, 4))
compare_card_reader_scene(rom, native, part=slice(4, 6))
compare_card_reader_scene(rom, native, part=slice(6, 8))
compare_card_reader_scene(rom, native, part=slice(8, 10))
compare_result_scene(rom, native, part=slice(0, 3))
compare_result_scene(rom, native, part=slice(3, 6))
compare_course_scene(rom, native, part=slice(0, 1))
compare_course_scene(rom, native, part=slice(1, 2))
compare_course_scene(rom, native, part=slice(2, 3))
compare_course_scene(rom, native, part=slice(3, 4))
compare_course_scene(rom, native, part=slice(4, 5))
compare_course_scene(rom, native, part=slice(5, 6))
compare_puzzle_scene(rom, native, part=slice(0, 1))
compare_puzzle_scene(rom, native, part=slice(1, 2))
compare_puzzle_scene(rom, native, part=slice(2, 4))
compare_slides_scene(rom, native)
check_left_sounds(rom, native)
compare_credits_scene(rom, native)
compare_awakening_scene(rom, native, part=slice(0, 2))
compare_awakening_scene(rom, native, part=slice(2, 3))
compare_awakening_scene(rom, native, part=slice(3, 4))
compare_awakening_scene(rom, native, part=slice(4, 5))
compare_awakening_scene(rom, native, part=slice(5, 6))
compare_awakening_scene(rom, native, part=slice(6, 10))
compare_awakening_scene(rom, native, part=slice(10, 11))
compare_team_scene(rom, native)
compare_field_random_numbers(rom, native)
compare_field_search(rom, native, part=slice(0, 7))
compare_field_search(rom, native, part=slice(7, 14))
compare_field_search(rom, native, part=slice(14, 21))
compare_field_search(rom, native, part=slice(21, 25))
compare_field_search(rom, native, part=slice(25, 28))
compare_field_battles(rom, native, part=slice(0, 3))
compare_field_battles(rom, native, part=slice(3, 6))
compare_field_battles(rom, native, part=slice(6, 9))
compare_field_flight(rom, native)
compare_planet_scene(rom, native, part=slice(0, 3))
compare_planet_scene(rom, native, part=slice(3, 4))
compare_planet_scene(rom, native, part=slice(4, 5))
compare_planet_scene(rom, native, part=slice(5, 6))
compare_planet_scene(rom, native, part=slice(6, 8))
compare_planet_scene(rom, native, part=slice(8, 9))
compare_model_scene(rom, native)
compare_planet_bodies(rom, native)
compare_touch_input(rom, native)
compare_billboards(rom, native)
compare_storage_order(rom, native)
compare_text_window(rom, native)
compare_field_sprites(rom, native)
compare_save_file(rom, native)
compare_save_blocks(rom, native)
compare_incubator_details(rom, native)
compare_credits_backdrop(rom, native)
compare_credits_names(rom, native)
compare_trade_list_pictures(rom, native)
compare_duel_result(rom, native)
compare_duel_prize(rom, native)
compare_duel_result_link(rom, native)
compare_tournament_return(rom, native)
compare_script_stack(rom, native)
compare_wifi_scene(rom, native)
compare_wifi_progress(rom, native)
compare_wifi_lists(rom, native)
compare_wifi_gifts(rom, native)
compare_wifi_session(rom, native)
compare_wifi_system(rom, native)
compare_wifi_films(rom, native)
compare_status_layout(rom, native)
compare_status_display(rom, native)
compare_battle_gear(rom, native)
compare_battle_control_layout(rom, native)
compare_battle_controls(rom, native)
compare_battle_opening(rom, native)
compare_effect_updates(rom, native)
compare_species_updates(rom, native)
compare_battle_parts(rom, native)
compare_trade_menu_pictures(rom, native)
compare_nearby_rows(rom, native)
compare_link_scroll_pictures(rom, native)
compare_wireless_menu_models(rom, native)
compare_item_list(rom, native)
compare_menu_pictures(rom, native)
compare_save_summary(rom, native)
compare_game_search(rom, native)
compare_buried(rom, native)
compare_arrival(rom, native)
compare_text_sparks(rom, native)
compare_mineral_pictures(rom, native)
compare_moving_pictures(rom, native)
compare_panel_pictures(rom, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[2]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_incubator(arm, call, native, rom)
compare_moving(arm, call, native, rom)
compare_room(arm, call, native)
compare_evolution(arm, call, native)
compare_mineral_tray(arm, call, native)
compare_walkers(arm, call, native)
compare_ring_menus(arm, call, native)
compare_custom_parts(arm, call, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[3]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_shops(arm, call, native, rom)
compare_money_counter(arm, call, native)
compare_picture_book(arm, call, native, rom)
compare_picture_viewer(arm, call, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[7]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_item_screen(arm, call, native, rom)
compare_spectrobe_list(arm, call, native, rom)
compare_equipment_screen(arm, call, native, rom)
compare_communication_menu(arm, call, native)
compare_host_list(arm, call, native)
compare_guest_room(arm, call, native)
compare_host_room(arm, call, native)
compare_rules_room(arm, call, native)
compare_duel_setup(arm, call, native)
compare_tournament_bracket(arm, call, native)
compare_tournament_link(arm, call, native)
compare_tournament_organiser(arm, call, native)
compare_tournament_spectator(arm, call, native)
compare_intermission(arm, call, native)
replay_intermission(arm, call, native)
compare_standings(arm, call, native, rom)
compare_trade_menu(arm, call, native)
compare_trade_list(arm, call, native, rom)
compare_trade_offers(arm, call, native)
compare_trade_exchange(arm, call, native, rom)
compare_trade_scene(arm, call, native, rom)
compare_wireless_error(arm, call, native)
compare_font_viewer(arm, call, native)
compare_course_team(arm, call, native)
compare_team_display(arm, call, native)
compare_team_list(arm, call, native)
compare_page_sprites(arm, call, native)
compare_status_placements(arm, call, native)
compare_status(arm, call, native)
compare_status_windows(arm, call, native)
compare_font(arm, call, native)
compare_sprite_list(arm, call, native)
compare_sprite_add(arm, call, native)
compare_sprite_draw(arm, call, native)
compare_windows(arm, call, native)
compare_transfers(arm, call, native)
compare_tiles(arm, call, native)
compare_display(rom, native)

arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[9]):
    arm.mem_write(image.ramAddress, bytes(image.data))
compare_ultimate(arm, call, native, image.data, rom)
compare_cast(arm, call, native, bytes(image.data), rom)
install_divider(arm)  # compare_ultimate maps its own hardware registers
compare_ultimate_view(arm, call, native)
compare_joints(arm, call, native, rom)
compare_render(arm, call, native, rom)
compare_textures(arm, call, native, rom)
compare_scene_cameras(arm, call, native, rom)
compare_director(arm, call, native, rom)

# The upload to the publisher's web site, in the WiFi overlay.
arm = Uc(UC_ARCH_ARM, UC_MODE_ARM)
arm.mem_map(0x02000000, 0x400000)
for image in (rom.loadArm9().sections[0], rom.loadArm9Overlays()[11]):
    arm.mem_write(image.ramAddress, bytes(image.data))
install_divider(arm)
compare_web_upload(arm, call, native)
compare_web_form(rom, native)
compare_wifi_connection(rom, native)
compare_wifi_transfer(rom, native)
compare_wifi_directory(rom, native)
