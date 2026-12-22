#pragma once

#include "wifi_progress.hpp"

// The screens of the Wi-Fi scene (overlay 11) that the player chooses from: the server's files with their price in
// points, the menus, and the results of the seven courses that go to the ranking.
namespace spectrobes {

struct WifiLists {
    WifiScene& scene;
    std::array<WifiRecord, 20> records{};      // scene+0x6E40
    uint16_t count = 0;                        // scene+0x6E3E
    uint16_t points = 0;                       // save+0x1C04
    uint16_t wanted = 0;                       // scene+0x7DA2, where the player touched the slider
    uint16_t idle = 0;                         // scene+0x7DA4, frames without a choice
    uint16_t shownPicture = 0;                 // scene+0x7DA6
    int chosen = 0;                            // save+0x1C1C, set once a way to the server was chosen
    static constexpr int courses = 7;
    std::array<uint8_t, courses> levels{};     // save+0x1B7D
    std::array<uint32_t, courses> scores{};    // save+0x1B84

    using S = WifiScene;
    using Digits = std::array<uint32_t, 10>;
    static constexpr int rows = 8, rowHeight = 20, visibleCourses = 4, hidden = 256;
    static constexpr std::array<uint8_t, courses> courseLevels{30, 50, 55, 60, 65, 70, 70};  // 020ED5F4
    // Slots
    enum : unsigned { kindSprite = 11, pointDigits = 12, costDigits = 15, slash = 17, hourglass = 18, back = 22, webAbove = 23, webBelow = 24,
        choiceAbove = 25, choiceBelow = 26, rowCursor = 27, rowMark = 28, prices = 29, courseDigits = 69, scoreDigits = 89, up = 114, down = 115, slider = 116 };

    static constexpr Digits smallDigits{0x020F4614, 0x020F4500, 0x020F450C, 0x020F4530, 0x020F4170, 0x020F4110, 0x020F44F4, 0x020F456C, 0x020F4704, 0x020F4164},
        smallDigitsOther{0x020F477C, 0x020F4800, 0x020F47F4, 0x020F480C, 0x020F47A0, 0x020F4710, 0x020F4734, 0x020F4404, 0x020F4434, 0x020F444C},
        pointLooks{0x020F47DC, 0x020F474C, 0x020F4428, 0x020F453C, 0x020F45F0, 0x020F489C, 0x020F47C4, 0x020F45CC, 0x020F46B0, 0x020F45FC},
        dearLooks{0x020F44A0, 0x020F441C, 0x020F4668, 0x020F435C, 0x020F465C, 0x020F486C, 0x020F4650, 0x020F43EC, 0x020F44B8, 0x020F483C};
    const Digits& digits() const { return scene.language > 1 ? smallDigitsOther : smallDigits; }
    static constexpr std::array<uint32_t, 4> firstKinds{0x020F4698, 0x020F4620, 0x020F468C, 0x020F45E4};           // 020EDE48
    static constexpr std::array<uint32_t, 5> kinds{0x020F4764, 0x020F4638, 0x020F44DC, 0x020F48A8, 0x020F4578};    // 020EE378
    static constexpr uint32_t slashLook = 0x020F46A4;
    static constexpr S::Look cursorLook{0x020F4518, 0x020F42E4}, markLook{0x020F4524, 0x020F4440}, courseSlash{0x020F4464, 0x020F45B4},
        sliderLook{0x020F492C, 0x020F47B8}, upLook{0x020F4968, 0x020F4590}, upPressed{0x020F47E8, 0x020F459C}, downLook{0x020F426C, 0x020F45A8},
        downPressed{0x020F4944, 0x020F45D8}, restingSlider{0x020F4938, 0x020F4608}, choiceLook{0x020F48E4, 0x020F4134}, choicePressed{0x020F4344, 0x020F44C4},
        rankingLook{0x020F4410, 0x020F4158}, rankingPressed{0x020F438C, 0x020F44D0}, backPressed{0x020F414C, 0x020F44AC};

    bool affordable(unsigned row) const { return points >= records[row].cost; }

    // One callback, as WifiScene::run. `host` also has printRow(index, title, dear), printChosen(index), the text and the
    // title in the box below, printCourse(index, line), begin() and end() around the texts of the upper window,
    // heading(text), codeHeading(text), with the player's code (playerCode below), and power(), which turns the
    // screens on.
    template<class Host>
    bool run(uint32_t address, const S::Input& input, bool held, Host& host, int& result) {
        result = 0;
        switch (address) {
        case 0x0209DA7C: openBox(host); result = 2; break;
        case 0x0209D79C: openRows(host); result = 2; break;
        case 0x0209D2D8: chooseRow(input, host); return true;
        case 0x0209BA30:  // Points for a file are paid once it is in the save.
            if (paid) points = uint16_t(points - records[scene.row].cost);
            result = 2;
            break;
        case 0x020977B8: openCourses(host); break;
        case 0x02097390: chooseCourse(input, held, host); return true;
        case 0x02098844: openMenu(true, host); break;
        case 0x020A1944: openMenu(false, host); break;
        case 0x02098518: chooseMenu(true, input, host); return true;
        case 0x020A175C: chooseMenu(false, input, host); return true;
        case 0x02098420:
            for (unsigned slot : {back, choiceAbove, choiceBelow, webAbove, webBelow}) scene.remove(slot, host);
            break;
        case 0x020A16B4:
            for (unsigned slot : {back, choiceAbove, webAbove}) scene.remove(slot, host);
            break;
        case 0x02097350: scene.scripts.jump(0x020F4CB8); return true;
        case 0x02097370: scene.scripts.jump(0x020F4C04); return true;
        case 0x020983C8: host.codeHeading(0x52D); result = 2; break;
        case 0x02098B90:  // A free file needs no question.
            if (!records[scene.row].cost) {
                result = 1;
                return true;
            }
            break;
        default: return false;
        }
        scene.scripts.next();
        return true;
    }
    int paid = 0;  // scene+0x7BC4, set by the step that stored the file

    // 0209DCA8 and 0209DE50: the chosen file, the player's points and its price
    template<class Host> void box(Host& host) {
        const WifiRecord& record = records[scene.row];
        host.printChosen(scene.row);
        draw(kindSprite, S::below, 8, 56, kinds[record.kind], host);
        const unsigned ones = points % 10, tens = points % 100 / 10, hundreds = points % 1000 / 100;
        int x = 232;
        draw(pointDigits, S::below, x, 24, pointLooks[ones], host);
        x -= 16;
        if (tens || hundreds) {
            draw(pointDigits + 1, S::below, x, 24, pointLooks[tens], host);
            x -= 16;
            if (hundreds) draw(pointDigits + 2, S::below, x, 24, pointLooks[hundreds], host), x -= 16;
            else draw(pointDigits + 2, S::below, hidden, hidden, pointLooks[0], host);
        } else {
            draw(pointDigits + 1, S::below, hidden, hidden, pointLooks[0], host);
        }
        draw(slash, S::below, x - 6, 16, slashLook, host);
        const Digits& looks = affordable(scene.row) ? pointLooks : dearLooks;
        const unsigned costTens = record.cost % 100 / 10;
        draw(costDigits, S::below, x - 10, 6, looks[record.cost % 10], host);
        if (costTens) draw(costDigits + 1, S::below, x - 26, 6, looks[costTens], host);
        else draw(costDigits + 1, S::below, hidden, hidden, looks[0], host);
    }

    // 02097A98: four of the courses from `scene.selection` on, with their level and score
    template<class Host> void listCourses(Host& host) {
        const auto digit = [](uint32_t value, unsigned place) {
            while (place--) value /= 10;
            return value % 10;
        };
        static constexpr std::array<int, 5> columns{192, 200, 208, 216, 224};
        host.begin();
        for (int line = 0; line < visibleCourses; ++line) {
            const unsigned course = scene.selection + unsigned(line);
            const int y = 40 * line + 38;
            host.printCourse(course, line);
            const unsigned slot = courseDigits + 5 * unsigned(line);
            const std::array<uint32_t, 5> looks{digits()[digit(levels[course], 1)], digits()[digit(levels[course], 0)], courseSlash.in(scene.language),
                                                digits()[digit(courseLevels[course], 1)], digits()[digit(courseLevels[course], 0)]};
            for (unsigned i = 0; i < 5; ++i) show(slot + i, S::above, columns[i], y, looks[i], host);
            for (unsigned i = 0; i < 6; ++i)
                show(scoreDigits + 6 * unsigned(line) + i, S::above, 224 - 8 * int(i), y + 16, digits()[digit(scores[course], i)], host);
        }
        host.end();
        show(slider, S::above, 245, 28 * scene.selection + 46, sliderLook.in(scene.language), host);
    }

    // 020A3FF0: the 15 characters of the code as the font has them, in three groups
    static std::array<uint16_t, 18> playerCode(const char* characters) {
        std::array<uint16_t, 18> out{};
        for (unsigned i = 0, at = 0; i < 15; ++i) {
            if (at == 5 || at == 11) out[at++] = '-' - ' ';
            out[at++] = uint16_t(characters[i] - ' ');
        }
        out[17] = 0xFFFF;
        return out;
    }

private:
    template<class Host> void draw(unsigned slot, S::Screen screen, int x, int y, uint32_t look, Host& host) {
        host.drawSprite(scene.sprites[slot], screen, x, y, look);
    }
    template<class Host> void add(unsigned slot, S::Screen screen, int x, int y, uint32_t look, Host& host) {
        if (!scene.sprites[slot]) scene.sprites[slot] = host.addSprite(screen, x, y, look);
    }
    template<class Host> void show(unsigned slot, S::Screen screen, int x, int y, uint32_t look, Host& host) {
        if (scene.sprites[slot]) draw(slot, screen, x, y, look, host);
        else add(slot, screen, x, y, look, host);
    }
    static bool hit(const S::Input& input, int x, int y, int width, int height) {
        return input.x >= x && input.x <= x + width && input.y >= y && input.y <= y + height;
    }

    template<class Host> void openBox(Host& host) {
        scene.remove(hourglass, host);
        scene.row = 0;
        add(kindSprite, S::below, 8, 56, firstKinds[records[0].kind & 3], host);
        for (unsigned slot = pointDigits; slot < slash; ++slot) add(slot, S::below, hidden, hidden, pointLooks[0], host);
        add(slash, S::below, 178, 16, slashLook, host);
        box(host);
    }

    template<class Host> void openRows(Host& host) {
        for (int i = 0; i < rows; ++i) {
            const unsigned cost = records[unsigned(i)].cost, tens = cost % 100 / 10;
            add(prices + 2 * unsigned(i), S::above, 200, rowHeight * i + 34, digits()[cost % 10], host);
            if (tens) add(prices + 2 * unsigned(i) + 1, S::above, 192, rowHeight * i + 34, digits()[tens], host);
        }
        add(rowCursor, S::above, 9, rowHeight * scene.row + 30, cursorLook.in(scene.language), host);
        add(rowMark, S::above, 216, rowHeight * scene.row + 32, markLook.in(scene.language), host);
        host.begin();  // 0209E2E8
        for (unsigned i = 0; i < count; ++i) host.printRow(i, affordable(i));
        host.end();
    }

    // 0209D6B8
    template<class Host> void removeRows(Host& host) {
        for (unsigned slot = prices; slot < prices + 2 * rows; ++slot) scene.remove(slot, host);
        scene.remove(rowCursor, host);
        scene.remove(rowMark, host);
    }

    template<class Host> void chooseRow(const S::Input& input, Host& host) {
        const auto leave = [&] {
            removeRows(host);
            host.sound(S::backSound);
            scene.scripts.call(0x020F4BA4);
        };
        if (input.keys & 2) return leave();
        bool moved = false, confirmed = false;
        if (input.touched) {
            if (hit(input, 208, 0, 48, 24)) return leave();
            for (int i = 0; i < rows; ++i) {
                if (!hit(input, 8, rowHeight * i + 30, 240, rowHeight)) continue;
                if (scene.row == i) confirmed = true;
                else scene.row = uint16_t(i), moved = true;
            }
        }
        if (input.keys & 0x40) scene.row = uint16_t((scene.row ? scene.row : count) - 1), moved = true;
        if (input.keys & 0x80) scene.row = count ? uint16_t((scene.row + 1) % count) : uint16_t(0), moved = true;
        if (input.keys & S::keyA) confirmed = true;
        if (moved) {
            const bool open = affordable(scene.row);
            host.sound(S::moveSound);
            box(host);
            draw(rowCursor, S::above, 9, rowHeight * scene.row + 30, cursorLook.in(scene.language), host);
            draw(rowMark, S::above, open ? 216 : hidden, open ? rowHeight * scene.row + 32 : hidden, markLook.in(scene.language), host);
        } else if (confirmed) {
            if (!affordable(scene.row)) return host.sound(4);
            scene.scripts.call(0x020F4BD4);
            host.sound(S::acceptSound);
            removeRows(host);
        }
    }

    template<class Host> void openCourses(Host& host) {
        scene.selection = 0;
        listCourses(host);
        host.codeHeading(0x52D);
        show(back, S::above, 208, 0, S::backLook.in(scene.language), host);
        show(up, S::above, 245, 41 - 12, upLook.in(scene.language), host);
        show(down, S::above, 245, 155, downLook.in(scene.language), host);
        show(slider, S::above, 245, 46, restingSlider.in(scene.language), host);
    }

    template<class Host> void chooseCourse(const S::Input& input, bool held, Host& host) {
        enum { leave, scrollUp, scrollDown, slide, accept, nothing } action = nothing;
        if (held) {
            for (int i = 0; i < visibleCourses; ++i)
                if (hit(input, 245, 28 * i + 46, 10, 28)) wanted = uint16_t(i), action = slide;
        }
        if (input.keys & 2) action = leave;
        if (input.keys & 0x40) action = scrollUp;
        if (input.keys & 0x80) action = scrollDown;
        if (input.keys & S::keyA) action = accept;
        if (input.touched) {
            if (hit(input, 208, 0, 48, 24)) action = leave;
            if (hit(input, 245, 29, 10, 15)) action = scrollUp;
            if (hit(input, 245, 155, 10, 15)) action = scrollDown;
        }
        switch (action) {
        case leave: case accept:
            host.sound(action == leave ? S::backSound : S::acceptSound);
            scene.scripts.jump(action == leave ? 0x020F4C78 : 0x020F4C04);
            return;
        case scrollUp:
            if (!scene.selection) return;
            --scene.selection;
            show(up, S::above, 245, 29, upPressed.in(scene.language), host);
            break;
        case scrollDown:
            if (scene.selection >= courses - visibleCourses) return;
            ++scene.selection;
            show(down, S::above, 245, 155, downPressed.in(scene.language), host);
            break;
        case slide:
            if (scene.selection == wanted) return;
            scene.selection = wanted;
            break;
        case nothing: return;
        }
        listCourses(host);
    }

    // 02098B18 and 02098AA0: what the menu's first and second choice do, on the lower screen
    template<class Host> void describe(bool ranking, Host& host) {
        host.heading(ranking ? 0x52C : 0x546);
        host.file(ranking ? 0x7A8 : 0x7A7, 19);
        host.file(ranking ? 0x7AD : 0x7AC, 16);
    }

    // The menu with the ranking has two choices, the other one only the files.
    template<class Host> void openMenu(bool ranking, Host& host) {
        if (ranking) host.power();
        chosen = 0;
        if (ranking) describe(false, host);
        else host.heading(0x546);
        scene.remove(hourglass, host);
        add(back, S::above, 208, 0, S::backLook.in(scene.language), host);
        add(choiceAbove, S::above, 48, ranking ? 40 : 68, choiceLook.in(scene.language), host);
        if (ranking) add(choiceBelow, S::above, 48, 96, rankingLook.in(scene.language), host);
        add(webAbove, S::above, 210, ranking ? 70 : 100, S::webLook.in(scene.language), host);
        if (ranking) add(webBelow, S::above, 210, 126, S::webLook.in(scene.language), host);
        scene.selection = 0;
        wanted = 0xFFFF;
        if (ranking) idle = shownPicture = 0;
    }

    template<class Host> void chooseMenu(bool ranking, const S::Input& input, Host& host) {
        enum { leave, first, second, nothing } action = nothing;
        const int top = ranking ? 40 : 68;
        if (input.touched) {
            if (hit(input, 208, 0, 48, 24)) action = leave;
            if (hit(input, 48, top, 160, 48)) action = first;
            if (ranking && hit(input, 48, 96, 160, 48)) action = second;
        }
        if (input.keys & 2) action = leave;
        if (action == leave) {
            draw(back, S::above, 208, 0, backPressed.in(scene.language), host);
            host.sound(S::backSound);
            scene.scripts.jump(0x020F4314);
        } else if (action != nothing) {
            if (action == first) draw(choiceAbove, S::above, 48, top, choicePressed.in(scene.language), host);
            else draw(choiceBelow, S::above, 48, 96, rankingPressed.in(scene.language), host);
            scene.selection = 1, wanted = 0, chosen = 1;
            host.sound(S::acceptSound);
            if (ranking) describe(action == second, host);
            scene.scripts.insert(action == first ? 0x020F48C0 : 0x020F4B74);
            scene.scripts.next();
            scene.scripts.call(0x020F4104);
        } else if (ranking && ++idle > 300) {
            idle = 0;
            shownPicture ^= 1;
            describe(shownPicture, host);
        }
    }
};

// 020A04F8 and 020A0324: on the first visit since Friday the server's screen gives ten points, or thirty.
struct WifiBonus {
    struct Date {
        uint32_t year = 0, month = 1, day = 1, weekday = 6;  // Years from 2000, Sunday is 0
        bool after(const Date& other) const {
            if (year != other.year) return year > other.year;
            return month != other.month ? month > other.month : day > other.day;
        }
    };
    static constexpr unsigned friday = 5, most = 99;
    Date last;                 // save+0x1C08
    uint32_t extra = 0;        // save+0x1C18
    uint16_t points = 0;       // save+0x1C04
    uint16_t shownGain = 0, shownPoints = 0;  // The numbers for the text, 0208A78C

    static Date lastFriday(Date date) {
        static constexpr std::array<uint8_t, 12> lengths{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        for (; date.weekday != friday; date.weekday = (date.weekday + 6) % 7) {
            if (--date.day) continue;
            if (!--date.month) date.month = 12, --date.year;
            date.day = lengths[date.month - 1] + (date.month == 2 && date.year % 4 == 0);
        }
        return date;
    }
    void visit(const Date& today, ScriptStack& scripts) {
        const Date week = lastFriday(today);
        if (week.after(last) && points <= most) {
            last = week;
            scripts.jump(0x020F4374);
        } else {
            scripts.jump(0x020F4B44);
        }
        if (extra) scripts.call(0x020F49B0);
    }
    void award() {
        unsigned gain = extra ? 30 : 10;
        extra = 0;
        points = uint16_t(points + gain);
        if (points > most) gain = gain + most - points, points = most;
        shownGain = uint16_t(gain), shownPoints = points;
    }
};

} // namespace spectrobes
