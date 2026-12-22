#pragma once

#include <cassert>
#include <vector>
#include "collection_probe.hpp"
#include "../game/trade_offers.hpp"

namespace trade_offers_test {
using Offers = spectrobes::TradeOffers;
using Exchange = spectrobes::TradeExchange;
using Category = Offers::Category;

struct Host {
    std::vector<int> events;
    bool taken = false;
    void sound(int id) { events.push_back(id); }
    void preview(int) {}
    void closePreview() {}
    void redraw() {}
    void question() { events.push_back(100); }
    void rebuild() { events.push_back(101); }
    void readOffer(const Offers::Packet&) {}
    void prepare(int, Offers::Packet&, int&) {}
    bool send(const Offers::Packet&) { events.push_back(102); return taken; }
    void exchange(Category, int, const Offers::Packet&) { events.push_back(103); }
    void message(int id) { events.push_back(id); }
};

inline void testTradeOffers() {
    Offers offers;
    Host host;
    std::array<spectrobes::LinkShared, 2> shared{};
    Offers::Input input;
    auto tick = [&] { offers.update(input, shared, true, Category::parts, 8, host); };
    offers.complete(true);
    Offers::Packet incoming{};
    incoming[0] = 6;
    offers.receive({incoming.data(), 63});
    tick();
    assert(offers.local && !offers.remote);
    offers.receive({incoming.data(), incoming.size()});
    tick();
    tick();
    tick();
    assert(!offers.yes && offers.phase == Offers::Phase::asking);
    input.keys = 32;
    tick();
    input.keys = 1;
    tick();
    shared[0].state = shared[1].state = Offers::accept;
    tick();
    assert(offers.timer == 180);
    for (int i = 0; i < 180; ++i) tick();
    assert(offers.result == Offers::Result::exchanged && host.events.back() == 103);
}

#ifdef REFERENCE_TEST
extern "C" __declspec(dllexport) int tradeOfferStep(int* data, const int* input, int* events) {
    Offers o;
    Host host;
    o.phase = Offers::Phase(data[0]);
    o.pen = Offers::Pen(data[1]);
    o.selected = data[2];
    o.cursorX = data[3];
    o.cursorY = data[4];
    o.scroll = data[5];
    o.tabWait = data[6];
    o.timer = data[7];
    o.yes = data[8];
    o.sending = data[9];
    o.sent = data[10];
    o.local = data[11];
    o.received = data[12];
    o.remote = data[13];
    const Offers::Input in{bool(input[0]), bool(input[1]), bool(input[2]), input[3], input[4], input[5], input[6],
                           uint16_t(input[7]), uint16_t(input[8])};
    std::array<spectrobes::LinkShared, 2> shared{};
    shared[0].state = uint16_t(input[9]);
    shared[1].state = uint16_t(input[10]);
    host.taken = input[14];
    o.update(in, shared, input[11], Category(input[12]), input[13], host);
    const int out[] = {int(o.phase), int(o.pen), o.selected, o.cursorX, o.cursorY, o.scroll, o.tabWait, o.timer,
                       o.yes, o.sending, o.sent, o.local, o.received, o.remote, o.published, int(o.result), o.delay};
    std::copy(std::begin(out), std::end(out), data);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}

extern "C" __declspec(dllexport) void tradeApply(int category, int index, int timer, collection_test::Raw* raw,
                                                Exchange::Team* team, uint8_t* fossils, const Offers::Packet* incoming,
                                                Offers::Packet* outgoing, const uint8_t* species, int length,
                                                const uint8_t* parts) {
    auto collection = collection_test::load(*raw);
    spectrobes::map::Save save;
    std::memcpy(save.fossils.data(), fossils, sizeof(save.fossils));
    Exchange::prepare(Category(category), index, collection, save, *outgoing);
    Exchange::apply(Category(category), index, *incoming, collection, *team, save,
                    {species, size_t(length)}, {parts, 54 * 138}, uint16_t(timer));
    std::memcpy(fossils, save.fossils.data(), sizeof(save.fossils));
    collection_test::keep(collection, *raw);
}
#endif
} // namespace trade_offers_test
