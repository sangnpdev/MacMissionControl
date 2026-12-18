#pragma once
// Drawing for the Event Theme building blocks E46-E57 (26-EVENT-THEMES.md), called from drawPacketContents.
#include <d2d1_3.h>
#include <dwrite.h>

#include "effects/effects_renderer.h"

namespace mc::effects {

// Behind everything: E53 sky backdrops (moon, eclipse, milky way, ...).
void drawThemeBackdrops(ID2D1DeviceContext* dc, SpriteRun& sprites, EffectAssets& assets, const AmbientOverlayState& amb,
                        const Rect& mon, float d, double t);
// The calm water strip at the bottom of the work area (E48 lanterns, E52 dragon boat).
void drawThemeWater(ID2D1DeviceContext* dc, const AmbientOverlayState& amb, const Rect& workArea, float d, double t);
// E50-E52 entities. False when `e` is not a theme entity.
bool drawThemeEntity(ID2D1DeviceContext* dc, SpriteRun& sprites, EffectAssets& assets, const DesktopEntity& e, double t);
// Themed particles (sparks, twinkles, quantum points, music motes, lanterns). False when the caller draws `p`.
bool drawThemeParticle(SpriteRun& sprites, EffectAssets& assets, const Particle& p, float alpha, double t);
// Over the particles: E56 links, E57 glow, E54 atmosphere and glitch, and the E55 banner (on the primary monitor).
void drawThemeOverlays(ID2D1DeviceContext* dc, IDWriteFactory* dwrite, const RenderPacket& pkt, const Rect& mon,
                       int monitorIndex, float d, bool bannerHere);

}  // namespace mc::effects
