#pragma once

#include <vector>

#include "../game/battle/course_score.hpp"

namespace course_score_test {

using namespace spectrobes::battle;

inline void testCourseScore() {
    Course course;
    course.members = 3;
    for (int i = 0; i < 30; ++i) course.add({1, 30, 100, 50, true});
    assert(course.layers == 30 && course.minutes == 45 && course.seconds == 0);

    // All 30 layers in 45 minutes, with one of three partners lost.
    CourseScore score(course, 2, true);
    assert(score.target(CourseScore::layers) == 20 * 50 + 10 * 75);
    assert(score.target(CourseScore::time) == (5000 - 45 * 60) * 10);
    assert(score.target(CourseScore::damageDealt) == 375 && score.target(CourseScore::completion) == 5000);
    assert(score.target(CourseScore::damageTaken) == 188 && score.target(CourseScore::fallen) == 500);
    assert(score.total() == 1750 + 23000 + 375 + 5000 - 188 - 500);

    std::vector<CourseScore::Event> events;
    for (int i = 0; i < 2000 && score.step() != CourseScore::Step::closed; ++i)
        score.update(i % 2, [&](auto event, unsigned) { events.push_back(event); });
    auto count = [&](auto event) { return std::count(events.begin(), events.end(), event); };
    assert(score.step() == CourseScore::Step::closed && count(CourseScore::Event::complete) == 1);
    assert(count(CourseScore::Event::bestLayers) == 1 && count(CourseScore::Event::bestScore) == 1);
    assert(score.course().bestLayers[0] == 30 && score.course().bestScores[0] == score.total());
    assert(score.shownTotal() == score.total() && score.climbed() == 80 && score.layerReached() == 30);
}

#ifdef REFERENCE_TEST
// Members, layers, minutes, seconds, dealt, taken, number, then seven best layers and scores.
inline Course readCourse(const uint32_t* in) {
    Course course{uint8_t(in[0]), uint8_t(in[1]), uint8_t(in[2]), uint8_t(in[3]), in[4], in[5], uint8_t(in[6]), {}, {}};
    std::copy_n(in + 7, 7, course.bestLayers.begin());
    std::copy_n(in + 14, 7, course.bestScores.begin());
    return course;
}
inline void writeCourse(const Course& course, uint32_t* out) {
    for (uint32_t value : {uint32_t(course.members), uint32_t(course.layers), uint32_t(course.minutes), uint32_t(course.seconds),
                           course.damageDealt, course.damageTaken, uint32_t(course.number)})
        *out++ = value;
    std::copy(course.bestLayers.begin(), course.bestLayers.end(), out);
    std::copy(course.bestScores.begin(), course.bestScores.end(), out + 7);
}
extern "C" void courseAdd(uint32_t* course, const uint32_t* battle) {
    auto changed = readCourse(course);
    changed.add({uint8_t(battle[0]), uint8_t(battle[1]), battle[2], battle[3], battle[4] != 0});
    writeCourse(changed, course);
}
extern "C" CourseScore* courseScoreCreate(const uint32_t* course, int standing, int won) {
    return new CourseScore(readCourse(course), unsigned(standing), won != 0);
}
extern "C" void courseScoreDestroy(CourseScore* score) { delete score; }
extern "C" void courseScoreCourse(const CourseScore* score, uint32_t* out) { writeCourse(score->course(), out); }
extern "C" int courseScoreUpdate(CourseScore* score, int tapped, uint32_t* events) {
    int count = 0;
    score->update(tapped != 0, [&](auto event, unsigned number) {
        events[2 * count] = uint32_t(event);
        events[2 * count++ + 1] = number;
    });
    return count;
}
extern "C" void courseScoreRead(const CourseScore* score, uint32_t* out) {
    *out++ = uint32_t(score->step());
    *out++ = score->line();
    for (unsigned i = 0; i < CourseScore::lines; ++i) *out++ = score->target(CourseScore::Line(i));
    for (unsigned i = 0; i < CourseScore::lines; ++i) *out++ = score->shown(CourseScore::Line(i));
    for (unsigned value : {score->total(), score->shownTotal(), score->darkness(), score->climbed(), unsigned(score->x()),
                           unsigned(score->y()), score->layerReached()})
        *out++ = value;
}
#endif

} // namespace course_score_test
