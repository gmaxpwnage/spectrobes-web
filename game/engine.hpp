// Runs the recovered scenes one after the other and draws the two screens.
#pragma once

#include <memory>

#include "planets/planet_selection.hpp"
#include "save/backup_screen.hpp"
#include "incubator/parts_screen.hpp"
#include "planets/planet_scene.hpp"
#include "story/puzzle_screen.hpp"
#include "story/credits_screen.hpp"
#include "story/slides_screen.hpp"
#include "battle/battle_screen.hpp"
#include "book/book_screen.hpp"
#include "map/briefing_screen.hpp"
#include "lab/card_screen.hpp"
#include "incubator/chamber_screen.hpp"
#include "incubator/chambers_screen.hpp"
#include "lab/cube_screen.hpp"
#include "incubator/evolution_screen.hpp"
#include "excavation/excavation_screen.hpp"
#include "map/field_save.hpp"
#include "items/gear_screen.hpp"
#include "items/items_screen.hpp"
#include "lab/lab_screen.hpp"
#include "title/logo_screen.hpp"
#include "map/map_screen.hpp"
#include "incubator/lights_screen.hpp"
#include "incubator/minerals_screen.hpp"
#include "story/movie_screen.hpp"
#include "incubator/moving_screen.hpp"
#include "storage/rename_screen.hpp"
#include "storage/squad_screen.hpp"
#include "mobile/status_screen.hpp"
#include "storage/stock_screen.hpp"
#include "console/storage.hpp"
#include "battle/team_screen.hpp"
#include "title/title_screen.hpp"
#include "shop/shop_screen.hpp"
#include "ultimate/ultimate_screen.hpp"
#include "book/viewer_screen.hpp"
#include "excavation/wake_screen.hpp"
#include "battle/course_screen.hpp"

namespace app {

class Engine {
public:
    enum class Place : int { nowhere, logos, book, title, field, backup, planets, excavation, lab, awakening, team, battle, result, briefing, chambers, chamber, minerals, moving, evolution, parts, lights, mobile, status, items, gear, squad, stock, rename, viewer, cubes, card, shop, ultimate, course, puzzle, slides, credits, movie };

    Console console;
    Storage storage;

    explicit Engine(std::vector<uint8_t> dump) : console(std::move(dump)) {}

    void turnOn() {
        screen.reset();
        console.seeded = false, console.begin(6);
        storage.turnOn(console);
        screen = std::make_unique<LogoScreen>(console, storage);
        place = Place::logos;
    }
    void openTitle(bool menuEntry = false) {
        screen.reset(), storage.session = {};
        screen = std::make_unique<TitleScreen>(console, storage, menuEntry);
        place = Place::title;
    }
    // What the planet selection of a new game leaves in the state, without showing it (for tests)
    void passPlanets() {
        namespace planets = spectrobes::planet_selection;
        auto save = field_save::read(storage);
        planets::Selection selection;
        planets::Visit visit;
        planets::enter(selection, visit, save.location, save.display);
        planets::begin(selection, save.mapId);
        if (save.mapId == 152) save.setFlag(152, true), save.mapId = 0xFFFE;
        planets::leave(selection, visit, save.location, save.mapId, save);
        field_save::write(storage, save);
    }
    void openField() {
        screen.reset();
        screen = std::make_unique<MapScreen>(console, storage);
        place = Place::field;
    }
    void openExcavation() {
        screen.reset();
        screen = std::make_unique<ExcavationScreen>(console, storage);
        place = Place::excavation;
    }
    void openMobile() {
        screen.reset();
        screen = std::make_unique<LabScreen>(console, storage, LabScreen::mobile);
        place = Place::mobile;
    }
    void openStatus() {
        screen.reset();
        screen = std::make_unique<StatusScreen>(console, storage);
        place = Place::status;
    }
    void openPuzzle() {  // the machine with the ball and the ring
        screen.reset();
        screen = std::make_unique<PuzzleScreen>(console, storage);
        place = Place::puzzle;
    }
    void openMovie() {  // the one for the number of the scene in the state
        screen.reset();
        screen = std::make_unique<MovieScreen>(console, storage);
        place = Place::movie;
    }
    void openCredits() {
        screen.reset();
        screen = std::make_unique<CreditsScreen>(console, storage);
        place = Place::credits;
    }
    void openSlides() {  // how fossils are cleaned
        screen.reset();
        screen = std::make_unique<SlidesScreen>(console);
        place = Place::slides;
    }
    void openCourse() {  // its score
        screen.reset();
        screen = std::make_unique<CourseScreen>(console, storage);
        place = Place::course;
    }
    void openSquad(int mode) {  // 1 before the battles of a course
        screen.reset();
        screen = std::make_unique<SquadScreen>(console, storage, uint32_t(mode));
        place = Place::squad;
    }
    void openStock(int purpose, bool returns = false) {  // to look at the stored Spectrobes, to release some, or the custom parts
        screen.reset();
        screen = std::make_unique<StockScreen>(console, storage, StockScreen::Purpose(purpose), returns);
        place = Place::stock;
    }
    int chosen() const { return int(dynamic_cast<StockScreen&>(*screen).opens().value_or(~0u)); }
    void openViewer() {  // of the picture book, which has left what to show
        screen.reset();
        screen = std::make_unique<ViewerScreen>(console, storage);
        place = Place::viewer;
    }
    void openShop(int kind) {
        screen.reset();
        screen = std::make_unique<ShopScreen>(console, storage, ShopKind(kind));
        place = Place::shop;
    }
    void openCard() {
        screen.reset();
        screen = std::make_unique<CardScreen>(console, storage);
        place = Place::card;
    }
    void openCubes() {
        screen.reset();
        screen = std::make_unique<CubeScreen>(console, storage);
        place = Place::cubes;
    }
    void openRename(unsigned stored) {  // its place in the storage
        screen.reset();
        screen = std::make_unique<RenameScreen>(console, storage, stored);
        place = Place::rename;
    }
    void openGear() {
        screen.reset();
        screen = std::make_unique<GearScreen>(console, storage);
        place = Place::gear;
    }
    void openItems(bool findings) {
        screen.reset();
        screen = std::make_unique<ItemsScreen>(console, storage, findings);
        place = Place::items;
    }
    void openLab() {
        screen.reset();
        screen = std::make_unique<LabScreen>(console, storage);
        place = Place::lab;
    }
    void openAwakening() {
        screen.reset();
        screen = std::make_unique<WakeScreen>(console, storage);
        place = Place::awakening;
    }
    void openBattle(bool variant, bool returns = false) {  // after an Ultimate
        screen.reset();
        screen = std::make_unique<BattleScreen>(console, storage, variant, returns);
        place = Place::battle;
    }
    void openUltimate() {
        screen.reset();
        screen = std::make_unique<UltimateScreen>(console, storage);
        place = Place::ultimate;
    }
    void openBriefing() {
        screen.reset();
        screen = std::make_unique<BriefingScreen>(console, storage);
        place = Place::briefing;
    }
    void openChambers() {
        screen.reset();
        screen = std::make_unique<ChambersScreen>(console, storage);
        place = Place::chambers;
    }
    void openChamber() {
        screen.reset();
        screen = std::make_unique<ChamberScreen>(console, storage);
        place = Place::chamber;
    }
    void openMinerals() {
        screen.reset();
        screen = std::make_unique<MineralsScreen>(console, storage);
        place = Place::minerals;
    }
    void openMoving() {
        screen.reset();
        screen = std::make_unique<MovingScreen>(console, storage);
        place = Place::moving;
    }
    void openEvolution() {
        screen.reset();
        screen = std::make_unique<EvolutionScreen>(console, storage);
        place = Place::evolution;
    }
    void openLights() {
        screen.reset();
        screen = std::make_unique<LightsScreen>(console, storage);
        place = Place::lights;
    }
    void openParts() {
        screen.reset();
        screen = std::make_unique<PartsScreen>(console, storage);
        place = Place::parts;
    }
    void openResult() {
        screen.reset();
        screen = std::make_unique<ResultScreen>(console, storage);
        place = Place::result;
    }
    void openTeam() {
        screen.reset();
        screen = std::make_unique<TeamScreen>(console, storage);
        place = Place::team;
    }
    void openPlanets() {
        screen.reset();
        screen = std::make_unique<PlanetScene>(console, storage);
        place = Place::planets;
    }
    void openBackup(BackupScreen::Mode mode) {
        screen.reset();
        screen = std::make_unique<BackupScreen>(console, storage, mode);
        place = Place::backup;
    }
    // `seen` has a bit for each species as in the save at +0x157C, `owned` one for each special form.
    void openBook(const std::array<uint32_t, 3>& seen, unsigned owned, const PictureBook::Choice& last = {}) {
        Collection collection;
        std::array<bool, book::specials> forms{};
        for (unsigned i = 0; i < collection.known.size(); ++i) collection.known[i] = seen[i];
        for (unsigned i = 0; i < forms.size(); ++i) forms[i] = owned >> i & 1;
        screen.reset();
        screen = std::make_unique<BookScreen>(console, collection, forms, last);
        place = Place::book, fromLab = false;
    }
    // The book of the lab: 020A3C58 and 020A441C, with the last choice at save+0x1BFC
    void openSavedBook() {
        unsigned owned = 0;
        for (unsigned i = 0; i < book::specials; ++i) owned |= unsigned(storage.state[firstForm + i] != 0) << i;
        PictureBook::Choice last;
        if (storage.state[0x1BFE])
            last = {PictureBook::Page(storage.state[0x1BFD]), storage.state[0x1BFC], int16_t(storage.half(0x1C00)), int16_t(storage.half(0x1C02))};
        openBook({storage.word(0x157C), storage.word(0x1580), storage.word(0x1584)}, owned, last);
        fromLab = true;
    }

    // Returns false once the scene is over.
    bool frame(const Input& input) {
        if (!screen) return false;
        const bool goesOn = screen->frame(input);
        return console.speaker.frame(), goesOn;
    }
    // After a scene is over: opens the one that follows, or returns false if that one is not connected.
    bool next() {
        if (place == Place::logos || place == Place::credits) return openTitle(), true;
        if (place == Place::battle) {
            auto& battle = dynamic_cast<BattleScreen&>(*screen);
            if (battle.left() == spectrobes::battle::Target::ultimate) return battle.interrupt(), openUltimate(), true;
            const bool won = battle.won();
            battle.keep();
            auto now = field_save::read(storage);
            now.transition = 0;  // the enemy is gone
            field_save::write(storage, now);
            if (storage.half(0x10AA) == 1) return CourseRecord::add(storage) ? openResult() : openCourse(), true;  // 020A9B38
            return won ? openResult() : openField(), true;
        }
        if (place == Place::ultimate) return openBattle(storage.half(0x10AA) == 1, true), true;
        if (place == Place::briefing) return openBattle(false), true;
        if (place == Place::title) {
            if (dynamic_cast<TitleScreen&>(*screen).demo()) return openMovie(), true;
            const auto [page, entry] = dynamic_cast<TitleScreen&>(*screen).choice();
            if (page || (entry != 0 && entry != 2)) return false;
            if (entry == 0) openMovie();
            else openField();
            return true;
        }
        if (place == Place::movie) {
            using movie = spectrobes::movie::Target;
            const auto target = dynamic_cast<MovieScreen&>(*screen).target();
            return target == movie::planetSelect ? openPlanets() : target == movie::title ? openTitle() : openField(), true;
        }
        if (place == Place::result) {
            using Exit = spectrobes::battle::BattleResult::Exit;
            const auto exit = dynamic_cast<ResultScreen&>(*screen).exit();
            return exit == Exit::nextLayer ? openSquad(1) : exit == Exit::score ? openCourse() : openField(), true;
        }
        if (place == Place::squad && dynamic_cast<SquadScreen&>(*screen).rules().mode == spectrobes::CourseTeam::course) return openBattle(true), true;
        if (place == Place::course || place == Place::puzzle || place == Place::slides) return openField(), true;
        if (place == Place::backup || place == Place::planets || place == Place::excavation) return openField(), true;
        if (place == Place::awakening || place == Place::team) return openLab(), true;
        if (place == Place::lab) {
            const auto way = dynamic_cast<LabScreen&>(*screen).choice().way;
            if (way == LabScreen::Way::field) return openField(), true;
            if (way == LabScreen::Way::team) return openTeam(), true;
            if (way == LabScreen::Way::incubator) return openChambers(), true;
            if (way == LabScreen::Way::awakening) return openAwakening(), true;
            if (way == LabScreen::Way::lists) return openStock(dynamic_cast<LabScreen&>(*screen).choice().argument), true;
            return way == LabScreen::Way::book && (openSavedBook(), true);
        }
        if (place == Place::mobile) {
            const auto way = dynamic_cast<LabScreen&>(*screen).choice().way;
            if (way == LabScreen::Way::status) return openStatus(), true;
            if (way == LabScreen::Way::wireless) return openSquad(0), true;
            if (way == LabScreen::Way::equipment) return openGear(), true;
            if (way == LabScreen::Way::items) return openItems(dynamic_cast<LabScreen&>(*screen).choice().argument), true;
            return way == LabScreen::Way::field && (openField(), true);
        }
        if (place == Place::stock) {
            const auto opened = dynamic_cast<StockScreen&>(*screen).opens();
            return opened ? openRename(*opened) : openLab(), true;
        }
        if (place == Place::rename) return openStock(0, true), true;
        if (place == Place::viewer) return openSavedBook(), true;
        if (place == Place::cubes || place == Place::card || place == Place::shop) return openField(), true;
        if (place == Place::squad) return openMobile(), true;
        if (place == Place::gear) return openMobile(), true;
        if (place == Place::items) return dynamic_cast<ItemsScreen&>(*screen).toField() ? openField() : openMobile(), true;
        if (place == Place::status) return storage.half(0x7A) == 30 ? openField() : openMobile(), true;
        if (place == Place::chambers) return dynamic_cast<ChambersScreen&>(*screen).entered() ? openChamber() : openLab(), true;
        if (place == Place::chamber) {
            using Way = ChamberScreen::Way;
            switch (dynamic_cast<ChamberScreen&>(*screen).way()) {
                case Way::chambers: return openChambers(), true;
                case Way::minerals: return openMinerals(), true;
                case Way::moving: return openMoving(), true;
                case Way::evolution: return openEvolution(), true;
                case Way::parts: return openParts(), true;
                case Way::lights: return openLights(), true;
                default: return false;
            }
        }
        if (place == Place::parts && dynamic_cast<PartsScreen&>(*screen).changed()) return openEvolution(), true;
        if (place == Place::parts || place == Place::lights || place == Place::minerals || place == Place::moving || place == Place::evolution) return openChamber(), true;
        if (place == Place::book && fromLab) {  // 020A2A70 and 020A2B88
            const auto& rules = book()->rules();
            const bool opened = rules.step() == PictureBook::Step::opening;
            storage.state[0x1BFE] = opened;
            if (opened) {
                const auto& choice = rules.choice();
                storage.state[0x1BFC] = choice.entry, storage.state[0x1BFD] = choice.page;
                storage.setHalf(0x1C00, uint16_t(choice.names)), storage.setHalf(0x1C02, uint16_t(choice.list));
                return openViewer(), true;
            }
            return openLab(), true;
        }
        if (place != Place::field) return false;
        const auto left = dynamic_cast<MapScreen&>(*screen).left;
        if (left == map::Target::planetSelect) return openPlanets(), true;
        if (left == map::Target::battleVariant) CourseRecord::begin(storage);
        if (left == map::Target::battle || left == map::Target::battleVariant) return openBattle(left == map::Target::battleVariant), true;
        else if (left == map::Target::briefing) return openBriefing(), true;
        else if (left == map::Target::excavation) return openExcavation(), true;
        else if (left == map::Target::lab) return openLab(), true;
        else if (left == map::Target::mobile) return openMobile(), true;
        else if (left == map::Target::mobileStatus) return openStatus(), true;
        else if (left == map::Target::backup) return openBackup(BackupScreen::Mode::save), true;
        else if (left == map::Target::eventP6) return openPuzzle(), true;
        else if (left == map::Target::movie) return openMovie(), true;
        else if (left == map::Target::staff) return openCredits(), true;
        else if (left == map::Target::fossilExp) return openSlides(), true;
        else if (left == map::Target::cubeList) return openCubes(), true;
        else if (left == map::Target::card) return openCard(), true;
        else if (left >= map::Target::items && left <= map::Target::minerals) return openShop(int(left) - int(map::Target::items)), true;
        else if (left != map::Target::map) return false;
        return openField(), true;
    }
    // Back into the room, or the lab's menu, when next() has nothing to open
    bool skip() {
        if (place == Place::book && fromLab) return openSavedBook(), true;
        if (place == Place::chamber) return openChamber(), true;  // its other rooms are not connected
        if (place == Place::mobile) return openMobile(), true;
        if (place == Place::lab) return openLab(), true;  // what lies behind the entry is not connected
        if (place != Place::field) return false;
        return openField(), true;
    }
    Place where() const { return place; }
    Screen* running() const { return screen.get(); }
    const BookScreen* book() const { return dynamic_cast<const BookScreen*>(screen.get()); }

private:
    static constexpr uint32_t firstForm = 0x155C;  // the battle items from number 55 on
    Place place = Place::nowhere;
    bool fromLab = false;
    std::unique_ptr<Screen> screen;
};

} // namespace app
