// The box with a text that the logos and the title show for the save (overlay 6, 0209D964, 0209D0A4, 02099784, 020984BC).
#pragma once

#include "../game/title/dialog.hpp"
#include "console.hpp"

namespace app {

class MessageBox {
public:
    using Part = title::Dialog::Sprite;
    std::array<sprites::Sprite*, 6> parts{};
    std::array<sprites::Sprite*, 5> bar{};

    // `table` and `slot` are the sprites and their tiles on the screen of the box. The tiles were file 0x69E.
    MessageBox(Console& c, std::vector<sprites::Sprite>& all, const sprites::Host& h, uint32_t table, unsigned slot)
        : console(c), list(all), host(h), sprites(table), tiles(c.slot(slot)) {
        const auto file = Console::need(c.localized, 0x69E);
        buffer = c.memory.allocate(uint32_t(file.size));
        c.put(file, buffer);
        first = (c.memory.half(0x020CDF86) & 0x3FF) << 7;
        size = ((c.memory.half(0x020CBC92) & 0x3FF) << 7) - first;
    }

    void create(Part part, uint32_t sprite = 0) {
        struct Kind { int16_t x, y; uint32_t sprite; };
        static constexpr Kind kinds[]{{128, 42, 0x020D8A6C}, {128, 42, 0x020D8AFC}, {150, 53, 0x020D8A84},
                                      {128, 106, 0x020D8964}, {128, 106, 0x020D8A0C}, {80, 138, 0x020D89D0}};
        if (!parts[part]) parts[part] = add(kinds[part].x, kinds[part].y, sprite ? sprite : kinds[part].sprite);
    }
    void createBar() {
        for (auto*& s : bar)
            if (!s) s = add(512, 138, 0x020D8ACC);
    }
    void removeBar() {
        for (auto*& s : bar)
            if (s) s->flags |= 2, s = nullptr;
    }
    void remove(Part part, bool away) {
        auto*& s = parts[part];
        if (!s) return;
        if (away) s->y = 256 << 16;
        s->flags |= 2, s = nullptr;
    }

    void begin() { std::memset(console.memory.at(buffer + first, size), 0, size); }
    // 0209DD30. `tile` is 0 for the text itself, or where one of the two answers goes.
    void write(unsigned line, unsigned tile) {
        screens::ScreenHost::Text t;
        t.columns = 24, t.rows = tile ? 2 : 6, t.x = 2, t.y = tile ? 5 : 2;
        console.text.ink = 2;
        console.write(buffer + first + 32 * tile, console.message(console.memory.word(0x020D9088 + 4 * line)), t);
    }
    void end() { console.queue.push_back({buffer + first, tiles + first, size}); }

    // 020984BC. The sprites cover the end of the bar that is not full yet.
    void progress(uint32_t written, uint32_t total) {
        constexpr uint32_t scripts = 0x020D8E40;
        const int done = std::max(0, int(written > total ? total - 1 : written));
        for (auto* s : bar) s->x = 512 << 16;
        int left = 80 - (total ? done * 80 / int(total) : 0), right = 136 + 32;
        const auto cover = [&](unsigned i, unsigned script, int x) {
            bar[i]->script = console.memory.word(scripts + 4 * script), bar[i]->wait = 1, bar[i]->x = x << 16;
        };
        for (unsigned i = 0; i < 3 && left > 0; ++i, left -= 32, right -= 32) {
            unsigned next = i;
            int rest = left, x = right;
            if (rest >= 32) { cover(i, 0, right - 32); continue; }
            if (rest >= 16) cover(next++, 9, x -= 16), rest -= 16;
            if (rest >= 8) cover(next++, 8, x -= 8), rest -= 8;
            if (rest > 0) cover(next, unsigned(rest), x - 8);
        }
    }

    // 020A3A3C: what is wrong with the save. The game goes no further.
    void fail(int result, bool writing) {
        failure = result == 3 ? 1 : writing ? 2 : 0, page = 0;
        create(title::Dialog::frame), create(title::Dialog::panel);
        for (auto part : {title::Dialog::banner, title::Dialog::notice, title::Dialog::detail}) remove(part, false);
        if (!sign) sign = add(128, 106, 0x020D8A24);
        begin(), write(console.memory.word(0x020D8AE4 + 4 * failure), 0), end();
    }
    bool failed() const { return sign; }
    // 020A3CD4
    void turnPage() {
        const uint32_t pages = console.memory.word(0x020D8AB4 + 4 * failure);
        if (page + 1 >= pages) return;
        ++page;
        begin(), write(console.memory.word(0x020D8AE4 + 4 * failure) + page, 0), end();
    }

private:
    sprites::Sprite* sign = nullptr;
    unsigned failure = 0, page = 0;
    Console& console;
    std::vector<sprites::Sprite>& list;
    const sprites::Host& host;
    uint32_t sprites, tiles, buffer = 0, first = 0, size = 0;

    sprites::Sprite* add(int x, int y, uint32_t sprite) {
        auto* s = spectrobes::sprites::addSprite(list, sprites, x, int16_t(y), sprite, 0, host);
        if (!s) throw std::runtime_error("The message box has too many sprites.");
        return s;
    }
};

} // namespace app
