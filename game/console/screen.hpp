// What the app knows of a running scene.
#pragma once

#include "console.hpp"
#include "../graphics/model_world.hpp"

namespace app {

class Screen {
public:
    virtual ~Screen() = default;
    // One frame and the blank after it. False once the scene is over.
    virtual bool frame(const Input& input) = 0;
    // Of the main and the second part of the display. The main one can be on either screen.
    virtual const ScreenRegisters& registers(bool second) const = 0;
    virtual bool mainBelow() const { return false; }
    // True while the main part draws the two screens in turn. The second part then shows the last picture of the other one,
    // which the console captures: below as layer 3, above as sprites.
    virtual bool halves() const { return false; }
    // Set while the display captures each picture and shows it mixed with the one before: the parts of both, in sixteenths.
    // `picture` changes with every new picture of the models.
    struct Trail { unsigned now, before, picture; };
    // How far each line of layer 3 of the main part has moved to the left, for scenes that change it line by line
    virtual const uint8_t* sway() const { return nullptr; }
    virtual std::optional<Trail> trail() const { return {}; }
    // A film instead of the main part's layers: 256 by 192 pixels of four bytes. `number` changes with every picture.
    struct Film { const uint8_t* colors = nullptr; unsigned number = 0; };
    virtual const Film* cinema() const { return nullptr; }
    struct Space { const GeometryEngine* engine; const Display3d* display; };
    // Set by the host: the main part of the display as it shows now, 256 by 192 colors of 16 bits. Without it, black.
    std::function<void(uint8_t*)> photograph;
    virtual ModelWorld* models3d() { return nullptr; }
    virtual Space space() const { return {}; }  // for the 3D layer of the main part
};

} // namespace app
