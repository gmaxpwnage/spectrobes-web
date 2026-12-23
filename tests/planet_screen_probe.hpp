#pragma once

#include <cassert>
#include <cmath>
#include <vector>
#include "../game/planets/planet_screen.hpp"

namespace planet_screen_test {
// A stand-in for the projection to the screen, the same as the harness's.
inline spectrobes::Point projectForTest(spectrobes::Vector3 v) {
    return {((v.x >> 12) & 0xFF) - 16, ((v.z >> 12) & 0xFF) - 16};
}

using spectrobes::AngleTables;
using spectrobes::planet::Body;
using spectrobes::planet::Screen;

inline void testPlanetScreen() {
    std::vector<int16_t> arctangent(129), sinCos(8192);
    const double turn = 2 * 3.14159265358979323846;
    for (int i = 0; i < 129; ++i) arctangent[i] = int16_t(std::lround(std::atan(i / 128.0) / turn * 65536));
    for (int i = 0; i < 4096; ++i) {
        sinCos[2 * i] = int16_t(std::lround(std::sin(i * turn / 4096) * 4096));
        sinCos[2 * i + 1] = int16_t(std::lround(std::cos(i * turn / 4096) * 4096));
    }
    const AngleTables angles{arctangent.data(), sinCos.data()};

    // A moon circles its planet a quarter turn on.
    std::array<Body, 10> bodies{};
    bodies[0].centre = {100 << 12, 5 << 12, 0};
    bodies[0].radius = 10 << 12;
    bodies[1].parent = 0;
    bodies[1].radius = 2 << 12;
    bodies[1].angle = 16384;
    bodies[0].place(bodies, angles);
    bodies[1].place(bodies, angles);
    assert(bodies[0].position.x == 100 << 12 && bodies[0].position.z == 10 << 12);
    assert(bodies[1].position.x == 102 << 12 && bodies[1].position.y == 5 << 12 && bodies[1].position.z == 10 << 12);

    Screen screen;
    screen.sprites[Screen::backButton].x = 464 << 16;
    screen.slide = 8;
    screen.slideButtons(1);
    assert(screen.sprites[Screen::backButton].x == (464 << 16) - (256 << 16) / 4 && screen.slide == 7);
    screen.slide = 0;
    screen.slideButtons(1);
    assert(screen.sprites[Screen::backButton].x == 208 << 16 && screen.slide == 0);

    std::vector<int> events;
    Screen::Host host{
        [&](Screen::Sound sound) { events.push_back(sound); },
        [&] { events.push_back(100); },
        [&] { events.push_back(101); },
        [&] { events.push_back(102); },
        [&] { events.push_back(103); },
        [](unsigned) { return false; },
        [&] { events.push_back(104); },
        [&] { events.push_back(105); },
        [&] { events.push_back(110); },
        [&] { events.push_back(116); },
        [&] { events.push_back(107); },
        [&] { events.push_back(117); },
        [&] { events.push_back(118); },
        [&] { events.push_back(119); },
        [&] { events.push_back(120); },
        projectForTest,
        [&](unsigned body, unsigned alpha) { events.push_back(130 + int(body)), events.push_back(int(alpha)); },
        [](uint16_t limit) { return uint16_t(limit - 1); },
        [&] { events.push_back(140); },
        [&](unsigned text, unsigned value) { events.push_back(141), events.push_back(int(text)), events.push_back(int(value)); },
        [&](unsigned sound) { events.push_back(150), events.push_back(int(sound)); },
        [] { return uint16_t(152); },
    };
    // A first tap on Yes moves the cursor, the second answers. The same place ends the screen.
    screen.state = 6;
    screen.focused = screen.target = 2;
    screen.chosen = screen.current = 1;
    screen.departureQuestion({true, 70, 160, 0}, angles, host);
    assert(screen.yes == 1 && events == std::vector<int>{Screen::move});
    screen.departureQuestion({true, 70, 160, 0}, angles, host);
    assert(screen.state == 44 && events.back() == 100 && screen.sprites[Screen::cursor].x == -0xFF0000);
    // Another place on the same planet flies there.
    screen.chosen = 0;
    screen.departureQuestion({false, 0, 0, Screen::a}, angles, host);
    assert(screen.state == 7 && screen.timer == 64 && screen.slide == 32 && events.back() == Screen::accept);
    // Another planet plans the flight and turns the camera toward the focused body.
    screen.target = 1;
    screen.bodies = bodies;
    screen.focused = 0;
    screen.ship.position = {100 << 12, 0, 0};
    screen.departureQuestion({false, 0, 0, Screen::a}, angles, host);
    assert(screen.flightLength == 32 && screen.ship.shownSpin == 0 && events[events.size() - 2] == 101);
    // No by key and by tap: only the tap resets the text.
    screen.yes = 0;
    events.clear();
    screen.departureQuestion({false, 0, 0, Screen::a}, angles, host);
    screen.departureQuestion({true, 160, 160, 0}, angles, host);
    assert(screen.state == 2 && (events == std::vector<int>{102, Screen::cancel, 102, 103, Screen::cancel}));
    // B returns to the planet.
    screen.departureQuestion({false, 0, 0, Screen::b}, angles, host);
    assert(screen.state == 3 && screen.busy == 32 && !screen.yes);

    // A stroke to the right on a planet whose other places are closed comes
    // round to the first place again, a full turn away, so it turns slowly.
    Screen turning;
    turning.focused = 2, turning.row = 3, turning.dragging = 1, turning.pen = {100, 50};
    turning.turnPlanet({false, 115, 50, 0, true}, host);
    const Body& planet = turning.bodies[2];
    assert(turning.place == 0 && turning.slide == 32 && planet.turning == 127);
    assert(planet.spin == -65536 + 512 && turning.bodyModel(2).spin == uint16_t(planet.spin));
    // Lifting the pen lets the turn go on.
    turning.turnPlanet({}, host);
    assert(turning.dragging == 0 && planet.turning == 126 && planet.spin == -65024 + 65024 / 127);

    // The chosen place blinks for ten frames at a time; the fifth blink opens the question.
    Screen blinking;
    blinking.chosen = 1;
    events.clear();
    for (int frame = 0; frame < 49; ++frame) blinking.blinkChosen(host);
    assert(blinking.state == 0 && blinking.blinks == 4 && blinking.sprites[Screen::placeMarkers + 1].attributes == 1);
    blinking.blinkChosen(host);
    assert(blinking.state == 6 && (events == std::vector<int>{104, 105}));

    // The camera closes in over the timer, then phase 3 lightens the screen and brings the panel in.
    Screen zoom;
    zoom.timer = 2, zoom.phase = 3, zoom.bodies[0].position = {4096, 0, 0};
    int32_t brightness = 0;
    spectrobes::planet::Layers zoomTop, zoomBottom;
    zoom.zoomIn(brightness, zoomTop, zoomBottom, host);
    assert(zoom.look.x == 4096 && zoom.eye.y == 20480 && zoom.eye.z == 61440 && zoom.shipModel().scale[0] == 1024);
    assert(zoom.timer == 1 && brightness == -1 && zoom.models[3].mode == 4);
    zoom.timer = 0;
    zoom.zoomIn(brightness, zoomTop, zoomBottom, host);
    assert(brightness == 0 && zoom.sprites[19].x == 192 << 16 && zoom.panelTop == 0);

    // Planet 2 has one landing place: a tap on the label of the second hits but chooses nothing.
    Screen taps;
    taps.row = 1;
    taps.sprites[Screen::placeMarkers + 1].x = 100 << 16, taps.sprites[Screen::placeMarkers + 1].y = 50 << 16;
    assert(taps.placeTap({true, 120, 60, 0}, host) && taps.chosen == 0 && events.back() == Screen::move);
    assert(!taps.placeTap({true, 160, 60, 0}, host));
    // A tap near planet 2 on the screen focuses it and sets the markers around it.
    taps.bodies[2].screenX = 50, taps.bodies[2].screenY = 50;
    taps.planetTap({true, 60, 55, 0}, angles, host);
    assert(taps.focused == 2 && taps.row == 1 && taps.previousRow == 1 && taps.hold == 180);
    assert(taps.markers[0].radius == 0x3000 && taps.markers[0].parent == 2 && taps.markers[1].angle == 43680);
    assert(events[events.size() - 2] == 107);
    // A tap below and left of the far button zooms out.
    taps.sprites[Screen::farButton].x = 200 << 16, taps.sprites[Screen::farButton].y = 100 << 16;
    taps.planetTap({true, 210, 120, 0}, angles, host);
    assert(taps.innerView && taps.timer == 64 && taps.hold == 0);

    // A flight of 32 points starts at the ship's planet and ends at the focused one.
    Screen flight;
    flight.target = 1, flight.focused = 2, flight.flightLength = 32;
    flight.bodies[2].position = {100 << 12, 0, 0};
    flight.planFlight(angles);
    assert(flight.path[0].position.x == 0 && flight.path[31].position.x == 100 << 12);
    assert(flight.path[0].distance > 0 && flight.path[31].distance == 0 && flight.path[32].position.x == 0);
    int travelled = 0;
    for (int i = 0; i < 31; ++i) travelled += flight.path[i].distance;
    assert(travelled > 100 << 12);
    // The ship moves on one point every third frame and stops at the last.
    for (int frame = 0; frame < 3 * 31; ++frame) flight.advanceFlight();
    assert(flight.progress == 31 && flight.flightFrame == 0);
    for (int frame = 0; frame < 3; ++frame) flight.advanceFlight();
    assert(flight.progress == 31);

    // With no frames left the panel jumps out; only layers in modes 1 to 4 are sent again.
    Screen panel;
    spectrobes::planet::Layers top, bottom;
    top.mode = {0, 2, 5, 0};
    panel.slidePanel(false, top, bottom);
    assert(panel.sprites[19].x == 447 << 16 && panel.sprites[28].x == -(255 << 16));
    assert(panel.panelTop == -(255 << 12) && top.scroll[1].y == -(255 << 12) && top.dirty[1] == 1 && top.dirty[2] == 0);
    assert(bottom.scroll[0].y == -(255 << 12) && bottom.dirty[0] == 0);

    // State 4 ends the screen when the back button's fifth blink is over.
    Screen leaving;
    leaving.state = 4, leaving.blinks = 4, leaving.blinkOn = 1, leaving.blinkTimer = 4;
    events.clear();
    leaving.leaveScreen(host);
    assert(leaving.state == 44 && (events == std::vector<int>{110, 100}));
    // State 3 goes back to the planets after five blinks of the planet button.
    Screen back;
    back.state = 3, back.blinks = 4, back.blinkOn = 1, back.blinkTimer = 4;
    back.leavePlaces(top, bottom, angles, host);
    assert(back.state == 0 && back.timer == 32 && back.phase == 4 && back.slide == 32 && back.sprites[11].x == -0xFF0000);

    // State 0: with planet 8 (row 6) open the far view shows the button to the inner view.
    Screen system;
    auto outerOpen = host;
    outerOpen.flag = [](unsigned flag) { return flag == 228; };
    int32_t light = 0;
    system.choosePlanet({}, light, angles, outerOpen);
    assert(system.field1F6C == 1 && system.sprites[Screen::farButton].x == 6 << 16);
    assert(system.bodyModel(1).spin == 182 && system.bodyModel(5).spin == 0 && system.models[3].spin == 182);
    assert(system.eye.x == 4096000 && system.look.z == -2048000);
    // State 1 opens the planet at its first place once the name has blinked five times.
    Screen entering;
    entering.state = 1, entering.focused = 5, entering.blinks = 4, entering.blinkOn = 1, entering.blinkTimer = 4;
    entering.bodies[5].spin = 1234;
    entering.enterPlanet(host);
    assert(entering.state == 2 && entering.bodies[5].spin == 0 && entering.bodyModel(6).spin == 0x3FFC && entering.slide == 32);

    // State 7: once the screen is black, a flight to another planet starts.
    Screen departing;
    departing.state = 7, departing.focused = 2, departing.target = 1;
    departing.ship.position = {7, 8, 9};
    departing.shipModel().scale = {1024, 1024, 1024};
    int32_t black = -16;
    departing.depart(black, top, bottom, angles, host);
    assert(departing.state == 8 && departing.models[2].position.x == 7 && departing.models[2].scale[0] == 4096);
    assert(departing.shipModel().scale[0] == 0 && departing.shipModel().mode == 4);

    // State 10 fades the other bodies, one step for each, while 32 frames or fewer are left.
    Screen arriving;
    arriving.state = 10, arriving.focused = 5, arriving.timer = 20, arriving.fade = 31, arriving.flightLength = 4;
    arriving.path[3].position = {4096, 0, 0};
    events.clear();
    arriving.arrive(angles, host);
    assert(arriving.timer == 19 && arriving.fade == 31 - 7 && events.size() == 14 && events[0] == 130 && events[1] == 31);
    arriving.timer = 0;
    arriving.arrive(angles, host);
    assert(arriving.state == 11 && arriving.timer == 64);

    // State 12: the shake is the largest random value, negated, until the landing frames run out.
    Screen landing;
    landing.state = 12, landing.field1FA0 = 1, landing.shaking = 1, landing.ship.position = {1000, 0, 0};
    landing.field1F30 = {0, 1023, 1024};
    landing.land(host);
    assert(landing.shake[0] == 199 && landing.models[2].position.x == 1199 && landing.models[14].position.x == 1199);
    assert(landing.field1F30[0] == 32 && landing.field1F30[1] == 1055 && landing.field1F30[2] == 1024);
    assert(landing.field1FA0 == 0 && landing.state == 12);
    landing.land(host);
    assert(landing.state == 13);

    // State 14 cuts to the close-up of planet 4 at half size after 60 frames.
    Screen closing;
    closing.state = 14, closing.focused = 4, closing.field1FA0 = 60;
    closing.ship.position = {5, 6, 7};
    closing.runIn(angles, host);
    assert(closing.state == 15 && closing.ship.position.x == 0 && closing.eye.x == -20480 && closing.eye.z == 491520);
    assert(closing.bodyModel(4).position.x == 450560 && closing.bodyModel(4).scale[0] == 0x8000);
    assert(closing.models[2].scale[0] == 4096);

    // State 15 hands planet 5 at flag 194 to story event 196 once the ship passes the eye.
    Screen passing;
    passing.state = 15, passing.focused = 5, passing.chosen = 2, passing.eye.z = -1;
    auto story194 = host;
    story194.flag = [](unsigned flag) { return flag == 194; };
    passing.closeUp(angles, story194);
    assert(passing.state == 20 && passing.story == 196 && passing.field1F60 == 1 && passing.target == 5 && passing.current == 2);
    // State 16 ends the screen once the ship has slowed to 409.
    Screen leavingPlace;
    leavingPlace.state = 16, leavingPlace.shaking = 449;
    events.clear();
    leavingPlace.leaveForPlace(angles, host);
    assert(leavingPlace.shaking == 409 && leavingPlace.state == 44 && events.back() == 44);

    // State 41 ends the screen after 100 frames, taking the chosen place.
    Screen centre;
    centre.state = 41, centre.focused = 5, centre.chosen = 2, centre.field1FA0 = 101, centre.ship.shownSize = 40;
    events.clear();
    centre.leaveFromCentre(angles, host);
    assert(centre.state == 44 && centre.current == 2 && centre.target == 5 && centre.ship.shownSize == 0);
    assert(events.size() >= 3 && events[0] == 100 && events[1] == 150 && events[2] == 44);
    // State 36 waits for the other screen to lighten, then goes to state 40.
    Screen beside;
    beside.state = 36, beside.chosen = 1;
    int32_t other = -1;
    beside.besidePlanet5Centre(other, host);
    assert(other == 0 && beside.state == 36 && beside.eye.x == -73728 && beside.eye.z == -20480);
    beside.besidePlanet5Centre(other, host);
    assert(beside.state == 40 && beside.ship.shownSpin == 0xC004);
}

} // namespace planet_screen_test

#ifdef REFERENCE_TEST
namespace {
using spectrobes::planet::Body;
using spectrobes::planet::Screen;

// The fields of the screen as plain integers: 75 values (the other screen's brightness and the
// brightness last), then x, y and the
// attributes of the 40 sprites, then 15 bodies with 18 values each (the ten
// of the system, the ship, the three markers and the beacon), then the three angles of
// the ten views with their positions and sizes, then the 65 points of the flight with 5 values each, then
// the modes, scrolls and dirty flags of the layers of both screens, then
// models 0, 1, 2, 3 and 14 with 10 values each.
constexpr int planetFields = 75, spriteValues = 3, bodyValues = 18, bodyCount = 15;

std::array<Body*, bodyCount> allBodies(Screen& s) {
    std::array<Body*, bodyCount> all{};
    for (unsigned i = 0; i < 10; ++i) all[i] = &s.bodies[i];
    all[10] = &s.ship;
    for (unsigned i = 0; i < 3; ++i) all[11 + i] = &s.markers[i];
    all[14] = &s.beacon;
    return all;
}

void readPlanet(Screen& s, const int* in) {
    s.state = uint16_t(in[0]), s.timer = uint16_t(in[1]), s.focused = uint16_t(in[2]), s.target = uint16_t(in[3]);
    s.chosen = uint16_t(in[4]), s.current = uint16_t(in[5]), s.slide = uint16_t(in[6]), s.busy = uint16_t(in[7]);
    s.blinks = uint16_t(in[8]), s.blinkTimer = uint16_t(in[9]), s.blinkOn = uint8_t(in[10]), s.yes = in[11];
    s.flightLength = in[12], s.field1F6C = in[13], s.dragging = in[14];
    s.previousRow = uint16_t(in[15]), s.hold = uint16_t(in[16]), s.innerView = in[17];
    s.shipModel().spin = uint16_t(in[18]);
    s.pen = {in[19], in[20]}, s.previousPen = {in[21], in[22]};
    s.row = uint16_t(in[23]), s.place = uint8_t(in[24]), s.spinBack = uint8_t(in[25]);
    s.eye = {in[26], in[27], in[28]}, s.look = {in[29], in[30], in[31]};
    s.shipModel().scale = {in[32], in[33], in[34]};
    s.models[3].mode = uint32_t(in[35]), s.phase = uint8_t(in[36]);
    s.flightFrame = uint16_t(in[37]), s.progress = uint16_t(in[38]);
    s.panelTop = in[39], s.panelBottom = in[40];
    s.field1F5C = in[41], s.field1F60 = in[42], s.field1F84 = in[43], s.models[3].spin = uint16_t(in[44]);
    s.cameraAngles = {uint16_t(in[45]), uint16_t(in[46]), uint16_t(in[47])};
    s.field1F54 = in[48];
    s.field1FBC = uint16_t(in[49]), s.field1F90 = uint16_t(in[50]), s.field1F92 = uint16_t(in[51]);
    s.fade = uint16_t(in[52]), s.field1FA0 = uint16_t(in[53]);
    s.field1F30 = {in[54], in[55], in[56]}, s.shake = {in[57], in[58], in[59]};
    s.shaking = in[60], s.field1F4C = in[61], s.field1F88 = in[62];
    s.field1F8C = uint16_t(in[63]), s.field1F8E = uint16_t(in[64]);
    s.glowA = uint32_t(in[65]), s.glowB = uint32_t(in[66]);
    s.field1FA2 = uint16_t(in[67]);
    s.previousRowAtShip = uint16_t(in[68]), s.story = uint16_t(in[69]);
    s.soundStarted = in[70], s.orbitGlow = uint8_t(in[71]), s.orbitFading = uint8_t(in[72]);
    for (unsigned i = 0; i < Screen::spriteCount; ++i) {
        const int* v = in + planetFields + spriteValues * i;
        s.sprites[i].x = v[0], s.sprites[i].y = v[1], s.sprites[i].attributes = uint8_t(v[2]);
    }
    const int* b = in + planetFields + spriteValues * Screen::spriteCount;
    for (Body* body : allBodies(s)) {
        body->position = {b[0], b[1], b[2]}, body->centre = {b[3], b[4], b[5]};
        body->parent = b[6], body->radius = b[7], body->angle = uint16_t(b[8]);
        body->tilt = uint16_t(b[9]), body->shownSpin = uint16_t(b[10]), body->roll = uint16_t(b[11]);
        body->turning = uint16_t(b[12]), body->spin = b[13], body->size = b[14];
        body->screenX = b[15], body->screenY = b[16], body->shownSize = b[17];
        b += bodyValues;
    }
    for (unsigned k = 0; k < 10; ++k) {
        auto& view = s.bodyModel(k);
        view.tilt = uint16_t(b[0]), view.spin = uint16_t(b[1]), view.roll = uint16_t(b[2]);
        view.position = {b[3], b[4], b[5]};
        view.scale = {b[6], b[7], b[8]};
        b += 9;
    }
    for (auto& point : s.path) point.position = {b[0], b[1], b[2]}, point.distance = b[3], point.heading = uint16_t(b[4]), b += 5;
}

void writePlanet(Screen& s, int* out) {
    const int fields[planetFields] = {s.state, s.timer, s.focused, s.target, s.chosen, s.current, s.slide, s.busy,
                                      s.blinks, s.blinkTimer, s.blinkOn, s.yes, s.flightLength, s.field1F6C,
                                      s.dragging, s.previousRow, s.hold, s.innerView, s.shipModel().spin, s.pen.x,
                                      s.pen.y, s.previousPen.x, s.previousPen.y, s.row, s.place, s.spinBack,
                                      s.eye.x, s.eye.y, s.eye.z, s.look.x, s.look.y, s.look.z,
                                      s.shipModel().scale[0], s.shipModel().scale[1], s.shipModel().scale[2],
                                      int(s.models[3].mode), s.phase, s.flightFrame,
                                      s.progress, s.panelTop, s.panelBottom, s.field1F5C, s.field1F60,
                                      s.field1F84, s.models[3].spin, s.cameraAngles[0], s.cameraAngles[1],
                                      s.cameraAngles[2], s.field1F54, s.field1FBC, s.field1F90, s.field1F92,
                                      s.fade, s.field1FA0, s.field1F30[0], s.field1F30[1], s.field1F30[2],
                                      s.shake[0], s.shake[1], s.shake[2], s.shaking, s.field1F4C, s.field1F88,
                                      s.field1F8C, s.field1F8E, int(s.glowA), int(s.glowB), s.field1FA2,
                                      s.previousRowAtShip, s.story, s.soundStarted, s.orbitGlow, s.orbitFading,
                                      out[planetFields - 2],
                                      out[planetFields - 1]};
    for (int i = 0; i < planetFields; ++i) out[i] = fields[i];
    for (unsigned i = 0; i < Screen::spriteCount; ++i) {
        int* v = out + planetFields + spriteValues * i;
        v[0] = s.sprites[i].x, v[1] = s.sprites[i].y, v[2] = s.sprites[i].attributes;
    }
    int* b = out + planetFields + spriteValues * Screen::spriteCount;
    for (const Body* body : allBodies(s)) {
        const int values[bodyValues] = {body->position.x, body->position.y, body->position.z, body->centre.x,
                                        body->centre.y, body->centre.z, body->parent, body->radius, body->angle,
                                        body->tilt, body->shownSpin, body->roll, body->turning, body->spin,
                                        body->size, body->screenX, body->screenY, body->shownSize};
        for (int v : values) *b++ = v;
    }
    for (unsigned k = 0; k < 10; ++k) {
        const auto& view = s.bodyModel(k);
        *b++ = view.tilt, *b++ = view.spin, *b++ = view.roll;
        *b++ = view.position.x, *b++ = view.position.y, *b++ = view.position.z;
        *b++ = view.scale[0], *b++ = view.scale[1], *b++ = view.scale[2];
    }
    for (const auto& point : s.path)
        *b++ = point.position.x, *b++ = point.position.y, *b++ = point.position.z, *b++ = point.distance, *b++ = point.heading;
}
} // namespace

// Operation 0 places body `argument`, 1 slides the buttons to layout
// `argument`, 2 runs the departure question, 3 turns the focused planet and
// 4 spins planet 5, 5 closes in on the focused planet with the brightness in
// the last field, 6 blinks the chosen place, 7 turns with planet 5 and 8 moves
// the moons, 9 takes a tap on the place buttons, 10 one on the system and 11
// plans the flight, 12 moves the ship along it, 13 slides the panel and 14
// to 18 run states 2 to 6, 19 and 20 states 0 and 1, 21 to 57 states 7 to 43. The
// random numbers are 3, 10, 17, ... below each limit in turn. `flags` lists the story flags that are set, ending in -1.
// Events: sounds as their numbers, then 100 finish, 101 plan flight, 102
// close text, 103 reset text, 104 open the question, 105 show it, 107 show
// the planet's name, 110 draw the orbits, 116 close the places, 117 hide the name,
// 118 show the planets' text, 119 and 120 the texts of entering a planet,
// 130 to 139 and an alpha the fading of a body's model, 141 a material and its alpha, 150 with a sound
// stopping it.
// Draws the trail of the flight (flying 0 or 1), or the orbits (2), from the state as planetScreenRun takes it,
// with the camera's 4x3 matrix; `writes` gets each register and value in
// turn, and the count of writes comes back.
extern "C" int planetTrailRun(int* state, int flying, const int* camera, const int16_t* sinCos, uint32_t* writes,
                              int capacity) {
    Screen screen;
    readPlanet(screen, state);
    // Models 0 to 3 and 14 come after the layers, and win over the fields that copy them.
    constexpr unsigned extraModels[5] = {0, 1, 2, 3, 14};
    const int* extras = state + planetFields + spriteValues * Screen::spriteCount + bodyValues * bodyCount + 90 +
                        5 * 65 + 32;
    for (unsigned k = 0; k < 5; ++k) {
        auto& model = screen.models[extraModels[k]];
        const int* v = extras + 10 * k;
        model.mode = uint32_t(v[0]), model.tilt = uint16_t(v[1]), model.spin = uint16_t(v[2]), model.roll = uint16_t(v[3]);
        model.scale = {v[4], v[5], v[6]}, model.position = {v[7], v[8], v[9]};
    }
    std::array<int32_t, 12> matrix{};
    for (unsigned i = 0; i < 12; ++i) matrix[i] = camera[i];
    int count = 0;
    const auto record = [&](uint32_t address, uint32_t value) {
        if (count < capacity) writes[2 * count] = address, writes[2 * count + 1] = value;
        ++count;
    };
    if (flying >= 2)
        screen.drawOrbits(matrix, {nullptr, sinCos}, record);
    else
        screen.drawTrail(flying != 0, matrix, {nullptr, sinCos}, record);
    writePlanet(screen, state);
    return count;
}

extern "C" int planetScreenRun(int* state, int operation, int argument, int tapped, int held, int x, int y,
                               int pressed, const int* flags, const int16_t* arctangent, const int16_t* sinCos,
                               int* events, int storyEvent) {
    Screen screen;
    readPlanet(screen, state);
    std::array<spectrobes::planet::Layers, 2> layers{};
    constexpr unsigned extraModels[5] = {0, 1, 2, 3, 14};
    int* layerValues = state + planetFields + spriteValues * Screen::spriteCount + bodyValues * bodyCount + 90 + 5 * 65;
    for (unsigned e = 0; e < 2; ++e)
        for (unsigned i = 0; i < 4; ++i) {
            const int* v = layerValues + 16 * e + 4 * i;
            layers[e].mode[i] = uint32_t(v[0]), layers[e].scroll[i] = {v[1], v[2]}, layers[e].dirty[i] = uint32_t(v[3]);
        }
    for (unsigned k = 0; k < 5; ++k) {
        auto& model = screen.models[extraModels[k]];
        const int* v = layerValues + 32 + 10 * k;
        model.mode = uint32_t(v[0]), model.tilt = uint16_t(v[1]), model.spin = uint16_t(v[2]), model.roll = uint16_t(v[3]);
        model.scale = {v[4], v[5], v[6]}, model.position = {v[7], v[8], v[9]};
    }
    const spectrobes::AngleTables angles{arctangent, sinCos};
    int count = 0;
    unsigned randomCalls = 0;
    Screen::Host host{
        [&](Screen::Sound sound) { events[count++] = sound; },
        [&] { events[count++] = 100; },
        [&] { events[count++] = 101; },
        [&] { events[count++] = 102; },
        [&] { events[count++] = 103; },
        [=](unsigned flag) {
            for (const int* f = flags; *f >= 0; ++f)
                if (unsigned(*f) == flag) return true;
            return false;
        },
        [&] { events[count++] = 104; },
        [&] { events[count++] = 105; },
        [&] { events[count++] = 110; },
        [&] { events[count++] = 116; },
        [&] { events[count++] = 107; },
        [&] { events[count++] = 117; },
        [&] { events[count++] = 118; },
        [&] { events[count++] = 119; },
        [&] { events[count++] = 120; },
        planet_screen_test::projectForTest,
        [&](unsigned body, unsigned alpha) { events[count++] = 130 + int(body), events[count++] = int(alpha); },
        [&](uint16_t limit) { return uint16_t((7 * randomCalls++ + 3) % limit); },
        [&] { screen.alignBeacon(angles); },
        [&](unsigned text, unsigned value) { events[count++] = 141, events[count++] = int(text), events[count++] = int(value); },
        [&](unsigned sound) { events[count++] = 150, events[count++] = int(sound); },
        [=] { return uint16_t(storyEvent); },
    };
    bool hit = false;
    const Screen::Input input{tapped != 0, x, y, uint16_t(pressed), held != 0};
    switch (operation) {
    case 0: screen.bodies[argument].place(screen.bodies, angles); break;
    case 1: screen.slideButtons(unsigned(argument)); break;
    case 2: screen.departureQuestion(input, angles, host); break;
    case 3: screen.turnPlanet(input, host); break;
    case 4: screen.spinPlanet(input, host); break;
    case 5: screen.zoomIn(state[planetFields - 1], layers[0], layers[1], host); break;
    case 6: screen.blinkChosen(host); break;
    case 7: screen.turnWithPlanet(host); break;
    case 8: screen.orbitMoons(host); break;
    case 9: hit = screen.placeTap(input, host); break;
    case 10: screen.planetTap(input, angles, host); break;
    case 11: screen.planFlight(angles); break;
    case 12: screen.advanceFlight(); break;
    case 13: screen.slidePanel(argument != 0, layers[0], layers[1]); break;
    case 14: screen.choosePlace(input, state[planetFields - 1], layers[0], layers[1], angles, host); break;
    case 15: screen.leavePlaces(layers[0], layers[1], angles, host); break;
    case 16: screen.leaveScreen(host); break;
    case 17: screen.placeChosen(state[planetFields - 1], layers[0], layers[1], angles, host); break;
    case 18: screen.askDeparture(input, angles, host); break;
    case 19: screen.choosePlanet(input, state[planetFields - 1], angles, host); break;
    case 20: screen.enterPlanet(host); break;
    case 21: screen.depart(state[planetFields - 1], layers[0], layers[1], angles, host); break;
    case 22: screen.flyOut(state[planetFields - 1], host); break;
    case 23: screen.flyOn(host); break;
    case 24: screen.arrive(angles, host); break;
    case 25: screen.settle(angles, host); break;
    case 26: screen.land(host); break;
    case 27: screen.afterLanding(host); break;
    case 28: screen.runIn(angles, host); break;
    case 29: screen.closeUp(angles, host); break;
    case 30: screen.leaveForPlace(angles, host); break;
    case 31: screen.storyStart(angles, host); break;
    case 32: screen.storyRun(angles, host); break;
    case 33: screen.storyArrive(angles, host); break;
    case 34: screen.storyWait(); break;
    case 35: screen.storyOver(host); break;
    case 36: screen.storyLeave(angles, host); break;
    case 37: screen.storyEnd(host); break;
    case 38: screen.turnAtPlanet8(angles, host); break;
    case 39: screen.watchPlanet8(host); break;
    case 40: screen.afterPlanet8(host); break;
    case 41: screen.glowUp(host); break;
    case 42: screen.planet8Away(angles, host); break;
    case 43: screen.planet8Gone(angles, host); break;
    case 44: screen.toPlanet9(angles, host); break;
    case 45: screen.darkenOther(state[planetFields - 2], host); break;
    case 46: screen.besidePlanet9(state[planetFields - 2], host); break;
    case 47: screen.flyFromPlanet9(angles, host); break;
    case 48: screen.darkenForPlanet9(state[planetFields - 2], angles, host); break;
    case 49: screen.besidePlanet5(state[planetFields - 2], host); break;
    case 50: screen.besidePlanet5Centre(state[planetFields - 2], host); break;
    case 52: screen.flyFromPlanet5(angles, host); break;
    case 51: screen.besidePlanet5(state[planetFields - 2], host, 42); break;
    case 53: screen.leavePlanet5(angles, host); break;
    case 54: screen.flyFromCentre(angles, host); break;
    case 55: screen.leaveFromCentre(angles, host); break;
    case 56: screen.flyFromPlanet5(angles, host, 43); break;
    case 57: screen.leavePlanet5(angles, host, 364); break;
    }
    writePlanet(screen, state);
    for (unsigned k = 0; k < 5; ++k) {
        const auto& model = screen.models[extraModels[k]];
        int* v = layerValues + 32 + 10 * k;
        const int values[10] = {int(model.mode), model.tilt, model.spin, model.roll, model.scale[0], model.scale[1],
                                model.scale[2], model.position.x, model.position.y, model.position.z};
        for (int i = 0; i < 10; ++i) v[i] = values[i];
    }
    for (unsigned e = 0; e < 2; ++e)
        for (unsigned i = 0; i < 4; ++i) {
            int* v = layerValues + 16 * e + 4 * i;
            v[0] = int(layers[e].mode[i]), v[1] = layers[e].scroll[i].x, v[2] = layers[e].scroll[i].y;
            v[3] = int(layers[e].dirty[i]);
        }
    return hit ? -1 - count : count;
}
#endif
