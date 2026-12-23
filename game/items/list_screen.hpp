#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>

// What the item screen and the Spectrobe list (ASUE, ARM9 overlay 7) share: a
// list of tiles in five columns with a scroll bar, and a question.
namespace spectrobes::list_screen {

enum class Sound : uint8_t { move = 1, accept = 2, cancel = 3, refuse = 4 };
// What the pen does from its press to its release.
enum class Pen : uint8_t { free, bar = 2, up, down, tab, entry, back };

struct Input {
    bool pressed = false, released = false; // The pen, in this frame.
    int x = 0, y = 0;                       // In the frame of the release, where the pen was last.
    bool accept = false, back = false, left = false, right = false;
};

struct Box {
    int left, top, right, bottom;
    bool contains(const Input& at) const { return at.x >= left && at.x < right && at.y >= top && at.y < bottom; }
};

// Whether the player lets go of an entry over a circle at the top.
inline bool overCircle(const Input& input, int x, int y) {
    const int dx = x - input.x, dy = y - input.y;
    return dx * dx + dy * dy < 13 * 13;
}

struct TileList {
    static constexpr int tileSize = 48, columns = 5, top = 38;

    int limit = 0;             // How far the list scrolls.
    int barTop = 0, barSize = 1;
    int scrolled = 0;
    int bubbleX = 0, bubbleY = 0; // The description of the selected entry.

    static bool contains(const Input& at) { return Box{0, top, 240, 192}.contains(at); }
    int entryAt(const Input& at) const { return (at.y + scrolled - top) / tileSize * columns + at.x / tileSize; }

    // The list moves until the whole row is in view.
    void reveal(int entry) {
        const int column = entry % columns, y = entry / columns * tileSize;
        scrolled = std::clamp(scrolled, y - 106, y);
        bubbleX = column * tileSize + 24 + (column == 0 ? 16 : column == columns - 1 ? -16 : 0);
        bubbleY = std::clamp(y - scrolled + 70, 70, 160);
    }

    // The bar follows the pen. Each arrow moves the list to the next row.
    template <class Play>
    void scroll(Pen pen, const Input& input, Play&& play) {
        if (pen == Pen::bar) scrolled = limit * std::clamp(input.y - 12 - barTop, 0, barSize - 1) / barSize;
        if (!input.pressed || (pen != Pen::up && pen != Pen::down)) return;
        if (pen == Pen::up) {
            const int beyond = scrolled % tileSize;
            scrolled = std::max(scrolled - (beyond ? beyond : tileSize), 0);
        } else {
            scrolled = std::min(scrolled + tileSize, limit - 1);
        }
        play(Sound::move);
    }
};

// The first tap on an answer selects it and the second one confirms it.
struct Question {
    int yesLeft = 0, noLeft = 0;
    bool yes = false;

    // Returns the answer once the player has confirmed it.
    template <class Play>
    std::optional<bool> update(const Input& input, Play&& play) {
        auto box = [](int left) { return Box{left, 172, left + 48, 184}; };
        bool wanted = yes, confirmed = false;
        if (input.pressed) {
            const bool onYes = box(yesLeft).contains(input);
            if (onYes || box(noLeft).contains(input)) {
                wanted = onYes;
                confirmed = wanted == yes;
            }
        } else if (input.accept + input.back + input.left + input.right == 1) {
            confirmed = input.accept;
            if (input.left || input.right) wanted = input.left;
        }
        if (wanted != yes) play(Sound::move);
        yes = wanted;
        if (!confirmed) return {};
        play(yes ? Sound::accept : Sound::cancel);
        return yes;
    }
};

} // namespace spectrobes::list_screen
