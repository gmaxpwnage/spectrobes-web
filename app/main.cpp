// The functions that the page, or a test, calls.
#include <cstring>
#include <memory>
#include <string>

#include "engine.hpp"
#ifdef PICTURE_TEST
#include "display.hpp"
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
// Goes on to the scene after the one that is over. 0 if it is not connected; gameLeft() is its number in map::Target then.
API int gameNext() { return guarded([&] { return int(engine && engine->next()); }); }
API int gameSkip() { return guarded([&] { return int(engine && engine->skip()); }); }
API int gameLeft() {
    const auto* map = engine ? dynamic_cast<const app::MapScreen*>(engine->running()) : nullptr;
    return map ? int(map->left) : 0;
}
API int gamePlace() { return engine ? int(engine->where()) : 0; }
int keptScale = 2;  // of the pictures that gameFrame keeps
// 1 while the scene runs, 0 once it is over, -1 for a problem. `newKeys` has the keys that went down in this frame.
API int gameFrame(int pressed, int released, int touching, int x, int y, int keys, int newKeys) {
    return guarded([&] {
        if (!engine) throw std::runtime_error("No cartridge is loaded.");
#ifdef __EMSCRIPTEN__
        if (engine->running()) engine->running()->photograph = photograph;
#endif
        const int going = int(engine->frame({pressed != 0, released != 0, touching != 0, x, y, uint16_t(keys), uint16_t(newKeys)}));
#ifdef __EMSCRIPTEN__
        // Every frame counts here, also those that are not shown.
        if (const auto* screen = engine->running(); going && screen && screen->halves()) {
            gpu();
            const auto space = screen->space();
            renderer->drawSpace(engine->console.memory, space.engine->shown(), *space.display, keptScale);
            renderer->keep(engine->console.memory, screen->mainBelow(), screen->registers(false), keptScale);
        }
#endif
        return going;
    });
}
#ifdef __EMSCRIPTEN__
// Both screens on the canvas, each pixel of the console `scale` pixels wide.
API int gameDraw(int scale) {
    return guarded([&] {
        if (!engine || !engine->running()) return 0;
        gpu();
        const auto& screen = *engine->running();
        const auto space = screen.space();
        if (space.engine && (screen.registers(false).control & 8) && !(screen.halves() && keptScale == scale)) renderer->drawSpace(engine->console.memory, space.engine->shown(), *space.display, scale);
        keptScale = scale;
        if (screen.halves()) renderer->draw(engine->console.memory, false, screen.mainBelow(), screen.registers(false), scale),
                             renderer->drawKept(engine->console.memory, !screen.mainBelow(), screen.registers(true), scale);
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
API int gamePassPlanets() { return guarded([&] { return engine->passPlanets(), 1; }); }
API int gameNewGame() { return guarded([&] { return engine->storage.newGame(engine->console), 1; }); }
#endif
#ifdef REFERENCE_TEST
API void gameShade(int* out) {
    const auto* map = dynamic_cast<const app::MapScreen*>(engine->running());
    if (!map) return;
    const auto& m = map->scene.message;
    for (int v : {int(m.step), int(m.frame), int(m.alpha), int(m.targetAlpha), int(m.shade), int(m.wantsShade), int(m.keepShade), int(m.event)}) *out++ = v;
}
API uint8_t* gameState() { return engine->storage.state.data(); }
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
API void gameRegisters(int lower, uint16_t* out) {
    const auto& r = engine->running()->registers(lower != 0);
    *out++ = uint16_t(r.control), *out++ = uint16_t(r.control >> 16);
    for (auto v : r.layers) *out++ = v;
    for (auto v : r.offsets) *out++ = v;
    *out++ = r.blend, *out++ = r.blendAlpha, *out++ = r.blendLight, *out++ = r.brightness;
}
#endif
