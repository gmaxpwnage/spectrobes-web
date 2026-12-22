# Decompilation handoff

Work in this checkout is uncommitted, including changes from the preceding sessions. Preserve it. Keep ROM data and generated binaries local. Keep comparisons offline.

## Running the game in play order (state of 2026-12-22)

What works in `app/`, drawn with WebGL2 in 2D and 3D: the logos and the first save on an empty card, the title, the field with walking, conversations, doors, weather, enemies on the map and buried items, the landing on the station, and the save screen of the save points. The picture book also runs. `Engine::next()` in `app/engine.hpp` leads from one scene to the next, and `sceneOver()` in `app/play.mjs` follows it. A part that is not connected puts the player back into the room (`Engine::skip`) and the page says so.

What does not work yet, in play order:

1. The opening movie (VXDS codec, not recovered) and the title's microphone page (0209B744 makes its sprites).
2. The conversations on the planet selection (events 152, 184, 196 and 229). `app/planet_scene.hpp` runs the screen itself: a new game opens it, and choosing a planet flies there and opens its room. A conversation it asks for counts as held at once. Not compared: state 20 and later (planet 5's moons, the flights within a planet, the late ships of flag 228 with `glowA`/`glowB`), and the sounds are empty.
3. Battles, excavation, the lab, the start menu's screens, shops, the search for buried items and the drawing of bosses (`boss_figure.hpp`). `game/` has their rules. Field commands that need one of them throw in `app/map_dialogue.hpp`.
4. All sound. The methods exist and are empty.

Notes for the next scene:

- `app/backup_screen.hpp` with `tests/backup_screen_reference.py` is the shortest example of a connected 2D scene and its comparison. `app/map_screen.hpp` with `tests/map_scene_reference.py` is the one with 3D.
- `Machine` in `tests/scene_harness.py` runs an original scene with real files. `MatrixUnit` answers the reads of the geometry engine's matrices. Without it, strips of rooms and the clipping of enemies come out wrong in the original.
- The room fills both screens. The 3D is drawn for them in turn (`turn`, the counter at 020D8DF0 which the field's own blank routine 0209A36C raises; odd is the upper screen), and the other screen shows the last picture through the capture unit. `Screen::halves()` tells the renderer. Events use one view only (0209A2EC, no counting).
- An event is first read ahead (020C10F8, `FieldCommands::inspect`), which decides whether it shows anything and whether the room gets darker. 020C007C empties the text map and its scrolling three steps after the script was loaded.
- `Scene::placeSymbols` runs after the player stands in the room, because the enemies' distance depends on it.
- The harness must point 02089AF4 back to its own state after the start-up routines, run queued uploads at 0200667C at once, and call the blank routine that 020075C4 last set.
- Long random walks (`build/rnd2.py seed frames`, seeds 2 and 4) now keep equal random numbers for 9,500 frames. The earlier difference came from +0xDFC of the conversation: the shade command, the timed camera shake and the sounds of 020C1E40 count there, and the closing wipe takes its pattern from the same field (`FieldCommands::pattern`). The walks compare the random numbers and the steps, not the pictures.
- `app/planet_scene.hpp` and `tests/planet_scene_reference.py` compare the planet selection. `"$PY" build/pl.py visit frames` shows the first different 3D command, with a fourth argument also memory and registers. `build/pl7.py "{frame: key or (x, y)}" frames` runs only the original and prints its states, which is how to find the taps for a new visit.
- The planet screen captures one frame of the 3D layer into the lower screen's picture (020B2888). The comparison leaves that picture empty on both sides, because neither draws there.

## State

- The full comparison passes: 288 of 288 tests in 500 s (`build/split_run.log`, 2026-12-22), and the ROM-free build/native.exe too. The separate excavation comparison (build/field.log) was not repeated since run 4.
- The recovered code runs: `app/` shows the picture book in the browser (game/book_scene.hpp, app/engine.hpp). See "Running the recovered code" in decompilation.md. The `recovered-game` entry in .claude/launch.json serves the checkout, with a Python path of this machine.
- tests/book_scene_reference.py runs a whole original scene in Unicorn, with real files and the resident library, and compares video memory, sprites and registers. Its class `Scene` is the way to check the next scene. It found four mistakes in the new scene code and a wrong conclusion in picture_book.hpp that the comparison by parts had missed.
- The integrated comparison of the session before (build/integrated.log) passed and ended with the 1,500 upload bodies.
- New since then: the duel result link steps and the tournament return in overlay 7, the script stack, and the screens of the Wi-Fi scene in overlay 11 (wifi_scene, wifi_progress, wifi_lists, wifi_gifts, wifi_session and wifi_system) and in overlay 4 the battle's status display, worn models, controls, opening, effect updates (effect_updates.hpp), updates of single species (species.hpp) and small callbacks, each with a probe and a reference test. All are registered in tests/runtime.cpp and tests/compare_runtime.py and described in decompilation.md.
- After that came the trade list's pictures (trade_pictures.hpp), the staff roll's pictures (credits_pictures.hpp), details of the incubator (evolution.hpp, moving_pictures.hpp) and, in the resident program, the save file (save_file.hpp), the field's sprite lists (map/field_sprites.hpp) and text window (map/text_window.hpp), sorting the storage (storage_order.hpp), flat pictures in the 3D scene (map/billboards.hpp), the lists of models (model_scene.hpp), the touch screen (touch_input.hpp), the state when the console is turned on (new_game.hpp, powerOn), single blocks of the save chip (save_file.hpp, readBlock), in overlay 1 the starting places of the planets (planet_screen.hpp, arrangeBodies) and the character table (character_codes.hpp).
- All step programs of overlay 7 are covered.
- Cartridge dumps (0.bin to 11.bin and main.bin) that lay in the repository's root are now in build/dumps/. The older scripts build/ov10-local.py, ov11-local.py, guardgen.py and rings1.py may need that path.

## Tools in build/ (ignored by git)

Run them from the root in Git Bash after `. build/env.sh`, which sets PY, PYTHONPATH, CXX and the function `dll source output`.

- `bash build/app.sh` builds the app as build/app.dll for `one.py`, `"$PY" build/look.py` writes three screenshots of it to build/look.png, and `EMXX="bash build/em.sh" bash app/build.sh` builds the page with the Emscripten in build/emsdk.
- For the field: `"$PY" build/rooms.py part parts frames [codes]` compares rooms, `"$PY" build/tour_t.py frames "__import__('wander').wander(seed)" limit` walks at random through conversations and doors (DLL= picks the library), `build/roomcmd.py` and `build/tailcmd.py` show the 3D commands around the first difference, `build/rnd.py seed frames` finds the first different random number, `build/scr.py` shows who writes an address in the original. `build/bk.py` runs the save screen, `bash build/tt.sh` logos and title.
- `bash build/rebuild.sh` builds build/native.exe and build/full.dll at once and runs the ROM-free tests.
- `"$PY" build/split_run.py build/full.dll build/runN 11` runs every comparison in its own process, in about six minutes instead of 17. Its last line says how many passed. compare_menu and compare_cast need the tests before them. The runner repeats them that way, so "failed alone" with "ok" is fine.
- `bash build/try.sh module function` builds build/one.dll from build/one.cpp and checks each callback of module.ADDRESSES on its own. `"$PY" build/one.py build/one.dll module:function` runs one whole comparison.
- `build/uncovered.py`, `who.py`, `programs.py`: functions that no file mentions, callers, and step programs. Overlays share addresses, so a mention can belong to another overlay. `build/wifi_left.py` lists the callbacks of the Wi-Fi scripts that game/wifi_*.hpp do not have.
- `build/roles.py` groups the uncovered functions of overlay 4 by the command that installs them (nothing of the game is left there), `build/sizes.py overlay [min]` and `build/shapes.py overlay` list uncovered functions by size and by equal code, `build/dbgcall.py dll module function` shows where the original crashed in a test, with its registers.
- `bash build/two.sh module:function` builds build/two.dll from build/two.cpp, which includes the probe, and runs the comparison. It is the quickest way to work on one file. `"$PY" build/reg.py probe.hpp test_namespace::testFunction module:compare_function` then registers it in runtime.cpp and compare_runtime.py.
- Coverage: `"$PY" build/covlist.py` lists the unmentioned functions of the overlays. A split run with `COVER=1` and `$PWD/build/covdeps` first on PYTHONPATH (18 minutes) records in build/cov_hits which of them run, and `"$PY" build/worklist.py` prints the rest. Mentions of a range may run from high to low.
- Pass PYTHONPATH entries with absolute paths and `:` in Git Bash. Avoid wildcards such as build/dbg* for deleting: helpers have such names.
- `build/showarm.py` disassembles, `build/lift.py` and `build/l.sh` (overlay 11) print a compact pseudo-C. It is only a reading aid: some numbers lack their base, and values after a condition can be wrong. Check it against the disassembly.
- In tests with Screen, install all stubs in one call. A second install hooks them twice.

## Next

1. The game's code in the overlays is done as far as the survey can tell. What it still lists (run 8: 215 functions, 38 KB) are entries and exits of scenes, file loading, display setup, brightness fades like brightness.hpp and glue to the model library. Some entries are false: 020A68DC and 020A6A9C in overlay 8 are in score_sprites.hpp and 020B8B04 in overlay 6 is in mobile_status.hpp, under other addresses. Small open pieces: 020A5250 and 020A52F4 in overlay 5 (three buttons and the tiles behind them), 020A7344 and 020A743C in overlay 2 (choice of a text).
   In the resident program the model manager is done (model_scene.hpp), except for the calls that hand materials to Nintendo's library (02017594, 02017774). Open are file loading (0201DB2C to 0201FFFF), the link layer (02024494 to 02027000) and sound (from 02027184), which are thin layers over Nintendo's library.
   0201E82C to 0201F9FC only describe the display's layers for each video mode and were left out on purpose.
   The next useful step is connecting more scenes to app/, one at a time: the file loading and display setup of the scene (020A40E4 and 020A4510 are those of the book), the buttons whose rules are recovered without their pictures, and the order of a frame. The item screen of overlay 7 needs no 3D. The viewer behind the book needs the model library and a 3D renderer. See the section above for the scenes in play order.
2. In overlay 11 only the hardware setup 020A3D1C and 020A3EB8 is left of the game's scripts. The rest is Nintendo's library.
3. The model loader 020CB7E0 of the duel prize is still a stub.
4. Low-level video routines of overlay 10 at 020957E0 to 02095B90 are external.

## Checks on this machine

The tests need build/llvm/bin/clang++ with -static, and the Python under $HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe with `tests` and `build/localdeps` on PYTHONPATH.
