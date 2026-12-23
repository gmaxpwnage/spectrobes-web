// ASUE overlay 7, nearby games. 020C78A0 sets up the pictures and sends
// the list itself to 020C808C. LinkScrollPictures steps sprites 3 through 5.
#pragma once

#include "duel_setup_pictures.hpp"
#include "link_scroll_pictures.hpp"
#include "host_list.hpp"
#include "link_record.hpp"

namespace spectrobes {

struct HostListPictures {
    using Layout = TradeMenuPictures;
    using Picture = Layout::Picture;
    static constexpr std::array<Layout::File, 6> files{{
        {0x708, false, 0}, {0x6F8, true, 5}, {0x72C, false, 15},
        {0x729, false, 16}, {0x707, false, 3}, {0x6F7, true, 13}
    }};
    static constexpr auto texts(int choice) {
        auto panels = Layout::texts;
        panels[0].source = choice == 2 ? 0x47C : 0x45C;
        for (auto& t : panels) t.offset += 0xE3C;
        return panels;
    }

    enum Kind { strength, back, create, bar, up, down, cursor };

    // 020C7E28. The small rooms never scroll. A tournament puts the
    // host's special background first and numbers the other fifteen.
    template<class Host>
    static void room(int choice, int scroll, uint16_t present, const LinkPlayer* players, Host& host) {
        const int first = choice == 2 ? scroll / 32 : 0;
        int slot = (first % 8 * 4) % 6;
        for (int i = 0; i < 6; ++i, slot = (slot + 1) % 6) {
            const int row = first + i, y = row % 8 * 4;
            host.clear(16, y, 256);
            uint32_t background = 0x020E7864;
            if (row < (choice == 2 ? 16 : 2)) {
                if (present & (1u << row))
                    host.name(16, 10, y + 2, 672 + 30 * slot, players[row].name.data(), 960 * slot);
                if (choice != 2) background = 0x020E7964 + row * 256;
                else background = row ? 0x020E7864 + row * 256 : 0x020E8864;
            } else if (choice == 2 && row == 16) {
                // The loop checks its local index, so the bottom viewport
                // reads the word after the 16-entry table at 020E6144.
                background = 0x020E9688;
            }
            host.copy(17, y, background, 256);
        }
    }

    // 020C808C. Six text buffers rotate independently of the eight map
    // rows. The initial buffer index comes from the first tile's y.
    template<class Host>
    static void draw(int choice, int scroll, uint16_t present, const Beacon* stations, int limit, Host& host) {
        const int first = scroll / 32;
        int slot = (first % 8 * 4) % 6;
        for (int i = 0; i < 6; ++i, slot = (slot + 1) % 6) {
            const int row = first + i, y = row % 8 * 4;
            host.clear(16, y, 256);
            if (row < 16 && (present & (1u << row))) {
                const auto& bytes = stations[row].bytes;
                const int players = bytes[82] | (bytes[83] << 8);
                const int tile = 672 + 30 * slot;
                host.name(16, 7, y + 2, tile, bytes.data() + 84, 960 * slot);
                host.digit(16, 27, y + 2, 0x2180 + limit % 10);
                host.digit(16, 26, y + 2, 0x2180 + limit / 10 % 10);
                host.digit(16, 24, y + 2, 0x2180 + players % 10);
                host.digit(16, 23, y + 2, 0x2180 + players / 10 % 10);
            }
            // Even the trailing empty row at scroll 352 keeps the selected background.
            host.copy(17, y, 0x020E7564 + choice * 256, 256);
        }
    }
    template<class Place>
    static void place(int choice, int barAt, Place add) {
        constexpr uint32_t cursors[] = {0x020E5668, 0x020E5728, 0x020E5710};
        add(DuelSetupPictures::pictures[DuelSetupPictures::strength]);
        add(Layout::pictures[Layout::hostMark]);
        add(Picture{false, 24, 6, 0x020E5704, 0x020C8A80});
        LinkScrollPictures scroll(false);
        const int y[] = {barAt + 56, 48, 182};
        for (int i = 0; i < 3; ++i)
            add(Picture{false, 246, y[i], scroll.items[i].active, scroll.items[i].update});
        add(Picture{false, 0, 0, cursors[choice], 0x020C84D4});
    }

    template<class Word>
    static void update(sprites::Sprite& s, Kind kind, bool open, int result, int row, int scroll, int signal, Word word) {
        if (kind == strength || kind == back) {
            auto which = kind == strength ? DuelSetupPictures::strength : DuelSetupPictures::hostMark;
            return DuelSetupPictures::update(s, which, open, result, signal, word);
        }
        if (!wireless::stays(s, open)) return;
        if (kind == create && result == 1) list_screen::show(s, 0x020E5698, word);
        if (kind == cursor) {
            if (row < 0) wireless::hide(s);
            else list_screen::move(s, 21, 51 + 32 * row - scroll);
        }
    }
};

} // namespace spectrobes
