# Spectrobes USA reconstruction

The goal is readable, behaviorally equivalent source. Names are descriptive working names. No original symbols or byte-for-byte compiler match are claimed. Track each function by CPU, overlay and entry address because overlays share addresses.

## Source boundaries

- `game/` contains portable game logic grouped by subsystem. Pass arrays, values and callbacks here. Keep guest addresses, registers, timing, rendering APIs and browser state outside.
- `port/` owns ROM validation, code generation and the DS adapter. The generator copies the game headers into the build tree. Refresh that copy after header edits on incremental builds. The guarded loops in `web.patch` preserve suspension points for interrupts and snapshots.
- `tests/` runs native logic directly. Only the optional comparison uses an ARM emulator as an independent reference. Keep ROM bytes, disassemblies, saves and generated banks local.
- `site/` is the released browser player. Its package is versioned separately from experimental source builds.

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

Resident code includes the random generator at 02007A88 and the angle routine at 02039E04. See `game/random.hpp` and `game/angles.hpp`. Their tests exercise the inputs used by excavation. The arctangent and sine/cosine tables come from 02073580 and 0206F47C in the user's cartridge.

## Resident camera and scene management

The portable [camera](../game/camera.hpp) takes a 4×3 view matrix, 4×4 projection and cached inverse view-projection matrix in row-vector order. All use 12 fractional bits. Projection at 0202EC4C applies the view first, truncates, applies the projection and rounds the perspective divide. Picking at 0202E9B4 maps a touch into a ray with separate near and far endpoints. The viewport at 0208D010 has inclusive bottom-left bounds. Touch coordinates count down from the top. Both paths return coordinates even outside the viewport.

The [camera builder](../game/camera_builder.hpp) constructs a view from eye, up and target vectors. Set either projection, then call `build(viewport, camera)`. Changing the view or projection invalidates its inverse and the combined inverse. Changing only the viewport reuses both. A failed build leaves the output untouched.

| ARM9 | Recovered operation |
| --- | --- |
| 0203C2F8, 02039638 | Look-at basis and fixed-point normalization |
| 0203C490, 0203C78C | Orthographic and perspective projection with scale |
| 0203886C | Affine view inverse with different rounding for the first row of minors |
| 0202B59C | Projection inverse by Gauss-Jordan elimination with partial pivoting |
| 0202B3F4 | Multiply inverse projection by inverse view |

The construction tests execute the original constructors and invalidate the cache at 0208D06C. They compare every element of the view, projection and combined inverse for 256 generated setups across four scales. Separate projection and picking tests supply matrices at 0208CFBC, 0208CF78 and 0208D170. The harness supplies division and square root results through DS registers. The native debris code treats an out-of-field projected point as blocked for memory safety. Only in-field collisions have been compared.

The [scene manager](../game/scene_manager.hpp) checks the four overlay slots at 02084548 before dispatch (020078EC, 02010AF0). Resident handlers have the high bit set. The global stack at 020896B0 and local stack at 0208928C share [stack operations](../game/scene_stack.hpp) at 02010CA0–02010E9C. Each frame holds an identifier, handler, context and step. Step 0x7FFFFFFF requests teardown before removal at 02010BC0. Native code protects the idle frame and ignores unknown steps. The ARM callers assume valid indexes.

### Overlay 5 scene routes

| Sequence | Dispatcher | Entry | Normal updates | Teardown |
| --- | --- | --- | --- | --- |
| Scratch | 020958A8 | 020958E8 | Steps 1–8 via 020AFAF0 | 020964B8, also step 9 |
| WakeUp | 020A1CE4 | 020A231C | 020A2724, 020A2690, 020A25D0 | 020A27DC |
| NameEntry | 020A1CA4 | 020A1E84 | 020A25D0 | 020A27DC |
| WifiNameEntry | 020A1C64 | 020A1D24 | 020A2510 | 020A27DC |

[Handler selection](../game/excavation/scenes.hpp) routes 13 normal update slots to 12 distinct [frame updates](../game/excavation/scene_update.hpp). WakeUp step 3 shares the name updater. Scratch allocates 0x16C2C bytes and WakeUp allocates 0x35C0 bytes when given a null context. Each resets the local stack and pushes fade-out, active and fade-in in that order.

Scratch step 2 at 020961E8 reads the tool, updates the field, then checks status 15 before completion. A result can start on the same frame as the final digging draw. The stage entry functions at 02095824 and 020957E0 replace the current local task. Stages 6 and 7 advance their tasks after drawing. At counter 9 the stage 6 task (02096610) sets bit 1 on eleven sprites and starts stage 7 at counter 2. The stage 7 task (020965BC) pops only at counter 6 with A or a tap. Stage 8 uses an unconditional pop at 020965B0.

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

### Awakening and naming

[AwakeningSession](../game/excavation/awakening_session.hpp) joins selection, listening, reveal and name entry. The host supplies the 99 inventory records, model status flags, a fossil descriptor, signed microphone buffers, keyboard tables and the name filter list. The ROM-free integration test starts at a populated carousel and exercises both cancellation and a successful swipe through naming and back to selection. Resource loading, actual save storage, capture hardware and rendering still need platform services.

| ARM9 | Recovered operation |
| --- | --- |
| 020A8B84, 020A8C70, 020A91B4, 020A9448, 020A9988 | [Carousel](../game/excavation/fossil_carousel.hpp) input, 99-slot wrap, scroll bar, hints and upward swipe |
| 020A88EC, 020A89C4, 020A5B30 | Selection transitions and model animation gate |
| 020AF124, 020A4958 | [Voice meter](../game/excavation/voice_meter.hpp) uses the largest signed sample strictly between 1024 and 6144, subtracts 1024 and averages eight peaks |
| 020A50E4, 020A4EE0, 020A47D4 | Sustain a matching band continuously for 60 or 90 ticks. Bits 6–8 of the descriptor choose the target window. The attempt expires at 1800 ticks |
| 020A4594, 020A4E9C | Timed mode evaluates the smoothed level at tick 300. Below nine pixels counts as silence |
| 020A35E4, 020A49BC, 020A43A4 | [Voice scene](../game/excavation/voice_scene.hpp) covers twelve phases, switching modes, hints, reveal, cancellation and the naming handoff |
| 020ACDE0, 020AE5B4, 020AE2E4, 020ADAB8 | [Keyboard](../game/excavation/name_keyboard.hpp) touch and button input, five pages, shift, glyph conversion, bounded editing and submit eligibility |
| 02022EE0–0202319C | [Name filter](../game/name_filter.hpp) keeps specified glyph ranges, folds equivalent characters and checks whole entries |
| 020AA54C, 020AA430, 020AF040, 020AED24 | [Name entry](../game/excavation/name_entry.hpp) handles awakened, renamed and wireless records, rejection, cancellation and return |

The differential harness runs 588 carousel cases, 128 profile and variant combinations, 725 listening and reveal cases, 2,460 keyboard cases, 1,120 name validation cases and 276 name-entry paths. These are synthetic state and service comparisons. The full multi-frame session is a native test, not a cartridge replay. The browser player has not been switched to these modules.

The [transition callbacks](../game/excavation/transition.hpp) run in reverse push order. Scratch uses 020967B4, 02096704 and 02096714. WakeUp uses 020A2924, 020A2874 and 020A2884. Each screen changes by one level per tick. The fade callback pops only if both levels were at the target on entry. The active callback sets the word at +0x16C24 or +0x35B8.

The transition tests run the original null-context initialization branches with a test allocator. They preserve context assignment, parent step advancement, local stack reset and callback registration while skipping unrelated subsystem calls. The driver initiates exit at tick 35 to exercise both fades.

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

The pool starts at context +0x983C and holds 256 records of 40 bytes. Each slot retains its initial spin and orientation between launches. The first free slot receives the new position and velocity. Settled particles remain allocated. A collision blocks sideways movement first, then checks the original column before settling. When airborne, rotation Z uses the Y spin value. The vertical speed uses a double subtraction followed by truncation toward zero.

## ARM9 overlay 6 — boot and title

The title runs two independent state machines. The sprite handler at context offset `0xB18` runs before the model handler at `0x1C84`. The sprite handler can enable the touch prompt in time for the model handler to accept input on that frame. The title also has a local task stack for fades, logos and asynchronous save checks.

| USA entry | Recovered behavior |
| --- | --- |
| 02098A18, 02098A98, 02098A58 | [Scene routes](../game/title/scene.hpp) for Copyright, Title and TitleMenu with common update and teardown destinations |
| 020992AC, 020995E4, 02099654, 02099710, 02099DE0 | Initial stack, save status, warning branch and three timed logo pages |
| 020A478C, 020A482C | [Dual-screen fades](../game/brightness.hpp) preserve mode bits and pop on the tick after both screens reach their endpoint |
| 0209A088, 0209A0E4, 0209AAB4, 0209AB80, 0209ACB4 | Request changes, three checks and selection of two or three menu items based on save and backup state |
| 020A1720, 020A22B0, 020A2198, 020A20D8 | [Intro](../game/title/intro.hpp) moves five sprites, flashes and crossfades for 95 ticks from the tested starting positions |
| 0209DFB0, 0209F3C8 | [Controller](../game/title/controller.hpp) routes the 15 stage entries and initializes model resources and menu state |
| 02098814–02098924 | [Slot hit test](../game/title/menu_input.hpp) projects a center and offset corner with the recovered camera. Native tests cover inclusive lower and exclusive upper bounds and zero-size rectangles |
| 0209E95C, 0209E544, 0209E480, 0209E3B4 | [Prompt](../game/title/prompt.hpp) reveal, timeout, touch or A/Start confirmation, model transforms and transitions |
| 0209EBDC, 0209DF08, 0209DE08, 0209DDD0, 0209F1C0, 0209F348 | [Menu input](../game/title/menu_input.hpp) tap, swipe, held direction, confirmation, rotation, settling and focus |
| 0209E1C0, 020A01BC, 0209F8FC, 0209DFFC–0209E1BC | [Menu](../game/title/menu.hpp) page links, slot offsets, binary angles, dialog choices and exit |

The prompt starts at 800,000 and loses 167 units per inactive tick. Timeout takes precedence over a simultaneous touch. A swipe requires more than 35 pixels of horizontal displacement. A release within 20 pixels of the starting point on both axes can select an item. The gap between these thresholds allows a gesture to cancel without selecting or turning.

[Overlay 6 comparisons](../tests/title_reference.py) cover 445 normal logo frames, 720 save-check paths, 570 intro frames, 768 prompt and scaling updates and 2,989 menu frames. The harness loads overlay 6 into a fresh ARM machine because it shares code addresses with overlay 5. The native integration test runs from a simulated successful save read through the prompt to a completed D-pad turn.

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

## ARM9 overlay 1 — movies and map exits

[Movie](../game/movie.hpp) recovers the update at 020B0434, local fade and skip tasks at 020B1020–020B126C, and mono and stereo scheduling at 020B0868 and 020B056C. The three VXDS headers give 256 × 192, 24 frames per second and 48 kHz mono audio. The stereo branch is tested with synthetic packets. The scheduler prebuffers four frames, uses 128-sample blocks and permits a single skipped frame when the audio queue runs low. The host supplies decoded packets and waits for device clocks.

| Saved scene | Clip | Completion |
| --- | --- | --- |
| 0 | Opening | Planet selection at 020B15CC |
| 17 | Demo, skippable with A or Start | Title at 02098A98 |
| 20 | In-game | Map at 02096E80, after setting scene 14, position and heading |
| Other | In-game | Resident fallback |

The [map frame](../game/map/scene.hpp) at 0209708C runs local tasks before camera and field passes, then schedules layer changes and buffer submission. [Map transitions](../game/map/transition.hpp) cover the exit switch at 02097244 and the music and display tail through 02097C40. The exit code and the saved scene ID are different fields. For example, exit 19 saves scene 20 and runs the in-game movie. Exit 4 saves scene 6 and selects the excavation descriptor at 02074C2C in overlay 5. Exits 3 and 11 wait out a counter, then call 02097CDC. Scripted encounters use ten map-specific presets. Map 157 enters the briefing at 020BEB3C, while the ordinary battle descriptor at 02074E48 enters overlay 4 at 02095998. Exit 20 uses a separate overlay 4 entry at 02095934.

[Movie tests](../tests/movie_reference.py) compare 1,956 frames with the original local task stack. [Map tests](../tests/map_reference.py) compare 3,072 exit cases, including callback order, display layer flags, buffer submission, saved pose, object records, encounter setup and deferred music. Map rendering and local tasks are stubbed for these tests.

## Field updates and messages

The [local tasks](../game/map/tasks.hpp) fade in, service events and fade out. The initial transition checks the sum of both screens before each brightness step. The exit task checks the previous top brightness alone. Request 3 sets a 96-tick delay that the exit switch consumes once the local stack reaches its root. Request 11 shares the switch entry but does not set that delay here.

The [map camera](../game/map/camera.hpp) runs before the object list. A follow update rounds negative deltas down. A scripted pan divides by the remaining time and rounds toward zero. The two frusta use different vertical offsets. During the battle approach the camera distance tends toward four.

The resident [object list](../game/object_list.hpp) handles creation order and slot reuse. It inserts newly queued objects in descending priority, newest first within a batch of equal priority. A false update result suppresses drawing immediately. Destruction and recycling occur on the next update. Handles include a generation counter. The portable list safely recycles an exhausted pool. The original free-list tail can alias a live slot on exhaustion, so the comparison uses a pool with spare capacity.

The [player task](../game/map/player.hpp) feeds its final pose back to the field. A direction step is 8,190 angle units. Acceleration and braking use the previous speed and can overshoot for a frame. The game normalizes diagonal movement to 2,896 per axis. For an unrecognized slide direction the original leaves its scratch vector untouched. The portable version uses zero displacement, and the comparison clears that vector. X and L request exits 9 and 29 under the field's scene, event and progress conditions. Contact tests use the first enabled [trigger](../game/map/triggers.hpp) crossed by a unit segment in front of the player.

Scripted walks (0209DF44, 0209E000 and 0209EA6C) interpolate each axis over the remaining ticks and finish on the next update. The player can borrow a [ground mesh](../game/map/ground.hpp) through `Player::ground`. Keep it alive while bound. The resolver at 0209F0EC checks region faces in order, handles overlapping surfaces and retries after edge correction. Surface effects include slope tilt and transfers. The departure path is selected before rewriting the destination. Without a mesh the host handles ground resolution.

[Archive selection](../game/map/archive.hpp) at 020957E0 ignores the bottom three location bits. Planet 8 restores the saved display location and sets status 88. The room handlers at 0209B9DC then choose a directory entry and a byte at 020D8DE0 from progress flags. For input 7310 (hex), the cartridge resolves P4A2a and calls the same handler as 1100, even though P7A3c exists. Whether gameplay reaches this input is unknown.

[Room encounters](../game/map/encounter.hpp) use the nested archive at 0209B86C and 0209C1E8. The header selects a ground variant and enables the spawn table. Each symbol has eight enemy choices. A group draw replaces the entire lineup, including earlier individual draws. Contact at 020A70B4 uses both distance and vertical separation, requests battle 3 and starts music 41. The symbol tests supply ground and model offsets through the host.

Pass the decompressed room directory to `Triggers::load` (020AD128). The trigger section follows the optional blocks indicated by header bits 4, 1 and 0. Each 52-byte record provides segment endpoints, an impulse, an event, flags and two progress conditions. A missing enable condition activates the trigger initially. The regular refresh pass then applies progress and event state.

`Scene::loadRoom` builds the ground mesh, [room actors](../game/map/actors.hpp), triggers and encounter list from an archive entry. The caller keeps the angle table alive. Actor records at 0209BB58 expand to 96 bytes and retain a variable number of event arguments. Object creation at 02098FA0 passes either a resource slot or the resolved model ID, depending on the constructor. The first actor within the A-button box at 0209FD64 consumes the press even if its redirect fails. Normal and special actors turn and queue dialogue at 020A9A2C and 020AADCC. Scripted movement at 020A9C8C runs during dialogue. Normal roaming at 020A9D5C and special movement at 020AAF50 pause while the field is scripted. The host still handles rendering, screen projection and large actor behavior.

At 02099110 a draw within ten units of the player consumes a slot without placing a symbol. A saved count reuses positions. Type 4 has a separate placement pass and starts exit 20 within four units. Its enemy selection stops at the first empty draw after slot one. Constructors 020A7C8C and 020A82B8 cast up from zero before probing down and share the previous ray output on a retry. The portable random placement loop returns failure after 4,096 draws to guard against a stalled host generator.

[FieldMsg](../game/map/message.hpp) has 27 steps on the field and 14 in scene 12. Its 48-block wipe uses four timing patterns and four reflections. The outgoing callback restores the field display, refreshes trigger conditions and can start a 32-frame walk away from the contact. Insert the player when the field setup calls 0200A60C with descriptor 020C89B8.

To enable [field commands](../game/map/commands.hpp), set `Scene::scripts` to an `EventScripts` view of overlay 1 and the localized pack with its ARM9 offset table at 0205F8B8. Keep these buffers alive. The loader at 020C0104 looks up the event in the permutation at 020D2558 and decompresses the selected file using BIOS SWI 14. All 627 files expand to a combined 61,288 bytes. The comparison executes the original loader with resource, allocation and BIOS services intercepted. A separate Python implementation supplies the BIOS output.

The dispatcher at 020C12C4 indexes the phase table at 020D5AD0 using the low half of the command word. An immediate result can dispatch another phase or command in the same frame. Commands 15, 16, 21 and 43 can replace the script, setting the previous event bit in the save at +8. Command 33 marks the event complete, requests battle and stores event + 1 as the map ID. This explains the link from event 156 to the map 157 briefing. Commands 49, 50 and 54 read movement records from overlay 1. Command 51 changes shade while 17 and 18 write the top brightness shadow.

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
| 13 | Writes 55 to save+0x1578. |

Command 46 fades out the same way, then reloads the field at one of 16 arrivals (020C2240). Each arrival has the map's location flags (020CE96C), a keypad direction (020CE9AC), and a position in tiles stored as doubles (020D1EDC). The ROM's double routines scale the position by 4096 and truncate it toward zero. An arrival at 0, 0, 0 keeps the player's position from the field (020A1444). Direction 255 keeps the player's heading. The other directions go through 020A13A4, the keypad table the player's final pose also uses, so 8 faces up and 6 right. The control half of the command word becomes the transfer delay at save+0x888. The high half of the operand sets the map id unless it is 0xFFFF. The command then requests field request 2 and waits.

Only overlay 1 holds the field context, and every write to its request at +0x4896 stores a constant: 2, 3, 4, 6, 9, 20, 26 and 29 directly, and the values passed to 020C6CA8. Command 32 indexes the table at 020CB944 for requests 13 to 16. None of these is 11, so the encounter request is never made in the US release, although the map handles it like a battle.

The replay starts every counter at 2, sets the bytes at save+0x58 with the progress bits, gives five fossils to runs with the progress bits clear and a full list to the others, and compares a hash of the counters, inventory, fossils and bit set each frame. It also presses right on the pad every seventh frame, so prompts end on both options (26 first and 41 second answers), and touch reads return nothing. Command 19's teardown at 020C1890 frees any portraits still on screen. It then restores the field music (or track 3 after events 184 and 229) and always sets channel 0 to volume 126.

Load `DialogueFont` from the main pack and pass the line's codes to `measure`. The width tables in files 0x7A5 and 0x7A7 cover 400 and 280 glyphs. The routine at 020C6F4C adds one pixel to each glyph width and skips codes in the FFxx range. Its accumulated width spans all rows. The row counter at 020C6E20 starts at one and increments for FFFE. The comparison checks these values and the tile count at 020C6F00 for each indexed line.

Command 12 sets the text delay to half the low byte, rounded down. A value of 255 restores the default of two. Commands 13 and 14 set and clear progress bits unless preview mode is active. The progress word and bit are selected by dividing the ID by 32 and taking the remainder.

Command 52 starts a timed camera shake when the high byte is zero. Values one and two start and stop it immediately. The camera stores its focus with the depth correction at 020C523C. Every fifth frame, 020C5020 draws two offsets and requests a five-frame pan. The stop operation restores the stored destination and disables the pan.

Each event replay starts twice, with the progress bits clear and set. The replay presses A on every fifth frame. Of these 1,254 runs, 1,252 reached an ending or exit and 444 finished the test in a different event. The other two wait for ever in command 34's variant 11. No field command stops a replay any longer. These categories can overlap. Together they cover 330,375 frames, 3,613 completed dialogue lines, 650 portrait entrances and 646 exits, and 3,532 frames with a shaking portrait. A run that never ends, such as variant 11, is compared for the full 4,096 frames. The harness stops at the first unsupported command, where the scene calls `executeCommand` with the current script and word index. Each frame compares the typewriter position, delay, skip and end flags and voice counter, plus both portrait records and the silhouette position. A hash covers glyph, arrow, name plate, palette, sprite and scale calls; for palette uploads it includes the colours. The ARM side loads the font 0 tables at 0208A80C and 0208A84C. It also decompresses palette resources for the fades. Frames that read the silhouette's stack offsets are excluded. Glyph rendering, portrait animation and additional event commands remain external.

The additional integrated room smoke test loads 180 entries and runs 60 symbol frames per entry with 550 placements. The comparison tests below check individual routines against the original instructions.

The [briefing](../game/map/briefing.hpp) advances its animation at 020BE3E8 before running the fade or input task. A press or touch starts six staggered sprite movements. After the background scroll, the game draws message 1296 and accepts another press. The outgoing fade changes scene 27 to 15 and requests battle descriptor 02074E48. The comparison runs the resident task stack with display, audio and text services stubbed.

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

[Keypad and stylus processing](../game/input.hpp) tracks the raw and published states separately. Suppressing input hides the button edges while the repeat counter continues. The battle uses a 30-frame initial delay and a 15-frame repeat interval. Invalid readings during pen contact leave the previous gesture intact. The stylus repeat test compares signed movement against +2 on each axis.

[Command menus](../game/battle/commands.hpp) have six 16-byte rows per page. The game checks all six availability predicates, then acts on A, B, X, Y, L and R in that order. B can change equipment and leave X free to attack on the same frame. Individual partner orders use the shoulder **release** edge. Holding both shoulders latches the pair until both have been released. A direct order emits feedback twice but spends its gauges once. A submenu keeps its selected icons until another choice replaces them. Timed enemy turns read the delay from definition offset 0x14. Offset 0x10 controls the partner fallback when queuing a direct order.

### Attacks in overlay 4

[Programs](../game/battle/programs.hpp) connects the native action readers to the scene's six unit slots and 48 actor slots. Supply a borrowed view of the battle overlay at 020957E0 and keep it alive for the encounter. The constructor at 0209B1E8 takes stats from a roster entry, movement parameters from the unit definition and placement from the caller. A resumed encounter keeps the previous home position.

[Stage selection](../game/battle/stage.hpp) reads the arena descriptor for each of the 41 encounter IDs. Formation coordinates come from the main ARM9 section. Side one mirrors its offsets around the last tile in each dimension. On return from an Ultimate the non-casting team can restart in formation zero. [Roster deployment](../game/battle/roster.hpp) places the leader before partners, applies each definition's two initializers and preserves the defeated state of zero-HP creatures.

[Battle models](../game/battle/resources.hpp) use species tables for units and a separate table for effects. [Pack entries](../game/resources.hpp) borrow bytes from `PackData/_out.pck` using offsets in the main ARM9 section. A clip selection resolves up to four indices in Nitro animation dictionaries. Negative indices select clip zero. The [animation clock](../game/animation_track.hpp) runs after actor release. A loop discards the fractional overrun and a held clip ends one subframe before its limit. The script observes the finish edge on the following tick.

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

### Ultimate in overlay 9

[Ultimate](../game/ultimate.hpp) uses scene descriptor 0207468C and shares the load address of overlay 4. Load the correct image before following either set of tables. The low byte of a 0x1xx command selects an equipment sequence. A 0x2xx command adds seven to select a partner combination. The preview instead carries sequence and stage in the upper bytes of the scene step. The normal exit returns to the saved battle descriptor with argument 2. An interrupted sequence selects 02074614.

The visual table at 02099CC8 and the sound table at 02099BF0 each contain 18 pointers. Each visual row supplies the frame and two packed channel commands. A channel can hold a value, step to an endpoint or choose a random value at an interval. Audio can emit several cues on the same frame. The two streams use opposite meanings for the end markers −1 and −2. The comparison runs each timeline twice for 320 ticks per pass and checks cursor positions, both values, counters, random calls and ordered audio events. Scene entry and preview tests intercept the model loader and diagnostic display.

The model stream at 020972EC reads the pointer table at 02099C80. Each five-word row specifies a delay, model ID, channel, resource and completion behavior. A −3 separates groups. The loader retries one resource per tick while its group count matches playback. Playback independently waits for all four channels of every occupied slot. Preview mode rewinds at −1. A delay with high nibble 1 chooses a random offset and high nibble 2 reuses the last choice.

The comparison covers 936 ticks across all 18 sequences in normal and preview mode. It checks both cursors and group counts, frame resets, channel readiness, callback addresses, animation positions and ordered service calls. These isolated cases inject completion pulses and intercept binding. A separate playback comparison uses the actual animation files.

The [LZ10 decoder](../game/resources.hpp) expands all 126 animation files byte for byte against 020069E4. On entry, 020978EC submits a full group at priority 10. The worker at 02097A50 reads the request ring and inserts each file into the first free cache slot. Playback consumes one matching entry at a time. The headless harness runs the worker synchronously. It compares the first clip of each file through the final task signal, including 3,003 updates across all 18 sequences. Model allocation and graphics binding remain external.

The model clock at 02098968 uses separate end and threshold pulse bits. Models 28 through 30 wrap only if the corresponding model 25 through 27 finished earlier in that pass. Sequence 12 uses callbacks 02098F14 and 02098C38 to place models at random X and Z coordinates, reset paired animation tracks and trigger sound 192.

The frame scheduler at 02096028 sorts 24 records by unsigned priority, preserving ties. It draws the first two before changing camera state. Timing uses VCOUNT and the number of VBlanks elapsed during submission. Equipment sequences budget three display frames and partner sequences budget two. Holding A in preview adds nine waits. The tests cover every scanline with zero through three elapsed VBlanks, including counter wraparound.

[Model setup](../game/ultimate_cast.hpp) fills the 24 display records at context + 0x294C before the first timeline tick. Each 276-byte record holds an ID, a priority, a model object at +8 with its translation at +0x48, and a texture object at +0x104. Scene entry at 02095BDC runs these steps in order.

| ARM9 | Recovered operation |
| --- | --- |
| 02095A2C | A preview stage writes a fixed leader and two Spectrobes into the combo side's lineup. All six equipment slots get item 1. It also writes the partner model and texture files to save + 0x10BC |
| 020984D0 | The first leader among the three active slots supplies six equipment records to context + 0x6B60. An empty slot keeps its previous entry |
| 02098770 | Read 16-byte rows from the table at 02099C38 until the ID is −1. A row names an archive model, which binds with embedded textures when it has any. With the high bit set, the row instead shares the model of the first record with that ID. The untextured and shared paths clear the texture object |
| 020985F8 | Partner sequences put the two combo models in the first free records at priorities 8 and 9. The first sits 3.75 units lower |
| 02098064 | Build up to six 52-byte cast rows at context + 0x6D0C, a body and an optional attachment per present member. IDs 25–27 and 28–30 are the pairs that the model clock links |
| 02097E6C | Place the cast in free records at priority 5. Unpack the model and texture, then set X and Z |
| 02097C38 | Bind each listed animation to the matching model stream slot and set it to loop. File channels 2 and 3 drive tracks 3 and 2 |

The combo side selects team record (comboSide XOR 1). Bits 18–19 of an equipment record select a style. The style of the sixth slot selects the leader's body texture. The weapon variant at team + 818 picks one of the first four slots, whose style selects the weapon record. Each style table at 02077600, 020775F4, 0207760C and 02077618 has three entries, so style 3 reads the first entry of the next table. After the last table that value is not a pointer, so the native code refuses variant 3 with style 3. The weapon copies an animation only where the leader record lists one on that channel. The cartridge records agree on these channels. Spectrobes and enemies use the resident model tables at 020837F4 and 020836E8. Member byte 0x42 selects the texture and byte 0x43 selects the add-on pointer at +0x98. An unknown member kind or a weapon variant above 3 stops assembly. Rows written before that remain. [Species rows](../game/species.hpp) are now shared with the battle resources.

The [setup comparison](../tests/cast_reference.py) runs 508 scene entries. These cover every sequence, all 25 preview stages and 400 random partner lineups with real equipment and species records. Forty further entries patch the leader's animation channels to exercise the weapon gate. Engine binding calls are intercepted and reduced to ordered events: unpack, load, bind, share, texture, item and animation, plus writes that clear a texture. The test compares those events and checks every record, cast row, changed save byte and claimed stream slot. Model, texture and animator allocation remain external.

These comparisons check selected state fields and service calls. GPU output, video decompression, physical storage, asset binding, device initialization, sound and parts of sprite handling remain external. The browser player still uses the existing execution path.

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

On Windows with LLVM-MinGW use `clang++ -std=c++17 -static -shared -DREFERENCE_TEST tests/excavation.cpp -o build/field.dll "-Wl,--export-all-symbols"` and pass the DLL to the same Python script. Repeat with `tests/runtime.cpp`, `build/runtime.dll` and `tests/compare_runtime.py`.

For a local player build with compatible JavaScript glue, set `SPECTROBES_WASM` to the candidate WASM path when running the README benchmarks. Leave it unset to test the released package. The first extraction reproduced the release title video and audio hashes. Its initialized data differed only in the embedded revision and indirect call signatures matched. Existing whole-memory snapshots still require a restore and replay check before sharing a cache key.

The comparison also runs two revolutions at each of five radii for each of three cartridge tools on a synthetic field. Each of 450 segments carries soil and debris count forward. It checks return values, every soil byte, ordered texture destinations and colors, and debris triggers. This replay skips from 02099BBC to 02099C60 after the counter reset. Separate tests compare launches and motion using the original ARM9 camera routines with orthographic test matrices. Rendering remains outside these tests.

## Next session

Verify the integrated title replay against a recording with real save responses, camera state and device events before enabling native dispatch. Use the sequence in [title_replay.hpp](../tests/title_replay.hpp) as the starting point. The test supplies a successful storage response and a generated trigonometry table. The cartridge model comparisons use the table at 0206F47C.

For a mismatch, check the first divergent frame in this order.

- Compare the local task, model stage, sprite stage and dialog phase before the frame.
- Check the selected slot, brightness and capture flags after input. The capture-ready flag and the animation-complete flag have different meanings.
- Compare the previous frame's hit centers, then each submitted layer's rotation, scale and position. Save one copy of the shared layer per submission.
- On exit, compare the latched selection, descriptor and argument before unloading the overlay.

1. Trace the callers that choose camera poses and clipping planes. Compare the reconstructed matrices with captures from gameplay.
2. Trace the HUD and sprite updates at 020A0970 and 020A0188, the remaining tool-specific callbacks and the resource services in the awakening session. Investigate the consumer of settled particles before assigning a lifetime.
3. Switch complete calls to native execution where no intermediate device event is observable. Preserve the resumable path for mid-call snapshots. Verify slot restoration, audio and rapid circles before packaging.
4. Trace large actor behavior and event argument changes.
5. Trace the Ultimate camera update at 02096728 and the remaining scene entry calls 02095E48, 02095DF4, 02096D78 and 02096B70. The model setup trace stops at engine bindings, so feed recorded bindings into the playback comparison. Extend the field replays to additional enemy and stage callbacks, including linked input and the scene following a victory.
