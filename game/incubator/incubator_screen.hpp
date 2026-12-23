// What the scenes of the incubator share (overlay 2): the partners on the upper screen, models with up to four clips each
// on the lower one, and the fade between the scenes.
#pragma once

#include "room_pictures.hpp"
#include "../title/model_view.hpp"
#include "../graphics/model_world.hpp"
#include "../storage/partner_view.hpp"
#include "../console/screen.hpp"

namespace app {

class IncubatorScreen : public Screen {
public:
    const ScreenRegisters& registers(bool second) const override { return second ? panel->registers : lower; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }

protected:
    using Model = incubator::RoomPictures::Model;
    static constexpr int none = incubator::RoomPictures::none;
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> actor;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::array<std::vector<uint8_t>, 4> files;
        std::array<AnimationTrack, 4> tracks;
        Vector3 place{};
        int32_t size = 4096;
        int axis = 0;
        uint16_t angle = 0, roll = 0;  // `roll` around the last axis
        bool shown = true;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::array<int16_t, 129> arctangents{};
    std::optional<PartnerView> panel;
    ScreenRegisters lower;
    std::vector<Figure*> order;

    IncubatorScreen(Console& c, Storage& s, uint32_t texels, uint32_t colors) : console((c.begin(2), c)), save(s), world(c, texels, colors) {
        c.memory.copyOut(0x02073580, arctangents.data(), unsigned(sizeof arctangents)), world.angles.arctangent = arctangents.data();
        world.display.control = 0x1D, world.display.clearColor = 63u << 24;
    }

    std::vector<uint8_t> file(int number) {
        const auto from = Console::need(console.common, unsigned(number));
        if (from.data[0] == 'B') return {from.data, from.data + from.size};
        return Console::unpack(from);
    }
    void load(Figure& f, const Model& m) {
        f.actor = world.actor(file(m.model));
        if (m.texture != none) f.dress = world.textures(file(m.texture)), ModelWorld::dress(*f.actor, *f.dress);
        for (unsigned i = 0; i < 4; ++i) {
            if (m.clips[i] == none) continue;
            f.files[i] = file(m.clips[i]);
            auto& t = f.tracks[i];
            t.present = t.playing = t.loop = true, t.speed = 4096;
            t.start(ModelWorld::bind(*f.actor, f.files[i]));
        }
        order.push_back(&f);
    }
    // 020A7A5C. Children have no attack.
    std::vector<uint16_t> attackName(uint16_t species, uint8_t part) const {
        std::vector<uint16_t> text;
        if (species >= 100) text = Console::textOf(Console::need(console.localized, 0x7D0, 54 * (PartnerView::Panel::attack(species, part) - 1u), 54), 26);
        if (text.size() > 11) text.resize(11);
        text.push_back(0xFFFF);
        return text;
    }
    void remove(Figure& f) {
        order.erase(std::remove(order.begin(), order.end(), &f), order.end());
        if (f.dress) world.release(*f.dress);
        f = {};
    }
    template <class Use>
    static void ofKind(Figure& f, unsigned i, Use&& use) {
        auto& a = f.actor->animation;
        switch (f.files[i].at(1) << 8 | f.files[i].at(2)) {
            case 'C' << 8 | 'A': use(a.joints, a.jointTime); break;
            case 'M' << 8 | 'A': use(a.colors, a.colorTime); break;
            case 'T' << 8 | 'A': use(a.textures, a.textureTime); break;
            case 'T' << 8 | 'P': use(a.patterns, a.patternTime); break;
            case 'V' << 8 | 'A': use(a.visibility, a.visibilityTime); break;
        }
    }
    static void unbind(Figure& f, unsigned i) {
        ofKind(f, i, [](auto& clip, auto&) { clip = {}; });
    }
    // 02019DE8: the clip of a file with this number, or none
    static void choose(Figure& f, unsigned i, int16_t number) {
        auto& t = f.tracks[i];
        if (number < 0) unbind(f, i), t.start(1);
        else if (number) t.start(ModelWorld::bind(*f.actor, f.files[i], unsigned(number)));
    }
    // A whole Spectrobe or one of its parts, with the clips that it stands with (020A6A44 and 020AA944). `row` is 02022EAC.
    void stand(Figure& f, uint32_t row, uint8_t color) {
        const auto half = [&](uint32_t at) { return console.memory.half(at); };
        Model m{int(half(row)), int(half(row + 2 + 2 * color)), {}};
        for (unsigned i = 0; i < 4; ++i) m.clips[i] = half(row + 16 + 2 * i) ? int(half(row + 16 + 2 * i)) : none;
        load(f, m);
        for (unsigned i = 0; i < 4; ++i)
            if (f.tracks[i].present) f.tracks[i].speed = 2048, choose(f, i, int16_t(half(row + 48 + 2 * i)));
        f.axis = 1;
    }
    void advanceClips() {
        for (auto* f : order)
            for (auto& t : f->tracks) t.advance();
    }
    void drawModels(uint32_t swap) {
        world.clear(), world.clearMatrices();
        for (size_t i = order.size(); i--;) {  // a new model goes before the others
            auto& f = *order[i];
            if (!f.shown || !f.actor) continue;
            for (unsigned k = 0; k < 4; ++k)
                if (f.tracks[k].present) ofKind(f, k, [&](auto&, auto& time) { time = f.tracks[k].frame; });
            auto turned = title::Rotation::axis(world.angles, f.axis, f.angle);
            if (f.roll) turned = turned.then(title::Rotation::axis(world.angles, 2, f.roll));
            world.placeUnderCamera({f.size, f.size, f.size}, turned, {f.place.x, f.place.y, f.place.z});
            world.drawPosed(*f.actor);
        }
        world.placeOrigin();
        world.send(0x50, {swap});
    }
    // One step to brightness 0 or 31 on both screens. True once they have been there.
    bool fade(int by) {
        auto &a = lower.brightness, &b = panel->registers.brightness;
        const int end = by > 0 ? 31 : 0;
        const bool there = int(a & 31) == end && int(b & 31) == end;
        for (auto* v : {&a, &b}) *v = uint16_t((*v & 0xC000) | std::clamp((*v & 31) + by, 0, 31));
        return there;
    }
};

} // namespace app
