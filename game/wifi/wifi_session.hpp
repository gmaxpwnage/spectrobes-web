#pragma once

#include <vector>

#include "wifi_directory.hpp"
#include "wifi_progress.hpp"

// How the screens of the Wi-Fi scene (overlay 11) start and end the scripts of the connection, and the steps of those
// scripts that fetch the list of the server's files and one of them.
namespace spectrobes {

struct WifiSession {
    WifiScene& scene;
    ScriptStack& main;             // At scene+0x658, the same as scene.scripts
    ScriptStack& drawing;          // scene+0x53C
    int account = 0;               // scene+0x69C, the connection's closing flag (WifiConnection::closing)
    int listOpen = 0;              // scene+0x63D8, WifiDirectory::opened
    std::array<uint16_t, 4> layers{}, layersBelow{};  // 02089C18 to 1E and 02089C88 to 8E
    std::vector<uint32_t> message{}; // The lines at scene+0x6E34, ended by -1

    // One callback, as WifiScene::run. `host` also has heading(text), freeFile() (scene+0x6C98), libraryError(), which
    // only reads it, clearCounter(), showModel(on), quiet(), after a film, and music(number).
    template<class Host>
    bool run(uint32_t address, const WifiScene::Input& input, Host& host, int& result) {
        ScriptStack& scripts = scene.scripts;
        ScriptStack& link = scene.link;
        result = 2;
        switch (address) {
        // The connection's scripts: the list, the ranking, and the end of both
        case 0x0209EE10: link.jump(0x020F4848); result = 0; break;
        case 0x020A168C: link.jump(0x020F4884); result = 0; break;
        case 0x0209E818:
            host.text(WifiScene::above, 0x564, false);
            host.heading(0x566);
            link.jump(0x020F4D18);
            result = 0;
            break;
        case 0x0209F024:
            link.jump(0x020F49E0);
            if (listOpen) link.call(0x020F48B4), link.call(0x020F4224);
            result = 0;
            break;
        case 0x0209F0B4:  // Nothing to close: the script ends here.
            if (account) break;
            listOpen = 0;
            result = 1;
            return true;
        case 0x0209F588:
            result = 0;
            if (host.runLink()) return true;
            account = 0, listOpen = 0;
            break;
        case 0x0209EE78: host.libraryError(); break;
        case 0x0209F600: case 0x0209F624:
            scripts.insert(address == 0x0209F600 ? 0x020F4AF4 : 0x020F400C);
            result = 0;
            break;
        case 0x0209F648: case 0x0209F660: case 0x0209F678: case 0x0209F690: result = 0; break;
        case 0x0209BD70: host.freeFile(); break;
        case 0x020A0244: main.jump(0x020F42FC); return true;
        case 0x020A0268: main.jump(0x020F43C8); return true;
        case 0x0209CB8C:
            for (unsigned slot : {45, 46, 61}) scene.remove(slot, host);
            host.clearCounter();
            for (unsigned i = 0; i < WifiProgress::pieceCount; ++i) scene.remove(WifiProgress::pieces + i, host);
            break;
        // The model behind the texts of a gift, or not
        case 0x020A3724: case 0x020A3794: {
            const bool on = address == 0x020A3724;
            scene.display.control[0] = on ? scene.display.control[0] | 8 : scene.display.control[0] & ~8u;
            drawing.jump(on ? 0x020F3FD4 : 0x020F403C);
            layers = on ? std::array<uint16_t, 4>{0x200E, 0x2204, 0x2405, 0x2607} : std::array<uint16_t, 4>{0x200C, 0x2205, 0x2406, 0x2607};
            break;
        }
        // A film: 0209982C starts it on a script of its own, 020997C8 waits.
        case 0x0209982C:
            host.showModel(false);
            paid = 1;
            link.jump(0x020F4DA4);
            result = 0;
            break;
        case 0x020997C8:
            result = 0;
            if (host.runLink()) return true;
            host.showModel(true);
            host.quiet();
            host.music(5);
            break;
        // A message of several pages, one after the other
        case 0x020A20F4:
            scene.selection = 0;
            host.clearText(WifiScene::above);
            break;
        case 0x020A2098:
            if (message[scene.selection] == 0xFFFFFFFF) break;
            ++scene.selection;
            scripts.call(0x020F46BC);
            return true;
        case 0x020A21F8: {
            const int text = int(message[scene.selection - 1]);
            const auto end = host.textEnd(text);
            auto& mark = scene.sprites[WifiScene::prompt];
            if (!mark)
                mark = host.addSprite(WifiScene::above, end[0] + WifiScene::markX, 12 * end[1] + WifiScene::markY, WifiScene::promptLook.in(scene.language));
            host.text(WifiScene::above, text, false);
            result = 0;
            break;
        }
        case 0x020A028C:  // After the points of the week
            result = 0;
            if (!(input.keys & WifiScene::keyA) && !input.touched) return true;
            host.sound(WifiScene::acceptSound);
            scene.remove(WifiScene::prompt, host);
            main.jump(0x020F4B44);
            return true;
        default: return false;
        }
        scripts.next();
        return true;
    }
    int paid = 0;  // scene+0x7BC4
};

// 020A565C to 020A5964, on the connection's stack. The library sets a flag (020F807C) when a request is done.
struct WifiDownload {
    static constexpr uint32_t smallestBuffer = 256;
    int32_t entry = 0;             // scene+0x5E04, which record of the directory, or their number if none fits
    int32_t count = 0;             // +0x5E08
    int failed = 0;                // +0x5E10
    bool done = false;             // 020F807C
    uint32_t listSize = 0;         // +0x66C4, bytes of the list of files, 256 for each
    uint32_t size = 0;             // +0x677C
    uint32_t loaded = 0, all = 0;  // +0x6780 and +0x6784
    enum class Step : uint32_t { finish = 0x020A565C, wait = 0x020A5630, watch = 0x020A569C, start = 0x020A5714, choose = 0x020A57BC,
        listDone = 0x020A5884, list = 0x020A58EC, chooseList = 0x020A5964 };

    // `host` has next(), error(), the library's (020B0050), is(entry), whether a record has the wanted name, take(entry),
    // which copies the record and with it `size` or `listSize`, allocate(bytes), and the requests get(room, size), getList(), end() and
    // progress(loaded, all).
    template<class Host> int run(Step step, Host& host) {
        const auto fail = [&] {
            failed = 1;
            return 1;
        };
        const auto find = [&] {
            for (entry = 0; entry < count; ++entry)
                if (host.is(entry)) return true;
            return false;
        };
        switch (step) {
        case Step::finish:
            done = false;
            if (!host.end()) {
                done = true;
                return 1;
            }
            host.next();
            return 0;
        case Step::wait:
            if (done) host.next();
            return 0;
        case Step::watch:
            host.progress(loaded, all);
            if (done) {
                if (host.error()) failed = 1;
                host.next();
            }
            return 0;
        case Step::start: {
            const uint32_t room = std::max(size, smallestBuffer);
            host.allocate(room);
            failed = 0, loaded = 0, all = size;
            done = false;
            if (!host.get(room, size)) {
                done = true;
                return fail();
            }
            host.next();
            return 0;
        }
        case Step::choose:
            if (!find()) return fail();
            host.take(entry);
            host.next();
            return 2;
        case Step::listDone:
            if (done) {
                failed = host.error() != 0;
                host.next();
            }
            return 0;
        case Step::list:
            done = false;
            if (!host.getList()) return fail();
            host.next();
            return 0;
        case Step::chooseList:
            if (!done) return 0;
            if (host.error()) return fail();
            // Meant for the size in the record found, but that is only copied below. This is the size from before.
            if (!find() || (listSize & 255)) return fail();
            host.take(entry);
            host.next();
            return 0;
        }
        return 0;
    }
};

} // namespace spectrobes
