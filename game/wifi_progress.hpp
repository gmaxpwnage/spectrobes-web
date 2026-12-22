#pragma once

#include <cstddef>
#include <initializer_list>

#include "wifi_scene.hpp"

// What the Wi-Fi scene (overlay 11) shows while its second script stack talks to the server: the pictures and texts
// before a transfer, the wait with its counter and bar, and the scripts that follow it or report its failure.
namespace spectrobes {

struct WifiProgress {
    WifiScene& scene;
    ScriptStack drawing{};                    // scene+0x53C, run while the screens are drawn
    int failed = 0, detail = 0;               // scene+0x688 and +0x68C
    uint8_t failedStep = 0;                   // scene+0x690: 2 is the library's error, 3 one of the server's answers
    uint32_t kind = 0;                        // scene+0x694
    uint32_t given = 0;                       // scene+0x698, a message that the step has chosen itself
    int listFailed = 0;                       // scene+0x63DC, of the directory
    uint32_t transferred = 0;                 // scene+0x6D4C, of the file from the directory
    uint32_t received = 0, size = 0;          // 02089B30 and 02089B34, of a game or a film
    int outcome = 0;                          // 02089B10, 1 if that has arrived
    // The message about a failure (scene+0x6E34): the step's own, or an entry of 020F4E44
    struct Message { bool own; uint32_t value; } message{};
    std::array<uint16_t, 16> counter{};       // Cells 616 to 631 of layer 16's map: seven digits, the slash, seven digits

    using S = WifiScene;
    enum Slot : unsigned { hourglass = 18, pieces = 49, frame = 59, lettering = 60, base = 61 };
    static constexpr unsigned pieceCount = 10;
    static constexpr uint32_t hourglassLook = 0x020F4680;
    static constexpr uint16_t digitCell = 0x340, slashCell = 0x34A;

    // The covers of the bar, from none of a piece done to seven eighths (020EE7B0 to 020EE850)
    static constexpr std::array<std::array<uint32_t, 8>, 2> covers{{
        {0x020F41D0, 0x020F46E0, 0x020F41C4, 0x020F41B8, 0x020F40BC, 0x020F46C8, 0x020F41AC, 0x020F41A0},
        {0x020F4320, 0x020F432C, 0x020F4338, 0x020F4674, 0x020F4824, 0x020F40C8, 0x020F47AC, 0x020F43F8}}};
    static constexpr int barX = 88, barY = 132, pieceWidth = 8;
    const std::array<uint32_t, 8>& cover() const { return covers[scene.language > 1]; }

    // Sprites that a callback adds unless they are there, its text, and the scripts that it starts
    struct Place { uint8_t slot, x, y; S::Look look; };
    struct Setup {
        uint32_t address;
        S::Screen screen;
        std::array<Place, 3> places;
        int barAt;                              // The column of the covers, or -1
        enum Text : uint8_t { none, text, heading } kind;
        uint16_t number;
        uint32_t linkJump, linkCall, drawingJump;
        int result;
    };
    static constexpr S::Look letteringLook{0x020F4194, 0x020F43A4}, sendingLook{0x020F4644, 0x020F4398}, loadingLook{0x020F40E0, 0x020F4380},
        baseLook{0x020F4770, 0x020F4758}, glassLook{hourglassLook, hourglassLook};
    static constexpr std::array<Setup, 10> setups{{
        {0x020A06E8, S::above, {{{lettering, 64, 96, letteringLook}, {frame, 64, 96, sendingLook}}}, -1, Setup::heading, 0x4EA, 0, 0, 0, 0},
        {0x020A07DC, S::below, {{{lettering, 64, 96, letteringLook}, {frame, 64, 96, sendingLook}}}, -1, Setup::text, 0x4EC, 0, 0, 0, 0},
        {0x020A08D4, S::above, {{{lettering, 64, 96, letteringLook}, {frame, 64, 96, sendingLook}}}, -1, Setup::text, 0x4EC, 0, 0, 0, 0},
        {0x020A0DC8, S::below, {{{lettering, 64, 96, letteringLook}, {frame, 64, 96, loadingLook}, {base, 80, 132, baseLook}}}, barX, Setup::text, 0x4E9,
         0x020F4A30, 0, 0x020F402C, 0},
        {0x020A0FD4, S::above, {{{lettering, 64, 96, letteringLook}, {frame, 64, 96, loadingLook}, {base, 80, 132, baseLook}}}, barX, Setup::text, 0x4E9,
         0x020F4A30, 0, 0x020F402C, 0},
        {0x020968A8, S::above, {{{47, 64, 96, {0x020F423C, 0x020F4560}}, {48, 64, 96, {0x020F4974, 0x020F4584}}, {113, 128, 132, {0x020F4920, 0x020F462C}}}},
         -1, Setup::none, 0, 0, 0x020F4ACC, 0, 0},
        {0x0209CC94, S::above, {{{45, 64, 96, {0x020F40F8, 0x020F43BC}}, {46, 64, 96, {0x020F40EC, 0x020F43B0}}, {base, 80, 132, baseLook}}}, 80,
         Setup::none, 0, 0, 0, 0, 2},
        {0x02096D10, S::below, {{{hourglass, 4, 0, glassLook}}}, -1, Setup::none, 0, 0, 0x020F4B8C, 0, 0},
        {0x0209FAD8, S::below, {{{hourglass, 4, 0, glassLook}}}, -1, Setup::none, 0, 0x020F405C, 0, 0, 2},
        {0x0209C650, S::below, {{{hourglass, 4, 0, glassLook}}}, -1, Setup::none, 0, 0x020F49A0, 0, 0, 2}}};

    // One callback, as WifiScene::run. `host` also has heading(text), the line at the top of the lower screen,
    // libraryError(code, kind) (020AFF60), fileSize(), the size of the chosen record's file or -1 (020A5E7C),
    // uploaded(sent, size) (020B72E0), moveModel() (02099A78), drawModel(on), swapPalettes(), blank(), the handler
    // of the vertical blank (020A3D44), shownCode(code), takeFile(), the arrived file for the next scripts, and
    // takeRecords() (0209E61C).
    template<class Host>
    bool run(uint32_t address, const S::Input& input, Host& host, int& result) {
        for (const Setup& setup : setups) {
            if (setup.address != address) continue;
            result = begin(setup, host);
            return true;
        }
        result = 0;
        switch (address) {
        case 0x0209C368: file(input, host); return true;
        case 0x0209E48C: records(input, host); return true;
        case 0x020965C8: upload(host); return true;
        case 0x02096DA4: game(host, 0x020F403C, 0x020F4F7C, true); return true;
        case 0x020A0C74: game(host, 0x020F3FD4, 0x020F49C0, true); return true;
        case 0x020A0B24:
            host.moveModel();
            game(host, 0x020F3FD4, 0, false);
            return true;
        case 0x020A09C8:
            if (host.runLink()) {
                host.swapPalettes();
                bar(received, size, S::below, host);
                return true;
            }
            host.drawModel(true);
            scene.scripts.next();
            if (outcome != 1) scene.scripts.jump(0x020F4014);
            removeBar(host);
            return true;
        case 0x020A1630:
            if (host.runLink()) return true;
            if (outcome == 1) scene.scripts.next();
            else scene.scripts.jump(0x020F4084);
            return true;
        case 0x0209ECEC:
            if (host.runLink()) return true;
            if (listFailed) fail(host);
            else scene.scripts.next();
            return true;
        case 0x0209F7F8:
            if (++scene.selection > 60) scene.selection = 0;
            if (host.runLink()) return true;
            scene.scripts.next();
            if (failed) fail(host);
            else scene.scripts.insert(0x020F3FFC);
            result = 2;
            return true;
        case 0x02096BC8:
            if (host.runLink()) return true;
            if (!failed) {
                scene.scripts.next();
                return true;
            }
            if (given) {
                message = {true, given};
                given = 0;
            } else {
                askLibrary(host);
            }
            host.shownCode(uint16_t(detail));
            scene.remove(hourglass, host);
            leave({0x020F49D0, 0x020F4074, 0x020F4C3C, 0x020F4AE0});
            return true;
        case 0x0209F9A4:
            if (host.runLink()) return true;
            if (!failed) {
                scene.scripts.next();
                return true;
            }
            if (given) {
                message = {true, given};
                given = 0;
                leave({0x020F49D0, 0x020F4074, 0x020F4AE0});
            } else {
                message = {false, uint32_t(wifiMessage(detail, int(kind)))};
                leave({0x020F49D0, 0x020F4074, 0x020F4C3C, 0x020F4AE0});
            }
            host.shownCode(uint16_t(detail));
            return true;
        }
        return false;
    }

    // 0209CE80 and 020969F8. The first number ends at the slash, the second one starts there.
    void count(uint32_t done, uint32_t total) {
        const auto digits = [](uint32_t value, std::array<uint16_t, 10>& out) {
            unsigned n = 0;
            for (; value; value /= 10) out[n++] = uint16_t(value % 10);
            return n;
        };
        std::array<uint16_t, 10> cells{};
        unsigned n = digits(total, cells);
        for (unsigned i = 0; i < 7; ++i) counter[9 + i] = i < n ? uint16_t(cells[n - 1 - i] + digitCell) : 0;
        counter[7] = slashCell, counter[8] = slashCell + 1;
        cells = {};
        n = std::max(digits(done, cells), 1u);
        for (unsigned i = 0; i < 7; ++i) counter[i] = i < 7 - n ? 0 : uint16_t(cells[6 - i] + digitCell);
    }

    // 0209D064, 020A11E4 and 020A140C. The covers of the finished tenths go below the screen. (The library's division
    // returns the dividend for a size of 0.) With more than the whole size the original goes past its ten sprites.
    template<class Host>
    void bar(uint32_t done, uint32_t total, S::Screen screen, Host& host) {
        const uint32_t percent = total ? done * 100 / total : done * 100;
        const unsigned tenths = uint16_t(percent / 10), rest = percent % 10;
        for (unsigned i = 0; i < pieceCount; ++i)
            host.drawSprite(scene.sprites[pieces + i], screen, barX + pieceWidth * int(i), i < tenths ? 255 : barY, cover()[0]);
        if (tenths < pieceCount)
            host.drawSprite(scene.sprites[pieces + tenths], screen, barX + pieceWidth * int(tenths), barY, cover()[rest * 8 / 10]);
    }

private:
    template<class Host>
    int begin(const Setup& setup, Host& host) {
        const bool chosenFile = setup.address == 0x0209C650, directory = setup.address == 0x0209CC94;
        if (chosenFile) scene.pulse = 0;
        if (setup.linkJump) scene.link.jump(setup.linkJump);
        if (setup.drawingJump) drawing.jump(setup.drawingJump);
        if (setup.address == 0x020A0FD4) host.blank();
        for (const Place& place : setup.places) {
            auto& sprite = scene.sprites[place.slot];
            if (place.slot && !sprite) sprite = host.addSprite(setup.screen, place.x, place.y, place.look.in(scene.language));
        }
        if (setup.address == 0x020A0DC8) host.drawModel(false);
        if (setup.barAt >= 0) for (unsigned i = 0; i < pieceCount; ++i) {
            auto& sprite = scene.sprites[pieces + i];
            if (!sprite) sprite = host.addSprite(setup.screen, setup.barAt + pieceWidth * int(i), barY, cover()[0]);
        }
        if (directory) {
            scene.pulse = 0;
            showFile(host);
        }
        if (setup.kind == Setup::heading) host.heading(setup.number);
        else if (setup.kind == Setup::text) host.text(setup.screen, setup.number, false);
        else if (chosenFile) host.text(S::above, 0x566, false);
        else if (setup.address == 0x02096D10) host.text(S::above, 0x4A5, false);
        if (setup.linkCall) scene.link.call(setup.linkCall);
        scene.scripts.next();
        return setup.result;
    }

    template<class Host> void askLibrary(Host& host) {
        int32_t code = 0;
        host.libraryError(code, kind);
        detail = -code;
        message = {false, uint32_t(wifiMessage(detail, int(kind)))};
    }
    // Back to the menu, which comes after these scripts, the last one first
    void leave(std::initializer_list<uint32_t> scripts) {
        scene.scripts.unwind(4);
        scene.scripts.jump(WifiWatch::menuScript);
        for (uint32_t script : scripts) scene.scripts.call(script);
    }
    template<class Host> void fail(Host& host) {
        askLibrary(host);
        host.shownCode(uint16_t(detail));
        leave({0x020F49D0, 0x020F4074, 0x020F4C3C, 0x020F4AE0});
    }
    template<class Host> void removeBar(Host& host) {
        for (unsigned i = pieces; i <= base; ++i) scene.remove(i, host);
    }
    template<class Host> void showFile(Host& host) {
        count(scene.pulse, uint32_t(host.fileSize()));
        bar(scene.pulse, uint32_t(host.fileSize()), S::above, host);
    }

    // 0209C368: a file of the directory. What it is decides the scripts that open it.
    template<class Host> void file(const S::Input& input, Host& host) {
        if (input.keys & 2) {
            scene.scripts.call(0x020F49F0);
            scene.scripts.call(0x020F3FDC);
            return;
        }
        if (host.runLink()) {
            scene.pulse = transferred;
        } else if (listFailed) {
            fail(host);
        } else {
            scene.remove(hourglass, host);
            scene.pulse = uint32_t(host.fileSize());
            scene.scripts.unwind(4);
            switch (host.fileKind()) {
            case 0:
                host.takeFile();
                for (uint32_t script : {0x020F4A68, 0x020F4064, 0x020F4788, 0x020F4A54, 0x020F3FEC, 0x020F429C, 0x020F4BEC}) scene.scripts.call(script);
                break;
            case 1: scene.scripts.call(0x020F4FCC); break;
            case 2: scene.scripts.call(0x020F502C); break;
            case 3: case 4: scene.scripts.call(0x020F50A4); break;
            }
        }
        showFile(host);
    }

    // 0209E48C
    template<class Host> void records(const S::Input& input, Host& host) {
        if (input.keys & 2) scene.scripts.call(0x020F4AB8);
        if (host.runLink()) return;
        if (listFailed) return fail(host);
        const bool full = host.takeRecords();
        scene.scripts.insert(0x020F4E74);
        if (full) scene.scripts.insert(0x020F4A20);
        scene.scripts.next();
    }

    // 020965C8: the player's own data on its way to the server
    template<class Host> void upload(Host& host) {
        if (host.runLink()) {
            uint32_t sent = 0, all = 0;
            host.uploaded(sent, all);
            count(sent, std::max(all, 1u));
            return;
        }
        counter = {};
        for (unsigned slot : {18, 47, 48, 113}) scene.remove(slot, host);
        if (!failed) {
            scene.scripts.next();
            return;
        }
        if (failedStep == 2) {
            askLibrary(host);
            host.shownCode(uint16_t(detail));
            if (detail) leave({0x020F49D0, 0x020F4074, 0x020F4C3C, 0x020F46F8, 0x020F4AE0});
            else leave({0x020F49D0, 0x020F4B08, 0x020F4C3C, 0x020F46F8});
        } else if (failedStep == 3) {  // The server's own answers, as in HTTP
            leave({0x020F49D0});
            if (detail == 400 || detail == 500) scene.scripts.call(0x020F4B08);
            if (detail == 600) scene.scripts.call(0x020F4B30);
            scene.scripts.call(0x020F4C3C);
            scene.scripts.call(0x020F46F8);
        }
        scene.scripts.call(0x020F406C);
    }

    template<class Host> void game(Host& host, uint32_t draw, uint32_t arrived, bool insert) {
        if (host.runLink()) {
            bar(received, size, S::above, host);
            return;
        }
        if (!insert) scene.scripts.next();
        drawing.jump(draw);
        if (!insert) {
            if (outcome != 1) scene.scripts.jump(0x020F407C);
        } else {
            scene.scripts.insert(outcome == 1 ? arrived : 0x020F407C);
        }
        removeBar(host);
        if (insert) scene.scripts.next();
    }
};

// 0209E61C: the directory's file, 256 bytes for every record. The server's files have the high byte first; 020A45BC
// turns every field of theirs around, the dates as a whole.
struct WifiRecord {
    static constexpr unsigned stride = 256;
    uint8_t number = 0;                        // scene+0x6E40
    std::array<uint8_t, 20> name{};            // +0x6E41, the file
    uint8_t kind = 0;                          // +0x6E56
    std::array<uint8_t, 6> from{}, to{};       // +0x6E57 and +0x6E5D
    std::array<uint8_t, 4> extra{};            // +0x6E64
    std::array<uint16_t, 17> title{};          // +0x6E68, ended by FFFF
    std::array<uint16_t, 81> text{};           // +0x6EAA
    uint8_t cost = 0;                          // +0x6F4C, in points

    static WifiRecord read(const uint8_t* p) {
        WifiRecord r;
        r.number = p[0];
        std::copy_n(p + 1, 20, r.name.begin());
        r.kind = p[21];
        std::reverse_copy(p + 22, p + 28, r.from.begin());
        std::reverse_copy(p + 28, p + 34, r.to.begin());
        std::reverse_copy(p + 34, p + 38, r.extra.begin());
        const auto texts = [&](auto& out, const uint8_t* from) {
            for (std::size_t i = 0; i + 1 < out.size(); ++i) out[i] = uint16_t(from[2 * i] << 8 | from[2 * i + 1]);
            out.back() = 0xFFFF;
        };
        texts(r.title, p + 38);
        texts(r.text, p + 70);
        r.cost = p[230];
        return r;
    }
};

} // namespace spectrobes
