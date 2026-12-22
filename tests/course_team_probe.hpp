#pragma once

#include <array>
#include <cassert>
#include <vector>
#include "../game/battle/course_team.hpp"

namespace course_team_test {
using spectrobes::CourseTeam;

inline void testCourseTeam() {
    std::vector<int> sounds;
    int asked = 0, finished = 0;
    std::array<uint16_t, 2> brightness{0x4000, 0x8005};
    auto play = [&](CourseTeam::Sound sound) { sounds.push_back(int(sound)); };
    auto ask = [&] { ++asked; };
    auto finish = [&] { ++finished; };
    int placed = 0;
    auto setup = [&] { ++placed; };
    auto step = [&](CourseTeam& team, CourseTeam::Input input = {}) {
        team.step(input, brightness, play, ask, finish, setup);
    };

    // The screen fades in, then waits until the pen is lifted.
    CourseTeam opening(CourseTeam::course);
    brightness = {0x7FE3, 0x0002};
    for (int i = 0; i < 3; ++i) step(opening);
    assert(opening.task == CourseTeam::Task::fadeIn && brightness[0] == 0x4000 && brightness[1] == 0);
    step(opening);
    assert(opening.task == CourseTeam::Task::release);
    step(opening, {false, true});
    assert(opening.task == CourseTeam::Task::release && !placed);
    step(opening);
    assert(opening.task == CourseTeam::Task::display && placed == 1);
    brightness = {0x4000, 0x8005};

    CourseTeam team(CourseTeam::course);
    team.task = CourseTeam::Task::decide;
    step(team);
    assert(asked == 1 && team.task == CourseTeam::Task::question);
    step(team, {true, false, 160, 170, 0});  // No, first tap moves the cursor
    assert(team.cursor == 1 && sounds == std::vector<int>({1}));
    step(team, {false, false, 0, 0, 32 | 1});  // Left and A in one frame
    assert(team.cursor == 0 && team.task == CourseTeam::Task::wait && team.timer == 40);
    assert(sounds == std::vector<int>({1, 1, 2}) && team.flags == CourseTeam::shown);
    for (int i = 0; i < 40; ++i) step(team);
    assert(team.task == CourseTeam::Task::fade);
    for (int i = 0; i < 31; ++i) step(team);
    assert(!finished && brightness[0] == 0x401F && brightness[1] == 0x801F);
    step(team);
    assert(finished == 1);

    // No sends the player back to the team.
    CourseTeam back(CourseTeam::course);
    back.task = CourseTeam::Task::question;
    back.cursor = 1;
    back.flags = 0x1F;
    step(back, {false, false, 0, 0, 1});
    assert(back.task == CourseTeam::Task::display && back.flags == 0x0F);

    // Without a course there is no question.
    CourseTeam linked(CourseTeam::linked);
    linked.task = CourseTeam::Task::decide;
    step(linked);
    assert(linked.task == CourseTeam::Task::wait && asked == 1);
    assert(linked.abandon(true) && linked.task == CourseTeam::Task::fade && !team.abandon(true));

    std::array<uint16_t, 3> opponents{};
    uint16_t group = 0;
    auto entry = [](int course, int index) { return std::array<uint8_t, 4>{uint8_t(course), uint8_t(index), 7, 9}; };
    assert(team.leave(9, 4, entry, opponents, group) == CourseTeam::Exit::battle);
    assert(opponents[0] == 0 && opponents[1] == 4 && opponents[2] == 7 && group == 9);
    assert(linked.leave(3, 0, entry, opponents, group) == CourseTeam::Exit::title);
    assert(CourseTeam(5).leave(3, 0, entry, opponents, group) == CourseTeam::Exit::back);
}

#ifdef REFERENCE_TEST
// state: {task, flags, timer, cursor, brightness0, brightness1}, updated in
// place. events: sounds as their numbers, 0x100 for the question, 0x200 for
// the end, 0x300 for the sprites placed after the pen is lifted. Returns the number of events.
extern "C" int courseTeamStep(int mode, int* state, int tap, int held, int x, int y, int pressed, int* events) {
    CourseTeam team{uint32_t(mode)};
    team.task = CourseTeam::Task(state[0]);
    team.flags = uint16_t(state[1]);
    team.timer = int16_t(state[2]);
    team.cursor = int16_t(state[3]);
    std::array<uint16_t, 2> brightness{uint16_t(state[4]), uint16_t(state[5])};
    int count = 0;
    team.step({tap != 0, held != 0, int16_t(x), int16_t(y), uint16_t(pressed)}, brightness,
              [&](CourseTeam::Sound sound) { events[count++] = int(sound); },
              [&] { events[count++] = 0x100; }, [&] { events[count++] = 0x200; },
              [&] { events[count++] = 0x300; });
    const int values[] = {int(team.task), team.flags, team.timer, team.cursor, brightness[0], brightness[1]};
    for (auto value : values) *state++ = value;
    return count;
}

// 020CE264: whether the frame ends the screen at once. `lost` is whether
// 02024D38 returned 1.
extern "C" int courseTeamAbandon(int mode, int lost) {
    CourseTeam team{uint32_t(mode)};
    return team.abandon(lost != 0);
}

using CourseEntry = void (*)(int course, int index, uint8_t* out);

// out: {exit, opponent 0, 1, 2, group}, the opponents unchanged unless a course.
extern "C" void courseTeamLeave(int mode, int course, int cleared, CourseEntry lookup, int* out) {
    std::array<uint16_t, 3> opponents{uint16_t(out[1]), uint16_t(out[2]), uint16_t(out[3])};
    uint16_t group = uint16_t(out[4]);
    const auto exit = CourseTeam(uint32_t(mode)).leave(uint8_t(course), uint8_t(cleared), [&](int c, int i) {
        std::array<uint8_t, 4> row{};
        lookup(c, i, row.data());
        return row;
    }, opponents, group);
    out[0] = int(exit);
    for (int i = 0; i < 3; ++i) out[1 + i] = opponents[i];
    out[4] = group;
}
#endif

} // namespace course_team_test
