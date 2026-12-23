// The functions that the page, or a test, calls.
#include <cstring>
#include <memory>
#include <string>

#include "../game/engine.hpp"
#ifdef PICTURE_TEST
#include "../game/console/display.hpp"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

#include "renderer.hpp"
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace {
std::unique_ptr<app::Engine> engine;
std::string problem;
#ifdef __EMSCRIPTEN__
std::unique_ptr<app::Renderer> renderer;
app::Renderer& gpu() {
    if (!renderer) renderer = std::make_unique<app::Renderer>("#screens");
    return *renderer;
}
void photograph(uint8_t* out) {
    const auto& screen = *engine->running();
    const auto space = screen.space();
    gpu().capture(engine->console.memory, screen.registers(false), space.engine ? &space.engine->shown() : nullptr, space.display, out);
}
#endif
template <class Run>
int guarded(Run&& run) {
    try {
        return run();
    } catch (const std::exception& e) {
        problem = e.what();
        return -1;
    }
}
} // namespace

API const char* gameProblem() { return problem.c_str(); }
API int gameLoad(const uint8_t* rom, int size) {
    return guarded([&] {
        engine.reset(), engine = std::make_unique<app::Engine>(std::vector<uint8_t>(rom, rom + size));
#ifdef __EMSCRIPTEN__
        // The clock of the console counts local seconds since 2000.
        engine->storage.chip.clock = [] { return uint64_t(EM_ASM_DOUBLE({ return Math.floor(Date.now() / 1000 - new Date().getTimezoneOffset() * 60 - 946684800); })); };
        engine->storage.timer = [] { return uint16_t(EM_ASM_INT({ return Math.floor(Math.random() * 65536); })); };
#endif
        return 1;
    });
}
API int gameOpenBook(uint32_t a, uint32_t b, uint32_t c, int owned, int page, int entry, int names, int list) {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
        engine->openBook({a, b, c}, unsigned(owned), {spectrobes::PictureBook::Page(page), uint8_t(entry), int16_t(names), int16_t(list)});
        return 1;
    });
}
API int gameTurnOn() {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
        return engine->turnOn(), 1;
    });
}
API int gameOpenTitle(int menuEntry) {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
        return engine->openTitle(menuEntry != 0), 1;
    });
}
// `mode` is one of BackupScene::Mode without the wireless ones: 2 loads, 4 saves.
API int gameOpenPlanets() { return guarded([&] { return engine->openPlanets(), 1; }); }
API int gameOpenBackup(int mode) {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
        engine->openBackup(app::BackupScreen::Mode(mode));
        return 1;
    });
}
API int gameOpenField() {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
        return engine->openField(), 1;
    });
}
// The save chip, 65536 bytes, and how often it was written to
API uint8_t* gameChip() { return engine ? engine->storage.chip.data.data() : nullptr; }
API int gameChipChanges() { return engine ? int(engine->storage.chip.changes) : 0; }
// Goes on to the scene after the one that is over. 0 if it is not connected; gameLeft() is its number in map::Target or LabScreen::Way then.
API int gameNext() { return guarded([&] { return int(engine && engine->next()); }); }
API int gameSkip() { return guarded([&] { return int(engine && engine->skip()); }); }
API int gameLeft() {
    if (const auto* lab = engine ? dynamic_cast<const app::LabScreen*>(engine->running()) : nullptr) return int(lab->choice().way);
    const auto* map = engine ? dynamic_cast<const app::MapScreen*>(engine->running()) : nullptr;
    return map ? int(map->left) : 0;
}
API int gamePlace() { return engine ? int(engine->where()) : 0; }
// The microphone: the page writes its last 128 samples here before each frame, at 8000 in a second.
API int16_t* gameEar(int open) { return engine ? (engine->console.ear.open = open != 0, engine->console.ear.heard.data()) : nullptr; }
// Whether the game listened in the last frame
API int gameListens() { return engine && engine->console.ear.wanted; }
int keptScale = 2;  // of the pictures that gameFrame keeps
bool trailing = false;  // whether the last frame left a trail
int drawnScale = 0;  // of the 3D layer that is there now; 0 after the settings changed
// 1 while the scene runs, 0 once it is over, -1 for a problem. `newKeys` has the keys that went down in this frame.
// Bit 12 of `keys` is no button: the player blows into the microphone.
API int gameFrame(int pressed, int released, int touching, int x, int y, int keys, int newKeys) {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
#ifdef __EMSCRIPTEN__
        if (engine->running()) engine->running()->photograph = photograph;
#endif
        engine->console.ear.wanted = false;
        const int going = int(engine->frame({pressed != 0, released != 0, touching != 0, x, y, uint16_t(keys & 0xFFF), uint16_t(newKeys & 0xFFF), (keys & 0x1000) != 0}));
#ifdef __EMSCRIPTEN__
        // Every frame counts here, also those that are not shown.
        if (const auto* screen = engine->running(); going && screen && screen->halves()) {
            gpu();
            const auto space = screen->space();
            renderer->drawSpace(engine->console.memory, space.engine->shown(), *space.display, keptScale), drawnScale = keptScale;
            renderer->sway = screen->sway();
            renderer->keep(engine->console.memory, screen->mainBelow(), screen->registers(false), keptScale);
        }
        const auto* screen = engine->running();
        const auto trail = going && screen ? screen->trail() : std::nullopt;
        if (trail) {
            gpu();
            const auto space = screen->space();
            renderer->drawSpace(engine->console.memory, space.engine->shown(), *space.display, keptScale), drawnScale = keptScale;
            renderer->leaveTrail(engine->console.memory, screen->registers(false), trail->now, trail->before, !trailing, keptScale);
        }
        trailing = trail.has_value();
#endif
        return going;
    });
}
// The sound of the last frame: pairs of samples, 48000 in a second
API const float* gameSound() { return engine ? engine->console.speaker.sound().data() : nullptr; }
API int gameSoundCount() { return engine ? int(engine->console.speaker.sound().size() / 2) : 0; }
// Whether the flat characters and effects keep still between the steps of their animations, which the original gets wrong
API void gameSteady(int on) { app::BillboardWorld::steady = on != 0; }
#ifdef __EMSCRIPTEN__
// How the picture is made: samples for the edges of the 3D (0 for none), filtered textures, and colors without steps
API int gameLook(int samples, int filtered, int smooth) { return guarded([&] { return gpu().setLook({samples, filtered != 0, smooth != 0}), drawnScale = 0, 1; }); }
// Both screens on the canvas, each pixel of the console `scale` pixels wide.
API int gameDraw(int scale) {
    return guarded([&] {
        if (!engine || !engine->running()) return 0;
        gpu();
        const auto& screen = *engine->running();
        const auto space = screen.space();
        renderer->sway = screen.sway();
        if (space.engine && (screen.registers(false).control & 8) && !((screen.halves() || trailing) && drawnScale == scale)) renderer->drawSpace(engine->console.memory, space.engine->shown(), *space.display, scale);
        keptScale = drawnScale = scale;
        if (const auto* film = screen.cinema()) renderer->drawFilm(film->colors, film->number, screen.mainBelow(), screen.registers(false), scale),
                                                  renderer->draw(engine->console.memory, true, !screen.mainBelow(), screen.registers(true), scale);
        else if (screen.halves()) renderer->draw(engine->console.memory, false, screen.mainBelow(), screen.registers(false), scale),
                             renderer->drawKept(engine->console.memory, !screen.mainBelow(), screen.registers(true), scale);
        else if (trailing) renderer->drawTrail(screen.mainBelow(), screen.registers(false), scale),
                           renderer->draw(engine->console.memory, true, !screen.mainBelow(), screen.registers(true), scale);
        else for (int i = 0; i < 2; ++i) renderer->draw(engine->console.memory, i, bool(i) != screen.mainBelow(), screen.registers(i), scale);
        return 1;
    });
}
#ifdef PICTURE_TEST
// How many pixels of the last picture, at scale 1, differ from the one drawn on the processor.
API int gamePictureErrors() {
    int count = 0;
    static app::Display::Pixels mine, theirs;
    for (int i = 0; i < 2; ++i) {
        app::Display::draw(engine->console.memory, i, engine->running()->registers(i), mine);
        renderer->read(bool(i) != engine->running()->mainBelow(), theirs.data());
        for (size_t at = 0; at < mine.size(); ++at) count += mine[at] != theirs[at];
    }
    return count;
}
#endif
#elif defined(PICTURE_TEST)
API const uint32_t* gameScreen(int which) {
    static app::Display::Pixels pixels[2];
    return app::Display::draw(engine->console.memory, which, engine->running()->registers(which), pixels[which]), pixels[which].data();
}
#endif
// What the player chose in the title: four times the page of the menu, plus the entry
API int gameTitleChoice() {
    const auto* title = engine ? dynamic_cast<const app::TitleScreen*>(engine->running()) : nullptr;
    return title ? int(title->choice().page * 4 + title->choice().entry) : -1;
}
// In the picture book: step, page, entry, and the place of both lists.
API void gameBook(int* out) {
    if (!engine || !engine->book()) return;
    const auto& rules = engine->book()->rules();
    const auto& choice = rules.choice();
    for (int v : {int(rules.step()), int(choice.page), int(choice.entry), int(choice.names), int(choice.list)}) *out++ = v;
}
#if defined(REFERENCE_TEST) || defined(PICTURE_TEST)
API int gameSoundOf(int handle, int effect) { return guarded([&] { return engine->console.sound(unsigned(handle), unsigned(effect)), 1; }); }
API int gameOpenMovie(int scene) { return guarded([&] { return engine->storage.setHalf(0x7A, uint16_t(scene)), engine->openMovie(), 1; }); }
API int gamePassPlanets() { return guarded([&] { return engine->passPlanets(), 1; }); }
API int gameOpenExcavation() { return guarded([&] { return engine->openExcavation(), 1; }); }
API int gameOpenAwakening() { return guarded([&] { return engine->openAwakening(), 1; }); }
API int gameOpenBattle(int variant) { return guarded([&] { return engine->openBattle(variant), 1; }); }
API int gameOpenTeam() { return guarded([&] { return engine->openTeam(), 1; }); }
// 0 the field, 1 the next battle of a course, 2 the points of the course
API int gameResultExit() {
    const auto* result = dynamic_cast<const app::ResultScreen*>(engine->running());
    return result ? int(result->exit()) : -1;
}
API int gameOpenChamber() { return guarded([&] { return engine->openChamber(), 1; }); }
API int gameOpenChambers() { return guarded([&] { return engine->openChambers(), 1; }); }
API int gameOpenMoving() { return guarded([&] { return engine->openMoving(), 1; }); }
API int gameOpenEvolution() { return guarded([&] { return engine->openEvolution(), 1; }); }
API int gameOpenParts() { return guarded([&] { return engine->openParts(), 1; }); }
API int gameOpenLights() { return guarded([&] { return engine->openLights(), 1; }); }
API int gameOpenMinerals() { return guarded([&] { return engine->openMinerals(), 1; }); }
API int gameOpenBriefing() { return guarded([&] { return engine->openBriefing(), 1; }); }
API int gameOpenResult() { return guarded([&] { return engine->openResult(), 1; }); }
API int gameOpenMobile() { return guarded([&] { return engine->openMobile(), 1; }); }
API int gameOpenStatus() { return guarded([&] { return engine->openStatus(), 1; }); }
API int gameOpenSquad(int mode) { return guarded([&] { return engine->openSquad(mode), 1; }); }
API int gameOpenStock(int purpose) { return guarded([&] { return engine->openStock(purpose & 3, purpose & 4), 1; }); }
API int gameOpenRename(int stored) { return guarded([&] { return engine->openRename(unsigned(stored)), 1; }); }
API int gameOpenCard() { return guarded([&] { return engine->openCard(), 1; }); }
API int gameOpenCubes() { return guarded([&] { return engine->openCubes(), 1; }); }
API int gameOpenShop(int kind) { return guarded([&] { return engine->openShop(kind), 1; }); }
API int gameOpenPuzzle() { return guarded([&] { return engine->openPuzzle(), 1; }); }
API int gameOpenCredits() { return guarded([&] { return engine->openCredits(), 1; }); }
API int gameOpenSlides() { return guarded([&] { return engine->openSlides(), 1; }); }
API int gameOpenCourse() { return guarded([&] { return engine->openCourse(), 1; }); }
API int gameOpenUltimate() { return guarded([&] { return engine->openUltimate(), 1; }); }
// The weights of the captured pictures, if the scene has them, and how many pictures there were
API int gameMainBelow() { return engine && engine->running() && engine->running()->mainBelow(); }
API int gameTrail(uint32_t* out) {
    const auto trail = engine->running()->trail();
    if (trail) out[0] = trail->now, out[1] = trail->before;
    return trail.has_value();
}
API int gamePictures() {
    const auto trail = engine->running()->trail();
    return trail ? int(trail->picture) : 0;
}
API int gameOpenViewer() { return guarded([&] { return engine->openViewer(), 1; }); }
API int gameChosen() { return engine->chosen(); }
API int gameOpenGear() { return guarded([&] { return engine->openGear(), 1; }); }
API int gameOpenItems(int findings) { return guarded([&] { return engine->openItems(findings), 1; }); }
API int gameOpenLab() { return guarded([&] { return engine->openLab(), 1; }); }
API int gameNewGame() { return guarded([&] { return engine->storage.newGame(engine->console), 1; }); }
#endif
#ifdef REFERENCE_TEST
API void gameShade(int* out) {
    const auto* map = dynamic_cast<const app::MapScreen*>(engine->running());
    if (!map) return;
    const auto& m = map->scene.message;
    for (int v : {int(m.step), int(m.frame), int(m.alpha), int(m.targetAlpha), int(m.shade), int(m.wantsShade), int(m.keepShade), int(m.event)}) *out++ = v;
}
API void gameRepeat(int on) { engine->console.repeats = on; }
API uint8_t* gameState() { return engine->storage.state.data(); }
API uint8_t* gameBoxes() { return engine->storage.session.boxes.resize(0x4000), engine->storage.session.boxes.data(); }  // the stored Spectrobes
API int gameMemory(uint32_t address, int size, uint8_t* out) {
    return guarded([&] { return std::memcpy(out, engine->console.memory.at(address, uint32_t(size)), size_t(size)), 1; });
}
// The commands that the scene sends to the geometry engine from now on: each its number and its parameters.
std::vector<uint32_t> sent;
API int gameCommands(uint32_t* out, int room) {
    if (auto* world = engine->running()->models3d())
        world->listener = [](uint8_t op, const uint32_t* values, unsigned count) { sent.push_back(op), sent.insert(sent.end(), values, values + count); };
    const int count = int(sent.size());
    if (count <= room) std::copy(sent.begin(), sent.end(), out);
    sent.clear();
    return count;
}
API void gameSpace(uint32_t* out) {
    const auto* d = engine->running()->space().display;
    if (!d) return;
    for (uint32_t v : {uint32_t(d->control), d->clearColor, uint32_t(d->clearDepth), d->fogColor, uint32_t(d->fogOffset)}) *out++ = v;
    for (auto v : d->fog) *out++ = v;
}
// Where the player of the field stands, the event the room was entered with, and what the field does
API void gameWhere(int* out) {
    const auto* map = dynamic_cast<const app::MapScreen*>(engine->running());
    if (!map) return;
    const auto& p = map->scene.player;
    for (int v : {p.position.x, p.position.y, p.position.z, int(p.heading), int(map->save.mapId), int(map->scene.field.request), int(p.walk.active), int(p.locked),
                  int(map->save.location.scene), int(map->scene.tasks.phase), int(map->scene.message.event), int(map->scene.message.step), int(map->scene.field.scripted)}) *out++ = v;
}
// The first boss that stands on the map: whether there is one, whether it is drawn, its action and its place
API void gameBoss(int* out) {
    const auto* map = dynamic_cast<const app::MapScreen*>(engine->running());
    *out = map && !map->scene.bosses.empty();
    if (!*out) return;
    const auto& boss = map->scene.bosses.front();
    const auto at = (*map->scene.player.actors)[boss.actor].position;
    for (int v : {int(boss.figure.drawn), int(boss.figure.action), at.x, at.y, at.z}) *++out = v;
}
// The turned layer 3 of the second part
API void gameTurned(int* out) {
    const auto& t = engine->running()->registers(true).turns[1];
    for (int v : {int(t.xx), int(t.xy), int(t.yx), int(t.yy), int(t.x), int(t.y)}) *out++ = v;
}
// The requests for sounds since the last call
API int gameSway(uint8_t* out) {  // the shifts of the lines, for tests
    const auto* lines = engine->running()->sway();
    return lines ? std::copy_n(lines, 192, out), 1 : 0;
}
API int gameEffect(int handle) { return engine->console.sounds().effectOf(handle); }
API int gameHears(int effect) { return engine->console.sounds().playingEffects(effect); }
API int gameSong(int handle) { return engine->console.sounds().songOf(handle); }
API void gameHealth(int side, int hp) {
    if (auto* b = dynamic_cast<app::BattleScreen*>(engine->running())) b->setHealth(unsigned(side), int16_t(hp));
}
API void gameFighters(int* out) {
    if (auto* b = dynamic_cast<app::BattleScreen*>(engine->running())) for (int v : b->standing()) *out++ = v;
}
API int gameAsked(int32_t* out, int most) {
    auto& asked = engine->console.sounds().asked;
    const int count = int(asked.size());
    if (count > most) return -1;
    std::copy(asked.begin(), asked.end(), out), asked.clear();
    return count / 4;
}
API void gameRegisters(int lower, uint16_t* out) {
    const auto& r = engine->running()->registers(lower != 0);
    *out++ = uint16_t(r.control), *out++ = uint16_t(r.control >> 16);
    for (auto v : r.layers) *out++ = v;
    for (auto v : r.offsets) *out++ = v;
    *out++ = r.blend, *out++ = r.blendAlpha, *out++ = r.blendLight, *out++ = r.brightness;
}
#endif
