#pragma once

#include "trade_menu_probe.hpp"
#include "trade_scene_probe.hpp"
#include "../game/save/backup_scene.hpp"

namespace trade_scene_test {

// Deliver the previous frame's state to both players. Each packet and
// completion crosses the simulated link once, independently of shared state.
inline void testTradePair() {
    Replay host(2, true, false), guest(2, false, false);
    TradeMenu first(true), second(false);
    trade_menu_test::Host radio;
    radio.state = 5;
    radio.mask = 3;
    auto backup = [](BackupScene::Mode mode, int latency) {
        BackupScene screen;
        uint16_t value = 123;
        int resumed = 0;
        auto service = [&](BackupScene::Event event, int) {
            if (event == BackupScene::Event::resume) ++resumed;
            if (event == BackupScene::Event::pollSave || event == BackupScene::Event::pollLoad)
                return int(latency-- == 0);
            return 0;
        };
        screen.begin(mode, value, service);
        for (int frame = 0; !resumed && frame < 120; ++frame)
            screen.frame(false, true, value, service);
        assert(resumed == 1 && screen.result == 1);
    };
    for (int delay : {0, 7}) backup(BackupScene::Mode::wirelessLoad, delay);
    for (int frame = 0; frame < 60; ++frame) {
        std::array<LinkShared, 16> shared{first.own, second.own};
        first.frame(host.link, {false, frame == 8, 120, 160}, shared, radio);
        second.frame(guest.link, {}, shared, radio);
    }
    assert(first.exit == TradeMenu::Exit::selectOffer && second.exit == first.exit);
    assert(host.link.tradeCategory == 2 && guest.link.tradeCategory == 2);
    using Input = TradeOffers::Input;
    using Phase = TradeOffers::Phase;
    auto& a = host.scene.offers;
    auto& b = guest.scene.offers;
    auto frame = [&](Input left = {}, Input right = {}) {
        const auto h = a.published, g = b.published;
        host.tick(left, h, g);
        guest.tick(right, h, g);
    };
    auto deliver = [](TradeOffers& from, TradeOffers& to) {
        assert(from.sending);
        to.receive({from.outgoing.data(), from.outgoing.size()});
        from.complete(true);
    };
    Input press{}, drop{}, yes{}, confirm{}, back{};
    press.pressed = press.held = true;
    press.x = 20;
    press.y = 45;
    drop.lastX = 129;
    drop.lastY = 17;
    yes.keys = 32;
    confirm.keys = 1;
    back.keys = 2;
    frame();
    frame();
    Input other = press;
    other.x += 48;
    frame(press, other);
    frame(drop, drop);
    deliver(a, b);
    frame();
    deliver(b, a);
    for (int i = 0; i < 3; ++i) frame();
    assert(a.phase == Phase::asking && b.phase == Phase::asking);
    frame(yes);
    frame(confirm, confirm);
    frame();
    frame();
    assert(a.local && !a.remote && !b.local && b.remote);
    assert(host.save.fossils[0].id == 501 && guest.save.fossils[1].id == 502);

    // Only the guest needs to send a new offer.
    other.x += 48;
    frame({}, other);
    frame({}, drop);
    deliver(b, a);
    for (int i = 0; i < 3; ++i) frame();
    frame(yes, yes);
    frame(confirm, confirm);
    frame();
    frame();
    assert(a.timer == 180 && b.timer == 180);
    for (int i = 0; i < 179; ++i) frame();
    assert(!host.scene.stored && !guest.scene.stored);
    frame();
    assert(host.scene.stored && guest.scene.stored);
    assert(host.save.fossils[49].id == 503 && guest.save.fossils[49].id == 501);
    assert(host.save.fossils[0].id == 502 && guest.save.fossils[2].id == 504);
    for (int i = 0; i < 33; ++i) frame();
    for (auto* player : {&host, &guest}) {
        assert(player->scene.exit == TradeScene::Exit::showExchange && player->link.tradePending);
        backup(BackupScene::Mode::wirelessSave, player == &host ? 4 : 11);
        player->scene = TradeScene(TradeList::Category(player->link.tradeCategory));
    }
    frame();
    frame();
    assert(a.phase == Phase::returned && b.phase == Phase::returned);
    frame(confirm);
    frame();
    frame({}, confirm);
    frame();
    frame();
    assert(a.phase == Phase::browse && b.phase == Phase::browse);
    assert(host.scene.list.entries.back().species == 503 && guest.scene.list.entries.back().species == 501);
    frame({}, back);
    for (int i = 0; i < 44; ++i) frame();
    assert(host.scene.exit == TradeScene::Exit::menu && guest.scene.exit == host.scene.exit);
}

} // namespace trade_scene_test
