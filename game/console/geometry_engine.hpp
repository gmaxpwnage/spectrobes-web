// The DS geometry engine: takes the 3D commands that the recovered code sends and makes polygons of them for the GPU.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "../core/resources.hpp"

namespace app {

// The registers of the 3D display that are not commands (0x04000060, 0x04000330 to 0x040003C0)
struct Display3d {
    uint16_t control = 0;
    uint32_t clearColor = 0;   // color, fog 0x8000, opacity << 16, polygon number << 24
    uint16_t clearDepth = 0x7FFF;
    uint32_t fogColor = 0;
    uint16_t fogOffset = 0;
    std::array<uint8_t, 32> fog{};
    std::array<uint16_t, 32> toon{};
    std::array<uint16_t, 8> edges{};
};

class GeometryEngine {
public:
    struct Vertex {
        std::array<float, 4> place;   // before the division by w, y up
        std::array<float, 3> color;   // 0 to 63
        std::array<float, 2> texel;
        std::array<uint32_t, 3> look; // polygon attributes, image, palette
    };
    // Vertices that share the settings of the GPU, from `first`. Lines are polygons without a surface.
    struct Batch {
        uint32_t attributes;
        unsigned first, count;
        bool translucent, mixed, lines;  // mixed: a texture with opaque and translucent texels
    };
    struct Picture {
        std::vector<Vertex> vertices;
        std::vector<Batch> batches;  // the opaque ones first
        bool depthIsW = false;
    };

    // One command with its parameters
    void command(uint8_t op, const uint32_t* p) {
        const auto number = [&](unsigned i) { return int32_t(p[i]); };
        switch (op) {
            case 0x10: mode = p[0] & 3; break;
            case 0x11:
                if (mode == 0) savedProjection = projection;
                else if (mode == 3) savedTexture = texture;
                else stack[level & 31] = both, level = (level + 1) & 63;
                break;
            case 0x12:
                if (mode == 0) projection = savedProjection;
                else if (mode == 3) texture = savedTexture;
                else level = (level - (int(p[0] << 26) >> 26)) & 63, both = stack[level & 31];
                break;
            case 0x13:
                if (mode == 0) savedProjection = projection;
                else if (mode == 3) savedTexture = texture;
                else stack[p[0] & 31] = both;
                break;
            case 0x14:
                if (mode == 0) projection = savedProjection;
                else if (mode == 3) texture = savedTexture;
                else both = stack[p[0] & 31];
                break;
            case 0x15: load(unit); break;
            case 0x16: load(matrix(p, 4, 4)); break;
            case 0x17: load(matrix(p, 4, 3)); break;
            case 0x18: multiply(matrix(p, 4, 4)); break;
            case 0x19: multiply(matrix(p, 4, 3)); break;
            case 0x1A: multiply(matrix(p, 3, 3)); break;
            case 0x1B: {  // leaves the normals alone
                Matrix m = unit;
                m[0] = number(0), m[5] = number(1), m[10] = number(2);
                auto& to = mode == 0 ? projection : mode == 3 ? texture : both.position;
                to = product(m, to);
                break;
            }
            case 0x1C: {
                Matrix m = unit;
                m[12] = number(0), m[13] = number(1), m[14] = number(2);
                multiply(m);
                break;
            }
            case 0x20: color = unpackColor(p[0]); break;
            case 0x21: light(p[0]); break;
            case 0x22:
                given = {int16_t(p[0]), int16_t(p[0] >> 16)};
                texel = given;
                if (image >> 30 == 1)
                    for (unsigned i = 0; i < 2; ++i)
                        texel[i] = int32_t((int64_t(given[0]) * texture[i] + int64_t(given[1]) * texture[4 + i] + texture[8 + i] + texture[12 + i]) >> 12);
                break;
            case 0x23: point = {int16_t(p[0]), int16_t(p[0] >> 16), int16_t(p[1])}; vertex(); break;
            case 0x24: point = {ten(p[0]) * 64, ten(p[0] >> 10) * 64, ten(p[0] >> 20) * 64}; vertex(); break;
            case 0x25: point[0] = int16_t(p[0]), point[1] = int16_t(p[0] >> 16); vertex(); break;
            case 0x26: point[0] = int16_t(p[0]), point[2] = int16_t(p[0] >> 16); vertex(); break;
            case 0x27: point[1] = int16_t(p[0]), point[2] = int16_t(p[0] >> 16); vertex(); break;
            case 0x28:
                for (unsigned i = 0; i < 3; ++i) point[i] = int16_t(point[i] + ten(p[0] >> 10 * i));
                vertex();
                break;
            case 0x29: nextAttributes = p[0]; break;
            case 0x2A: image = p[0]; break;
            case 0x2B: palette = p[0] & 0x1FFF; break;
            case 0x30:
                diffuse = unpackColor(p[0]), ambient = unpackColor(p[0] >> 16);
                if (p[0] & 0x8000) color = diffuse;
                break;
            case 0x31: specular = unpackColor(p[0]), emission = unpackColor(p[0] >> 16), shines = p[0] & 0x8000; break;
            case 0x32: {
                const std::array<int, 3> d{ten(p[0]), ten(p[0] >> 10), ten(p[0] >> 20)};
                lights[p[0] >> 30].direction = turn(d);
                break;
            }
            case 0x33: lights[p[0] >> 30].color = unpackColor(p[0]); break;
            case 0x34:
                for (unsigned i = 0; i < 128; ++i) shininess[i] = uint8_t(p[i / 4] >> 8 * (i % 4));
                break;
            case 0x40: shape = p[0] & 3, attributes = nextAttributes, corners.clear(), odd = false; break;
            case 0x41: break;
            case 0x50: swap = p[0] & 3, finish(); break;
            case 0x60:
                viewport = {int(p[0] & 255), int(p[0] >> 8 & 255), int(p[0] >> 16 & 255), int(p[0] >> 24)};
                break;
            default: break;  // 0 does nothing; 0x70 to 0x72 only answer the program
        }
    }

    // A list of packed commands: four numbers in a word, then their parameters
    void run(spectrobes::Bytes list) {
        uint32_t values[32];
        for (size_t at = 0; list.contains(at, 4);) {
            const uint32_t ops = list.word(at);
            at += 4;
            for (unsigned i = 0; i < 4; ++i) {
                const auto op = uint8_t(ops >> 8 * i);
                const unsigned count = parameters(op);
                if (!list.contains(at, 4 * count)) return;
                for (unsigned k = 0; k < count; ++k) values[k] = list.word(at + 4 * k);
                at += 4 * count;
                command(op, values);
            }
        }
    }

    static unsigned parameters(uint8_t op) {
        switch (op) {
            case 0x16: case 0x18: return 16;
            case 0x17: case 0x19: return 12;
            case 0x1A: return 9;
            case 0x1B: case 0x1C: case 0x70: return 3;
            case 0x23: case 0x71: return 2;
            case 0x34: return 32;
            case 0x10: case 0x12: case 0x13: case 0x14: case 0x72: case 0x40: case 0x50: case 0x60: return 1;
            default: return (op >= 0x20 && op <= 0x2B) || (op >= 0x30 && op <= 0x33) ? 1 : 0;
        }
    }

    std::array<int32_t, 12> positionMatrix() const {
        std::array<int32_t, 12> m;
        for (unsigned i = 0; i < 12; ++i) m[i] = both.position[i / 3 * 4 + i % 3];
        return m;
    }
    std::array<int32_t, 9> normalMatrix() const {
        std::array<int32_t, 9> m;
        for (unsigned i = 0; i < 9; ++i) m[i] = both.normal[i / 3 * 4 + i % 3];
        return m;
    }
    // What the last 0x50 finished. The display shows it from the next picture on, until there is another.
    const Picture& shown() const { return picture; }
    unsigned finished() const { return pictures; }
    void reset() { *this = GeometryEngine{}; }

private:
    using Matrix = std::array<int32_t, 16>;  // for row vectors
    static constexpr Matrix unit{4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096, 0, 0, 0, 0, 4096};
    struct Both { Matrix position = unit, normal = unit; };
    struct Light { std::array<int, 3> direction{}, color{}; };
    struct Polygon {
        std::vector<Vertex> corners;
        float top = 0, bottom = 0;
        bool translucent, mixed, lines;
    };

    unsigned mode = 0, level = 0;
    Matrix projection = unit, savedProjection = unit, texture = unit, savedTexture = unit;
    Both both;
    std::array<Both, 32> stack{};
    std::array<Light, 4> lights{};
    std::array<uint8_t, 128> shininess{};
    std::array<int, 3> color{31, 31, 31}, diffuse{}, ambient{}, specular{}, emission{}, point{};
    std::array<int, 2> given{}, texel{};
    std::array<int, 4> viewport{0, 0, 255, 191};
    bool shines = false, odd = false;
    uint32_t nextAttributes = 0, attributes = 0, image = 0, palette = 0;
    unsigned shape = 0, swap = 0, pictures = 0;
    std::vector<Vertex> corners;
    std::vector<Polygon> polygons;
    Picture picture;

    static int ten(uint32_t v) { return int32_t(v << 22) >> 22; }
    static std::array<int, 3> unpackColor(uint32_t v) { return {int(v & 31), int(v >> 5 & 31), int(v >> 10 & 31)}; }
    static Matrix matrix(const uint32_t* p, unsigned rows, unsigned columns) {
        Matrix m = unit;
        for (unsigned r = 0; r < rows; ++r)
            for (unsigned c = 0; c < columns; ++c) m[4 * r + c] = int32_t(*p++);
        return m;
    }
    static Matrix product(const Matrix& a, const Matrix& b) {
        Matrix m;
        for (unsigned r = 0; r < 4; ++r)
            for (unsigned c = 0; c < 4; ++c) {
                int64_t sum = 0;
                for (unsigned k = 0; k < 4; ++k) sum += int64_t(a[4 * r + k]) * b[4 * k + c];
                m[4 * r + c] = int32_t(sum >> 12);
            }
        return m;
    }
    void load(const Matrix& m) {
        if (mode == 0) projection = m;
        else if (mode == 3) texture = m;
        else {
            both.position = m;
            if (mode == 2) both.normal = m;
        }
    }
    void multiply(const Matrix& m) {
        if (mode == 0) projection = product(m, projection);
        else if (mode == 3) texture = product(m, texture);
        else {
            both.position = product(m, both.position);
            if (mode == 2) both.normal = product(m, both.normal);
        }
    }
    std::array<int, 3> turn(const std::array<int, 3>& v) const {
        std::array<int, 3> out;
        for (unsigned c = 0; c < 3; ++c)
            out[c] = int((int64_t(v[0]) * both.normal[c] + int64_t(v[1]) * both.normal[4 + c] + int64_t(v[2]) * both.normal[8 + c]) >> 12);
        return out;
    }

    void light(uint32_t packed) {
        const std::array<int, 3> raw{ten(packed), ten(packed >> 10), ten(packed >> 20)};
        if (image >> 30 == 2)
            for (unsigned i = 0; i < 2; ++i)
                texel[i] = given[i] + int((int64_t(raw[0]) * texture[i] + int64_t(raw[1]) * texture[4 + i] + int64_t(raw[2]) * texture[8 + i]) >> 21);
        const auto normal = turn(raw);
        auto sum = emission;
        for (unsigned l = 0; l < 4; ++l) {
            if (!(attributes >> l & 1)) continue;
            const auto& from = lights[l];
            int toward = 0;
            for (unsigned i = 0; i < 3; ++i) toward -= from.direction[i] * normal[i];
            const int level_ = std::clamp(toward >> 10, 0, 255);
            // The eye looks along z. The shine follows the square of the angle halfway between the light and that line.
            int shine = 0;
            for (unsigned i = 0; i < 3; ++i) shine -= ((from.direction[i] - (i == 2 ? 512 : 0)) >> 1) * normal[i];
            shine >>= 10;
            shine = shine < 0 ? 0 : shine > 255 ? 256 - shine & 255 : shine;
            shine = std::max(0, (shine * shine >> 7) - 256);
            if (shines) shine = shininess[unsigned(shine) >> 1];
            for (unsigned i = 0; i < 3; ++i)
                sum[i] += (specular[i] * from.color[i] * shine >> 13) + (diffuse[i] * from.color[i] * level_ >> 13) + (ambient[i] * from.color[i] >> 5);
        }
        for (unsigned i = 0; i < 3; ++i) color[i] = std::min(sum[i], 31);
    }

    void vertex() {
        const auto clip = product(both.position, projection);
        std::array<float, 4> place;
        for (unsigned c = 0; c < 4; ++c)
            place[c] = float((int64_t(point[0]) * clip[c] + int64_t(point[1]) * clip[4 + c] + int64_t(point[2]) * clip[8 + c] + (int64_t(clip[12 + c]) << 12)) >> 12) / 4096.f;
        if (viewport != std::array<int, 4>{0, 0, 255, 191}) {
            const float w = float(viewport[2] - viewport[0] + 1) / 256, h = float(viewport[3] - viewport[1] + 1) / 192;
            place[0] = place[0] * w + place[3] * (float(viewport[0]) / 128 + w - 1);
            place[1] = place[1] * h + place[3] * (float(viewport[1]) / 96 + h - 1);
        }
        if (image >> 30 == 3)
            for (unsigned i = 0; i < 2; ++i)
                texel[i] = given[i] + int((int64_t(point[0]) * texture[i] + int64_t(point[1]) * texture[4 + i] + int64_t(point[2]) * texture[8 + i]) >> 24);
        const auto wide = [](int v) { return float(v ? 2 * v + 1 : 0); };
        corners.push_back({place, {wide(color[0]), wide(color[1]), wide(color[2])}, {float(texel[0]) / 16, float(texel[1]) / 16}, {attributes, image, palette}});
        const unsigned size = shape == 0 || shape == 2 ? 3 : 4;
        if (corners.size() < size) return;
        if (shape == 0 || shape == 1) polygon(corners), corners.clear();
        if (shape == 2) {
            polygon(odd ? std::vector<Vertex>{corners[1], corners[0], corners[2]} : corners);
            corners.erase(corners.begin()), odd = !odd;
        }
        if (shape == 3) polygon({corners[0], corners[1], corners[3], corners[2]}), corners.erase(corners.begin(), corners.begin() + 2);
    }

    void polygon(std::vector<Vertex> p) {
        // Which side is seen: the sign of the area, also for corners behind the eye
        double area = 0;
        for (size_t i = 1; i + 1 < p.size(); ++i) {
            const auto &a = p[0].place, &b = p[i].place, &c = p[i + 1].place;
            area += double(a[0]) * (double(b[1]) * c[3] - double(c[1]) * b[3]) - double(a[1]) * (double(b[0]) * c[3] - double(c[0]) * b[3]) +
                    double(a[3]) * (double(b[0]) * c[1] - double(c[0]) * b[1]);
        }
        if (area > 0 && !(attributes & 0x80)) return;
        if (area < 0 && !(attributes & 0x40)) return;
        for (unsigned axis = 0; axis < 3; ++axis)
            for (float side : {1.f, -1.f})
                if (std::all_of(p.begin(), p.end(), [&](const Vertex& v) { return side * v.place[axis] > v.place[3]; })) return;
        const unsigned opacity = attributes >> 16 & 31, format = image >> 26 & 7;
        const bool textured = (format == 1 || format == 6) && (attributes >> 4 & 3) != 1;
        Polygon out{std::move(p), 0, 0, (opacity && opacity < 31) || textured, textured && opacity == 31, opacity == 0};
        out.top = 1e9f, out.bottom = -1e9f;
        for (const auto& v : out.corners) {
            const float y = v.place[3] > 0 ? -v.place[1] / v.place[3] : 0;
            out.top = std::min(out.top, y), out.bottom = std::max(out.bottom, y);
        }
        if (polygons.size() < 20000) polygons.push_back(std::move(out));
    }

    void finish() {
        picture.vertices.clear(), picture.batches.clear();
        picture.depthIsW = swap & 2;
        std::stable_partition(polygons.begin(), polygons.end(), [](const Polygon& p) { return !p.translucent; });
        const auto first = std::find_if(polygons.begin(), polygons.end(), [](const Polygon& p) { return p.translucent; });
        if (!(swap & 1))
            std::stable_sort(first, polygons.end(), [](const Polygon& a, const Polygon& b) {
                return a.bottom != b.bottom ? a.bottom < b.bottom : a.top < b.top;
            });
        for (const auto& p : polygons) {
            const uint32_t key = p.corners[0].look[0] & 0x3F1FF830;
            const auto start = unsigned(picture.vertices.size());
            const auto& c = p.corners;
            if (p.lines)
                for (size_t i = 0; i < c.size(); ++i) picture.vertices.push_back(c[i]), picture.vertices.push_back(c[(i + 1) % c.size()]);
            else
                for (size_t i = 1; i + 1 < c.size(); ++i)
                    picture.vertices.push_back(c[0]), picture.vertices.push_back(c[i]), picture.vertices.push_back(c[i + 1]);
            const auto count = unsigned(picture.vertices.size()) - start;
            auto* last = picture.batches.empty() ? nullptr : &picture.batches.back();
            if (last && last->attributes == key && last->translucent == p.translucent && last->mixed == p.mixed && last->lines == p.lines) last->count += count;
            else picture.batches.push_back({key, start, count, p.translucent, p.mixed, p.lines});
        }
        polygons.clear();
        ++pictures;
    }
};

} // namespace app
