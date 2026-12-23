#pragma once

#include "../items/equipment_model.hpp"
#include "tournament_intermission.hpp"

namespace spectrobes {

// ASUE overlay 7. The organiser selects up to three guests for the podium
// (020E56F8). Each guest (020E4FE4) receives the same three slot numbers.
struct TournamentStandings {
    using Role = TournamentIntermission::Role;
    using Request = TournamentIntermission::Request;
    using Drag = LinkScroll::Drag;
    enum class Step { setup, selecting, closing, announce, showing, prompt, fading, leaving, finished };
    enum class Exit { stay, results, linkTimeout };
    struct Input {
        bool pressed = false, held = false;
        int x = 0, y = 0, lastX = 0, lastY = 0;
        uint16_t keys = 0;
    };

    static constexpr uint16_t idle = 71, publish = 0x1000;
    Role role;
    LinkScroll scrolling{119, 101, 72};
    int drawn = 0, picked = 0, index = 0, timeout = 0, timer = 0;
    Drag drag = Drag::none;
    LinkShared own{};
    std::array<int, 3> places{};
    uint16_t chosen = 0;
    std::array<int, 2> brightness{};
    Step step = Step::setup;
    Exit exit = Exit::stay;

    explicit TournamentStandings(Role role) : role(role) {}

    // 020AA150. Tapping an unavailable player is silent. Picking a player
    // already on the podium sounds a refusal.
    template<class Host>
    void press(const LinkRecord& record, int x, int y, Host& host) {
        if (role == Role::organiser && x >= 184 && x < 248 && y >= 2 && y < 34) {
            if (chosen) {
                own.state = uint16_t(publish | places[0] | places[1] << 4 | places[2] << 8);
                host.sound(2);
            }
        } else if (role == Role::organiser && x >= 8 && x < 72 && y >= 2 && y < 34) {
            places.fill(0);
            chosen = 0;
            host.clearButton();
            redraw(record, host);
        } else if (role == Role::organiser && x < 240 && y >= 59 && y < 195) {
            const int row = (y - 59 + scrolling.position) / 32;
            index = x / 120 + 2 * row;
            const int entrant = record.guestOrder[index];
            if (entrant < 0) return;
            const int slot = record.entrants[entrant].slot;
            if (!(record.startMembers >> slot & 1)) return;
            if (chosen >> slot & 1) {
                host.sound(3);
                return;
            }
            picked = slot;
            drag = Drag::row;
            const int below = row * 32 - scrolling.position;
            if (below < 0) scrolling.position += below;
            else if (below > 160) scrolling.position += below - 160;
            host.sound(1);
        } else if (x >= 240 && x < 256) {
            if (y >= 64 && y < 182) drag = Drag::bar;
            else if (y >= 56 && y < 64) drag = Drag::up;
            else if (y >= 182 && y < 190) drag = Drag::down;
        }
    }

    // 020A9E94. The release uses the last sample while the pen was down.
    template<class Host>
    void drop(const LinkRecord& record, int x, int y, Host& host) {
        drag = Drag::none;
        if (y < 8 || y >= 32) return;
        for (int i = 0; i < 3; ++i) {
            const int left = 80 + i * 36;
            if (x < left || x >= left + 24) continue;
            if (places[i]) {
                host.sound(3);
            } else {
                places[i] = picked;
                chosen |= uint16_t(1u << picked);
                redraw(record, host);
                host.sound(2);
            }
            break;
        }
    }

    template<class Host>
    void redraw(const LinkRecord& record, Host& host) {
        host.drawPlaces(8, places);
        host.drawList(scrolling.position, record.startMembers, chosen);
    }

    // 020A9068, 020A8A64 and 020A989C. Wait for the shared command, including
    // on the organiser, since the local word can be ahead of the other stations.
    template<class Host>
    void select(const LinkRecord& record, const std::array<LinkShared, 16>& shared, const Input& input, Host& host) {
        if (role == Role::organiser) own.linked = host.linked();
        else own.state = idle;
        if (drag == Drag::none) {
            if (input.pressed) press(record, input.x, input.y, host);
        } else if (!input.held) {
            if (drag == Drag::row) drop(record, input.lastX, input.lastY, host);
            else drag = Drag::none;
        }
        if (scrolling.position / 32 != drawn / 32) {
            drawn = scrolling.position;
            host.drawList(drawn, record.startMembers, chosen);
        }
        const auto command = shared[0].state;
        if ((command & 0xF000) == publish && guestsShow(shared, idle)) {
            for (int i = 0; i < 3; ++i) places[i] = command >> (4*i) & 15;
            host.request(Request::stopSending);
            timeout = 1800;
            step = Step::closing;
        }
        host.scrollLayers(scrolling.position - 59);
    }

    // 020A8F98 and 020A89A0. A clean disconnect goes to the announcement.
    template<class Host>
    void close(LinkRecord& record, Host& host) {
        if (timeout <= 0) {
            host.request(Request::reset);
            record.linkOpen = 0;
            exit = Exit::linkTimeout;
            step = Step::finished;
            return;
        }
        --timeout;
        switch (host.linkState()) {
        case 0: step = Step::announce; break;
        case 1:
            host.request(Request::disconnect);
            record.wirelessOn = 0;
            break;
        case 5:
            if (role == Role::spectator || host.linked() == 1) host.request(Request::cancel);
            break;
        }
    }

    template<class Host>
    void frame(LinkRecord& record, const std::array<LinkShared, 16>& shared, const Input& input, Host& host) {
        const bool organiser = role == Role::organiser;
        switch (step) {
        case Step::setup: // 020A9184 or 020A8C08 with 020A9924
            record.reported = 0;
            places.fill(0);
            chosen = picked = index = 0;
            host.message(organiser ? 0x494 : 0x498);
            if (organiser) host.drawPlaces(8, places);
            rankGuests(record);
            host.drawList(scrolling.position, record.startMembers, chosen);
            step = Step::selecting;
            break;
        case Step::selecting:
            select(record, shared, input, host);
            break;
        case Step::closing:
            close(record, host);
            break;
        case Step::announce: // 020A8F00 or 020A7F00
            timer = organiser ? 300 : 480;
            host.message(0x499);
            if (!organiser) {
                host.scrollLayers(0);
                host.drawPlaces(9, places);
                const bool placed = std::find(places.begin(), places.end(), record.ownNumber) != places.end();
                host.music(placed ? 51 : 46);
                if (placed) {
                    // Worn armor first, then the guard (save+0x1577 and +0x1574).
                    for (int i = 0; i < 2; ++i)
                        host.model(i, EquipmentModel::fromItem(host.wornItem(i)), 8192, -20 * 4096);
                }
            }
            step = Step::showing;
            break;
        case Step::showing:
            if (--timer == 0) {
                host.message(0x49A);
                step = Step::prompt;
            }
            break;
        case Step::prompt:
            if (input.keys & 1) step = Step::fading;
            break;
        case Step::fading:
            if (brightness[0] == 31 && brightness[1] == 31) step = Step::leaving;
            for (int& level : brightness) if (level < 31) ++level;
            break;
        case Step::leaving: // 020A8DE4 or 020A7DAC
            if (!organiser) {
                host.releaseModel(0);
                host.releaseModel(1);
            }
            exit = Exit::results;
            step = Step::finished;
            break;
        case Step::finished:
            return;
        }
        if (step < Step::showing) scrolling.update(drag, input.pressed, input.y, host);
    }
};

} // namespace spectrobes
