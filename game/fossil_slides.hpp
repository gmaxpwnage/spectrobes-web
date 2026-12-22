#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// The slides that explain how fossils are cleaned (02099108, `Seq_FossExp`).
// Every slide shows a picture above and a text below. After a while an arrow
// asks for a tap. The title and the last picture pass on their own.
class FossilSlides {
public:
    enum class State { loading, opening, waiting, reading, closing, cleaning, left };

    struct Slide {
        int picture;  // In the order of the slides.
        int text;     // In the language pack. Without one nothing has to be read.
        int wait;     // Frames until the arrow, or until the next slide.
    };

    static constexpr int noText = 0, white = 16, tapSound = 2;
    static constexpr std::array<Slide, 6> slides{{
        {0, noText, 92}, {1, 0x511, 72}, {2, 0x512, 104}, {3, 0x513, 128}, {4, 0x514, 128}, {5, noText, 22}}};
    // 02099790 to 02099B0C. The pictures are sprites in the middle of the screen, and the arrow is at (220, 80).
    static constexpr std::array<uint32_t, 6> looks{0x0209E7C8, 0x0209E798, 0x0209E7BC, 0x0209E7E0, 0x0209E78C, 0x0209E7B0};
    static constexpr uint32_t arrowLook = 0x0209E7D4;
    static constexpr int pictureX = 128, pictureY = 96, arrowX = 220, arrowY = 80;
    // 0209A030. The text lies in a frame of 200 pixels, centered by its longest line.
    static constexpr int textX(int width) { return (200 - width) / 2; }
    static constexpr int textY = 4;

    State current() const { return state; }
    bool finished() const { return state == State::left; }
    // Nothing is visible before the title.
    int picture() const { return slide < 0 ? -1 : slides[slide].picture; }
    // The text stays until the next one replaces it.
    int text() const { return shownText; }
    // All layers are switched on together with the first text.
    bool layersShown() const { return shownText != noText; }
    bool arrow() const { return arrowShown; }
    int whiteness() const { return brightness; }

    template<class Host>
    void update(bool tapped, Host&& host) {
        switch (state) {
        case State::loading:
            if (++frames < 3) return;
            slide = 0;
            state = State::opening;
            return;
        case State::opening:
            if (--brightness) return;
            wait = slides[slide].wait;
            state = State::waiting;
            return;
        case State::waiting:
            if (toShow) show();
            if (--wait) return;
            if (slides[slide].text != noText) {
                arrowShown = true;
                state = State::reading;
            } else {
                next();
            }
            return;
        case State::reading:
            if (!tapped) return;
            arrowShown = false;
            host.sound(tapSound);
            next();
            return;
        case State::closing:
            // Two frames pass between the last picture and the fade.
            if (++frames <= 2) return;
            if (++brightness < white) return;
            frames = 0;
            state = State::cleaning;
            return;
        case State::cleaning:
            // One frame ends the fade, another one frees the pictures.
            if (++frames < 3) return;
            host.leave();
            state = State::left;
            return;
        case State::left:
            return;
        }
    }

private:
    void next() {
        if (slide + 1 == int(slides.size())) {
            frames = 0;
            state = State::closing;
            return;
        }
        toShow = true;  // In the next frame.
        state = State::waiting;
    }
    void show() {
        toShow = false;
        ++slide;
        wait = slides[slide].wait;
        if (slides[slide].text != noText) shownText = slides[slide].text;
    }

    State state = State::loading;
    int frames = 0, slide = -1, wait = 0, shownText = noText, brightness = white;
    bool arrowShown = false, toShow = false;
};

} // namespace spectrobes
