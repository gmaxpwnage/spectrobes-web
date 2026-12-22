// Runs the recovered scenes one after the other and draws the two screens.
#pragma once

#include <memory>

#include "../game/planet_selection.hpp"
#include "backup_screen.hpp"
#include "planet_scene.hpp"
#include "book_screen.hpp"
#include "field_save.hpp"
#include "logo_screen.hpp"
#include "map_screen.hpp"
#include "storage.hpp"
#include "title_screen.hpp"

namespace app {

class Engine {
public:
    enum class Place : int { nowhere, logos, book, title, field, backup, planets };

    Console console;
    Storage storage;

    explicit Engine(std::vector<uint8_t> dump) : console(std::move(dump)) {}

    void turnOn() {
        screen.reset();
        console.begin(6);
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
        place = Place::book;
    }

    // Returns false once the scene is over.
    bool frame(const Input& input) {
        if (!screen) return false;
        return screen->frame(input);
    }
    // After a scene is over: opens the one that follows, or returns false if that one is not connected.
    bool next() {
        if (place == Place::logos) return openTitle(), true;
        if (place == Place::title) {
            const auto [page, entry] = dynamic_cast<TitleScreen&>(*screen).choice();
            if (page || (entry != 0 && entry != 2)) return false;
            if (entry == 0) openPlanets();  // the movie before it is not connected
            else openField();
            return true;
        }
        if (place == Place::backup || place == Place::planets) return openField(), true;
        if (place != Place::field) return false;
        const auto left = dynamic_cast<MapScreen&>(*screen).left;
        if (left == map::Target::planetSelect) return openPlanets(), true;
        else if (left == map::Target::backup) return openBackup(BackupScreen::Mode::save), true;
        else if (left != map::Target::map) return false;
        return openField(), true;
    }
    // Back into the room when next() has nothing to open. The enemies stand somewhere else then, or the one that
    // the player ran into would start its battle again at once.
    bool skip() {
        if (place != Place::field) return false;
        const auto left = dynamic_cast<MapScreen&>(*screen).left;
        if (left == map::Target::battle || left == map::Target::battleVariant) {
            auto save = field_save::read(storage);
            save.transition = 0;
            field_save::write(storage, save);
        }
        return openField(), true;
    }
    Place where() const { return place; }
    Screen* running() const { return screen.get(); }
    const BookScreen* book() const { return dynamic_cast<const BookScreen*>(screen.get()); }

private:
    Place place = Place::nowhere;
    std::unique_ptr<Screen> screen;
};

} // namespace app
