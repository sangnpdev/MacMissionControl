#include "effects/effects_sprite_art.h"

#include <cmath>

namespace mc::effects {

using Microsoft::WRL::ComPtr;
using namespace art;

bool paintSpriteArtA(ID2D1DeviceContext* dc, ID2D1Factory1* factory, SpriteKind k, int variant, float size) {
    (void)dc; (void)factory; (void)variant; (void)size;
    switch (k) {
    case SpriteKind::Count:
    default: return false;
    }
}

}  // namespace mc::effects
