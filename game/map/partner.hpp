// The child Spectrobe that runs behind the player on the map (overlay 1, object 020A1CC4). How its search
// finds things is in search.hpp; this is how it moves and which clip its model shows.
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>

#include "../core/geometry.hpp"
#include "../core/quaternion.hpp"

namespace spectrobes::map {

// A place in a clip: the key frame (+96 of the model) and how long it has been shown (+94).
struct ClipMark {
    uint16_t frame = 0, tick = 0;
    bool operator==(ClipMark other) const { return frame == other.frame && tick == other.tick; }
};

// What the models can do. Clips 1 to 8 stand and the following ones walk, in the directions of `facing`.
struct PartnerBody {
    struct Step {
        uint8_t clip = 0;
        ClipMark until{};
        uint8_t next = 0, times = 1;  // a step is left one frame after its mark came `times` times
    };
    static constexpr uint8_t forever = 0;

    // While it stands, some move now and then, with two chances in twenty whenever the resting clip comes to
    // its mark. Then the other clip runs once.
    uint8_t rest = 0, fidget = 0, stretch = 0;  // added to the direction; 0 for `fidget` if it never moves
    ClipMark restMark{}, fidgetMark{}, stretchMark{};
    uint8_t walk = 8;
    // During the search
    bool restarts = false;                // the steps begin anew with each search
    bool waits = false;                   // the first frame keeps the old clip
    std::array<Step, 7> search{};
    // After it, if the body has an ending: the loop runs to its mark, then the last clip to its own. `stand`
    // only stays on the screen when the ending leaves a state that standing does not know (body 20).
    uint8_t loop = 0, last = 0, endState = 2, stand = 0;
    ClipMark loopMark{}, lastMark{};

    static const std::array<PartnerBody, 22>& all();  // 020D4354
};

inline const std::array<PartnerBody, 22>& PartnerBody::all() {
    static const auto bodies = [] {
        std::array<PartnerBody, 22> all{};
        const auto holds = [](uint8_t clip) {
            PartnerBody body;
            body.search[0] = {clip, {}, 0, forever};
            return body;
        };
        for (auto& body : all) body = holds(17);
        // 020A6958, 020A2C38 and 020A3B68, with 020A6884 for the one that has two ways to move
        const auto moves = [](PartnerBody& body, ClipMark rest, ClipMark fidget, bool swapped = false) {
            body.rest = swapped ? 8 : 0, body.fidget = swapped ? 0 : 8;
            body.restMark = rest, body.fidgetMark = fidget, body.walk = 16;
        };
        // A first clip, a loop and an ending
        const auto ends = [](PartnerBody& body, uint8_t clip, ClipMark first, ClipMark loop, ClipMark last, uint8_t stand) {
            body.restarts = body.waits = true;
            body.search[0] = {clip, first, 1}, body.search[1] = {uint8_t(clip + 1), {}, 1, forever};
            body.loop = uint8_t(clip + 1), body.last = uint8_t(clip + 2), body.stand = stand;
            body.loopMark = loop, body.lastMark = last;
        };
        ends(all[0], 17, {4, 2}, {27, 3}, {4, 3}, 1);  // 020A654C, 020A683C, 020A67B4
        all[1].restarts = true;                        // 020A6104 digs, listens and digs again
        all[1].search = {{{17, {14, 2}, 1}, {18, {5, 1}, 2, 2}, {19, {18, 1}, 3}, {20, {6, 1}, 4, 4},
                          {21, {10, 1}, 5}, {18, {5, 1}, 6}, {22, {8, 7}, 0}}};
        // 2 to 5, 10, 13, 14, 17 and 19 hold one clip: 020A5E9C, 020A5C40, 020A59E4, 020A5788, 020A46F4,
        // 020A3E50, 020A3BF4, 020A329C, 020A2CC4
        all[6] = holds(25), moves(all[6], {3, 4}, {29, 14});  // 020A540C
        all[7] = holds(25), moves(all[7], {4, 7}, {7, 7});    // 020A50D0
        moves(all[8], {23, 1}, {5, 2});                       // 020A4C3C, 020A5084, 020A4FFC
        all[8].stretch = 16, all[8].stretchMark = {5, 2}, all[8].walk = 24;
        ends(all[8], 33, {2, 3}, {7, 2}, {4, 2}, 2);
        // 9, 020A4950, holds one clip too
        ends(all[11], 17, {7, 6}, {19, 7}, {8, 6}, 6);        // 020A43BC, 020A46AC, 020A4624
        all[12].restarts = all[12].waits = true;              // 020A40AC, 020A4308
        all[12].search[0] = {17, {2, 14}, 1}, all[12].search[1] = {18, {}, 1, forever};
        moves(all[15], {1, 2}, {13, 39}, true);               // 020A37A4, 020A3B20
        all[15].restarts = true;
        all[15].search[0] = {25, {3, 1}, 1}, all[15].search[1] = {26, {}, 1, forever};
        all[16].restarts = true;                              // 020A34F8
        all[16].search[0] = {17, {7, 9}, 1}, all[16].search[1] = {18, {}, 1, forever};
        all[18] = holds(25), moves(all[18], {7, 9}, {10, 14});  // 020A2F20
        moves(all[20], {1, 1}, {7, 5}, true);                 // 020A27A4, 020A2B90, 020A2B08
        ends(all[20], 25, {5, 11}, {16, 28}, {5, 7}, 2);
        all[20].search[1] = {26, {16, 28}, 2}, all[20].search[2] = {27, {2, 4}, 1};
        all[20].last = 28, all[20].endState = 3;
        ends(all[21], 17, {16, 12}, {15, 12}, {0, 3}, 2);     // 020A2464, 020A2754, 020A26CC
        return all;
    }();
    return bodies;
}

struct Partner {
    static constexpr int walkingPace = 0x151, runningPace = 0x2A3;
    static constexpr int searchSound = 25, circleSound = 23, circleEndSound = 24;

    unsigned body = 0;                 // +84
    Vector3 position{};                // +100
    int speed = 0;                     // +64
    bool moving = false;               // +80
    bool searching = false;            // +152
    int facing = 5;                    // +156, which holds an angle for each direction
    uint16_t shown = 1, clip = 1;      // +158
    uint16_t trail = 0;                // +162, the next place where the player was
    uint16_t state = 0, count = 0;     // +164

    // What the map knows
    struct Map {
        Vector3 player{};              // +0x37E4
        std::array<Vector3, 16>* trail = nullptr;  // +0x37FC, a place every 8 or 16 frames
        std::array<bool, 16>* valid = nullptr;     // +0x489A
        uint16_t angle = 0;            // +0x63A, in degrees
        bool searches = false;         // +0x4824
        bool runs = false;             // +0x482C
        bool still = false;            // +0x4820, an event is on
        bool evenFrame = false;        // clips change on odd frames, but always during an event
    };
    // The ring around the partner that starts the search when it is held
    struct Circle {
        bool held = false;             // +0x4828
        Point at{};                    // +0x478C
    };
    struct Model {
        Vector3 body{}, shadow{};
        uint16_t heading = 0;
    };

    // 020A69E4. Eight directions of 45 degrees: 5 for a goal along x, 2 along z, 4 and 7 the other ways.
    static int direction(const RadianTable& table, Vector3 from, Vector3 to) {
        constexpr int half = 22 * 4096 + 2048, step = 45 * 4096;
        constexpr int degrees = int(((int64_t(180 * 4096) << 12) + 0x3243 / 2) / 0x3243);  // 020393E0
        const int angle = fixedProduct(table.direction(to.z - from.z, to.x - from.x), degrees);
        if (angle > -half && angle < half) return 5;
        if (angle > 0) {
            constexpr int clips[] = {3, 2, 1, 4};
            for (int i = 0; i < 3; ++i)
                if (angle < half + (i + 1) * step) return clips[i];
            return 4;
        }
        if (angle > -half - step) return 8;
        if (angle > -half - 2 * step) return 7;
        return angle > -half - 3 * step ? 6 : 4;
    }

    // 020A219C. It walks while the next place is further than two tiles away.
    bool approach(Map& map) {
        if (searching || !(*map.valid)[trail]) return false;
        auto next = (*map.trail)[trail];
        next.y = position.y;
        if (vectorDistance(next, position) > 8192) return true;
        (*map.valid)[trail] = false;
        trail = trail < 15 ? trail + 1 : 0;
        return false;
    }

    // One frame. The host has `random(n)`, `sound(id)`, `stopSound(id)`, `show(clip)`, and
    // `ground(point, up)`, the way to the ground if there is any. `frame` is what the model shows and `size`
    // its scale.
    template <class Host>
    Model update(Map& map, ClipMark frame, int size, Point lift, const RadianTable& table, Host& host) {
        moving = approach(map);
        const Vector3 goal = (*map.valid)[trail] ? (*map.trail)[trail] : map.player;
        if (moving) {
            const int pace = map.runs ? runningPace : walkingPace;
            if (speed < pace) speed += map.runs ? 84 : 42;
            animate(map, goal, frame, table, host);
        } else if (speed > 0) speed -= 135;
        else speed = 0, animate(map, goal, frame, table, host);
        // 020A211C
        if ((map.still || !map.evenFrame) && clip != shown) host.show(clip), shown = clip;

        Vector3 way{goal.x - position.x, goal.y - position.y, goal.z - position.z};
        const int pace = fixedProduct(speed, std::abs(way.y) > 4096 ? 6144 : 4096);  // faster on slopes
        way = normalizedVector(way);
        position = {position.x + fixedProduct(way.x, pace), position.y + fixedProduct(way.y, pace),
                    position.z + fixedProduct(way.z, pace)};
        // 020A1FF4 looks for the ground below, then above.
        if (const auto depth = host.ground(position, false)) position.y += (size >> 2) - *depth;
        else if (const auto height = host.ground(position, true)) position.y += (size >> 2) + *height;

        Model model;
        model.heading = uint16_t(0xFFFF - map.angle * 182);
        model.body = {position.x, position.y + lift.x + (size >> 4), position.z + lift.y};
        model.shadow = {model.body.x, model.body.y + 204, model.body.z - 409};
        return model;
    }

    // 020A2278. The pen on the partner, or R, draws the circle. `pen` is where the pen is held, `at` the
    // partner on the screen, if it is there. The pen beside the partner changes nothing.
    template <class Host>
    void call(std::optional<Point> pen, bool shoulder, std::optional<Point> at, bool searches, Circle& circle, Host& host) const {
        if (speed > 0) return;
        if (pen || shoulder) {
            if (!at) return;
            if (pen && (pen->x < at->x - 12 || pen->x > at->x + 12 || pen->y < at->y - 32 || pen->y > at->y + 16)) return;
            if (!circle.held) host.sound(circleSound);
            circle = {true, *at};
        } else if (!searches) {
            if (circle.held) host.sound(circleEndSound);
            circle.held = false;
        }
    }

private:
    // 020D4354 has one routine for each body.
    template <class Host>
    void animate(const Map& map, Vector3 goal, ClipMark frame, const RadianTable& table, Host& host) {
        const auto& b = PartnerBody::all()[body];
        if (map.searches) {
            const bool starts = !searching;
            if (starts) {
                searching = true;
                if (b.restarts) state = 0;
                host.sound(searchSound);
            }
            if (!starts || !b.waits) search(b, frame);
            return;
        }
        if (searching && b.last && !ends(b, frame)) return;
        if (searching || body == 1) host.stopSound(searchSound);  // the second body never tires of this
        searching = false;
        facing = direction(table, position, goal);
        if (speed > 0) clip = uint16_t(facing + b.walk);
        else stand(b, frame, host);
    }

    void search(const PartnerBody& b, ClipMark frame) {
        if (!b.restarts) return void(clip = b.search[0].clip);
        if (state >= b.search.size() || !b.search[state].clip) return;
        const auto& step = b.search[state];
        clip = step.clip;
        if (step.times > 1 && count >= step.times) state = step.next, count = 0;
        else if (step.times && frame == step.until) {
            if (step.times > 1) ++count;
            else state = step.next, count = 0;
        }
    }

    bool ends(const PartnerBody& b, ClipMark frame) {
        if (state == 1) {
            clip = b.loop;
            if (frame == b.loopMark) state = b.endState;
        } else if (state == b.endState) {
            clip = b.last;
            if (frame == b.lastMark) return clip = b.stand, true;
        } else state = 1;
        return false;
    }

    // The state is the search's too: after an ending it may be one that a body without a third clip never
    // leaves until the next search, and until then it does not move.
    template <class Host>
    void stand(const PartnerBody& b, ClipMark frame, Host& host) {
        if (b.rest == b.fidget) return void(clip = uint16_t(facing));
        if (state == 0) {
            clip = uint16_t(facing + b.rest);
            if (!(frame == b.restMark)) return;
            const auto chance = host.random(20);
            if (chance <= 1) state = 1;
            else if (b.stretch && chance >= 18) state = 2;
        } else if (state == 1) {
            clip = uint16_t(facing + b.fidget);
            if (frame == b.fidgetMark) state = 0;
        } else if (state == 2 && b.stretch) {
            clip = uint16_t(facing + b.stretch);
            if (frame == b.stretchMark) state = 0;
        }
    }
};

} // namespace spectrobes::map
