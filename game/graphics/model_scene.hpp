#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../title/model_view.hpp"

// The models of a scene (resident code, 02017380 to 0201A848): lists with a fixed number of places, and what is done
// for each model in every frame. Nintendo's 3D library draws them. The cameras are in scene_camera.hpp, the textures in
// textures.hpp and the clips in resources.hpp and animation_track.hpp.
namespace spectrobes::model_scene {

// 02017514. A list for `capacity` things. The game keeps addresses and never checks for doubles.
template <class T>
class List {
public:
    explicit List(size_t capacity) : capacity_(capacity) {}
    // 020174C8: in front of the others. Textures, clips and most models are added like this.
    bool addFirst(T item) {
        if (full()) return false;
        items_.insert(items_.begin(), item);
        return true;
    }
    // 0201745C
    bool addLast(T item) {
        if (full()) return false;
        items_.push_back(item);
        return true;
    }
    // 020173CC: only the first one that matches. The original reads address 4 when the list is empty.
    bool remove(const T& item) {
        const auto at = std::find(items_.begin(), items_.end(), item);
        if (at == items_.end()) return false;
        items_.erase(at);
        return true;
    }
    bool full() const { return items_.size() == capacity_; }
    const std::vector<T>& items() const { return items_; }

private:
    size_t capacity_;
    std::vector<T> items_;
};

// 0201A7DC, from 02017ED4 and 020178F4: how each scene starts out
struct Surroundings {
    struct Light {
        std::array<int16_t, 3> direction;
        uint16_t color = 0x7FFF;
    };
    // They are normalized before use (02017E0C). From above and behind, the right, the front and the left.
    std::array<Light, 4> lights{{{{0, -4096, -4096}}, {{4096, -4096, 0}}, {{0, -4096, 4096}}, {{-4096, -4096, 0}}}};
    // +E8: the values for materials that take them from the scene
    uint32_t lightMask = 15, polygonMode = 0, cull = 2, polygonId = 0, alpha = 31;
    bool fog = true, equalDepth = false, farClip = false, oneDot = false, translucentDepth = false;
    uint16_t diffuse = 0x5294, ambient = 0x2108, specular = 0x7FFF, emission = 0;
    bool vertexColor = true, shininess = false;

    // 02017880. The names of the bits are those of the display's polygon attributes.
    uint32_t polygonFlags() const {
        return uint32_t(fog) << 15 | uint32_t(equalDepth) << 14 | uint32_t(oneDot) << 13 | uint32_t(farClip) << 12 |
               uint32_t(translucentDepth) << 11;
    }
};

// Model+0, the row of the table at 0206ECF0
enum class DrawMode : uint32_t {
    whole,       // 02019B2C
    firstShape,  // 02019A74: shape 0 with material 0 only
    ownMatrix,   // 02019A1C: like `whole`, but under the matrix at +70 instead of the camera
    ownMatrixFirstShape, // 020199AC
    hidden, hiddenAgain,
    wholeReversed, // 02019ADC: turned about z, y and x instead of x, y and z
};

struct Model {
    DrawMode mode = DrawMode::whole;
    uint16_t pitch = 0, yaw = 0, roll = 0; // +A
    title::Triple scale{4096, 4096, 4096}; // +10
    title::Triple position{};              // +40
    std::array<int32_t, 12> matrix{};      // +70
};

// 020197CC and 020196F4
inline title::Rotation orientation(const Model& m, const AngleTables& angles) {
    const auto x = title::Rotation::axis(angles, 0, m.pitch);
    const auto y = title::Rotation::axis(angles, 1, m.yaw);
    const auto z = title::Rotation::axis(angles, 2, m.roll);
    return m.mode == DrawMode::wholeReversed ? z.then(y).then(x) : x.then(y).then(z);
}

// 02019B7C draws the models from first to last, and then 02019650 sets the library's place to the origin again.
// `Host` has
//   place(scale, rotation, position)               under the camera (0202B8B0, 0202B8D8)
//   placeUnder(matrix, scale, rotation, position)  sent to the display directly, in this order (0202E748)
//   model(m) and firstShape(m)                     (0202E1FC and 0202E534)
template <class Host>
void draw(const std::vector<Model*>& models, const AngleTables& angles, Host& host) {
    for (Model* m : models) {
        if (m->mode == DrawMode::hidden || m->mode == DrawMode::hiddenAgain) continue;
        const auto rotation = orientation(*m, angles);
        if (m->mode == DrawMode::ownMatrix || m->mode == DrawMode::ownMatrixFirstShape)
            host.placeUnder(m->matrix, m->scale, rotation, m->position);
        else
            host.place(m->scale, rotation, m->position);
        if (m->mode == DrawMode::firstShape || m->mode == DrawMode::ownMatrixFirstShape) host.firstShape(*m);
        else host.model(*m);
    }
    host.place(title::Triple{4096, 4096, 4096}, title::Rotation{{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}}, title::Triple{});
}

} // namespace spectrobes::model_scene
