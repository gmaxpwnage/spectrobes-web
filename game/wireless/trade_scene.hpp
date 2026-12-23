#pragma once

#include "trade_offers.hpp"

namespace spectrobes {

// Five steps shared by the two offer programs (020E5BC0 and 020E4E58).
// The list owns its entries, while the inventory and the link belong to the
// caller. Drawing, sound, timers and wireless delivery go through Host.
struct TradeScene {
    enum class Step { setup, fadeIn, offering, leaving, cleanup, finished };
    enum class Exit { stay, menu, showExchange };
    struct Inventory {
        Collection& collection;
        TradeExchange::Team& team;
        map::Save& save;
        Bytes species, parts;
    };

    TradeList list;
    TradeOffers offers{};
    Step step = Step::setup;
    Exit exit = Exit::stay;
    std::array<int, 2> brightness{};
    std::array<int, 4> tabY{};
    int bar = 0, barY = 48;
    bool stored = false;

    explicit TradeScene(TradeList::Category category) : list(category) { offers.published = 0; }

    void rebuild(const Inventory& inventory) {
        list.fill(&inventory.collection, inventory.save.fossils, inventory.species, inventory.parts);
        list.sort(list.order);
    }

    // The local offer is a copy. Later scrolling and sorting cannot change
    // the source slot that the transfer removes.
    template<class Host>
    struct Actions {
        TradeScene& scene;
        const Inventory& inventory;
        Host& host;
        void preview(int index) { host.preview(scene.list.entries[index]); }
        void closePreview() { host.closePreview(); }
        void sound(int id) { host.sound(id); }
        void question() { host.question(); }
        void message(int id) { host.message(id); }
        void redraw() { host.redraw(); }
        void rebuild() { scene.rebuild(inventory); host.redraw(); }
        void readOffer(const TradeOffers::Packet& packet) { host.readOffer(packet); }
        bool send(const TradeOffers::Packet& packet) { return host.send(packet); }
        void prepare(int selected, TradeOffers::Packet& packet, int& source) {
            source = scene.list.entries[selected].source;
            TradeExchange::prepare(scene.list.category, source, inventory.collection, inventory.save, packet);
        }
        void exchange(TradeList::Category category, int source, const TradeOffers::Packet& incoming) {
            scene.stored = TradeExchange::apply(category, source, incoming, inventory.collection, inventory.team,
                                               inventory.save, inventory.species, inventory.parts,
                                               category == TradeList::Category::spectrobes ? host.timer() : 0);
        }
    };

    // 020BC548. The selected tab slides down over eight sprite updates.
    template<class Host>
    void tabs(int penX, Host& host) {
        if (list.category != TradeList::Category::spectrobes) return;
        for (int i = 0; i < 4; ++i) {
            if (offers.pen == TradeOffers::Pen::sort && !offers.tabWait && penX/24 == i && int(list.order) != i) {
                offers.tabWait = 8;
                list.sort(TradeList::Order(i));
                host.drawList();
                host.sound(1);
            }
            if (offers.tabWait) {
                const int target = int(list.order) == i ? 0 : -16 * 65536;
                tabY[i] += (target - tabY[i]) / offers.tabWait;
            }
        }
    }

    // 020BC2F0, 020BC178, 020BC040. The up arrow first snaps a partial
    // row to its top. Down instead advances a full row from the current pixel.
    template<class Host>
    void scroll(const TradeOffers::Input& input, Host& host) {
        using Pen = TradeOffers::Pen;
        const int end = list.scrollEnd();
        auto& y = offers.scroll;
        if (offers.pen == Pen::bar) {
            bar = std::clamp(input.y - 60, 0, 109);
            barY = bar + 48;
            y = bar * end / 110;
            host.drawList();
        } else if (offers.pen == Pen::unused || offers.pen == Pen::up || offers.pen == Pen::down) {
            barY = 48 + y * 110 / end;
            if (input.pressed && offers.pen != Pen::unused) {
                if (offers.pen == Pen::up) y = y > 0 ? (y - 1) / 48 * 48 : 0;
                else y = std::min(y + 48, end - 1);
                host.drawList();
                host.sound(1);
            }
        }
    }

    template<class Host>
    void frame(LinkRecord& link, const Inventory& inventory, const TradeOffers::Input& input,
               const std::array<LinkShared, 2>& shared, Host& host) {
        switch (step) {
        case Step::setup:
            if (link.tradePending) {
                offers.phase = TradeOffers::Phase::returned;
                offers.remote = true;
                host.listen(true);
            }
            rebuild(inventory);
            host.drawList();
            step = Step::fadeIn;
            break;
        case Step::fadeIn:
            if (!brightness[0] && !brightness[1]) step = Step::offering;
            for (auto& b : brightness) if (b > 0) --b;
            break;
        case Step::offering: {
            Actions<Host> actions{*this, inventory, host};
            offers.update(input, shared, link.hosted != 0, list.category, int(list.entries.size()), actions);
            if (offers.result != TradeOffers::Result::waiting) step = Step::leaving;
            break;
        }
        case Step::leaving:
            if (offers.result == TradeOffers::Result::menu) {
                if (offers.delay > 0) --offers.delay;
                else step = Step::cleanup;
            } else {
                if (brightness[0] == 31 && brightness[1] == 31) step = Step::cleanup;
                for (auto& b : brightness) if (b < 31) ++b;
            }
            break;
        case Step::cleanup:
            host.clearModels();
            if (offers.result == TradeOffers::Result::menu) exit = Exit::menu;
            else {
                link.tradePending = 1;
                host.listen(false);
                exit = Exit::showExchange;
            }
            step = Step::finished;
            return;
        case Step::finished:
            return;
        }
        tabs(input.x, host);
        scroll(input, host);
    }
};

} // namespace spectrobes
