// Sprites of the wireless screens (ASUE, overlay 7) belong to a step of the scene.
#pragma once

#include "../graphics/sprite_list.hpp"

namespace spectrobes::wireless {

// The start of each callback, and all of 020CB018. When the step gives up its memory (scene+1560), the sprite is
// removed. One without a picture stays hidden until then, which +72 notes.
inline bool stays(sprites::Sprite& s, bool open) {
    if (open) s.bytes48[0] = 0;
    else s.flags |= s.bytes48[0] | 2;
    return open;
}
inline void hide(sprites::Sprite& s) { s.flags |= 1, s.bytes48[0] = 1; }

} // namespace spectrobes::wireless
