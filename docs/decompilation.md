# Spectrobes USA reconstruction

The goal is readable, behaviorally equivalent source. Names are descriptive working names. No original symbols or byte-for-byte compiler match are claimed. Track each function by CPU, overlay and entry address because overlays share addresses.

## Running the recovered code

`game/`, with the player in `app/`, runs the recovered game without the original program's instructions and without an emulated processor, from the logos to the credits: the films, the title, a new game, the planet selection and flights, the field with its story events, excavation, awakening, the lab with the incubator and the storage, battles with their Ultimate attacks, courses, the shops, the card reader, the puzzle of planet P6, the fossil slides, the picture book, all menus of the start screen, and saving, with music, sounds, voices and the microphone.

Not connected are the parts that need a second console or Nintendo's server: trades and games over the wireless link (overlay 7), and the Wi-Fi scene (overlay 11). Their rules are in `game/`. The page says so and goes back to where the player was.

```sh
bash app/build.sh                            # needs em++, or its command in EMXX
python -m http.server 8123 --bind 127.0.0.1  # from the checkout, then open http://localhost:8123/build/app/
```

The page uses `Spectrobes.nds` of the checkout when it is served on the same computer, and otherwise asks for the file. The tables, animations and pictures come from the player's cartridge at run time; the build contains none of them.

- [cartridge.hpp](../game/console/cartridge.hpp) unpacks the program and the overlays and finds files by name.
- [memory.hpp](../game/console/memory.hpp) is the console's memory at its addresses, with a heap that is emptied between scenes.
- [engine.hpp](../game/engine.hpp) answers the hosts of a scene: files of both packs, text, transfers and the blank.
- The page draws both 2D and 3D with WebGL2. It can smooth edges (4x MSAA), filter textures and mix colors without banding; with all of this off the picture is that of the original. "Steady characters" uses the shift of a sprite's step at once, where the original is a frame late and twitches. It also keeps Rallen walking in the walks of events: where the straight way leaves the ground, the original holds him (0209EA6C) and moves him the whole way, up to 12 tiles, in the last frames. [display.hpp](../game/console/display.hpp) is a slower version of the 2D part that the tests use as a reference.
- [storage.hpp](../game/console/storage.hpp) holds the game's state and the save chip. The page keeps the chip in the browser's storage.
- [map_screen.hpp](../game/map/map_screen.hpp) and [map_dialogue.hpp](../game/map/map_dialogue.hpp) are the field, [backup_screen.hpp](../game/save/backup_screen.hpp) is the save screen, [excavation_screen.hpp](../game/excavation/excavation_screen.hpp) the excavation, [lab_screen.hpp](../game/lab/lab_screen.hpp) the lab's menu, [wake_screen.hpp](../game/excavation/wake_screen.hpp) the awakening and the naming screen, [team_screen.hpp](../game/battle/team_screen.hpp) the choice of the team, [briefing_screen.hpp](../game/map/briefing_screen.hpp) the briefing before the first story battle, [battle_screen.hpp](../game/battle/battle_screen.hpp) the battle and [result_screen.hpp](../game/battle/result_screen.hpp) the scene after a victory.
- The tests for [logos](../tests/logo_scene_reference.py), [title](../tests/title_scene_reference.py), [field](../tests/map_scene_reference.py), [excavation](../tests/excavation_scene_reference.py), [lab](../tests/lab_scene_reference.py), [awakening](../tests/awakening_scene_reference.py), [team](../tests/team_scene_reference.py), [battle](../tests/battle_scene_reference.py), [victory](../tests/result_scene_reference.py) and [save screen](../tests/backup_screen_reference.py) run the original scene with real files next to the app and compare video memory, sprites, registers, 3D commands and the saved bytes.
- The random numbers go on from scene to scene (02075070 and 02075074), as only the power-on routine sets them. So does the color of text (0208A758). `gameRepeat(1)` starts every scene as if the console was just turned on, for tests.
- At power-on 02011930 takes the language of the console to save+0x1C60, English in place of Japanese. The app sets English. Pictures with words have no entry for 0.
- [speaker.hpp](../game/console/speaker.hpp) mixes the sound. The page asks for as many samples as each frame has, and a worklet plays them. See [Sound](#sound).
- [ear.hpp](../game/console/ear.hpp) is the microphone. Where the page has a real one ([microphone.mjs](../app/microphone.mjs)), it gives the last 128 samples at the console's rate of 8,000 a second, and the scenes measure them as the original does: 12-bit samples and the gain of the options (save+0x1594) for a call, 64 samples of 8 bits for the excavation. Without one, the key B stands for a loud breath.
- The other scenes each have a file in the folder of their part of the game, with the name of the scene: `chambers`, `chamber`, `parts`, `lights`, `minerals`, `moving` and `evolution` for the incubator, `mobile`, `status`, `items`, `gear`, `squad`, `stock`, `rename`, `viewer` and `cube` for the menus and lists, `shop`, `card`, `course`, `ultimate`, `puzzle`, `slides`, `credits` and `movie`. Each has a comparison in `tests/` with the original scene, in the way of the first ones. Only the way from the film to the scene after it, and the picture book as the lab opens it, are not compared as a whole.

## Source boundaries

- `game/` is the recovered game, with a folder for each subsystem. The rules take arrays, values and callbacks. The files that end in `_screen.hpp` or `_scene.hpp` join them with the files, sprites and models of a scene. `console/` holds what stands for the console: memory, display, geometry engine, sound mixer, message box and microphone. Keep the browser and its rendering API outside.
- `port/` owns ROM validation, code generation and the DS adapter. The generator copies the game headers into the build tree. Refresh that copy after header edits on incremental builds. The guarded loops in `web.patch` preserve suspension points for interrupts and snapshots.
- `tests/` runs native logic directly. Only the optional comparison uses an ARM emulator as an independent reference. Keep ROM bytes, disassemblies, saves and generated banks local.
- `app/` is the player: the page, its scripts, the WebGL2 renderer and the functions they call (`main.cpp`). Each push to main builds it and publishes `build/app` on GitHub Pages.
- `site/` is the earlier player, which ran the original program through ndsrecomp. It is no longer published, see [port/README.md](../port/README.md).

## Cartridge map

The USA cartridge has three resident ARM9 sections and three ARM7 sections. All 12 ARM9 overlays share base 020957E0. ARM7 has no overlays. Run `python tools/map_overlays.py Spectrobes.nds` with ndspy for the full sequence label list. Add `--overlay 5` to trace direct and indirect pointers to candidate ARM literal loads. These references are leads, not verified function entries. The scan misses computed addresses and Thumb instructions.

| Overlay | Areas suggested by embedded sequence labels |
| --- | --- |
| 0 | P6 events and FossExp |
| 1 | Map, movie, planet selection, battle briefing |
| 2 | VR room, communication, minerals, environment, mutation and parts |
| 3 | Shops and pictorial viewer |
| 4 | Battle |
| 5 | Excavation, awakening, name entry |
| 6 | Title, copyright, cards, backups, lab, mobile, cubes, credits, language |
| 7 | Item and name selection, battle setup, wireless menus |
| 8 | Team selection, results, score and Spectrobe viewers |
| 9 | Ultimate |
| 10 | Launcher |
| 11 | Wi-Fi and utilities |

Resident code includes the random generator at 02007A88 and the angle routine at 02039E04. See `game/core/random.hpp` and `game/core/angles.hpp`. Their tests exercise the inputs used by excavation. The arctangent and sine/cosine tables come from 02073580 and 0206F47C in the user's cartridge.

## Resident sprite lists

Most 2D sprites live in lists of the resident library: a count and an array of 76-byte sprites. Each frame, 0201CE48 ([sprite_list.hpp](../game/graphics/sprite_list.hpp)) does the following for every sprite that is active (+0) and not paused (+0x26 bit 0):
1. It calls the sprite's frame callback (+4) with the list and the sprite.
2. It counts down the wait at +36.
3. When the wait reaches zero, it runs the animation script at +8 until a command ends the frame.

A script word with the top bit set is a frame: its low half is the new wait and the next word the picture (+0x10). Any other word is the address of a command, which reads its own arguments. The library's commands are:

| Command | Effect | Goes on |
| --- | --- | --- |
| 0201D2F4, 0201D2F8 | Nothing (they return the list's address) | Yes |
| 0201D2FC | Plays a sound (0202752C with the two arguments) | Yes |
| 0201D32C | A frame, as above | No |
| 0201D364 | Sets the frame callback | Yes |
| 0201D384 | Jumps | Yes |
| 0201D398 | Waits for the low byte of its argument | No |
| 0201D3BC | Steps back onto itself, so the script stops there | No |
| 0201D3D0 | Sets flag 2 (hidden) | No |
| 0201CBF8 | Starts a fade: sets bit 0 of 02089BA0. Keeps x's whole part at +0x48 as the fade's wait, then clears x. Starts the brightness at 0x4000 when y is 16, otherwise 0x8000. Writes it to the screen's brightness (+0x6C of 02089C10, or 02089C80 for the lower screen) | Yes |
| 0201CB8C | A fade's step: counts the brightness up by 1 and writes it. Jumps to its argument until bit 4 of the brightness is set, then clears bit 0 of 02089BA0 and goes on | Yes |
| 0201CC60 | Waits for the fade's wait (+0x48) | No |

A wait of zero runs out only after 65,536 frames. This is why callbacks restart an animation by setting the wait to 1.

0201CFF4 adds a sprite: it takes the first free one (0201D190), sets it up from a template, stores its data at +0x34 and calls the template's setup. The sprite is set up by 0201D0D4:
- +0 holds the template's address while the sprite is in use.
- The frame callback and the script come from the template's second and third words.
- x and y become 16.16 positions, with y read as a signed halfword.
- The wait is 1, and the sprite starts paused (+0x26 = 1, plus 128 on the lower screen, 0x07000400). Everything else is cleared.

0201D068 follows the same allocation and setup path as 0201CFF4 but leaves the data word zero. 0201CF70 also leaves data zero and writes two palette indices before calling setup. Only the low four bits of each index survive the shift into bits 12 to 15 of the halfwords at +44 and +46.

0201D1C8 (`hideAll`) sets flag 2 on every active sprite, including paused sprites. The slots stay occupied until 0201CF04 settles the list. It clears the pause flag and releases sprites marked for removal.

0201CC70 (`drawList`) turns a list into OAM entries. A picture is a count of parts, then 6 bytes for each part: attribute 0 with a signed y byte, attribute 1 with a signed 9-bit x, and attribute 2. Each running sprite with a picture places every part at its own position less the list's scroll (+8 and +10):
- A part is skipped when it falls outside −64 to 191 vertically or −64 to 319 horizontally.
- A part whose palette (bits 12 to 15) equals the sprite's +44 takes the palette at +46.
- With bit 7 of +0x2B set, the low two bits of +0x2B replace the priority.

The entries go to the shadow OAM of the sprite's screen. The upper screen's cursor is at 02089B68 and fills up to 0208A358; the lower screen's is at 02089B60 and fills up to 0208A758. Writing stops once a buffer is full.

Windows are strips of a background layer that a script fills with tiles. Their records are 68 bytes. Their lists run (0201C740) and settle (0201C7FC) exactly as sprite lists do. Their commands (0201CAB0 to 0201CB78) are the same, except that 0201CAB4 sets the number of bytes to copy (+34) instead of playing a sound. 0201C868 adds a window for a template with a layer (+0x14), a source (+0x18), a row (+32) and its data (+0x30). Its target in the layer's map (+0x1C) is the base plus the row times the bytes per row, read from the layer's 28-byte entry in the table at 02089CF0. The overlay 7 screens add their windows this way. 0201C6C4 draws a window list: every running window with a size copies that many bytes from its source plus its current tiles (+0x10) to its target, through DMA channel 3 (020420C4). [The comparison](../tests/sprite_list_reference.py) ran 400 lists of up to 23 sprites for up to 59 frames each, 12,050 frames in all. The scripts were random runs of every command, and frame callbacks and outside commands were stubbed. It checked every field, sound, callback and command, and the 3,488 brightness writes of the fades. A second comparison checked every record byte and the slot passed to setup across 15,000 random lists. The three constructors added 8,017 sprites and returned null on 983 full lists. The test also marked 3,000 lists for removal and settled 3,000 lists. A third drew 3,000 random lists over random pictures, scrolls and cursors: 11,751 entries were written, and 1,842 drawings filled a buffer. It checked both buffers and both cursors. A fourth ran 9,738 frames of 500 window lists with random scripts. It also settled 500 lists, added 500 windows on random layer tables and drew 500 lists (1,067 copies), checking every byte and copy.

### Transfer and tile lists

The 64-byte records in [transfer_list.hpp](../game/graphics/transfer_list.hpp) copy a sequence of halfwords. After allocation, 0201C5B8 clears each slot except the halfword at +26 and sets its callback to 0201C688. The frame runner (0201C490) calls the update and decrements a 16-bit wait. When it reaches zero, 0201C68C reads a duration and a source address. A word with the top bit set supplies the duration directly. 0201C400 copies the number of halfwords specified by the byte at +36 from the address at +16 to the address at +20 in ascending address order. This matters when the ranges overlap. 0201C54C clears the pause flag and frees slots marked for removal. [The ARM comparison](../tests/transfer_reference.py) matched 4,000 lists, including 4,523 callbacks and external commands and 171,985 writes.

[Tile rectangles](../game/graphics/tile_list.hpp) occupy 68 bytes each. 0201C24C initializes the list. 0201BF34 and 0201BFA8 find a slot (0201C214), initialize its template and position (0201C014), then run setup with or without a data word at +48. 0201BE0C runs the scripts. 0201C348 reads the width from the high half and the height from the low half of the same word. 0201C37C selects the next picture. 0201BEC8 settles the list.

| Layer format | Target calculation at 0201C0A4 | Drawing at 0201BBA8 |
| --- | --- | --- |
| 0 | 0201C17C selects a 32 by 32 screen block using the table at 02075D60. The bounds check covers the offset within that block. | 0201BD74 writes halfwords with palette replacement and a stride of 32 entries. |
| 1 | 0201C13C uses the layer width and entry size. | 0201BD0C writes bytes with the layer width as stride. |
| 2 | Same as format 1 | 0201BC70 writes halfwords with palette replacement and the layer width as stride. |

[The tile comparison](../tests/tile_reference.py) matched 6,000 lists across initialization, updates, drawing, settling and both constructors. It checked 1,390 successful additions, 39,425 writes and 1,294 calls to the error handler. The allocator, callbacks and error handler are stubs in these comparisons.

[Display frames](../game/graphics/display_lists.hpp) combine these four list types. Overlay 7 at 020989FC, 0209EF4C and 020A41F0 updates sprites, windows, transfers and tiles in that order. At 020CE1BC and 020CE318, and in the five corresponding blocks of overlay 8, tiles come immediately after sprites. Drawing skips windows in both variants. All four lists settle in update order. Sprite priority overrides write attribute 2 three times, first with the selected palette, then with priority cleared, then with priority set. [The comparison](../tests/display_reference.py) redirected the resident calls to synthetic lists and checked 1,000 frames across the ten blocks, including overlapping tile and transfer destinations. Another 400 cases checked sprite and window allocation. Window initialization at 0201C9E0 leaves bytes +41 to +43 untouched until the slot is used.

## Resident camera and scene management

The portable [camera](../game/graphics/camera.hpp) takes a 4×3 view matrix, 4×4 projection and cached inverse view-projection matrix in row-vector order. All use 12 fractional bits. Projection at 0202EC4C applies the view first, truncates, applies the projection and rounds the perspective divide. Picking at 0202E9B4 maps a touch into a ray with separate near and far endpoints. The viewport at 0208D010 has inclusive bottom-left bounds. Touch coordinates count down from the top. Both paths return coordinates even outside the viewport.

The [camera builder](../game/graphics/camera_builder.hpp) constructs a view from eye, up and target vectors. Set either projection, then call `build(viewport, camera)`. Changing the view or projection invalidates its inverse and the combined inverse. Changing only the viewport reuses both. A failed build leaves the output untouched.

| ARM9 | Recovered operation |
| --- | --- |
| 0203C2F8, 02039638 | Look-at basis and fixed-point normalization |
| 0203C490, 0203C78C | Orthographic and perspective projection with scale |
| 0203886C | Affine view inverse with different rounding for the first row of minors |
| 0202B59C | Projection inverse by Gauss-Jordan elimination with partial pivoting |
| 0202B3F4 | Multiply inverse projection by inverse view |

Menus, shops and viewers share one [scene camera](../game/graphics/scene_camera.hpp). 02019590 fills in the defaults and 02019568 builds the matrices through the table at 02075CC0. The eight types are perspective, off-center frustum and orthographic, each plain or scaled, and two debug cameras. The debug types orbit the target with the D-pad and zoom with L and R, but no setup function selects them. `sceneCamera` returns the starting camera of 43 scenes outside battles. 27 of them change the defaults, and 16 in overlays 5, 6, 8 and 11 store their own values. Five scenes set a perspective scale and two a perspective far plane that their type never reads. Battles replace the defaults with their own [orbit](../game/battle/camera.hpp), which uses the same formula. `steerViewer` is the pan and zoom of the first Spectrobe viewer (020AAC6C). [Moving cameras](../game/title/moving_cameras.hpp) covers the title background, which scrolls by moving its camera (02096CD4), and the eight cameras that the staff roll cuts between (table at 020DAF90).

The construction tests execute the original constructors and invalidate the cache at 0208D06C. They compare every element of the view, projection and combined inverse for 256 generated setups across four scales. Separate projection and picking tests supply matrices at 0208CFBC, 0208CF78 and 0208D170. The harness supplies division and square root results through DS registers. The native debris code treats an out-of-field projected point as blocked for memory safety. Only in-field collisions have been compared.

The [scene manager](../game/core/scene_manager.hpp) checks the four overlay slots at 02084548 before dispatch (020078EC, 02010AF0). Resident handlers have the high bit set. The global stack at 020896B0 and local stack at 0208928C share [stack operations](../game/core/scene_stack.hpp) at 02010CA0–02010E9C. Each frame holds an identifier, handler, context and step. Step 0x7FFFFFFF requests teardown before removal at 02010BC0. Native code protects the idle frame and ignores unknown steps. The ARM callers assume valid indexes.

### Overlay 5 scene routes

| Sequence | Dispatcher | Entry | Normal updates | Teardown |
| --- | --- | --- | --- | --- |
| Scratch | 020958A8 | 020958E8 | Steps 1–8 via 020AFAF0 | 020964B8, also step 9 |
| WakeUp | 020A1CE4 | 020A231C | 020A2724, 020A2690, 020A25D0 | 020A27DC |
| NameEntry | 020A1CA4 | 020A1E84 | 020A25D0 | 020A27DC |
| WifiNameEntry | 020A1C64 | 020A1D24 | 020A2510 | 020A27DC |

[Handler selection](../game/excavation/scenes.hpp) routes 13 normal update slots to 12 distinct [frame updates](../game/excavation/scene_update.hpp). WakeUp step 3 shares the name updater. Scratch allocates 0x16C2C bytes and WakeUp allocates 0x35C0 bytes when given a null context. Each resets the local stack and pushes fade-out, active and fade-in in that order.

Scratch step 2 at 020961E8 reads the tool, updates the field, then checks for a broken find (15 damage) before completion. A result can start on the same frame as the final digging draw. The stage entry functions at 02095824 and 020957E0 replace the current local task. Stages 6 and 7 advance their tasks after drawing. At counter 9 the stage 6 task (02096610) sets bit 1 on eleven sprites and starts stage 7 at counter 2. The stage 7 task (020965BC) pops only at counter 6 with A or a tap. Stage 8 uses an unconditional pop at 020965B0.

The [awakening update](../game/excavation/awakening.hpp) at 020A7700 runs at the `wakeInput` call in WakeUp step 1. The ready word gates phase updates. Phase 0 enables B and the cancel rectangle (x 222–253, y 2–33) on tick 60. Phase 6 pops the active task after 40 ticks. Phase 2 expands a four-byte save record, keeping just the low flag bit, and changes six sprite flags. Phase 3 releases one resource followed by nine indexed resources.

The [update comparisons](../tests/update_reference.py) check 2,000 scene paths and 504 awakening cases. They compare ordered service calls and selected state writes. The awakening phase function is compared separately. The ROM-free tests also exercise consecutive frames through the result and cancel paths.

### Scratch field and menus

[ScratchState](../game/excavation/scratch.hpp) owns the current step, tool and result tasks. [FieldUI](../game/excavation/field_ui.hpp) holds the clock, input, panel and dialog state. The caller supplies pressed keys and touch flags for each frame. The release event uses the earlier coordinate pair at touch +20. A tap uses the pair at +40. The [service callbacks](../game/excavation/operations.hpp) cover remaining platform and gameplay calls, including sprite allocation, sound, HUD updates and individual tool startup and shutdown.

| ARM9 | Recovered behavior |
| --- | --- |
| 0209D86C | After fade-in, advance the clock, update the HUD, read the toolbar and rotate the background by 256 angle units |
| 020A156C | Add 167 ten-thousandths per tick, discard overshoot on rollover and cap the display at 99 minutes 59.99 seconds |
| 020A185C | Generate the affine background coefficients and offsets using the cartridge sine and cosine table |
| 020A06A4, 020A0ED0 | Check six inclusive touch rectangles in order. The finish button wins the shared row at y = 173 |
| 0209D734, 020A065C | Slide nine icons by eight pixels per tick for 22 ticks. The clock continues while the panel is open |
| 020A02C4, 020A05D8, 020A0584 | Select an available tool, move its drag sprite, and assign a shortcut on release unless another slot already contains that tool |
| 020A09C8, 020A0C60, 020A0C00 | Switch tools, reset tool-specific work areas and locate the active shortcut. The halfword at +0x16A80 is the active tool index |
| 0209F478, 0209D59C | Exit dialog. Resume returns to the previous step, or to digging when opened from the tool panel. Confirming exit enters step 8 |
| 0209F384, 0209D3A4 | Finish dialog. Confirmation calls 0209F2C0 below 95%, 0209F218 at 95–99% and 0209F170 at 100% |

The [field comparison harness](../tests/field_ui_reference.py) supplies synthetic sprite records and checks timer digits, background registers, slide and drag positions, assigned tools, shortcut highlights and dialog flags. Individual sprite artwork and most resource operations remain outside the comparison. A separate 48-frame native test opens the panel, drags tool 8 to the middle shortcut and closes the panel.

### Tools, gauges and rating

[Toolbox](../game/excavation/tools.hpp) holds the nine tools that 02097FD8 dispatches. A tool works on a [DigSite](../game/excavation/tools.hpp), which refers to the field, debris, gauges and random generator.

| Tool | ARM9 | Behavior |
| --- | --- | --- |
| 0–2 | 02099538 | Brushes. Each stroke that scrapes the find raises the pressure, and lifting the stylus clears it |
| 3 | 02098080 | A line sweeps across the field and removes everything. Success is 5, 10, 30 or 100%, depending on how clean the find was |
| 4 | 02098468 | Solvent. Each wet cell has one chance in eleven per tick to lose four units of depth. It dries up after 120 ticks |
| 5 | 02098AB4 | A charge that removes the rock behind a white flash. It succeeds 20% of the time and leaves 13 points of damage |
| 6 | 020992C4 | Pulls debris within four units toward the stylus |
| 7 | 02098EB8 | Breath on the microphone sends out up to four rings, each loosening single cells |
| 8 | 020991A0 | Uses up one repair kit and removes one point of damage after 128 ticks |

Tools 3 and 5 always succeed on sturdy finds, and tool 3 also on minerals that were collected before. The vacuum answers what happens to settled particles: they keep their slots until it makes them airborne again. Its squared distance wraps at 32 bits, so some debris on the far side of the field moves too.

Before digging, two to eight [slabs of rock](../game/excavation/slabs.hpp) cover the field. 0209C57C cuts each into 40 triangles from a 6 × 5 grid with random inner points. A tap shatters the top slab (0209A0A0), and digging starts when the last shard has left the screen (02097E88). Breath on the microphone also lifts all debris off the field while any tool except 7 is active (0209CC74).

The [gauges](../game/excavation/meters.hpp) are the three parts of the HUD update at 020A0970. At 020A124C the pressure gets a chance to crack the find every fourth tick, and the chance falls with the player's excavation level. The damage bar (020A10F4) loses 53 pixels over ten points, and 15 points mean a broken find. 020A0F40 shows the finish button from 95%. Holding L or R looks through the rock (02096C24). 020A0188 only opens and closes the prompt for that view.

020A18F8 turns damage, time, use of the scanner and cleanliness into 0 to 37 experience points. 0209F7D0 converts the total, at most 60,000, into one of six levels. 0209F9C4 sets a fossil's quality to 80, 50, 25 or 0.

The [comparison](../tests/tool_reference.py) runs 15,460 ticks of the nine tools with random touches, fields and seeds. It checks sounds, random numbers, the soil, texture writes and debris after every tick. A second test covers 18,960 pressure updates, all damage and cleaning states, and 4,000 ratings. Drawing and model loading are replaced by stubs. A third test builds and shatters 20 covers of slabs. A fourth stores 3,000 finds in the save data and lays out 600 experience summaries.

### From the map to the result

A dig starts with the partner's [search](../game/map/search.hpp) on the map (020A86C4 in overlay 1). A ring grows around the partner until it reaches the partner's range, which depends on four bits of its species record. It then marks every buried item in range that the partner can sense. Tapping a mark requests the excavation and records the item as dug up. A bag with 99 fossils refuses fossils but not minerals. In the app, hold W or the pen on the partner. The field comparison runs 28 searches with all 22 partners next to the original, among them digs and full bags.

The item crosses to overlay 5 as a 16-bit [find code](../game/map/find_code.hpp) at save+0x10EC.

| Bits | Meaning |
| --- | --- |
| 0–9 | Item |
| 11, 12 | Number of the custom part, and whether it fits the evolved form. Read only with a part |
| 13 | Contains a custom part |
| 14 | Mineral instead of fossil |
| 15 | Cannot break, set only for mineral 39 |

The [result screen](../game/excavation/result.hpp) slides its rows in from the right, 16 pixels per tick for 18 ticks each. A fossil is described first (0209FED4) and waits for a tap or A. The summary (0209FBAC) then shows the experience earned, the new total and the level. 0209F808 stores the find with the first row of the summary. The third fossil sets save+4 to event 496 unless flag 167 is set. A broken find is lost.

The [search comparison](../tests/search_reference.py) runs about 23,000 ticks with up to 99 buried items.

The [sprites and files of the cleaning screen](../game/excavation/cleaning_pictures.hpp) (02095A00, 0209DA7C, 0209DCB8, 0209E300, 0209ED28) include what the screen reads at its start: the tools that the player owns, the three at hand and the rank by experience. The [comparison](../tests/cleaning_pictures_reference.py) covers 1,000 starts.

The [effects of that screen](../game/excavation/cleaning_effects.hpp) (0209ABDC to 0209C048) are flat textured shapes: the soil, the layers of rock with 40 triangles each, up to 256 crumbs, the breath of the player and the four tools with an effect. The [comparison](../tests/cleaning_effects_reference.py) reads the commands that the original sends to the geometry engine and rebuilds the shapes from them.

In the app the scene is [excavation_screen.hpp](../game/excavation/excavation_screen.hpp): the files (raw in the localized pack), the 3D space, the soil's texture that digging changes, and the pictures that follow the rules. Hold W to scan and B to blow into the microphone. Some details only showed with the whole scene:

- While digging, the percentage counts from the soil unless tool 3 or 5 was the last one used. Selecting tool 5 is not enough (02096C24 reads +0x16A84), although the result asks for the selected tool.
- The soil and the solvent are written at 0x06820000 during the blank, a second address of the texture memory. The light of tool 3 begins left of the field, and what it clears there goes nowhere.
- The model that was loaded last is drawn first, so the order changes when tool 3 breaks a find.
- A spark that is over still sends its place, without a shape or a pop.
- Reflections (0202C304) also need the turn of the camera when that is part of the projection.

The [comparison](../tests/excavation_scene_reference.py) plays 15 finds in about 11,000 frames: every tool, scanning, blowing, the panel, both dialogs, broken finds, a perfect one and minerals. Video memory, textures, sprites, registers, 3D commands and the state afterwards are the same.

### Awakening and naming

[AwakeningSession](../game/excavation/awakening_session.hpp) joins selection, listening, reveal and name entry. The host supplies the 99 inventory records, model status flags, a fossil descriptor, signed microphone buffers, keyboard tables and the name filter list. The ROM-free integration test starts at a populated carousel and exercises both cancellation and a successful swipe through naming and back to selection. Reading files, capture hardware and rendering still need platform services.

| ARM9 | Recovered operation |
| --- | --- |
| 020A8B84, 020A8C70, 020A91B4, 020A9448, 020A9988 | [Carousel](../game/excavation/fossil_carousel.hpp) input, 99-slot wrap, scroll bar, hints and upward swipe |
| 020A7968, 020A8F80, 020A953C, 020A9688 | [Sprites of the carousel](../game/excavation/fossil_pictures.hpp): nine places in two rows, the levels, the scroll bar and its handle ([comparison](../tests/fossil_pictures_reference.py), 1,000 layouts) |
| 020A88EC, 020A89C4, 020A5B30 | Selection transitions and model animation gate |
| 020AF124, 020A4958 | [Voice meter](../game/excavation/voice_meter.hpp) uses the largest signed sample strictly between 1024 and 6144, subtracts 1024 and averages eight peaks |
| 020A50E4, 020A4EE0, 020A47D4 | Sustain a matching band continuously for 60 or 90 ticks. Bits 6–8 of the descriptor choose the target window. The attempt expires at 1800 ticks |
| 020A4594, 020A4E9C | Timed mode evaluates the smoothed level at tick 300. Below nine pixels counts as silence |
| 020A35E4, 020A49BC, 020A43A4 | [Voice scene](../game/excavation/voice_scene.hpp) covers twelve phases, switching modes, hints, reveal, cancellation and the naming handoff |
| 020ACDE0, 020AE5B4, 020AE2E4, 020ADAB8 | [Keyboard](../game/excavation/name_keyboard.hpp) touch and button input, five pages, shift, glyph conversion, bounded editing and submit eligibility |
| 02022EE0–0202319C | [Name filter](../game/save/name_filter.hpp) keeps specified glyph ranges, folds equivalent characters and checks whole entries |
| 020AA858 to 020AB264, 020AB990 to 020ACDE0, 020ADFE0 to 020AEC40 | [Pictures of the naming screen](../game/excavation/name_pictures.hpp): the card with marks, bars and numbers, the files of the three kinds, the sheets of the keyboard, the typed name, the cursor and the tabs ([comparison](../tests/name_pictures_reference.py), 2,000 cards and keyboards) |
| 020AA54C, 020AA430, 020AF040, 020AED24 | [Name entry](../game/excavation/name_entry.hpp) handles awakened, renamed and wireless records, rejection, cancellation and return |

The differential harness runs 588 carousel cases, 128 profile and variant combinations, 725 listening and reveal cases, 2,460 keyboard cases, 1,120 name validation cases and 276 name-entry paths. These are synthetic state and service comparisons. The full multi-frame session is a native test, not a cartridge replay. The browser player has not been switched to these modules.

[The machine's models](../game/excavation/awakening_models.hpp) change with the scene: only the tube during the selection, then the opening, listening and reveal. The table uses the names inside the files, such as `kakusei_laser_2`. Two joints guide the scene: the fossil hangs from `fossil_locator` (020A75A4) and the camera sits in `camera_locator` (020A7620). Fossils 501 to 522 have one model and one texture file each. The same header has the shutters that uncover a screen (020AF3DC) and the check for a free place among 256 stored Spectrobes (020A8804).

[AwakeningStage](../game/excavation/awakening_stage.hpp) holds the models and plays their clips. The session passes it every event, and it decides when the opening and the reveal end. The opening has to last longer than the dissolve of the selection screen, or the scene would wait for ever. The real clip has 121 frames, shown over 242 ticks.

[AwakeningScreen](../game/excavation/awakening_screen.hpp) lists the files, background registers and first sprites of the entry (020A8434), the selection (020A8118), listening (020A4094, 020A3ADC) and the reveal (020A3DD8). Flag 329 unlocks the timed way to call and changes the screen colors. The reveal of a fossil with a custom part also prepares text 0x4C4 on main background 3, which appears once the Spectrobe has stood for 240 ticks and stays until the player taps. The scene opens dark and takes no input before both screens have faded in.

The [screen comparison](../tests/awakening_screen_reference.py) runs 320 screens and 168,906 sprite placements.

In the app the scene is [wake_screen.hpp](../game/excavation/wake_screen.hpp). The [scene comparison](../tests/awakening_scene_reference.py) plays ten visits, from the list to the named Spectrobe: calls that are too quiet, in another color and with a custom part, a refused name, every page of the keyboard, a full storage and an empty list. After each frame both screens and all 3D commands are the same, and at the end the state and the storage. The keyboard sends 4,096 or 12,288 bytes of a sheet even where the sheet is shorter (0x63D has 3,328), so leftover memory lands in tiles that nothing shows. The app sends zeros there.

A fossil becomes a Spectrobe in three steps, all in [awakened_record.hpp](../game/excavation/awakened_record.hpp). 020A55D0 fills the record: the fossil's quality in percent scales the three bonuses. 020A5440 suggests a name from two letters and a running number, such as `VI_012`. After the name is confirmed, 020AA660 stores the record and hands out the custom part.

The [collection](../game/save/collection.hpp) covers the 64-byte records, the storage and the lists of known species, colors and parts. Every stored Spectrobe gets a random number that no other one has (02012A20). The search for a free number skips a few positions, so a number can be given out twice, though rarely. Fossils and Spectrobes share the [packed list](../game/core/packed_list.hpp) functions 02012D80 and 02012930.

The game's text calls the extra content of a fossil a "custom part". Adult and evolved Spectrobes can wear one. Earlier versions of these notes called it a rare color.

The [transition callbacks](../game/excavation/transition.hpp) run in reverse push order. Scratch uses 020967B4, 02096704 and 02096714. WakeUp uses 020A2924, 020A2874 and 020A2884. Each screen changes by one level per tick. The fade callback pops only if both levels were at the target on entry. The active callback sets the word at +0x16C24 or +0x35B8.

The transition tests run the original null-context initialization branches with a test allocator. They preserve context assignment, parent step advancement, local stack reset and callback registration while skipping unrelated subsystem calls. The driver initiates exit at tick 35 to exercise both fades.

## Scene names

The overlays still contain the names of their scene handlers, such as `Seq_Labo(void *)`. They settle what each overlay is for.

| Overlay | Scenes |
| --- | --- |
| 0 | P6_Evt, FossExp |
| 1 | Map, Movie, SelPlanet, BtlBrief |
| 2 | VR_comm, VR_mine, VR_envi, VR_muta, VR_part, VR_room |
| 3 | Shop_item, Shop_tool, Shop_equi, Shop_mine, Pict_selc, Pict_view_spe |
| 4 | Battle |
| 5 | Scratch, WakeUp, NameEntry, WifiNameEntry |
| 6 | TitleMenu, Copyright, Card, Backup, WLBackupSave, WLBackupLoad, Labo, Mobile, MobStatus, CubeList, Staff, LangSet |
| 7 | ItemSel, SpeNameSel, BtlSetRallen, BtlSetRallenCom, WLMenu, WLMenuRet, WLMenuError, DS2SpeFont, TeamSelMB |
| 8 | TeamSel, BtlRslt, BtlScore, SpeViewer, SpeViewer2 |
| 9 | Ultimate |
| 10 | Launcher |
| 11 | WiFi, WiFiUtil |

The lab and mobile lists share two modules. [ListCarousel](../game/title/list_carousel.hpp) is the ring of models on a page: it turns the first item into place, follows taps, drags and the direction buttons, and unrolls the label of the model in front. A drag of 70 pixels or more within one frame cancels the turn, because the code adds one to a negative distance. The title menu has the sign right. [PageScroll](../game/title/page_scroll.hpp) changes pages. Turning a page moves the camera past the edge, replaces the five models there and returns from the other side (020AE288, 020B3EF4).

## ARM9 overlay 5 — excavation

ASUE overlay base is `0x020957E0`. Addresses below are RAM addresses. The original context holds soil at +0xC03C and a mask pointer at +0x1683C. The soil has 224 × 192 bytes. The mask and texture have 256 columns, of which 224 are visible. Texture offsets count bytes. Transparent pixels are zero.

| Entry | Recovered source | Reference check | Web source integration |
| --- | --- | --- | --- |
| 020996CC | stroke.hpp · stroke | 128 synthetic and 450 circular segments | Standalone |
| 02099A08 | stamp.hpp · stamp | 384 direct calls and all interpolated stamps | Shared pixel decisions, original control flow |
| 02099CE8 | brush.hpp · brushDepth | 128 calls with synthetic weights | Original row adapter still active |
| 02099BB0 (inside stamp) | debris.hpp · scatter | All 225 brush directions with fixed camera | Standalone |
| 0209CD24 | debris.hpp · advance | 32 frames with test projection | Generated code |
| 0209CF38 | debris.hpp · launch | 257 launches including pool exhaustion | Guarded slot scan |
| 0209CFBC | debris.hpp · initialize | 4 seeds, all slots and final RNG state | Standalone |
| 0209D058 | field.hpp · progress | 8 calls including empty and complete masks | Shared scan inside 0209D080, outer loop and division still run on DS |
| 0209D0F4 | field.hpp · initialize | 8 calls including queue contents | Standalone |
| 0209D178 | stamp.hpp · clearPixel | Ordered writes through stamps | Shared entry calculation |
| 0209D1F0 | stamp.hpp · shadePixel | Ordered writes through stamps | Shared entry calculation |
| 0209D2A8 | field.hpp · shade | 4,096 calls | Shared by stamp adapter |
| 0209D334 | field.hpp · textureOffset | Indirectly checked through initialization | Shared by stamp adapter |
| 0209D340 | field.hpp · maskAt | Indirectly checked through initialization | Standalone |

Progress counts only nonzero mask entries. Soil at or below the mask height is uncovered. The complete case returns 100 even with no eligible cells. Otherwise the game divides 100 times the uncovered count by the total using 0205EEF0. Its final check for an incomplete result of 100 is unreachable for these bounded integers.

Brush weights start at 020B0084 + 225 × tool index. A nonzero weight subtracts from the soil height unless the soil already meets or falls below the mask. In that branch the ARM code samples the mask at the local brush column. The maximum starts at zero. The native routine folds the original two passes together and assumes ordinary screen coordinates. It reproduces the return value, omitting scratch stack writes.

### Stroke and texture pipeline

The input structure at 02089BD4 stores two coordinate pairs at +20 and +40 decimal. The game walks the longer axis in ascending order, choosing Y on ties. It includes both endpoints. Each step samples the updated soil before applying another stamp. Tool strength and contact values are halfwords at 020AFB20 and 020AFB18 respectively. The total contact value wraps at 16 bits.

Stamps skip changes at 43,007 queued writes, but still register contact on already-exposed nonzero cells. Clearing a cell queues transparent black. Other changes shade the original texture and increment the halfword at context +0x16A88. On the 129th shaded write the counter resets and requests debris. The native callback records the cell and depth. The original handles projection, velocity and allocation in the browser.

The upload count is at 020BC760. Address and color arrays are referenced by 020BC774 and 020BC764. Native entries pair a bank-relative byte offset with a color. The adapter adds 06820000 and writes the separate arrays in order. It retains device deadlines and bus access checks.

### Debris lifecycle

`game/excavation/excavation.hpp` connects touch strokes, particle launches, motion and progress. A caller supplies camera transforms, the two angle tables, and field and upload buffers. The native module can run without the player. The browser still uses the guarded adapter and generated code.

The pool starts at context +0x983C and holds 256 records of 40 bytes. Each slot retains its initial spin and orientation between launches. The first free slot receives the new position and velocity. Settled particles remain allocated until the vacuum tool moves them. A collision blocks sideways movement first, then checks the original column before settling. When airborne, rotation Z uses the Y spin value. The vertical speed uses a double subtraction followed by truncation toward zero.

## ARM9 overlay 6 — boot and title

The title runs two independent state machines. The sprite handler at context offset `0xB18` runs before the model handler at `0x1C84`. The sprite handler can enable the touch prompt in time for the model handler to accept input on that frame. The title also has a local task stack for fades, logos and asynchronous save checks.

| USA entry | Recovered behavior |
| --- | --- |
| 02098A18, 02098A98, 02098A58 | [Scene routes](../game/title/scene.hpp) for Copyright, Title and TitleMenu with common update and teardown destinations |
| 020992AC, 020995E4, 02099654, 02099710, 02099DE0 | Initial stack, save status, warning branch and three timed logo pages |
| 020A478C, 020A482C | [Dual-screen fades](../game/graphics/brightness.hpp) preserve mode bits and pop on the tick after both screens reach their endpoint |
| 0209A088, 0209A0E4, 0209AAB4, 0209AB80, 0209ACB4 | Request changes, three checks and selection of two or three menu items based on save and backup state |
| 020A1720, 020A22B0, 020A2198, 020A20D8 | [Intro](../game/title/intro.hpp) moves five sprites, flashes and crossfades for 95 ticks from the tested starting positions |
| 0209DFB0, 0209F3C8 | [Controller](../game/title/controller.hpp) routes the 15 stage entries and initializes model resources and menu state |
| 02098814–02098924 | [Slot hit test](../game/title/menu_input.hpp) projects a center and offset corner with the recovered camera. Native tests cover inclusive lower and exclusive upper bounds and zero-size rectangles |
| 0209E95C, 0209E544, 0209E480, 0209E3B4 | [Prompt](../game/title/prompt.hpp) reveal, timeout, touch or A/Start confirmation, model transforms and transitions |
| 0209EBDC, 0209DF08, 0209DE08, 0209DDD0, 0209F1C0, 0209F348 | [Menu input](../game/title/menu_input.hpp) tap, swipe, held direction, confirmation, rotation, settling and focus |
| 0209E1C0, 020A01BC, 0209F8FC, 0209DFFC–0209E1BC | [Menu](../game/title/menu.hpp) page links, slot offsets, binary angles, dialog choices and exit |

The prompt starts at 800,000 and loses 167 units per inactive tick. Timeout takes precedence over a simultaneous touch. A swipe requires more than 35 pixels of horizontal displacement. A release within 20 pixels of the starting point on both axes can select an item. The gap between these thresholds allows a gesture to cancel without selecting or turning.

[Overlay 6 comparisons](../tests/title_reference.py) cover 445 normal logo frames, 720 save-check paths, 570 intro frames, 768 prompt and scaling updates and 2,989 menu frames. The harness loads overlay 6 into a fresh ARM machine because it shares code addresses with overlay 5. The native integration test runs from a simulated successful save read through the prompt to a completed D-pad turn.

### New game, save summary and menu pictures

[A new game](../game/save/new_game.hpp) (020A3E5C, 020A443C) writes the first event and room, the starting equipment and a party of two: species 104 at level 10 and species 112 at level 8. The same two open the storage on the card. The original leaves the word at +24 of both records as it was on the stack; the reconstruction clears it. The [comparison](../tests/new_game_reference.py) checks the whole save and all 256 places of the storage over random old contents.

When the console is turned on (`powerOn`, 020133AC), the state already holds a party of the developers: species 4, 104 and 112 with the names 3TOBRA, 3TOBRB and 3TOBRC. The title screen replaces it with a new or a loaded game.

With a save the title shows [a summary](../game/title/save_summary.hpp) (020A0870, 020A1D5C, 020A1F18): the play time up to 999 hours, the planet, the place, and a picture with a marker. The [test](../tests/save_summary_reference.py) runs 3,000 summaries over 84 rooms in the six languages.

The [sprites over the menu](../game/title/menu_pictures.hpp) (020A10A8 to 020A1CD4, 020A2388 to 020A2424) are two swaying arrows, a label for each model, three icons that come one after the other, and the five letters of the intro. [40,000 updates](../tests/menu_pictures_reference.py) match.

The title also looks for [a nearby wireless game](../game/title/game_search.hpp) (020A2428 to 020A39E8) while the save's halfword at +5686 is 1. It scans one channel after the other and writes 2 there when it finds a station with the game id 0x40120, 18 or 0x3FFF80. The prompt then writes 3, which offers the reward for event 169. Each callback of the wireless library starts the next request. The [comparison](../tests/game_search_reference.py) sends 60,000 random events with random results of the requests to both sides.

### Dialogs, calibration and scene transitions

| USA entry | Recovered behavior |
| --- | --- |
| 0209CD54, 0209D964, 0209D630, 0209D414 | [Dialogs](../game/title/dialog.hpp) with three message sequences, a blinking pointer, selection and confirmation |
| 0209D32C, 0209D0A0, 0209CF7C, 0209CD80 | Timestamp recording, save setup, dismissal and alternate selection |
| 0209B408, 0209A1B4, 0209A42C, 0209A630, 0209A78C, 0209A9EC | [Local tasks](../game/title/scene.hpp) handle write progress, error notices, an optional reward for event 169 and backup completion |
| 0209B6F0, 0209BB90, 0209C270, 0209C444, 0209C850 | [Microphone options](../game/title/options.hpp) with four gain settings, drag and D-pad input, animated slider segments and exit flash |
| 0209CD04, 0209CC6C, 0209C94C, 0209C920 | [Calibration](../game/title/calibration.hpp) capture lifecycle and level masks. Compared with awakening, calibration rejects peaks below 1024 after baseline subtraction and before averaging |
| 02099330, 020993A8, 02098348, 02099C6C | [Scene lifecycle](../game/title/lifecycle.hpp) saves and restores the display, runs the local stack, resolves destinations and releases scene resources |

The table at 020D8CD8 supplies the destination for each page and index. The descriptors below contain an overlay ID and handler. The title loads their associated arguments from 020E0B54. The selected route is latched separately from the currently highlighted index. When the stack finishes without a selection, the resident links at 02089BD0 and 02089BCC determine the next scene.

| Descriptor | Overlay | Handler | Sequence |
| --- | --- | --- | --- |
| 02074EC0 | 1 | 020B03F4 | Movie |
| 02074F38 | 1 | 02096E80 | Map |
| 02074740 | 10 | 02095B94 | Launcher |
| 0207477C | 11 | 020A8138 | WiFiUtil |

[Presentation](../game/title/presentation.hpp) connects the title's input, capture and model passes to a host camera and renderer. Keep one instance per title scene. A frame first uses the carousel centers from the last draw to test the pen. Each layer then gets its own transform. The shared model is repositioned separately for every slot, so the host must consume or copy its pose during the draw callback.

| ARM9 addresses | Recovered behavior |
| --- | --- |
| 0209AEC0, 0209B174, 0209B230, 02012750 | [Backup roster](../game/title/backup.hpp) counts occupied records and compares the initial pair with two seven-code-unit names supplied by the host |
| 020966F8, 02096B60, 02096D80, 02097210, 0209735C | [Capture](../game/title/capture.hpp) schedules bank D capture, texture copies and display changes. A forced capture can remain ready after an animation |
| 020975F4–020980DC | [Tile grid](../game/title/tile_grid.hpp) advances ripple, collapse, spin and press on 15 columns and 11 rows |
| 0209F9FC, 020197CC, 020381B0–02038284 | [Model view](../game/title/model_view.hpp) computes carousel centers, visibility, rotation, scale and position for each draw |

The additional comparisons exercise 1,600 dialog updates, 1,000 follow-up tasks, 1,152 completion and destination paths, 32 display restoration paths, 768 calibration frames and 1,280 gain slider frames. The calibration test seeds the peak history directly for levels 1–4 to exercise all 192 mask layouts. The dialog harness checks message IDs, sound order, stage transitions, pointer positions, blending and model visibility. It supplies synthetic storage results. The native tests also run through reward collection and a gain change followed by a return to the carousel.

The [ROM-free title replay](../tests/title_replay.hpp) exercises two paths into the opening movie. With no save, it confirms the initial selection. With a save, it rotates to slot zero, confirms the dialog and waits for a simulated write. Both paths run the real transition state machines in the portable code. The cartridge comparisons separately check 1,600 calibration replay frames, 1,535 roster cases, 1,612 grid frames, 757 capture steps, 1,469 model transforms, 640 independent projected touches and 684 touches with calculated centers.

## Sound

The game's requests, the music driver of the second processor and the sound hardware are recovered in four layers.

- [sound_archive.hpp](../game/sound/sound_archive.hpp) reads `Sound/sound_data.sdat`: 54 songs, the sets of effects, banks, waves and the streams of the battles.
- [sound_driver.hpp](../game/sound/sound_driver.hpp) is the driver of the second processor (037FEE78 to 038026D3): sixteen players with their tracks, and sixteen channels with envelopes, sweeps and vibrato.
- [sound_mixer.hpp](../game/sound/sound_mixer.hpp) is the hardware: waves of 8 and 16 bits, ADPCM, square waves and noise.
- [sound_library.hpp](../game/sound/sound_library.hpp) is what the game calls: nine handles, effects (0202752C), songs (020275C8), stopping and fading, volumes, and the one stream. Handle 0 holds the music. Each scene names the groups of banks that it needs in its row at 02073DE0.

The [driver comparison](../tests/sound_reference.py) plays all songs and all effects of the first set in the original's driver and compares the registers of all channels after each tick. In the scene comparisons both sides list every request, and [the harness](../tests/scene_harness.py) compares the lists after each frame. With `SOUNDS=list` it prints the differences and goes on.

## ARM9 overlay 1 — movies and map exits

[Movie](../game/story/movie.hpp) recovers the update at 020B0434, local fade and skip tasks at 020B1020–020B126C, and mono and stereo scheduling at 020B0868 and 020B056C. The three VXDS headers give 256 × 192, 24 frames per second and 48 kHz mono audio. The stereo branch is tested with synthetic packets. The scheduler prebuffers four frames, uses 128-sample blocks and permits a single skipped frame when the audio queue runs low. The [decoder](../game/story/movie_decoder.hpp) (02001CC8 and the fast code at 01FF8000) builds a picture of blocks of 16 × 16 that split down to 2 × 2. They are copied from one of the last three pictures or guessed from their neighbors, and corrected by a 4 × 4 transform. The sound is a voice codec with a filter of eight coefficients. The [comparison](../tests/movie_decoder_reference.py) decodes the films on both sides. The host supplies decoded packets and waits for device clocks.

| Saved scene | Clip | Completion |
| --- | --- | --- |
| 0 | Opening | Planet selection at 020B15CC |
| 17 | Demo, skippable with A or Start | Title at 02098A98 |
| 20 | In-game | Map at 02096E80, after setting scene 14, position and heading |
| Other | In-game | Resident fallback |

The [map frame](../game/map/scene.hpp) at 0209708C runs local tasks before camera and field passes, then schedules layer changes and buffer submission. [Map transitions](../game/map/transition.hpp) cover the exit switch at 02097244 and the music and display tail through 02097C40. The exit code and the saved scene ID are different fields. For example, exit 19 saves scene 20 and runs the in-game movie. Exit 4 saves scene 6 and selects the excavation descriptor at 02074C2C in overlay 5. Exits 3 and 11 wait out a counter, then call 02097CDC. Scripted encounters use ten map-specific presets. Map 157 enters the briefing at 020BEB3C, while the ordinary battle descriptor at 02074E48 enters overlay 4 at 02095998. Exit 20 uses a separate overlay 4 entry at 02095934.

[Movie tests](../tests/movie_reference.py) compare 1,956 frames with the original local task stack. [Map tests](../tests/map_reference.py) compare 3,072 exit cases, including callback order, display layer flags, buffer submission, saved pose, object records, encounter setup and deferred music. Map rendering and local tasks are stubbed for these tests.

### Planet selection

`arrangeBodies` in [planet_screen.hpp](../game/planets/planet_screen.hpp) (020B5728) has the radius, angle and parent of the ten bodies when the screen opens. Bodies 1 to 5 circle the sun, 6 and 7 are the moons of 5, and 9 circles 8, which stands apart. Event 0x269 tips body 9 over.

[Planet text](../game/planets/planet_text.hpp) binds ten screen actions to the resource, text and sprite libraries. 020B3408 centers the question and the two answers independently in a 208 by 48 panel. 020B35F8 and 020B3B54 draw descriptions into a 208 by 40 panel. 020B36F0 leaves missing landing places blank in the upload sequence. 020B3F30 changes the focused marker without calling template setup and places the name at its integer coordinates. [The comparison](../tests/planet_text_reference.py) matched 1,400 actions across seven rows, checking 20 sprite records, display flags, resource calls and layout arguments. Text rasterization and resource allocation were stubbed.

[Planet labels](../game/planets/planet_labels.hpp) reads the localized pack. File 0x7C7 holds seven 52-byte planet rows and 0x7C8 holds twelve 28-byte landing areas. The pairs at +44 and +22 respectively specify byte offsets and lengths in the shared descriptions file 0x7C9. The three signed area IDs at +48 use −1 for an empty slot. Messages 1246 through 1249 provide the instructions, question and two answers. The label host keeps one temporary panel and a persistent name buffer. Consume uploads before the next draw reuses the storage.

The [resident font renderer](../game/graphics/font.hpp) measures the longest line at 02021C3C and draws tiled 4bpp text at 02020E98. Each page is a 20 by 20 grid of glyphs. Sheet, advance and leading resource IDs come from 0206EEB4, 0206EEF4 and 0206EF34. The last page can have fewer than 400 valid entries. Font 2 omits the one-pixel gap and doubles the ink offset. Codes FFFA and FFFD substitute decimal numbers and names. FFFC draws an article in the previous ink followed by a name, but measurement skips that code entirely. The renderer bounds recursive substitutions at 16 levels for malformed input.

02021B98 measures the final line independently, restarting name and number substitutions after the last line break. [Randomized tests](../tests/font_reference.py) matched 1,200 buffers, longest and final line widths, line counts and ink changes. The [pack comparison](../tests/font_pack_reference.py) checks all 2,460 glyphs and widths on the seven US pages. It also matched 640 uploads across 16 ink values using the actual localized text and the ARM panel routines. The comparison intercepts resource lookup, allocation and transfers, leaving the ARM measurement and drawing code running. It checks tile bytes before display composition.

The landing effect at 020B46BC controls material alpha through 0202F310. [Material fields](../game/graphics/material_fields.hpp) reads and writes model data before the renderer applies material overrides. [The comparison](../tests/material_fields_reference.py) exercised 23 resident routines from 0202EEBC through 0202F458 and the overlay wrapper in 4,800 cases using synthetic model dictionaries, including empty batches and high input bits.

`Seq_SelPlanet` starts at 020B160C, runs its frame at 020B1D50 and ends at 020B1E70. [planet_selection.hpp](../game/planets/planet_selection.hpp) covers how the screen starts and what it leaves in the save. In between is a machine of 44 states, with handlers at 020D4D48 and an idle handler 44 at 020B5F38, in a planet object of 0x1FC8 bytes whose pointer is at 020D8F0C. [planet_screen.hpp](../game/planets/planet_screen.hpp) recovers the input and motion that the states share.

The fields that planet_selection.hpp names by their use on exit are bodies and places. +0x1F98 (`mode` there) is the focused body, +0x1F9A (`planet`) is the body that the ship is at, +0x1F9C is the chosen landing place and +0x1F9E (`column`) is the place the ship is at. The screen's planets 3, 2, 1, 4, 5, 9 and 8 are body numbers. Body 0 is the sun, bodies 6 and 7 are moons of planet 5, and 020BBCBC gives each other body its row in the table of places.

- **Bodies (020B5C6C).** Ten bodies of 64 bytes at object+0x13C circle their parent's position, or a fixed centre, at their radius and angle. The ship (object+0x1EB0) and three place markers (+0x3BC, +0x3FC, +0x43C) are bodies too. Setting a parent (020B5948) places the body at once, still at its old angle.
- **Buttons (020B92F4).** In four layouts, the buttons in sprite slots 33 to 36 and the title in slot 30 slide toward their places. Each frame covers the distance left divided by half the frames left (020BE080, at least 1).
- **Choosing a planet (020BBB00).** A tap within 16 × 8 of a body's place on the screen focuses it if its planet is open. 020B4E68 opens a planet when any of its places is open, except that row 6 closes again with flag 230 set and 238 clear. The row changes (020BBD34), and the markers move around the new planet (020BBDCC). The markers circle at the row's radius from 020D4DFC. On planet 5 the last two sit on the moons instead. A tap elsewhere hits the zoom buttons in slots 31 and 32.
- **Turning a planet (020BAD8C, 020BAB04).** A stroke of 10 pixels turns the focused planet to the next or previous open landing place, a third of a turn each (020D4E18). Coming round past the last place takes a full turn and 128 frames instead of 32. Planet 5 turns once around instead, and its moons circle along while it turns unless flag 194 is set without 206. With 194 and without 206 the moons circle on their own every frame (020BAA7C), and the ship turns with planet 5 (020BA9F8).
- **Choosing a place (020BA8D0).** A tap on one of the three place buttons (12 × 12) or their labels (52 × 20) chooses that place if the row has one there. The location codes are at 020D4E44. The chosen label then blinks five times, five frames off and five on (020BDCB4), before the question opens in state 6.
- **Closing in (020BB224).** The camera's eye and target close in on the focused planet over the timer while the screen darkens one step a frame, down to −16 (020BDE4C). Phase 0 then shows the text. Phase 3 lightens the screen again (020BDE08) and slides the panel in once it is back to 0.
- **The panel (020BB520).** Nine sprites (slots 19, 20 and 23 to 29) slide toward their places in or out, over half the frames left in +0x1FB6. Two offsets (+0x1F7C and +0x1F80) scroll toward 0, or toward −255 × 4096 when the panel goes out. They are written as the vertical scroll of layers 1 and 2 of the main screen (background state at 020847FC) and layers 0 and 1 of the sub screen (02084A1C). A layer whose mode is 1 to 4 is marked to be sent again.
- **The question (020B97C4).** Yes sits at (64, 154) and No at (152, 154), each 32 × 26. Left, Right and a tap on the answer that the cursor is not on only move the cursor. B or the planet button goes back to state 3. No goes back to state 2; only a tapped No resets the text. Yes on the place the ship is at ends the screen in state 44. Another place on the same planet goes to state 7 for 64 frames. Another planet also plans the flight (020BA258) and turns the ship toward it (020B9C90). The flight takes 64 frames if the distance (020393FC) is at least 2,048,000, otherwise 32.
- **The flight (020BA264, through 020BA258).** The path at object+0x47C is a cubic Bézier curve of one point per frame, from the ship's planet to the focused one. Each control point lies half the distance toward the other end, turned about the vertical by a fixed angle: sine table entries 3753 and 1137, through 02038CEC and 02023954. The weights are rounded products of t and 1 − t in steps of 4096 / length. The last point is the focused planet itself. Every point but the last gets the distance and heading to the next.
- **Orbits (020BDE90).** `drawOrbits` draws the orbits of the ten bodies straight into the geometry engine, under the camera as the trail does. Each orbit is 64 thin triangles around the parent's place, or the body's centre if it has no parent, scaled to the body's radius, with polygon attributes 0x3F1000D0. Each vertex comes straight from the sine table. The colour is blue at full with red and green at the glow (+0x1FC0). The glow rises to 31, then falls back to 0 (+0x1FC1 set while it falls). The states leave it to the host's `drawOrbits` callback, which the game wires to this function.
- **On the surface (020B5AB8).** A marker or the ship sits on its planet. The point (0, 0, 4096) is turned by the planet's roll about Z, then by the body's angle plus the planet's shown spin about Y, then by the body's tilt about X. The point is scaled to the body's radius from the planet's centre. The turns are 4x4 matrices (02038D10, 02038CEC and 02038CC8), multiplied by 02038D34 with 64-bit sums shifted down by 12. The point goes through 02023954, which rounds each product. The comparison runs it on both sides instead of stubbing it, in every state that places the markers or the ship.
- **Place labels (020BD804, 020BD958).** `placeLabels` puts each place's dot (sprites 0 to 2) at its marker's point on the screen less 4. It puts its label (sprites 11 to 13) 4 to the right and 20 up. It then hides both for a place that is closed, and for one on the far side of its planet that has a place number. Far side means the marker's offset from the planet, dotted with the line of sight (0203987C, rounded), is not negative. The game always gives the markers a planet, so the comparison does too, and runs this on both sides.
- **The beacon (020B5968).** `alignBeacon` keeps the beacon with the ship's model on its planet. Its centre is turned by the planet's roll about Z, with each row scaled by model 2's size (02039058, truncating). It is then turned by the beacon's angle plus the planet's shown spin about Y and set from the planet's place. The landing's shake runs it through the host's `alignBeacon` callback. The comparison runs it on both sides.
- **Flying (020B9CDC).** Most of this function draws the path as a trail of quads, writing straight to the geometry engine (`drawTrail`). While flying, the trail covers the points the ship has passed and ends in an arrow (scale 24,576 by 8,192). Otherwise it covers the points still to come. For each point it pushes a matrix and loads the camera's 4x3 matrix from 0208CFBC (0203BBD0). It then moves to the point and turns to the point's heading (0203C280, a 3x3 multiply). The quad is scaled to the point's distance and coloured red with green rising and blue falling along the path. Its far corner turns by the change of heading from the point before. The polygon attributes are 0x3F1E00C1. The last step moves the ship on one point of the path every third frame on a flight of 32 points, and every other frame otherwise. It stops at the last point. A run of 3,000 random drawings of the trail and the orbits (2,029 and 971) matched all 5,991,941 writes to the geometry engine and the state after. The FIFO's 16 addresses count as one.
- **The system (020BCDF4).** In state 0 the camera closes on the inner planets (+0x1F68 set) or the outer ones over the timer. +0x1F5C picks a higher view of each. A button to switch views shows only while an outer planet, row 5 or 6 (bodies 9 and 8), is open. That test is kept in +0x1F6C. When the timer runs out, phase 4 becomes 5, which shows the text. Phase 4 darkens the screen, and phase 6 lightens it again.
- **Names (020BD46C).** Each open planet's label (slots 3 to 9) sits 8 pixels above its place on the screen. For 180 frames after a planet is picked, its name shows in slot 10, and a tap on the name enters the planet. The back button (020B96EC) or B leaves through state 4.
- **States 0 to 43.** The states call these pieces each frame; the models, orbit lines and projection are left to the host.
  - State 0 (020B919C) shows the whole system. The planets spin except the moons and planet 5, and planet 9 stops once flag 617 is set.
  - State 1 (020B9174) blinks the name five times. Then the planet opens at its first place in state 2. Entering planet 5 also resets its moons (020B56E4).
  - State 7 (020B8AC0) slides the panel and buttons away and darkens the screen. A flight within the planet then goes to state 31, or 34 on planet 5. A flight to another planet starts in state 8 (020BCCA4).
  - State 8 (020B8A0C) lightens the screen over the system. The ship flies the path with the trail ahead, then goes to state 9.
  - State 9 (020B89C8) flies the path again with the trail behind and goes to state 10.
  - State 10 (020B89B0, 020BCA54) brings the camera in behind the ship over the timer, 10 units up, looking at the next to last point. The way back is the normalised vector from the ship to the path's end, with x and z negated. During the last 32 frames the other bodies fade, and the alpha in +0x1FBE drops once for each body drawn (020BCD60). Then the screen goes to state 11 for 64 frames.
  - State 11 (020B8998, 020BC7F8) swings the camera 9 times as far back, turned by sine entry 4039, 1.5 units up, looking at the last point. Then it goes to state 12 with music 48 once flag 228 is set, otherwise 43.
  - The arrival cameras divide by the frames left (at least 1), not half of them.
  - State 12 (020B8960, 020BC43C) lands the ship for the frames in +0x1FA0, then goes to state 13. Three values creep up by 32.768 until they pass 1024; that sum is done in doubles through 0205CB34 and truncated by 0205CE4C. While +0x1F48 is positive, model 2 sits at the ship with a random offset of up to ±199 in each axis (02007A88). Model 14 follows it. Without flag 228 the texts brighten and two counters run down, one of them through 0205D374, a double subtraction of 2048. With the flag set, two glow models swap while +0x1F4C counts down.
  - State 13 (020B893C, 020BC310) keeps shaking while +0x1FA0 counts down, and plays the planet's music again at 60. It then sets the ship's speed (+0x1F48) to 6144 and goes to state 14 for 64 frames. The sound is 44, or with flag 228 it stops 48 and plays 57 (020BC3F4 sets the counters).
  - State 14 (020B863C) runs the ship on along its facing at half that speed while model 2 shrinks to 40: 81 a frame, or 204 with flag 228. After 60 frames it resets the scene for the close-up of the planet in state 15. The planet's model sits at (450560, 0, 860160) at the size from 020CA434, which is half for planet 4. On planet 5 the moons sit there too.
  - State 15 (020B843C) runs the ship at the camera. Once it passes the eye's depth, the ship is at the planet and place it chose, and state 16 follows with the timer at 128. Planet 5 at flag 194 without 196 instead asks for story event 196 (020B2770, which keeps the first request in +0x1FAA and sets +0x1F60) and goes to state 20. Planet 8 at flag 228 without 229 goes to state 24.
  - State 16 (020B825C) shrinks the ship by 61 a frame while it rolls. It turns 182 a frame while the timer runs (020BC200) and slows by 40 a frame while its speed is above 409. Then the screen ends, stopping sound 44, or 57 with flag 228.
  - State 17 (020B8054), where the story entries begin, sets the scene up in one frame. It places the bodies, plans a flight of 32 points, faces the ship to the focused planet and puts that planet's model at the close-up place at size 65536. It then goes to state 18 with sound 44.
  - State 18 (020B7F18) runs the ship on for 150 frames, then goes to state 19. At story event 152 it asks to leave for that event.
  - State 19 (020B7D98) does nothing while a story event is pending. Otherwise it plays sound 44 once (+0x1F70) and runs the ship at the camera until it passes the eye, then arrives as in state 15. State 20 (020B7D88) goes straight to state 21.
  - States 21 to 23 end a story visit. State 21 (020B7D28) shakes the ship harder (800) until the story event is over, then goes to state 22. State 22 (020B7BB8) leaves as state 16 does but rolls 1,456 a frame. State 23 (020B7B78) ends the screen once no event is pending.
  - States 24 to 27 are planet 8's scene at flag 228. State 24 (020B7A34) turns the ship away for 20 frames and waits until frame 50. State 25 (020B7980) swings the eye to the ship's side over 80 frames, then asks for story event 229. State 26 (020B7954) waits for the event to end. State 27 (020B7904) raises +0x1F4C by 1,228 a frame to 2,048, then goes to state 28 for 30 frames.
  - States 28 to 31 take the ship from planet 8 to planet 9. State 28 (020B769C) turns the ship back 546 a frame while the timer runs (020B77F4), shrinks it to 40 and rolls it, with the eye 122,880 to its side (020B7794). State 29 (020B7628) waits 64 frames, then sets planet 9's model to 8192. State 30 (020B7450) grows the ship back and unrolls it. After 128 frames it moves to planet 9's close-up (state 15 as the focused planet, from planet 8 on row 5). Planet 8 goes back to 16384 and planet 9's model fades to 31. State 31 (020B741C) darkens the other screen (02084798+0x30) while the other bodies fade, then goes to state 32.
  - States 32 and 33 leave planet 9. State 32 (020B72D4) puts the focused planet's model back at the centre at size 4,096. The ship waits at the centre at size 40, and the eye looks on from (40,960, 0, 20,480) while the other screen lightens. It then goes to state 33 with the sounds of state 13. State 33 (020B70B0) flies the ship out at speed 1,024. The ship turns after frame 25, faster from 31 to 43, grows to 1,024 from frame 41 to 59 and shrinks after frame 110. After 150 frames the screen ends at the planet and place chosen.
  - States 34 and 35 do the same beside planet 5. State 34 (020B7014) darkens the other screen while the bodies fade and the ship stays on its planet. It then goes to state 35 if a planet is current, 36 if none is, or 37 if no place is chosen. State 35 (020B6E14) puts planet 5 and its moons at the centre. The ship sits on one side or the other (current 1 at 0xC004, or 2 at 0x3FFC) at its size in body +0x24. The other screen lightens, then state 38 follows. Unless flag 206 is set, planet 5 and model 0 turn back 182 a frame (020BAA3C).
  - State 36 (020B68D4) is state 35 with no planet current. The ship sits at the centre facing 0xC004, and the eye looks on from (-73,728, 0, -/+20,480) depending on the chosen place. It then goes to state 40. State 37 (020B62AC) is state 35 with state 42 next.
  - State 38 (020B6C48) flies the ship off planet 5 at speed 1,024. It grows by 409 a frame up to 512 and turns after frame 30. After 150 frames the eye moves 102,400 to the side of the current planet, and state 39 follows. State 42 (020B60E0) is the same with state 43 next.
  - State 39 (020B6AA4) turns the ship 182 a frame for 60 frames, then shrinks it by 40 a frame. When it is gone the screen ends at the planet and place chosen. State 43 (020B5F3C) turns 364 a frame.
  - State 40 (020B66C0) flies the ship off the centre at speed 1,024. It grows by 40 a frame up to 512 and turns toward the chosen place's side after frame 20. After 130 frames the eye moves to (49,152, -4,096, -/+61,440), and state 41 follows. State 41 (020B64AC) turns harder for 60 frames while the eye slides 409 a frame. After 100 frames the screen ends.
- **Models.** The scene at object+0x998 is a row of model records of 252 bytes each. Each record has a mode at +0, three angles at +0xA, a scale at +0x10 and a position at +0x40. Record 1 is the ship at its planet and record 2 the ship in flight. Record 3 is the sun, which turns 182 a frame. Records 4 to 13 are the bodies, and record 14 goes to the body at +0x1EF0 when a flight starts. At that point model 2 takes the ship's place and pose at full size, and model 1 shrinks to nothing; zooming in on a planet grows it back to 1024.
  - State 2 (020B8ED4) keeps the camera close. Once the timer is out and nothing slides, strokes turn the planet and a tap on a place goes to state 5. The planet button or B goes to state 3.
  - State 3 (020B8E34) slides the panel out while the planet button blinks. After five blinks it goes back to the planets in state 0.
  - State 4 (020B8E1C) blinks the back button five times and ends the screen.
  - State 5 (020B8D84) blinks the chosen place and opens the question.
  - State 6 (020B8CA0) puts the hand on Yes (52, 164) or No (156, 164) and asks.

- **Start (020B1760).** The high four bits of the map's location code (save+0x874) choose the first planet. The screen numbers the save's planets 1 to 7 as 3, 2, 1, 4, 5, 9 and 8. 020B198C finds the code in the 7 × 3 table at 020D4E44, the landing places of each planet, and keeps its row and column. Code 0x2200 has no cell and points at the first place of the second row. The screen then remembers whether it was entered from scene 0 and enters scene 12.
- **Story entries.** At event 152 the screen opens in state 17 with planet 3 and mode 2. At event 618 it opens in state 17 with planet 2 and mode 3. Any other event starts in state 0.
- **End (020B1E70).** If the screen was entered from scene 0 it returns there, otherwise it stays in scene 12. Without flag 153 the event becomes 153. Event 618 puts the player in scene 14 at flags 0x1100, position (0xA0000, 0, −0x50000). Flag 196 without 197 sets event 197, and flag 229 without 230 sets event 230. If the player chose in mode 1 (object +0x1F98 and +0x1F9C both 1) and flag 240 is clear, the event becomes 10 and flag 621 is set. These checks run in this order, so a later check overrides an earlier event.

The [whole screen](../game/planets/planet_scene.hpp) runs in the app. [Its test](../tests/planet_scene_reference.py) plays the original scene with the cartridge's files and compares the 3D commands, video memory, sprites and registers of every frame: looking at the system and leaving, opening a planet, going back, the first arrival with its conversation, another conversation at the start, the late ship, and a whole journey to another planet with the state it leaves. Found on the way: 020B5EF4 copies the ship's position to model 1 after every state, the beacon's parent is the ship (020B5948), 020B2888 captures one frame of the 3D layer for the other screen, and 0202D180 turns a joint to the viewer through the camera's inverse when the camera is part of the projection matrix.

[Planet selection tests](../tests/planet_selection_reference.py) call 020B1760, the dispatch at the end of 020B160C and 020B1E70 with heap, model and screen calls stubbed. They matched 4,000 entries, 210 story starts and 6,000 exits, 4,041 of which changed the event.

[Planet screen tests](../tests/planet_screen_reference.py) call each of these functions on a random planet object, with the pen, keys, sounds, story flags, text and flight planning stubbed. The flight's drawing runs for real. They matched 30,000 calls in one run:

- 960 bodies placed and 983 button slides;
- 3,017 questions, which ended in states 2, 3, 6, 7 and 44;
- 3,076 turns of a planet, 1,952 of planet 5, and 981 turns of the ship with planet 5 and 995 of the moons;
- 2,975 frames of closing in, 13 of which brought the panel in;
- 2,006 blinks, 1,144 of which opened the question;
- 2,963 taps on the place buttons, with 544 hits;
- 3,978 taps on the system, which focused a planet 563 times and switched views 564 times;
- 1,993 flights planned, of 1 to 64 points, 2,093 frames of flying and 2,028 frames of the panel sliding.

A later run of 40,000 calls, with the states added, matched 32,659 frames of all 44 states, 0 to 43. The sizes of the bodies' models, body +0x24 and model 0 were compared too. These covered every way out of them: 0 to 1 and 4, 1 to 2, 2 to 3 and 5, 3 to 0, 4 to 44, 5 to 6, 6 to 2, 3, 7 and 44, 7 to 8, 31 and 34, 8 to 9, 9 to 10, 10 to 11, 11 to 12, 12 to 13, 13 to 14, 14 to 15, 15 to 16, 20 and 24, 16 to 44, 17 to 18, 18 to 19, 19 to 16, 20 to 21, 21 to 22, 22 and 23 to 44, each of 24 to 29 to the next, 30 to 15, 31 to 32, 32 to 33, 33 to 44, 34 to 35, 36 and 37, 35 to 38, 36 to 40, 37 to 42, 38 to 39, 39 to 44, 40 to 41, 41 to 44, 42 to 43, and 43 to 44. The harness answers the random generator with 3, 10, 17 and so on below each limit.

## Field updates and messages

The [local tasks](../game/map/tasks.hpp) fade in, service events and fade out. The initial transition checks the sum of both screens before each brightness step. The exit task checks the previous top brightness alone. Request 3 sets a 96-tick delay that the exit switch consumes once the local stack reaches its root. Request 11 shares the switch entry but does not set that delay here.

The [map camera](../game/map/camera.hpp) runs before the object list. A follow update rounds negative deltas down. A scripted pan divides by the remaining time and rounds toward zero. The two frusta use different vertical offsets. During the battle approach the camera distance tends toward four.

The resident [object list](../game/core/object_list.hpp) handles creation order and slot reuse. It inserts newly queued objects in descending priority, newest first within a batch of equal priority. A false update result suppresses drawing immediately. Destruction and recycling occur on the next update. Handles include a generation counter. The portable list safely recycles an exhausted pool. The original free-list tail can alias a live slot on exhaustion, so the comparison uses a pool with spare capacity.

The [player task](../game/map/player.hpp) feeds its final pose back to the field. A direction step is 8,190 angle units. Acceleration and braking use the previous speed and can overshoot for a frame. The game normalizes diagonal movement to 2,896 per axis. For an unrecognized slide direction the original leaves its scratch vector untouched. The portable version uses zero displacement, and the comparison clears that vector. X and L request exits 9 and 29 under the field's scene, event and progress conditions. Contact tests use the first enabled [trigger](../game/map/triggers.hpp) crossed by a unit segment in front of the player.

Scripted walks (0209DF44, 0209E000 and 0209EA6C) interpolate each axis over the remaining ticks and finish on the next update. The player can borrow a [ground mesh](../game/map/ground.hpp) through `Player::ground`. Keep it alive while bound. The resolver at 0209F0EC checks region faces in order, handles overlapping surfaces and retries after edge correction. Surface effects include slope tilt and transfers. The departure path is selected before rewriting the destination. Without a mesh the host handles ground resolution.

[Archive selection](../game/map/archive.hpp) at 020957E0 ignores the bottom three location bits. Planet 8 restores the saved display location and sets status 88. The room handlers at 0209B9DC then choose a directory entry and a byte at 020D8DE0 from progress flags. For input 7310 (hex), the cartridge resolves P4A2a and calls the same handler as 1100, even though P7A3c exists. Whether gameplay reaches this input is unknown.

[Room encounters](../game/map/encounter.hpp) use the nested archive at 0209B86C and 0209C1E8. The header selects a ground variant and enables the spawn table. Each symbol has eight enemy choices. A group draw replaces the entire lineup, including earlier individual draws. Contact at 020A70B4 uses both distance and vertical separation, requests battle 3 and starts music 41. The symbol tests supply ground and model offsets through the host.

Pass the decompressed room directory to `Triggers::load` (020AD128). The trigger section follows the optional blocks indicated by header bits 4, 1 and 0. Each 52-byte record provides segment endpoints, an impulse, an event, flags and two progress conditions. A missing enable condition activates the trigger initially. The regular refresh pass then applies progress and event state.

`Scene::loadRoom` builds the ground mesh, [room actors](../game/map/actors.hpp), triggers and encounter list from an archive entry. The caller keeps the angle table alive. Actor records at 0209BB58 expand to 96 bytes and retain a variable number of event arguments. Object creation at 02098FA0 passes either a resource slot or the resolved model ID, depending on the constructor. The first actor within the A-button box at 0209FD64 consumes the press even if its redirect fails. Normal and special actors turn and queue dialogue at 020A9A2C and 020AADCC. Scripted movement at 020A9C8C runs during dialogue. Normal roaming at 020A9D5C and special movement at 020AAF50 pause while the field is scripted. The host still handles rendering and screen projection. The event of an actor never changes: the index at +0x76 is only ever set to zero, and only the room loader fills the argument table.

The large actors are the [bosses](../game/map/boss_figure.hpp) that stand on the map before and after their battles (020AF86C, 020AF41C). Models 35 to 41 are the enemies B101 to B701. A boss fades in within 25 units of the player. After a won battle the [return from battle](../game/map/transition.hpp) at 020983C8 sets a story flag and starts the boss event. The figure then vanishes, black first and then transparent, or plays its collapse. Only B501 leaves a body behind, which stays there afterwards. The next story event waits until this is over. After a lost battle the same function restores the player's health and moves the player home instead. Give the scene `bossFiles` before loading a room, and call `returnFromBattle` first. The app draws the bosses. The [field test](../tests/map_scene_reference.py) stands next to each of them after its battle. The original draws the body of B501 at the corner of the map for one frame; with "Steady characters" the app does not. Until battles run, `Engine::skip` counts them as won.

Most rooms are a chain of strips that [roll over a horizon](../game/map/rolling_floor.hpp). The strip of the player and the next one lie flat, the one after that rises while the player walks, and all others hang down by five degrees each (0209B5AC). Positions in the game are those of the flat map. 020AB770 works out where an object has to be drawn. 52 of the 180 rooms are not cut into strips.

At 02099110 a draw within ten units of the player consumes a slot without placing a symbol. A saved count reuses positions. Type 4 has a separate placement pass and starts exit 20 within four units. Its enemy selection stops at the first empty draw after slot one. Constructors 020A7C8C and 020A82B8 cast up from zero before probing down and share the previous ray output on a retry. The portable random placement loop returns failure after 4,096 draws to guard against a stalled host generator.

[FieldMsg](../game/map/message.hpp) has 27 steps on the field and 14 in scene 12. Its 48-block wipe uses four timing patterns and four reflections. The outgoing callback restores the field display, refreshes trigger conditions and can start a 32-frame walk away from the contact. Insert the player when the field setup calls 0200A60C with descriptor 020C89B8.

To enable [field commands](../game/map/commands.hpp), set `Scene::scripts` to an `EventScripts` view of overlay 1 and the localized pack with its ARM9 offset table at 0205F8B8. Keep these buffers alive. The loader at 020C0104 looks up the event in the permutation at 020D2558 and decompresses the selected file using BIOS SWI 14. All 627 files expand to a combined 61,288 bytes. The comparison executes the original loader with resource, allocation and BIOS services intercepted. A separate Python implementation supplies the BIOS output.

The dispatcher at 020C12C4 indexes the phase table at 020D5AD0 using the low half of the command word. An immediate result can dispatch another phase or command in the same frame. Commands 15, 16, 21 and 43 can replace the script, setting the previous event bit in the save at +8. Command 33 marks the event complete, requests battle and stores event + 1 as the map ID. This explains the link from event 156 to the map 157 briefing. Commands 49, 50 and 54 read movement records from overlay 1. Command 51 changes shade while 17 and 18 write the top brightness shadow.

The child Spectrobe on the map is [partner.hpp](../game/map/partner.hpp), the object whose frame is 020A1CC4.

- It walks to the places where the player was, one every 8 or 16 frames, and drops a place once it is within two tiles. Without one it looks at the player. Its speed grows by 42 a frame to 337, or by 84 to 675 while the player runs, and falls by 135. On slopes it moves half as fast again.
- 020D4354 has a routine for each of the 22 bodies. They all choose one of eight directions (020A69E4) and a clip that stands, walks or searches. Six of them move now and then while they stand, with two chances in twenty whenever the resting clip comes to its mark.
- Some searches are a single clip, some have a beginning, a loop and an ending that has to finish before the partner walks on. Body 1 digs in seven steps. It also stops the search sound on every frame without a search.
- Holding the pen on the partner, or R, draws the circle that starts the search (020A2278).

The [comparison](../tests/partner_reference.py) matched 360,000 frames over all 22 bodies, with the ground, the random numbers, the pen and the partner's place on the screen as inputs. Loading its model (020A6DF8) is not recovered.

The rooms' extra models are in [scenery.hpp](../game/map/scenery.hpp): the beam that takes the player away, the rings around it and the older device. The tables at 020D4764 name three routines for each room.

- Event 228 replaces the devices with the rings and their beam in most rooms. Some rooms only have a beam, some only hide parts of their own model.
- The beam opens in its last ten frames. The rolling floor moves it the wrong way along z, because the original subtracts that offset.
- A device looks for its ground 25 tiles behind the place where it stands. Room 3300 frees its rings but not the memory of its beam.

Its [comparison](../tests/scenery_reference.py) matched 24,000 visits to 57 rooms with 358,980 updates, and the hook that hides materials over 384 combinations.

[The weather](../game/map/weather.hpp) is up to 150 small models that drift past the camera. The list at 020D4738 has rain, sparks, spores and sand. All but the rain begin again once they leave a box around the player, or around the camera's target for the spores. Rain begins again at the ground. Event 0x261 raises the spores from 50 to 150.

[actor_view.hpp](../game/map/actor_view.hpp) draws the people of the map. They fade over 31 frames beyond 25 tiles, and those far behind the player change their clip on the other half of the frames. The [comparison](../tests/weather_reference.py) of both matched 19,425 updates and 3,600 starts of the weather and 216,000 frames of actors.

[arrival.hpp](../game/map/arrival.hpp) says where the player and the partner stand when the map begins (020A0094, 020A6B34). It depends on the scene before the map:

- From another room, the player stands in the first face of the ground with the entrance's number, between its first corner and the middle of the other side.
- From menus the place comes from the save. The shop and two battles also bring back the camera.
- After the ship and at some points of the story there are fixed places, and the partner waits beside the ship in nine parts of the story.
- 0209EFB8 then puts the player on the ground. Where no ground covers the place, the original adds an old number from the stack, which the reconstruction leaves out.

The [comparison](../tests/arrival_reference.py) matched 11,757 arrivals on the 73 grounds. The other 6,243 random places had no ground.

[buried.hpp](../game/map/buried.hpp) fills a room with things to find (0209BD8C). Each place names up to four kinds, and a random one is taken. After most screens they come back from the list at save+0xB8, which has room for 99. The [comparison](../tests/buried_reference.py) matched the items of all 112 rooms that have some, with random kinds, and the models that show them.

The shade itself is [shade.hpp](../game/map/shade.hpp). 0209A6E4 shows it (map+0x4838 = 1) and sets the alpha it eases toward (+0x4892). The callers are `changeShade` (020C1AE8) and the screen changes that wrap other scenes' scripts (the table at 020D5A64). While it is shown, 0209A70C draws it straight into the geometry engine, under the camera matrix (0208CFBC):
- It moves two units from the camera's eye (+204) toward the point the camera looks at (+216). The way is made a unit long (02039638), then doubled (02039484, truncating).
- It turns by the map's angle in degrees (+0x63A, 182 units a degree). The matrix gets the sine of minus the angle, and 65,536 less the cosine. At angle 0 the sine's entry is one past the table, where the next table starts with 0.
- It is scaled by 64 and drawn as one dark grey quad (colour 0x842) at its alpha (+0x4894). The alpha then moves one step toward the target.

[Its comparison](../tests/map_shade_reference.py) matched 20,000 frames, half of them shown through 0209A6E4: 12,002 drawn with 504,084 writes to the geometry engine, 7,998 hidden, and 11,604 with the alpha easing.

Commands 0 and 1 share the table at 020D59BC. The first two frames close the previous window and prepare its replacement. On the third frame, 020C6010 selects the text resource from 020D2F24 and indexes the language table at 020D56D0. Each offset counts 16-bit codes. The borrowed view from `EventScripts::line` excludes the FFFF terminator and retains control codes. The US pack has 1,457 indexed lines across 392 files. Some files also contain unindexed strings.

The remaining phases run natively. Window mode 3 and positioned windows skip phases 4, 6 and 16, which show the portrait and its name plate. In other modes the host draws them, and the name plate appears once per portrait per scene (context + 80). Phase 7 sizes the arrow from the *first* line of the event file, because 020C3928 measures from the file pointer rather than the current line. Phase 9 sets the typing voice: 0 in mode 3, otherwise the table at 020CEA9C indexed by portrait. Positioned windows keep the voice from their layout word.

The typewriter at 020C5CF4 reads one code per call. A glyph advances x by the offset in files 0x7B4/0x7B6, draws, then advances by the width in files 0x7A5/0x7A7 plus one pixel. Page and index come from dividing by 400. Each glyph or control code adds two to the command counter, and x is clamped to 240. FFFE returns to the window margin, moves down 16 pixels and waits the text delay plus six frames, unless the next two codes are both 255. FFFF ends the line. Codes FFDx draw in place and FFFB draws FFD2. Any other control code ends the whole script, unless the player is skipping. Voices 1 and 2 play sounds 9 and 10 on every other glyph.

Pressing A in a window with a frame types the rest of the line in the same frame. Skipping stops the voice once and plays sound 2. After the text is released the scene counts down 26 frames, waits for A, hides the arrow and closes the window. Window commands reset the text position. The two-word skip at 020C19CC resets the delay and skip flag, and so do script loads.

`game/map/portraits.hpp` covers the two portrait slots. Each slot is a 60-byte record starting at context +0xE5C: id, expression, talking flag, a talk override, a flip flag and a 20.12 position. The image handle is stored at +0xE48 and the slot owns object palettes 8 + 4 × slot. Portraits 1–8 take their images and palettes from the tables at 020CEB2C and 020CEB50. Animations are indexed at 020D5788 by twice the expression, plus one while the character is talking.

| Command | Sequence |
| --- | --- |
| 25 | A silhouette in palette 44 slides from x = 128 for 15 frames. The portrait enters at x = 64 (side 1, flipped) or 192 (side 2) with white palette 9, then fades in over 16 frames. |
| 47 | The silhouette appears but stays put. The portrait enters at 10% scale, widens over 6 frames, then grows taller over 5, then fades in as command 25 does. |
| 26 | Clears the name plate, fades the portrait to white over 16 frames, then frees its slot. |
| 3 | Loads the portrait with its stored palette (or reuses its slot), sets the expression and side, then slides it from x = −64 to 64 (side 1, flipped) or from 320 to 192. |
| 4 | Clears the name plate and the shake timer at +0xED4 + 16 × slot. The portrait slides off its own side and its slot is freed. Only a portrait at x = 64 leaves to the left. |
| 2 | Sets the expression and restarts the animation without moving the portrait. |
| 5 | Turns the portrait round. Its width falls through 90%, 80%, … 10% (step × 4096 / 10). At zero width it takes the new expression, restarts the animation and flips, then widens back over 10 frames. |
| 11 | Sets the expression and starts a jitter shake (kind 1) for the frames in the argument's high half. A length byte of 0 means for ever and 255 stops the shake. The clock starts at a random value below 5 units. |
| 6 | Clears the name plate and walks the portrait to x = 64 (side 1) or 192 (side 2), snapping once within one step. Other sides read an uninitialised register in 020C4D60. |
| 48 | Fades to white as command 26 does and restores the stored palette. Then it scales height through 100/85/40/5% and width through 100/85/45/20/5% at 10% height, and frees the slot. Its restore step frees the fade buffer a second time. |
| 35 | Sets the talk override at +0xE64 (1 talking, 2 quiet) and applies it to the talking flag. In a framed window it also restarts the animation. |

The fades decompress the stored palette and mix each channel *c* with white using (*c* × *w* + 31 × (255 − *w*)) / 255. Fading in uses *w* = 17 × frame and fading out uses 255 − 17 × frame. Commands 25 and 47 skip a portrait that is already on screen. Commands 26 and 4 skip one that is absent. For an absent portrait, command 4 first clears the unrelated halfword at +0xEC4. Slides move 7 pixels per frame, from the speed that 020C6B4C stores at +0xE50. A side other than 1 or 2 never finishes command 3's slide. The slide reads 15 offsets from a 12-entry stack copy of 020CF27C. Its last three frames therefore position the silhouette from unrelated stack words, and the native version holds the final offset instead.

When the window is neither mode 3 nor positioned, dialogue drives the speaker's portrait. Phase 3 sets the talking flag through 020C6FE4, which honours the override at +0xE64. Phases 4 and 16 restart the sprite's animation at its position and reset its scale, and phase 11 clears the flag. The name plate at phase 6 is keyed by portrait id.

After every dispatch, 020C532C updates both slots. A shaking portrait counts down (0xFFFF never does) and, on half of the frames, advances a 20.12 clock by a random 0–4 units. Kind 0 wraps the clock at 6 units and kind 2 at 19. 020C7EE0 then writes the sprite position: the portrait's position divided by 4096 with truncation, plus an offset. Kinds 0 and 2 take the offset from the tables at 020CF39C and 020D1B5C. Kind 1 picks a new jitter from rand(3) − 2 horizontally and rand(3) vertically whenever its clock reaches one unit, then resets the clock. That jitter lives in globals at 020D8F14/18 shared by both slots. Freeing a slot leaves its shake fields behind. The replay runs the real updater and placement and compares both sprite positions every frame.

Commands 24 and 36 share the 16 phases at 020D592C, a two-option prompt. The control word selects a line whose question is followed in the same text file by two option strings, each ended by FFFF. The typewriter reads straight through the file, never stopping at the line boundary. After the question, 020C3594 measures both options. It places the first at inset × 8 + 32 plus half the spare room of (width − 6) × 8 pixels, one row lower, and the second 20 pixels after the first ends. The arrow sits 8 pixels left of an option (+0xF30/+0xF34). The touch bounds at +0xDD2..+0xDDE are stored relative to the window. After 26 frames, phase 15 (020C3184) clears the window's frame flag and waits:

- Left or right plays sound 1 and switches the option.
- In positioned windows, touching the other option selects it and touching the current one confirms.
- A confirms. Sound 2 plays, the window closes and 020C380C completes the current event before loading the next. The low half of the argument names the event for the first option and the high half the second.

The argument's low byte also names the portrait whose talking flag is set, and its top byte the expression that command 2's handler applies at phases 4 and 8. Neither field is separate from the event numbers.

Command 40 (020C25B4) takes one item, and the top nibble of its argument selects the store. Kind 0 decrements battle item *n* − 47 in the inventory at save+0x1554 if any are left. Kind 1 decrements counter *n* − 1 of the 72 at save+0x1504, and halts through 02041C90 if it is already zero. Kind 2 would remove entry *n* from a save list through 02012930, but no script uses it.

Command 30 (020C26F4) is the matching gift. Battle items have no limit and counters stop at 128. Kind 3 sets bit *n* of the 64-bit set at save+0x154C. Kind 2 adds a fossil to the 99 four-byte records at save+0x12E8, the list that WakeUp chooses from. The extra argument's low two bits *v* give flag bit 0 = (*v* ≠ 0) and bits 2–3 = *v* − 1. 020127E8 builds a blank record and inserts at the first match found by 02012D80. That search assumes the list is packed. It strides forward (99 − 1) / 16 = 6 records at a time until it lands on a blank, then walks back to the end of the packed run, and a full list is left unchanged. Both the new record and the blank take their top four flag bits from uninitialised stack. With nonzero garbage, nothing would compare equal to the blank and no fossil could be added. The native version uses zeros, and the replay clears the ARM stack before each frame to match.

Commands 22, 23, 27 and 29 jump through 020C380C when a condition holds. The item code helpers live in `game/map/inventory.hpp`.

| Command | Jumps when |
| --- | --- |
| 22 | The item in the argument's high half is held: a nonzero inventory entry or counter, a fossil whose id equals the whole code, or a set word equal to the whole code. Because the store nibble is included, the last two never match. |
| 23 | Same test, and the target event is not yet completed. |
| 27 | One of five conditions at 020CDD88: bytes at save+0x58, +0x59 or +0x5C. Or every part in the current shop lists (02011EB0, three tiers raised by events 191 and 227) has bit id − 1 set at save+0x154C. Or battle items 62–66 are all held. |
| 29 | Fewer fossil records are free than the high half asks for. |

Commands 22 and 23 wait a frame either way. Commands 27 and 29 continue at once, in the new event if they jump.

Command 34 clears its own step counter at +0xDF4 (020C1474), then runs one of the 15 tables at 020D58B0 by argument:

| Variant | Steps |
| --- | --- |
| 1–10, 12, 14 | Fade out like command 32 (020C1D90, fades 1 and 2 over 30 frames, completing the event), set the field request, then wait. The requests are 8, 21, 7, 17, 22, 18, 23, 8, 19, 24, 25 and 28 in that order. Variants 2 and 5 also set the map id to the next event, variant 8 to 618 and variant 9 to 228. Variant 3 (the lab) repeats its request every frame. |
| 0 | Restores the party's hit points from save+0x15FE, and those of the seven 64-byte records from save+0x1124, then raises the field byte at +0x48BB. |
| 11 | Sets the command counter to 1 and waits for ever. |
| 13 | Chooses the first Ultimate form, item 55, at save+0x1578. |

Command 46 fades out the same way, then reloads the field at one of 16 arrivals (020C2240). Each arrival has the map's location flags (020CE96C), a keypad direction (020CE9AC), and a position in tiles stored as doubles (020D1EDC). The ROM's double routines scale the position by 4096 and truncate it toward zero. An arrival at 0, 0, 0 keeps the player's position from the field (020A1444). Direction 255 keeps the player's heading. The other directions go through 020A13A4, the keypad table the player's final pose also uses, so 8 faces up and 6 right. The control half of the command word becomes the transfer delay at save+0x888. The high half of the operand sets the map id unless it is 0xFFFF. The command then requests field request 2 and waits.

Only overlay 1 holds the field context, and every write to its request at +0x4896 stores a constant: 2, 3, 4, 6, 9, 20, 26 and 29 directly, and the values passed to 020C6CA8. Command 32 indexes the table at 020CB944 for requests 13 to 16. None of these is 11, so the encounter request is never made in the US release, although the map handles it like a battle.

The replay starts every counter at 2, sets the bytes at save+0x58 with the progress bits, gives five fossils to runs with the progress bits clear and a full list to the others, and compares a hash of the counters, inventory, fossils and bit set each frame. It also presses right on the pad every seventh frame, so prompts end on both options (26 first and 41 second answers), and touch reads return nothing. Command 19's teardown at 020C1890 frees any portraits still on screen. It then restores the field music (or track 3 after events 184 and 229) and always sets channel 0 to volume 126.

Load `DialogueFont` from the main pack and pass the line's codes to `measure`. The width tables in files 0x7A5 and 0x7A7 cover 400 and 280 glyphs. The routine at 020C6F4C adds one pixel to each glyph width and skips codes in the FFxx range. Its accumulated width spans all rows. The row counter at 020C6E20 starts at one and increments for FFFE. The comparison checks these values and the tile count at 020C6F00 for each indexed line.

[text_sparks.hpp](../game/map/text_sparks.hpp) has the five sprites that fly to where the text goes on (020C701C). They follow each other two frames apart, speed up and slow down over 18 frames, and only the first one stays and blinks. Distances are compared as 16-bit squares, so from 256 pixels away they start again from 0. The same file has the list of all 627 events that the scene shows when it is given event 0xFFFF (020BFE5C): the pad changes the number, X toggles the event's flag, A runs its script and L leaves. The [comparison](../tests/text_sparks_reference.py) matched 123,839 updates and 36,000 presses.

[text_window.hpp](../game/map/text_window.hpp) has the tiles that these texts are written into: codes FFD0 to FFDF choose the ink (0202044C), and lines 50 to 65 are cleared for the next text (020202B8). The two sprite lists of the field's scenes are in [field_sprites.hpp](../game/map/field_sprites.hpp). The sprites of the first (0201A8A8) use tiles that stay in memory, those of the second (0201B1B8) have the tiles of their frame copied each time (0201B10C). Both can be scaled and mirrored, but not turned. In the first list a scaled sprite combines its tile number and palette with `&` where a sum was meant, so its picture is wrong. The [comparison](../tests/field_sprites_reference.py) checks 4,000 lists in the sprite memory.

Flat animated pictures in the 3D scene, such as the markers of buried items and the weather, are in [billboards.hpp](../game/map/billboards.hpp) (020181A0). A picture consists of parts like a sprite, and each part becomes a textured rectangle at a scale of 1/64 unit for each pixel. A picture can stay in the texture memory or be copied when its step begins (0201802C). Shifts between the steps move a picture, but the game reads the one of the step before, so they come a frame late. The [comparison](../tests/billboards_reference.py) checks the commands for the display in 9,000 frames with 30,995 rectangles.

The [dialogue box](../game/map/dialogue_box.hpp) comes in three sizes of 4, 6 or 8 rows. Its frame is a ring of cells that each hold a color. Usually two waves run around it, half of the way apart, and move by one cell every four frames; the other styles pulse in seven or ten steps or stay still. The tail points at the speaker, and a box in the middle has it below the center. The name plate is as wide as the name, centered on its half of the screen. The [comparison](../tests/dialogue_box_reference.py) matched 478,020 updates of the frame, 8,000 boxes and 8,000 name plates, with the measured width of a name as an input.

Command 12 sets the text delay to half the low byte, rounded down. A value of 255 restores the default of two. Commands 13 and 14 set and clear progress bits unless preview mode is active. The progress word and bit are selected by dividing the ID by 32 and taking the remainder.

Command 52 starts a timed camera shake when the high byte is zero. Values one and two start and stop it immediately. The camera stores its focus with the depth correction at 020C523C. Every fifth frame, 020C5020 draws two offsets and requests a five-frame pan. The stop operation restores the stored destination and disables the pan.

Each event replay starts twice, with the progress bits clear and set. The replay presses A on every fifth frame. Of these 1,254 runs, 1,252 reached an ending or exit and 444 finished the test in a different event. The other two wait for ever in command 34's variant 11. No field command stops a replay any longer. These categories can overlap. Together they cover 330,375 frames, 3,613 completed dialogue lines, 650 portrait entrances and 646 exits, and 3,532 frames with a shaking portrait. A run that never ends, such as variant 11, is compared for the full 4,096 frames. The harness stops at the first unsupported command, where the scene calls `executeCommand` with the current script and word index. Each frame compares the typewriter position, delay, skip and end flags and voice counter, plus both portrait records and the silhouette position. A hash covers glyph, arrow, name plate, palette, sprite and scale calls; for palette uploads it includes the colours. The ARM side loads the font 0 tables at 0208A80C and 0208A84C. It also decompresses palette resources for the fades. Frames that read the silhouette's stack offsets are excluded. Glyph rendering, portrait animation and additional event commands remain external.

The additional integrated room smoke test loads 180 entries and runs 60 symbol frames per entry with 550 placements. The comparison tests below check individual routines against the original instructions.

The [briefing](../game/map/briefing.hpp) advances its animation at 020BE3E8 before running the fade or input task. A press or touch starts six staggered sprite movements. After the background scroll, the game draws message 1296 and accepts another press. The outgoing fade changes scene 27 to 15 and requests battle descriptor 02074E48. The comparison runs the resident task stack with display, audio and text services stubbed. In the app the scene is [briefing_screen.hpp](../game/map/briefing_screen.hpp), and its [scene comparison](../tests/briefing_scene_reference.py) checks both screens from the first frame to the battle.

## Battle scene

The [battle dispatcher](../game/battle/scene.hpp) shares update 02095C50 across four tables. The mode and the communication flag are separate fields. Mode 2 inserts synchronization steps before and after the frame handler.

| Mode | Entry | Table | Clock |
| --- | --- | --- | --- |
| 0 | 02095998 | 020E73B0 | Elapsed only |
| 1 | 02095934 | 020E7344 | Count up |
| 2 | 02095844 | 020E73C8 | Count down |
| 3 | 020957E0 | 020E7350 | Elapsed only |

Entry argument bit 1 preserves the clocks and previous partner combination. The intro waits for the brightness transition and a banner completion signal. [Combat](../game/battle/combat.hpp) checks knockouts before commands. In solo play defeating all opponents takes priority over losing the leader. Linked play only compares leaders, and simultaneous knockouts restore one HP to side 1. The result cue, effect and fade start at frames 15, 30 and 120.

[Commands](../game/battle/actions.hpp) check all six slots before execution. Holding both shoulders with two living partners and both gauges full can select one of eleven combinations. Result 6 goes to Ultimate via descriptor 0207468C in overlay 9. [Turn control](../game/battle/turns.hpp) skips missing units, gives a defeated unit a one-tick interval and selects a charged action at age 360. [Writeback](../game/battle/records.hpp) distinguishes the three occupied party slots from the two full battle records. Only normal mode consumes the selected item.

[Unit movement](../game/battle/unit.hpp) integrates vertical bounce, linear velocity and three angular velocities. [Collision](../game/battle/collision.hpp) accumulates pairwise corrections before any unit moves to its corrected center. The arena boundary pushes velocity toward the center for the following frame. The [camera](../game/battle/camera.hpp) follows the local leader's published pose. The movement and camera direction tables have different resolutions.

| Comparison | Coverage |
| --- | --- |
| [Object list](../tests/object_reference.py) | 1,024 scheduler frames |
| [Map and battle scene](../tests/scene_reference.py) | 1,800 map tasks, 2,048 map views, 1,024 battle entries, 640 frame schedules, 192 exits and 512 save writes |
| [Player](../tests/player_reference.py) | 2,400 movement, contact, animation and party HP updates, 1,536 scripted walks, 2,048 ground updates, 1,920 transfers and 2,580 probes across 73 meshes |
| [Actor interactions](../tests/player_reference.py) | 2,048 interaction lookups, 2,048 dialogue requests and idle updates, 4,096 actor movement updates |
| [Bosses and rolling floors](../tests/boss_reference.py) | 600 boss figures in 56,420 states, 4,907 returns from battle and 4,000 positions on rolling floors |
| [Rooms and encounters](../tests/symbol_reference.py) | 912 archive lookups, 7,296 room selections, 411 actors, 415 triggers, 805 spawn definitions, 1,024 placements and 3,072 symbol updates |
| [Symbol initialization](../tests/player_reference.py) | 2,580 starting heights and distances across 73 meshes |
| [Briefing](../tests/briefing_reference.py) | 3,233 frames across 48 battle handoffs |
| [Messages](../tests/message_reference.py) | 1,230 task updates and all 16 wipe variants through completion |
| [Field scripts](../tests/message_reference.py) | 627 event loads, 32,041 replay frames, 704 dialogue selections, 1,457 indexed lines and 5,690 focused command frames |
| [Combat](../tests/combat_reference.py) | 3,600 combat updates and 1,024 camera poses |
| [Actions](../tests/action_reference.py) | 1,536 paired commands, 2,048 turns and 1,200 collision formations |
| [Controller input](../tests/input_reference.py) | 4,096 consecutive button and stylus samples |
| [Battle menus](../tests/command_reference.py) | 4,096 leader updates and 3,612 selections on 43 partner and technique pages |
| [Field party](../tests/lineup_reference.py) | 256 fresh and 256 resumed lineups from the US archive |
| [Field battles](../tests/field_reference.py) | 3,103 simulation frames across seven input traces, including two Ultimate returns and 64 separate variant setup checks |
| [Ultimate](../tests/ultimate_reference.py) | 3,003 playback frames, 126 decompressed files, 11,520 timeline updates, 1,024 entry and return cases, 1,024 preview inputs, 1,052 frame schedules, 512 animation batches and 936 model updates |
| [Units](../tests/unit_reference.py) | 2,048 motion, boundary and pose updates plus 1,536 action script cases |
| [Actors](../tests/actor_reference.py) | 2,048 lifetime, motion, attachment, publication and release cases |
| [Contacts](../tests/contact_reference.py) | 4,096 damage and recovery cases, 1,536 unit reactions and 2,048 target checks and impact responses |
| [Scripts](../tests/script_reference.py) | 2,568 constructions across 107 unit definitions, 52,953 unit script frames, 394 actor definitions, 13,598 actor script frames, 1,536 unit launches and 1,024 actor-to-actor launches |
| [Actor setup and contact handlers](../tests/followup_reference.py) | 6,304 initializations, 192 predicates, 7,920 actor follow-ups and 5,136 unit interruptions |
| [Targeting and techniques](../tests/script_reference.py) | 3,072 target searches and range checks, 5,880 updates across 245 technique commands |
| [Battle resources](../tests/resource_reference.py) | 1,230 two-team setups, 3,288 deployments, 315 model records and 17,752 clip lookups across 434 animation files |
| [Animations](../tests/animation_reference.py) | 12,288 playback, loop, threshold and end transitions |
| [Encounter](../tests/encounter_reference.py) | 120 consecutive simulation frames, 5,904 controller updates, 512 random draws, 2,048 leader inputs, 1,808 effect updates across 113 handlers and 512 enemy ring checks |

### Field battle setup and commands

[FieldBattle](../game/battle/field_battle.hpp) prepares a normal or variant encounter from the shared save context. The setup at 020A3708 adds 16 to the field encounter index. On return from an Ultimate, 020A36D4 instead uses the existing encounter and roster. Call `Programs::enterField` with a save view, its base address and the localized pack after supplying the main section, overlay and model pack. The save view must cover the first 0x1600 bytes of the in-memory context. A battery save file has a different layout.

The US table at 0205F8B8 indexes `PackData/_out_US.pck`. Entry 0x7C5 contains 64-byte enemy records. Entries 0x7CB and 0x7D2 contain 80-byte equipment and Spectrobes records. [Lineups](../game/battle/lineup.hpp) have seven slots. Slots 0 through 2 enter battle. Each of the remaining four contributes to attack, defense, speed and reserve gain. Sum all four contributions before clamping each stage to the range −2 to +2. The leader's item and affinity equipment occupy different positions in the party and battle records.

[Keypad and stylus processing](../game/core/input.hpp) tracks the raw and published states separately. Suppressing input hides the button edges while the repeat counter continues. The battle uses a 30-frame initial delay and a 15-frame repeat interval. Invalid readings during pen contact leave the previous gesture intact. The stylus repeat test compares signed movement against +2 on each axis.

[Command menus](../game/battle/commands.hpp) have six 16-byte rows per page. The game checks all six availability predicates, then acts on A, B, X, Y, L and R in that order. B can change equipment and leave X free to attack on the same frame. Individual partner orders use the shoulder **release** edge. Holding both shoulders latches the pair until both have been released. A direct order emits feedback twice but spends its gauges once. A submenu keeps its selected icons until another choice replaces them. Timed enemy turns read the delay from definition offset 0x14. Offset 0x10 controls the partner fallback when queuing a direct order.

### Attacks in overlay 4

[Programs](../game/battle/programs.hpp) connects the native action readers to the scene's six unit slots and 48 actor slots. Supply a borrowed view of the battle overlay at 020957E0 and keep it alive for the encounter. The constructor at 0209B1E8 takes stats from a roster entry, movement parameters from the unit definition and placement from the caller. A resumed encounter keeps the previous home position.

[Stage selection](../game/battle/stage.hpp) reads the arena descriptor for each of the 41 encounter IDs. Formation coordinates come from the main ARM9 section. Side one mirrors its offsets around the last tile in each dimension. On return from an Ultimate the non-casting team can restart in formation zero. [Roster deployment](../game/battle/roster.hpp) places the leader before partners, applies each definition's two initializers and preserves the defeated state of zero-HP creatures.

[Battle models](../game/battle/resources.hpp) use species tables for units and a separate table for effects. [Pack entries](../game/core/resources.hpp) borrow bytes from `PackData/_out.pck` using offsets in the main ARM9 section. A clip selection resolves up to four indices in Nitro animation dictionaries. A negative index selects a neutral pose of one frame that is built into the game (02019BC0, 02019DE8). Visibility tracks keep their previous clip instead, because the tag of that built-in pose is misspelled. The [animation clock](../game/graphics/animation_track.hpp) runs after actor release. A loop discards the fractional overrun and a held clip ends one subframe before its limit. The script observes the finish edge on the following tick.

[Controllers](../game/battle/controllers.hpp) run before motion. D-pad directions on the two sides differ by half a turn. Only living partners in actions 10 and 11 mirror the leader. A waiting partner at least 16 units away switches to approach. An active follower less than two units away can snap into formation. Random wandering combines a rotating table word with the position and HP of a different party slot each draw.

[Target selection](../game/battle/targeting.hpp) stores an index, range, bearing and position. The nearest-target search checks an open angular interval and a strict minimum range. Ties favor the earlier slot. The range wait checks current positions. [Technique handlers](../game/battle/techniques.hpp) distinguish impulses that add to velocity from dashes that replace it. [Effect updates](../game/battle/effects.hpp) cover camera alignment, fixed heights and straight projectiles.

The [unit dispatcher](../game/battle/unit_script.hpp) reads an action pointer from the unit definition at offset 0x6C. The [actor dispatcher](../game/battle/actor_script.hpp) starts at 0x78 in a separate 152-byte record. Both use [bounded reads](../game/battle/script.hpp) from the supplied overlay. A high bit on a duration introduces a two-word timed frame. Other words identify handlers. The native decoders never call an address from the image. A poll retries the same command after one frame. An indefinite hold leaves the wait counter at zero, which wraps to 65535 on the next tick.

A launch can place an effect relative to a target while retaining the caster's attack and affinity. Launching through a teammate can change ownership. A child launched by an actor at 0209F4D0 uses the parent's raw coordinates, current power, affinity, target and action number. A unit launch includes the unit's model offset. [Actor setup](../game/battle/actor_setup.hpp) runs after inheritance, so a special attack can replace its power before creating another effect. The actor pool has 48 slots. New [actors](../game/battle/actor.hpp) start hidden, and a lifetime that reaches zero still allows contact before release. Attached actors can follow translation, offsets and rotation separately.

[Contacts](../game/battle/contacts.hpp) run after movement and before action scripts. Target filters distinguish the owner, allies and enemies and can check either of two cooldowns. A collision can clear the actor radius and prevent further hits in that pass. Guarding halves the rounded knockback components. Damage uses separate attack and defense stages and an affinity multiplier. Damage records include overkill even though HP stops at zero. A fatal hit can start a defeat script immediately. Combat decides the outcome on the next tick.

[Unit hit reactions](../game/battle/hit_reactions.hpp) can stop a sound, interrupt a jump, retire an attachment or change boss effects. [Actor follow-ups](../game/battle/followups.hpp) run after the standard impact response. The child effect can originate at either the projectile or the target. Its sound can play before or after creation. The comparison exercises all 165 nonempty follow-up addresses in the 394 identified actor definitions. Child creation is intercepted in those isolated comparisons. The launch tests verify placement and inheritance separately.

The script tests supply a deterministic model clock and intercept resource, audio and spawn services. They compare the command stream separately from the launch transform and actor constructor. The tests exercise 1,659 unit entries plus one synthetic stream for up to 160 ticks each, and 621 distinct actor entries for up to 64 ticks each. A hold or retirement can end a replay early. These counts measure entry coverage. Branches that depend on other animation timings or game states can remain untested. Per-type initialization, update callbacks and actual clip lengths can affect how those programs play in a live battle.

The [encounter comparison](../tests/encounter_reference.py) deploys two units, starts an attack script, resolves damage, starts the defeat script and follows the child impact effect through release. It compares 47 fields per frame, including the original combat phase, result timer and camera. Both sides read actual clip lengths from the supplied pack. Rendering, sound and model allocation are stubbed. The test places a creature in the local leader slot and disables its human victory pose.

The ROM-free [handoff tests](../tests/scene_probe.hpp) exercise the field-to-Ultimate route, a last-frame attack followed by defeat and party save, and interrupted link synchronization. The [native program tests](../tests/encounter_probe.hpp) also cover a charged turn, a moving target, all 48 occupied slots, reuse after release and out-of-range action numbers.

The [field replays](../tests/field_reference.py) start with a synthetic save context and load real party, enemy, equipment, arena and animation data. They skip the introduction and compare 12 shared fields plus 16 per unit on each active frame. The first five traces cover movement and partner orders, a knockout with a high-attack partner and the human victory pose, item use followed by retreat, an equipment Ultimate and a partner combination. Both Ultimate traces switch to overlay 9, run the selected presentation to completion, restore overlay 4 and compare another 127 active combat frames each. Programs::resumeField uses the saved team records and original formation homes, resets turn order and preserves the consumed combo as previousCombo. Input samples are synthetic and rendering, sound playback and device services are intercepted. Keep fixture scratch memory above the battle image, whose roster data extends past 02100000.

The [battle entry helper](../game/map/battle_entry.hpp) copies the caller's save image and writes the local formation, encounter and party fields. The room test loads P2A3b, places the player on the first symbol and waits through the 96-frame delay. Both battle implementations then use that same prepared save to compare 255 frames with six units. The variant test supplies a synthetic exit 20, enters scene 28 and compares 427 frames through victory and cleanup at 02096D20. A separate comparison executes 02011F98 for all 64 combinations of surviving partners and checks the twelve bytes starting at save + 0x1B70.

### Status display

[status_display.hpp](../game/battle/status_display.hpp) has the display around the arena (020987D8): 48 rectangles from 15 templates, with an icon, a name, the health as a bar and a number, and a mark for each of the six fighters. Each side has its leader's name, the elements of its equipment and its four reserves. In the middle are the clock and the number of the layer or round.

- The shown health moves by half of the difference in each frame, rounded down, and by the last step at once (02099A90, 02099C88). The bar has 32 pictures (020E74D8). Numbers stop at 999.
- The clock runs on a course and in a linked battle with a time limit. In the field, empty tiles cover its frame.
- The leader of the enemies has a name of its own from encounter 33 on. Before that it is text 0x445. In a linked battle both names come from the save (+0x164C and +0x1662), swapped for the second station.
- Only in a linked battle do the other side's elements, reserves and victories show. At most six victories have a place.

The [comparison](../tests/status_display_reference.py) checks all 48 places for both orders of the sides and 11,400 runs of 19 callbacks with random saves and fighters, down to each tile.

### Worn models

The player's equipment and the custom parts of the Spectrobes are models of their own ([gear.hpp](../game/battle/gear.hpp), 020A2038 to 020A3144). Each has a script that chooses clips, looks, sounds, targets and new actors. Four commands choose one of several scripts by the level of a piece of equipment. A new model stands still in its first frame.

- The 152 templates have 152 setup functions, but these set only flags for what the model takes from its wearer: place, offset, angles, frames and action. Three models keep their own frames, three also take the wearer's clip.
- A model takes a new action when one is wanted (+0x26) and its lock (+0x24) allows it. Bit 1 of the lock starts even the same action again.
- After the scripts, 020A2038 puts the model at its wearer. A fallen fighter's model changes to look 4 once its last action is over.

The [comparison](../tests/gear_reference.py) checks all 152 setups and 4,328 frames of 150 models with random scripts of 26 commands. The choice and loading of the files in 020A25A8 stay with the host.

### Controls and damage numbers

[controls.hpp](../game/battle/controls.hpp) has the lower screen of a battle (0209708C): 19 sprites and 8 strips of background, with 63 callbacks.

- The two gauges are the charge and the reserve of [Actions](../game/battle/actions.hpp). Each has 32 steps and a script of its own once it is full.
- A strip for each of the six commands shows its icon, a dimmed one if it cannot be used now, and nothing if it does not apply. A partner's button lights up once the reserve pays for the first command of the partner's second page.
- A hint shows when both gauges are full, both partners stand and nothing else is going on.
- While SELECT is held, a bar slides out. After 120 frames the battle is given up.
- In a course, the layer's number comes in before the battle, with one sprite for each digit.
- A number of damage keeps its picture in the sprite itself. It should probably move left by 4 pixels for two or more digits, but the original adds -4 to a number with 16 bits of fraction, so it moves by almost nothing.

The [comparison](../tests/controls_reference.py) checks all 27 places and 25,200 runs of the callbacks.

### Beginning of a battle

[opening.hpp](../game/battle/opening.hpp) is the part of the entry 020959FC that chooses the clock, the stage, both formations and both teams. There are four kinds of battle: in the field, in a course, linked, and a fourth that only the developers' launcher starts. That one has six battles with fixed stages, equipment and opponents. The first also unlocks every part, gives one of each battle item, and takes the colors and custom parts of two Spectrobes from the line of the model viewer. The [comparison](../tests/opening_reference.py) runs the whole entry 1,200 times, fresh and resumed, and checks the first 8 KB of the save.

### Updates of single effects

A script of an effect installs the function that runs in each frame before the movement. 151 of these belong to one effect or a few copies of it (020A8320 to 020B6680, [effect_updates.hpp](../game/battle/effect_updates.hpp)). They are short and built from the same steps: straight ahead at a multiple of the sine table, along a curve, towards the target by a quarter of the angle in each frame, at or around the owner, only while the owner's action lasts, upright towards the camera, and growing or shrinking. The word at +0x2FC is a counter of their own. Four curves use it as a speed. The [comparison](../tests/effect_updates_reference.py) runs each function 200 times over random effects, owners, targets and cameras, 27,000 in all, and checks every byte of the effect with its sounds and the one new effect (020B2D50).

### Updates of single species

98 more functions control fighters (020B6C40 to 020C0C94, [species.hpp](../game/battle/species.hpp)), most of them bosses. A script's command 0209D8A8 installs one that runs before the movement, 0209D888 one that decides whose turn it is. Among them are:

- Three that circle the arena (020B6C40 to 020B7264). The leader keeps the angle and the step of a round of six in its work area at +0x45C, and the other two follow it at a third of the circle.
- Partners that wait in a circle of 50 to 69 units for their turn (020BB474, 020BB64C, 020BB860). They choose one of two moves by whether the leader or the other partner is down to half its health.
- A boss with three forms (020BD7A4 to 020BDE14). Its form, the distance to the opponent's leader and a counter choose the next move. In the third form it throws three fans instead of one.
- A boss that orders its partners to attack (020BE158 to 020BE5D8). They fall with it.
- A boss that spins through the arena and throws effects at random angles (020BEAA4, 020C0694 to 020C0C94).

Two updates look like slips of the original: 020B775C shifts an angle that is already shifted, so the fighter faces nearly the same way whatever its target does, and 020BB724 reads a pointer that it never set when the leader itself calls it. The [comparison](../tests/species_reference.py) runs 22,500 updates and checks every byte of all six fighters and four effects, the effects they launch, and the state of the turns. The bobbing of 020BDE14 uses the count of screen refreshes since the console was switched on. The native runtime counts the battle's frames instead.

26 arenas turn their backdrop by 64 or 128 of 65,536 in each frame (`Stage::turn`), and four updates show a worn model only while its side has the right weapon (`Gear::tick`). A fallen partner comes back within 8 units of its leader with all of its health (020A3CD0). Two commands of the course's announcement start the battle and mark its end. A [test](../tests/battle_parts_reference.py) compares these too.

### The last battles

The bosses of event 250 (501, with 502 and 503 floating beside it) are protected: their initializers (020BE0E8, 020BDDBC) set flag 64 unless the player's side has used an Ultimate (bit 1 of +0x312). Without one, nothing hurts them. The floating partners move with the counter of the screen's frames at 02084558, two for each frame of the battle. After a victory at event 255 the story goes on through the events 256 to 258 to the credits, which save and lead back to the title.

### Ultimate in overlay 9

[Ultimate](../game/ultimate/ultimate.hpp) uses scene descriptor 0207468C and shares the load address of overlay 4. Load the correct image before following either set of tables. The low byte of a 0x1xx command selects an equipment sequence. A 0x2xx command adds seven to select a partner combination. The preview instead carries sequence and stage in the upper bytes of the scene step. The normal exit returns to the saved battle descriptor with argument 2. An interrupted sequence selects 02074614.

The visual table at 02099CC8 and the sound table at 02099BF0 each contain 18 pointers. Each visual row supplies the frame and two packed channel commands. A channel can hold a value, step to an endpoint or choose a random value at an interval. Audio can emit several cues on the same frame. The two streams use opposite meanings for the end markers −1 and −2. The comparison runs each timeline twice for 320 ticks per pass and checks cursor positions, both values, counters, random calls and ordered audio events. Scene entry and preview tests intercept the model loader and diagnostic display.

The model stream at 020972EC reads the pointer table at 02099C80. Each five-word row specifies a delay, model ID, channel, resource and completion behavior. A −3 separates groups. The loader retries one resource per tick while its group count matches playback. Playback independently waits for all four channels of every occupied slot. Preview mode rewinds at −1. A delay with high nibble 1 chooses a random offset and high nibble 2 reuses the last choice.

The comparison covers 936 ticks across all 18 sequences in normal and preview mode. It checks both cursors and group counts, frame resets, channel readiness, callback addresses, animation positions and ordered service calls. These isolated cases inject completion pulses and intercept binding. A separate playback comparison uses the actual animation files.

The [LZ10 decoder](../game/core/resources.hpp) expands all 126 animation files byte for byte against 020069E4. On entry, 020978EC submits a full group at priority 10. The worker at 02097A50 reads the request ring and inserts each file into the first free cache slot. Playback consumes one matching entry at a time. The headless harness runs the worker synchronously. It compares the first clip of each file through the final task signal, including 3,003 updates across all 18 sequences. Model allocation and graphics binding remain external.

The model clock at 02098968 uses separate end and threshold pulse bits. Models 28 through 30 wrap only if the corresponding model 25 through 27 finished earlier in that pass. Sequence 12 uses callbacks 02098F14 and 02098C38 to place models at random X and Z coordinates, reset paired animation tracks and trigger sound 192.

The frame scheduler at 02096028 sorts 24 records by unsigned priority, preserving ties. It draws the first two before changing camera state. Timing uses VCOUNT and the number of VBlanks elapsed during submission. Equipment sequences budget three display frames and partner sequences budget two. Holding A in preview adds nine waits. The tests cover every scanline with zero through three elapsed VBlanks, including counter wraparound.

[Model setup](../game/ultimate/ultimate_cast.hpp) fills the 24 display records at context + 0x294C before the first timeline tick. Each 276-byte record holds an ID, a priority, a model object at +8 with its translation at +0x48, and a texture object at +0x104. Scene entry at 02095BDC runs these steps in order.

| ARM9 | Recovered operation |
| --- | --- |
| 02095A2C | A preview stage writes a fixed leader and two Spectrobes into the combo side's lineup. All six equipment slots get item 1. It also writes the partner model and texture files to save + 0x10BC |
| 020984D0 | The first leader among the three active slots supplies six equipment records to context + 0x6B60. An empty slot keeps its previous entry |
| 02098770 | Read 16-byte rows from the table at 02099C38 until the ID is −1. A row names an archive model, which binds with embedded textures when it has any. With the high bit set, the row instead shares the model of the first record with that ID. The untextured and shared paths clear the texture object |
| 020985F8 | Partner sequences put the two combo models in the first free records at priorities 8 and 9. The first sits 3.75 units lower |
| 02098064 | Build up to six 52-byte cast rows at context + 0x6D0C, a body and an optional attachment per present member. IDs 25–27 and 28–30 are the pairs that the model clock links |
| 02097E6C | Place the cast in free records at priority 5. Unpack the model and texture, then set X and Z |
| 02097C38 | Bind each listed animation to the matching model stream slot and set it to loop. File channels 2 and 3 drive tracks 3 and 2 |

The combo side selects team record (comboSide XOR 1). Bits 18–19 of an equipment record select a style. The style of the sixth slot selects the leader's body texture. The weapon variant at team + 818 picks one of the first four slots, whose style selects the weapon record. Each style table at 02077600, 020775F4, 0207760C and 02077618 has three entries, so style 3 reads the first entry of the next table. After the last table that value is not a pointer, so the native code refuses variant 3 with style 3. The weapon copies an animation only where the leader record lists one on that channel. The cartridge records agree on these channels. Spectrobes and enemies use the resident model tables at 020837F4 and 020836E8. Member byte 0x42 selects the texture and byte 0x43 selects the add-on pointer at +0x98. An unknown member kind or a weapon variant above 3 stops assembly. Rows written before that remain. [Species rows](../game/save/species.hpp) are now shared with the battle resources.

The [setup comparison](../tests/cast_reference.py) runs 508 scene entries. These cover every sequence, all 25 preview stages and 400 random partner lineups with real equipment and species records. Forty further entries patch the leader's animation channels to exercise the weapon gate. Engine binding calls are intercepted and reduced to ordered events: unpack, load, bind, share, texture, item and animation, plus writes that clear a texture. The test compares those events and checks every record, cast row, changed save byte and claimed stream slot. Model, texture and animator allocation remain external.

[Camera and lights](../game/ultimate/ultimate_view.hpp) start from fixed values at 02095E48 and 02095DF4. Half the vertical field of view is about 19 degrees, and white light falls from four sides at 45 degrees. Two invisible rig models then take over. Records with IDs 0x170000 and 0x180000 hold the camera and light rigs, and their joints move like those of any other model.

| ARM9 | Recovered operation |
| --- | --- |
| 02096D78, 02096DD4 | Follow camera joint a_CameraCon1 or a_c1. The eye sits at the joint and looks along its negative Z axis |
| 02096B70, 02096BBC | Install the two light callbacks when the light rig starts to draw |
| 02096C94 | Point lights 0 to 3 along the negative Z axis of joints a_Light0 to a_Light3 |
| 02096BE4 | Color the same lights from the ambient color of materials a_LightColor0 to a_LightColor3 |
| 02096B3C | Turn the backdrop by 128 of 65,536 steps per update |
| 0209922C | At VBlank, blend the new frame with the previous one through display capture. The two visual channels of the timeline are the weights |
| 02096500 | Print both weights and the sequence number in preview mode |
| 020994A8, 02099468 | Show the wireless signal icon, only in a linked battle |
| 02096728 | Submit the sprite list and refresh the signal icon. This is not a camera update |

The [director](../game/ultimate/ultimate_director.hpp) combines the rigs with the animations that the model stream binds and returns the camera and lights for every update. Eight sequences animate the light colors. The others keep the colors stored in the light rig's materials.

These comparisons check selected state fields and service calls. GPU output, video decompression, physical storage, asset binding, device initialization, sound and parts of sprite handling remain external. The browser player still uses the existing execution path.

### After the battle

A lost battle saves the party and returns to the map. After a won one the resident descriptor 02074560 starts the [result scene](../game/battle/result.hpp), `Seq_BtlRslt` in overlay 8.

- Every opponent gives the same number of points to each of the three traits of both partners, plus money (bytes 57 and 58 of its row in file 0x7C5). The opponent that fell last can leave an item, with the chance in byte 62.
- A trait grows whenever its points reach the need of the species, and every growth also raises the level. Health grows at the needed number of points, attack and defense only above it. The values stop at the limits of the species and the level at 128. A partner that was knocked out does not grow.
- Holding A for ten ticks skips the counting. This gives at most one more level for each trait. The other points are kept for the next battle.
- The scene saves the values that are on the screen when it ends. They count up by one per frame.
- Battles in layers then ask whether to go on, unless the course is complete (30, 50, 55, 60, 65 or 70 layers).

The [comparison](../tests/result_reference.py) plays 420 results in 124,855 frames with the original steps, level sprites and labels, then compares the saved records.

In the app the scene (start 020A1CA0, frame 020A19C4) is [result_screen.hpp](../game/battle/result_screen.hpp). The battle leaves both teams in the state from save+0x990 (888 bytes a side, 112 a place), and the scene reads them there. The [scene comparison](../tests/result_scene_reference.py) plays six victories in 2,998 frames: growth, a partner that fell, a used item, no partners, and a course that goes on, is left or ends. It also compares the saved state and where the scene leads.

### Score of a course

Its pictures are in [result_sprites.hpp](../game/battle/result_sprites.hpp): six icons with their names and health on the upper screen, and on the lower one the two partners with their numbers, bars and gained points. A trait's bar is 88 pixels wide for 100 points. Once no more points are needed it is shown full in another palette. An attack or defense counts up to its limit, a health to the limit in the species' row. The [comparison](../tests/result_sprites_reference.py) matched 120,000 updates of the 50 callbacks and the 62 placements of 020A1DB8.

These comparisons use [one harness](../tests/screen_harness.py) for the pictures of a screen. The native side reads the overlay's tables from the memory of the emulator, both write into their own buffers, and the calls of the text library, transfers and sounds are recorded in order.

A course of battles in layers ends with a [score](../game/battle/course_score.hpp), `Seq_BtlScore` in overlay 8. The save keeps the course from +0x1B70 and the best results of seven courses from +0x1B7D.

- A layer counts 50 points, from the 21st on 75, from the 41st 100 and from the 56th 200.
- The time left of 5,000 seconds is divided by the number of missing layers plus one and counts ten times. An eighth of the damage dealt is added, up to 30,000 points, and 5,000 to 10,000 for a complete course.
- An eighth of the damage taken is taken off, 500 for each Spectrobe lost and 10,000 for a lost battle.
- A score of zero never sets a record, not even for the number of layers.

The [comparison](../tests/course_score_reference.py) adds 4,000 battles to a course and plays 150 scores in 101,437 frames.

The pictures of the score are in [score_sprites.hpp](../game/battle/score_sprites.hpp). Each line is two rows of tiles and shows once its flag is set. The path on the upper screen rises by one tile for each marker, at most ten, and its eight colors run up it a step every four frames. For all layers of a course after the first there is a reward: the course's own item (number + 55) once, and after that one of item 61, up to 99. The same comparison covers the [numbers of the two model viewers](../game/book/viewer_tiles.hpp). It matched 112,500 updates of 61 callbacks and the 35 placements of 020A8A4C, 020AB160 and 020AD320.

### Choosing the team

`Seq_TeamSel` in overlay 8 fills the [team](../game/battle/team_selection.hpp): six places for grown Spectrobes, of which the first two fight, and one for a child. Byte 19 of a record holds the place, 1 for the child and 2 to 7 for the others.

- The stored Spectrobes are listed on two pages. The player drags them to the team, to another place of the list, or to its empty first cell, which takes them out of the team.
- Once a child has joined, its place can no longer be emptied. From then on a fainted Spectrobe cannot leave the team either, and nothing can ever take its place from the list.
- Without one of the first two, the game asks before it closes the screen.
- While the pen holds a Spectrobe at an edge of the list, the list scrolls until that row is in view and no further.

The [comparison](../tests/team_selection_reference.py) plays 160 visits with the original controls and messages for 72,000 frames and compares the stored teams.

The pictures of both screens are in [roster_sprites.hpp](../game/battle/roster_sprites.hpp): 82 sprite callbacks for the lower screen (0209C908 to 0209FD04), 24 for the status display (020988EC to 02099C4C) and 22 for number tiles and windows (02099D70 to 0209B310, 020A0700, 020A0760).

- **State.** The callbacks share the 0xD68 bytes at work+0x11BA4. From +0x44 it holds 29 records: the seven places of the team, the chosen one (7), the one on show (8) and the 20 cells of the list, four rows of five that take turns as the list scrolls. +0x8D8 holds the 256 stored records.
- **Dragging (0209D498).** The pen lifts a Spectrobe from a place or a cell, which clears its "new" mark (bit 0 of byte 18, by 0209CDA4). It snaps its mark to the cell below the pen and is dropped on release.
- **Status.** The first column shows the Spectrobe on show while something is dragged, otherwise place 0 or the child's place by the page. The second shows place 1. A drag covers its health, attack and defense with words of three tiles.
- **Twins.** Most of the status display is a copy of `Seq_TeamSelMB` with other templates and pictures. In this one the labels are also drawn again while the screen is dark between two pages, the level has a second set of digits for the child, and the panel's four parts use other tiles.
- **Species digits.** The setups of the two species digits (0209A760, 0209A91C) test the tile's own place, but show the number of the Spectrobe on show, even if there is none.

The [comparison](../tests/roster_sprites_reference.py) runs all 128 callbacks on random states, storage, pens and keys with drawing, sounds and the list's own routines stubbed and recorded. It matched 128,000 updates in eight seeds, each byte of the sprite, the state and the records, and the 154 placements of 02096C14, 02097264 and 020971B8. The recorded run uses 32,000. The same harness checks the 34 placements of the status display of `Seq_TeamSelMB` (020CF75C).

The Spectrobe under the pen turns on the upper screen. It is the same [display](../game/battle/team_display.hpp) as in `Seq_TeamSelMB`, see [When the link fails](#when-the-link-fails).

In the app the scene (start 02096AA8, frame 02095A84) is [team_screen.hpp](../game/battle/team_screen.hpp), with the lists, dragging and dropping in [roster_list.hpp](../game/battle/roster_list.hpp). The [scene comparison](../tests/team_scene_reference.py) plays five visits with 2,035 frames: the first visit, changes of the team, scrolling, the children's page and leaving with nobody. After each frame both screens and all 3D commands are the same, and at the end the state and the storage.

- 02098018 loads 69 of the 76 rows of file 0x7D2 (0 to 68). An empty place asks for row 69 and reads the memory behind them, which is zero in the comparison. The app always answers 0 there. This also holds for the species from 301 on, whose rows start at 69.
- The colors of the icons (file 0x7A4, four palettes) go to palettes 12 to 15 of slots 1, 2 and 3, over those of the scene's own files.
- The scene ends each 3D picture with swap mode 3, not 2 as in its setup.
- The lab stores the team when the player leaves it, not this scene.

### Viewers for the developers

Only the launcher starts the two viewers of overlay 8 (scene descriptors 020740EC and 020743F8). Both fade in, wait until the pen is lifted, run until Start and fade out.

[ModelViewer](../game/book/model_viewer.hpp) is `Seq_SpeViewer`. Five rows pick the sheet (69 Spectrobes or 67 Krawl, table at 020B3384), the entry, the motion (0 to 15), the colour and the custom part. Up and down pick a row. Left and right change it every five frames while held, and wrap around. A change reloads the model in the next frame and keeps its turn. L and R turn it about Y, A and B about X, by 200 a frame. Select with A resets the turn, and a tap pauses the clips. With Select held the menu is off and the direction keys move the camera (`steerViewer`).

[ModelLineup](../game/book/model_lineup.hpp) is `Seq_SpeViewer2`. A grid of six slots by the same five rows edits a line of models. X lowers and Y raises the field under the cursor. Select loads the line and stores it at save+0x1BA0, ten bytes a slot. Sheet 2 leaves a slot empty and stores species 1, from the ones that follow the table.

The [comparisons](../tests/model_viewer_reference.py) match 126,075 frames of the first viewer with 5,964 model changes and 148,810 frames of the second with 1,390 stored lines.

## Lab and Mobile menus

In the [menu of the ship's lab](../game/lab/lab_menu.hpp) (`Seq_Labo` in overlay 6) the entries stand in a ring. The one in front can be chosen. `Seq_Mobile` holds a copy of the same code with other pages, a slower glow and one sound less.

- **Turning**: buttons, a tap on an entry at the side, or a pull turn the ring by ten degrees per frame. A pull of 36 to 69 pixels works. The original also computes a longer way for a longer pull, but the result is zero or negative, so a quick pull does nothing.
- **Marker**: a marker on the map of the ship moves to the place behind the entry, always by way of the middle. Until it arrives and the last glow has faded, the menu takes no input.
- **Pages**: the fourth entry of the first page opens the second one. The ring slides out on one side and in again on the other. The lab has a third page with two entries, but nothing leads there.

The [comparison](../tests/lab_menu_reference.py) runs the original controls, marker, map and ring of both scenes for 800 visits.

The [pictures of both menus](../game/lab/lab_menu_pictures.hpp) (020B00D8 to 020B1C20, 020B5CD8 to 020B7688) are a backdrop, labels and sprites. The backdrop turns with the ring in 32 frames. Only one quarter of it was drawn, and the other three are that picture the other way around. The [comparison](../tests/lab_menu_pictures_reference.py) runs 1,500 frames through both copies of the original code.

### Status and cubes

The [status screen](../game/mobile/mobile_status.hpp) (`Seq_MobStatus`) shows the player and the seven Spectrobes of the team. A tap picks one. L and R step through the player's gloves, or show a text about a Spectrobe as long as they are held.

Its [pictures](../game/mobile/mobile_pictures.hpp) (020B9A40 to 020BC708) are a panel for each of three kinds, namely the player, the child and a grown Spectrobe, and eight fields with a portrait, a bar of 80 frames and the hit points. Numbers go into the map of the panel as tiles, texts into tiles of their own. The models (020B8C88 to 020B9A40) turn by 100 a frame, with the custom part or the glove on them. The [comparison](../tests/mobile_pictures_reference.py) matches 6,000 panels with their sprites and 6,000 models.

The [list of cubes](../game/lab/cube_list.hpp) (`Seq_CubeList`) is a grid of five columns that scrolls. The player picks a cube up, which shows its title, and drops it on a button to read it.

The [pictures of the list](../game/lab/cube_pictures.hpp) (020BDA90 to 020C0EA0) are its sprites, the three texts and the files of the cubes and the rings. 020BF3A0 changes a loaded model so that it turns around the middle of its box. A joint without a place of its own gets 12 more bytes for one. The [comparison](../tests/cube_pictures_reference.py) covers 4,000 frames and 400 models from the cartridge.

- **Rows**: the fifth row only exists for a player who owns one of the last two cubes.
- **Ring**: the pages wait for the ring around the cube to unfold. Its [clips](../game/lab/cube_list.hpp) run at 0.6 frames per frame, and backwards at twice that speed.
- **Hang in the original**: when B is pressed in the very frame in which a cube is picked up or let go, the cube's model takes the place of the closing one. The scene then never ends. The reconstruction keeps this.

## Language and cards

The [choice of the language](../game/title/language_screen.hpp) (`Seq_LangSet`) comes before the title as long as the cartridge has no save. With a save it only appears when L and up are held. The chosen button moves to the middle and the others leave the screen, a sixteenth of the way per frame. Each language has its own pack of texts.

The [card reader](../game/lab/card.hpp) (`Seq_Card`) belongs to cards of plastic with holes in them. The player taps the four corners first. Their order tells the side of the card. Three of twelve further holes name one of 45 cards, and again the order counts. The codes stay in the cartridge, the host passes them in.

A card gives a Spectrobe, an Ultimate form, a custom part or a mineral. Every card has a limit per save. Ultimate forms are refused until the story has introduced them, and every form can only be owned once.

The comparisons run the [status screen](../tests/mobile_status_reference.py), the [cubes](../tests/cube_list_reference.py), the [languages](../tests/language_screen_reference.py) and the [cards](../tests/card_reference.py) with random input next to the original. The [flow around them](../game/lab/card_scene.hpp), with its texts, questions and the save, has [its own](../tests/card_scene_reference.py).

The [pictures of the scene](../game/lab/card_pictures.hpp) have four parts:

- **Texts** (020A8C50 to 020A97B4). Each screen takes up to four texts by number and draws them once. After a prize the upper screen shows its names, and for a Spectrobe the level and three values as tiles of its map.
- **Backdrop** (020A97B8 to 020A9A68). One picture fades into another in 30 frames, lights up, stays for 32 frames and dims.
- **Ribbons** (020A8764). Two lines of 84 pieces wind around the way between the tapped holes. They turn faster with each frame.
- **Models** (020A7AEC, 020A9B50). These are the files, sizes and places of a Spectrobe with its part, a part alone, seven Ultimate forms and eight minerals.

The [comparison](../tests/card_pictures_reference.py) matches 6,000 frames of the texts, 6,000 of the backdrop, 150 of the ribbons and the models of 6,000 prizes.

## Story scenes, credits and launcher

Overlay 0 holds two scenes of the story. The [slides about fossils](../game/story/fossil_slides.hpp) (`Seq_FossExp`) show six pictures. Four of them have a text and wait for a tap.

The [pictures of the puzzle](../game/story/alignment_pictures.hpp) (02095AF0 to 02096FE8, 02098210, 020985D0 to 02098EAC) show models on both screens, though the DS can only draw them on one. The models take turns from frame to frame, and twelve sprites hold the last picture of the other screen. The [comparison](../tests/alignment_pictures_reference.py) covers all files and sprites, 2,000 views and 700 frames of the swaying background.

The [puzzle with the ball and the ring](../game/story/alignment_puzzle.hpp) (`Seq_P6_Evt`) turns a machine with the pen.

- **Turning**: the ball rolls two degrees for every pixel, the ring follows the pen around its center. A third of each turn carries over to the machine.
- **Solving**: the machine opens the more, the further its x axis points to the left. It has to stay open for 130 frames. Then it swings into place, the camera approaches, and flag 269 (hex) is set.
- **Way out**: the button at the upper right gives up. It reacts to the position of the pen alone. Select skips the rest once the machine is open.
- **Rotations**: the [quaternions](../game/core/quaternion.hpp) use the polynomials of the DS library for sine and cosine. They match in every bit.

The [names in the credits](../game/story/staff_roll.hpp) (`Seq_Staff`) come from one table. Roles slide in from the left and names from the right. A page with names stays for about four seconds, and a little less after two minutes. [credits_flight.hpp](../game/story/credits_flight.hpp) holds the flights of the models behind them. 020C1E78 waits for the next time in 020DB3C0 (102, 130, 158, 186, 212 and 242 seconds; work+0x1860 counts them). It then starts the next flight (020C66EC): it takes the model and start place from 020DB400 (models 10, 9, 6, 5, 3 and 4) and loads the model (020C253C). The flight (020C45C0) turns (0, 0, 4096) by work+0x1B4 about X and work+0x1B6 about Y, with 4x3 matrices (02038540, 02038560, 0203864C, 64-bit sums shifted down by 12). It moves the place (work+0x594) by -2867/4096 of that way each frame (02039484, truncating). Model 6 carries the place to work+0x78C and work+0x984, and the flight ends once z is below -73,728. [Its comparison](../tests/credits_flight_reference.py) runs 020C1E78 itself and matched 40,000 frames: 7,079 times reached, 12,848 flights started and 17,070 frames of flying, 9,226 of them ending. The 70 particles around the flight (work+0x9D8, 52 bytes each) are in the same file:

[credits_pictures.hpp](../game/story/credits_pictures.hpp) holds what stands around the flights. A line of names is a label and two halves of text. A frame leaves out the sprites that belong to the other page. The original does not move on from a missing line, so all lines after it stay where they are. The task behind the pictures (020C39B4, table 020DB080) shows the first picture for two seconds, darkens it in 24 steps of three frames while the backdrop goes from light grey to black, waits three seconds, and then loads two pages, of which one is sent in each frame. The two pictures of the story stay for 3.2 seconds each. The [comparison](../tests/credits_pictures_reference.py) covers 24,000 frames of the task and 6,000 frames of the sprites.
- **Moving** (020C6428): modes 1 and 2 go back and forth along the scene's angles, and mode 5 goes back along the particle's own. Mode 3 goes along the camera's line of sight (work+0x1818 less work+0x1824, made a unit long). All move 2,458/4,096 of a unit a frame, and the trail (+24) points back by the trail's length. Modes 4 and above 5 use whatever the caller left in a register and on the stack, so they are left out.
- **Range** (020C7EB0): once a particle is its range (+0x20) from its origin (020393FC), it is sent again (020C7F24). Kind 1 scatters it around the scene's anchor (work+0x1A4), kind 3 around its origin, and other kinds leave it where it is.
- **Scatter** (020C7FE4): the seed is hardware timer 0 (02040F40), which the host passes in. The SDK's 64-bit generator (0x5D588B656C078965, 0x269EC3) draws three angles that turn (0, 0, 4096) about X, Y and Z (0203857C for Z). A fourth draw starts the particle 1 to 16 times its spread (+0x24) along that way.

[Their comparison](../tests/credits_flight_reference.py) matched 20,161 moves (about 4,000 for each mode) and 19,839 range checks, 3,462 of them scattering the particle. The anchor that the particles scatter around swings back and forth (020C4FC4, `swingAnchor`). It steps whenever its timer (work+0x1D0) has run down by 167 a frame:
- **Phase 3** turns to the other side (work+0x1D6) and waits 6,680 plus a random number below 5,010. The random number (020C7E3C) is one step of the same generator from timer 0, scaled to the range and drawn again until it differs from the last (work+0x1864).
- **Phase 1** swings the angle (work+0x1B8) 910 a step toward the side. The anchor moves by a sixth of how far the angle's cosine is from 4,096 (328 when equal), along the scene's turn about Y applied to (4,096, 0, 0). With work+0x1F5 set it also rises by a quarter of the cosine, or drops to its rest height (work+0x1C4) once past the side's near point. Past the near point and short of the far point it goes on to phase 2.
- **Phase 2** eases the angle by a thirtieth and the anchor by a twelfth of the cosine of a wobble that grows by 100 a frame. Once the anchor crosses ±20,480 it stops there and the scene moves on (the view's +0x151 and work+0x1810 to 1).
- After every frame the anchor stays within ±28,672 toward its side, z is 24,576, and outside phase 1 its height stays between 24,576 and 42,598.

[The swing's comparison](../tests/credits_flight_reference.py) matched 60,000 frames, mostly run on from one to the next: 58,432 steps (28,485, 15,446 and 3,185 in phases 1, 2 and 3), 2,847 crossings to the next scene and 652 random draws taken again. Other scenes nod the tilt instead (020C5430, `nodAnchor`), on the same timer:
- **Phase 4** turns to the other side (work+0x1D4) and waits as phase 3 of the swing does.
- **Phase 1** tilts 364 a step, or 182 between the side's two marks (58,422 to 61,151, or 61,153 to 63,882). Once the tilt leaves 58,422 to 63,882 it is set to the side's end and phase 2 starts.
- **Phase 2** moves the anchor up or down 492 a step until it passes 41,779 or 25,395.
- **Phase 3** tilts back 91 a step. The anchor moves by the tilt's distance from its mark, divided by 182, times 4,096, divided by 150. Once the tilt is out of its range it rests at 61,152 and the scene moves on.

The anchor's height then stays between 24,576 and 42,598, and the tilt is copied to work+0x0A. With no side, phases 1 and 3 compare against registers that the caller left, so the comparison keeps to sides 1 and 2 there. It matched 60,000 frames: 32,623 steps (4,390, 9,748, 7,589 and 829 in phases 1 to 4) and 423 endings in the next scene. Two more moves of the anchor:
- **Bob** (020C5820, `bobAnchor`), while bit 1 of work+0x1CC is clear. The step is 0.009 times the direction (work+0x1D8) in the SDK's software floats (0205E81C, 0205E864, 0205DB40, 0205D728, 0205EA50, 0205E728), times 4,096 and rounded away from zero: 37 either way, along (0, 4,096, 0) turned about Y. The count (work+0x1B3) turns it around below 0 and above 50. Any other direction uses whatever the caller left in a register.
- **Path** (020C59A0, `flyPath`): the anchor flies its speed (work+0x1A0) along the tilt and turn. With bit 6 of work+0x1CC set and bit 7 clear, 020C5B80 checks whether the target (work+0x1C0) is reached. That needs the step plus the speed and a tenth to reach past the target, and a jump of the target's whole distance along the step to land within the speed and a tenth. On arrival, with bit 5 set, the path (16-byte records at work+0x1E8) gives the next point. Kind 1 takes the next record. Kind 2 skips ahead by the next record's kind and marks work+0x1862 (it also writes the anchor, which the step then overwrites). Kind -1 ends the path by clearing bit 5. Without bit 5 the anchor stops (speed 0, bit 1 cleared). The two paths at 020DB340 and 020DB380 climb from (±90,112, 122,880, 196,608) to (0, 491,520, 614,400).

They matched 20,000 bobs (9,637 turning around) and 40,000 steps along random paths. 516 steps reached a point: 298 took the next, 57 skipped ahead, 96 stopped and 89 ended the path. The speed and the heading of the anchor:
- **Brake** (020C5C44): within 81,920 of the target, with bit 6 set and bit 5 clear, the anchor loses a tenth of its speed and sets bit 2. Below 292 it stops, and with bit 4 set the scene's setup in 020DB2C8 runs.
- **Speed** (020C5D24): a stopped anchor with bit 1 set starts at 2,048. Below 9,011 and without bit 2 it gains a tenth a frame.
- **Steering** (020C5DA0): while the anchor moves, the turn heads 728 a step for the target's direction across the ground. The tilt heads 1,092 a step for the anchor's height above the rest height (work+0x1C4) against the distance along z. Each target direction comes from 02039E04 on two ratios made in the software floats (0205E2EC divides): the difference over 4,096, divided by the distance over 4,096, times 4,096, rounded away from zero and kept to 16 bits. The way to turn picks the shorter side by 32,760, and each angle snaps once it is within a step. The roll (work+0x1B8) leans −6,552 per way of turning. With bit 3 set, still turning loses a ninth of the speed, at most once a frame. Right on the target the cartridge divides 0 by 0, and its NaN is positive (0x7FFFFFFF), so the ratio saturates to −1; the reconstruction keeps this.

The speed changes matched 30,000 frames: 886 braking, 438 stopping, 364 starting a scene's setup and 6,072 speeding up. The steering matched 40,000 frames run on toward the target: 27,434 moving, 18,058 still turning, 14,923 still tilting, 6,620 on course and 9,921 slowed by turning. Before that, 20,000 divisions and products of the cartridge's software floats matched the host's single precision bit for bit.

`runScene` puts these together as the table at 020DB304 does, by the view's +0x151. The moves share one record of the work area (`Scene`). The swing's angle and the steering's roll are the same field (work+0x1B8), and the rest height is the target's y.

| Scene | Frame |
| --- | --- |
| 0 | Move (steer, speed, brake, path), then the particles; once the anchor stops, scene 1 |
| 1 | Waits out the timer, then a random scene of 1, 11, 12 and 13 (020DAE10), or 14 once work+0x1811 is 1; the particles; the bob once stopped |
| 2 | Move; a new press of pad bit 2 (020845FC+6) flips the camera rig's mode (work+0x1814) |
| 3 | Move |
| 4 | Move; once stopped, scene 10 with the view's +0x157 at 3 |
| 5 | A random scene of 6 to 9 (020DAE0C) |
| 6 to 8 | Move; once stopped, scene 10; the particles |
| 9 | As 6 to 8, and a spin that a skip in the path started (work+0x1862) grows by 1,456 a frame as the roll |
| 10 | Nothing |
| 11 | Nod; the particles; the bob once stopped |
| 12, 13 | Swing; the particles |

Each particle reads the timer only when it scatters. [The comparison](../tests/credits_flight_reference.py) runs each frame function from the cartridge's table on a whole work area: 40 values, 70 particles and a random path, carried on from frame to frame. It matched 6,000 frames of scenes 0 to 13, with 319 moves to another scene, 12 setups started and 48,689 timer readings.

The camera follows from the rig at work+0x1814 (`Rig`: a mode, an alternate mode, an angle, an eye, a look, seven reaches at +0x1C to +0x34 and a saved eye at +0x38). Each mode in the table at 020DAF90 fills the view's [scene camera](../game/graphics/scene_camera.hpp) (view+12) and builds it (02019568). Bit 0 of the view's flags (+0x14C) picks the second set of reaches. `aimCamera` holds them all:

| Mode | Camera |
| --- | --- |
| 0 | Straight back along −z from the rig's eye (or its look), raised |
| 1 | The rig's eye moves 8 units behind the anchor along the turn; the camera looks at the anchor |
| 2 | Looks ahead along the rig's angle |
| 3, 4 | Behind the rig's eye along its angle; with bit 0 set, mode 3 also raises the look by the last reach |
| 5 | Follows the anchor: the rig takes the turn, the eye sits behind and above it, upright to its tilt. The up is applied, then reset to (0, 4,096, 0); with bit 0 clear the eye is saved |
| 6 | A scaled frustum on the rig's eye and look, its box (4,506 or 0 at the top, 410 or −4,096 at the bottom) by bit 0 |
| 7 | A scaled frustum on the rig's eye and look as they are |

The comparison matched 16,000 frames, 2,000 of each mode, half with the alternate reaches, and checked the camera both as it was built and afterwards.

After the scene's frame, 020C1F74 (`followFrame`) runs the rig's mode, or its alternate mode while bit 0 is set. It then places the models; they are 504-byte records from work+0, and the scene is model 0's.
- **Shake** (020C225C, main mode only): the ship's shake (work+0x1DC and work+0x1E0) flips between −82 and 82.
- **Models 2 to 4** are drawn at their anchors (+0x1A4); model 2's is the flight's position.
- **Model 1** follows model 0 at its anchor: same turn, tilt and scale, with its own roll growing by 6,552 a frame.
- **Model 0** (020C213C) sits at the anchor, moved by the shake along the turn's side and up.
- **Hiding** (020C20A4, with view flag bit 1): models 0 and 1 hide (head 4) beyond 1,048,576 in z. Otherwise they show or hide by whether they are above the rig's fourth reach plus half its first.

It matched 12,000 frames: 6,057 with the alternate reaches and 5,970 checking the models' heights, 4,927 of them hiding the ship.

`setupScene` holds the setups of the scenes from the table at 020DB2C8. The rig lives in the work area, so the scene record holds it too. Every setup clears view flag bit 1, sets the flags to bit 6 plus its own and copies the tilt and turn to models 0 and 1 (020C6924 to 020C7C04):

| Scene | Setup |
| --- | --- |
| 0 | The anchor below and behind, turned 2,730, heading for (−19,661, 30,720, 24,576); rig mode 6 on (0, 0, −57,344); every particle scatters 1 to 16 times its spread from (0, 57,344, 32,768), then keeps (0, 57,344, 102,400) as its origin |
| 1 | Stops and waits 10,020 |
| 2 | A narrower view (sine 2,048); the anchor heads 30 units off at ±29,120 from the rig's eye at full speed (9,011); rig modes 2 and 0 |
| 3 | A narrow view (sine 1,266); the anchor heads far ahead; rig modes 2 and 0 |
| 4 | Turned about (32,760), heading back; rig mode 6 |
| 5, 10 | Parked out of sight at (−1,228,800, −1,228,800, 1,228,800), models 0 and 1 hidden, the rig cleared |
| 6 to 9 | Along the paths at 020DAFD0, 020DAFB0, 020DAFF0 and 020DB25C (9 also stops the spin); rig mode 6; the particles placed (020C73D8: sent from the anchor as kind 1, then mode 1, range 225,280, spread 28,672) |
| 11 | The nod, its side by whether the anchor is above 36,864 |
| 12, 13 | The swing, its side by the anchor's x; 12 also aims at the anchor and settles |

Each setup that sets the rig runs its alternate mode and then its main mode once. The comparison ran 200 setups of each of scenes 0 to 14 from the cartridge's table on a random work area. It matched the scene, the rig, the camera with its lens (4,000 builds), models 0 to 2 and all 70 particles (70,000 timer readings).

The opening is scene 14. Its setup (020C675C) loads model 2 (020C253C, `loadFlight`) into the view's +0x150 and places it at (0, 491,520, 819,200). It picks a path (020DB380 or 020DB340) and the swing's side from the anchor's x, and sets models 0 and 1 to full scale. It turns every particle to mode 5 along the scene's angles and starts the opening's phase (work+0x185C) at 1. Its frame (020C4718, `runOpening`) bobs the ship while it is stopped, then by phase:
- **1** (020C4DD0): model 2 flies toward the rig's eye at 3,277 a frame; then the particles move. Within 335,872 the ship also shrinks, and within 98,304 phase 2 begins.
- **2** (020C4E64): the ship shrinks 33 a frame and steers on, its speed cut to 94% after speeding up. The roll is held at 1,456 or 64,064 by the swing's side. Once its scale is below 33 it vanishes and the title sprite (at work+0x558) appears (020C4F54): placed by work+0x91A, with its callback 020D53F4 and a countdown of 8,350 in the view's +0x160. Phase 3 begins.
- **3**: the countdown runs down by 167; below zero the title's flag 2 is set and phase 4 begins.
- **4**: the task 020C1C70 starts (02010AAC), and the opening ends.

[The opening's comparison](../tests/credits_flight_reference.py) ran 8,000 frames on from one another: 31 arrivals, 87 ships shrunk away and 100 tasks started.

After the models, the frame (020C1E78) sets the camera (020C2288, through 02019B7C) and draws the particles (020C2984, `drawParticles`). It draws each particle straight into the geometry engine as a thin white triangle (polygon attributes 0x3F1000D0, colour 0x7FFF), from its position along its trail, in 18 writes, and then clears the trail. 300 drawings of all 70 particles matched, 378,000 writes.

The table at 020DAF74 is the frame's states (work+0x1810):

| State | Entry | What it does |
| --- | --- | --- |
| 0 | 020C236C | Loads the view, the five models and their animations (020C253C, 0202AF74, 0202F310). Parks models 3 and 4 and the flight far away, runs scene 10's setup and goes to state 4 |
| 1 | 020C2334 | Runs the scene's setup and goes to state 4 |
| 2, 3 | 020C2324, 020C2314 | Go to state 4 |
| 4 | 020C22D4 | Reads the clock (02010F74) and runs the scene (`runScene`) |
| 5 | 020C22A4 | Frees models 0 and 1 (020C2838), stops (02010A88) and goes to state 6 |
| 6 | 020C22A0 | Nothing |

[Credits models](../game/story/credits_models.hpp) covers states 0 and 5, the frame dispatcher at 020C1E78 and the resource tables at 020DB0D0. The loader (020C253C) releases an active slot first, then loads its model, texture and animation tracks. Resource 0xC53 means absent. Only rows 0, 3 and 10 have a third animation track. The release routine (020C2838) detaches tracks in reverse order before the texture and model. At exit only slots 0 and 1 are released.

The callbacks at 020C63A0 and 020C62BC multiply the ship's roll into the geometry matrix at node zero. For shadow nodes 1 to 9 the latter callback instead replaces the local rotation with the shadow's roll. [The comparison](../tests/credits_models_reference.py) matched 1,320 lifecycle operations, 1,200 callbacks and 120 frames of parked scene 10 across five dispatch states. Resource acquisition, model library calls and scene setup were stubbed for lifecycle tests. The dispatch test runs the scene and counts particle writes with host calls stubbed.

The [launcher](../game/core/launcher.hpp) (`Seq_Launcher` in overlay 10) is a menu of the developers that starts every scene directly. Nothing in the game leads to it. It plays random music for two minutes at a time.

The [launcher drawing comparison](../tests/launcher_reference.py) follows the icon and label calls of 02096678 for 2,145 frames across 11 groups. A group change removes the old scene icons and places up to 24 replacements. The two description lines start at y = 128 for a group and y = 152 for a scene. The build date uses the other text buffer. The comparison checks the launch address on a press of Start and separately checks the palette nibble at 02096F14. It intercepts allocation and font rendering.

The launcher icon waits eight frames, grows by one eighth per frame and retires at the same rate. Its zero-scale frame still runs the sprite script. The comparison covers 3,000 setups, draws and updates. Another 1,000 cases exercise 02095B94, including the first 11 group icons, frame submission, the two fades and teardown. The dispatcher test stubs display services and 02095EB4. A [separate comparison](../tests/launcher_resources_reference.py) checks the [resource initializer](../game/core/launcher_resources.hpp) over 256 setups, including both display masks, eight layer controls, graphics section offsets, text surfaces and 4,608 cleanup notifications. The low-level video reset and transfers are external. Group icon setup leaves the bank word on the stack uninitialized, so the test excludes that word. When outstanding work at +0x15F3C cannot drain, the original spins. The native dispatcher returns with the work still allocated so the caller can retry. Only drainable cases enter the teardown comparison.

The comparisons cover the [story scenes](../tests/story_reference.py), the [credits](../tests/staff_reference.py) and the [launcher](../tests/launcher_reference.py).

## Incubator

The incubator (overlay 2) has four [chambers](../game/incubator/chamber.hpp) for two Spectrobes each. Who lives where is noted in the records: byte 19 holds the chamber plus 8, and bit 3 of byte 18 the place.

- **Light**: the first of the four lights suits everyone. Each of the others is good for one of the three elements and bad for another.
- **Aging**: the time until a Spectrobe can evolve runs down by the clock of the DS, also while the game is off. An unhappy one needs two seconds for one, a happy one two thirds of a second. An absence of more than 414 days counts for nothing, because the number of frames overflows.
- **Evolution**: when the time is over, some species also need a certain level or trait. The next form has the number plus 100. It inherits an eighth of the health and a tenth of attack and defense.
- **Friendship**: two partners become friends after five hours together. Because of a mistake in the original, friends are only recognized when the first has the smaller number.
- **[Feeding](../game/incubator/feeding.hpp)**: minerals add points to the traits, one point per frame. A happy Spectrobe gets 150 percent of the good effects and an unhappy one 80 percent. Bad effects stay as they are. Every growth also raises the level.
- **[Mineral tray](../game/incubator/mineral_tray.hpp)**: up to five minerals come along. Those for evolution and color must be eaten alone, and the diamond cannot be eaten.
- **[Movement](../game/incubator/walker.hpp)**: each partner wanders on its own half and walks to the nearest mineral that nobody eats. When the two bump into each other, the one that moved turns away. Its mood shows after fifteen calm seconds, and it keeps showing when it wants to evolve.
- **[Ring menu](../game/incubator/ring_menu.hpp)**: the lights, the custom parts of a Spectrobe and the four chambers stand on a ring. The entry that is touched comes to the front on the shorter way, and a swipe or a button turns the ring by one. In the room with the chambers the next turn has to wait until the last lamp is folded up, 23 frames.
- **Custom parts**: a grown Spectrobe can change to any part that the player has for its form. The old part goes back to the others.
- **[Room](../game/incubator/room.hpp)**: from here the player reaches everything else. The menu slides in from the lower right corner.
  - A partner who is stroked for 16 frames shows its mood, and time passes twice as fast for it. A tap on one who wants to evolve starts the evolution.
  - The player drags the minerals from a tray at the top to the ground. Nobody can leave while one still lies there.
- **[Moving](../game/incubator/moving.hpp)**: a Spectrobe moves between the chamber and the team or the storage, and every move starts or ends in the chamber.
  - Only a child can go along with the player and a child cannot fight. One without health stays where it is.
  - Whoever comes into the storage becomes the first of the list.
  - The game asks before it lets the player leave without a fighter in the first two places of the team.
  - Time on this screen still counts for those who lived in the chamber before.
- **[Evolution scene](../game/incubator/evolution.hpp)**: the player rubs the partner until it glows, and then it changes behind a white screen. Each pixel under the brush takes the color of a hidden picture, whose tiles can be turned over (`glow::reveal`, 020A6FC0).
  - The pen has to go 32 pixels over the partner and stay down for twelve frames. When it stops too early, the partner trembles for eight frames.
  - A tap on the partner that closes the hint counts as enough, because the way is then measured from the corner of the screen.
  - A pause of 60 frames was meant to follow, but its counter still holds the time of the hint.

The [first comparison](../tests/incubator_reference.py) plays 600 visits with 2,033 meals and 5,049 actions on 500 trays. The [second](../tests/walker_reference.py) follows both partners for 240,000 frames. The [third](../tests/ring_menu_reference.py) turns the three rings for 90,000 frames and changes 1,906 parts. The [fourth](../tests/room_reference.py) plays 400 visits to the room with the original buttons for 84,661 frames. The [fifth](../tests/moving_reference.py) moves Spectrobes 2,737 times in 72,111 frames and compares the whole storage afterwards. These two replace the test of what lies under the pen, which needs the 3D models. The [sixth](../tests/evolution_reference.py) plays 300 evolutions for 330,590 frames and compares every dab of the brush.

The pictures of these screens run as callbacks of the sprite library.

- **[Mineral tray](../game/incubator/mineral_pictures.hpp)**: the list has 20 icons that go around while it scrolls. The icon of the chosen mineral is erased, because a sprite with its name and number lies over it. Each trait shows a sign and two digits, and three minerals that fill a trait up have a sign of their own.
- **[Moving](../game/incubator/moving_pictures.hpp)**: the list works in the same way. A frame has the color of the Spectrobe's element, or gray without health. While one is dragged, a mark shows its friend in the list. It is looked up only when the drag starts, and stays away if the friend is not in view then. `MovingList` draws the frames and papers on rings of 32 lines, and leaves four and a half lines free above the first row.
- **[Panels](../game/incubator/panel_pictures.hpp)**: the ways back, the questions, the lines with the traits, the names of the chamber and the messages over it. The key that opens the evolution's question does not answer it in the same frame. One setup divides by four instead of three, but the next frame puts the digit right.
- **[Room](../game/incubator/room_pictures.hpp)**: an arrow over a partner is there for 30 frames out of 40. Signs of a feeling fly in, drop and return less often each time. The camera comes to a partner by three units a frame, and the larger forms are seen from farther away.
- **[Partners](../game/incubator/partner_panel.hpp)**: the lower screen of a chamber. The bars are built of up to five tiles, the largest first, and grow to the left on the right side. The panel tells whether the friend of each one is here or away.
- **[Rings](../game/incubator/ring_pictures.hpp)**: the models of the lights, parts and chambers, the lamps, the backgrounds, and the case that bursts when a Spectrobe changes.

The comparisons matched 100,000 updates of the [27 callbacks of the tray](../tests/mineral_pictures_reference.py), 120,000 of the [48 of the moving screen](../tests/moving_pictures_reference.py) and 120,000 of the [48 of the panels](../tests/panel_pictures_reference.py), together with the 192 records that show them. The text library, the icons and transfers are recorded instead of run. The two callbacks that drag something, 020A16E0 and 020B1060, are part of the rules above and are not in these counts. Those of the [room](../tests/room_pictures_reference.py), the [partners](../tests/partner_panel_reference.py) and the [rings](../tests/ring_pictures_reference.py) also cover all model files.

## Shops

Overlay 3 has four [shops](../game/shop/shop.hpp): battle items, tools, equipment and one that buys minerals. They work alike. The player drags a ware to a box at the top, which asks for one, three or five, and answers a question. The goods depend on events 191 and 227.

- Tools and equipment are sold once. The first tool comes with four uses.
- Nobody can carry more than 99 of a battle item. If there is room for fewer than asked, the player gets and pays for those, but the question still names the price of all of them.
- The equipment shop has four pages. A tab needs eight frames to turn one, and the pen does nothing during that time.
- The list of minerals scrolls with a slider, with arrows, or when a row at the edge is touched. The arrows also work during a question.
- The limit of 128 pieces of one mineral is a trap. The shop reads the number as -128, so selling them costs money and leaves none.

The [money counter](../game/shop/money_counter.hpp) rolls in steps of 1, 11, 111 or 1,111, depending on the difference.

The [comparison](../tests/shop_reference.py) visits the shops 240 times with the original steps, buttons and tabs. It matches 82,227 frames with 443 trades, and 120,000 frames of the counter.

The [pictures of the shops](../game/shop/shop_pictures.hpp) are shared by all four, with a table of records for each. The coins next to the box slide for each step of the number. The [picture comparison](../tests/shop_pictures_reference.py) matched 120,000 updates of 103 callbacks and 239 records. Its traits stay below 1,000, which is all that the digits can show.

The [backgrounds and models](../game/shop/shop_rooms.hpp) of the shops and the picture book match in [another comparison](../tests/shop_rooms_reference.py): 114 files, the equipment that the player tries on, and the Spectrobes of the viewer with their stages. A suit is the player's own model with another texture.

## Picture book

`Seq_Pict_selc` in overlay 3 shows the [Spectrobes that the player has seen](../game/book/picture_book.hpp). One page lists 25 families, the other the special forms that the player owns. Dragging an entry to the box at the top opens the viewer `Seq_Pict_view_spe`.

- A family of three can be opened once one of them is known. The last three families have a single form and react only when it is known.
- The book remembers its place for the way back from the viewer. The first tab arrives during the fade-in and leaves the lists alone. A comparison of the rules without the fade had suggested that it takes them back to the start.
- The button to leave works once. If the player presses it while a page turns, the tab cancels it when it arrives. After that the only way out is through the viewer.

The [comparison](../tests/picture_book_reference.py) plays 300 visits with the original controls in 57,839 frames.

Its [pictures](../game/book/book_pictures.hpp) follow the scroll of the names on the upper screen. Eight names and six rows of icons share their tiles, so each is drawn again when it comes into view. Once the names stop at the entry that the player holds, its plate moves out by 8 pixels, lights run over the known forms, and an arrow leads to the form of the last three families. A hint appears after a second. The [picture comparison](../tests/book_pictures_reference.py) matched 120,000 updates of 40 callbacks and 292 records. On the page of the special forms the original also reads behind its table for names below the screen. Only the first of these is ever drawn, with the scrolling speed as its form; the reconstruction does the same for it, and this test leaves them out.

The [whole scene](../game/book/book_scene.hpp) (020A2E94, 020A27CC) loads the files, scrolls the maps of both screens, fades, and runs the rules in the middle of the sprite list as the original does. It runs in the browser, see "Running the recovered code". The [comparison](../tests/book_scene_reference.py) runs the original scene with the cartridge's files next to the app. All colors, tiles, maps, sprites and display registers of both screens are the same in 8,755 frames of 40 visits.

The [viewer](../game/book/picture_viewer.hpp) (`Seq_Pict_view_spe`, 020A80CC) shows the chosen family or the special forms:

- Arrows lead between the child, the grown and the evolved form. The model shrinks, the next form comes in with its first known colour and part, and grows again. An unknown form shows no model.
- A colour button reacts only in the frame after its colour or form changed. Choosing a colour loads the model again at its full size and keeps its turn.
- Two pairs of buttons turn the custom part forward or back, one place every twelve frames, past the parts that the player does not know. The forms arrows still work while a part turns, and the end of the turn takes the viewer back to waiting. That way it can even forget that the player asked to leave.
- L and R turn the model by one degree a frame. B or the button at the top right leaves after 50 frames; it works once.
- The special forms only grow, turn and leave.

The [comparison](../tests/picture_viewer_reference.py) runs 600 visits with the original buttons in 244,805 frames, 512 of them to the end.

## Item screen

`Seq_ItemSel` in overlay 7 shows the [player's belongings](../game/items/item_screen.hpp). It opens with the battle items and the equipment, or with the fossils and the minerals. Each pair shares two tabs.

- Dropping a battle item on the left circle at the top uses it. Healing items need somebody who is hurt, and only Revive wakes up the fainted. Some also heal the player.
- The Jet Pack takes the player out of the field after a question. Twelve maps do not allow it.
- Dropping a fossil on the right circle throws it away after a question. Before event 162 the game refuses.
- The first tap on an answer moves the cursor and the second one confirms it. The cursor starts on No.

The [comparison](../tests/item_screen_reference.py) plays 300 visits with the original controls in 159,533 frames and compares the lists and the save after each action.

## Spectrobe list

`Seq_SpeNameSel` in overlay 7 lists the [stored Spectrobes](../game/storage/spectrobe_list.hpp) without those of the team and the incubator. The player picks one to look at or to release. The same scene shows the collected custom parts.

- Four tabs sort by family, species, element or level. Equal ones keep their order from the last sorting.
- With L or R held down, the description stays open after the player lets go.
- A Spectrobe that is released should be forgotten by its friends. This works for the team only. For the stored ones, the original checks if a place of the storage is in use, but then searches the save at the same offset behind the team. It can clear an unrelated number there, and the stored friends keep the old one. The native code leaves both alone.

The [comparison](../tests/spectrobe_list_reference.py) plays 200 visits in 58,261 frames with 144 releases. [Scrolling, selecting and the questions](../game/items/list_screen.hpp) are the same code as in the item screen.

The lab can also sort the storage itself. [storage_order.hpp](../game/save/storage_order.hpp) (02012224) uses the library's quicksort with four orders, by number or by family and either way, and two for the fossils. [character_codes.hpp](../game/core/character_codes.hpp) (020120BC) turns UTF-16 names from the network into characters of the font through a hash table of 521 places. The [comparison](../tests/storage_order_reference.py) covers both.

## Equipment screen

`Seq_BtlSetRallen` and `Seq_BtlSetRallenCom` in overlay 7 change the [player's equipment](../game/items/equipment_screen.hpp). The second one opens for a battle against another player and ends when the connection is lost, which is not part of the native code.

- The six slots are the guard, two weapons, the armor, the item for quick use and the Ultimate form. The save keeps them from +0x1574 on, with the last two swapped. The tab for the Ultimate forms appears with the first one.
- The armor sets the health to 100 and its own points. Weaker armor also takes the health that goes beyond it, and better armor does not heal.
- Only the armor has enough entries to scroll. On the other tabs the bar and the arrows are hidden.

The [comparison](../tests/equipment_screen_reference.py) plays 200 visits in 61,124 frames with 2,778 changes, and compares the sums that the screen shows for health, attack and defense.

## Communication menu

The wireless scenes of overlay 7 run programs of steps (020CBD60). A program lists functions; the one in use is called once a frame until it moves on, and the last one can name the next program. Overlay 7 holds 30 such programs.

`Seq_WLMenu` runs the program at 020E57E8: the [communication menu](../game/wireless/communication_menu.hpp). Three models stand on a ring, and the one in front is the choice of last time (save+0x1948).

- Left and right, a drag of more than 50 pixels, or a tap on another model turn the ring by a third in 15 frames, the shorter way. Below y = 80 a drag turns it the other way round.
- A touched model comes forward (its depth goes from 0x2333 to 0x1B33). The hit test projects two of its corners to the screen, so the native code asks the host for the projection.
- A, or a tap on the model in front, chooses it and starts the program at 020E5740. B or the corner at the top right waits 40 frames, fades to white and leaves for the scene at 02074F38.

The [comparison](../tests/communication_menu_reference.py) runs the original program with the same simple projection on both sides, whose boxes can overlap: 500 visits in 121,031 frames with 2,687 turns, 205 choices and 293 ways back.

After a choice the program at 020E5740 shows the [nearby games](../game/wireless/host_list.hpp). It starts the wireless library, searches, and keeps up to 16 stations:

- The library calls 020CA668 for every beacon it hears. A beacon counts only for game 26 and the same kind of play (save+0x1948). A known station (by its address) lives on for 1800 more frames, or leaves the list when it is full; a new open one takes the lowest free slot. A station that is not heard for 1800 frames leaves too.
- Rows are 32 pixels high. A tap on a row joins that game (program 020E58CC) and scrolls the row into view; the button at the top left opens a game of one's own (020E5800). B or the corner at the top right go back to the menu once the library has stopped.
- The scroll bar follows the pen (0 to 109 for 0 to 367 pixels), and each tap on its arrows scrolls by one row.
- The first two kinds of play take 2 players, the third 16 (save+0x1950).

The [comparison](../tests/host_list_reference.py) answers the scene's requests to the library with a small state machine and feeds the original callback random beacons, which stop in some visits so that the stations time out: 400 visits in 199,444 frames with 46,354 beacons and 307 timeouts, of which 261 joined a game, 29 opened their own and 106 went back. With a choice beyond 2, which the menu cannot give, the setup (020C7D3C) writes through a stale register into the scene's own data.

A guest who joins goes on to the [waiting room](../game/wireless/guest_room.hpp) at 020E58CC:

- The setup puts the host's name and address (+84 and +4 of its beacon) in the first free slot of the players (save+0x1958, 28 bytes each), then asks the library to join, with the kind of play and the player limit, while it is idle. A link that does not stand within 1800 frames gives up and the scene starts the communication menu anew.
- The host's messages (020CA224) bring players with the slots taken, players who left, and the notices -4 (ready), -3 (starting) and -2 (host gone). The scroll bar of the host list (shared in [link_scroll.hpp](../game/wireless/link_scroll.hpp)) shows for six players or more.
- B or the corner leave for the list of nearby games once the link is down. When the host starts, the screens fade to white after the host is ready, the link drops, and the save keeps the game: the pair's address and names for one-on-one play, or for 16 players a table of entrants (save+0x1680, 36 bytes each with the slot and 16 less the slot), the guests' order (save+0x18C0) and the number of rounds by player count (020DB0D8).
- The library's copy helper 02042738 takes its source first, like MI_CpuCopy8.

The [comparison](../tests/guest_room_reference.py) plays the host and the library: 300 guests in 302,345 frames with 7,867 players joining, of whom 94 began a game, 131 went back to the list and 71 lost the link. It also calls 020CB050 on its own with 3,000 random sets of slots and limits.

A player who opens a game runs the [host's room](../game/wireless/host_room.hpp) at 020E5800, the other side of the same exchange. The save's part of it is the [link record](../game/wireless/link_record.hpp).

- The setup takes the first slot with the owner's nickname and the station's address. When the library is ready to host, the scene notes the kind of play (save+0x1956), describes the game (choice, player count and name, kept at work+0x1282) and starts hosting.
- A guest who asks to join (020CA4F4) needs the same kind of play and a free place; it takes the slot the library gave it, and once the game is full the library takes no more. A guest who drops (020CA3C8) frees the slot and opens the game again.
- Each frame one slot goes to all guests (0202521C), its player or that it is empty, round the slots in turn; the next waits until the library answers (020CA328). A change of members updates the beacon's count, but not while the last change is still on its way (save+0x1B6C, cleared by 020CA208).
- The start button needs exactly two players for one-on-one play and at least three for a game of 16. It closes the game: newcomers are turned away (020C9FAC) and a guest who drops is only noted (save+0x1B68). The guests then hear the notice to start in place of a slot, then every slot once more and the notice that all is ready; with too few players left the link gives up.
- B or the corner tell the guests that the host leaves, or leave at once when no guest is linked. The host fades and starts the game like a guest, but keeps the guest's address and notes that it hosted (save+0x164A).

The [comparison](../tests/host_room_reference.py) plays the library and the guests, who join, drop and get turned away, with sends and answers that fail at random: 300 hosts in 377,327 frames with 1,775 guests joining, 965 dropping and 44,038 messages, of which 169 began a game, 68 went back to the list and 44 lost the link.

A game ends in a one-step program (020E5998 for the host, 020E5B0C for a guest) that notes the return (save+0x194C). For the two kinds of play with rounds it starts the [rules room](../game/wireless/rules_room.hpp), 020E5CC8 or 020E4EA0; for the other it goes to the scene at 02074920.

- The host opens the game again under the kind 3 or 4, and only players of the last game may link (020CA434 checks their addresses). A guest links to the host's address (save+0x196E). The room starts once every member is linked.
- The stations run in lockstep. Each frame the library shares four bytes from every station (020A70A8 copies them to work+0x12A2): its state, and from the host the bitmap of linked stations. The guests show state 4; the host shows the command it chose last, which stands until the next one. Every station carries out the host's command (020C44D4) once all linked guests show 4, and does so again each frame while it stands.
- The commands choose a row, change the number of rounds (1 to 5 one-on-one, 3 to 7 for 16 players) or a second setting (0 to 5 or 0 to 3), each wrapping round, flip one of two switches, start the next round or leave. The settings are signed bytes, and each way checks only the end it runs into.
- Leaving waits 40 frames, fades, stops the library and returns to the menu through the scene at 0207495C. Starting waits 40 frames and runs the next round's program (020E4F00 or 020E5104 for the host, 020E4F3C or 020E5B18 for a guest).

The [comparison](../tests/rules_room_reference.py) plays the library and the other stations: 400 rooms in 404,459 frames with 184,744 commands shared, 242 players let back in and 5,196 turned away (some with the host's own address), of which 242 started the next round, 133 went back to the menu and 24 lost the link, and the two return programs for every kind of play.

Before each round of one-on-one play the two stations show the [menu of the round](../game/wireless/duel_setup.hpp): 020E4F00 for the host, 020E4F3C for the guest.

- The players pick the battle, a change of team (the scene at 020740B0) or of items (02073E1C); both come back to this program. The host leaves with B or the corner, and the guest follows when the host shows state 20.
- From here the stations agree through shared states: 20 to leave, 22 to fight, 23 once linked for the battle and 24 once the transfer is over. A player who picks the team or the items while the other decides shows 21 and goes back to the menu.
- For a battle each station marks a linked battle (0201683C: mode 2 at save+0x10AA, four bytes cleared in both team records), heals the player (save+0x15FC from +0x15FE) and builds its own team record (020168A0): the host's at save+0x990, the guest's at save+0xD08. The library is set up anew under the kinds 5 and 6, the block transfer opens, each station sends its record, and the received one replaces the other's.
- The battle scene is 02074DD0, which then runs 020E5590 for the host or 020E5098 for the guest.

The [comparison](../tests/duel_setup_reference.py) plays the other station, the library and the transfer: 300 menus in 92,807 frames with 64 transfers and 189 changes of mind, ending in 63 battles, 68 team changes, 76 item changes, 82 returns to the menu and 11 lost links.

Before a game of 16 the host arranges the [table](../game/wireless/tournament_bracket.hpp) (020E5104) while the guests watch it fill in (020E5B18).

- The host picks a guest's row from the list under the table and lets go of it on the button that seats it. The host can clear the table (45), start (44) once every guest has a place, or go back to the rules (43) before the first round (start[5] counts the rounds). Each command is carried out by every station once all guests show the idle state 42.
- Only an even number of the guests who started can take part (the count of `startMembers` without the host, rounded down). With an odd number one is left out. A guest without a place goes to 020E5854 instead of 020E5068, and the host goes on to 020E5968.
- The host keeps showing its last command and never puts it back to 42, so a seat is given again for every frame the shared data shows it. Past 16 places the original writes on into the save.
- The table's list scrolls 119 pixels over a bar of 101. This is the same scroll bar as in the rooms, now in [link_scroll.hpp](../game/wireless/link_scroll.hpp) with these sizes.

The [comparison](../tests/tournament_bracket_reference.py) plays the other stations, the library and the pen's gestures: 400 tables in 362,093 frames with up to 15 places and 544 refusals, ending 69 times on to the rounds, 71 left out, 210 back to the rules and 21 lost links.

Before each round of 16 every station [links anew](../game/wireless/tournament_link.hpp):

- The organiser, the DS that hosted the game, hosts everyone again under the kind 10 for up to 16 players (020E5968), letting in only the game's players. It clears who reported and who ran out of time (save+0x1902 and +0x1904) and goes on to 020E56E0 after 300 frames.
- A guest with a place (020E5068) is paired with the guest beside it in the table, and the lower slot hosts the pair under the kind 11. The pair record gets the other's address, both names with the host's player first, and a byte of each entrant's counters in the rules (start[3] and start[4]). Once the host's player taps the screen (state 67) and the other shows 66, both go on to the menu of the round.
- A guest without a place (020E5854) joins the organiser to watch, telling its number, and goes on to 020E59B0 after 300 frames.
- The library's five frame sizes (02024D08 to 02024CC8) are 4, 32, 2, 0 and 1 for the game of 16 and 4, 0, 1, 0 and 1 for a pair.

The [comparison](../tests/tournament_link_reference.py) plays the library and the other stations: 600 links in 283,256 frames, the organiser going on 171 times, players 71 times hosting and 95 joining, spectators 172 times, with 91 lost links among them.

While the pairs play, the [organiser's screen](../game/wireless/tournament_organiser.hpp) (020E56E0) keeps the table.

- The library's connection check fills in who reported (save+0x1902) and the entrants' counters. The screen passes each result on to the first linked guest that lacks it, the lowest slot first (0202521C, cleared again by 020CA1E4).
- When results arrive the guests are ranked again by whether they started, whether they reported, their score and their last seed (020B4408 with 020B44CC). The ranking uses the library's [quicksort](../game/core/library_sort.hpp) (0205715C), ported step for step because guests that compare equal keep the order it leaves them in.
- A clock runs while results are missing. At ten minutes, or at the organiser's word after two with at least three stations linked, no more stations are let in, the beacon says the round is closing, and the guests still out are marked (save+0x1904). With fewer than three stations the word ends the game instead (65).
- The next round (64) waits until every linked guest has shared all the results. It then drops the late guests from `startMembers` and goes on to 020E4F6C. The end of the game marks the link 3 and fades out to the communication menu.

The [comparison](../tests/tournament_organiser_reference.py) varies the starting roster independently of the current members, exercises scores around the report bonus and presses the button edges. Across 300 rounds it matched 129,810 frames, including 7,940 reports passed on and 156 closings. Of those rounds, 224 advanced and 75 ended the game. One reached the frame limit.

The [spectator screen](../game/wireless/tournament_spectator.hpp) (020E59B0) takes reports from the organiser at 020CA174 and publishes the mask of known results. It redraws the table when the mask changes or the guest turns the page. Command 64 starts a 40-frame wait, then removes seated players who never reported from the starting roster. Command 65 fades out and resets the link. The [comparison](../tests/tournament_spectator_reference.py) matched 239,482 frames in 300 rounds with 9,047 valid reports, 193 advances and 107 exits.

A pair [comes back](../game/wireless/tournament_return.hpp) from its battle through 020E4EE8. Both stations show 62, part, scan for the organiser's beacon (020CA5F8) and join it under the kind 10 with their number and result. The beacon has a word that says the round is closing and the number of the round. If either does not fit, or a step takes more than 1,800 frames, the station goes back to the menu with 6 at save+0x1B60. The other steps of the program are the spectator's. The [comparison](../tests/tournament_return_reference.py) matched 166,365 frames of 400 pairs, 255 back at the table, 83 too late and 62 with a lost link.

Between rounds the [shared command handler](../game/wireless/tournament_intermission.hpp) (020AB8B4) accepts 69 to quit or 70 to advance once the linked guests show 68. Both paths wait 40 frames. The spectator list (020AA740) redraws on a 32-pixel row change. On quit the spectator fades both screens (020AA6D0) and polls the link for up to 1,800 frames (020AA54C). A normal shutdown leaves linkOpen at 5, a timeout resets it to 0. On advance the zero-based round at save+0x167D increases and the spectator goes to the table (020E5B18) or the final screen (020E4FE4). The [step comparison](../tests/tournament_intermission_reference.py) covers 4,000 cases with wireless calls and drawing stubbed.

The organiser (020E4F6C) can leave early with B or the upper right corner until the last round. Left selects Yes, right selects No, and A confirms. During shutdown only the organiser waits until no guests remain before requesting cancellation. The two screens clear the report mask before [ranking](../game/wireless/tournament_ranking.hpp). Their [replay](../tests/tournament_intermission_reference.py) matched 28,210 frames from setup to exit across 240 visits, including 110 quits.

On the [standings screen](../game/wireless/tournament_standings.hpp) (020E56F8) the organiser drags a guest into one of three places and can clear the podium. The command carries the slot numbers in the low three nibbles, with 1 in the high nibble. Every station waits until linked guests show 71 before accepting it. After disconnection the organiser waits 300 frames, the guests (020E4FE4) wait 480, then A continues to the menu through 0207495C. On timeout they return directly through 02074614.

The [replay](../tests/tournament_standings_reference.py) covers 68,792 frames, 47 placements and 59 guest ceremonies. Placed guests hear music 51 and show their armor and guard at twice normal scale. The others hear music 46. The [equipment selectors](../game/items/equipment_model.hpp) return the resources, tracks and starting values for the models. Loading and drawing them remain host calls.

### Wireless trade

Choice 1 in `afterGame` (020C5200 and 020C5154) loads through 02074920. The [trade menu](../game/wireless/trade_menu.hpp) runs program 020E508C on the host and 020E50A4 on the guest. Both stations publish 31. The host then waits for guests to report 32 before acting on 33 for Spectrobes, 34 for parts, 35 for fossils or 36 to quit. The category at save+1B18 is zero based. The [menu comparison](../tests/trade_menu_reference.py) covers 300 visits, including four timeouts.

The [offer programs](../game/wireless/trade_scene.hpp) at 020E5BC0 and 020E4E58 share the update at 020B4854. They build a [five-column grid](../game/wireless/trade_list.hpp) from the 256 storage slots, 138 part counters or 99 fossil slots. They skip empty entries and Spectrobes assigned to the team or the incubator. Spectrobes sort by family, species, element or descending level. Parts sort by family and part number. Fossils keep their order. The [list comparison](../tests/trade_list_reference.py) checks 74,346 rows and 900 sorts.

The [offer controller](../game/wireless/trade_offers.hpp) accepts a drop within 13 pixels of (129, 17). The receive and send callbacks are 020CA0F0 and 020CA148. From idle (37) a player can go back (38). Both players must accept (39). Refusal (40) withdraws the local offer. After a successful exchange the game records 1 at save+1B1C, saves through 020748E4 and reenters the offer program. Both players resume with 41.

The [exchange](../game/wireless/trade_exchange.hpp) updates the inventory after 180 frames. It transmits a 64-byte record even when only the first four bytes change for a part or fossil. As with release from the Spectrobe list, the port limits friendship cleanup to team entries. The [comparison](../tests/trade_offers_reference.py) checks 16,000 controller steps and 360 inventory exchanges. The [screen replay](../tests/trade_scene_reference.py) adds 16,262 frames in 72 visits, including 24 refusals, scrolling, tab changes and reentry. Drawing, sound and packet transport use host services.

The [paired native test](../tests/trade_pair.hpp) connects a host and guest through the previous frame's shared words. They choose fossils, exchange packets and disagree on the first offer. The guest replaces its fossil. Both stations accept, update the cases on frame 180, save and return. The test checks the rebuilt lists and the guest's request to leave. It uses simulated storage and packet delivery.

### When the link fails

A wireless game that breaks off ends in `Seq_WLMenuError` (steps at 020DFF64). The [native screen](../game/wireless/wireless_error.hpp) runs four tasks on the local stack:

- **Fade in** from white, one step per frame on both screens.
- **Stop the link** (020CCDF0). Each frame it asks the wireless library for its state (02025D64). State 1 ends the session (02024FC8), 8 and 9 cancel it (0202514C), 3 waits, and the others reset it (02025058). States 0 and 10 clear save+0x1B64 and +0x1B68 and move on. Error 4 also sets bit 1 of the word at 020844E8.
- **Wait for A** (020CCD9C). The text backgrounds move every third frame of the counter at 027FFC3C. Error 1 cannot be dismissed, so that screen never ends.
- **Fade out** to white. Every frame after that copies save+0x1640 to +0x163C and asks for the load (0207495C) when save+0x194C is set, or for the scene at 02074650.

The text comes from save+0x1B60 through the table at 020DFF70, and the title from the kind of play (save+0x1948).

`Seq_DS2SpeFont` (steps at 020DFF8C) is a [page of the font](../game/graphics/font_viewer.hpp) for the developers, and nothing in the game starts it. The table at 020E8A00 holds 36 pages of 16 Unicode characters. Each row shows the glyph that 020120BC finds for the character, or 31 when the font lacks it. A turns the page and B leaves.

The [comparison](../tests/wireless_error_reference.py) plays 400 error screens in 79,402 frames against a random wireless library and checks the 21 texts. The font page matches 20,273 frames with 5,013 pages turned, and the characters drawn on all 36 pages.

`Seq_TeamSelMB` (steps at 020E03E8) shows the team before a battle and, for a course, asks whether to start. [course_team.hpp](../game/battle/course_team.hpp) covers the start, the question, the way out and the exits. The scene argument, kept at work+0x12A78, is 1 for a course and 2 for a linked game.

- **Start.** The screen fades in from white (020CE7D8), then waits until the pen is lifted before it places the team's sprites (020CE7A8, 020CFD00) and hands over to the team display.
- **Question (020CE4B0).** Yes sits at (75, 166) and No at (148, 166), each 40 × 20. The first tap on a button only moves the cursor there, and a tap anywhere skips the keys for that frame. Left and Right move the cursor and A answers, in the same frame if both are pressed. Yes waits 40 frames (020CE464), then fades both screens to white (020CE3C4) and ends the screen. No returns to the team. Without a course, 020CE6FC skips the question and goes straight to the wait.
- **Fades.** Each frame clears every bit of the two brightness registers except the mode bits 14 and 15, then moves one step, so other bits are lost on the way in and out.
- **Exits.** 020CDF80 clears save+0x1120. For a course it reads entry save+0x1B71 of course save+0x1B7C in the table at 020E91D8, where courses from 7 on read course 0. The entry's three species go to save+0x1080, +0x1084 and +0x1088, its fourth byte to save+0x109C, and the battle starts at 02074E0C. A linked game goes to the title at 02074650, and anything else returns to 020748A8. The other exit, 020CDF08, goes to 02074614.
- **Lost link.** 020CE264 fades out at once and jumps to the third step when a linked game loses its partner (02024D38). Every other frame runs the tasks and draws.
- **Team display (020CE874).** [team_display.hpp](../game/battle/team_display.hpp) holds the Spectrobe on the upper screen. The list puts the stored record under the cursor at work+0x11BA4+0x58. When that record's number differs from the one at +50, 020CE97C drops the five models and loads the new species through its 200-byte model record (020CECD4). Colour and part above 2 fall back to 0, and an empty place shows species 101. From +0x98 the record holds four addresses for each part; each one that is set adds a model of the custom part with its own texture and clips. The Spectrobe chooses the standing clips at +48 on its first bank. The part models also choose clip 0 on the second bank. 020CEC14 then sets the size from 02022E44 and animation 4 and stops the turn. While bit 0 or 3 of the flags is set and the number is not 0, the model plays animation 0 and turns by 100 a frame. Otherwise it stands. The screen opens with species 104 (020CE908).

- **Team list (020D40DC).** [team_list.hpp](../game/battle/team_list.hpp) holds the list, a sprite callback whose data (the sprite's +0x34) is work+0x11BA4. It does nothing while flag 0x100 or 0x600 is set. On page 2 it hands the sprite to 020D432C. A tap on a place picks it (020D3950: places 0 to 5 on the first page, place 6 alone on the others, from the boxes at 020E11A8 less 16, edges included). It plays sound 1, sets the cursor and the record on show (+0x58), and moves the sprite to the pen with its icon frame (020D43F0). While a place is picked the sprite follows the pen. Over another place the cursor moves there with its mark, and flag 2 is set. On release over another place it plays sound 2 and swaps the two 64-byte records (020D3A30, 020D3A54). When the number at +28 of the record on show changes, it redraws the icon (020D0848 with the record's +0 and +2).
- **Page switch (020D4498, 020D440C, 020D4524, 020D45EC, 020D46BC).** A second sprite switches between the team's page and the page of place 6. While a page shows, it is that page's button. The button lights (020D4A80 frame 2 or 3) while a place is picked or flag 8 is set, and goes back to frame 0 or 1 after; bits 64 and 128 of the list's flags remember which. When the list's page becomes 2, the button starts the fade out. The fade out darkens the screen (02089C10+0x80) by 0xCCCCC a frame from the list's +0x34 over 20 frames. It then flips the sprite's page (+0x49), resets the list (020D0B6C, with the cursor on place 0 or 6) and builds the new page's sprites (020D49D4, 020D4A80, 020D4B6C, 020D46F4). The fade in brightens over 20 frames, makes the sprite the new page's button and shows the page. It opens a window (0201C868) if flag 0x200 or 0x400 is set.

Two thirds of the scene's 36 functions are copies of `Seq_TeamSel`. The sprite callbacks around the list (020D0F00 to 020D5D00) are shared by the other screens of overlay 7. Each sprite template (020E8F30 to 020E9110, 12 bytes) names a setup callback, a frame callback and its picture data.

[page_sprites.hpp](../game/battle/page_sprites.hpp) holds the page builder 020D46F4 and the callbacks of the templates it places. The builder adds sprites through 0201CFF4 to the list at work+0x11B7C with the team list as their data, and steps the list's +0x46C as it goes so that each mark picks its picture:
- **Page 0** has ten sprites: the numbers of places 2 to 5 (020E902C), the cursor (020E8F30) and eight marks (020E8F90).
- **Page 1** has six sprites: the seventh place's element (020E90BC) and its frame (020E90F8), the arrow (020E8F48) and three marks (020E8FC0).

What the sprites do:
- **Hiding.** Each sprite hides (picture 0, a new animation) once the switch shows the other page (+4).
- **Numbers.** The numbers restart their animation when one of the records' +28 changes. They move off screen (x = 300) while a place is picked (flags 1 or 8).
- **Cursor.** The cursor waits 30 frames, then glides halfway to its place each frame (020D0818: down by halving, up rounding up). The places are the table at 020E04C8.
- **Arrow.** The arrow waits 30 frames too. While a place is picked it jumps to a random point (88 + 0–63, 96 + 0–63, from 02007A88) and glides there.
- **Element.** The element takes its picture from bits 7 to 10 of halfword +78 of the species row (020E91F4). Its setup falls back to the first picture above 9, but its frame does not, and reads on past the table. The row comes from 02022DE8, which only offsets each hundred and does not bound it; `speciesTableRow` now does the same.

The screen's own sprites are placed at the start by 020CFD00 (`teamPlacements`), on the lower screen:
- **Buttons.** The page button (188, 0), the sort button (88, 0), the done button (208, −7) and a fourth picture (80, 0) each slide in from 160 pixels to the right, 8 a frame over 20 frames. A tap on the page button (a 16-pixel box) or the sort button (44 × 16 at 92 or 136, by its state) plays sound 2 and sets the list's page to 2. The buttons then flip to their other look and callback once the page is no longer 2 (020D51C0, 020D5404); the sort button also clears the list's flags. The done button (48 × 17) or B plays sound 3 and starts 020CE6FC, both in the same frame if both happen. While flag 0x100 is set it shows its pressed look instead.
- **Icons.** Places 0 to 5 get an icon each (020E911C), and the seventh place gets its own (020E9098). Each icon takes a 26-byte picture of its own from the heap at 020844F4 with its palette (020E91A4 by place), drawn by 020D0848. An icon redraws when its record's number (or the seventh place's species) changes. When the page turns it slides out over 20 frames by 0xCCCCC (hidden on the page that has no such place), then slides back in and switches between its shown and hidden callbacks.
- **Drag mark.** The mark under a dragged icon (020D571C) follows the place the pen is over with that place's mark (020E90D4) while flags 1 and 2 are both set.

When the list opens, 020CFF2C (`listPlacements`) places 15 sprites:
- the row's arrow and its picture;
- the list itself, whose setup (020D4348) draws the icon of the record on show;
- the mark of the picked place or of the cursor (020D5800, pictures 020E90B0 and 020E9128 by the kind of place);
- the drag mark, the cursor and page 0's marks.

It then adds eight windows (0201C868, rows 512 to 624, +0x46C counting them) and calls 02022638 twice. The windows' callbacks keep their own record and draw through the text library, so they stay with the host.

The upper screen's status display has its own placement routine, 020CF75C (`statusPlacements`): 16 sprites, ten number tiles and eight windows. Its plain callbacks are recovered:
- **Signal.** On a link (work+0x12A78 = 2) a sprite shows the signal level (0204CA74, at most 3, pictures 020E9154). Otherwise the sprite is left to the library's own callback.
- **Stored marks.** A mark for each place shows while its Spectrobe's partner is stored. The partner is the number at +30, found among the 256 stored records (the list's +0x5C) by 020D07D0. A picked place hides it.
- **Partner mark.** Another mark shows while places 0 and 1 hold each other's partners.
- **Picked place.** Two pictures show over a picked place: one while its record is there (020D12E0), the other while L or R is also held (020D1354).
- **Pick.** A sprite plays once when a place is picked. On page 1 only the seventh place counts (020D0FBC).

The callbacks at 020D13E8 and 020D14F0 render a species description for IDs above 100 in a 24 by 8 tile strip. They transfer eight 768-byte rows at a stride of 1024 bytes. The marker at 020D17E0 has four parts. The chart at 020D1B98 and 020D1C74 wraps four signed bonuses before clamping each to −2 through 2. The icons at 020D2128 through 020D23F8 are also in [page_sprites.hpp](../game/battle/page_sprites.hpp).

[status_windows.hpp](../game/battle/status_windows.hpp) covers 26 window callbacks at 020D251C through 020D38A4 and 020D594C through 020D5CDC, including cached values and serial numbers, HP, parts, species, nicknames, partners, prompts and list icons. At 020D2F3C the game requests two bytes but 020D2F9C writes three halfwords. Keep separate storage for the whole strip. [status_reference.py](../tests/status_reference.py) compares 5,000 sprite and 10,400 window updates with allocation and graphics calls stubbed.

[The comparison](../tests/page_sprites_reference.py) ran 65 callbacks in 60,000 frames on random sprites, lists, storage, pens and keys. The species table, the random numbers, the sounds, the task, the heap, the link level and the icon drawing were stubbed and recorded. It matched every field of the sprite and the list and every recorded call: 10,558 animations restarted, 12,008 sprites hidden, 20,437 moved, 308 frames with a sound, 275 ending the screen and 4,514 drawing an icon. The 51 placements of both pages, the start and the list with its windows matched as well. The harness keeps some indexes inside their tables, as the screen does: the cursor and the picked place stay on a place, the marks on a kind, and the slots that pick between two callbacks at 0 or 1.

The page's backgrounds (020D49D4, 020D4A80, 020D4B6C) are loads through the graphics library and stay with the host. So do the templates of the overlay's other screens and the windows. [The list's comparison](../tests/team_list_reference.py) matched 30,000 random frames, 18,910 of them with the list running: 1,894 places picked, 774 drags over another place and 761 swaps, with every sound, icon, field and record byte checked. It also matched 20,000 frames of the page switch: 8,075 of the buttons, 4,056 of the fade out (2,388 building a page), 3,889 of the fade in (328 opening a window) and 3,980 starts. [Its comparison](../tests/course_team_reference.py) matched 45,995 frames of the fades, the pen wait, the question and the wait from random starting states, 3,001 exits, 1,052 of them into a course battle, and the lost-link check for each mode.

`Seq_TeamSel` in overlay 8 shows its Spectrobe with the same functions: update 02095CDC, open 02095D70, unload 02095F50 and 02095E60, load 0209615C and setup 0209607C. Its record pointer is at +0x64 and the shown number at +58, and its models lie 0x8F8 bytes further on. [The display's comparison](../tests/team_display_reference.py) runs both updates with the file loads stubbed. It matched 23,905 frames of `Seq_TeamSelMB` with 1,689 reloads, 1,487 of them with a custom part, and 24,225 frames of `Seq_TeamSel` with 1,671 reloads, across the 141 species with whole records. It checks every file, chosen clip, clip rate, size, animation and turn, and that each dropped file is released.

The same loader, with a sheet that picks a Spectrobe (02022EAC) or Krawl record (02022E78) and with the row of clips for any motion, is 020AA518 of `Seq_SpeViewer`. That is the reload of the [model viewer](../game/book/model_viewer.hpp). The rows of clips start at +24 of a record, eight bytes for each motion, and the team shows motion 3. The comparison also matched 4,000 loads of the viewer's loader in all 16 motions, 2,775 of them with a custom part.

### Backup screens

The [five backup programs](../game/save/backup_scene.hpp) in overlay 6 share update 020AACF8. A load preserves the halfword at save+4 across the operation. Wireless save supplies the roster pointer at save+1120. The other saves pass a null pointer.

| Scene | Setup | Poll | Operation |
| --- | --- | --- | --- |
| 020748E4 | 020AA4E0 | 02015490 | Wireless save |
| 02074920 | 020AA358 | 020142A8 | Wireless load |
| 0207495C | 020AA664 | 02014304 | Load |
| 02074998 | 020AA7E8 | 0201541C | Save with link service on error |
| 020749D4 | 020AA95C | 0201541C | Save |

Result 1 plays sound 7 for load or 8 for save, then fades out. Result 2 displays message 2 or 6. Result 3 shows messages 4 and 5. Advancing past the last message leaves the error task active. The [replay](../tests/backup_scene_reference.py) runs the resident task scheduler for 13,194 frames over 50 successful visits and 100 errors with simulated storage responses.

The [display routines](../game/save/backup_display.hpp) select the localized sprites and signal indicator, rotate eight palette banks every eight frames and cover the unfinished part of the progress bar with up to five sprites. The same bar routine (020984BC) serves the card and title dialogs. The replay checks 1,200 bar layouts, 128 palette frames and 192 sprite configurations.

The polls in the table are sessions of [save_file.hpp](../game/save/save_file.hpp) (02013D6C to 02016734). The chip holds two halves with the same layout: the magic number and version, the word that tells which half is current, the seconds played, the progress (0x5A6 bytes and a checksum), the 256 stored Spectrobes (0x4000 bytes and a checksum) and the options. An ordinary save writes the seconds and the progress into the half that is not current, at most 256 bytes for each poll, and then changes the word at address 4. The progress and the storage have a bit of their own there. If the power fails, the old save stays current. After an error of the chip the game changes the word all the same and is left with the incomplete save. A damaged block is reported and the other half is not tried. A new file goes into both halves, with the magic number last. The other sessions read the title's data, the options or the magic number alone, or save the options. The [comparison](../tests/save_file_reference.py) runs 840 sessions on one chip after another, with errors and damage, and compares chip, state and session after each of 69,110 steps.

The incubator reads the stored Spectrobes by itself when they are not in memory (02012E6C). It takes the first half of the chip and tries the second only if the checksum is wrong. It does not ask which half is current, so it can get older boxes. The comparison covers this with 300 single blocks.

Entry (020AAC80) preserves 0x4A4 bytes of resident state, three callbacks and bit 15 of EXMEMCNT. Setup (020AABE0) switches the display engines and sets both brightness registers to 401F. On exit (020ABC98) the other 15 bits of EXMEMCNT keep their current values. The comparison exercises 128 setups and restorations. The host still owns allocation, drawing and device access.

### Upload to the web site

The [directory tasks](../game/wifi/wifi_directory.hpp) at 020A5AAC through 020A5E7C handle asynchronous completion, an empty result, a count capped at 100 and lookup by name. The 176-byte records have a result word at offset 172. The [offline tests](../tests/wifi_directory_reference.py) compare 2,048 steps and 500 lookups with synthetic records.

The [connection steps](../game/wifi/wifi_connection.hpp) at 020A6B64 through 020A6ED4 drive the task scheduler. The [offline comparison](../tests/wifi_connection_reference.py) checks 6,000 paths and all 13 message categories of 020A6F9C across 100,000 signed inputs. The scene distinguishes connection errors from rejected uploads.

The [request state and buffer table](../game/wifi/wifi_transfer.hpp) cover 020A5F40, 020A5F78, 020A5FE4, 020A6908, 020A6988 and 020A6EFC. A full 512-entry table leaves the next allocation untracked. A release clears the first matching slot. The [tests](../tests/wifi_transfer_reference.py) compare 700 operations using synthetic handles and local stubs for the connection library. No network access is needed.

Overlay 11 is mostly Nintendo's connection library and its settings utility (`Seq_WiFiUtil`). The game's own part of `Seq_WiFi` sends the player's progress to the publisher's web site as form fields named `bvg_web_code`, `bvg_console_id`, `bvg_layer_data` and so on. [web_upload.hpp](../game/wifi/web_upload.hpp) covers what it sends.

The [offline form comparison](../tests/web_upload_reference.py) runs 020A60A0 with synthetic saves and intercepts the transport. It matched all seven text fields in order and the binary body on 224 examples. The console code goes in `bvg_player_id`. The values of `bvg_console_id` and `bvg_content_id` are both the string "0". Another 32 examples of a connection error returned before constructing the form.

- **Codes.** 020A72E0 turns the console's six-byte wireless address (02041AB4) into ten characters from the 32 at 020F4C98, which leave out I, O, U and V. Most characters take five bits from the top. The first takes only bits 5 and 6 of byte 0, and the fourth only bits 0 and 1 of byte 1 with the top two of byte 2. Bit 7 of byte 0 and bit 2 of byte 1 therefore never show. The web code (020A7440) is "0SPEC" with each character moved 13 places on in the same 32 (020A75DC), which gives "D74TR", then those ten characters.
- **Header.** 020A6190 collects the header, and 020A7634 (`preparePostBody`) copies it field by field: the money at save+0x12E4, the rank, the numbers of items and Spectrobes, then for each of the seven courses its best layers (the byte at save+0x1B7D, sent as four bytes) and its best score (save+0x1B84). The rank (02013A68) is one more than the excavation level for the experience at save+0x10EE, except that 65,535 gives 0. The header takes 66 bytes, but 68 are allocated.
- **Items.** 020A6614 lists, with a second halfword of 0, the battle items 47 to 78 that the player holds, except the kinds set at save+0x1578 and +0x1579. Then it lists the equipment 1 to 64 of the set at save+0x154C, except what is worn at save+0x1574 to +0x1577. Then follow the six worn places that are not empty, with a second halfword of 1. Battle items 79 to 81 are never sent. 020A67B4 counts the same way first.
- **Spectrobes.** 020A6514 sends all seven places of the party at save+0x1124, empty ones too, in 30 bytes each. Each holds the species, the first seven characters of the name, colour, the custom part's number (020238C8), level, attack, defense, health and the place. The part numbers start at 1 and count three for each adult and evolved form in family order. The three families with a single form, from species 223, follow at 133. The place of the child sends 0. An empty place sends 0xF8 plus its part, because species 0 gives −8. The copy of the name takes eight characters, but the colour overwrites the eighth.

- **Reply (020A6A18).** A library error wins. Otherwise the first character of the reply's field `bvg_status_code` decides. 2 is success, and 5 and 6 give the errors 500 and 600. Anything else gives 400, and so does a missing reply. 020A5FE4 then shows the library's error or the code.

020A7DBC walks the party and the storage, but the function it calls for each Spectrobe (020A7E2C) is empty. [The comparison](../tests/web_upload_reference.py) checks 3,000 addresses, all 256 characters of the shift, 4,288 part numbers, every rank and 1,602 replies. It also fills the header with the original code and builds 1,500 bodies from random saves. The bodies have 64 sizes and up to 88 items, and every byte matches.

### Screens of the Wi-Fi scene

The game's own part of `Seq_WiFi` is a set of scripts, lists of callbacks at 020F3FC0 to 020F5120. The [script stack](../game/core/script_stack.hpp) (02011B1C to 02011C88) runs them: one stack at scene+0x4B4 for the screens, one at scene+0x53C while they are drawn and one at scene+0x5D0 for the connection. A callback returns 0 to wait for the next frame, 1 to leave the script and 2 to go on at once. The [comparison](../tests/script_stack_reference.py) runs 7,634 frames of random scripts. In the tests below the library, the loaders and the printing are stubs, the scripts are the original's, and the whole scene, the display registers and the sprites must agree after each callback.

- **Pages and dialogs.** [wifi_scene.hpp](../game/wifi/wifi_scene.hpp) has 17 pages with their files, eight fades, 14 texts that wait for A or a touch, and the questions with Yes and No. Dialogs with the same code differ only in texts, places and the scripts that an answer starts, so they are tables under the addresses of the originals. 02095E3C turns an error of the library into a message and goes back to the menu, but only while the sprite for the signal is on the upper screen. The [comparison](../tests/wifi_scene_reference.py) matched 6,420 runs of 107 callbacks, 1,500 errors and 1,500 frames of the signal.
- **Transfers.** [wifi_progress.hpp](../game/wifi/wifi_progress.hpp) has the setups and waits, the counter in the map and the bar, whose ten covers go below the screen. The first digits of the counter end at the slash, the second ones start there. With more bytes than the whole file the original reads past its ten sprites, which is left out. The [comparison](../tests/wifi_progress_reference.py) matched 5,500 runs of 22 callbacks and 110 records of the server's list.
- **Lists.** [wifi_lists.hpp](../game/wifi/wifi_lists.hpp) has the server's files with their price in points, the two menus and the results of the seven courses. The first visit since the last Friday gives ten points, or 30 if save+0x1C18 is set, up to 99 (020A04F8 and 020A0324). A visit with 100 points or more gives none and leaves the date alone. The [comparison](../tests/wifi_lists_reference.py) matched 6,400 runs of 16 callbacks, 200 player's codes and 1,500 visits with the game's own calendar.
- **Gifts.** [wifi_gifts.hpp](../game/wifi/wifi_gifts.hpp) reads a Spectrobe, a custom part or an item from a file, shows it and puts it into the save. The numbers in the server's files have the high byte first (020A45BC). The six names of a Spectrobe are in the order 0, 1, 4, 5, 3, 2 of the languages. The record in the save gets 32 bytes from the name on, so the names of the next languages come along behind the terminator. A part or an item that the player already has 100 or 99 times costs no points. The [comparison](../tests/wifi_gifts_reference.py) matched 3,300 runs of 22 callbacks with made-up files, including every model, clip and bone.

- **Connection and downloads.** [wifi_session.hpp](../game/wifi/wifi_session.hpp) starts and ends the connection's scripts and has the steps that fetch the list of files and one file of it. The list's size must be a multiple of 256, but the original tests the size it knew before, not that of the record it has just found (020A5964). The [comparison](../tests/wifi_session_reference.py) matched 3,960 runs of 33 callbacks.
- **Setup, storage and films.** [wifi_system.hpp](../game/wifi/wifi_system.hpp) loads the 17 shared files, sets the display registers, moves the pattern behind both screens every third frame and reads or writes the stored Spectrobes. Films from the server run on the player of overlay 1 ([movie.hpp](../game/story/movie.hpp)) with two pictures in turn (banks 06820000 and 06800000), the sound's timers and a stop while the lid is closed. A picture skipped at the end of one film stays noted, so the next film does not skip its first late picture. The [comparison](../tests/wifi_system_reference.py) matched 3,600 runs of 18 callbacks and 1,403 frames of 40 films with one or two channels.

Only the setup of the hardware in 020A3D1C and 020A3EB8 is left of the game's own scripts here. What remains in overlay 11 is Nintendo's connection library.

### Score board of a one-on-one game

After a battle the host runs 020E5590 and the guest 020E5098, the [score board](../game/wireless/duel_result.hpp).

- The winner's mark appears after 90 of 180 frames. The winner may go on, or the host after a draw. The health bars then fill up in 60 frames (020C01D4, 020C00DC, 020BFFC8).
- With enough wins, 020E5428 and 020E4F84 ask the host whether to play again after 180 frames. Otherwise the menu of the next round follows; a tournament goes back to its own program at 020E4EE8.
- The header also has the board's sprites, files, texts, portraits and health bars. The check compares 3,000 boards with the ROM. The separate 020BF3B8 comparison checks the camera and equipment setup over 480 cases with actual item rows. Model loading is stubbed.
- The [link steps](../game/wireless/duel_result.hpp) take up the stations again after the battle, under the kind 7 for a game of two and 8 for a tournament (020BFD68 for the host, 020BFA24 for the guest), and take the link down after the last game (020BEE88 and 020BEC84). Each has 1,800 frames. 20,000 random states matched, with the calls to the wireless library in order.

### Pictures of the tournament and the trade

- The [tournament pictures](../game/wireless/tournament_pictures.hpp) match in 400 screens (9,199 sprites, files and texts) and 60,000 callback updates.
- The [trade pictures](../game/wireless/trade_pictures.hpp) match in 141 sprites, 80,000 callback updates and 900 screens with their files, texts, numbers, portraits and models. The list (020BCC54) matches in 1,200 drawings. The entry that the pen holds leaves a blank place, and fossils only differ in filled and empty.
- The [trade menu](../game/wireless/trade_menu_pictures.hpp) loads 14 files, clears map 15 and prepares three text panels. The guest (020BD9C4) gets four sprites and the host (020BE0F8) gets a fifth at (208, 0). The three choices check the result at scene+1580 and the selection at save+0x1B18. The [comparison](../tests/trade_menu_pictures_reference.py) checks both setups and all 76 bytes of each sprite over 10,000 updates. It stubs the model setup at 020BE4C4.
- The [wireless scroll sprites](../game/wireless/link_scroll_pictures.hpp) share the bar and arrow logic between the nearby host list and the rooms. Run their update once in place of the plain scroll update. An arrow changes the position after the bar draws, and the first frame of its 20-frame countdown elapses immediately. The [comparison](../tests/link_scroll_pictures_reference.py) checks the three sprites, position, bar and sounds over 3,000 frames per layout.
- The [pre-round menu](../game/wireless/duel_setup_pictures.hpp) uses the same panels with message 0x469. Only choice 0 on the host adds the mark at (208, 0). Choices 0 and 2 supply different maps for layer 19. The same [menu comparison](../tests/trade_menu_pictures_reference.py) covers all six combinations of station and choice and another 10,000 sprite updates.
- The [paired menu models](../game/wireless/wireless_menu_models.hpp) use the same orthographic camera and six model slots in both menus. The second animation of each pair starts at a different clock value in the pre-round menu. The [comparison](../tests/wireless_menu_models_reference.py) runs 020BE4C4 and 020C2BE4 separately from sprite setup. It checks camera fields, load calls, transforms, animation clocks and the order of release. Model and animation services are stubbed.
- [Nearby hosts](../game/wireless/host_list_pictures.hpp) use six rotating name buffers for eight map rows. The starting buffer depends on the tile row. The [comparison](../tests/trade_menu_pictures_reference.py) checks all three layouts, 8,000 sprite updates and 1,104 lists, covering every scroll position. It compares the calls that draw names and player counts, including both digits of each count.
- [Waiting rooms](../game/wireless/waiting_room_pictures.hpp) display the start button only for the host. Two players enable it in a small room and at least three in a tournament. Six setups, 8,000 updates and 1,110 lists matched. In the last 16 scroll positions of a tournament, 020C7E28 reads the word after the background table for the trailing empty row. The native version uses the observed address 020E9688.
- [Rules rooms](../game/wireless/rules_room_pictures.hpp) use 020C4EE0 for the round count, minutes and seconds, and two switches. The host also gets a highlight and a pair of arrows. The comparison checks four setups, 10,000 sprite updates and 168 settings displays.

### Items, stored Spectrobes and equipment

The [shared arrows](../game/items/list_pictures.hpp) advance by 48 pixels. An upward press between rows first returns to the top of the current row. These screens use different sprites and callbacks from the wireless rooms. Each comparison checks 60,000 sprite updates and 1,200 screen cases.

- [Items](../game/items/item_pictures.hpp) uses 276 sprites and 30 callbacks. The [tests](../tests/item_pictures_reference.py) cover the list at 0209A37C and the team page at 02099C5C, including the files, text and models.
- [Stored Spectrobes and parts](../game/storage/spectrobe_list_pictures.hpp) uses 150 sprites and 27 callbacks. The [tests](../tests/spectrobe_list_pictures_reference.py) cover the list at 020A0590, numbers, portraits and models.
- [Equipment](../game/items/equipment_pictures.hpp) uses 110 sprites and 22 callbacks. The [tests](../tests/equipment_pictures_reference.py) cover the list at 020A536C, pages, files, text and models.

## Models and animation

[model_scene.hpp](../game/graphics/model_scene.hpp) (02017380 to 0201A848) keeps a scene's models, textures and clips in lists with a fixed number of places and draws the models in order. Seven ways of drawing exist: the whole model or only its first shape, under the camera or under a matrix of its own, two that draw nothing, and one that turns about z, y and x instead of x, y and z. It also has the four lights and the material values that each scene starts with. The [comparison](../tests/model_scene_reference.py) covers 3,586 changes of the lists and 1,380 drawn models.

The main program contains a 3D library that every scene uses. It walks a small script in each model file and sends geometry commands to the hardware. The native version needs only the bytes of the files and returns the same commands, so a renderer does not need the ARM9 code to pose and draw a model.

| Source | ARM9 | Recovered behavior |
| --- | --- | --- |
| [joint_animation.hpp](../game/graphics/joint_animation.hpp) | 02030CB4, 02030E14, 02030E7C | Resting position, rotation and scale of a joint |
| | 02030EE4, 020308CC | Joint clips. Curves keep every frame, every second or every fourth one, and a flag blends between frames |
| | 0202F8E8 | Compressed rotations, as a turn about one axis or as two rows of 13-bit cells |
| [material_animation.hpp](../game/graphics/material_animation.hpp) | 02030FC0, 02031144, 02031238 | Material colors and opacity |
| | 020314EC, 020315EC, 020316F8 | Texture scale, rotation and movement |
| | 020317F4, 0202F810 | Texture replacement |
| | 02031A78 | Joint visibility |
| [model.hpp](../game/graphics/model.hpp) | 0202E4E4 | Run the model script through the handlers at 02083B68 |
| | 0202DAD8, 02031BC8 | Materials and their texture matrix |
| | 0202D4B8, 020321E8, 0203233C | Joint matrices, including joints that cancel the scale of their parent |
| | 0202D180 | Turn a joint toward the viewer |
| | 0202C778 | Blend several joints for a soft seam |
| | 0202C304 | Map a texture by the direction of the normals, for reflections |

The cartridge holds 790 models. They use ten of the 14 script commands, two of the three scaling rules and one texture rule. The native version rejects other rules and the three commands that are neither used nor empty. No file replaces textures over time, so that clip type is tested only with generated files. No material sets the wireframe flag either.

[Texture files](../game/graphics/textures.hpp) reach the models by name. 02017C00 reserves texture and palette memory, copies the data and records both addresses in the file. 0202AA30 then looks up the names in the model's two lists and completes the materials that use them, and 0202AC50 and 0202AAB0 undo that. A texture of another size also changes the material's scale. The allocator at 0202842C takes the first free region that fits, and 020282D0 puts freed memory at the front of the list. Each 128 KB bank starts as a region of its own.

Two original mistakes showed up here. 02017C00 looks for the four-color palette flag at +0x20, while the file keeps it at +0x32, so those palettes get no special placement. When palette memory runs out, the engine also releases an empty region. The second time this happens in a scene, 020282D0 unlinks the same list node twice and loses all free palette memory. The native allocator does not repeat that. The [comparison](../tests/texture_reference.py) restarts the scene at that point. It loads all 1,143 texture sets into three sizes of scene, dresses up to three fitting models in each set and draws them while generated clips swap the textures.

Billboards read the position matrix back from the hardware. The renderer expects that matrix to include the camera, as it does after 0202B988. Other callers use 0202B900, which keeps the camera in the projection matrix. A host on that path has to combine the two first.

The [drawing comparison](../tests/render_reference.py) runs the original library on every model, decodes its writes to the command queue and answers matrix readbacks with a separate matrix model. Each model is drawn at rest, with three random sets of fitting clips, and once with its script doubled to exercise reused materials. All commands, parameters and mesh addresses must agree. The only exception is three uninitialized words that the original sends with blended normals and replaces in the next command. The contents of the meshes pass through unchanged, and no pixels are compared.

## Touch screen

[touch_input.hpp](../game/core/touch_input.hpp) (02010EA0 to 02011210) is the touch screen as every scene reads it, once a frame: whether the pen went down or up, where it is and how far it moved. Taps are counted for 14 frames from the first one, and later taps do not extend that time. A coordinate that the console could not measure keeps its old value. The [comparison](../tests/touch_input_reference.py) covers 15,000 frames.

## Verification

From the repository root on Linux, with a C++17 compiler, run the ROM-free tests.

```sh
testdir=$(mktemp -d)
c++ -std=c++17 -Wall -Wextra -pedantic tests/excavation.cpp -o "$testdir/excavation"
"$testdir/excavation"
c++ -std=c++17 -Wall -Wextra -pedantic tests/runtime.cpp -o "$testdir/runtime"
"$testdir/runtime"
```

For differential tests install ndspy 4.2.0 and unicorn 2.1.4 in a local Python environment. The harness loads only the local cartridge and the test library. It uses deterministic synthetic inputs and compares returned values, soil bytes and queued writes. Run with assertions enabled.

```sh
c++ -std=c++17 -fPIC -shared -DREFERENCE_TEST tests/excavation.cpp -o "$testdir/field.so"
python3 tests/compare_excavation.py Spectrobes.nds "$testdir/field.so"
c++ -std=c++17 -fPIC -shared -DREFERENCE_TEST tests/runtime.cpp -o "$testdir/runtime.so"
python3 tests/compare_runtime.py Spectrobes.nds "$testdir/runtime.so"
```

On Windows with LLVM-MinGW use `clang++ -std=c++17 -static -shared -fvisibility-inlines-hidden -DREFERENCE_TEST tests/excavation.cpp -o build/field.dll "-Wl,--export-all-symbols"` and pass the DLL to the same Python script. Repeat with `tests/runtime.cpp`, `build/runtime.dll` and `tests/compare_runtime.py`.

For a local player build with compatible JavaScript glue, set `SPECTROBES_WASM` to the candidate WASM path when running the README benchmarks. Leave it unset to test the released package. The first extraction reproduced the release title video and audio hashes. Its initialized data differed only in the embedded revision and indirect call signatures matched. Existing whole-memory snapshots still require a restore and replay check before sharing a cache key.

The comparison also runs two revolutions at each of five radii for each of three cartridge tools on a synthetic field. Each of 450 segments carries soil and debris count forward. It checks return values, every soil byte, ordered texture destinations and colors, and debris triggers. This replay skips from 02099BBC to 02099C60 after the counter reset. Separate tests compare launches and motion using the original ARM9 camera routines with orthographic test matrices. Rendering remains outside these tests.

## What is left

The game names its scenes in the strings of each overlay. This is the state of the larger ones.

| Overlay | Scenes | State |
| --- | --- | --- |
| 0 | `Seq_P6_Evt`, `Seq_FossExp` | Recovered, except for the setup of the video hardware |
| 1 | `Seq_Map`, `Seq_SelPlanet` | Map logic, the shade, the partner, the scenery, the weather, the buried items and the dialogue box recovered, loading and video setup open. Planet selection has start, end, input, motion, trail, orbits, markers, beacon, labels, sprite switching, text rasterization and all 44 states recovered |
| 2 | `Seq_VR_comm`, `_mine`, `_envi`, `_muta`, `_part`, `_room`: the incubator | Recovered with its sprites, windows, files and model placement, except for the glue to the model library |
| 3 | `Seq_Shop_item`, `_tool`, `_equi`, `_mine`, `Seq_Pict_selc`, `_view_spe`: shops and picture book | Shops and the picture book with its viewer recovered, with the sprite and window callbacks, files and models of the shops and the book |
| 4 | `Seq_Battle` | Logic recovered |
| 5 | `Seq_Scratch`, `Seq_WakeUp`, `Seq_NameEntry` | Logic, sprites, files and effects recovered. The model of the fossil and the glue to the model library remain open |
| 6 | `Seq_TitleMenu`, `_Card`, `_Backup`, `_Labo`, `_Mobile`, `_MobStatus`, `_CubeList`, `_Staff`, `_LangSet` | Logic, new game, save summary, wireless search, menu, card, status, cube and credits pictures recovered. The glue to the model library remains open |
| 7 | `Seq_ItemSel`, `_SpeNameSel`, `_BtlSetRallen`, `_WLMenu`, `_WLMenuError`, `_DS2SpeFont`, `_TeamSelMB` | Recovered with sprites and windows, except for loading and the glue to the model library |
| 8 | `Seq_TeamSel`, `_BtlRslt`, `_BtlScore`, `_SpeViewer`, `_SpeViewer2` | Recovered, with all sprite, tile and window callbacks |
| 9 | `Seq_Ultimate` | Recovered |
| 10 | `Seq_Launcher`: a menu of the developers | Logic recovered |
| 11 | `Seq_WiFi`, `Seq_WiFiUtil`, mostly Nintendo's connection library | The game's scripts recovered with their screens, transfers, gifts, films and the upload. The library is open |

The resident program was surveyed last. Its game code between 02010000 and 02024000 is partly covered: the save file, font, sprite lists, inventory, species and field sprites are recovered, while file loading (0201DC7C to 0201FFFF) are open, and the link layer (02024000 to 02027000) is close to the samples of Nintendo's library. From 02027000 on it is mostly Nintendo's library.

## Next session

Verify a two-station trade across the overlay changes with recorded wireless delivery and real storage timing. Include the load before selection, the save after exchange and the return to the same category.

Verify the integrated title replay against a recording with real save responses, camera state and device events before enabling native dispatch. Use the sequence in [title_replay.hpp](../tests/title_replay.hpp) as the starting point. The test supplies a successful storage response and a generated trigonometry table. The cartridge model comparisons use the table at 0206F47C.

For a mismatch, check the first divergent frame in this order.

- Compare the local task, model stage, sprite stage and dialog phase before the frame.
- Check the selected slot, brightness and capture flags after input. The capture-ready flag and the animation-complete flag have different meanings.
- Compare the previous frame's hit centers, then each submitted layer's rotation, scale and position. Save one copy of the shared layer per submission.
- On exit, compare the latched selection, descriptor and argument before unloading the overlay.

1. Compare the reconstructed camera matrices with captures from gameplay.
2. Switch complete calls to native execution where no intermediate device event is observable. Preserve the resumable path for mid-call snapshots. Verify slot restoration, audio and rapid circles before packaging.
3. Supply the joint matrices of the room model to `RollingFloor::offset`, so that the host no longer has to answer `offsets` for symbols and bosses.
4. Feed recorded bindings into the Ultimate playback comparison, since the model setup trace stops at engine bindings. Extend the field replays to additional enemy and stage callbacks, including linked input and the scene following a victory.
5. Connect the native model commands and textures to a renderer and compare images.
6. Bind the resident renderer to the field dialogue typewriter and compare glyph uploads during event replays. Check the planet panels after palette application and display composition.
7. Connect more scenes to the [app](../game/engine.hpp) in the way of the picture book, which is the first one. The screens of overlays 2, 3, 7 and 8 without 3D come next, such as the item screen.
8. Replay complete credits transitions with the resource host bound to real model data, including the opening and timed flights.
