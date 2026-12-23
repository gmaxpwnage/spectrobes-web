#pragma once

#include "link_record.hpp"
#include "wireless_menu_models.hpp"

namespace spectrobes {

// ASUE overlay 7, 020E508C (host) and 020E50A4 (guest). The library provides
// a snapshot of the shared words once per frame. On the host the command in
// that snapshot can lag behind the pen selection.
struct TradeMenu {
    enum class Step { setup, fadeIn, prepare, linking, choosing, leaving, cleanup, finished };
    enum class Exit { stay, menu, selectOffer, timeout };
    enum class Request { reset, prepare, retry, stopSending, disconnect, cancel, callbacks, listen };
    enum Command : uint16_t { ready = 31, idle, first, second, third, quit };
    struct Input {
        bool back = false, pressed = false;
        int x = 0, y = 0;
    };
    using ModelPair = WirelessMenuModels::Pair;
    static constexpr auto models = WirelessMenuModels::trade;
    static constexpr int linkWait = 1800, wait = 40;

    bool hosting;
    Step step = Step::setup;
    Exit exit = Exit::stay;
    LinkShared own{};
    std::array<int, 2> brightness{};
    int result = -1, delay = 0, timeout = 0;

    explicit TradeMenu(bool hosting) : hosting(hosting) {}

    // 020BDEE4 and 020BD7D8. The two stations exchange 31 before the menu.
    template<class Host>
    void link(LinkRecord& record, const std::array<LinkShared, 16>& shared, Host& host) {
        if (expired(record, host)) return;
        const int state = host.linkState();
        if (hosting && state == 1) {
            host.request(Request::prepare);
        } else if ((hosting && state == 7) || (!hosting && state == 1)) {
            if (hosting) record.kind = 9;
            host.describe(hosting, 9);
            host.configure(1, {4, 64, 2, 64, 2});
            host.request(Request::reset);
            if (hosting) host.request(Request::callbacks);
            host.request(Request::listen);
            if (hosting) host.start();
            else host.join(record.partnerAddress);
        } else if (!hosting && state == 8) {
            host.request(Request::retry);
        } else if (state == 5) {
            if (shared[0].state == ready && shared[1].state == ready) {
                host.message(hosting ? 0x471 : 0x472);
                step = Step::choosing;
            } else {
                own.state = ready;
            }
        }
    }

    // 020BDDC4 and 020BD7A8 with the common command handler at 020BE324.
    template<class Host>
    void choose(LinkRecord& record, const Input& input, const std::array<LinkShared, 16>& shared, Host& host) {
        if (hosting) {
            own.linked = host.linked();
            if (input.back || (input.pressed && input.x >= 208 && input.x < 256 && input.y < 24)) {
                own.state = quit;
            } else if (input.pressed && input.x >= 112 && input.x < 240) {
                for (int i = 0; i < 3; ++i) {
                    int top = 40 + 56 * i;
                    if (input.y >= top && input.y < top + 32) own.state = uint16_t(first + i);
                }
            }
        } else {
            own.state = idle;
        }
        const auto command = shared[0].state;
        if (command < first || command > quit || !guestsShow(shared, idle)) return;
        delay = wait;
        if (command == quit) {
            host.freeTradeData();
            host.request(Request::stopSending);
            timeout = linkWait;
            result = 0;
            host.sound(3);
        } else {
            record.tradeCategory = command - first;
            result = 1;
            host.sound(2);
        }
        step = Step::leaving;
    }

    template<class Host>
    bool expired(LinkRecord& record, Host& host) {
        if (timeout > 0) {
            --timeout;
            return false;
        }
        host.request(Request::reset);
        record.linkOpen = 0;
        exit = Exit::timeout;
        step = Step::finished;
        return true;
    }

    // 020BDC5C and 020BD64C. A clean shutdown can finish on the frame the
    // delay hits zero. A selection switches programs on the following frame.
    template<class Host>
    void leave(LinkRecord& record, Host& host) {
        if (result == 1) {
            if (delay > 0) {
                --delay;
                return;
            }
            record.tradePending = 0;
            exit = Exit::selectOffer;
            step = Step::cleanup;
            return;
        }
        if (delay > 0) --delay;
        if (expired(record, host)) return;
        switch (host.linkState()) {
        case 0:
            if (delay == 0) {
                exit = Exit::menu;
                step = Step::cleanup;
            }
            break;
        case 1:
            host.request(Request::disconnect);
            record.wirelessOn = 0;
            break;
        case 5:
            if (!hosting || host.linked() == 1) host.request(Request::cancel);
            break;
        }
    }

    template<class Host>
    void frame(LinkRecord& record, const Input& input, const std::array<LinkShared, 16>& shared, Host& host) {
        switch (step) {
        case Step::setup: // 020BE0F8 and 020BD9C4
            result = -1;
            host.message(0x45E);
            for (int i = 0; i < 3; ++i) host.loadPair(i, models[i]);
            step = Step::fadeIn;
            break;
        case Step::fadeIn:
            if (!brightness[0] && !brightness[1]) step = Step::prepare;
            for (int& level : brightness) if (level) --level;
            break;
        case Step::prepare:
            timeout = linkWait;
            step = Step::linking;
            break;
        case Step::linking:
            link(record, shared, host);
            break;
        case Step::choosing:
            choose(record, input, shared, host);
            break;
        case Step::leaving:
            leave(record, host);
            break;
        case Step::cleanup: // 020BDBC0 runs before the new program starts.
            for (int i = 0; i < 3; ++i) host.releasePair(i);
            step = Step::finished;
            break;
        case Step::finished:
            break;
        }
    }
};

} // namespace spectrobes
