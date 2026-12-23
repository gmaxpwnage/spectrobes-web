#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"
#include "../graphics/material_fields.hpp"

// The animated screen of `Seq_SelPlanet` (ASUE, ARM9 overlay 1): the planets
// of the Nanairo system turn about the sun, the player turns the system,
// picks a planet and a landing place, and the camera flies there. The object
// of 0x1FC8 bytes sits at the pointer 020D8F0C. planet_selection.hpp covers
// how the screen starts and ends; this file recovers the states between, one
// function at a time.
namespace spectrobes::planet {

// Sums and differences wrap around like the ARM's.
inline int32_t wrapped(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
inline int32_t difference(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }

// One of the ten bodies at object+0x13C, 64 bytes each.
struct Body {
    Vector3 position{};  // +0
    Vector3 centre{};    // +0xC, the centre of the orbit without a parent
    int parent = -1;     // +0x18, the body it circles, if any
    int32_t radius = 0;  // +0x1C
    int32_t size = 0;    // +0x20
    int32_t shownSize = 0; // +0x24, the ship's size on the planet 9 close-up
    int32_t screenX = 0, screenY = 0; // +0x28 and +0x2C, where the body shows on the screen
    uint16_t angle = 0;  // +0x30
    uint16_t tilt = 0, shownSpin = 0, roll = 0; // +0x32, +0x34, +0x36
    uint16_t turning = 0; // +0x38, frames left of a turn of the planet
    int32_t spin = 0;     // +0x3C, the planet's own angle about its axis

    // 020B5C6C. A body with a parent circles the parent's current position, at its height.
    void place(const std::array<Body, 10>& bodies, const AngleTables& angles) {
        const int16_t* pair = angles.sinCos + 2 * (angle >> 4);
        const Vector3 around = parent >= 0 ? bodies[parent].position : centre;
        position.x = wrapped(around.x, fixedProduct(pair[0], radius));
        position.y = around.y;
        position.z = wrapped(around.z, fixedProduct(pair[1], radius));
    }
};

// 020B5728: how the bodies stand when the screen opens. The first is the sun. Bodies 6 and 7 are the moons of 5, and 9
// circles 8, which stands apart from the system. Event 0x269 tips body 9 over.
inline void arrangeBodies(std::array<Body, 10>& bodies, const AngleTables& angles, bool event269) {
    struct Start { int32_t radius; uint16_t angle; int8_t parent; };
    constexpr Start starts[10]{
        {0, 0x3552, -1},           {40 * 4096, 0x3FFC, 0},  {80 * 4096, 0x6388, 0}, {130 * 4096, 0x4718, 0}, {220 * 4096, 0x5C6C, 0},
        {380 * 4096, 0x7FF8, 0},   {4096, 0x4E34, 5},       {4096, 0xCE2C, 5},      {600 * 4096, 0x5550, -1}, {120 * 4096, 0xEA9C, 8},
    };
    for (unsigned i = 0; i < 10; ++i) {
        Body& body = bodies[i];
        body.radius = starts[i].radius, body.angle = starts[i].angle, body.parent = starts[i].parent;
        if (i == 8) body.centre.x = 500 * 4096, body.centre.z = difference(body.centre.z, 280 * 4096);
        body.place(bodies, angles);
        body.roll = i == 4 ? 0x10A2 : 0;
    }
    if (event269) bodies[9].roll = 0x3FFC, bodies[9].tilt = 0x1554;
}

// A sprite of the lower screen, its corner in 16.16 pixels (sprite+0x14).
struct Sprite {
    int32_t x = 0, y = 0;    // +0x14 and +0x18
    uint8_t attributes = 0;  // +0x26, bit 0 hides the sprite for a frame
    static constexpr int32_t hidden = -0xFF0000;
    void hide() { x = y = hidden; }
    int left() const { return x >> 16; }
    int top() const { return y >> 16; }
    bool contains(int px, int py, int width, int height) const {
        return px >= left() && px <= left() + width && py >= top() && py <= top() + height;
    }
};

// Part of the background state of one display engine (main at 020847FC,
// sub at 02084A1C): four layer records of 0x3C bytes whose first word is
// the mode, the scroll of each layer from +0xF0, and records of 0x2C bytes
// from +0x110 whose word at +0x14 asks for the layer to be sent again.
struct Layers {
    std::array<uint32_t, 4> mode{};
    std::array<Point, 4> scroll{};
    std::array<uint32_t, 4> dirty{};

    void scrollTo(unsigned layer, int x, int y) {
        if (mode[layer] >= 1 && mode[layer] <= 4) dirty[layer] = 1;
        scroll[layer] = {x, y};
    }
};

// One point of the flight, object+0x47C, 20 bytes each.
struct Waypoint {
    Vector3 position{};   // +0
    int32_t distance = 0; // +0xC, to the next point
    uint16_t heading = 0; // +0x10, toward the next point
};

// A model of the system's scene, 252 bytes each from object+0x998. Record
// 1 is the ship at its planet, 2 the ship in flight, 3 the sun, 4 to 13
// the ten bodies and 14 follows the flight.
struct Model {
    uint32_t mode = 0;                     // +0
    uint16_t tilt = 0, spin = 0, roll = 0; // +0xA
    std::array<int32_t, 3> scale{};        // +0x10
    Vector3 position{};                    // +0x40
};

// 020D4E70. The story flag that opens each landing place of the seven planets
// (the rows of planet_selection.hpp's places): 0 is always open and 0xFFFF
// is no place at all.
constexpr std::array<std::array<uint16_t, 3>, 7> placeFlags{{
    {172, 238, 0xFFFF}, {0, 0xFFFF, 0xFFFF}, {0, 0xFFFF, 0xFFFF}, {182, 184, 184},
    {194, 200, 200}, {230, 0xFFFF, 0xFFFF}, {228, 0xFFFF, 0xFFFF}}};
// 020D4E18, the same for each of the seven rows. The planet turns a third for each place.
constexpr std::array<uint16_t, 3> placeAngles{0, 21840, 43680};
// The same table read from +4 and +2: where the markers of the places sit around the planet.
constexpr std::array<uint16_t, 3> markerAngles{0, 43680, 21840};
// 020D4DFC. How far the markers circle from the centre of each row's planet.
constexpr std::array<int32_t, 7> markerRadii{0x6333, 0x3000, 0x6CCC, 0xA800, 0x8800, 0x5000, 0x6000};
// 020D4E44. The map location code of each landing place (the table that
// planet_selection.hpp searches), 0xFFFF for none.
constexpr std::array<std::array<uint16_t, 3>, 7> placeNumbers{{
    {12544, 13056, 0xFFFF}, {8448, 0xFFFF, 0xFFFF}, {4352, 0xFFFF, 0xFFFF}, {16904, 16640, 16648},
    {20736, 20992, 21248}, {24832, 0xFFFF, 0xFFFF}, {28928, 0xFFFF, 0xFFFF}}};

// 020BBCBC. The row of places of each body: 0xFFFF for the sun and the two moons.
inline uint16_t rowOf(unsigned body) {
    constexpr uint16_t rows[10] = {0xFFFF, 0, 1, 2, 3, 4, 0xFFFF, 0xFFFF, 6, 5};
    return body < 10 ? rows[body] : 0xFFFF;
}

struct Screen {
    // The sprite pointers at object+0x1CBC, by their slot.
    enum SpriteSlot : unsigned {
        placeMarkers = 11, // +0x2C, one for each landing place
        title = 30,      // +0x78
        nearButton = 31, // +0x7C, shown in the inner view
        farButton = 32,  // +0x80
        planetButton = 33, // +0x84, 48 x 24
        mapButton = 34,  // +0x88
        backButton = 35, // +0x8C, 40 x 24
        extraButton = 36, // +0x90
        cursor = 37,     // +0x94, the hand on Yes or No
        spriteCount = 40
    };
    enum Sound : uint8_t { move = 1, accept = 2, cancel = 3, enter = 5, close = 6 };

    struct Input {
        bool tapped = false; // 0201101C
        int x = 0, y = 0;    // 02010F74
        uint16_t pressed = 0; // 020845FC+6
        bool held = false;    // 02011058
    };
    enum Key : uint16_t { a = 1, b = 2, right = 16, left = 32 };

    struct Host {
        std::function<void(Sound)> sound;  // 0202752C(1, 0, sound)
        std::function<void()> finish;      // 02010A88, the screen ends
        std::function<void()> planFlight;  // 020BA258
        std::function<void()> closeText;   // 020B38E0
        std::function<void()> resetText;   // 020B3B54
        std::function<bool(unsigned)> flag; // 02017344
        std::function<void()> openQuestion; // 020B35F8
        std::function<void()> showQuestion; // 020B3408
        std::function<void()> drawOrbits;   // 020BDE90
        std::function<void()> closePlaces;  // 020B387C
        std::function<void()> showName;     // 020B3F30, the name of the focused planet
        std::function<void()> hideName;     // 020B3EA8
        std::function<void()> showPlanets;  // 020B39BC
        std::function<void()> enterText;    // 020B36F0
        std::function<void()> placesText;   // 020B3E0C
        std::function<Point(Vector3)> project; // 0202EC4C, a point to the screen
        std::function<void(unsigned, unsigned)> fadeModel; // 0202EF04, a body's model to an alpha
        std::function<uint16_t(uint16_t)> random;          // 02007A88, below a limit
        std::function<void()> alignBeacon;                 // 020B5968: Screen::alignBeacon
        std::function<void(unsigned, unsigned)> materialAlpha; // 020B46BC
        std::function<void(unsigned)> stopSound;           // 0202751C(0, sound)
        std::function<uint16_t()> event;                   // 0201715C, the story event
    };

    // 020B4F0C
    static bool placeOpen(unsigned row, unsigned place, const std::function<bool(unsigned)>& flag) {
        const uint16_t needed = placeFlags[row][place];
        if (needed == 0xFFFF) return false;
        return !needed || flag(needed);
    }
    // 020BB148. Rows 3 and 4 have three places, rows 0 and 1 two, the others one.
    static bool placeAvailable(unsigned row, unsigned place, const std::function<bool(unsigned)>& flag) {
        constexpr unsigned counts[7] = {2, 2, 1, 3, 3, 1, 1};
        return row < 7 && place < counts[row] && placeOpen(row, place, flag);
    }
    // 020B4E68. A planet opens with any of its places, but row 6 closes again
    // once flag 230 is set without flag 238.
    static bool planetOpen(unsigned row, const std::function<bool(unsigned)>& flag) {
        if (row == 0xFFFF) return false;
        bool open = false;
        for (unsigned place = 0; place < 3; ++place) {
            const uint16_t needed = placeFlags[row][place];
            if (!needed) open = true;
            if (needed == 0xFFFF) break;
            if (flag(needed)) open = true;
        }
        if (row == 6 && flag(230) && !flag(238)) open = false;
        return open;
    }

    std::array<Body, 10> bodies{};
    std::array<Model, 15> models{};
    Model& bodyModel(unsigned body) { return models[4 + body]; }
    Model& shipModel() { return models[1]; }
    std::array<Waypoint, 65> path{};
    std::array<Sprite, spriteCount> sprites{};
    uint16_t state = 0;       // +0x1F96
    uint16_t timer = 0;       // +0x1F94
    uint16_t focused = 0;     // +0x1F98, the body the camera looks at
    uint16_t target = 0;      // +0x1F9A, the body of the chosen landing place
    uint16_t chosen = 0;      // +0x1F9C, the chosen landing place
    uint16_t current = 0;     // +0x1F9E, the landing place the player came from
    uint16_t slide = 0;       // +0x1FB4, frames left for the buttons to slide
    uint16_t busy = 0;        // +0x1FB6
    uint16_t blinks = 0, blinkTimer = 0; // +0x1FAE and +0x1FB0
    uint8_t blinkOn = 0;    // +0x1FC3
    int32_t yes = 0;          // +0x1F74, the question's cursor is on Yes
    int32_t flightLength = 0; // +0x1F78
    int32_t field1F6C = 0;
    int32_t dragging = 0;     // +0x1F50
    Point pen{}, previousPen{}; // +0x1EA0 and +0x1EA8
    uint16_t row = 0;         // +0x1FA4, the row of places of the focused planet
    uint8_t place = 0;        // +0x1FC5, the landing place that faces the camera
    uint8_t spinBack = 0;     // +0x1FC6
    // +0x1EB0: the player's ship, which circles the planet it is at; its
    // shownSpin (+0x1EE4) is the way it faces.
    Body ship{};
    std::array<Body, 3> markers{}; // +0x3BC, +0x3FC, +0x43C: the landing places on the focused planet
    static constexpr int besideShip = 100;  // the beacon's parent in the game
    Body beacon{};            // +0x1EF0, whose position model 14 takes when a flight starts
    Vector3 eye{}, look{};    // +0x74 and +0x80, the camera of the system
    uint8_t phase = 0;        // +0x1FC2
    int32_t field1F54 = 0;
    uint16_t field1FBC = 0, field1F90 = 0, field1F92 = 0;
    uint16_t fade = 0;        // +0x1FBE, the alpha of the other bodies on arrival
    uint16_t field1FA0 = 0;
    std::array<int32_t, 3> field1F30{}; // +0x1F30
    std::array<int32_t, 3> shake{};     // +0x1F3C, the ship's offset while it lands
    int32_t shaking = 0, field1F4C = 0, field1F88 = 0; // +0x1F48, +0x1F4C, +0x1F88
    uint16_t field1F8C = 0, field1F8E = 0, field1FA2 = 0;
    uint16_t previousRowAtShip = 0; // +0x1FA6
    uint16_t story = 0;       // +0x1FAA, the story event that the screen leaves for
    int32_t soundStarted = 0; // +0x1F70
    uint8_t orbitGlow = 0;    // +0x1FC0, the orbits' green and blue, 0 to 31
    uint8_t orbitFading = 0;  // +0x1FC1, set while the glow falls
    uint32_t glowA = 0, glowB = 0;      // +0x1B60 and +0x1B7C, bit 0 runs one of the late ship's two clips
    uint16_t flightFrame = 0; // +0x1FB8
    uint16_t progress = 0;    // +0x1FBA, the point of the path that the flight has reached
    int32_t panelTop = 0, panelBottom = 0; // +0x1F7C and +0x1F80, how far the panel's layers are scrolled
    uint16_t previousRow = 0; // +0x1FA8
    uint16_t hold = 0;        // +0x1FAC, 180 when a planet is picked, 0 on a zoom
    int32_t innerView = 0;    // +0x1F68, the camera on the inner planets; the buttons in slots 31 and 32 switch it
    int32_t field1F5C = 0, field1F60 = 0, field1F84 = 0;
    std::array<uint16_t, 3> cameraAngles{}; // +0x36

    // 02038CEC builds a turn about Y from sine table entry `entry`, and
    // 02023954 multiplies the row vector by it, rounding each product.
    static Vector3 turnAboutY(Vector3 v, const AngleTables& angles, unsigned entry) {
        const int sine = angles.sinCos[2 * entry], cosine = angles.sinCos[2 * entry + 1];
        return {wrapped(wrapped(fixedProduct(cosine, v.x), fixedProduct(0, v.y)), fixedProduct(sine, v.z)),
                wrapped(wrapped(fixedProduct(0, v.x), fixedProduct(4096, v.y)), fixedProduct(0, v.z)),
                wrapped(wrapped(fixedProduct(-sine, v.x), fixedProduct(0, v.y)), fixedProduct(cosine, v.z))};
    }

    // 020BE080. Half the frames left, at least one.
    static int halfFrames(uint16_t frames) { return std::max(frames >> 1, 1); }

    // 020B92F4. The buttons slide toward their places in the layout, each
    // covering its distance divided by half the frames left.
    void slideButtons(unsigned layout) {
        auto toward = [&](unsigned slot, int32_t x) {
            auto& sprite = sprites[slot];
            sprite.x = wrapped(sprite.x, difference(x, sprite.x) / halfFrames(slide));
        };
        constexpr int32_t left = 208 << 16, right = 464 << 16;
        switch (layout) {
        case 0: // the planet: the map and planet buttons in view
            toward(backButton, right), toward(extraButton, right), toward(planetButton, left), toward(mapButton, left);
            toward(title, 0);
            break;
        case 1: // the landing places: the back buttons in view
            toward(backButton, left), toward(extraButton, left), toward(planetButton, right), toward(mapButton, right);
            toward(title, 0);
            break;
        case 2: // all away, the title too
            for (unsigned slot : {backButton, extraButton, planetButton, mapButton}) toward(slot, right);
            toward(title, -(256 << 16));
            break;
        case 3:
            for (unsigned slot : {backButton, extraButton, planetButton, mapButton}) toward(slot, right);
            break;
        }
        if (slide) --slide;
    }

    // 020BDD64
    void resetBlink() { blinkOn = 0, blinkTimer = 0, blinks = 0; }

    // 020BDD00. The sprite is hidden every other four frames.
    void blink(Sprite& sprite) {
        if (blinkOn) sprite.attributes |= 1;
        if (blinkTimer >= 4) {
            blinkTimer = 0;
            blinkOn ^= 1;
            if (!blinkOn) ++blinks;
        } else {
            ++blinkTimer;
        }
    }

    // 020BDCB4. The chosen place blinks five times; then the question opens.
    void blinkChosen(const Host& host) {
        blink(sprites[placeMarkers + chosen]);
        if (blinks < 5) return;
        state = 6;
        host.openQuestion();
        host.showQuestion();
    }

    // 020BDE4C and 020BDE08. The screen's brightness, 02084798+0x60, from
    // -16 (black) to 16 (white). Each step goes one toward black or back to
    // normal and says whether it moved.
    static bool darken(int32_t& brightness) {
        if (brightness <= -16) return false;
        brightness = std::clamp(brightness - 1, -16, 16);
        return true;
    }
    static bool lighten(int32_t& brightness) {
        if (brightness >= 0) return false;
        brightness = std::clamp(brightness + 1, -16, 16);
        return true;
    }

    // 020BB224. The camera closes in on the focused planet while the screen
    // darkens; row 4 stays further away. When the timer is out, phase 0 shows
    // the text, phase 3 lightens the screen and then brings the panel in.
    void zoomIn(int32_t& brightness, Layers& top, Layers& bottom, const Host& host) {
        const Body& body = bodies[focused];
        const int32_t back = row == 4 ? 0x8000 : 0;
        auto approach = [&](int32_t& value, int32_t goal) {
            value = wrapped(value, difference(goal, value) / halfFrames(timer));
        };
        approach(look.x, body.position.x);
        approach(look.y, wrapped(body.position.y, -20480));
        approach(look.z, body.position.z);
        approach(eye.x, body.position.x);
        approach(eye.y, wrapped(body.position.y, 20480));
        approach(eye.z, wrapped(wrapped(wrapped(back, body.position.z), fixedProduct(body.size, 0x2000)), 61440));
        for (auto& value : shipModel().scale) approach(value, 1024);
        models[3].mode = 4;
        if (timer) {
            --timer;
            darken(brightness);
            return;
        }
        switch (phase) {
        case 0:
            phase = 1;
            host.resetText();
            busy = 32;
            break;
        case 3:
            lighten(brightness);
            if (!brightness) slidePanel(true, top, bottom);
            break;
        case 6:
            phase = 0;
            busy = 32;
            break;
        }
    }

    // 020BA9F8. While the place on planet 5 is not the first, the camera
    // keeps turning with it until flag 206 is set.
    void turnWithPlanet(const Host& host) {
        if (focused == 5 && current && !host.flag(206)) ship.shownSpin = uint16_t(ship.shownSpin + 182);
    }

    // 020BAA7C. Moons 6 and 7 circle on their own once flag 194 is set, until flag 206.
    void orbitMoons(const Host& host) {
        if (!host.flag(194) || host.flag(206)) return;
        for (unsigned moon : {6u, 7u}) {
            bodies[moon].shownSpin = uint16_t(bodies[moon].shownSpin + 182);
            bodyModel(moon).spin = uint16_t(bodyModel(moon).spin + 182);
        }
    }

    // 020B9C90. The ship turns toward the focused body.
    void aimAtFocused(const AngleTables& angles) {
        const auto& body = bodies[focused];
        ship.shownSpin = angles.direction(difference(body.position.x, ship.position.x),
                                          difference(body.position.z, ship.position.z));
        shipModel().spin = ship.shownSpin;
    }

    // 020B97C4, the input of state 6: shall the player fly to the chosen place?
    // Yes sits at (64, 154) and No at (152, 154), each 32 x 26. A tap on the
    // answer that the cursor is not on only moves the cursor there.
    void departureQuestion(const Input& input, const AngleTables& angles, const Host& host) {
        auto back = [&] {
            state = 3;
            resetBlink();
            host.sound(accept);
            busy = 32;
            yes = 0;
            sprites[cursor].hide();
        };
        auto answerNo = [&](bool tapped) {
            host.closeText();
            if (tapped) host.resetText();
            host.sound(cancel);
            dragging = 0;
            state = 2;
            busy = 32;
            sprites[cursor].hide();
        };
        auto answerYes = [&] {
            field1F6C = 0;
            if (focused == target) {
                if (chosen == current) {
                    // The same place: nothing to fly to.
                    state = 44;
                    host.finish();
                } else {
                    state = 7, timer = 64, slide = 32, busy = 32;
                    host.sound(accept);
                }
            } else {
                flightLength = vectorDistance(bodies[focused].position, bodies[target].position) >= 2048000 ? 64 : 32;
                host.planFlight();
                state = 7, timer = 64, slide = 32, busy = 32;
                aimAtFocused(angles);
                host.sound(accept);
            }
            sprites[cursor].hide();
        };
        if (input.tapped) {
            if (input.x >= 64 && input.x <= 96 && input.y >= 154 && input.y <= 180) {
                if (yes) answerYes();
                else yes = 1, host.sound(move);
            }
            if (input.x >= 152 && input.x <= 184 && input.y >= 154 && input.y <= 180) {
                if (!yes) answerNo(true);
                else yes = 0, host.sound(move);
            }
            if (sprites[planetButton].contains(input.x, input.y, 48, 24)) back();
        }
        if (input.pressed & left) yes = 1, host.sound(move);
        if (input.pressed & right) yes = 0, host.sound(move);
        if (input.pressed & a) {
            if (yes) answerYes();
            else answerNo(false);
        }
        if (input.pressed & b) back();
    }

    // Follows the pen while it is held; returns how far it moved to the right.
    int followPen(const Input& input) {
        previousPen = pen;
        if (!input.held) {
            dragging = 0;
            return 0;
        }
        if (!dragging) previousPen = pen = {input.x, input.y}, dragging = 1;
        else pen = {input.x, input.y};
        return difference(pen.x, previousPen.x);
    }

    // 020BAD8C. A stroke of ten pixels turns the focused planet to its next
    // landing place to the left or right, skipping closed places. The planet
    // turns over 32 frames, or 128 when it has a full turn or more to go.
    void turnPlanet(const Input& input, const Host& host) {
        const int moved = followPen(input);
        Body& body = bodies[focused];
        Model& view = bodyModel(focused);
        if (input.held) {
            view.roll = body.roll;
            view.tilt = body.tilt;
            if (!body.turning) {
                auto farAway = [&] {
                    int32_t distance = difference(body.spin, placeAngles[place]);
                    if (distance < 0) distance = int32_t(0u - uint32_t(distance));
                    if (distance >= 65536) body.turning = 128;
                };
                if (moved >= 10) {
                    slide = 32, body.turning = 32;
                    if (place < 2) {
                        ++place;
                        if (!placeAvailable(row, place, host.flag)) {
                            place = 0;
                            body.spin = wrapped(body.spin, -65536);
                            farAway();
                        }
                    } else {
                        body.spin = wrapped(body.spin, -65536);
                        place = 0;
                    }
                }
                if (moved <= -10) {
                    slide = 32, body.turning = 32;
                    if (place) {
                        --place;
                    } else {
                        // Down from the last place to the first one that is open. With
                        // none open the cartridge would search for ever.
                        place = 2;
                        for (unsigned tries = 0; tries < 256 && !placeAvailable(row, place, host.flag); ++tries) --place;
                        body.spin = wrapped(body.spin, 65536);
                        farAway();
                    }
                }
            }
        }
        if (body.turning) {
            body.spin = wrapped(body.spin, difference(placeAngles[place], body.spin) / std::max<int>(body.turning, 1));
            body.shownSpin = uint16_t(body.spin);
            view.spin = uint16_t(body.spin);
            if (body.turning == 1) slide = 32;
            --body.turning;
        }
    }

    // 020BAB04, instead of turnPlanet while body 5 is focused: a stroke turns
    // that planet once around, and its moons 6 and 7 circle it the same way
    // while it turns, unless flag 194 is set without flag 206.
    void spinPlanet(const Input& input, const Host& host) {
        const int moved = followPen(input);
        Body& body = bodies[5];
        if (input.held) {
            bodyModel(5).roll = body.roll;
            bodyModel(5).tilt = body.tilt;
            if (!body.turning) {
                if (moved >= 10) slide = 32, body.spin = wrapped(body.spin, -65536), body.turning = 128, spinBack = 0;
                if (moved <= -10) slide = 32, body.spin = wrapped(body.spin, 65536), body.turning = 128, spinBack = 1;
            }
        }
        if (!body.turning) return;
        body.spin = wrapped(body.spin, int32_t(0u - uint32_t(body.spin)) / std::max<int>(body.turning, 1));
        body.shownSpin = uint16_t(body.spin);
        bodyModel(5).spin = uint16_t(body.spin);
        if (!host.flag(194) || host.flag(206)) {
            const uint16_t step = spinBack ? uint16_t(-512) : 512;
            for (unsigned moon : {6u, 7u}) {
                bodies[moon].shownSpin = uint16_t(bodies[moon].shownSpin + step);
                bodyModel(moon).spin = uint16_t(bodyModel(moon).spin + step);
            }
        }
        if (body.turning == 1) slide = 32;
        --body.turning;
    }

    // 020BA8D0. A tap on one of the three place buttons (slots 0 to 2, 12 x
    // 12) or their labels (slots 11 to 13, 52 x 20) chooses that place if the
    // row has one there. Returns whether the tap hit.
    bool placeTap(const Input& input, const Host& host) {
        if (!input.tapped) return false;
        auto within = [&](const Sprite& sprite, int width, int height) {
            return input.x >= sprite.left() - 2 && input.x <= sprite.left() + width &&
                   input.y >= sprite.top() - 2 && input.y <= sprite.top() + height;
        };
        for (unsigned i = 0; i < 3; ++i) {
            if (!within(sprites[i], 10, 10) && !within(sprites[placeMarkers + i], 50, 18)) continue;
            if (placeNumbers[row][i] != 0xFFFF) chosen = uint16_t(i);
            host.sound(move);
            return true;
        }
        return false;
    }

    // 020BBD34
    void takeRow() {
        previousRow = row;
        const uint16_t next = rowOf(focused);
        if (next != 0xFFFF) row = next;
    }

    // 020BBDCC. The markers circle the focused planet at the row's radius;
    // planet 5 has the last two on its moons 7 and 6. When the ship is at
    // the focused planet it circles there too, at its own place. Setting the
    // parent (020B5948) places the body at once, still at its old angle.
    void placeMarkersAround(const AngleTables& angles) {
        auto set = [&](Body& body, int32_t radius, int parent, uint16_t angle) {
            body.radius = radius, body.parent = parent;
            body.place(bodies, angles);
            body.angle = angle;
        };
        const int32_t radius = markerRadii[row];
        if (row == 4) {
            set(markers[0], radius, focused, markerAngles[0]);
            set(markers[1], 0xD000, 7, 0xC0AA);
            set(markers[2], 0xD000, 6, 0x3FFC);
        } else {
            for (unsigned i = 0; i < 3; ++i) set(markers[i], radius, focused, markerAngles[i]);
        }
        if (focused != target) return;
        if (row == 4) {
            switch (current) {
            case 0: set(ship, radius + 4096, focused, markerAngles[0]); break;
            case 1: set(ship, 65536, 7, 0xC0AA), ship.shownSpin = 0; break;
            case 2: set(ship, 65536, 6, 0x3FFC), ship.shownSpin = 0x7FF8; break;
            }
        } else if (current < 3) {
            set(ship, radius + 8192, focused, markerAngles[current]);
        }
    }

    // 020BBB00. A tap within 16 x 8 of a body's place on the screen focuses
    // it if its planet is open (a moon focuses planet 5). Otherwise the zoom
    // buttons switch between the near and far views.
    void planetTap(const Input& input, const AngleTables& angles, const Host& host) {
        if (!input.tapped) return;
        for (unsigned i = 0; i < 10; ++i) {
            const Body& body = bodies[i];
            if (input.x < body.screenX - 16 || input.x > body.screenX + 16) continue;
            if (input.y < body.screenY - 8 || input.y > body.screenY + 8) continue;
            if (!planetOpen(rowOf(i), host.flag)) continue;
            hold = 180;
            focused = uint16_t(i == 6 || i == 7 ? 5 : i);
            takeRow();
            placeMarkersAround(angles);
            host.showName();
            host.sound(move);
            return;
        }
        if (innerView) {
            const Sprite& button = sprites[nearButton];
            if (input.x < button.left() || input.y > button.top() + 32) return;
        } else {
            const Sprite& button = sprites[farButton];
            if (input.x > button.left() + 32 || input.y < button.top()) return;
        }
        innerView = !innerView;
        timer = 64;
        hold = 0;
        host.sound(move);
    }

    // 020BA264 (through 020BA258). The flight from the planet the ship is at
    // to the focused one is a cubic Bezier curve of flightLength points. Each
    // control point lies half the distance toward the other end, turned
    // about the vertical by a fixed angle (sine table entries 3753 and 1137).
    // The last point is the focused planet itself, and each point but the
    // last gets the distance and heading to the next.
    void planFlight(const AngleTables& angles) {
        const Vector3 from = bodies[target].position, to = bodies[focused].position;
        auto minus = [](Vector3 a, Vector3 b) { return Vector3{difference(a.x, b.x), difference(a.y, b.y), difference(a.z, b.z)}; };
        auto plus = [](Vector3 a, Vector3 b) { return Vector3{wrapped(a.x, b.x), wrapped(a.y, b.y), wrapped(a.z, b.z)}; };
        auto control = [&](Vector3 start, Vector3 end, unsigned entry) {
            const Vector3 toward = minus(end, start);
            const int half = vectorDistance(toward, {0, 0, 0}) / 2;
            Vector3 v = normalizedVector(toward);
            v = {fixedProduct(v.x, half), fixedProduct(v.y, half), fixedProduct(v.z, half)};
            return plus(start, turnAboutY(v, angles, entry));
        };
        const Vector3 first = control(from, to, 3753), second = control(to, from, 1137);
        const uint32_t count = uint32_t(flightLength);
        const int32_t step = int32_t(4096u / count);
        auto sum = [](int a, int b, int c, int d) { return wrapped(wrapped(wrapped(a, b), c), d); };
        unsigned index = 0;
        for (int32_t t = 0; t < 4096; t = wrapped(t, step), ++index) {
            const int u = 4096 - t;
            const int uu = fixedProduct(u, u), tt = fixedProduct(t, t);
            const int b0 = fixedProduct(uu, u);
            const int b1 = fixedProduct(fixedProduct(t, 12288), uu);
            const int b2 = fixedProduct(fixedProduct(tt, 12288), u);
            const int b3 = fixedProduct(tt, t);
            auto blend = [&](int32_t Vector3::*axis) {
                return sum(fixedProduct(b0, from.*axis), fixedProduct(b1, first.*axis),
                           fixedProduct(b2, second.*axis), fixedProduct(b3, to.*axis));
            };
            path[index].position = {blend(&Vector3::x), blend(&Vector3::y), blend(&Vector3::z)};
        }
        path[count - 1].position = to;
        for (uint32_t i = 0; i + 1 < count; ++i) {
            const Vector3 here = path[i].position, next = path[i + 1].position;
            path[i].heading = angles.direction(difference(next.z, here.z), difference(next.x, here.x));
            path[i].distance = vectorDistance(next, here);
        }
    }

    // The end of 020B9CDC, which otherwise draws the path ahead of the ship
    // (or behind it) as a trail of quads. The ship moves on one point every
    // third frame on a flight of 32 points, every other frame on one of 64.
    void advanceFlight() {
        ++flightFrame;
        if (flightFrame <= (flightLength == 32 ? 2 : 1)) return;
        flightFrame = 0;
        if (progress < uint32_t(flightLength - 1)) ++progress;
    }

    // 020B9CDC. The trail of the flight, drawn straight into the geometry
    // engine: `write` gets each register and value. While flying, the trail
    // covers the points the ship has passed, ending in an arrow; otherwise
    // the points still to come. Each point is a quad stretched to the
    // point's distance, coloured from red-blue toward red-green, under the
    // camera (the 4x3 matrix at 0208CFBC, loaded by 0203BBD0) moved to the
    // point and turned to its heading (0203C280). The quad's far corner
    // turns by the change of heading from the point before. Then the flight
    // moves on (advanceFlight).
    void drawTrail(bool flying, const std::array<int32_t, 12>& camera, const AngleTables& angles,
                   const std::function<void(uint32_t, uint32_t)>& write) {
        constexpr uint32_t fifo = 0x04000400, push = 0x04000444, pop = 0x04000448, multiply3x3 = 0x04000468,
                           scale = 0x0400046C, translate = 0x04000470, colour = 0x04000480, vertex = 0x0400048C,
                           polygon = 0x040004A4, begin = 0x04000500, end = 0x04000504;
        write(polygon, 0x3F1E00C1);
        auto point = [&](unsigned i, bool arrow) {
            Vector3 corner{0, 0, 8192};
            write(push, 0);
            write(fifo, 0x17);
            for (int32_t value : camera) write(fifo, uint32_t(value));
            const Waypoint& at = path[i];
            write(translate, uint32_t(at.position.x));
            write(translate, uint32_t(at.position.y));
            write(translate, uint32_t(at.position.z));
            const unsigned entry = ((65536 - at.heading) & 0xFFFF) >> 4;
            const int32_t sine = angles.sinCos[2 * entry], cosine = angles.sinCos[2 * entry + 1];
            for (int32_t value : {cosine, 0, -sine, 0, 4096, 0, sine, 0, cosine}) write(multiply3x3, uint32_t(value));
            if (i > 0) corner = turnAboutY(corner, angles, ((at.heading - path[i - 1].heading) & 0xFFFF) >> 4);
            if (arrow) {
                for (uint32_t value : {24576u, 8192u, 8192u}) write(scale, value);
                write(begin, 0);
                for (uint32_t value : {0u, 61440u, 0u, 12288u, 4096u, 4096u}) write(vertex, value);
                write(end, 0);
            } else {
                write(scale, uint32_t(at.distance));
                write(scale, 8192);
                write(scale, 8192);
                write(begin, 1);
                write(colour, (32 * i | 31 | uint32_t(31 - int(i)) << 10) & 0xFFFF);
                write(vertex, 0);
                write(vertex, 0);
                write(vertex, (uint32_t(corner.x) & 0xFFFF) | uint32_t(corner.y) << 16);
                write(vertex, uint32_t(corner.z) & 0xFFFF);
                for (uint32_t value : {4096u, 8192u, 4096u, 0u}) write(vertex, value);
                write(end, 0);
            }
            write(pop, 1);
        };
        if (flying) {
            for (unsigned i = 0; i < progress; ++i) point(i, i + 1 == progress);
        } else {
            for (unsigned i = progress; i < uint32_t(flightLength - 1); ++i) point(i, false);
        }
        advanceFlight();
    }

    // 020BDE90. The orbits of the ten bodies, drawn straight into the
    // geometry engine as 64 thin triangles each around the parent's place
    // (or the body's centre), scaled to the body's radius, under the camera
    // (0208CFBC). Their colour is white-blue with green and red at the glow,
    // which rises to 31 and falls back to 0 in turn.
    void drawOrbits(const std::array<int32_t, 12>& camera, const AngleTables& angles,
                    const std::function<void(uint32_t, uint32_t)>& write) {
        constexpr uint32_t fifo = 0x04000400, push = 0x04000444, pop = 0x04000448, scale = 0x0400046C,
                           translate = 0x04000470, colour = 0x04000480, vertex = 0x0400048C, polygon = 0x040004A4,
                           begin = 0x04000500, end = 0x04000504;
        const auto table = [&](unsigned index) { return uint32_t(uint16_t(angles.sinCos[index])); };
        for (const Body& body : bodies) {
            write(push, 0);
            write(fifo, 0x17);
            for (int32_t value : camera) write(fifo, uint32_t(value));
            const Vector3 at = body.parent >= 0 ? bodies[unsigned(body.parent)].position : body.centre;
            for (int32_t value : {at.x, at.y, at.z}) write(translate, uint32_t(value));
            for (int i = 0; i < 3; ++i) write(scale, uint32_t(body.radius));
            write(polygon, 0x3F1000D0);
            write(begin, 0);
            uint16_t from = 0, to = 1024;
            for (int segment = 0; segment < 64; ++segment) {
                write(colour, (orbitGlow | orbitGlow << 5 | 0x7C00) & 0xFFFF);
                write(vertex, table(2 * (from >> 4)));
                write(vertex, table(2 * (from >> 4) + 1));
                for (int twice = 0; twice < 2; ++twice) {
                    write(vertex, table(2 * (to >> 4)));
                    write(vertex, table(2 * (to >> 4) + 1));
                }
                from = uint16_t(from + 1024), to = uint16_t(to + 1024);
            }
            write(end, 0);
            write(pop, 1);
        }
        if (!orbitFading) {
            if (orbitGlow < 31) ++orbitGlow;
            else orbitFading = 1;
        } else if (orbitGlow) {
            --orbitGlow;
        } else {
            orbitFading = 0;
        }
    }

    // 020BB520. The panel slides in or out: nine sprites move toward their
    // places and the panel's layers on both screens scroll toward 0 or away,
    // each covering the distance left over half the frames left.
    void slidePanel(bool in, Layers& top, Layers& bottom) {
        struct Target { unsigned slot; int shown, hidden; };
        constexpr Target targets[] = {{19, 192, 447}, {20, 186, 441}, {23, 8, -247}, {24, 28, -227}, {25, 48, -207},
                                      {26, 68, -187}, {27, 20, -235}, {28, 0, -255}, {29, 180, 435}};
        auto approach = [&](int32_t& value, int32_t goal) {
            value = wrapped(value, difference(goal, value) / halfFrames(busy));
        };
        for (const auto& target : targets)
            approach(sprites[target.slot].x, int32_t(uint32_t(in ? target.shown : target.hidden) << 16));
        approach(panelTop, in ? 0 : -(255 << 12));
        approach(panelBottom, in ? 0 : -(255 << 12));
        top.scrollTo(1, 0, panelTop);
        top.scrollTo(2, 0, panelTop);
        bottom.scrollTo(0, 0, panelBottom);
        bottom.scrollTo(1, 0, panelBottom);
        if (busy) --busy;
    }

    using Matrix = std::array<std::array<int32_t, 4>, 4>;

    // 02038CC8, 02038CEC and 02038D10: turns about X, Y and Z from a sine
    // table entry, as 4x4 matrices of 4096ths.
    static Matrix turnMatrix(unsigned axis, const AngleTables& angles, unsigned entry) {
        const int32_t s = angles.sinCos[2 * entry], c = angles.sinCos[2 * entry + 1];
        if (axis == 0) return {{{4096, 0, 0, 0}, {0, c, s, 0}, {0, -s, c, 0}, {0, 0, 0, 4096}}};
        if (axis == 1) return {{{c, 0, -s, 0}, {0, 4096, 0, 0}, {s, 0, c, 0}, {0, 0, 0, 4096}}};
        return {{{c, s, 0, 0}, {-s, c, 0, 0}, {0, 0, 4096, 0}, {0, 0, 0, 4096}}};
    }

    // 02038D34. The product of two 4x4 matrices, each entry's 64-bit sum shifted down by 12.
    static Matrix multiply(const Matrix& a, const Matrix& b) {
        Matrix out{};
        for (unsigned i = 0; i < 4; ++i)
            for (unsigned j = 0; j < 4; ++j) {
                uint64_t sum = 0;
                for (unsigned k = 0; k < 4; ++k) sum += uint64_t(int64_t(a[i][k]) * b[k][j]);
                out[i][j] = int32_t(uint32_t(sum >> 12));
            }
        return out;
    }

    // 020B5AB8. A marker or the ship on the surface of its planet: (0, 0,
    // 4096) turned by the planet's roll about Z, then the body's angle plus
    // the planet's shown spin about Y, then the body's tilt about X, and
    // scaled to the body's radius from the planet's centre (02023954
    // rounds each product).
    void placeOnSurface(Body& body, const AngleTables& angles) const {
        if (body.parent < 0) return;
        const Body& planet = bodies[unsigned(body.parent)];
        const Matrix roll = turnMatrix(2, angles, planet.roll >> 4);
        const Matrix turn = turnMatrix(1, angles, uint16_t(body.angle + planet.shownSpin) >> 4);
        const Matrix tilt = turnMatrix(0, angles, body.tilt >> 4);
        const Matrix m = multiply(tilt, multiply(turn, roll));
        const Vector3 out = transform({0, 0, 4096}, m);
        body.position = {wrapped(planet.position.x, fixedProduct(out.x, body.radius)),
                         wrapped(planet.position.y, fixedProduct(out.y, body.radius)),
                         wrapped(planet.position.z, fixedProduct(out.z, body.radius))};
    }

    // 02039058. Each of the first three rows scaled by its own factor, truncating.
    static Matrix scaleRows(Matrix m, const std::array<int32_t, 3>& factors) {
        for (unsigned i = 0; i < 3; ++i)
            for (auto& value : m[i]) value = int32_t(uint32_t(uint64_t(int64_t(value) * factors[i]) >> 12));
        return m;
    }

    // 02023954. The row vector times the matrix's 3x3 part, rounding each product.
    static Vector3 transform(const Vector3& v, const Matrix& m) {
        Vector3 out{};
        int32_t* coordinates[3] = {&out.x, &out.y, &out.z};
        for (unsigned j = 0; j < 3; ++j)
            *coordinates[j] = wrapped(wrapped(fixedProduct(v.x, m[0][j]), fixedProduct(v.y, m[1][j])),
                                      fixedProduct(v.z, m[2][j]));
        return out;
    }

    // 020B5968. The beacon follows the ship's model on its planet: its
    // centre (+0xC) is turned by the planet's roll about Z with each row
    // scaled by model 2's size, then by the beacon's angle plus the
    // planet's shown spin about Y, and set from the planet's place. The
    // game's alignBeacon callback runs this.
    void alignBeacon(const AngleTables& angles) {
        if (beacon.parent < 0) return;
        const Body& planet = beacon.parent == besideShip ? ship : bodies[unsigned(beacon.parent)];
        const Matrix roll = scaleRows(turnMatrix(2, angles, planet.roll >> 4), models[2].scale);
        const Matrix turn = turnMatrix(1, angles, uint16_t(beacon.angle + planet.shownSpin) >> 4);
        const Vector3 v = transform(transform(beacon.centre, roll), turn);
        beacon.position = {wrapped(planet.position.x, v.x), wrapped(planet.position.y, v.y),
                           wrapped(planet.position.z, v.z)};
    }

    // 020BD804. Each place's dot (sprite 0 to 2) and label (sprite 11 to
    // 13) follow its marker on the screen. Then 020BD958 hides those of a
    // place that is closed, and of one on the far side of its planet (the
    // marker's offset from the planet against the line of sight, 0203987C)
    // unless it has no place number. The game always gives the markers a
    // planet.
    void placeLabels(const Host& host) {
        for (unsigned k = 0; k < 3; ++k) {
            const Point at = host.project(markers[k].position);
            sprites[k].x = int32_t(uint32_t(at.x - 4) << 16);
            sprites[k].y = int32_t(uint32_t(at.y - 4) << 16);
            sprites[placeMarkers + k].x = int32_t(uint32_t(at.x + 4) << 16);
            sprites[placeMarkers + k].y = int32_t(uint32_t(at.y - 20) << 16);
        }
        const Vector3 sight{difference(look.x, eye.x), difference(look.y, eye.y), difference(look.z, eye.z)};
        for (unsigned k = 0; k < 3; ++k) {
            const Body& marker = markers[k];
            const Vector3 centre = marker.parent >= 0 ? bodies[unsigned(marker.parent)].position : Vector3{};
            const Vector3 offset{difference(marker.position.x, centre.x), difference(marker.position.y, centre.y),
                                 difference(marker.position.z, centre.z)};
            const uint64_t sum = uint64_t(int64_t(offset.x) * sight.x) + uint64_t(int64_t(offset.y) * sight.y) +
                                 uint64_t(int64_t(offset.z) * sight.z) + 2048;
            const bool facing = int32_t(uint32_t(sum >> 12)) < 0;
            if (placeOpen(row, k, host.flag) && facing && placeNumbers[row][k] != 0xFFFF) continue;
            sprites[k].hide();
            sprites[placeMarkers + k].hide();
        }
    }

    // Marker 0 to 2, or 3 for the ship.
    void onSurface(unsigned which, const AngleTables& angles) {
        placeOnSurface(which < 3 ? markers[which] : ship, angles);
    }

    // The models of the markers and, when it is at the focused planet, the
    // ship, which turns with planet 5.
    void showMarkers(const AngleTables& angles, const Host& host) {
        for (unsigned i = 0; i < 3; ++i) onSurface(i, angles);
        if (target != focused) return;
        onSurface(3, angles);
        turnWithPlanet(host);
        shipModel().spin = ship.shownSpin;
    }

    void placeBodies(const AngleTables& angles) {
        for (auto& body : bodies) body.place(bodies, angles);
    }

    // State 2 (020B8ED4): the focused planet's landing places. The camera
    // stays close; once the timer is out and nothing slides, strokes turn the
    // planet and taps choose a place (state 5). The planet button or B goes
    // back to the planets (state 3).
    void choosePlace(const Input& input, int32_t& brightness, Layers& top, Layers& bottom,
                     const AngleTables& angles, const Host& host) {
        for (unsigned slot : {nearButton, farButton}) sprites[slot].hide();
        for (unsigned slot = 3; slot < 10; ++slot) sprites[slot].hide(); // 020BD430
        zoomIn(brightness, top, bottom, host);
        if (timer) {
            host.drawOrbits();
            if (timer == 1) host.closeText();
        } else if (!busy) {
            if (focused == 5) spinPlanet(input, host);
            else turnPlanet(input, host);
            if (!bodies[focused].turning && placeTap(input, host)) {
                state = 5;
                resetBlink();
            }
        }
        placeBodies(angles);
        for (unsigned i = 0; i < 3; ++i) onSurface(i, angles);
        if (target == focused) {
            onSurface(3, angles);
            shipModel().spin = ship.shownSpin;
            turnWithPlanet(host);
        }
        placeLabels(host);
        orbitMoons(host);
        if (bodies[focused].turning) {
            slideButtons(3);
            return;
        }
        slideButtons(0);
        auto back = [&] {
            state = 3;
            resetBlink();
            host.sound(accept);
            busy = 32;
        };
        if (input.tapped && sprites[planetButton].contains(input.x, input.y, 48, 24)) back();
        if (input.pressed & b) back();
    }

    // State 3 (020B8E34): the panel slides out while the planet button
    // blinks; after five blinks the screen goes back to the planets (state 0).
    void leavePlaces(Layers& top, Layers& bottom, const AngleTables& angles, const Host& host) {
        slidePanel(false, top, bottom);
        // 020BD710
        blink(sprites[planetButton]);
        if (blinks >= 5) {
            field1F54 = 0;
            timer = 32;
            for (unsigned slot : {0u, 1u, 2u, 11u, 12u, 13u}) sprites[slot].hide();
            phase = 4;
            host.closePlaces();
            state = 0;
            slide = 32;
            host.sound(close);
        } else {
            placeLabels(host);
        }
        placeBodies(angles);
        for (unsigned i = 0; i < 3; ++i) onSurface(i, angles);
        orbitMoons(host);
        turnWithPlanet(host);
        shipModel().spin = ship.shownSpin;
        onSurface(3, angles);
    }

    // State 4 (020B8E1C): the back button blinks five times, then the screen ends.
    void leaveScreen(const Host& host) {
        host.drawOrbits();
        // 020BD6DC
        blink(sprites[backButton]);
        if (blinks < 5) return;
        state = 44;
        host.finish();
    }

    // State 5 (020B8D84): the chosen place blinks before the question.
    void placeChosen(int32_t& brightness, Layers& top, Layers& bottom, const AngleTables& angles, const Host& host) {
        zoomIn(brightness, top, bottom, host);
        blinkChosen(host);
        showMarkers(angles, host);
        placeLabels(host);
        orbitMoons(host);
    }

    // State 6 (020B8CA0): the question, with the hand on Yes (52, 164) or No (156, 164).
    void askDeparture(const Input& input, const AngleTables& angles, const Host& host) {
        slideButtons(0);
        sprites[cursor].x = (yes ? 52 : 156) << 16;
        sprites[cursor].y = 164 << 16;
        departureQuestion(input, angles, host);
        showMarkers(angles, host);
        placeLabels(host);
        orbitMoons(host);
    }

    // 020BCDF4. The camera over the whole system closes on the inner planets
    // or the outer ones; field1F5C picks a higher view of each. Only when
    // an outer planet (row 5 or 6, bodies 9 and 8) is open is there a button
    // to switch.
    void viewSystem(int32_t& brightness, const Host& host) {
        field1F6C = planetOpen(5, host.flag) || planetOpen(6, host.flag);
        auto approach = [&](int32_t& value, int32_t goal) {
            value = wrapped(value, difference(goal, value) / halfFrames(timer));
        };
        auto aim = [&](Vector3 lookGoal, Vector3 eyeGoal) {
            approach(look.x, lookGoal.x), approach(look.y, lookGoal.y), approach(look.z, lookGoal.z);
            approach(eye.x, eyeGoal.x), approach(eye.y, eyeGoal.y), approach(eye.z, eyeGoal.z);
        };
        if (innerView) {
            if (field1F6C) sprites[nearButton].x = 218 << 16, sprites[nearButton].y = 4 << 16;
            else sprites[nearButton].hide();
            sprites[farButton].hide();
            if (!field1F5C) aim({409600, 0, -409600}, {491520, 327680, 327680});
            else aim({409600, 0, -409600}, {409600, 2375680, -405504});
        } else {
            sprites[nearButton].hide();
            if (field1F6C) sprites[farButton].x = 6 << 16, sprites[farButton].y = 154 << 16;
            else sprites[farButton].hide();
            if (!field1F5C) aim({4096000, 0, -2048000}, {4096000, 409600, -1228800});
            else aim({4096000, 0, -2867200}, {4096000, 3276800, -2863104});
        }
        cameraAngles = {0, 0, 0};
        if (timer) --timer;
        else if (phase == 4) phase = 5;
        switch (phase) {
        case 4: darken(brightness); break;
        case 5:
            host.showPlanets();
            phase = 6;
            break;
        case 6: lighten(brightness); break;
        }
    }

    // 020BD604. The body of each row.
    static unsigned bodyOfRow(unsigned row) {
        constexpr unsigned bodies[7] = {1, 2, 3, 4, 5, 9, 8};
        return bodies[row];
    }

    // 020BD46C. Each open planet's label (slots 3 to 9) sits 8 pixels above
    // it. For `hold` frames after a planet is picked its name shows, and a
    // tap on it (slot 10, 34 x 18 from (16, 8)) enters the planet in state 1.
    void showNames(const Input& input, const Host& host) {
        for (unsigned row = 0; row < 7; ++row) {
            if (!planetOpen(row, host.flag)) continue;
            const Point at = host.project(bodies[bodyOfRow(row)].position);
            sprites[3 + row].x = int32_t(uint32_t(at.x) << 16);
            sprites[3 + row].y = int32_t(uint32_t(at.y - 8) << 16);
        }
        Sprite& name = sprites[10];
        if (int16_t(hold) > 0) {
            --hold;
            if (!input.tapped) return;
            if (input.x < name.left() + 16 || input.x > name.left() + 50) return;
            if (input.y < name.top() + 8 || input.y > name.top() + 26) return;
            field1F54 = 1;
            timer = 32;
            hold = 0;
            resetBlink();
            state = 1;
            host.sound(accept);
            return;
        }
        if (!hold) {
            hold = 0xFFFF;
            host.hideName();
        }
        name.hide();
    }

    // 020B96EC. A tap on the back button (40 x 24) or B leaves the screen through state 4.
    void backButtonInput(const Input& input, const Host& host) {
        auto leave = [&] {
            state = 4;
            resetBlink();
            host.sound(accept);
        };
        if (input.tapped && sprites[backButton].contains(input.x, input.y, 40, 24)) leave();
        if (input.pressed & b) leave();
    }

    // 020BD66C. Each body's model goes to the body, and its place on the screen is kept.
    void projectBodies(const Host& host) {
        for (unsigned i = 0; i < 10; ++i) {
            bodyModel(i).position = bodies[i].position;
            const Point at = host.project(bodies[i].position);
            bodies[i].screenX = at.x, bodies[i].screenY = at.y;
        }
    }

    // State 0 (020B919C): the whole system. The planets spin, except the
    // moons and planet 5, and planet 9 once flag 617 is set.
    void choosePlanet(const Input& input, int32_t& brightness, const AngleTables& angles, const Host& host) {
        viewSystem(brightness, host);
        for (unsigned i = 0; i < 10; ++i) {
            if (i != 5 && i != 6 && i != 7 && !(i == 9 && host.flag(617))) {
                bodyModel(i).spin = uint16_t(bodyModel(i).spin + 182);
                bodyModel(i).roll = bodies[i].roll;
            }
            bodies[i].place(bodies, angles);
            field1F84 = 0;
        }
        projectBodies(host);
        host.drawOrbits();
        if (!field1F60) {
            showNames(input, host);
            if (!timer) planetTap(input, angles, host);
            backButtonInput(input, host);
            slideButtons(1);
        } else {
            slideButtons(2);
            for (unsigned slot = 3; slot < 10; ++slot) sprites[slot].hide();
        }
        models[3].mode = 0;
        models[3].spin = uint16_t(models[3].spin + 182); // the sun
    }

    // State 1 (020B9174): the name blinks five times, then the planet opens
    // at its first place (state 2). Entering planet 5 also resets its moons.
    void enterPlanet(const Host& host) {
        host.drawOrbits();
        // 020BDBD0
        blink(sprites[10]);
        if (blinks >= 5) {
            state = 2;
            if (focused == 5) { // 020B56E4
                bodies[6].shownSpin = bodies[7].shownSpin = 0;
                bodyModel(6).spin = bodyModel(7).spin = 0x3FFC;
            }
            place = 0;
            bodies[focused].spin = 0;
            bodies[focused].shownSpin = 0;
            bodyModel(focused).spin = 0;
            sprites[10].hide();
            phase = 0;
            host.enterText();
            host.sound(enter);
            host.placesText();
            slide = 32;
        }
        models[3].spin = uint16_t(models[3].spin + 182); // the sun
    }

    // 020BCCA4. The ship leaves its planet: model 2 takes its place and pose
    // at full size while model 1 shrinks away, and model 14 goes to the
    // beacon facing the same way.
    void startFlight() {
        Model& resting = models[1];
        Model& flying = models[2];
        flying.position = ship.position;
        flying.scale = {4096, 4096, 4096};
        flying.tilt = resting.tilt, flying.spin = resting.spin, flying.roll = resting.roll;
        resting.position = {0, 0, 0};
        resting.scale = {0, 0, 0};
        models[14].position = beacon.position;
        models[14].spin = flying.spin;
        field1F90 = field1F92 = 0;
        resting.mode = 4;
    }

    // State 7 (020B8AC0): the panel and buttons slide away and the screen
    // darkens. Then a flight within the planet goes to state 31 (or 34 on
    // planet 5), and a flight to another planet starts in state 8.
    void depart(int32_t& brightness, Layers& top, Layers& bottom, const AngleTables& angles, const Host& host) {
        slidePanel(false, top, bottom);
        slideButtons(2);
        if (!busy && !darken(brightness)) {
            host.showPlanets();
            if (focused == target) {
                if (focused != 5) field1FBC = 128, state = 31;
                else timer = 128, state = 34;
            } else {
                startFlight();
                state = 8;
            }
            for (unsigned slot : {0u, 1u, 2u, 11u, 12u, 13u}) sprites[slot].hide();
        } else {
            for (unsigned i = 0; i < 3; ++i) onSurface(i, angles);
            placeLabels(host);
            if (target == focused) {
                onSurface(3, angles);
                turnWithPlanet(host);
                shipModel().spin = ship.shownSpin;
            }
        }
        orbitMoons(host);
        sprites[farButton].hide();
        sprites[nearButton].hide();
    }

    // State 8 (020B8A0C): over the system again, the ship flies the path
    // (020B9CDC draws the trail ahead). At its end state 9 starts.
    void flyOut(int32_t& brightness, const Host& host) {
        lighten(brightness);
        viewSystem(brightness, host);
        if (timer) {
            --timer;
        } else {
            advanceFlight();
            if (progress == flightLength - 1) {
                progress = 0;
                state = 9;
                timer = 32;
            }
        }
        orbitMoons(host);
        sprites[farButton].hide();
        sprites[nearButton].hide();
    }

    // State 9 (020B89C8): the path once more, the trail behind the ship. Then state 10.
    void flyOn(const Host& host) {
        advanceFlight();
        if (progress == flightLength - 1) timer = 64, state = 10;
        orbitMoons(host);
    }

    // 020BCD60. The bodies other than the focused planet (and its moons)
    // fade; the alpha drops by one for each body drawn.
    void fadeOthers(const Host& host) {
        for (unsigned i = 0; i < 10; ++i) {
            if (i == focused || (focused == 5 && (i == 6 || i == 7))) continue;
            host.fadeModel(i, fade);
            if (fade) --fade;
        }
    }

    // The arrival cameras look at a point of the path from behind the ship:
    // the way from the ship to the path's end, normalised and scaled by
    // `back` in x and z, turned by sine entry `entry`, `height` above it.
    void followShip(const Waypoint& lookAt, int back, int height, const AngleTables& angles, unsigned entry) {
        const Vector3 end = path[flightLength - 1].position;
        Vector3 toward = normalizedVector({difference(end.x, ship.position.x), difference(end.y, ship.position.y),
                                           difference(end.z, ship.position.z)});
        toward.x = int32_t(uint32_t(toward.x) * uint32_t(back));
        toward.z = int32_t(uint32_t(toward.z) * uint32_t(back));
        toward = turnAboutY(toward, angles, entry);
        const int frames = std::max<int>(timer, 1);
        auto approach = [&](int32_t& value, int32_t goal) { value = wrapped(value, difference(goal, value) / frames); };
        approach(look.x, lookAt.position.x);
        approach(look.y, lookAt.position.y);
        approach(look.z, lookAt.position.z);
        approach(eye.x, wrapped(ship.position.x, toward.x));
        approach(eye.y, wrapped(ship.position.y, height));
        approach(eye.z, wrapped(ship.position.z, toward.z));
    }

    // State 10 (020B89B0, 020BCA54): the camera closes in behind the ship
    // over the timer, looking at the next to last point, while the other
    // bodies fade for the last 32 frames. Then state 11 for 64 frames.
    void arrive(const AngleTables& angles, const Host& host) {
        followShip(path[flightLength - 2], -1, 40960, angles, 0);
        if (timer) {
            --timer;
            if (timer <= 32) fadeOthers(host);
        } else {
            state = 11;
            timer = 64;
        }
        orbitMoons(host);
    }

    // State 11 (020B8998, 020BC7F8): the camera swings further behind the
    // ship and lower, looking at the last point. Then state 12, with the
    // music for the planet: 48 once flag 228 is set, otherwise 43.
    void settle(const AngleTables& angles, const Host& host) {
        followShip(path[flightLength - 1], -9, 6144, angles, 4039);
        if (timer) {
            --timer;
        } else {
            state = 12;
            field1FA0 = 80;
            host.sound(Sound(host.flag(228) ? 48 : 43));
        }
        orbitMoons(host);
    }

    // 020BC43C. The ship shakes as it lands: three values creep up by 32.768
    // each until 1024 (in double precision, 0205CB34, truncated), and model
    // 2 sits at the ship, moved by a random offset of up to `range` in each
    // axis while +0x1F48 is positive. Model 14 follows it. Without flag 228
    // five materials fade and two counters run down; with it, the two
    // clips of the late ship take turns while +0x1F4C counts down.
    void landingShake(uint16_t range, const Host& host) {
        for (auto& value : field1F30)
            if (value < 1024) value = int32_t(double(value) + 32.768);
        for (auto& value : shake) {
            if (host.random(2)) value = int16_t(host.random(range));
            else value = int32_t(int16_t(host.random(range))) * -1;
        }
        Model& flying = models[2];
        flying.position = ship.position;
        if (shaking > 0) {
            flying.position.x = wrapped(flying.position.x, shake[0]);
            flying.position.y = wrapped(flying.position.y, shake[1]);
            flying.position.z = wrapped(flying.position.z, shake[2]);
        }
        host.alignBeacon();
        models[14].position = flying.position;
        models[14].spin = flying.spin;
        models[14].scale = flying.scale;
        field1F8C = uint16_t(field1F8C + field1F8E);
        if (field1F8E < 0x1554) field1F8E = uint16_t(field1F8E + 64);
        if (!host.flag(228)) {
            host.materialAlpha(0, field1F90);
            host.materialAlpha(4, field1F90);
            for (unsigned material : {1u, 2u, 3u}) host.materialAlpha(material, field1F92 >> 8);
            if (field1F90 < 31) ++field1F90;
            if (!field1F92) {
                field1F88 = 0;
            } else {
                field1F92 = uint16_t(field1F92 - 32);
                field1F88 = int32_t(double(field1F88) - 2048.0);
            }
            field1F4C = field1F4C > 0 ? field1F4C - 0x333 : 0;
        } else if (field1F4C > 0) {
            --field1F4C;
            glowB = (glowB & ~1u) | 1u;
            glowA &= ~1u;
        } else {
            glowA = (glowA & ~1u) | 1u;
            glowB &= ~1u;
        }
    }

    // State 12 (020B8960): the landing, for the frames in +0x1FA0. Then state 13.
    void land(const Host& host) {
        landingShake(200, host);
        if (field1FA0) --field1FA0;
        else state = 13;
        orbitMoons(host);
    }

    // State 13 (020B893C, 020BC310): the landing goes on while +0x1FA0
    // counts down, with the planet's music again at 60. Then state 14, the
    // ship moving off at speed 6144, with sound 44, or 57 after stopping 48
    // once flag 228 is set (020BC3F4 sets the counters).
    void afterLanding(const Host& host) {
        landingShake(200, host);
        if (field1FA0) {
            --field1FA0;
            if (field1FA0 == 60) host.sound(Sound(host.flag(228) ? 48 : 43));
        } else {
            state = 14;
            field1FA2 = 1;
            shaking = 6144;
            timer = 64;
            field1F4C = host.flag(228) ? 61 : 8192;
            field1F92 = 7936;
            field1F88 = 0;
            if (!host.flag(228)) {
                host.sound(Sound(44));
            } else {
                host.stopSound(48);
                host.sound(Sound(57));
            }
        }
        orbitMoons(host);
    }

    // State 14 (020B863C): the ship runs on along its facing at half the
    // speed in +0x1F48 while model 2 shrinks to 40 (81 a frame, or 204 once
    // flag 228 is set). After 60 frames the scene is reset for the close-up
    // of the planet (state 15): the planet's model sits at (450560, 0,
    // 860160) at the size from 020CA434, and on planet 5 so do its moons.
    void runIn(const AngleTables& angles, const Host& host) {
        constexpr int32_t closeUpSize[10] = {0x10000, 0x10000, 0x10000, 0x10000, 0x8000,
                                             0x10000, 0x10000, 0x10000, 0x10000, 0x10000};
        landingShake(200, host);
        const int16_t* pair = angles.sinCos + 2 * (ship.shownSpin >> 4);
        ship.position.x = wrapped(ship.position.x, fixedProduct(pair[0], shaking / 2));
        ship.position.z = wrapped(ship.position.z, fixedProduct(pair[1], shaking / 2));
        Model& flying = models[2];
        flying.spin = ship.shownSpin;
        flying.tilt = ship.tilt;
        flying.position = ship.position;
        const int32_t shrink = host.flag(228) ? 204 : 81;
        for (auto& value : flying.scale) value = difference(value, shrink);
        if (flying.scale[0] < 40) flying.scale = {40, 40, 40};
        if (field1FA0 < 60) {
            ++field1FA0;
            return;
        }
        state = 15;
        ship.position = {0, 0, 0};
        ship.shownSpin = ship.tilt = ship.roll = 0;
        flying.spin = ship.shownSpin, flying.tilt = ship.tilt, flying.roll = ship.roll;
        flying.position = ship.position;
        flying.scale = {4096, 4096, 4096};
        look = ship.position;
        eye = {ship.position.x - 20480, ship.position.y, ship.position.z + 491520};
        const Vector3 closeUp{450560, 0, 860160};
        Model& planet = bodyModel(focused);
        planet.position = closeUp;
        planet.scale = {closeUpSize[focused], closeUpSize[focused], closeUpSize[focused]};
        if (focused != 5) return;
        for (unsigned moon : {6u, 7u}) {
            bodyModel(moon).position = closeUp;
            bodyModel(moon).spin = 0x7FF8;
            bodyModel(moon).scale = {closeUpSize[moon], closeUpSize[moon], closeUpSize[moon]};
        }
    }

    // 020B2770, through the object pointer at 020D8F0C: the first story
    // event asked for stands, and +0x1F60 stops the planet choice.
    void requestStory(uint16_t event) {
        if (field1F60) return;
        field1F60 = 1;
        story = event;
    }

    // The ship runs on along its facing at `speed`, and model 2 follows.
    void runShip(int32_t speed, const AngleTables& angles) {
        const int16_t* pair = angles.sinCos + 2 * (ship.shownSpin >> 4);
        ship.position.x = wrapped(ship.position.x, fixedProduct(pair[0], speed));
        ship.position.z = wrapped(ship.position.z, fixedProduct(pair[1], speed));
        models[2].spin = ship.shownSpin;
        models[2].tilt = ship.tilt;
        models[2].position = ship.position;
    }

    // Planet 5's moons circle while flag 194 is set without 206.
    void moonsCircle(const Host& host) {
        if (focused != 5 || !host.flag(194) || host.flag(206)) return;
        for (unsigned moon : {6u, 7u}) bodyModel(moon).spin = uint16_t(bodyModel(moon).spin + 182);
    }

    // State 15 (020B843C): the ship runs at the camera past the planet. Once
    // it passes the eye the ship is at the planet and place it chose, and
    // state 16 takes it away; but planet 5 at flag 194 asks for story event
    // 196 (state 20), and planet 8 at flag 228 goes to state 24.
    void closeUp(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        runShip(shaking / 2, angles);
        look = ship.position;
        if (ship.position.z >= eye.z) {
            state = 16;
            target = focused;
            previousRowAtShip = row;
            current = chosen;
            timer = 128;
            resetCounters(host);
            if (!host.flag(196) && host.flag(194) && focused == 5) {
                state = 20;
                requestStory(196);
            }
            if (!host.flag(229) && host.flag(228) && focused == 8) {
                field1FA0 = 0;
                state = 24;
            }
        }
        moonsCircle(host);
    }

    // 020BC200. While the timer runs the ship turns 182 a frame; it runs on
    // at the full speed in +0x1F48, which drops by 40 a frame while above 409.
    void turnAway(const AngleTables& angles) {
        if (timer) {
            ship.shownSpin = uint16_t(ship.shownSpin + 182);
            --timer;
        }
        runShip(shaking, angles);
        if (shaking > 409) shaking -= 40;
    }

    // State 16 (020B825C): the ship shrinks away while turning and rolling.
    // When it has slowed to 409 the screen ends and the flight sound stops.
    void leaveForPlace(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        runShip(shaking / 2, angles);
        Model& flying = models[2];
        if (flying.scale[0] > 0)
            for (auto& value : flying.scale) value = difference(value, 61);
        look = ship.position;
        turnAway(angles);
        ship.roll = uint16_t(ship.roll - 182);
        if (shaking <= 409) {
            state = 44;
            host.finish();
            host.stopSound(host.flag(228) ? 57 : 44);
        }
        moonsCircle(host);
    }

    // State 17 (020B8054), where the story entries begin: one frame sets the
    // scene up for the ship's run at the focused planet, planning a flight
    // of 32 points and facing the planet, then state 18 with sound 44.
    void storyStart(const AngleTables& angles, const Host& host) {
        for (unsigned i = 0; i < 10; ++i) {
            bodyModel(i).roll = bodies[i].roll;
            bodies[i].place(bodies, angles);
        }
        fade = 0;
        fadeOthers(host);
        projectBodies(host);
        flightLength = 32;
        host.planFlight();
        aimAtFocused(angles);
        slideButtons(2);
        ship.position = {0, 0, 0};
        ship.shownSpin = ship.tilt = ship.roll = 0;
        Model& flying = models[2];
        flying.spin = ship.shownSpin, flying.tilt = ship.tilt, flying.roll = ship.roll;
        flying.position = ship.position;
        flying.scale = {4096, 4096, 4096};
        look = ship.position;
        eye = {ship.position.x - 20480, ship.position.y, ship.position.z + 491520};
        Model& planet = bodyModel(focused);
        planet.position = {450560, 0, 860160};
        planet.scale = {65536, 65536, 65536};
        sprites[nearButton].hide();
        sprites[farButton].hide();
        shaking = 6144;
        state = 18;
        host.sound(Sound(44));
    }

    // State 18 (020B7F18): the ship runs on for 150 frames, then state 19;
    // at story event 152 the screen asks to leave for that event.
    void storyRun(const AngleTables& angles, const Host& host) {
        slideButtons(2);
        landingShake(200, host);
        runShip(shaking / 2, angles);
        look = ship.position;
        if (field1FA0 < 150) {
            ++field1FA0;
            return;
        }
        state = 19;
        if (host.event() == 152) requestStory(host.event());
    }

    // State 19 (020B7D98), unless a story event is pending: the ship runs at
    // the camera (sound 44 once) and, past the eye, arrives as in state 15.
    void storyArrive(const AngleTables& angles, const Host& host) {
        if (field1F60) return;
        if (soundStarted != 1) {
            host.sound(Sound(44));
            soundStarted = 1;
        }
        landingShake(200, host);
        runShip(shaking / 2, angles);
        look = ship.position;
        if (ship.position.z < eye.z) return;
        timer = 128;
        state = 16;
        target = focused;
        previousRowAtShip = row;
        current = chosen;
        resetCounters(host);
    }

    // State 20 (020B7D88) goes straight to 21.
    void storyWait() { state = 21; }

    // 020BC3F4. The counters for a scene: +0x1F4C at 61 with flag 228,
    // otherwise 8192.
    void resetCounters(const Host& host) {
        field1F4C = host.flag(228) ? 61 : 8192;
        field1F92 = 7936;
        field1F88 = 0;
    }

    // State 21 (020B7D28): once the story event is over, state 22, looking
    // at the ship. The ship shakes harder (800) meanwhile.
    void storyOver(const Host& host) {
        if (!field1F60) {
            state = 22;
            look = ship.position;
            field1FA0 = 0;
        }
        landingShake(800, host);
    }

    // State 22 (020B7BB8): as state 16, but rolling 1456 a frame; then the
    // screen ends and sound 44 stops.
    void storyLeave(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        runShip(shaking / 2, angles);
        Model& flying = models[2];
        if (flying.scale[0] > 0)
            for (auto& value : flying.scale) value = difference(value, 61);
        look = ship.position;
        turnAway(angles);
        ship.roll = uint16_t(ship.roll - 1456);
        if (shaking > 409) return;
        state = 44;
        host.finish();
        host.stopSound(44);
    }

    // State 23 (020B7B78): the screen ends once no story event is pending.
    void storyEnd(const Host& host) {
        if (field1F60) return;
        state = 44;
        host.finish();
        host.stopSound(44);
    }

    // State 24 (020B7A34), planet 8 at flag 228: the ship turns away for
    // 20 frames, waits until frame 50, then state 25 for 80 frames.
    void turnAtPlanet8(const AngleTables& angles, const Host& host) {
        if (field1FA0 < 20) {
            landingShake(200, host);
            runShip(shaking / 2, angles);
            look = ship.position;
            turnAway(angles);
            ++field1FA0;
            return;
        }
        const uint16_t before = field1FA0++;
        if (before >= 50) timer = 80, state = 25;
    }

    // State 25 (020B7980): the eye moves to the ship's left and behind it,
    // then story event 229 is asked for (state 26).
    void watchPlanet8(const Host&) {
        auto approach = [&](int32_t& value, int32_t goal) {
            value = wrapped(value, difference(goal, value) / halfFrames(timer));
        };
        approach(eye.x, wrapped(ship.position.x, -40960));
        approach(eye.z, wrapped(ship.position.z, 40960));
        if (timer) {
            --timer;
            return;
        }
        requestStory(229);
        state = 26;
    }

    // State 26 (020B7954): shaking at 800 until the story event is over, then state 27.
    void afterPlanet8(const Host& host) {
        landingShake(800, host);
        if (!field1F60) state = 27;
    }

    // State 27 (020B7904): +0x1F4C climbs by 1228 a frame to 2048; then state 28 for 30 frames.
    void glowUp(const Host& host) {
        landingShake(800, host);
        if (field1F4C < 2048) {
            field1F4C += 1228;
            return;
        }
        resetCounters(host);
        state = 28;
        timer = 30;
    }

    // 020B77F4. While the timer runs the ship turns back 546 a frame; it runs
    // on at the full speed in +0x1F48, which drops by 40 a frame while above
    // 409, and model 2 follows (its spin and place, not its tilt).
    void turnBackAndRun(const AngleTables& angles) {
        if (timer) {
            ship.shownSpin = uint16_t(ship.shownSpin - 546);
            --timer;
        }
        const int16_t* pair = angles.sinCos + 2 * (ship.shownSpin >> 4);
        ship.position.x = wrapped(ship.position.x, fixedProduct(pair[0], shaking));
        ship.position.z = wrapped(ship.position.z, fixedProduct(pair[1], shaking));
        models[2].spin = ship.shownSpin;
        models[2].position = ship.position;
        if (shaking > 409) shaking -= 40;
    }

    // State 28 (020B769C): the ship turns back and shrinks to 40 while
    // rolling, with the eye beside it (020B7794); then state 29.
    void planet8Away(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        turnBackAndRun(angles);
        look = ship.position;
        eye.x = wrapped(ship.position.x, -122880);
        Model& flying = models[2];
        for (auto& value : flying.scale) value = difference(value, 40);
        if (flying.scale[0] < 40) flying.scale = {40, 40, 40};
        ship.roll = uint16_t(ship.roll + 182);
        if (timer) return;
        state = 29;
        timer = 16;
        blinks = 64;
    }

    // State 29 (020B7628): 64 more frames, then planet 9's model at 8192 and state 30.
    void planet8Gone(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        turnBackAndRun(angles);
        look = ship.position;
        if (blinks) {
            --blinks;
            return;
        }
        state = 30;
        bodyModel(9).scale = {8192, 8192, 8192};
        blinks = 128;
    }

    // State 30 (020B7450): the ship grows back and stops rolling; after 128
    // frames the screen moves on to planet 9's close-up (state 15), with
    // planet 8 back at size 16384 and planet 9's model faded to 31.
    void toPlanet9(const AngleTables& angles, const Host& host) {
        Model& flying = models[2];
        if (flying.scale[0] < 4096)
            for (auto& value : flying.scale) value = wrapped(value, 40);
        ship.roll = ship.roll ? uint16_t(ship.roll - 182) : 0;
        shaking = 4096;
        landingShake(200, host);
        turnBackAndRun(angles);
        look = ship.position;
        if (blinks) {
            --blinks;
            return;
        }
        state = 15;
        shaking = 6144;
        target = 8, focused = 9;
        row = 5, previousRowAtShip = row;
        chosen = 0, current = chosen;
        ship.position = {0, 0, 0};
        ship.shownSpin = ship.tilt = ship.roll = 0;
        flying.spin = ship.shownSpin, flying.tilt = ship.tilt, flying.roll = ship.roll;
        flying.position = ship.position;
        flying.scale = {4096, 4096, 4096};
        look = ship.position;
        eye = {ship.position.x - 20480, ship.position.y, ship.position.z + 491520};
        timer = 128;
        bodyModel(8).position = {0, 0, 0};
        bodyModel(8).scale = {16384, 16384, 16384};
        bodyModel(9).position = {450560, 0, 860160};
        bodyModel(9).scale = {65536, 65536, 65536};
        host.fadeModel(9, 31);
    }

    // State 31 (020B741C): the other screen darkens (02084798+0x30) while
    // the other bodies fade; then state 32.
    void darkenOther(int32_t& otherBrightness, const Host& host) {
        const bool darkening = darken(otherBrightness);
        fadeOthers(host);
        if (!darkening) state = 32;
    }

    // 020BAA3C. Unless flag 206 is set, planet 5's model and model 0 turn back 182 a frame.
    void turnBackground(const Host& host) {
        if (host.flag(206)) return;
        bodyModel(5).spin = uint16_t(bodyModel(5).spin - 182);
        models[0].spin = uint16_t(models[0].spin - 182);
    }

    // State 32 (020B72D4): the scene beside planet 9. The focused planet's
    // model returns to the centre at 4096, the ship waits at the centre at
    // size 40, and the eye looks on from (40960, 0, 20480) while the other
    // screen lightens. Then state 33 with sound 44, or with flag 228 sound
    // 48 stopped and 57.
    void besidePlanet9(int32_t& otherBrightness, const Host& host) {
        bodyModel(focused).position = {0, 0, 0};
        bodyModel(focused).scale = {4096, 4096, 4096};
        models[1].mode = 4;
        ship.position = {0, 0, 0};
        ship.shownSpin = 0;
        models[2].position = {0, 0, 0};
        models[2].scale = {40, 40, 40};
        eye = {40960, 0, 20480};
        look = {0, 0, 0};
        if (lighten(otherBrightness)) return;
        state = 33;
        field1FA0 = 0;
        if (!host.flag(228)) {
            host.sound(Sound(44));
        } else {
            host.stopSound(48);
            host.sound(Sound(57));
        }
    }

    // State 33 (020B70B0): the ship flies out at speed 1024, turning after
    // frame 25 (faster from 31 to 43) and growing to 1024 from frame 41 to
    // 59, then shrinking after 110. After 150 frames the screen ends at the
    // planet and place chosen, stopping sound 44, or 57 with flag 228.
    void flyFromPlanet9(const AngleTables& angles, const Host& host) {
        shaking = 1024;
        const int16_t* pair = angles.sinCos + 2 * (ship.shownSpin >> 4);
        ship.position.x = wrapped(ship.position.x, fixedProduct(pair[0], shaking));
        ship.position.z = wrapped(ship.position.z, fixedProduct(pair[1], shaking));
        Model& flying = models[2];
        flying.position = ship.position;
        flying.spin = ship.shownSpin;
        if (field1FA0 > 25) {
            ship.shownSpin = uint16_t(ship.shownSpin + 364);
            ship.roll = uint16_t(ship.roll - 91);
        }
        if (field1FA0 > 30 && field1FA0 < 44) ship.shownSpin = uint16_t(ship.shownSpin + 728);
        if (field1FA0 > 40 && field1FA0 < 60 && flying.scale[0] < 1024)
            for (auto& value : flying.scale) value = wrapped(value, 8);
        if (field1FA0 > 110 && flying.scale[0] > 0)
            for (auto& value : flying.scale) value = difference(value, 8);
        if (field1FA0 > 150) {
            target = focused;
            previousRowAtShip = row;
            current = chosen;
            state = 44;
            host.stopSound(host.flag(228) ? 57 : 44);
            host.finish();
        }
        ++field1FA0;
        look = ship.position;
    }

    // State 34 (020B7014): the other screen darkens while the bodies fade;
    // then state 35 when a planet is the current one, 36 when not, and 37
    // when no place is chosen. The ship stays on its planet meanwhile.
    void darkenForPlanet9(int32_t& otherBrightness, const AngleTables& angles, const Host& host) {
        const bool darkening = darken(otherBrightness);
        fadeOthers(host);
        if (!darkening) {
            if (current) state = 35;
            if (!current) state = 36;
            if (!chosen) state = 37;
        }
        onSurface(3, angles);
        turnWithPlanet(host);
        models[1].spin = ship.shownSpin;
        orbitMoons(host);
    }

    // State 35 (020B6E14): planet 5 and its moons at the centre, the ship
    // beside them on one side or the other (current 1 or 2), while the
    // other screen lightens; then state 38 with the sounds of state 32.
    // State 37 (020B62AC) is the same with state 42 next.
    void besidePlanet5(int32_t& otherBrightness, const Host& host, uint16_t next = 38) {
        for (unsigned body : {5u, 6u, 7u}) {
            bodyModel(body).position = {0, 0, 0};
            bodyModel(body).spin = 0;
        }
        if (current == 1 || current == 2) {
            const int32_t side = current == 1 ? -1 : 1;
            ship.shownSpin = current == 1 ? 0xC004 : 0x3FFC;
            ship.position = {0, 0, side * 57344};
            ship.shownSize = 0;
            look = ship.position;
            eye = {side * 40960, 0, ship.position.z + side * 4096};
        }
        if (!lighten(otherBrightness)) {
            state = next;
            field1FA0 = 0;
            playFlight(host);
        }
        fadeOthers(host);
        Model& flying = models[2];
        flying.spin = ship.shownSpin, flying.tilt = ship.tilt, flying.roll = ship.roll;
        flying.position = ship.position;
        flying.scale = {ship.shownSize, ship.shownSize, ship.shownSize};
        models[1].mode = 4;
        turnBackground(host);
    }

    // The ship's flight model follows the ship at its shown size.
    void showShip() {
        Model& flying = models[2];
        flying.spin = ship.shownSpin;
        flying.tilt = ship.tilt;
        flying.position = ship.position;
        flying.scale = {ship.shownSize, ship.shownSize, ship.shownSize};
    }

    // The ship runs on along its facing at the full speed in +0x1F48.
    void runAtFullSpeed(const AngleTables& angles) {
        const int16_t* pair = angles.sinCos + 2 * (ship.shownSpin >> 4);
        ship.position.x = wrapped(ship.position.x, fixedProduct(pair[0], shaking));
        ship.position.z = wrapped(ship.position.z, fixedProduct(pair[1], shaking));
    }

    void playFlight(const Host& host) {
        if (!host.flag(228)) {
            host.sound(Sound(44));
        } else {
            host.stopSound(48);
            host.sound(Sound(57));
        }
    }

    // State 36 (020B68D4): as state 35 with no planet current; the ship
    // sits at the centre facing 0xC004 and the eye looks on from one side or
    // the other of it (place 1 or 2). Then state 40.
    void besidePlanet5Centre(int32_t& otherBrightness, const Host& host) {
        for (unsigned body : {5u, 6u, 7u}) {
            bodyModel(body).position = {0, 0, 0};
            bodyModel(body).spin = 0;
        }
        ship.position = {0, 0, 0};
        ship.shownSpin = 0xC004;
        ship.shownSize = 0;
        if (chosen == 1 || chosen == 2) {
            eye = {-73728, 0, chosen == 1 ? -20480 : 20480};
            look = ship.position;
        }
        fadeOthers(host);
        showShip();
        models[1].mode = 4;
        turnBackground(host);
        if (lighten(otherBrightness)) return;
        state = 40;
        field1FA0 = 0;
        playFlight(host);
    }

    // State 38 (020B6C48): the ship flies off planet 5 at speed 1024,
    // growing to 512 and turning after frame 30. After 150 frames the eye
    // moves 102400 to its side (current 1 or 2) and state 39 follows. State
    // 42 (020B60E0) is the same with state 43 next.
    void flyFromPlanet5(const AngleTables& angles, const Host& host, uint16_t next = 39) {
        landingShake(200, host);
        shaking = 1024;
        runAtFullSpeed(angles);
        if (ship.shownSize < 512) ship.shownSize += 409;
        if (field1FA0 > 30) {
            ship.shownSpin = uint16_t(ship.shownSpin + 182);
            ship.roll = uint16_t(ship.roll - 91);
            models[1].spin = ship.shownSpin;
        }
        look = ship.position;
        showShip();
        if (++field1FA0 > 150) {
            state = next;
            field1FA0 = 0;
            if (current == 1) eye = {-102400, 0, ship.position.z};
            if (current == 2) eye = {102400, 0, ship.position.z};
        }
        turnBackground(host);
    }

    // State 39 (020B6AA4): the ship turns for 60 frames, then shrinks away;
    // when it is gone the screen ends at the planet and place chosen. State
    // 43 (020B5F3C) turns twice as fast.
    void leavePlanet5(const AngleTables& angles, const Host& host, uint16_t turn = 182) {
        landingShake(200, host);
        runAtFullSpeed(angles);
        look = ship.position;
        showShip();
        if (field1FA0 < 60) {
            ship.shownSpin = uint16_t(ship.shownSpin + turn);
            models[1].spin = ship.shownSpin;
        } else if (ship.shownSize > 0) {
            ship.shownSize -= 40;
        } else {
            target = focused;
            previousRowAtShip = row;
            current = chosen;
            state = 44;
            host.finish();
            host.stopSound(host.flag(228) ? 57 : 44);
        }
        ++field1FA0;
        turnBackground(host);
    }

    // State 40 (020B66C0): the ship flies off at speed 1024, growing to 512
    // by 40 a frame and turning toward the chosen place's side after frame
    // 20. After 130 frames the eye moves to (49152, -4096, -/+61440) and
    // state 41 follows.
    void flyFromCentre(const AngleTables& angles, const Host& host) {
        landingShake(200, host);
        shaking = 1024;
        runAtFullSpeed(angles);
        if (ship.shownSize < 512) ship.shownSize += 40;
        look = ship.position;
        if (field1FA0 > 20) {
            if (chosen == 1) {
                ship.shownSpin = uint16_t(ship.shownSpin - 182);
                ship.roll = uint16_t(ship.roll + 91);
            } else if (chosen == 2) {
                ship.shownSpin = uint16_t(ship.shownSpin + 182);
                ship.roll = uint16_t(ship.roll - 91);
            }
        }
        if (field1FA0 > 130) {
            field1FA0 = 0;
            state = 41;
            if (chosen == 1) eye = {49152, -4096, -61440};
            if (chosen == 2) eye = {49152, -4096, 61440};
        }
        showShip();
        ++field1FA0;
        turnBackground(host);
    }

    // State 41 (020B64AC): for 60 frames the ship turns harder while the
    // eye slides 409 a frame; after 100 frames the screen ends at the
    // planet and place chosen.
    void leaveFromCentre(const AngleTables& angles, const Host& host) {
        look = ship.position;
        if (field1FA0 < 60) {
            if (chosen == 1) {
                ship.shownSpin = uint16_t(ship.shownSpin - 364);
                ship.roll = uint16_t(ship.roll + 91);
                eye.z = wrapped(eye.z, 409);
            } else if (chosen == 2) {
                ship.shownSpin = uint16_t(ship.shownSpin + 364);
                ship.roll = uint16_t(ship.roll - 91);
                eye.z = difference(eye.z, 409);
            }
        }
        if (field1FA0 > 100) {
            if (ship.shownSize > 0) ship.shownSize -= 40;
            target = focused;
            previousRowAtShip = row;
            current = chosen;
            state = 44;
            host.finish();
            host.stopSound(host.flag(228) ? 57 : 44);
        } else {
            runAtFullSpeed(angles);
            showShip();
        }
        ++field1FA0;
        turnBackground(host);
    }
};

// 020B46BC follows the pointer at work+0x1800. The halfword at +14
// locates a directory whose word at +12 points to the model within the file.
// Keep the backing file alive for the lifetime of the callback.
inline bool bindLandingMaterials(Screen::Host& host, uint8_t* data, size_t size) {
    const Bytes file{data, size};
    const size_t entry = size_t(file.half(14)) + 12;
    if (!file.contains(entry, 4)) return false;
    const size_t offset = file.word(entry);
    if (!file.contains(offset, 25)) return false;
    MaterialFields fields(data + offset, size - offset);
    if (fields.count() < 5) return false;
    host.materialAlpha = [fields](unsigned index, unsigned alpha) mutable {
        fields.set(index, MaterialFields::Field::alpha, alpha);
    };
    return true;
}

} // namespace spectrobes::planet
