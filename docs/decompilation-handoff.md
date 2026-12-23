# Decompilation handoff

All work is on `main`, and each push there publishes `app/` on GitHub Pages. Keep ROM data and generated binaries local. Keep comparisons offline.

## Running the game in play order (state of 2026-12-23)

All scenes of the single-player game are connected in `game/engine.hpp`, with films and sound; "Running the recovered code" in decompilation.md lists them. `Engine::next()` in `game/engine.hpp` leads from one scene to the next, and `sceneOver()` in `app/play.mjs` follows it. A part that is not connected puts the player back (`Engine::skip`) and the page says so.

What is missing:

1. Everything for two consoles: trades, one-on-one games and tournaments (overlay 7), and the Wi-Fi scene (overlay 11). `game/` has their rules and most of their pictures, but nothing carries messages between two pages.
2. The walk of event 254 is not compared with the original.

Nobody has played the story in one go yet. The events and battles were played one after another by `build/story*.py`, each from a prepared state.

Notes for the next scene:

- `tests/excavation_scene_reference.py` is the best pattern for a new scene of another overlay: `ExcavationMachine` turns the field's machine into one for overlay 5, `Pair` runs both sides and compares everything after each frame, and `play` turns a short script into touches and keys. The 3D commands are the quickest guide to what is missing.
- `game/lab/lab_screen.hpp` and `game/excavation/wake_screen.hpp` are the lab and the awakening with the naming screen, compared by `tests/lab_scene_reference.py` and `tests/awakening_scene_reference.py`. The second has the tools for a scene with a microphone, stored Spectrobes and memory that the original never clears.
- `game/battle/battle_screen.hpp` with `tests/battle_scene_reference.py` is the battle (overlay 4). A frame of the battle takes two frames of the display, and keys pass two buffers. The test runs nine fights, two of them to the end, and compares there what the battle leaves in the state (`kept`).
- `game/battle/result_screen.hpp` with `tests/result_scene_reference.py` is the scene after a victory (overlay 8). `Aftermath` writes both teams into the state for it. The place that fell last is an offset there, where the original has an address. Its scene has 3D off, so the test compares no 3D settings.
- Stubs of a test machine stay at their address when another overlay is loaded there. `MICROPHONE` of `ExcavationMachine` made the result scene hang until it was emptied for that machine.
- `game/battle/team_screen.hpp` with `tests/team_scene_reference.py` is the choice of the team (overlay 8). `TeamMachine` shows how to use the awakening's machine for another overlay. A scene that the lab opens needs the lab's record at 02089BA4 (`RUNNING`, `LAB`), or the original stops in its start routine.
- G3X_Init (0203C0E8) turns textures off, and the end of every texture transfer (0200685C, 0203D9FC, 0203AD54) turns them on again. The harness answers that transfer itself, so a scene that sets its banks before G3X_Init seems to run without textures. Look at each new scene in the browser as well: the comparison of commands cannot show this.
- `game/save/backup_screen.hpp` with `tests/backup_screen_reference.py` is the shortest example of a connected 2D scene and its comparison. `game/map/map_screen.hpp` with `tests/map_scene_reference.py` is the one with 3D.
- `Machine` in `tests/scene_harness.py` runs an original scene with real files. `MatrixUnit` answers the reads of the geometry engine's matrices. Without it, strips of rooms and the clipping of enemies come out wrong in the original.
- The story battles (events 156, 176, 190, 205, 217, 222, 250, 255) were played and won in the app from the event before them; `build/story.py EVENT` does that, `build/story9.py` with an Ultimate, which event 250 needs. After a victory the next event starts, for 190 only with the flags 150 to 187 set. For 250 and 255 the test keeps the player's health up and the enemies' at one (`gameHealth`), so it shows the way on, not the balance.
- 16 walks of events move the player (table 020D205C), in the events 96, 156, 189, 191, 204, 216, 220, 227, 249, 254, 265 and 267. All but 254 are compared. `Player::steadyWalk` removes the original's jumps; `check_steady_walks` checks it. A test of a walk must start on the ground and in the right room, or nobody moves and the comparison proves nothing.
- The room fills both screens. The 3D is drawn for them in turn (`turn`, the counter at 020D8DF0 which the field's own blank routine 0209A36C raises; odd is the upper screen), and the other screen shows the last picture through the capture unit. `Screen::halves()` tells the renderer. Events use one view only (0209A2EC, no counting).
- An event is first read ahead (020C10F8, `FieldCommands::inspect`), which decides whether it shows anything and whether the room gets darker. 020C007C empties the text map and its scrolling three steps after the script was loaded.
- `Scene::placeSymbols` runs after the player stands in the room, because the enemies' distance depends on it.
- The harness must point 02089AF4 back to its own state after the start-up routines, run queued uploads at 0200667C at once, and call the blank routine that 020075C4 last set.
- Long random walks (`build/rnd2.py seed frames`, seeds 2 and 4) now keep equal random numbers for 9,500 frames. The earlier difference came from +0xDFC of the conversation: the shade command, the timed camera shake and the sounds of 020C1E40 count there, and the closing wipe takes its pattern from the same field (`FieldCommands::pattern`). The walks compare the random numbers and the steps, not the pictures.
- `game/planets/planet_scene.hpp` and `tests/planet_scene_reference.py` compare the planet selection. `"$PY" build/pl.py visit frames` shows the first different 3D command, with a fourth argument also memory and registers. `build/pl7.py "{frame: key or (x, y)}" frames` runs only the original and prints its states, which is how to find the taps for a new visit.
- The planet screen captures one frame of the 3D layer into the lower screen's picture (020B2888). The comparison leaves that picture empty on both sides, because neither draws there.

## State

- The full comparison passes: 313 of its 314 parts in `build/runN.txt` (2026-12-22). The other one, the logos on an empty card, passes since its reference also gets the console's language (`build/runO.txt`, which repeats the excavation on the final build). So does the ROM-free build/native.exe. The separate excavation comparison (build/field.log) was not repeated since run 4.
- The recovered code runs: `app/` shows the picture book in the browser (game/book/book_scene.hpp, game/engine.hpp). See "Running the recovered code" in decompilation.md. The `recovered-game` entry in .claude/launch.json serves the checkout, with a Python path of this machine.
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
