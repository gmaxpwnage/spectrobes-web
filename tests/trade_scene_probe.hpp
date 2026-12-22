#pragma once

#include <cassert>
#include <cstring>
#include <vector>
#include "../game/trade_scene.hpp"

namespace trade_scene_test {
using namespace spectrobes;

struct Replay {
    Collection collection{};
    TradeExchange::Team team{};
    map::Save save{};
    LinkRecord link{};
    TradeScene scene;
    Bytes species{}, parts{};
    std::vector<int> events;
    bool taken = true;

    Replay(int category, bool hosting, bool returning) : scene(TradeList::Category(category)) {
        link.hosted = hosting;
        link.tradePending = returning;
        for (int i = 0; i < 50; ++i) {
            auto& stored = collection.stored[i];
            stored.species = uint16_t(i%22+1);
            stored.level = uint8_t(i+1);
            stored.number = uint16_t(100+i);
            collection.partCounts[i] = uint8_t(i+1);
            save.fossils[i] = {uint16_t(501+i%22), uint8_t(i+1), uint8_t(i%2)};
        }
    }
    void preview(const TradeList::Entry&) {}
    void closePreview() {}
    void redraw() {}
    void drawList() {}
    void readOffer(const TradeOffers::Packet&) {}
    void clearModels() {}
    void listen(bool on) { events.push_back(on ? 200 : 201); }
    void sound(int id) { events.push_back(id); }
    void question() { events.push_back(100); }
    void message(int id) { events.push_back(id); }
    bool send(const TradeOffers::Packet&) { events.push_back(102); return taken; }
    uint16_t timer() { return 55; }
    void tick(TradeOffers::Input input, int a, int b) {
        std::array<LinkShared, 2> shared{};
        shared[0].state = uint16_t(a);
        shared[1].state = uint16_t(b);
        events.clear();
        scene.frame(link, {collection, team, save, species, parts}, input, shared, *this);
    }
};

inline void testTradeScene() {
    Replay r(2, true, false);
    r.tick({}, 0, 0);
    r.tick({}, 0, 0);
    assert(r.scene.list.entries.size() == 50);
    TradeOffers::Input in;
    in.pressed = in.held = true;
    in.x = 12;
    in.y = 39;
    r.tick(in, 37, 37);
    assert(r.scene.offers.selected == 0);
    in = {};
    in.lastX = 129;
    in.lastY = 17;
    r.tick(in, 37, 37);
    assert(r.scene.offers.sending && r.scene.offers.outgoing[0] == 245);
    r.scene.offers.complete(true);
    TradeOffers::Packet fossil{10, 2, 99, 1};
    r.scene.offers.receive({fossil.data(), fossil.size()});
    for (int i = 0; i < 3; ++i) r.tick({}, 37, 37);
    in.keys = 32;
    r.tick(in, 37, 37);
    in.keys = 1;
    r.tick(in, 37, 37);
    r.tick({}, 39, 39);
    for (int i = 0; i < 180; ++i) r.tick({}, 39, 39);
    assert(r.scene.stored && r.save.fossils[49].id == 522 && r.save.fossils[0].id == 502);
    for (int i = 0; i < 33; ++i) r.tick({}, 37, 37);
    assert(r.scene.exit == TradeScene::Exit::showExchange && r.link.tradePending);
}

#ifdef REFERENCE_TEST
extern "C" __declspec(dllexport) Replay* tradeSceneCreate(const int* initial, const uint8_t* species, int size,
                                                          const uint8_t* parts, uint8_t* storage,
                                                          uint8_t* counts, uint8_t* fossils) {
    auto* replay = new Replay(initial[0], initial[1], initial[2]);
    replay->species = {species, size_t(size)};
    replay->parts = {parts, 138*54};
    replay->scene.brightness = {initial[3], initial[4]};
    std::memcpy(storage, replay->collection.stored.data(), sizeof(replay->collection.stored));
    std::memcpy(counts, replay->collection.partCounts.data(), 140);
    std::memcpy(fossils, replay->save.fossils.data(), sizeof(replay->save.fossils));
    return replay;
}

extern "C" __declspec(dllexport) void tradeSceneDestroy(Replay* replay) { delete replay; }

extern "C" __declspec(dllexport) int tradeSceneFrame(Replay* r, const int* inputs, const uint8_t* packet,
                                                   int* out, int* events, uint8_t* outgoing) {
    auto& s = r->scene;
    auto& o = s.offers;
    if (inputs[11] >= 0) o.complete(inputs[11]);
    if (packet) o.receive({packet, 64});
    r->taken = inputs[12];
    r->tick({bool(inputs[0]), bool(inputs[1]), bool(inputs[2]), inputs[3], inputs[4], inputs[5], inputs[6],
             uint16_t(inputs[7]), uint16_t(inputs[8])}, inputs[9], inputs[10]);
    const int values[] = {int(s.step), int(s.exit), int(o.phase), int(o.pen), int(s.list.order), o.selected,
        o.cursorX, o.cursorY, o.scroll, o.tabWait, o.timer, o.yes, o.sending, o.sent, o.local, o.received,
        o.remote, o.published, int(o.result), o.delay, s.brightness[0], s.brightness[1], s.bar,
        s.barY, r->link.tradePending, int(s.list.entries.size()), s.list.capacity(), s.list.scrollEnd()};
    std::copy(std::begin(values), std::end(values), out);
    std::copy(s.tabY.begin(), s.tabY.end(), out + 28);
    std::copy(r->events.begin(), r->events.end(), events);
    std::copy(o.outgoing.begin(), o.outgoing.end(), outgoing);
    return int(r->events.size());
}
#endif
} // namespace trade_scene_test
