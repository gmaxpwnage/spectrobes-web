#pragma once

#include <algorithm>
#include <utility>
#include <vector>

namespace spectrobes {

// The names in the credits (`Seq_Staff`, overlay 6). The cartridge lists all
// lines, and their page numbers tell where a page ends. Roles slide in from the
// left and names from the right, one after the other.
class StaffRoll {
public:
    enum class Kind { title, role, name, end, empty };
    // A line of the cartridge's table (file 0x677) with the width of its text.
    struct Line {
        Kind kind;
        int page, width;
    };
    struct Row {
        int x = 0, y = 0;
        Kind kind = Kind::empty;
        bool textShown = false, leaving = false, hasText = false;
        bool moved = false;  // in the last frame
    };
    enum class State { sliding, holding, turning, finished };
    // The flight of the camera behind the names.
    enum class Flight { none, names, finale };

    static constexpr int rowsPerPage = 10, centre = 128;
    static constexpr int lastLine = 0x145;
    // All times are in tenths of a millisecond. A frame takes 16.7 ms.
    static constexpr int frameTime = 167;

    // `time` has passed since the scene began.
    explicit StaffRoll(std::vector<Line> allLines, int time = 0) : lines(std::move(allLines)), elapsed(time) { buildPage(); }

    State current() const { return state; }
    const std::vector<Row>& rows() const { return page; }
    // Where each line starts within its picture of 224 pixels.
    const std::vector<int>& textStarts() const { return starts; }
    int timeLeft() const { return wait; }
    // The flight that begins in this frame.
    Flight flight() const { return newFlight; }

    void update() {
        elapsed += frameTime;
        newFlight = Flight::none;
        for (auto& row : page) row.moved = false;
        switch (state) {
        case State::sliding: slide(); break;
        case State::holding: hold(); break;
        case State::turning:
            if (nextLine > lastLine) state = State::finished;
            else buildPage();
            break;
        case State::finished: break;
        }
    }

private:
    const Line& line(int index) const {
        static constexpr Line none{Kind::end, 0, 0};
        return index < int(lines.size()) ? lines[index] : none;
    }

    // 020C8D4C
    void buildPage() {
        std::vector<Line> found;
        int widest = 0;
        while (found.size() <= rowsPerPage) {
            const auto& next = line(nextLine);
            if (next.page != pageNumber && next.kind != Kind::title) {
                pageNumber = next.page;
                break;
            }
            if (next.kind == Kind::end || (next.kind == Kind::title && !found.empty())) break;
            // A page has one title or the names with their roles.
            if (next.kind == Kind::title) widest = next.width / 2;
            else if (next.kind == Kind::name) widest = std::max(widest, next.width);
            else if (!nextLine) widest = next.width;
            found.push_back(next);
            ++nextLine;
            if (next.kind == Kind::title) {
                ++pageNumber;
                break;
            }
        }

        page.clear(), starts.clear();
        const int top = (rowsPerPage - int(found.size())) / 2;
        for (const auto& next : found) {
            Row row;
            row.kind = next.kind;
            row.x = next.kind == Kind::name ? centre + 224 : centre - 240;
            row.y = next.kind == Kind::title ? 64 : 16 * (int(page.size()) + top + 1);
            // Roles count as text even without any.
            row.hasText = next.width || next.kind == Kind::role;
            page.push_back(row);
            starts.push_back(next.kind == Kind::title ? 112 - widest
                             : next.kind == Kind::name ? 192 - widest
                             : nextLine == 1 ? 112 - widest / 2 : 0);
        }
        moving = 0;
        state = State::sliding;
    }

    // 020C2F20
    void slide() {
        for (int i = 0; i < int(page.size()) && i <= moving; ++i) {
            auto& row = page[i];
            row.moved = true;
            if (row.kind != Kind::name && nextLine == 1) {
                // The very first line is there at once.
                row.x = centre;
                row.textShown = true;
                startHolding();
                return;
            }
            const int way = row.kind == Kind::name ? -1 : 1;
            const int rest = (centre - row.x) * way;
            // Past the edge of the screen it slows down.
            const int speed = row.x * way > (centre - centre * way) * way ? rest / 12 + 3 : 16;
            row.x += speed * way;
            if ((row.x - centre) * way > 0) {
                row.x = centre;
                row.textShown = true;
            }
            const int distance = i + 1 == int(page.size()) ? 0 : 80;
            if (i == moving && (centre - row.x) * way <= distance) ++moving;
        }
        if (moving >= int(page.size())) startHolding();
    }

    void startHolding() {
        state = State::holding;
        moving = leavingFrames = 0;
        const bool names = !page.empty() && page[0].kind != Kind::title;
        const bool late = elapsed > 1200000;
        if (names) {
            wait = 40354 - (late ? 2505 : 0);
            if (elapsed < 950000) {
                newFlight = Flight::names;
            } else if (!finale) {
                newFlight = Flight::finale;
                finale = true;
            }
        } else if (!page.empty() && page[0].hasText) {
            wait = 10000 - (late ? 5010 : 0);
        } else {
            wait = 14175 - (late ? 4175 : 0);
        }
    }

    // 020C2E18. In the last second the lines leave, three frames apart.
    void hold() {
        wait -= frameTime;
        if (wait <= 10855) {
            for (int i = 0; i < int(page.size()); ++i) {
                auto& row = page[i];
                if (leavingFrames < 3 * i || !row.textShown) continue;
                row.textShown = false;
                row.leaving = row.hasText && row.kind != Kind::title;
            }
            ++leavingFrames;
        }
        if (wait < 0) state = State::turning;
    }

    std::vector<Line> lines;
    std::vector<Row> page;
    std::vector<int> starts;
    State state = State::sliding;
    Flight newFlight = Flight::none;
    int elapsed, nextLine = 0, pageNumber = 0, moving = 0, leavingFrames = 0, wait = 0;
    bool finale = false;
};

} // namespace spectrobes
