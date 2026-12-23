// Draws both screens on the GPU with WebGL 2, from the console's memory as it is. The polygons of the geometry engine
// become a picture with the resolution of the canvas, the sprites one with the console's. The last pass finds the two topmost of layers, sprites and backdrop for each pixel and mixes them. display.hpp
// draws the same on the processor and is only for tests.
#pragma once

#include <GLES3/gl3.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "../game/graphics/display_registers.hpp"
#include "../game/console/geometry_engine.hpp"
#include "../game/console/memory.hpp"

namespace app {

class Renderer {
public:
    static constexpr int width = 256, height = 192, gap = 90;  // the hinge of the console on the page

    // How the picture is made. `samples` smooths the edges of the 3D, `filtered` its textures, and `smooth` keeps the
    // steps between the console's colors: it mixes, fades and shades without rounding to 15 bits.
    struct Look { int samples = 4; bool filtered = true, smooth = true; };
    static constexpr Look original{0, false, false};
    void setLook(Look wanted) { look = wanted, spaceScale = 0; }

    // The canvas holds the upper screen, a gap and the lower screen, `scale` times as large as on the console.
    explicit Renderer(const char* canvas) {
        EmscriptenWebGLContextAttributes wanted;
        emscripten_webgl_init_context_attributes(&wanted);
        wanted.majorVersion = 2, wanted.alpha = false, wanted.antialias = false, wanted.depth = false;
        context = emscripten_webgl_create_context(canvas, &wanted);
        if (context <= 0) throw std::runtime_error("This browser cannot draw with WebGL 2.");
        emscripten_webgl_make_context_current(context);
        sprites = link(spriteVertex, spriteFragment);
        screen = link(screenVertex, screenFragment);
        glGenVertexArrays(1, &none);
        glBindVertexArray(none);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        space = link(spaceVertex, spaceFragment);
        texels = texture(GL_R8UI, 1024, 512), texelColors = texture(GL_R16UI, 256, 192);
        glGenVertexArrays(1, &corners), glGenBuffers(1, &cornerBuffer);
        glBindVertexArray(corners), glBindBuffer(GL_ARRAY_BUFFER, cornerBuffer);
        using Vertex = GeometryEngine::Vertex;
        const auto part = [](unsigned i) { return reinterpret_cast<void*>(size_t(i * 4)); };
        glVertexAttribPointer(0, 4, GL_FLOAT, false, sizeof(Vertex), part(0));
        glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(Vertex), part(4));
        glVertexAttribPointer(2, 2, GL_FLOAT, false, sizeof(Vertex), part(7));
        glVertexAttribIPointer(3, 3, GL_UNSIGNED_INT, sizeof(Vertex), part(9));
        for (GLuint i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
        glBindVertexArray(none);
        glGenFramebuffers(1, &spaceTarget), glGenFramebuffers(1, &spaceResolved);
        glGetIntegerv(GL_MAX_SAMPLES, &mostSamples);
        for (auto& set : memory) {
            set[tiles] = texture(GL_R8UI, 1024, 128), set[objects] = texture(GL_R8UI, 1024, 128);
            set[colors] = texture(GL_R16UI, 256, 2), set[table] = texture(GL_R16UI, 4, 128);
        }
        spriteColors = texture(GL_RG16UI, width, height);
        glGenRenderbuffers(1, &spriteDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, spriteDepth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, width, height);
        glGenFramebuffers(1, &spriteTarget);
        glBindFramebuffer(GL_FRAMEBUFFER, spriteTarget);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, spriteColors, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, spriteDepth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("The GPU cannot draw the sprites.");
        for (const auto program : {sprites, screen}) {
            glUseProgram(program);
            for (int i = 0; i < 8; ++i) glUniform1i(glGetUniformLocation(program, names[i]), i);
        }
        glUseProgram(space);
        glUniform1i(glGetUniformLocation(space, "texels"), 0), glUniform1i(glGetUniformLocation(space, "texelColors"), 1);
    }

    // The 3D layer, once per picture of the main part of the display
    void drawSpace(Memory& m, const GeometryEngine::Picture& picture, const Display3d& d, int scale) {
        size(scale);
        if (loaded != m.textureChanges) {
            loaded = m.textureChanges;
            fill(texels, 1024, 512, GL_UNSIGNED_BYTE, m.at(Memory::textureBase, 0x80000));
            fill(texelColors, 256, 192, GL_UNSIGNED_SHORT, m.at(Memory::textureColors, 0x18000));
        }
        glBindFramebuffer(GL_FRAMEBUFFER, spaceTarget);
        glViewport(0, 0, width * scale, height * scale);
        const float opacity = float(d.clearColor >> 16 & 31) / 31;
        float back[4]{0, 0, 0, opacity};
        for (int i = 0; i < 3; ++i) back[i] = float(d.clearColor >> 5 * i & 31) / 31 * opacity;
        glDepthMask(GL_TRUE), glStencilMask(0xFF);
        const float covered[4]{opacity > 0 ? 1.f : 0.f, 0, 0, 0};
        glClearBufferfv(GL_COLOR, 0, back), glClearBufferfv(GL_COLOR, 1, covered);
        glClearBufferfi(GL_DEPTH_STENCIL, 0, float(d.clearDepth & 0x7FFF) / 0x7FFF, 0);
        if (picture.vertices.empty()) return resolve(scale);
        glBindVertexArray(corners);
        glBindBuffer(GL_ARRAY_BUFFER, cornerBuffer);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(picture.vertices.size() * sizeof picture.vertices[0]), picture.vertices.data(), GL_STREAM_DRAW);
        glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, texels);
        glActiveTexture(GL_TEXTURE1), glBindTexture(GL_TEXTURE_2D, texelColors);
        glUseProgram(space);
        const auto at = [&](const char* name) { return glGetUniformLocation(space, name); };
        glUniform1i(at("depthIsW"), picture.depthIsW);
        glUniform1i(at("filtered"), look.filtered), glUniform1i(at("smooth_"), look.smooth);
        glUniform1ui(at("control"), d.control);
        std::array<GLuint, 32> toon, fog;
        std::copy(d.toon.begin(), d.toon.end(), toon.begin()), std::copy(d.fog.begin(), d.fog.end(), fog.begin());
        glUniform1uiv(at("toon"), 32, toon.data()), glUniform1uiv(at("fogTable"), 32, fog.data());
        glUniform2ui(at("fog"), d.fogColor, d.fogOffset);
        glEnable(GL_DEPTH_TEST), glEnable(GL_STENCIL_TEST), glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD), glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        for (const auto& b : picture.batches) {
            const bool shadow = (b.attributes >> 4 & 3) == 3;
            const GLint number = GLint(b.attributes >> 24 & 63);
            glDepthFunc(b.attributes & 0x4000 ? GL_LEQUAL : GL_LESS);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glStencilMask(0x7F);
            // Pass 1 is for the opaque texels of a translucent polygon, 2 for the others.
            const auto pass = [&](int which, bool depth) {
                glUniform1i(at("pass"), which), glDepthMask(depth);
                glDrawArrays(b.lines ? GL_LINES : GL_TRIANGLES, GLint(b.first), GLsizei(b.count));
            };
            if (shadow && number == 0) {  // the mask: where it is behind something
                glColorMask(false, false, false, false);
                glStencilMask(0x80), glStencilFunc(GL_ALWAYS, 0x80, 0xFF), glStencilOp(GL_KEEP, GL_REPLACE, GL_KEEP);
                pass(0, false);
                continue;
            }
            if (shadow) {
                glStencilMask(0xFF), glStencilFunc(GL_EQUAL, 0x80, 0x80), glStencilOp(GL_ZERO, GL_ZERO, GL_ZERO);
                pass(0, false);
                continue;
            }
            // Translucent polygons with the same number do not cover each other.
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            if (!b.translucent || b.mixed) glStencilFunc(GL_ALWAYS, 0, 0x7F), pass(b.mixed ? 1 : 0, true);
            if (b.translucent) glStencilFunc(GL_NOTEQUAL, 64 | number, 0x7F), pass(b.mixed ? 2 : 0, b.attributes & 0x800);
        }
        glDisable(GL_DEPTH_TEST), glDisable(GL_STENCIL_TEST), glDisable(GL_BLEND);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBindVertexArray(none);
        resolve(scale);
    }

    // `second` picks the memory, `lower` the place on the canvas.
    void draw(Memory& m, bool second, bool lower, const spectrobes::ScreenRegisters& r, int scale) {
        compose(m, second, r, 0, lower ? 0 : (height + gap) * scale, scale);
    }
    // For screens that are drawn in turn: keep the picture of the main part, and draw the second part with the one that was
    // kept of its screen. The console keeps only the 3D of the lower screen, so what shows through it flickers there. Here it does not.
    void keep(Memory& m, bool lower, spectrobes::ScreenRegisters r, int scale) {
        if (scale != keptScale) {
            keptScale = scale;
            glActiveTexture(GL_TEXTURE0);
            for (int i = 0; i < 2; ++i) {
                glDeleteTextures(1, &kept[i]);
                kept[i] = texture(GL_RGBA8, width * scale, height * scale);
                if (!keptTarget[i]) glGenFramebuffers(1, &keptTarget[i]);
                glBindFramebuffer(GL_FRAMEBUFFER, keptTarget[i]);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, kept[i], 0);
                glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT);
            }
        }
        r.brightness = 0;
        compose(m, false, r, keptTarget[lower], 0, scale);
    }
    void drawKept(Memory& m, bool lower, const spectrobes::ScreenRegisters& r, int scale) {
        if (scale == keptScale) other = lower ? 1 : 2;
        compose(m, true, r, 0, lower ? 0 : (height + gap) * scale, scale);
        other = 0;
    }
    // For a scene whose display captures every picture and mixes it with those before it (GX mode 14), so bright things leave
    // a trail. `now` and `before` are sixteenths. Once per picture of the console, also for those that nobody sees.
    void leaveTrail(Memory& m, spectrobes::ScreenRegisters r, unsigned now, unsigned before, bool first, int scale) {
        if (scale != trailScale) {
            const int w = width * scale, h = height * scale, oldWidth = width * trailScale, oldHeight = height * trailScale;
            const bool fine = emscripten_webgl_enable_extension(context, "EXT_color_buffer_float");
            glActiveTexture(GL_TEXTURE0);
            for (size_t i = 0; i < trails.size(); ++i) {
                const GLuint old = trails[i], oldTarget = trailTargets[i];
                trails[i] = texture(i == 2 || !fine ? GL_RGBA8 : GL_RGBA16F, w, h);
                glGenFramebuffers(1, &trailTargets[i]);
                glBindFramebuffer(GL_FRAMEBUFFER, trailTargets[i]);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, trails[i], 0);
                glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT);
                if (!old) continue;
                glBindFramebuffer(GL_READ_FRAMEBUFFER, oldTarget);
                glBlitFramebuffer(0, 0, oldWidth, oldHeight, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                glDeleteFramebuffers(1, &oldTarget), glDeleteTextures(1, &old);
            }
            trailScale = scale;
        }
        r.brightness = 0;
        compose(m, false, r, trailTargets[2], 0, scale);
        glBindFramebuffer(GL_FRAMEBUFFER, trailTargets[!trail]);
        mix(trails[2], trails[trail], float(now) / 16, first ? 0 : float(before) / 16, 0, 0);
        trail = !trail;
    }
    // A picture of a film, whose pixels are four bytes
    void drawFilm(const uint8_t* pixels, unsigned number, bool lower, const spectrobes::ScreenRegisters& r, int scale) {
        if (!film) glActiveTexture(GL_TEXTURE0), film = texture(GL_RGBA8, width, height), filmNumber = number + 1;
        if (pixels && filmNumber != number) {
            glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, film);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels), filmNumber = number;
        }
        if (!cinema) cinema = link(screenVertex, filmFragment);
        const int bottom = lower ? 0 : (height + gap) * scale;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, bottom, width * scale, height * scale);
        glUseProgram(cinema);
        glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, film);
        const auto at = [&](const char* name) { return glGetUniformLocation(cinema, name); };
        glUniform1i(at("picture"), 0), glUniform1i(at("smooth_"), look.smooth), glUniform1i(at("filtered"), look.filtered), glUniform1i(at("there"), pixels != nullptr);
        glUniform2f(at("place"), float(bottom), float(scale)), glUniform1ui(at("brightness"), r.brightness);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    void drawTrail(bool lower, const spectrobes::ScreenRegisters& r, int scale) {
        const int bottom = lower ? 0 : (height + gap) * scale;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, bottom, width * scale, height * scale);
        mix(trails[trail], 0, 1, 0, r.brightness, bottom);
    }
    // The picture of the main part as the display's capture unit takes it: before the brightness, 15 bits for a pixel
    void capture(Memory& m, spectrobes::ScreenRegisters r, const GeometryEngine::Picture* picture, const Display3d* d, uint8_t* out) {
        if (picture && (r.control & 8)) drawSpace(m, *picture, *d, 1);
        if (!photoTarget) {
            glActiveTexture(GL_TEXTURE0);
            photo = texture(GL_RGBA8, width, height);
            glGenFramebuffers(1, &photoTarget);
            glBindFramebuffer(GL_FRAMEBUFFER, photoTarget);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, photo, 0);
        }
        r.brightness = 0;
        compose(m, false, r, photoTarget, 0, 1);
        std::vector<uint8_t> pixels(width * height * 4);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const uint8_t* c = &pixels[((height - 1 - y) * width + x) * 4];
                const unsigned v = 0x8000 | c[0] >> 3 | c[1] >> 3 << 5 | c[2] >> 3 << 10;
                *out++ = uint8_t(v), *out++ = uint8_t(v >> 8);
            }
    }
    // For tests: the picture as display.hpp gives it, at scale 1.
    void read(bool lower, uint32_t* out) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        std::vector<uint32_t> flipped(width * height);  // too large for the stack
        glReadPixels(0, lower ? 0 : height + gap, width, height, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
        for (int y = 0; y < height; ++y) std::copy_n(&flipped[(height - 1 - y) * width], width, out + y * width);
    }

    const uint8_t* sway = nullptr;  // see Screen::sway, for the next pictures of the main part

private:
    void compose(Memory& m, bool second, const spectrobes::ScreenRegisters& r, GLuint target, int bottom, int scale) {
        auto& set = memory[second];
        fill(set[tiles], 1024, 128, GL_UNSIGNED_BYTE, m.at(second ? 0x06200000 : 0x06000000, 0x20000));
        fill(set[objects], 1024, 128, GL_UNSIGNED_BYTE, m.at(second ? 0x06600000 : 0x06400000, 0x20000));
        fill(set[colors], 256, 2, GL_UNSIGNED_SHORT, m.at(second ? 0x05000400 : 0x05000000, 0x400));
        fill(set[table], 4, 128, GL_UNSIGNED_SHORT, m.at(second ? 0x07000400 : 0x07000000, 0x400));
        for (int i = 0; i < 4; ++i) glActiveTexture(GL_TEXTURE0 + i), glBindTexture(GL_TEXTURE_2D, set[i]);
        glActiveTexture(GL_TEXTURE4), glBindTexture(GL_TEXTURE_2D, 0);

        glBindFramebuffer(GL_FRAMEBUFFER, spriteTarget);
        glViewport(0, 0, width, height);
        const GLuint empty[4]{};
        const float far = 1;
        glDepthMask(GL_TRUE);
        glClearBufferuiv(GL_COLOR, 0, empty), glClearBufferfv(GL_DEPTH, 0, &far);
        if (r.control >> 12 & 1) {
            glEnable(GL_DEPTH_TEST), glDepthFunc(GL_LESS);
            glUseProgram(sprites);
            glUniform1ui(glGetUniformLocation(sprites, "control"), r.control);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 128);
            glDisable(GL_DEPTH_TEST);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, target);
        glViewport(0, bottom, width * scale, height * scale);
        glActiveTexture(GL_TEXTURE4), glBindTexture(GL_TEXTURE_2D, spriteColors);
        const bool has3d = !second && (r.control & 8);
        glActiveTexture(GL_TEXTURE5), glBindTexture(GL_TEXTURE_2D, has3d ? spaceColors : 0);
        glActiveTexture(GL_TEXTURE6), glBindTexture(GL_TEXTURE_2D, other ? kept[other == 1] : 0);
        glActiveTexture(GL_TEXTURE7), glBindTexture(GL_TEXTURE_2D, has3d ? spaceCover : 0);
        glUseProgram(screen);
        const auto at = [&](const char* name) { return glGetUniformLocation(screen, name); };
        glUniform1ui(at("control"), r.control);
        glUniform4ui(at("layers"), r.layers[0], r.layers[1], r.layers[2], r.layers[3]);
        glUniform4ui(at("offsetX"), r.offsets[0], r.offsets[2], r.offsets[4], r.offsets[6]);
        glUniform4ui(at("offsetY"), r.offsets[1], r.offsets[3], r.offsets[5], r.offsets[7]);
        for (int i = 0; i < 2; ++i) {
            const auto& turn = r.turns[size_t(i)];
            glUniform4i(at(i ? "turn[1]" : "turn[0]"), turn.xx, turn.xy, turn.yx, turn.yy), glUniform2i(at(i ? "start[1]" : "start[0]"), turn.x, turn.y);
        }
        glUniform4ui(at("effect"), r.blend, r.blendAlpha, r.brightness, r.blendLight);
        glUniform2f(at("place"), float(bottom), float(scale));
        std::array<GLuint, 48> lines{};
        if (!second && sway) std::memcpy(lines.data(), sway, 192);
        glUniform1uiv(at("sway"), 48, lines.data());
        glUniform1i(at("smooth_"), look.smooth), glUniform1i(at("has3d"), has3d), glUniform1i(at("other"), other);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    void mix(GLuint picture, GLuint old, float now, float before, unsigned brightness, int bottom) {
        if (!mixer) mixer = link(screenVertex, mixFragment);
        glUseProgram(mixer);
        glActiveTexture(GL_TEXTURE0), glBindTexture(GL_TEXTURE_2D, picture);
        glActiveTexture(GL_TEXTURE1), glBindTexture(GL_TEXTURE_2D, old);
        const auto at = [&](const char* name) { return glGetUniformLocation(mixer, name); };
        glUniform1i(at("picture"), 0), glUniform1i(at("old"), 1), glUniform1i(at("smooth_"), look.smooth);
        glUniform1i(at("shows"), !old), glUniform1i(at("bottom"), bottom);
        glUniform2f(at("weights"), now, before), glUniform1ui(at("brightness"), brightness);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    enum Kind { tiles, objects, colors, table };
    static constexpr const char* names[] = {"tiles", "objects", "colors", "table", "sprites", "space", "kept", "cover"};
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context;
    GLuint sprites, screen, none, spriteColors, spriteDepth, spriteTarget;
    std::array<std::array<GLuint, 4>, 2> memory{};
    GLuint space, corners, cornerBuffer, texels, texelColors, spaceTarget, spaceResolved, spaceColors = 0, spaceCover = 0, spaceDepth = 0;
    std::array<GLuint, 2> sampled{};  // the colors, and which samples of a pixel have something
    int mostSamples = 0;
    Look look;
    unsigned loaded = 0;
    int spaceScale = 0;
    GLuint photo = 0, photoTarget = 0;
    std::array<GLuint, 2> kept{}, keptTarget{};  // of the upper and the lower screen
    int keptScale = 0, other = 0;
    std::array<GLuint, 3> trails{}, trailTargets{};  // two that take turns, and the newest picture
    GLuint mixer = 0, cinema = 0, film = 0;
    unsigned filmNumber = 0;
    bool trail = false;
    int trailScale = 0;

    void size(int scale) {
        if (scale == spaceScale) return;
        spaceScale = scale;
        const int w = width * scale, h = height * scale, samples = std::min(look.samples, mostSamples);
        glDeleteTextures(1, &spaceColors), glDeleteTextures(1, &spaceCover);
        glDeleteRenderbuffers(2, sampled.data()), glDeleteRenderbuffers(1, &spaceDepth);
        glActiveTexture(GL_TEXTURE0);
        spaceColors = texture(GL_RGBA8, w, h), spaceCover = texture(GL_R8, w, h);
        const auto storage = [&](GLuint& buffer, GLenum format) {
            glGenRenderbuffers(1, &buffer), glBindRenderbuffer(GL_RENDERBUFFER, buffer);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, w, h);
        };
        storage(sampled[0], GL_RGBA8), storage(sampled[1], GL_R8), storage(spaceDepth, GL_DEPTH32F_STENCIL8);
        const GLenum both[]{GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        const auto check = [] {
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("The GPU cannot draw the 3D layer.");
        };
        glBindFramebuffer(GL_FRAMEBUFFER, spaceTarget);
        for (int i = 0; i < 2; ++i) glFramebufferRenderbuffer(GL_FRAMEBUFFER, both[i], GL_RENDERBUFFER, sampled[i]);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, spaceDepth);
        glDrawBuffers(2, both), check();
        glBindFramebuffer(GL_FRAMEBUFFER, spaceResolved);
        glFramebufferTexture2D(GL_FRAMEBUFFER, both[0], GL_TEXTURE_2D, spaceColors, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, both[1], GL_TEXTURE_2D, spaceCover, 0);
        check();
    }
    // The samples of each pixel become one color and the part of the pixel that has something.
    void resolve(int scale) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, spaceTarget), glBindFramebuffer(GL_DRAW_FRAMEBUFFER, spaceResolved);
        const GLenum first[]{GL_COLOR_ATTACHMENT0, GL_NONE}, second[]{GL_NONE, GL_COLOR_ATTACHMENT1};
        const int w = width * scale, h = height * scale;
        glReadBuffer(GL_COLOR_ATTACHMENT0), glDrawBuffers(2, first), glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glReadBuffer(GL_COLOR_ATTACHMENT1), glDrawBuffers(2, second), glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
    }

    static GLuint texture(GLenum format, int w, int h) {
        GLuint id;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexStorage2D(GL_TEXTURE_2D, 1, format, w, h);
        for (GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, p, GL_NEAREST);
        return id;
    }
    static void fill(GLuint id, int w, int h, GLenum type, const void* data) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RED_INTEGER, type, data);
    }
    static GLuint link(const char* vertex, const char* fragment) {
        const GLuint program = glCreateProgram();
        for (const auto& [kind, body] : {std::pair{GL_VERTEX_SHADER, vertex}, {GL_FRAGMENT_SHADER, fragment}}) {
            const GLuint shader = glCreateShader(kind);
            const char* parts[] = {"#version 300 es\nprecision highp float; precision highp int; precision highp usampler2D;\n", common, body};
            glShaderSource(shader, 3, parts, nullptr);
            glCompileShader(shader);
            glAttachShader(program, shader);
            int good;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &good);
            if (!good) {
                char text[1000];
                glGetShaderInfoLog(shader, sizeof text, nullptr, text);
                throw std::runtime_error(std::string("The GPU refused a program: ") + text);
            }
        }
        glLinkProgram(program);
        int good;
        glGetProgramiv(program, GL_LINK_STATUS, &good);
        if (!good) throw std::runtime_error("The GPU refused a program.");
        return program;
    }

    static constexpr const char* spaceVertex = R"(
layout(location = 0) in vec4 place;
layout(location = 1) in vec3 color;
layout(location = 2) in vec2 texel;
layout(location = 3) in uvec3 look;
centroid out vec3 shade;
centroid out vec2 at;
flat out uvec3 how;
void main() { gl_Position = place, shade = color, at = texel, how = look; }
)";
    static constexpr const char* spaceFragment = R"(
uniform usampler2D texels, texelColors;
uniform bool depthIsW, filtered;
uniform int pass;
uniform uint toon[32], fogTable[32];
uniform uvec2 fog;
centroid in vec3 shade;
centroid in vec2 at;
flat in uvec3 how;
layout(location = 0) out vec4 result;
layout(location = 1) out vec4 covered;
uint texelByte(uint i) { i &= 0x7FFFFu; return texelFetch(texels, ivec2(i & 1023u, i >> 10), 0).r; }
uint texelHalf(uint i) { return texelByte(i) | texelByte(i + 1u) << 8; }
uvec3 colorAt(uint i) { uint c = texelFetch(texelColors, ivec2(i & 255u, i >> 8), 0).r; return uvec3(c, c >> 5, c >> 10) & 31u; }
uvec3 split(uint c) { return uvec3(c, c >> 5, c >> 10) & 31u; }
// Colors have 6 bits from here on, opacity 5.
uvec3 wide(uvec3 c) { return c * 2u + min(c, uvec3(1)); }
int wrap(int v, int n, bool repeats, bool mirrors) {
    if (!repeats) return clamp(v, 0, n - 1);
    return mirrors && (v & n) != 0 ? n - 1 - (v & n - 1) : v & n - 1;
}
uvec4 texelAt(ivec2 p) {
    uint image = how.y, format = image >> 26 & 7u;
    ivec2 n = ivec2(8 << (image >> 20 & 7u), 8 << (image >> 23 & 7u));
    uint x = uint(wrap(p.x, n.x, (image >> 16 & 1u) != 0u, (image >> 18 & 1u) != 0u));
    uint y = uint(wrap(p.y, n.y, (image >> 17 & 1u) != 0u, (image >> 19 & 1u) != 0u));
    uint start = (image & 0xFFFFu) << 3, i = y * uint(n.x) + x, from = how.z << (format == 2u ? 2 : 3), v;
    bool clear = (image >> 29 & 1u) != 0u;
    if (format == 1u) { v = texelByte(start + i); uint a = v >> 5; return uvec4(wide(colorAt(from + (v & 31u))), a * 4u + a / 2u); }
    if (format == 6u) { v = texelByte(start + i); return uvec4(wide(colorAt(from + (v & 7u))), v >> 3); }
    if (format == 7u) { v = texelHalf(start + i * 2u); return uvec4(wide(split(v)), (v >> 15) * 31u); }
    if (format == 5u) {
        uint block = start + (y >> 2) * uint(n.x) + (x & ~3u);
        uint extra = 0x20000u + ((block & 0x1FFFFu) >> 1) + ((block & 0x40000u) != 0u ? 0x10000u : 0u);
        uint kind = texelHalf(extra), base = (how.z << 3) + (kind & 0x3FFFu) * 2u;
        v = texelByte(block + (y & 3u)) >> 2u * (x & 3u) & 3u;
        kind >>= 14;
        if (v < 2u || kind == 2u) return uvec4(wide(colorAt(base + v)), 31);
        uvec3 a = wide(colorAt(base)), b = wide(colorAt(base + 1u));
        if (kind == 3u) return uvec4(v == 2u ? (a * 5u + b * 3u) / 8u : (a * 3u + b * 5u) / 8u, 31);
        if (v == 3u) return uvec4(0);
        return kind == 0u ? uvec4(wide(colorAt(base + 2u)), 31) : uvec4((a + b) / 2u, 31);
    }
    v = format == 2u ? texelByte(start + i / 4u) >> 2u * (i & 3u) & 3u : format == 3u ? texelByte(start + i / 2u) >> 4u * (i & 1u) & 15u : texelByte(start + i);
    return uvec4(wide(colorAt(from + v)), clear && v == 0u ? 0 : 31);
}
// Four texels around a point, each as heavy as it is opaque, so that the color of clear ones does not show.
vec4 mixed(vec2 p) {
    p -= 0.5;
    ivec2 corner = ivec2(floor(p));
    vec2 f = p - vec2(corner);
    vec4 sum = vec4(0);
    for (int i = 0; i < 4; ++i) {
        ivec2 step_ = ivec2(i & 1, i >> 1);
        vec4 t = vec4(texelAt(corner + step_));
        vec2 w = mix(1.0 - f, f, vec2(step_));
        sum += vec4(t.rgb * t.a, t.a) * w.x * w.y;
    }
    return sum;
}
vec4 lookup(vec2 across, vec2 down, bool decal) {
    if (!filtered) return vec4(texelAt(ivec2(floor(at))));
    // Where a texture is smaller on the screen than it is, one point would skip texels.
    float reach = max(length(across), length(down));
    int n = reach > 3.0 ? 4 : reach > 1.0 ? 2 : 1;
    vec4 sum = vec4(0);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            sum += mixed(at + across * ((float(x) + 0.5) / float(n) - 0.5) + down * ((float(y) + 0.5) / float(n) - 0.5));
    sum /= float(n * n);
    vec4 t = vec4(sum.a > 0.0 ? sum.rgb / sum.a : vec3(0), sum.a);
    uint format = how.y >> 26 & 7u;
    // Textures without half clear texels keep a sharp outline. It would need sorting otherwise.
    if (format != 1u && format != 6u && !decal) t.a = t.a < 15.5 ? 0.0 : 31.0;
    return t;
}
void main() {
    vec2 across = dFdx(at), down = dFdy(at);
    uint kind = how.x >> 4 & 3u, opacity = how.x >> 16 & 31u;
    if (opacity == 0u) opacity = 31u;
    vec3 light = clamp(shade, 0.0, 63.0);
    vec4 v = vec4(smooth_ ? light : floor(light + 0.5), opacity), color = v;
    bool highlight = (control >> 1 & 1u) != 0u;
    vec3 band = vec3(wide(split(toon[uint(v.r) >> 1])));
    if (kind == 2u) v.rgb = highlight ? v.rrr : band;
    if ((how.y >> 26 & 7u) != 0u && (control & 1u) != 0u) {
        vec4 t = lookup(across, down, kind == 1u);
        if (kind == 1u) color = vec4(whole((t.rgb * t.a + v.rgb * (31.0 - t.a)) / 31.0), v.a);
        else if (smooth_) color = vec4(t.rgb * v.rgb / 63.0, t.a * v.a / 31.0);  // the console's sum below needs its rounding: clear stays clear
        else color = whole(vec4(((t.rgb + 1.0) * (v.rgb + 1.0) - 1.0) / 64.0, ((t.a + 1.0) * (v.a + 1.0) - 1.0) / 32.0));
    } else color = v;
    if (kind == 2u && highlight) color.rgb = min(color.rgb + band, vec3(63));
    if (color.a < 0.5 || pass == 1 && color.a < 30.5 || pass == 2 && color.a >= 30.5) discard;
    float depth = depthIsW ? 1.0 / gl_FragCoord.w * 4096.0 / 16777215.0 : gl_FragCoord.z;
    if ((how.x >> 14 & 1u) != 0u) depth -= 512.0 / 16777215.0;
    gl_FragDepth = clamp(depth, 0.0, 1.0);
    if ((control >> 7 & 1u) != 0u && (how.x >> 15 & 1u) != 0u) {
        int width = 1024 >> (control >> 8 & 15u);
        float thick;
        if (smooth_ && width > 0) {  // between the steps of the table
            float place = clamp((depth * 32767.0 - float(fog.y & 0x7FFFu)) / float(width) - 1.0, 0.0, 31.0);
            int step_ = int(place);
            thick = mix(float(fogTable[step_] & 127u), float(fogTable[min(step_ + 1, 31)] & 127u), fract(place));
        } else {
            int past = int(depth * 32767.0) - int(fog.y & 0x7FFFu);
            int step_ = width > 0 ? past / width - 1 : past >= 0 ? 31 : 0;
            thick = float(fogTable[clamp(step_, 0, 31)] & 127u);
        }
        if (thick == 127.0) thick = 128.0;
        if ((control >> 6 & 1u) == 0u) color.rgb = whole((vec3(wide(split(fog.x))) * thick + color.rgb * (128.0 - thick)) / 128.0);
        color.a = whole((float(fog.x >> 16 & 31u) * thick + color.a * (128.0 - thick)) / 128.0);
    }
    float a = (control >> 3 & 1u) != 0u ? min(color.a / 31.0, 1.0) : 1.0;
    result = vec4(min(color.rgb / 63.0, vec3(1)) * a, a);
    covered = vec4(1, 1, 1, a);
}
)";
    static constexpr const char* common = R"(
uniform usampler2D tiles, objects, colors, table, sprites;
uniform bool smooth_;
float whole(float v) { return smooth_ ? v : floor(v + 0.001); }
vec3 whole(vec3 v) { return smooth_ ? v : floor(v + 0.001); }
vec4 whole(vec4 v) { return smooth_ ? v : floor(v + 0.001); }
uniform uint control;
uint colorOf(uint i) { return texelFetch(colors, ivec2(i & 255u, i >> 8), 0).r & 0x7FFFu; }
uint byteOf(usampler2D from, uint at) { at &= 0x1FFFFu; return texelFetch(from, ivec2(at & 1023u, at >> 10), 0).r; }
uint nibbleOf(usampler2D from, uint at, uint x) { return byteOf(from, at) >> ((x & 1u) * 4u) & 15u; }
)";
    static constexpr const char* spriteVertex = R"(
flat out uvec3 item;
flat out ivec2 size, frame;
flat out ivec4 matrix;
out vec2 inside;
int number(int row) { int v = int(texelFetch(table, ivec2(3, row), 0).r); return v >= 32768 ? v - 65536 : v; }
void main() {
    uvec3 a = uvec3(texelFetch(table, ivec2(0, gl_InstanceID), 0).r, texelFetch(table, ivec2(1, gl_InstanceID), 0).r,
                    texelFetch(table, ivec2(2, gl_InstanceID), 0).r);
    item = a;
    gl_Position = vec4(2, 2, 2, 1);
    uint shape = a.x >> 14, mode = a.x >> 10 & 3u;
    bool turned = (a.x & 0x100u) != 0u;
    if ((a.x & 0x300u) == 0x200u || shape == 3u || mode > 1u) return;
    ivec2 flat_[4] = ivec2[](ivec2(16, 8), ivec2(32, 8), ivec2(32, 16), ivec2(64, 32));
    int square = 8 << (a.y >> 14);
    size = shape == 0u ? ivec2(square) : shape == 1u ? flat_[a.y >> 14] : flat_[a.y >> 14].yx;
    // A turned sprite can have a frame of twice its size.
    frame = turned && (a.x & 0x200u) != 0u ? size * 2 : size;
    int rows = int(a.y >> 9 & 31u) * 4;
    matrix = turned ? ivec4(number(rows), number(rows + 1), number(rows + 2), number(rows + 3)) : ivec4(0);
    int left = int(a.y & 511u), top = int(a.x & 255u);
    if (left >= 256) left -= 512;
    if (top + frame.y > 256) top -= 256;
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    inside = corner * vec2(frame);
    vec2 at = vec2(left, top) + inside;
    // The first sprite of the table is the nearest.
    gl_Position = vec4(at.x / 128.0 - 1.0, 1.0 - at.y / 96.0, (float(gl_InstanceID) + 0.5) / 64.0 - 1.0, 1);
}
)";
    static constexpr const char* spriteFragment = R"(
flat in uvec3 item;
flat in ivec2 size, frame;
flat in ivec4 matrix;
in vec2 inside;
out uvec2 result;
void main() {
    ivec2 place = clamp(ivec2(floor(inside)), ivec2(0), frame - 1);
    if ((item.x & 0x100u) != 0u) {
        ivec2 from = place - frame / 2;
        place = (ivec2(matrix.x * from.x + matrix.y * from.y, matrix.z * from.x + matrix.w * from.y) >> 8) + size / 2;
        if (any(lessThan(place, ivec2(0))) || any(greaterThanEqual(place, size))) discard;
    } else {
        if ((item.y & 0x1000u) != 0u) place.x = size.x - 1 - place.x;
        if ((item.y & 0x2000u) != 0u) place.y = size.y - 1 - place.y;
    }
    uvec2 p = uvec2(place);
    bool full = (item.x & 0x2000u) != 0u, inRow = (control >> 4 & 1u) != 0u;
    uint unit = full ? 2u : 1u, first = item.z & 1023u;
    if (inRow) first <<= control >> 20 & 3u;
    uint tile = first + (p.y >> 3) * (inRow ? uint(size.x) / 8u * unit : 32u) + (p.x >> 3) * unit;
    uint at = 32u * tile + (p.y & 7u) * 4u * unit + (p.x & 7u) * unit / 2u;
    uint index = full ? byteOf(objects, at) : nibbleOf(objects, at, p.x);
    if (index == 0u) discard;
    // The color, then the priority, whether it mixes, and a mark that something is here
    result = uvec2(colorOf(256u + (full ? index : (item.z >> 12) * 16u + index)), 8u | (item.x >> 10 & 1u) << 2 | (item.z >> 10 & 3u));
}
)";
    static constexpr const char* screenVertex = R"(
void main() { gl_Position = vec4(gl_VertexID & 1, gl_VertexID >> 1, 0, 0.5) * 2.0 - vec4(1, 1, 0, 0); }
)";
    static constexpr const char* filmFragment = R"(
uniform sampler2D picture;
uniform bool filtered, there;
uniform vec2 place;
uniform uint brightness;
out vec4 result;
vec3 at(ivec2 p) { return texelFetch(picture, clamp(p, ivec2(0), ivec2(255, 191)), 0).rgb; }
void main() {
    vec2 p = vec2(gl_FragCoord.x, gl_FragCoord.y - place.x) / place.y;
    p.y = 192.0 - p.y;
    ivec2 whole = ivec2(floor(p));
    vec3 color = at(whole);
    if (filtered) {
        ivec2 corner = ivec2(floor(p - 0.5));
        vec2 f = p - 0.5 - vec2(corner);
        color = mix(mix(at(corner), at(corner + ivec2(1, 0)), f.x), mix(at(corner + ivec2(0, 1)), at(corner + 1), f.x), f.y);
    }
    if (!there) color = vec3(0);
    float light = float(min(brightness & 31u, 16u)) / 16.0;
    uint fade = brightness >> 14;
    if (!smooth_) {  // five bits, with the pattern of the original
        color = floor(max(vec3(0), color * 255.0 - (((whole.x ^ whole.y) & 1) != 0 ? 4.0 : 0.0) + 0.01) / 8.0);
        if (fade == 1u) color += floor((31.0 - color) * light);
        if (fade == 2u) color -= floor(color * light);
        uvec3 five = uvec3(color + 0.5);
        result = vec4(vec3(five << 3 | five >> 2) / 255.0, 1);
        return;
    }
    if (fade == 1u) color += (1.0 - color) * light;
    if (fade == 2u) color -= color * light;
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    result = vec4(floor(color * 255.0 + noise) / 255.0, 1);
}
)";
    static constexpr const char* mixFragment = R"(
uniform sampler2D picture, old;
uniform bool shows;
uniform int bottom;
uniform vec2 weights;
uniform uint brightness;
out vec4 result;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy) - ivec2(0, bottom);
    vec3 color = texelFetch(picture, p, 0).rgb;
    if (!shows) {
        color = min(vec3(1), color * weights.x + texelFetch(old, p, 0).rgb * weights.y);
        if (!smooth_) {  // five bits, as five << 3 | five >> 2 like all other pictures
            uvec3 five = uvec3(min(vec3(31), floor((round(texelFetch(picture, p, 0).rgb * 31.0) * weights.x + round(texelFetch(old, p, 0).rgb * 31.0) * weights.y))));
            color = vec3(five << 3 | five >> 2) / 255.0;
        }
        result = vec4(color, 1);
        return;
    }
    float light = float(min(brightness & 31u, 16u)) / 16.0;
    uint fade = brightness >> 14;
    if (!smooth_) {
        color = round(color * 31.0);
        if (fade == 1u) color += floor((31.0 - color) * light);
        if (fade == 2u) color -= floor(color * light);
        uvec3 five = uvec3(color + 0.5);
        result = vec4(vec3(five << 3 | five >> 2) / 255.0, 1);
        return;
    }
    if (fade == 1u) color += (1.0 - color) * light;
    if (fade == 2u) color -= color * light;
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    result = vec4(floor(color * 255.0 + noise) / 255.0, 1);
}
)";
    static constexpr const char* screenFragment = R"(
uniform uvec4 layers, offsetX, offsetY;
uniform ivec4 turn[2];
uniform ivec2 start[2];
uniform uvec4 effect;
uniform uint sway[48];  // for the lines of layer 3, four in each
uniform vec2 place;
uniform sampler2D space, kept, cover;
uniform bool has3d;
uniform int other;  // where the kept picture goes: 1 is layer 3, 2 the sprites
out vec4 result;
// Each pixel: its key (smaller is nearer), the layer, whether it mixes by itself, and the color from 0 to 31
struct Pixel { uint key, layer, mixes; vec3 color; };
Pixel top, below;
vec3 split(uint c) { return vec3(uvec3(c, c >> 5, c >> 10) & 31u); }
vec3 round_(vec3 c) { return smooth_ ? c : floor(c + 0.5); }
void put(uint key, uint layer, vec3 color, uint mixes) {
    Pixel p = Pixel(key, layer, mixes, color);
    if (key < top.key) below = top, top = p;
    else if (key < below.key) below = p;
}
vec3 keptAt() { return round_(texelFetch(kept, ivec2(gl_FragCoord.xy - vec2(0, place.x)), 0).rgb * 31.0); }
// The picture at this pixel, with or without the 3D layer
vec3 picture(bool with3d, vec4 c, float covered) {
    float opacity = 31.0;
    uint px = uint(gl_FragCoord.x / place.y), py = 191u - uint((gl_FragCoord.y - place.x) / place.y);
    top = below = Pixel(255u, 5u, 0u, split(colorOf(0u)));
    for (uint layer = 0u; layer < 4u; ++layer) {
        if ((control >> (8u + layer) & 1u) == 0u) continue;
        if (layer == 0u && has3d) {
            if (!with3d) continue;
            opacity = round_(vec3(min(c.a / covered, 1.0) * 31.0)).x;
            put((layers.x & 3u) * 8u + 1u, 0u, round_(min(c.rgb / c.a, vec3(1)) * 31.0), 2u);
            continue;
        }
        if (layer == 2u && (control & 7u) == 5u && other == 1 && (layers.z & 0x84u) == 0x84u) {  // the same in the credits
            put((layers.z & 3u) * 8u + 3u, 2u, keptAt(), 0u);
            continue;
        }
        if (layer == 3u && (control & 7u) >= 3u) {  // a picture of 16-bit colors, never turned or moved
            if (other == 1) put((layers.w & 3u) * 8u + 4u, 3u, keptAt(), 0u);
            else if (other == 0 && (layers.w & 0x84u) == 0x84u) {
                uint at = (layers.w >> 8 & 7u) * 0x4000u + (py * 256u + px) * 2u;
                uint v = byteOf(tiles, at) | byteOf(tiles, at + 1u) << 8;
                if (v >= 0x8000u) put((layers.w & 3u) * 8u + 4u, 3u, split(v), 0u);
            }
            continue;
        }
        uint c = layers[layer], base = ((c >> 2 & 15u) + (control >> 24 & 7u) * 4u) * 0x4000u, map = (c >> 8 & 31u) * 0x800u + (control >> 27 & 7u) * 0x10000u;
        if (layer + (control & 7u) >= 4u && (control & 7u) != 3u) {  // a turned layer: tiles of 256 colors and a map of bytes
            // The canvas has more pixels than the console, so the picture turns in finer steps.
            vec2 p = smooth_ ? vec2(gl_FragCoord.x, 192.0 * place.y - (gl_FragCoord.y - place.x)) / place.y - 0.5 : vec2(px, py);
            vec4 by = vec4(turn[layer - 2u]);
            ivec2 from = ivec2(floor((vec2(start[layer - 2u]) + (smooth_ ? 128.0 : 0.0) + vec2(dot(by.xy, p), dot(by.zw, p))) / 256.0));
            int size = 128 << (c >> 14);
            if ((c & 0x2000u) != 0u) from &= size - 1;
            if (any(lessThan(from, ivec2(0))) || any(greaterThanEqual(from, ivec2(size)))) continue;
            uint tile = byteOf(tiles, map + uint(from.y / 8 * (size / 8) + from.x / 8));
            uint index = byteOf(tiles, base + 64u * tile + uint(from.y % 8 * 8 + from.x % 8));
            if (index != 0u) put((c & 3u) * 8u + 1u + layer, layer, split(colorOf(index)), 0u);
            continue;
        }
        bool wide = (c & 0x4000u) != 0u, tall = (c & 0x8000u) != 0u, full = (c & 0x80u) != 0u;
        uint u = px + offsetX[layer] + (layer == 3u ? sway[py >> 2] >> (py & 3u) * 8u & 255u : 0u) & (wide ? 511u : 255u), v = py + offsetY[layer] & (tall ? 511u : 255u);
        uint block = (u >> 8) + (v >> 8) * (wide ? 2u : 1u);
        uint at = map + 0x800u * block + 2u * ((v >> 3 & 31u) * 32u + (u >> 3 & 31u));
        uint entry = byteOf(tiles, at) | byteOf(tiles, at + 1u) << 8;
        uint x = (entry & 0x400u) != 0u ? 7u - (u & 7u) : u & 7u, y = (entry & 0x800u) != 0u ? 7u - (v & 7u) : v & 7u;
        uint tile = entry & 1023u;
        uint index = full ? byteOf(tiles, base + 64u * tile + 8u * y + x) : nibbleOf(tiles, base + 32u * tile + 4u * y + x / 2u, x);
        if (index != 0u) put((c & 3u) * 8u + 1u + layer, layer, split(colorOf(full ? index : (entry >> 12) * 16u + index)), 0u);
    }
    uvec2 s = texelFetch(sprites, ivec2(px, 191u - py), 0).rg;
    if (s.y != 0u) put((s.y & 3u) * 8u, 4u, split(s.x), s.y >> 2 & 1u);

    if (other == 2 && (control >> 12 & 1u) != 0u) put(0u, 4u, keptAt(), 0u);

    vec3 color = top.color, behind = below.color;
    bool second = (effect.x >> (8u + below.layer) & 1u) != 0u;
    // The 3D layer mixes by its own opacity, never by the factors for the other layers.
    if (second && top.mixes == 2u) color = opacity < 31.0 ? whole((color * (opacity + 1.0) + behind * (31.0 - opacity)) / 32.0) : color;
    else if (second && (top.mixes == 1u || ((effect.x >> 6 & 3u) == 1u && (effect.x >> top.layer & 1u) != 0u)))
        color = min(vec3(31), whole((color * float(min(effect.y & 31u, 16u)) + behind * float(min(effect.y >> 8 & 31u, 16u))) / 16.0));
    else if ((effect.x >> 7 & 1u) != 0u && (effect.x >> top.layer & 1u) != 0u) {
        float by = float(min(effect.w & 31u, 16u)) / 16.0;
        color = (effect.x >> 6 & 1u) == 0u ? color + whole((31.0 - color) * by) : color - whole(color * by);
    }
    float light = float(min(effect.z & 31u, 16u)) / 16.0;
    uint fade = effect.z >> 14;
    if (fade == 1u) color += whole((31.0 - color) * light);
    if (fade == 2u) color -= whole(color * light);
    return color;
}
void main() {
    vec4 c = vec4(0);
    float covered = 0.0;
    if (has3d) {
        ivec2 p = ivec2(gl_FragCoord.xy - vec2(0, place.x));
        p.x += int((offsetX.x & 511u) ^ 256u) * int(place.y) - 256 * int(place.y);
        if (p.x >= 0 && p.x < int(256.0 * place.y)) c = texelFetch(space, p, 0), covered = texelFetch(cover, p, 0).r;
        if (c.a == 0.0) covered = 0.0;
    }
    vec3 color = vec3(0);
    // At the edge of a model a pixel shows both, each for its part.
    if (covered > 0.0) color += picture(true, c, covered) * covered;
    if (covered < 1.0) color += picture(false, c, 1.0) * (1.0 - covered);
    if (smooth_) {  // a little noise, so that the steps of the canvas do not show either
        float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
        result = vec4(floor(color / 31.0 * 255.0 + noise) / 255.0, 1);
    } else {
        uvec3 five = uvec3(color + 0.5);
        result = vec4(vec3(five << 3 | five >> 2) / 255.0, 1);
    }
}
)";
};

} // namespace app
