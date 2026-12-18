#pragma once
// Procedural Direct2D vector artwork thumbnails for all 45 Velora Effects (E01-E45).
// Zero bundled PNGs, zero persistent bitmap RAM, crisp at any DPI.
// `phase` (seconds) drives subtle hover-only animation; 0.0 renders the static preview.
#include <d2d1_1.h>

#include "core/geometry.h"
#include "effects/effects_types.h"

namespace mc::ui {

void drawEffectPreviewArtwork(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* brush,
                              const Rect& bounds, double radius, effects::EffectId id, bool active,
                              double phase = 0.0);

}  // namespace mc::ui
