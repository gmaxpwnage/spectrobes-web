#pragma once

#include <array>
#include <cstdint>
#include <vector>
#include <string>

#include "../core/resources.hpp"

// What `Seq_WiFi` (ASUE, ARM9 overlay 11) sends to the publisher's web site
// over Nintendo's connection: a code made from the console's address, and a
// binary body with the player's money, rank, best courses, items and party.
// Nintendo's library does the rest of the scene. 020A60A0 fills the header
// and passes both codes and the body as form fields.
namespace spectrobes {

struct WebUpload {
    using Address = std::array<uint8_t, 6>; // 02041AB4, the console's wireless address.

    // 020F4C98: 32 letters and digits without I, O, U and V.
    static constexpr char letters[] = "0123456789ABCDEFGHJKLMNPQRSTWXYZ";

    // 020A72E0. Mostly five bits per letter, from the top. The first letter
    // takes only bits 5 and 6 of byte 0, and the fourth only bits 0 and 1 of
    // byte 1 with the top two of byte 2, so bit 7 of byte 0 and bit 2 of byte 1
    // never show.
    static std::array<char, 10> consoleCode(const Address& a) {
        const unsigned values[10] = {
            unsigned(a[0] & 0x70) >> 5,
            unsigned(a[0] & 0x1F),
            unsigned(a[1]) >> 3,
            unsigned(a[1] & 3) << 2 | unsigned(a[2]) >> 6,
            unsigned(a[2] & 0x3F) >> 1,
            unsigned(a[2] & 1) << 4 | unsigned(a[3]) >> 4,
            unsigned(a[3] & 0xF) << 1 | unsigned(a[4]) >> 7,
            unsigned(a[4] & 0x7C) >> 2,
            unsigned(a[4] & 3) << 3 | unsigned(a[5]) >> 5,
            unsigned(a[5] & 0x1F),
        };
        std::array<char, 10> code{};
        for (unsigned i = 0; i < code.size(); ++i) code[i] = letters[values[i]];
        return code;
    }

    // 020A75DC. Thirteen places on in the 32 letters; any other character stays.
    static char shift(char c) {
        for (unsigned i = 0; i < 32; ++i)
            if (letters[i] == c) return letters[(i + 13) % 32];
        return c;
    }

    // 020A7440. "0SPEC" shifted, which gives "D74TR", then the console code.
    static std::array<char, 15> webCode(const Address& address) {
        std::array<char, 15> code{};
        const char prefix[] = "0SPEC";
        for (unsigned i = 0; i < 5; ++i) code[i] = shift(prefix[i]);
        const auto console = consoleCode(address);
        for (unsigned i = 0; i < console.size(); ++i) code[5 + i] = console[i];
        return code;
    }

    // 020238C8. The number of a custom part over all forms, from 1: three for
    // each adult and evolved form, in order of the family. The three families
    // with a single form, from species 223, follow at 133. Species 0 gives -8.
    static uint16_t partNumber(uint16_t species, unsigned part) {
        if (species < 223) {
            const int family = species % 100, form = species / 100;
            return uint16_t(int(part) + (family - 1) * 6 + (form - 1) * 3 + 1);
        }
        return uint16_t((species - 223) * 3 + 133 + part);
    }

    // 02013A68. One more than the excavation level for the experience at
    // save+0x10EE, but 0 at the highest value, 65535.
    static uint16_t rank(uint16_t experience) {
        constexpr uint16_t levels[6] = {1500, 5000, 12000, 30000, 50000, 65535};
        for (unsigned i = 0; i < 6; ++i)
            if (experience < levels[i]) return uint16_t(i + 1);
        return 0;
    }

    struct Item {
        uint16_t code = 0;
        bool equipped = false;
    };

    // 020A6614, counted first by 020A67B4. Battle items 47 to 78 that the
    // player holds, except the two kinds at save+0x1578 and +0x1579; then the
    // equipment of the set at save+0x154C, numbers 1 to 64, except what is worn
    // at save+0x1574 to +0x1577; then the six worn places that are not empty.
    // Battle items 79 to 81 are never sent.
    static std::vector<Item> items(Bytes save) {
        std::vector<Item> list;
        const auto worn = [&](unsigned first, unsigned count, unsigned code) {
            for (unsigned i = 0; i < count; ++i) {
                const uint8_t place = save.data[0x1574 + first + i];
                if (place && place == code) return true;
            }
            return false;
        };
        for (unsigned i = 0; i < 32; ++i) {
            const unsigned code = (i + 47) & 0xFF;
            if (save.data[0x1554 + i] && !worn(4, 2, code)) list.push_back({uint16_t(code), false});
        }
        for (unsigned i = 0; i < 64; ++i) {
            const bool owned = save.word(0x154C + 4 * (i / 32)) >> (i % 32) & 1;
            const unsigned code = (i + 1) & 0xFF;
            if (owned && !worn(0, 4, code)) list.push_back({uint16_t(code), false});
        }
        for (unsigned i = 0; i < 6; ++i)
            if (const uint8_t code = save.data[0x1574 + i]) list.push_back({code, true});
        return list;
    }

    // 020A6A18, called when the site answers. A library error wins. Otherwise
    // the first character of the reply's field bvg_status_code decides: 2 is
    // success, 5 and 6 give the errors 500 and 600, and anything else, a
    // missing reply too, gives 400. 020A5FE4 then shows the error and its code.
    struct Reply {
        enum Kind : uint8_t { success = 1, failed = 2, refused = 3 } kind = success;
        int error = 0;     // failed: the library's error, 020F8090
        uint16_t code = 0; // refused: 020F8060
    };
    static Reply reply(int error, const char* status) {
        const char first = status ? status[0] : '4';
        if (error) return {Reply::failed, error, 0};
        switch (first) {
        case '2': return {Reply::success, 0, 0};
        case '5': return {Reply::refused, 0, 500};
        case '6': return {Reply::refused, 0, 600};
        default: return {Reply::refused, 0, 400};
        }
    }

    static constexpr unsigned partySize = 7, spectrobeBytes = 30, headerBytes = 66, courses = 7;

    // 020A6514. The seven places of the party at save+0x1124, empty ones too:
    // species, the first seven letters of the name, colour, part number, level,
    // attack, defense, health and the place. The place of the child has no part.
    static std::array<uint8_t, spectrobeBytes> spectrobe(Bytes save, unsigned place) {
        const Bytes record = save.slice(0x1124 + 64 * place, 64);
        std::array<uint8_t, spectrobeBytes> out{};
        auto put = [&](unsigned at, uint16_t value) {
            out[at] = uint8_t(value);
            out[at + 1] = uint8_t(value >> 8);
        };
        const uint16_t species = record.half(0);
        put(0, species);
        for (unsigned i = 0; i < 7; ++i) put(2 + 2 * i, record.half(32 + 2 * i));
        put(16, record.data[16]);
        put(18, place ? uint16_t(partNumber(species, record.data[18] >> 1 & 3) & 0xFF) : 0);
        put(20, record.data[17]);
        put(22, record.half(8));
        put(24, record.half(12));
        put(26, record.half(4));
        put(28, uint16_t(place));
        return out;
    }

    // 020A7634, with the header from 020A6190: money, rank, the numbers of
    // items and Spectrobes, and for each course its best layers (a byte at
    // save+0x1B7D, sent as four bytes) and best score (save+0x1B84). The
    // game allocates two bytes more than it fills and sends.
    static std::vector<uint8_t> body(Bytes save) {
        const auto list = items(save);
        std::vector<uint8_t> out;
        auto put = [&](uint32_t value, unsigned size) {
            for (unsigned i = 0; i < size; ++i) out.push_back(uint8_t(value >> 8 * i));
        };
        put(save.word(0x12E4), 4);
        put(rank(save.half(0x10EE)), 2);
        put(uint32_t(list.size()), 2);
        put(partySize, 2);
        for (unsigned i = 0; i < courses; ++i) {
            put(save.data[0x1B7D + i], 4);
            put(save.word(0x1B84 + 4 * i), 4);
        }
        for (const auto& item : list) {
            put(item.code, 2);
            put(item.equipped, 2);
        }
        for (unsigned place = 0; place < partySize; ++place)
            for (uint8_t byte : spectrobe(save, place)) out.push_back(byte);
        return out;
    }

    // 020A60A0. Offline representation of the ordered form. The console
    // code goes into player_id. Both console_id and content_id are "0".
    template<class Form>
    static void fields(Bytes save, const Address& address, Form& form) {
        const auto web = webCode(address);
        const auto player = consoleCode(address);
        const auto data = body(save);
        form.text("bvg_web_code", std::string(web.data(), web.size()));
        form.text("bvg_game_id", "SPEC");
        form.text("bvg_player_id", std::string(player.data(), player.size()));
        form.text("bvg_h_schema_id", "spectrobes");
        form.text("bvg_console_id", "0");
        form.text("bvg_body_length", std::to_string(data.size()));
        form.text("bvg_content_id", "0");
        form.binary("bvg_layer_data", data);
    }
};

} // namespace spectrobes
