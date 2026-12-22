// What the app knows of a running scene.
#pragma once

#include "console.hpp"
#include "model_world.hpp"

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
    struct Space { const GeometryEngine* engine; const Display3d* display; };
    // Set by the host: the main part of the display as it shows now, 256 by 192 colors of 16 bits. Without it, black.
    std::function<void(uint8_t*)> photograph;
    virtual ModelWorld* models3d() { return nullptr; }
    virtual Space space() const { return {}; }  // for the 3D layer of the main part
};

} // namespace app
