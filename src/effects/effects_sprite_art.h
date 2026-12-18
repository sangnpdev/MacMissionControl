#pragma once
// Procedural art for the Event Themes sprites (SpriteKind::LuckyEnvelope and later). Each sprite is painted once into
// its own bitmap when the effects device starts and then copied into the sprite atlas: nothing here runs per frame.
// Everything is original vector drawing (no imported images, no brands, no characters from existing works).
#include <windows.h>
#include <d2d1_3.h>
#include <wrl/client.h>

#include <cstdint>
#include <initializer_list>
#include <utility>

#include "effects/effects_simulation.h"

namespace mc::effects {

// Side of the square bitmap painted for a sprite kind, in pixels.
unsigned spriteArtSize(SpriteKind k);

// Paints variant `variant` of sprite `k` centred in a `size` x `size` target. The context is already in BeginDraw,
// cleared to transparent, with an identity transform; the painter must leave the transform at identity.
// Returns false when this painter does not handle `k`.
bool paintSpriteArtA(ID2D1DeviceContext* dc, ID2D1Factory1* factory, SpriteKind k, int variant, float size);
bool paintSpriteArtB(ID2D1DeviceContext* dc, ID2D1Factory1* factory, SpriteKind k, int variant, float size);

// Shared drawing helpers for the painters.
namespace art {
D2D1_COLOR_F rgb(std::uint32_t hex, float a = 1.f);
Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> solid(ID2D1DeviceContext* dc, std::uint32_t hex, float a = 1.f);
Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> linear(ID2D1DeviceContext* dc, D2D1_POINT_2F a, D2D1_POINT_2F b,
                                                         std::initializer_list<std::pair<float, D2D1_COLOR_F>> stops);
Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> radial(ID2D1DeviceContext* dc, D2D1_POINT_2F c, float rx, float ry,
                                                         std::initializer_list<std::pair<float, D2D1_COLOR_F>> stops,
                                                         D2D1_POINT_2F offset = {0.f, 0.f});
// Path from a list of points: straight segments, closed and filled.
Microsoft::WRL::ComPtr<ID2D1PathGeometry> polygon(ID2D1Factory1* f, std::initializer_list<D2D1_POINT_2F> pts);
// Five-pointed star centred at c with outer radius r (inner radius r * inner), first point straight up.
Microsoft::WRL::ComPtr<ID2D1PathGeometry> star(ID2D1Factory1* f, D2D1_POINT_2F c, float r, float inner = 0.382f);
}  // namespace art

}  // namespace mc::effects
