#pragma once

#include "trade_exchange.hpp"
#include "link_record.hpp"

namespace spectrobes {

// Trade offer selection, ASUE overlay 7. The same main step (020B4854)
// runs on the host and guest. The caller drives the sprite callbacks after it.
struct TradeOffers {
    using Category = TradeList::Category;
    enum class Phase { browse, opening, asking, accepted, declined, exchanging, returned, resuming };
    enum class Pen { free, unused, bar, up, down, sort, entry };
    enum Command : uint16_t { idle = 37, back, accept, decline, resume };
    enum class Result : int { waiting = -1, menu, exchanged };
    struct Input {
        bool pressed = false, held = false, released = false;
        int x = 0, y = 0, lastX = 0, lastY = 0;
        uint16_t keys = 0, down = 0;
    };
    using Packet = TradeExchange::Packet;
    Phase phase = Phase::browse;
    Pen pen = Pen::free;
    Result result = Result::waiting;
    int delay = 0, timer = 0, scroll = 0, selected = -1, cursorX = 0, cursorY = 0, tabWait = 0;
    bool yes = false, sending = false, sent = false, received = false, local = false, remote = false;
    uint16_t published = idle;
    Packet outgoing{}, incoming{};
    int source = -1;

    // 020CA0F0 and 020CA148. Delivery changes the flags on the next update.
    void receive(Bytes packet) {
        if (!packet.data || packet.size != incoming.size()) return;
        std::copy_n(packet.data, incoming.size(), incoming.begin());
        received = true;
    }
    void complete(bool success) {
        if (success) sent = true;
        sending = false;
    }

    // 020B94F4. Pick a cell on the five-column grid. The end columns shift
    // the preview inward. A row partly offscreen scrolls into view.
    template<class Host>
    void press(const Input& in, Category category, int count, Host& host) {
        if (local && remote) {
            phase = Phase::opening;
            return;
        }
        if (in.keys & 2) {
            published = back;
            return;
        }
        if (!in.pressed) return;
        const int x = in.x, y = in.y;
        if (x >= 240 && x < 256 && y >= 35 && y < 192) {
            pen = y < 48 ? Pen::up : y < 182 ? Pen::bar : Pen::down;
        } else if (x < 96 && y < 32) {
            if (category == Category::spectrobes) pen = Pen::sort;
        } else if (x >= 192 && x < 256 && y < 20) {
            published = back;
        } else if (x < 240 && y >= 38 && y < 192) {
            const int row = (y + scroll - 38) / 48, column = x / 48;
            const int index = row * 5 + column;
            if (index < 0 || index >= count) return;
            selected = index;
            pen = Pen::entry;
            scroll = std::clamp(scroll, row * 48 - 106, row * 48);
            cursorX = std::clamp(column * 48 + 24, 40, 200);
            cursorY = std::clamp(row * 48 - scroll + 70, 70, 160);
            host.preview(index);
            host.sound(1);
        }
    }

    // 020B8624. Release within the circle at (129,17) to make an offer.
    // L and R keep the preview open even after the pen is lifted.
    template<class Host>
    void release(const Input& in, Host& host) {
        if (!(local && remote)) {
            if (in.held || (in.down & 0x300)) return;
            const int dx = 129 - in.lastX, dy = 17 - in.lastY;
            if (dx*dx + dy*dy < 169 && !sending) {
                host.prepare(selected, outgoing, source);
                host.sound(2);
                sending = host.send(outgoing);
            }
        }
        selected = -1;
        pen = Pen::free;
        host.closePreview();
    }

    // 020B8414. Touch a choice to move to it, touch it again to confirm.
    template<class Host>
    void confirm(const Input& in, Host& host) {
        bool confirmNow = false;
        if (in.pressed) {
            if (in.y < 172 || in.y >= 184) return;
            if (in.x >= 48 && in.x < 96) confirmNow = yes;
            else if (in.x >= 160 && in.x < 208) confirmNow = !yes;
            else return;
        } else {
            if (in.keys == 1) confirmNow = true;
            else if (!((in.keys == 32 && !yes) || (in.keys == 16 && yes))) return;
        }
        if (confirmNow) {
            phase = yes ? Phase::accepted : Phase::declined;
            host.sound(yes ? 2 : 3);
        } else {
            yes = !yes;
            host.sound(1);
        }
    }

    // 020B80B4. A refusal withdraws only the refusing player's offer.
    template<class Host>
    void decide(const std::array<LinkShared, 2>& shared, bool hosting, Host& host) {
        published = phase == Phase::accepted ? accept : decline;
        for (auto word : shared)
            if (word.state != accept && word.state != decline) return;
        if (shared[0].state == accept && shared[1].state == accept) {
            phase = Phase::exchanging;
            timer = 180;
            host.message(0x476);
        } else {
            if (phase == Phase::declined) local = false;
            if (shared[hosting ? 1 : 0].state == decline) remote = false;
            phase = Phase::browse;
            host.redraw();
        }
    }

    template<class Host>
    void update(const Input& in, const std::array<LinkShared, 2>& shared, bool hosting, Category category,
                int count, Host& host) {
        if (result != Result::waiting) return;
        published = idle;
        switch (phase) {
        case Phase::browse:
            if (pen == Pen::free) press(in, category, count, host);
            else if (pen == Pen::entry) release(in, host);
            else if (in.released) pen = Pen::free;
            break;
        case Phase::opening:
            yes = false;
            phase = Phase::asking;
            host.question();
            host.sound(2);
            break;
        case Phase::asking:
            confirm(in, host);
            break;
        case Phase::accepted:
        case Phase::declined:
            decide(shared, hosting, host);
            break;
        case Phase::exchanging:
            if (--timer == 0) {
                host.exchange(category, source, incoming);
                result = Result::exchanged;
            }
            break;
        case Phase::returned:
            if (in.pressed || (in.keys & 1)) {
                host.message(0x45E);
                phase = Phase::resuming;
            }
            break;
        case Phase::resuming:
            if (shared[0].state == resume && shared[1].state == resume) {
                local = remote = false;
                phase = Phase::browse;
                host.rebuild();
                host.sound(2);
            } else published = resume;
            break;
        }
        const bool refresh = sent || received;
        if (sent) local = true;
        if (received) {
            remote = true;
            host.readOffer(incoming);
        }
        sent = received = false;
        if (refresh && pen != Pen::entry) host.redraw();
        if (tabWait > 0) --tabWait;
        if ((shared[0].state == back || shared[1].state == back) &&
            (shared[0].state == back || shared[0].state == idle) &&
            (shared[1].state == back || shared[1].state == idle)) {
            delay = 40;
            result = Result::menu;
            host.sound(2);
        }
    }
};

} // namespace spectrobes
