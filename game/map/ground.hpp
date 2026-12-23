#pragma once

#include "triggers.hpp"
#include "../core/resources.hpp"
#include <array>
#include <optional>

namespace spectrobes::map {

struct Ground {
    struct Triangle {
        Vector3 a, b, c;
        uint16_t material;
    };
    struct Region {
        int32_t minX, minZ, maxX, maxZ;
        std::vector<Triangle> faces;
    };
    struct Material {
        uint32_t id;
        uint16_t action, argument;
        uint32_t effect, destination = 0;
    };
    struct Contact {
        uint16_t face = 0, region = 0, material = 0;
    };
    struct Hit {
        Contact contact;
        Vector3 coordinates{}, normal{};
        int average = 0;
    };
    std::vector<Region> regions;
    std::vector<Material> materials;
    Bytes angles;

    // 0209B4E4 / 0209C384. The third compressed subfile of each map
    // holds its ground variants. Their indices are zero-based in the scene.
    static std::optional<Ground> load(Bytes file, unsigned variant, Bytes radians) {
        auto data = unpackLz10(fieldEntry(file, 3));
        if (!data) return {};
        const Bytes directory{data->data(), data->size()};
        if (variant >= fieldEntry(directory, 0).word(0)) return {};
        return decode(fieldEntry(directory, variant + 1), radians);
    }

    // 02096ADC. Face lists follow each region header, including copies
    // of triangles shared by neighboring regions. Keep that local order.
    static std::optional<Ground> decode(Bytes data, Bytes radians) {
        const auto count = data.word(0);
        const unsigned vertices = data.half(4), types = data.half(8);
        const auto start = data.word(12);
        size_t cursor = data.word(16);
        if (!count || count > 144 || !types || types > 16 || start < 20 ||
            !data.contains(start, 12 * vertices) || cursor < start + 12 * vertices ||
            !radians.contains(0, 258))
            return {};
        Ground mesh;
        mesh.angles = radians;
        auto coordinate = [&](size_t offset) { return int32_t(data.word(offset)); };
        auto vertex = [&](unsigned id) {
            const auto at = start + 12 * id;
            return Vector3{coordinate(at), coordinate(at + 4), coordinate(at + 8)};
        };
        for (unsigned i = 0; i < count; ++i) {
            if (!data.contains(cursor, 24)) return {};
            Region region{coordinate(cursor),
                          coordinate(cursor + 4),
                          coordinate(cursor + 8),
                          coordinate(cursor + 12),
                          {}};
            const auto faces = data.word(cursor + 16);
            cursor += 24;
            if (faces > 65535 || !data.contains(cursor, faces * 12)) return {};
            region.faces.reserve(faces);
            for (unsigned j = 0; j < faces; ++j, cursor += 12) {
                const auto a = data.half(cursor), b = data.half(cursor + 2);
                const auto c = data.half(cursor + 4), type = data.half(cursor + 6);
                if (a >= vertices || b >= vertices || c >= vertices || type >= types) return {};
                region.faces.push_back({vertex(a), vertex(b), vertex(c), type});
            }
            mesh.regions.push_back(std::move(region));
        }
        if (!data.contains(cursor, types * 16)) return {};
        for (unsigned i = 0; i < types; ++i, cursor += 16)
            mesh.materials.push_back({data.word(cursor), data.half(cursor + 4), data.half(cursor + 6),
                                      data.word(cursor + 12), data.word(cursor + 8)});
        return mesh;
    }

    // 020966D4. Cast a vertical ray in either winding. The determinant
    // tolerance is in 20.12 units. The normal uses the reverse edge order.
    static std::optional<Hit> intersect(const Triangle& t, Vector3 p, bool upward = false) {
        auto subtract = [](Vector3 a, Vector3 b) { return Vector3{a.x - b.x, a.y - b.y, a.z - b.z}; };
        auto dot = [](Vector3 a, Vector3 b) { return roundedComponent(vectorDot(a, b)); };
        const Vector3 ray{0, upward ? 4096 : -4096, 0};
        const auto e1 = subtract(t.b, t.a), e2 = subtract(t.c, t.a);
        const auto h = vectorCross(ray, e2);
        const int det = dot(e1, h);
        if (det >= -4 && det <= 4) return {};
        const auto delta = subtract(p, t.a);
        const int u = dot(delta, h);
        const auto q = vectorCross(delta, e1);
        const int v = dot(ray, q);
        if (det > 0 ? (u < 0 || v < 0 || int64_t(u) + v > det)
                    : (u > 0 || v > 0 || int64_t(u) + v < det))
            return {};
        const auto reciprocal = int((((1LL << 44) / det) + 524288) >> 20);
        Hit hit;
        hit.coordinates = {fixedProduct(u, reciprocal), fixedProduct(dot(e2, q), reciprocal),
                           fixedProduct(v, reciprocal)};
        hit.normal = normalizedVector(vectorCross(e2, e1));
        hit.average = int((int64_t(t.a.y) + t.b.y + t.c.y) / 3);
        hit.contact.material = t.material;
        return hit;
    }

    // 02095C24 / 02095DC4 use the first face for the initial upward
    // ray. 02095CF4 / 02095EB8 resolve overlaps on downward probes.
    // For two overlapping floors the second wins equal-distance ties.
    std::optional<Hit> probe(Vector3 point, bool upward = false, int* rejectedDepth = nullptr) const {
        for (unsigned i = 0; i < regions.size(); ++i) {
            const auto& r = regions[i];
            if ((point.x >> 12) < (r.minX >> 12) || (point.x >> 12) > (r.maxX >> 12) ||
                (point.z >> 12) < (r.minZ >> 12) || (point.z >> 12) > (r.maxZ >> 12))
                continue;
            std::optional<Hit> first;
            for (unsigned j = 0; j < r.faces.size(); ++j) {
                auto hit = intersect(r.faces[j], point, upward);
                if (!hit) continue;
                hit->contact.face = uint16_t(j);
                hit->contact.region = uint16_t(i);
                if (upward) return hit;
                if (first) {
                    // The normal output was overwritten by the second ray hit.
                    first->normal = hit->normal;
                    return std::abs(first->average - point.y) < std::abs(hit->average - point.y) ? first
                                                                                                 : hit;
                }
                first = hit;
            }
            if (first && first->coordinates.y >= 0 && first->coordinates.y <= 8192) return first;
            if (rejectedDepth) *rejectedDepth = first ? first->coordinates.y : 0;
            return {};
        }
        return {};
    }

    // 020961F0. Try the three edges of the last accepted triangle in
    // index order. The correction is three times the projected distance.
    Vector3 deflect(Contact last, Vector3 origin, Vector3 step, Vector3 point) const {
        if (last.region >= regions.size()) return point;
        const auto& faces = regions[last.region].faces;
        if (last.face >= faces.size()) return point;
        const auto& t = faces[last.face];
        const Vector3 vertices[] = {t.a, t.b, t.c};
        for (auto pair : {std::pair{0, 1}, std::pair{0, 2}, std::pair{1, 2}}) {
            Trigger edge;
            edge.start = vertices[pair.first];
            edge.end = vertices[pair.second];
            const Vector3 predicted{origin.x + step.x, origin.y, origin.z + step.z};
            if (!linesCross(predicted, {-step.x, 0, -step.z}, edge.start,
                            {edge.end.x - edge.start.x, 0, edge.end.z - edge.start.z})) continue;
            const auto n = normalizedVector({edge.end.z - edge.start.z, 0, edge.start.x - edge.end.x});
            const int depth = 3 * (fixedProduct(edge.start.x - predicted.x, n.x) +
                                   fixedProduct(edge.start.z - predicted.z, n.z));
            point.x += fixedProduct(n.x, depth);
            point.z += fixedProduct(n.z, depth);
            break;
        }
        return point;
    }

    // 0209F4D0. Project the normal into XY, then convert radians to
    // whole degrees before scaling by the model's 182 units per degree.
    uint16_t tilt(Vector3 normal) const {
        const auto n = normalizedVector({normal.x, normal.y, 0});
        const int x = std::abs(n.x), y = std::abs(n.y);
        const int major = std::max(x, y);
        const int index = major ? ((std::min(x, y) * 4096 + major / 2) / major) >> 5 : 0;
        int angle = angles.half(2 * index);
        if (y > x) angle = 6434 - angle;
        if (n.x < 0) angle = 12868 - angle;
        if (n.y < 0) angle = -angle;
        const int degrees = fixedProduct(angle, (737280LL * 4096 + 6433) / 12867) / 4096;
        return uint16_t(16384 + 182 * degrees);
    }
};

} // namespace spectrobes::map
