#include "effects/effects_renderer.h"
#include "effects/effects_renderer_themes.h"

#include <d2d1_1helper.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <vector>

#include "diagnostics/log.h"
#include "rendering/frame_pacer.h"

namespace mc::effects {

using Microsoft::WRL::ComPtr;

namespace {

constexpr float kPiF = 3.14159265358979323846f;
constexpr wchar_t kSyntheticGlyphs[] = L"0123456789ABCDEF*+=:;#%<>|/\\[]{}~^";

double qpcMs() {
    static const double inv = [] { LARGE_INTEGER f{}; QueryPerformanceFrequency(&f); return 1000.0 / double(f.QuadPart); }();
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) * inv;
}

D2D1_COLOR_F colorOf(std::uint32_t hex, float a) {
    return D2D1::ColorF(float((hex >> 16) & 0xFF) / 255.f, float((hex >> 8) & 0xFF) / 255.f, float(hex & 0xFF) / 255.f, std::clamp(a, 0.f, 1.f));
}

D2D1::Matrix3x2F spriteTransform(float x, float y, float angleRad, float flipX, float flatY) {
    return D2D1::Matrix3x2F::Scale(flipX, 1.f) * D2D1::Matrix3x2F::Rotation(angleRad * 180.f / kPiF) *
           D2D1::Matrix3x2F::Scale(1.f, flatY) * D2D1::Matrix3x2F::Translation(x, y);
}

void drawSprite(ID2D1DeviceContext* dc, ID2D1Bitmap1* bmp, float x, float y, float size, float angleRad, float opacity,
                float flipX = 1.f, float flatY = 1.f) {
    if (!bmp || size <= 0.5f || opacity <= 0.005f) return;
    const float half = size * 0.5f;
    D2D1_MATRIX_3X2_F prev;
    dc->GetTransform(&prev);
    const D2D1::Matrix3x2F local = spriteTransform(x, y, angleRad, flipX, flatY);
    dc->SetTransform(local * prev);
    dc->DrawBitmap(bmp, D2D1::RectF(-half, -half, half, half), std::clamp(opacity, 0.f, 1.f), D2D1_INTERPOLATION_MODE_LINEAR);
    dc->SetTransform(prev);
}

}  // namespace

// Draws runs of sprites from the atlas in one DrawSpriteBatch call each, instead of one DrawBitmap (with its own
// transform) per particle. flush() before drawing anything else keeps the order. Sprites are only appended to the
// batch during a frame: a range already drawn is never changed before EndDraw.
SpriteRun::SpriteRun(ID2D1DeviceContext* dc, EffectAssets& assets) : dc_(dc), assets_(assets) {
    if (assets.atlas() && SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(&dc3_)))) batch_ = assets.spriteBatch(dc3_.Get());
    if (batch_) batch_->Clear();
}

void SpriteRun::draw(ID2D1Bitmap1* bmp, float x, float y, float size, float angleRad, float opacity, float flipX,
                     float flatY, float shade, std::uint32_t tintRgb) {
    D2D1_RECT_U src;
    if (!batch_ || !bmp || !assets_.atlasRect(bmp, src)) {
        flush();
        drawSprite(dc_, bmp, x, y, size, angleRad, opacity * shade, flipX, flatY);
        return;
    }
    if (size <= 0.5f || opacity <= 0.005f) return;
    const float half = size * 0.5f;
    dst_.push_back(D2D1::RectF(-half, -half, half, half));
    src_.push_back(src);
    // White with the opacity, as DrawBitmap's opacity: the sprite's premultiplied pixels times opacity.
    // The shade tints the sprite's colour (multiplied in), leaving its coverage alone.
    const float k = std::clamp(shade, 0.f, 1.f);
    color_.push_back(D2D1::ColorF(k * float((tintRgb >> 16) & 0xFF) / 255.f, k * float((tintRgb >> 8) & 0xFF) / 255.f,
                                  k * float(tintRgb & 0xFF) / 255.f, std::clamp(opacity, 0.f, 1.f)));
    xf_.push_back(spriteTransform(x, y, angleRad, flipX, flatY));
}

void SpriteRun::flush() {
    if (dst_.empty()) return;
    const UINT32 start = batch_->GetSpriteCount();
    if (SUCCEEDED(batch_->AddSprites(UINT32(dst_.size()), dst_.data(), src_.data(), color_.data(), xf_.data()))) {
        // DrawSpriteBatch requires aliased mode; the sprites' transparent borders make the quad edges invisible anyway.
        const D2D1_ANTIALIAS_MODE aa = dc3_->GetAntialiasMode();
        dc3_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        dc3_->DrawSpriteBatch(batch_, start, UINT32(dst_.size()), assets_.atlas(), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                              D2D1_SPRITE_OPTIONS_NONE);
        dc3_->SetAntialiasMode(aa);
    }
    dst_.clear();
    src_.clear();
    color_.clear();
    xf_.clear();
}

namespace {

// snowTop: shared vertical gradient (crest white to a faint blue base), aimed at this bank here; snowShade: edge line.
void drawSnowBank(ID2D1DeviceContext* dc, ID2D1Factory1* factory, const SnowBankState& bank,
                  const CollisionScene& collision, const SceneSnapshot& snap, ID2D1LinearGradientBrush* snowTop,
                  ID2D1SolidColorBrush* snowShade) {
    if (!bank.visible || bank.mass.size() < 2) return;
    // Compute unoccluded horizontal spans above this ledge so foreground windows cleanly clip the snowbank (SUR-02, M-14).
    const double x0 = bank.originX;
    const double x1 = bank.originX + double(bank.mass.size()) * bank.binWidthPx;
    const auto spans = collision.visibleDepositSpans(x0, x1, bank.originY, bank.maxDepthPx + 4.0, 4.0,
                                                     bank.zOrder, bank.monitorIndex, snap);
    if (spans.empty()) return;

    if (!snowTop || !snowShade) return;
    snowTop->SetStartPoint(D2D1::Point2F(0.f, float(bank.originY - bank.maxDepthPx)));
    snowTop->SetEndPoint(D2D1::Point2F(0.f, float(bank.originY + 1.0)));

    for (const auto& sp : spans) {
        const int i0 = std::max(0, int(std::floor((sp.a - bank.originX) / bank.binWidthPx)));
        const int i1 = std::min(int(bank.mass.size()) - 1, int(std::ceil((sp.b - bank.originX) / bank.binWidthPx)));
        if (i1 <= i0) continue;

        bool anyMass = false;
        for (int i = i0; i <= i1; ++i) if (bank.mass[i] > 0.25f) { anyMass = true; break; }
        if (!anyMass) continue;

        dc->PushAxisAlignedClip(D2D1::RectF(float(sp.a), float(bank.originY - bank.maxDepthPx - 6.0),
                                            float(sp.b), float(bank.originY + 3.0)),
                                D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        ComPtr<ID2D1PathGeometry> geo;
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && SUCCEEDED(geo->Open(&sink))) {
            const float baseY = float(bank.originY + 1.0);
            const float startX = float(bank.originX + double(i0) * bank.binWidthPx);
            sink->BeginFigure(D2D1::Point2F(startX, baseY), D2D1_FIGURE_BEGIN_FILLED);
            // Crest through the bin centres, heights smoothed over three bins (reads as a soft curve at bin spacing and
            // tessellates far cheaper than a spline); the ends taper, and runs of bare ledge collapse to one segment.
            auto rawH = [&](int i) {
                const float taper = (i == i0 || i == i1) ? 0.35f : 1.0f;
                return std::min(float(bank.maxDepthPx), bank.mass[i] * bank.roughSeed[i] * taper);
            };
            std::vector<D2D1_POINT_2F> pts;
            pts.reserve(std::size_t(i1 - i0 + 2));
            int bareRun = 0;  // bare points pushed in a row: from the second on, the last one just moves along
            for (int i = i0; i <= i1; ++i) {
                const float hl = rawH(std::max(i0, i - 1)), hc = rawH(i), hr = rawH(std::min(i1, i + 1));
                const float hPx = 0.25f * hl + 0.5f * hc + 0.25f * hr;
                const bool bare = hPx < 0.05f;
                const D2D1_POINT_2F pt = D2D1::Point2F(float(bank.originX + (double(i) + 0.5) * bank.binWidthPx),
                                                       float(bank.originY) - hPx);
                if (bare && bareRun >= 2) pts.back() = pt;
                else pts.push_back(pt);
                bareRun = bare ? bareRun + 1 : 0;
            }
            sink->AddLines(pts.data(), UINT32(pts.size()));
            const float endX = float(bank.originX + double(i1 + 1) * bank.binWidthPx);
            sink->AddLine(D2D1::Point2F(endX, baseY));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            dc->FillGeometry(geo.Get(), snowTop);
            dc->DrawGeometry(geo.Get(), snowShade, std::max(1.f, 1.2f * bank.dpiScale));
        }
        dc->PopAxisAlignedClip();
    }
}

void drawFrostSurface(ID2D1DeviceContext* dc, const FrostSurfaceState& fs, const CollisionScene& collision, const SceneSnapshot& snap) {
    if (!fs.visible || fs.progress <= 0.02) return;
    const float d = fs.dpiScale;
    const float reach = float(fs.maxDepthPx * fs.progress);
    const float alpha = float(0.68 * fs.progress);
    ComPtr<ID2D1SolidColorBrush> br, hi;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.78f, 0.92f, 1.0f, alpha), &br);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.99f, 1.0f, alpha * 0.85f), &hi);

    // Draw organic crystalline branches from the 4 window corners, skipping any corner occluded by a higher window.
    const struct { float x, y, dx, dy; } corners[4] = {
        {float(fs.bounds.x), float(fs.bounds.y), 1.f, 1.f},
        {float(fs.bounds.right()), float(fs.bounds.y), -1.f, 1.f},
        {float(fs.bounds.x), float(fs.bounds.bottom()), 1.f, -1.f},
        {float(fs.bounds.right()), float(fs.bounds.bottom()), -1.f, -1.f},
    };
    for (int ci = 0; ci < 4; ++ci) {
        if (collision.isOccludedForZ(corners[ci].x + corners[ci].dx * 4.f, corners[ci].y + corners[ci].dy * 4.f, fs.zOrder, snap))
            continue;
        for (int b = 0; b < 5; ++b) {
            const float ang = float(b) * (kPiF * 0.5f / 4.f);
            const float len = reach * (0.65f + 0.35f * std::sin(float(fs.seed + ci * 7 + b * 3)));
            const float ex = corners[ci].x + corners[ci].dx * std::cos(ang) * len;
            const float ey = corners[ci].y + corners[ci].dy * std::sin(ang) * len;
            dc->DrawLine(D2D1::Point2F(corners[ci].x, corners[ci].y), D2D1::Point2F(ex, ey), br.Get(), 1.4f * d);
            // Secondary crystal barbs
            const float mx = (corners[ci].x + ex) * 0.55f, my = (corners[ci].y + ey) * 0.55f;
            for (float s : {-0.5f, 0.5f}) {
                const float bx = mx + corners[ci].dx * std::cos(ang + s) * len * 0.32f;
                const float by = my + corners[ci].dy * std::sin(ang + s) * len * 0.32f;
                dc->DrawLine(D2D1::Point2F(mx, my), D2D1::Point2F(bx, by), hi.Get(), 1.0f * d);
            }
        }
    }
}

void drawBloomingMaiOrVine(ID2D1DeviceContext* dc, EffectAssets& assets, const DesktopEntity& e, double simTime) {
    const float d = e.dpiScale * float(e.scale);
    const float dir = float(e.facing);
    const float sway = std::sin(float(simTime * 1.4 + e.seed)) * 3.5f * d;
    const float len = 78.f * d * float(e.growth);
    if (len < 4.f) return;

    const bool isMai = (e.kind == EntityKind::BloomingMaiBranch);
    ComPtr<ID2D1SolidColorBrush> stemBr, leafBr, budBr;
    dc->CreateSolidColorBrush(isMai ? colorOf(0x78350F, 0.92f) : colorOf(0x15803D, 0.88f), &stemBr);
    dc->CreateSolidColorBrush(isMai ? colorOf(0x64854A, 0.85f) : colorOf(0x22C55E, 0.88f), &leafBr);
    dc->CreateSolidColorBrush(colorOf(0xFACC15, 0.95f), &budBr);

    const float x0 = float(e.x), y0 = float(e.y);
    const float x1 = x0 + dir * len * 0.55f, y1 = y0 + len * 0.22f + sway * 0.4f;
    const float x2 = x0 + dir * len, y2 = y0 + len * 0.42f + sway;
    dc->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), stemBr.Get(), 2.8f * d);
    dc->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), stemBr.Get(), 2.0f * d);

    // Secondary twig
    const float tx = x1 + dir * len * 0.32f, ty = y1 - len * 0.16f + sway * 0.6f;
    dc->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(tx, ty), stemBr.Get(), 1.6f * d);

    const D2D1_POINT_2F nodes[4] = {{x1, y1}, {tx, ty}, {(x1 + x2) * 0.5f, (y1 + y2) * 0.5f}, {x2, y2}};
    for (int i = 0; i < 4; ++i) {
        const float nodeGrowth = std::clamp(float(e.growth) * 1.4f - float(i) * 0.2f, 0.f, 1.f);
        if (nodeGrowth <= 0.05f) continue;
        if (isMai) {
            if (nodeGrowth < 0.45f) {
                dc->FillEllipse(D2D1::Ellipse(nodes[i], 3.5f * d * nodeGrowth * 2.f, 4.5f * d * nodeGrowth * 2.f), budBr.Get());
            } else {
                drawSprite(dc, assets.spriteFor(SpriteKind::GoldenMaiWhole, std::uint8_t(i % 3)),
                           nodes[i].x, nodes[i].y, 20.f * d * nodeGrowth, float(i) * 0.7f, 0.96f);
            }
        } else {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(nodes[i].x, nodes[i].y - 3.f * d), 6.f * d * nodeGrowth, 3.5f * d * nodeGrowth), leafBr.Get());
            if (i == 3 && nodeGrowth > 0.7f)
                dc->FillEllipse(D2D1::Ellipse(nodes[i], 3.5f * d, 3.5f * d), budBr.Get());
        }
    }
}

void drawAmbientLayers(ID2D1DeviceContext* dc, const AmbientOverlayState& amb, const Rect& mon, float d) {
    const float W = float(mon.w), H = float(mon.h);
    const float ox = float(mon.x), oy = float(mon.y);

    // E05 Summer Breeze warm sunlight corner glow
    if (amb.summerWarmth > 0.01) {
        const D2D1_GRADIENT_STOP stops[] = {
            {0.f, colorOf(0xFEF3C7, float(amb.summerWarmth * 0.42))},
            {0.55f, colorOf(0xFDE68A, float(amb.summerWarmth * 0.16))},
            {1.f, colorOf(0xFDE68A, 0.f)},
        };
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1RadialGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, &coll)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(ox + W * 0.92f, oy + H * 0.04f),
                                                                                        {}, W * 0.55f, H * 0.55f), coll.Get(), &br))) {
            dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
        }
    }

    // E09 Fog / E30 Spooky low mist near bottom edge & taskbar
    if (amb.fogOpacity > 0.01) {
        const float fogH = H * 0.24f;
        const D2D1_GRADIENT_STOP stops[] = {
            {0.f, colorOf(0xE2E8F0, 0.f)},
            {0.6f, colorOf(0xCBD5E1, float(amb.fogOpacity * 0.35))},
            {1.f, colorOf(0xF1F5F9, float(amb.fogOpacity * 0.55))},
        };
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, &coll)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(ox, oy + H - fogH),
                                                                                        D2D1::Point2F(ox, oy + H)), coll.Get(), &br))) {
            dc->FillRectangle(D2D1::RectF(ox, oy + H - fogH, ox + W, oy + H), br.Get());
        }
    }

    // E15 Aurora flowing translucent ribbons along upper display edge
    if (amb.auroraOpacity > 0.01) {
        const std::uint32_t cols[3] = {0x34D399, 0x22D3EE, 0xA855F7};
        for (int r = 0; r < 3; ++r) {
            const float yBase = oy + H * (0.06f + 0.055f * float(r));
            const float drift = std::sin(float(amb.auroraPhase) + float(r) * 1.4f) * 32.f * d;
            const D2D1_GRADIENT_STOP stops[] = {
                {0.f, colorOf(cols[r], 0.f)},
                {0.5f, colorOf(cols[r], float(amb.auroraOpacity * 0.32))},
                {1.f, colorOf(cols[r], 0.f)},
            };
            ComPtr<ID2D1GradientStopCollection> coll;
            ComPtr<ID2D1RadialGradientBrush> br;
            if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, &coll)) &&
                SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(
                    D2D1::Point2F(ox + W * (0.25f + 0.25f * float(r)) + drift, yBase), {}, W * 0.42f, H * 0.14f), coll.Get(), &br))) {
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ox + W * (0.25f + 0.25f * float(r)) + drift, yBase), W * 0.42f, H * 0.14f), br.Get());
            }
        }
    }

    // E12 Rainbow subtle translucent spectral arc in upper right corner
    if (amb.rainbowOpacity > 0.01) {
        const std::uint32_t bands[6] = {0xEF4444, 0xF97316, 0xEAB308, 0x22C55E, 0x3B82F6, 0x8B5CF6};
        const float cx = ox + W * 0.82f, cy = oy + H * 0.38f;
        for (int i = 0; i < 6; ++i) {
            ComPtr<ID2D1SolidColorBrush> br;
            dc->CreateSolidColorBrush(colorOf(bands[i], float(amb.rainbowOpacity * 0.20)), &br);
            const float rad = (190.f - float(i) * 10.f) * d;
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), br.Get(), 9.f * d);
        }
    }

    // E18 Underwater subtle blue tint
    if (amb.underwaterOpacity > 0.01) {
        ComPtr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(colorOf(0x0284C7, float(amb.underwaterOpacity * 0.28)), &br);
        dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
    }

    // E26 Tet warm golden ambience / E27 Mid-Autumn soft harvest moonlight
    if (amb.tetGlow > 0.01) {
        const D2D1_GRADIENT_STOP stops[] = {{0.f, colorOf(0xF59E0B, float(amb.tetGlow * 0.26))}, {1.f, colorOf(0xF59E0B, 0.f)}};
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1RadialGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, &coll)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(ox + W * 0.5f, oy), {}, W * 0.65f, H * 0.32f), coll.Get(), &br))) {
            dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H * 0.4f), br.Get());
        }
    }
    if (amb.moonGlow > 0.01) {
        const float mx = ox + W * 0.86f, my = oy + H * 0.14f;
        const D2D1_GRADIENT_STOP stops[] = {{0.f, colorOf(0xFEF08A, float(amb.moonGlow * 0.85))}, {0.32f, colorOf(0xFDE68A, float(amb.moonGlow * 0.35))}, {1.f, colorOf(0xFDE68A, 0.f)}};
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1RadialGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, &coll)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(mx, my), {}, 110.f * d, 110.f * d), coll.Get(), &br))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx, my), 110.f * d, 110.f * d), br.Get());
        }
    }

    // E10 Thunderstorm optional muted single glow (strictly capped, never rapid strobe)
    if (amb.stormGlow > 0.005) {
        ComPtr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(colorOf(0xE0F2FE, float(amb.stormGlow)), &br);
        dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
    }

    // E41 Workspace Transition subtle edge veil
    if (amb.workspaceVeil > 0.01) {
        const float alpha = float(amb.workspaceVeil * 0.22);
        const D2D1_GRADIENT_STOP stops[] = {
            {0.f, colorOf(0x38BDF8, amb.workspaceDir >= 0 ? alpha : 0.f)},
            {1.f, colorOf(0x38BDF8, amb.workspaceDir >= 0 ? 0.f : alpha)},
        };
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, &coll)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(ox, oy), D2D1::Point2F(ox + W, oy)), coll.Get(), &br))) {
            dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
        }
    }

    // E45 Cursor Spotlight (opt-in presentation aid: soft bright hole around cursor, subtle outer dim)
    if (amb.spotlightActive && amb.cursorValid && mon.contains(amb.cursorX, amb.cursorY)) {
        const float r = float(amb.spotlightRadiusDip) * d;
        const D2D1_GRADIENT_STOP stops[] = {
            {0.f, D2D1::ColorF(0, 0, 0, 0.f)},
            {0.72f, D2D1::ColorF(0, 0, 0, 0.f)},
            {1.f, D2D1::ColorF(0, 0, 0, float(amb.spotlightDim))},
        };
        ComPtr<ID2D1GradientStopCollection> coll;
        ComPtr<ID2D1RadialGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, &coll)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(float(amb.cursorX), float(amb.cursorY)),
                                                                                        {}, r * 1.45f, r * 1.45f), coll.Get(), &br))) {
            dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
        }
    }
}

}  // namespace

// The water at the bottom of a monitor while it rains: a gently moving surface, lighter on top and deeper below,
// with a bright line where it meets the air and flattened rings where the drops land.
void drawGroundWater(ID2D1DeviceContext* dc, ID2D1Factory1* factory, const GroundWaterState& gw,
                     const std::vector<WaterRipple>& ripples, const CollisionScene& collision, const SceneSnapshot& snap,
                     double simTime) {
    if (gw.monitorIndex < 0 || gw.monitorIndex >= int(snap.monitors.size())) return;
    const auto& mon = snap.monitors[gw.monitorIndex];
    const float d = gw.dpiScale;
    const double depth = gw.level * gw.depthPx;
    if (depth < 0.5) return;
    const double gy = mon.bounds.bottom();
    const auto spans = collision.visibleDepositSpans(mon.bounds.x, mon.bounds.right(), gy, depth + 6.0 * d, 2.0,
                                                     kGroundZOrder, gw.monitorIndex, snap);
    if (spans.empty()) return;

    auto surfaceY = [&](double x) {
        const double a = 1.4 * d * std::min(1.0, gw.level * 1.5);
        return gy - depth + a * std::sin(x * 0.021 / d + simTime * 1.3) + a * 0.6 * std::sin(x * 0.047 / d - simTime * 0.8);
    };

    ComPtr<ID2D1GradientStopCollection> stops;
    const D2D1_GRADIENT_STOP s[] = {
        {0.0f, D2D1::ColorF(0.72f, 0.88f, 0.98f, 0.46f)},
        {0.35f, D2D1::ColorF(0.38f, 0.66f, 0.88f, 0.50f)},
        {1.0f, D2D1::ColorF(0.16f, 0.40f, 0.66f, 0.60f)},
    };
    if (FAILED(dc->CreateGradientStopCollection(s, 3, &stops))) return;
    ComPtr<ID2D1LinearGradientBrush> body;
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.f, float(gy - depth - 2.0 * d)),
                                                                      D2D1::Point2F(0.f, float(gy))),
                                  stops.Get(), &body);
    ComPtr<ID2D1SolidColorBrush> line, ring;
    dc->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 0.55f), &line);
    dc->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 0.6f), &ring);
    if (!body || !line || !ring) return;

    const double step = std::max(6.0, 12.0 * d);
    for (const auto& sp : spans) {
        dc->PushAxisAlignedClip(D2D1::RectF(float(sp.a), float(gy - depth - 8.0 * d), float(sp.b), float(gy + 1.0)),
                                D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        ComPtr<ID2D1PathGeometry> fillGeo, lineGeo;
        ComPtr<ID2D1GeometrySink> fs, ls;
        if (SUCCEEDED(factory->CreatePathGeometry(&fillGeo)) && SUCCEEDED(fillGeo->Open(&fs)) &&
            SUCCEEDED(factory->CreatePathGeometry(&lineGeo)) && SUCCEEDED(lineGeo->Open(&ls))) {
            fs->BeginFigure(D2D1::Point2F(float(sp.a), float(gy + 1.0)), D2D1_FIGURE_BEGIN_FILLED);
            ls->BeginFigure(D2D1::Point2F(float(sp.a), float(surfaceY(sp.a))), D2D1_FIGURE_BEGIN_HOLLOW);
            for (double x = sp.a; ; x += step) {
                const double cx = std::min(x, sp.b);
                const D2D1_POINT_2F pt = D2D1::Point2F(float(cx), float(surfaceY(cx)));
                fs->AddLine(pt);
                if (cx > sp.a) ls->AddLine(pt);
                if (cx >= sp.b) break;
            }
            fs->AddLine(D2D1::Point2F(float(sp.b), float(gy + 1.0)));
            fs->EndFigure(D2D1_FIGURE_END_CLOSED);
            ls->EndFigure(D2D1_FIGURE_END_OPEN);
            fs->Close();
            ls->Close();
            dc->FillGeometry(fillGeo.Get(), body.Get());
            dc->DrawGeometry(lineGeo.Get(), line.Get(), std::max(1.f, 1.2f * d));
        }
        for (const auto& r : ripples) {
            if (r.monitorIndex != gw.monitorIndex || r.x < sp.a || r.x > sp.b) continue;
            const double q = std::clamp(r.age / std::max(0.05, r.lifetime), 0.0, 1.0);
            const double e = 1.0 - (1.0 - q) * (1.0 - q) * (1.0 - q);  // ease-out: fast spread, slow settle
            const float rad = float(r.maxRadius * e);
            const float y = float(surfaceY(r.x) + 1.5 * d);
            ring->SetOpacity(float(0.6 * (1.0 - q)));
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(float(r.x), y), rad, rad * 0.22f), ring.Get(), std::max(0.8f, 1.1f * d));
            if (q > 0.18) {
                ring->SetOpacity(float(0.4 * (1.0 - q)));
                dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(float(r.x), y), rad * 0.55f, rad * 0.12f), ring.Get(), std::max(0.8f, 1.f * d));
            }
        }
        dc->PopAxisAlignedClip();
    }
}

// A shaded ball of snow: lit from the upper left, bluish in its own shadow, with a few marks that turn as it rolls.
// The head of a snowman gets a face and a hat, the middle ball buttons and twig arms.
void drawSnowball(ID2D1DeviceContext* dc, const SnowballState& b, ID2D1RadialGradientBrush* body, ID2D1SolidColorBrush* solid,
                  bool hasRider) {
    const float x = float(b.x), y = float(b.y), r = float(b.radius);
    if (r < 1.f) return;
    if (!b.falling && b.below == 0) {
        solid->SetColor(D2D1::ColorF(0.22f, 0.32f, 0.48f, 0.16f));
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + r * 0.08f, y + r * 0.94f - float(b.hopY)), r * 0.95f, r * 0.20f), solid);
    }
    body->SetCenter(D2D1::Point2F(x - r * 0.32f, y - r * 0.38f));
    body->SetGradientOriginOffset(D2D1::Point2F(0.f, 0.f));
    body->SetRadiusX(r * 1.38f);
    body->SetRadiusY(r * 1.38f);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r, r), body);
    solid->SetColor(D2D1::ColorF(0.60f, 0.70f, 0.85f, 0.45f));
    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r, r), solid, std::max(0.8f, r * 0.05f));
    solid->SetColor(D2D1::ColorF(0.70f, 0.78f, 0.90f, 0.55f));
    for (int k = 0; k < 3; ++k) {
        const float a = float(b.spin) + float(k) * 2.094f + float(b.id % 7);
        const float rho = r * (0.42f + 0.12f * float(k));
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + std::cos(a) * rho, y + std::sin(a) * rho), r * 0.08f, r * 0.07f), solid);
    }

    if (b.level == 1 && hasRider) {  // the body of a finished snowman (two balls alone are just a stack)
        solid->SetColor(D2D1::ColorF(0.13f, 0.13f, 0.15f, 0.95f));
        for (int k = -1; k <= 1; ++k)
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + float(k) * r * 0.36f - r * 0.05f), r * 0.085f, r * 0.085f), solid);
        {
            solid->SetColor(D2D1::ColorF(0.42f, 0.27f, 0.15f, 0.95f));
            const float wdt = std::max(1.f, r * 0.08f);
            for (int side = -1; side <= 1; side += 2) {
                const float sx = float(side);
                const D2D1_POINT_2F s0 = D2D1::Point2F(x + sx * r * 0.82f, y - r * 0.18f);
                const D2D1_POINT_2F s1 = D2D1::Point2F(x + sx * r * 1.75f, y - r * 0.78f);
                dc->DrawLine(s0, s1, solid, wdt);
                dc->DrawLine(D2D1::Point2F(x + sx * r * 1.45f, y - r * 0.58f), D2D1::Point2F(x + sx * r * 1.62f, y - r * 0.38f), solid, wdt * 0.8f);
            }
            if (b.look & 1u) {  // scarf at the neck
                solid->SetColor(D2D1::ColorF(0.84f, 0.16f, 0.20f, 0.95f));
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x - r * 0.62f, y - r * 1.0f, x + r * 0.62f, y - r * 0.80f),
                                                           r * 0.08f, r * 0.08f), solid);
                dc->FillRectangle(D2D1::RectF(x + r * 0.22f, y - r * 0.86f, x + r * 0.40f, y - r * 0.38f), solid);
            }
        }
    }
    if (b.level == 2) {
        solid->SetColor(D2D1::ColorF(0.10f, 0.10f, 0.12f, 0.95f));
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x - r * 0.30f, y - r * 0.16f), r * 0.10f, r * 0.11f), solid);
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + r * 0.30f, y - r * 0.16f), r * 0.10f, r * 0.11f), solid);
        for (int k = -2; k <= 2; ++k)
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + float(k) * r * 0.15f, y + r * 0.36f - r * 0.035f * float(k * k)),
                                          r * 0.05f, r * 0.05f), solid);
        // Carrot nose, pointing a little to the side.
        solid->SetColor(D2D1::ColorF(0.96f, 0.52f, 0.12f, 1.f));
        const D2D1_POINT_2F n0 = D2D1::Point2F(x - r * 0.02f, y - r * 0.02f - r * 0.09f);
        const D2D1_POINT_2F n1 = D2D1::Point2F(x + r * 0.58f, y + r * 0.08f);
        const D2D1_POINT_2F n2 = D2D1::Point2F(x - r * 0.02f, y - r * 0.02f + r * 0.09f);
        dc->DrawLine(n0, n1, solid, std::max(1.f, r * 0.06f));
        dc->DrawLine(n2, n1, solid, std::max(1.f, r * 0.06f));
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + r * 0.08f, y - r * 0.02f), r * 0.10f, r * 0.08f), solid);
        switch (b.look % 4u) {
        case 0:  // top hat
            solid->SetColor(D2D1::ColorF(0.10f, 0.10f, 0.12f, 1.f));
            dc->FillRectangle(D2D1::RectF(x - r * 0.75f, y - r * 0.96f, x + r * 0.75f, y - r * 0.82f), solid);
            dc->FillRectangle(D2D1::RectF(x - r * 0.48f, y - r * 1.78f, x + r * 0.48f, y - r * 0.90f), solid);
            solid->SetColor(D2D1::ColorF(0.78f, 0.15f, 0.18f, 1.f));
            dc->FillRectangle(D2D1::RectF(x - r * 0.48f, y - r * 1.06f, x + r * 0.48f, y - r * 0.92f), solid);
            break;
        case 1:  // red knit cap
        case 2: {  // green knit cap
            solid->SetColor(b.look % 4u == 1 ? D2D1::ColorF(0.86f, 0.20f, 0.22f, 1.f) : D2D1::ColorF(0.15f, 0.55f, 0.35f, 1.f));
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y - r * 0.70f), r * 0.80f, r * 0.50f), solid);
            solid->SetColor(D2D1::ColorF(0.96f, 0.96f, 0.98f, 1.f));
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x - r * 0.84f, y - r * 0.80f, x + r * 0.84f, y - r * 0.60f),
                                                       r * 0.1f, r * 0.1f), solid);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y - r * 1.24f), r * 0.20f, r * 0.20f), solid);
            break;
        }
        default: break;  // bare head
        }
    }
}

namespace {
void drawPacketContents(ID2D1DeviceContext* dc, ID2D1Factory1* factory, IDWriteFactory* dwrite, EffectAssets& assets,
                        const RenderPacket& pkt, const CollisionScene& collision, const Rect& viewportRect,
                        int monitorIndex, float dpiScale, float previewScale);
}  // namespace

void drawPacketToContext(ID2D1DeviceContext* dc, ID2D1Factory1* factory, IDWriteFactory* dwrite, EffectAssets& assets,
                         const RenderPacket& pkt, const CollisionScene& collision, const Rect& viewportRect,
                         int monitorIndex, float dpiScale, float previewScale) {
    if (!dc || !factory) return;
    // Behind windows: everything is drawn through a mask of the viewport minus the window rectangles, so a window
    // cuts a petal or a snow layer cleanly at its edge. Aliased: the holes are whole-pixel rectangles.
    ComPtr<ID2D1PathGeometry> mask;
    const auto holes = layeringHoles(pkt.scene, pkt.layering);
    bool anyHole = false;
    for (const auto& h : holes) anyHole = anyHole || h.intersects(viewportRect);
    if (anyHole) {
        ComPtr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreatePathGeometry(&mask)) && SUCCEEDED(mask->Open(&sink))) {
            for (const auto& r : visibleRegionRects(viewportRect, holes)) {
                sink->BeginFigure(D2D1::Point2F(float(r.x), float(r.y)), D2D1_FIGURE_BEGIN_FILLED);
                const D2D1_POINT_2F pts[] = {D2D1::Point2F(float(r.right()), float(r.y)),
                                             D2D1::Point2F(float(r.right()), float(r.bottom())),
                                             D2D1::Point2F(float(r.x), float(r.bottom()))};
                sink->AddLines(pts, 3);
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            }
            if (FAILED(sink->Close())) mask.Reset();
        } else {
            mask.Reset();
        }
        if (!mask) return;  // never draw over windows the user asked to keep clear
    }
    dc->SetTransform(D2D1::Matrix3x2F::Translation(float(-viewportRect.x), float(-viewportRect.y)) *
                     D2D1::Matrix3x2F::Scale(previewScale, previewScale));
    if (mask)
        dc->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), mask.Get(), D2D1_ANTIALIAS_MODE_ALIASED), nullptr);
    drawPacketContents(dc, factory, dwrite, assets, pkt, collision, viewportRect, monitorIndex, dpiScale, previewScale);
    if (mask) dc->PopLayer();
}

namespace {
void drawPacketContents(ID2D1DeviceContext* dc, ID2D1Factory1* factory, IDWriteFactory* dwrite, EffectAssets& assets,
                        const RenderPacket& pkt, const CollisionScene& collision, const Rect& viewportRect,
                        int monitorIndex, float dpiScale, float previewScale) {
    dc->SetTransform(D2D1::Matrix3x2F::Translation(float(-viewportRect.x), float(-viewportRect.y)) *
                     D2D1::Matrix3x2F::Scale(previewScale, previewScale));

    // 1. Ambient & lighting background layers, then the E53 sky backdrops
    drawAmbientLayers(dc, pkt.ambient, viewportRect, dpiScale);
    SpriteRun sprites(dc, assets);
    drawThemeBackdrops(dc, sprites, assets, pkt.ambient, viewportRect, dpiScale, pkt.simTimeSec);

    // 2. Frost corner branches (E08 / E28)
    for (const auto& fs : pkt.frostSurfaces) {
        if (monitorIndex >= 0 && fs.monitorIndex != monitorIndex) continue;
        drawFrostSurface(dc, fs, collision, pkt.scene);
    }

    // 3. Snowbanks (E01 / E28) — smooth curved Bezier heightfields clipped per exposed span
    if (!pkt.snowBanks.empty()) {
        // Bright at the crest, faintly blue in the body of the layer, with a soft blue edge line.
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP gs[] = {
            {0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.97f)},
            {0.55f, D2D1::ColorF(0.94f, 0.965f, 1.0f, 0.95f)},
            {1.0f, D2D1::ColorF(0.82f, 0.88f, 0.96f, 0.93f)},
        };
        ComPtr<ID2D1LinearGradientBrush> snowTop;
        ComPtr<ID2D1SolidColorBrush> snowShade;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &stops)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(), D2D1::Point2F(0.f, 1.f)),
                                                    stops.Get(), &snowTop)) &&
            SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.74f, 0.83f, 0.94f, 0.55f), &snowShade))) {
            for (const auto& b : pkt.snowBanks) {
                if (monitorIndex >= 0 && b.monitorIndex != monitorIndex) continue;
                drawSnowBank(dc, factory, b, collision, pkt.scene, snowTop.Get(), snowShade.Get());
            }
        }
    }

    // 3b. Rain water at the bottom of the screen (E07 / E10)
    for (const auto& gw : pkt.groundWater) {
        if (monitorIndex >= 0 && gw.monitorIndex != monitorIndex) continue;
        drawGroundWater(dc, factory, gw, pkt.waterRipples, collision, pkt.scene, pkt.simTimeSec);
    }
    // 3c. Calm water for floating lanterns and the dragon boat (E48 / E52)
    if (pkt.ambient.themeWater > 0.01) {
        const Rect wa = monitorIndex >= 0 && monitorIndex < int(pkt.scene.monitors.size()) ? pkt.scene.monitors[monitorIndex].workArea
                                                                                             : viewportRect;
        drawThemeWater(dc, pkt.ambient, wa, dpiScale, pkt.simTimeSec);
    }

    // 4. Discrete Botanical & Leaf Deposits (E02 Golden Mai, E03 Peach Blossom, E04 Sakura, E06 Autumn Leaves, E31 Rose)
    for (const auto& dep : pkt.discreteDeposits) {
        if (!dep.visible) continue;
        if (monitorIndex >= 0 && dep.monitorIndex != monitorIndex) continue;
        WindowGeom groundGeom;
        const WindowGeom* w = resolveSurface(pkt.scene, dep.surface, groundGeom);
        if (!w) continue;
        const double wx = w->bounds.x + dep.localX;
        const double wy = w->bounds.y + dep.localY;
        if (collision.isOccludedForZ(wx, wy, dep.zOrder, pkt.scene)) continue;
        const float fade = float(std::clamp(1.0 - std::max(0.0, dep.age - dep.maxAge * 0.75) / (dep.maxAge * 0.25), 0.0, 1.0));
        sprites.draw(assets.spriteFor(dep.sprite, dep.variant), float(wx), float(wy), float(dep.sizePx), float(dep.angle),
                     float(dep.opacity) * fade, 1.f, float(dep.flatY), float(dep.shade));
    }
    sprites.flush();

    // 5. Merging Water Droplets (E07 / E10)
    if (!pkt.waterDroplets.empty()) {
        ComPtr<ID2D1SolidColorBrush> dropBr, hiBr;
        dc->CreateSolidColorBrush(colorOf(0xBAE6FD, 0.58f), &dropBr);
        dc->CreateSolidColorBrush(colorOf(0xFFFFFF, 0.80f), &hiBr);
        for (const auto& dr : pkt.waterDroplets) {
            if (!dr.visible) continue;
            if (monitorIndex >= 0 && dr.monitorIndex != monitorIndex) continue;
            const WindowGeom* w = nullptr;
            for (const auto& cand : pkt.scene.windows) if (cand.id == dr.surface) { w = &cand; break; }
            if (!w) continue;
            const float x = float(w->bounds.x + dr.localX);
            const float y = float(w->bounds.y + dr.localY);
            if (collision.isOccludedForZ(x, y, dr.zOrder, pkt.scene)) continue;
            const float r = float((2.2 + 1.8 * std::cbrt(dr.volume)) * dr.dpiScale);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r * 0.85f, r * 1.15f), dropBr.Get());
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x - r * 0.25f, y - r * 0.3f), r * 0.28f, r * 0.28f), hiBr.Get());
        }
    }

    // 5b. Snowballs and snowmen (E01 / E28), bases first so the balls above them draw on top
    if (!pkt.snowballs.empty()) {
        ComPtr<ID2D1GradientStopCollection> stops;
        const D2D1_GRADIENT_STOP s[] = {
            {0.0f, D2D1::ColorF(1.f, 1.f, 1.f, 1.f)},
            {0.50f, D2D1::ColorF(0.95f, 0.97f, 1.f, 1.f)},
            {0.80f, D2D1::ColorF(0.81f, 0.88f, 0.96f, 1.f)},
            {1.0f, D2D1::ColorF(0.64f, 0.75f, 0.90f, 1.f)},
        };
        ComPtr<ID2D1RadialGradientBrush> body;
        ComPtr<ID2D1SolidColorBrush> solid;
        if (SUCCEEDED(dc->CreateGradientStopCollection(s, 4, &stops)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(), D2D1::Point2F(), 1.f, 1.f),
                                                    stops.Get(), &body)) &&
            SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 1.f), &solid))) {
            for (int level = 0; level <= 2; ++level) {
                for (const auto& b : pkt.snowballs) {
                    if (b.level != level || !b.visible) continue;
                    if (monitorIndex >= 0 && b.monitorIndex != monitorIndex) continue;
                    if (!b.falling && collision.isOccludedForZ(b.x, b.y, b.zOrder, pkt.scene)) continue;
                    bool rider = false;
                    for (const auto& o : pkt.snowballs) if (o.below == b.id) { rider = true; break; }
                    drawSnowball(dc, b, body.Get(), solid.Get(), rider);
                }
            }
        }
    }

    // 6. Living Desktop Entities & Festive Decor (E21-E25, E26, E27, E30, E18)
    for (const auto& e : pkt.entities) {
        if (!e.visible) continue;
        if (monitorIndex >= 0 && e.monitorIndex != monitorIndex) continue;
        if (e.anchorSurface.valid() && collision.isOccludedForZ(e.x, e.y - 6.0 * e.dpiScale, e.zOrder, pkt.scene)) continue;
        if (drawThemeEntity(dc, sprites, assets, e, pkt.simTimeSec)) continue;
        sprites.flush();
        if (e.kind == EntityKind::BloomingMaiBranch || e.kind == EntityKind::LivingVine) {
            drawBloomingMaiOrVine(dc, assets, e, pkt.simTimeSec);
            continue;
        }
        SpriteKind sk = SpriteKind::PetCat;
        float size = 34.f * e.dpiScale * float(e.scale);
        float yOff = -size * 0.45f;
        float sway = 0.f;
        switch (e.kind) {
        case EntityKind::PetCat: sk = SpriteKind::PetCat; break;
        case EntityKind::PetDog: sk = SpriteKind::PetDog; break;
        case EntityKind::Butterfly:
            sk = SpriteKind::Butterfly;
            size = 24.f * e.dpiScale * float(e.scale);
            yOff = 0.f;
            sway = std::sin(float(e.animPhase * 4.0)) * 0.25f;
            break;
        case EntityKind::Penguin: sk = SpriteKind::Penguin; size = 28.f * e.dpiScale * float(e.scale); break;
        case EntityKind::Snowman: sk = SpriteKind::Snowman; size = 30.f * e.dpiScale * float(e.scale); break;
        case EntityKind::TetLantern:
            sk = SpriteKind::TetLantern;
            size = 42.f * e.dpiScale * float(e.scale);
            yOff = 0.f;
            sway = std::sin(float(e.animPhase * 0.8 + e.seed)) * 0.14f;
            break;
        case EntityKind::StarLantern:
            sk = SpriteKind::StarLantern;
            size = 44.f * e.dpiScale * float(e.scale);
            yOff = 0.f;
            sway = std::sin(float(e.animPhase * 0.6 + e.seed)) * 0.10f;
            break;
        case EntityKind::Pumpkin: sk = SpriteKind::Pumpkin; size = 26.f * e.dpiScale * float(e.scale); break;
        case EntityKind::SeaCreature: {
            ComPtr<ID2D1SolidColorBrush> br;
            dc->CreateSolidColorBrush(colorOf(0x7DD3FC, 0.42f), &br);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(e.x), float(e.y)), 16.f * e.dpiScale, 9.f * e.dpiScale), br.Get());
            continue;
        }
        default: break;
        }
        drawSprite(dc, assets.spriteFor(sk, std::uint8_t(e.id & 1u)), float(e.x), float(e.y) + yOff, size, sway,
                   float(e.opacity), float(e.facing));
    }

    sprites.flush();

    // 6b. The user's stickers (Decorate mode), under the falling particles so snow and petals pass in front
    for (const auto& st : pkt.stickers) {
        if (monitorIndex >= 0 && st.monitorIndex != monitorIndex) continue;
        const float size = float(st.size * std::max(0.0, st.appear));
        if (size < 1.f) continue;
        ID2D1Bitmap1* bmp = st.customAsset.empty() ? assets.spriteFor(st.sprite, st.variant) : assets.customSprite(st.customAsset);
        sprites.draw(bmp, float(st.x), float(st.y), size, float(st.angleRad), 1.f, st.flipX ? -1.f : 1.f);
    }
    sprites.flush();

    // 7. Active Particles (All particle effects E01-E07, E10-E11, E13-E14, E16-E20, E26-E32, E36)
    ComPtr<IDWriteTextFormat> glyphFmt;
    for (const auto& p : pkt.particles) {
        if (monitorIndex >= 0 && p.monitorIndex != monitorIndex) continue;
        const float fadeOut = float(std::clamp(1.0 - std::max(0.0, p.age - p.lifetime * 0.80) / std::max(0.1, p.lifetime * 0.20), 0.0, 1.0));
        const float fadeIn = float(std::clamp(p.age / 0.25, 0.0, 1.0));
        const float alpha = float(p.opacity) * fadeIn * fadeOut;
        if (alpha <= 0.01f && p.role != RoleSpark && p.role != RoleRocket) continue;
        if (drawThemeParticle(sprites, assets, p, alpha, pkt.simTimeSec)) continue;

        const bool textured = !(p.sprite == SpriteKind::RainStreak || p.sprite == SpriteKind::ShootingStar ||
                                p.sprite == SpriteKind::DigitalGlyph || p.sprite == SpriteKind::Firefly ||
                                p.sprite == SpriteKind::StarPoint || p.sprite == SpriteKind::Ember || p.sprite == SpriteKind::MagicMote ||
                                p.sprite == SpriteKind::DustMote || p.sprite == SpriteKind::DissolveSpark ||
                                p.sprite == SpriteKind::Confetti || p.sprite == SpriteKind::HailPellet ||
                                p.sprite == SpriteKind::RainSplash || p.sprite == SpriteKind::Balloon);
        if (!textured) sprites.flush();  // keeps the order with the shapes drawn below
        if (p.sprite == SpriteKind::RainStreak || p.sprite == SpriteKind::ShootingStar) {
            ComPtr<ID2D1SolidColorBrush> br;
            dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha), &br);
            const double len = std::max(1.0, std::hypot(p.vx, p.vy));
            const float dx = float(p.vx / len * p.sizePx), dy = float(p.vy / len * p.sizePx);
            dc->DrawLine(D2D1::Point2F(float(p.x) - dx, float(p.y) - dy), D2D1::Point2F(float(p.x), float(p.y)),
                         br.Get(), p.sprite == SpriteKind::ShootingStar ? 2.4f * dpiScale : 1.3f * dpiScale);
            continue;
        }
        if (p.sprite == SpriteKind::DigitalGlyph && dwrite) {
            if (!glyphFmt) {
                dwrite->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, std::max(10.f, float(p.sizePx)), L"", &glyphFmt);
            }
            if (glyphFmt) {
                ComPtr<ID2D1SolidColorBrush> br;
                dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha), &br);
                const wchar_t ch = kSyntheticGlyphs[p.variant % (std::size(kSyntheticGlyphs) - 1)];
                dc->DrawText(&ch, 1, glyphFmt.Get(), D2D1::RectF(float(p.x) - 12.f, float(p.y) - 12.f, float(p.x) + 18.f, float(p.y) + 18.f), br.Get());
            }
            continue;
        }
        if (p.sprite == SpriteKind::Firefly || p.sprite == SpriteKind::StarPoint || p.sprite == SpriteKind::Ember ||
            p.sprite == SpriteKind::MagicMote || p.sprite == SpriteKind::DustMote || p.sprite == SpriteKind::DissolveSpark) {
            const float pulse = (p.sprite == SpriteKind::Firefly || p.sprite == SpriteKind::StarPoint)
                ? float(0.45 + 0.55 * (0.5 + 0.5 * std::sin(pkt.simTimeSec * 2.8 + p.phase)))
                : 1.0f;
            ComPtr<ID2D1SolidColorBrush> coreBr, glowBr;
            dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha * pulse), &coreBr);
            const float r = float(p.sizePx * 0.5);
            if (p.glow > 0.05) {
                dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha * pulse * float(p.glow) * 0.30f), &glowBr);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(p.x), float(p.y)), r * 2.4f, r * 2.4f), glowBr.Get());
            }
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(p.x), float(p.y)), r, r), coreBr.Get());
            continue;
        }
        if (p.sprite == SpriteKind::Confetti || p.sprite == SpriteKind::HailPellet || p.sprite == SpriteKind::RainSplash) {
            ComPtr<ID2D1SolidColorBrush> br;
            dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha), &br);
            if (p.sprite == SpriteKind::Confetti) {
                D2D1_MATRIX_3X2_F prev;
                dc->GetTransform(&prev);
                dc->SetTransform(D2D1::Matrix3x2F::Rotation(float(p.angle * 180.0 / kPiF)) *
                                 D2D1::Matrix3x2F::Translation(float(p.x), float(p.y)) * prev);
                const float hw = float(p.sizePx * 0.48), hh = float(p.sizePx * 0.28);
                dc->FillRectangle(D2D1::RectF(-hw, -hh, hw, hh), br.Get());
                dc->SetTransform(prev);
            } else {
                const float r = float(p.sizePx * 0.5);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(p.x), float(p.y)), r, r), br.Get());
            }
            continue;
        }
        if (p.sprite == SpriteKind::Balloon) {
            ComPtr<ID2D1SolidColorBrush> br, strBr;
            dc->CreateSolidColorBrush(colorOf(p.colorRgb, alpha * 0.88f), &br);
            dc->CreateSolidColorBrush(colorOf(0xE2E8F0, alpha * 0.6f), &strBr);
            const float rx = float(p.sizePx * 0.42), ry = float(p.sizePx * 0.52);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(p.x), float(p.y)), rx, ry), br.Get());
            dc->DrawLine(D2D1::Point2F(float(p.x), float(p.y) + ry), D2D1::Point2F(float(p.x), float(p.y) + ry * 2.2f), strBr.Get(), 1.2f * dpiScale);
            continue;
        }

        // Textured GPU botanical / snow / bubble / heart sprites. A tumbling petal or leaf is foreshortened by the
        // cosine of its turn (never thinner than a sliver), mirrored past edge-on, and lit by how square it faces.
        float squash = 1.f, shade = 1.f;
        if (p.tumbleRate != 0.0) {
            const float c = float(std::cos(p.tumble));
            squash = (c < 0.f ? -1.f : 1.f) * std::max(0.14f, std::abs(c));
            shade = (0.80f + 0.20f * std::abs(c)) * (c < 0.f ? 0.92f : 1.f);
        }
        sprites.draw(assets.spriteFor(p.sprite, p.variant), float(p.x), float(p.y), float(p.sizePx), float(p.angle), alpha,
                     squash, 1.f, shade);
    }
    sprites.flush();

    // 7b. Theme overlays: links, music glow, atmosphere, and the banner on the primary monitor (or the preview)
    {
        bool bannerHere = monitorIndex < 0 || int(pkt.scene.monitors.size()) <= 1;
        if (!bannerHere) {
            int primary = 0;
            for (int i = 0; i < int(pkt.scene.monitors.size()); ++i) if (pkt.scene.monitors[i].primary) primary = i;
            bannerHere = primary == monitorIndex;
        }
        drawThemeOverlays(dc, dwrite, pkt, viewportRect, monitorIndex, dpiScale, bannerHere);
    }

    // 8. Window Motion Geometry-Only Outlines (E33, E34, E37, E38-E40)
    for (const auto& m : pkt.motionOutlines) {
        if (!m.rect.intersects(viewportRect)) continue;
        const float fade = (m.owner == EffectId::E34_FocusGlow) ? 1.0f : float(std::clamp(1.0 - m.age / std::max(0.05, m.lifetime), 0.0, 1.0));
        ComPtr<ID2D1SolidColorBrush> br, glowBr;
        dc->CreateSolidColorBrush(colorOf(m.colorRgb, float(m.opacity) * fade), &br);
        dc->CreateSolidColorBrush(colorOf(m.colorRgb, float(m.opacity) * fade * 0.28f), &glowBr);
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(float(m.rect.x), float(m.rect.y), float(m.rect.right()), float(m.rect.bottom())),
                                                       float(m.radiusDip) * m.dpiScale, float(m.radiusDip) * m.dpiScale);
        dc->DrawRoundedRectangle(rr, glowBr.Get(), float(m.strokeDip + 4.0) * m.dpiScale);
        dc->DrawRoundedRectangle(rr, br.Get(), float(m.strokeDip) * m.dpiScale);
    }

    // 9. Window & Click Ripples (E35, E43)
    for (const auto& rip : pkt.ripples) {
        if (!viewportRect.contains(rip.x, rip.y)) continue;
        const float q = float(std::clamp(rip.age / std::max(0.05, rip.lifetime), 0.0, 1.0));
        const float rad = float(lerp(rip.startRadius, rip.endRadius, 1.0 - (1.0 - q) * (1.0 - q)));
        ComPtr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(colorOf(rip.colorRgb, float(rip.opacity) * (1.f - q)), &br);
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(float(rip.x), float(rip.y)), rad, rad), br.Get(), std::max(1.5f, 2.5f * dpiScale * (1.f - q * 0.5f)));
    }

    // 10. Ephemeral Cursor Trail (E42)
    if (pkt.cursorTrail.size() >= 2) {
        ComPtr<ID2D1StrokeStyle> round;
        factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, &round);
        for (std::size_t i = 1; i < pkt.cursorTrail.size(); ++i) {
            const auto& a = pkt.cursorTrail[i - 1];
            const auto& b = pkt.cursorTrail[i];
            if (!viewportRect.contains(b.x, b.y)) continue;
            const float fade = float(std::clamp(1.0 - b.age / std::max(0.05, b.lifetime), 0.0, 1.0));
            ComPtr<ID2D1SolidColorBrush> br;
            dc->CreateSolidColorBrush(colorOf(0x38BDF8, fade * 0.72f), &br);
            dc->DrawLine(D2D1::Point2F(float(a.x), float(a.y)), D2D1::Point2F(float(b.x), float(b.y)),
                         br.Get(), std::max(1.2f, 4.5f * dpiScale * fade), round.Get());
        }
    }
}
}  // namespace

// ---------- EffectsRenderer ----------

LRESULT CALLBACK EffectsRenderer::overlayWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCHITTEST: return HTTRANSPARENT;      // Strictly click-through (M-05, REN-01)
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;  // Never accept focus (M-05)
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool EffectsRenderer::init(HINSTANCE inst) {
    shutdown();
    inst_ = inst;

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = &EffectsRenderer::overlayWndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kEffectsOverlayClass;
    RegisterClassExW(&wc);  // harmless if already registered

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    if (!log::check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, ARRAYSIZE(levels),
                                      D3D11_SDK_VERSION, &d3d_, nullptr, nullptr), "Effects D3D11CreateDevice") ||
        !log::check(d3d_.As(&dxgi), "Effects QI IDXGIDevice") ||
        !log::check(dxgi->GetAdapter(&adapter), "Effects GetAdapter") ||
        !log::check(adapter->GetParent(IID_PPV_ARGS(&dxgiFactory_)), "Effects GetParent IDXGIFactory2") ||
        !log::check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr,
                                      reinterpret_cast<void**>(d2dFactory_.GetAddressOf())), "Effects D2D1CreateFactory") ||
        !log::check(d2dFactory_->CreateDevice(dxgi.Get(), &d2d_), "Effects D2D1 CreateDevice") ||
        !log::check(d2d_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_), "Effects D2D1 CreateDeviceContext") ||
        !log::check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                        reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf())), "Effects DWriteCreateFactory") ||
        !log::check(DCompositionCreateDevice2(d2d_.Get(), IID_PPV_ARGS(&compDevice_)), "Effects DCompositionCreateDevice2")) {
        shutdown();
        return false;
    }

    if (!assets_.init(d2d_.Get(), d2dFactory_.Get())) {
        log::write("effects: failed to initialize procedural GPU sprite assets");
        shutdown();
        return false;
    }
    ready_ = true;
    log::write("effects renderer ready (D3D11 + D2D1 + DirectComposition)");
    return true;
}

void EffectsRenderer::destroyTargets() {
    for (auto& t : targets_) {
        if (dc_) dc_->SetTarget(nullptr);
        t.targetBitmap.Reset();
        t.visual.Reset();
        t.compTarget.Reset();
        if (t.waitable) { CloseHandle(t.waitable); t.waitable = nullptr; }
        t.swapChain.Reset();
        if (t.hwnd) { DestroyWindow(t.hwnd); t.hwnd = nullptr; }
    }
    targets_.clear();
}

void EffectsRenderer::shutdown() {
    ready_ = false;
    visible_ = false;
    destroyTargets();
    assets_.reset();
    compDevice_.Reset();
    dwrite_.Reset();
    dc_.Reset();
    d2d_.Reset();
    d2dFactory_.Reset();
    dxgiFactory_.Reset();
    d3d_.Reset();
}

bool EffectsRenderer::createMonitorTarget(const MonitorGeom& mon, int monIdx, MonitorTarget& out) {
    const int w = std::max(1, int(std::lround(mon.bounds.w)));
    const int h = std::max(1, int(std::lround(mon.bounds.h)));
    // Native cross-process click-through (WS_EX_LAYERED | WS_EX_TRANSPARENT), non-activating,
    // toolwindow, DirectComposition topmost overlay (M-05, REN-01).
    const DWORD exStyle = WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    HWND hwnd = CreateWindowExW(exStyle, kEffectsOverlayClass, L"", WS_POPUP,
                                int(std::lround(mon.bounds.x)), int(std::lround(mon.bounds.y)), w, h,
                                nullptr, nullptr, inst_, nullptr);
    if (!hwnd) { log::lastError("Effects CreateWindowEx"); return false; }

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = UINT(w);
    desc.Height = UINT(h);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    ComPtr<IDXGISwapChain1> sc;
    if (!log::check(dxgiFactory_->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &sc), "Effects CreateSwapChainForComposition")) {
        DestroyWindow(hwnd);
        return false;
    }
    ComPtr<IDXGISwapChain2> sc2;
    HANDLE waitable = nullptr;
    if (SUCCEEDED(sc.As(&sc2))) {
        sc2->SetMaximumFrameLatency(1);
        waitable = sc2->GetFrameLatencyWaitableObject();
    }

    ComPtr<IDXGISurface> surface;
    ComPtr<ID2D1Bitmap1> targetBmp;
    const auto bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (!log::check(sc->GetBuffer(0, IID_PPV_ARGS(&surface)), "Effects SwapChain GetBuffer") ||
        !log::check(dc_->CreateBitmapFromDxgiSurface(surface.Get(), &bp, &targetBmp), "Effects CreateBitmapFromDxgiSurface")) {
        if (waitable) CloseHandle(waitable);
        DestroyWindow(hwnd);
        return false;
    }

    ComPtr<IDCompositionTarget> target;
    ComPtr<IDCompositionVisual2> visual;
    if (!log::check(compDevice_->CreateTargetForHwnd(hwnd, TRUE, &target), "Effects CreateTargetForHwnd") ||
        !log::check(compDevice_->CreateVisual(&visual), "Effects CreateVisual") ||
        !log::check(visual->SetContent(sc.Get()), "Effects Visual SetContent") ||
        !log::check(target->SetRoot(visual.Get()), "Effects Target SetRoot")) {
        if (waitable) CloseHandle(waitable);
        DestroyWindow(hwnd);
        return false;
    }

    out.deviceName = mon.deviceName;
    out.bounds = mon.bounds;
    out.dpiScale = mon.dpiScale;
    out.monitorIndex = monIdx;
    out.hwnd = hwnd;
    out.swapChain = std::move(sc);
    out.waitable = waitable;
    out.targetBitmap = std::move(targetBmp);
    out.compTarget = std::move(target);
    out.visual = std::move(visual);
    return true;
}

bool EffectsRenderer::syncMonitors(const std::vector<MonitorGeom>& monitors) {
    if (!ready_) return false;
    // Check if current targets already match enabled monitor rects exactly.
    std::vector<int> wantIdx;
    for (int i = 0; i < int(monitors.size()); ++i)
        if (monitors[i].enabled && !monitors[i].bounds.empty()) wantIdx.push_back(i);

    bool same = wantIdx.size() == targets_.size();
    for (std::size_t i = 0; same && i < wantIdx.size(); ++i) {
        const auto& m = monitors[wantIdx[i]];
        same = (targets_[i].deviceName == m.deviceName && targets_[i].bounds == m.bounds &&
                targets_[i].dpiScale == m.dpiScale && targets_[i].monitorIndex == wantIdx[i]);
    }
    if (same) return true;

    destroyTargets();
    for (int idx : wantIdx) {
        MonitorTarget t;
        if (createMonitorTarget(monitors[idx], idx, t)) targets_.push_back(std::move(t));
    }
    compDevice_->Commit();
    if (visible_) setVisible(true);
    setFrameRateCap(fpsCap_);
    return !targets_.empty() || wantIdx.empty();
}

void EffectsRenderer::setFrameRateCap(int fps) {
    fpsCap_ = std::max(1, fps);
    // Until a monitor's rate is measured (~0.5 s), and on one with no whole number of refreshes per frame, frames
    // are presented at once (sync interval 0) at the loop's rate, as before. The fastest paced monitors lead the loop.
    double leadRate = 0;
    for (auto& t : targets_) {
        t.syncInterval = t.waitable ? UINT(pacedSyncInterval(t.measuredHz, fpsCap_)) : 0;
        if (t.syncInterval) leadRate = std::max(leadRate, t.measuredHz / t.syncInterval);
    }
    for (auto& t : targets_) t.leads = t.syncInterval && t.measuredHz / t.syncInterval > leadRate * 0.98;
    pacesItself_ = leadRate > 0;
}

void EffectsRenderer::setVisible(bool visible) {
    visible_ = visible;
    for (const auto& t : targets_) {
        if (!t.hwnd) continue;
        if (visible) {
            SetWindowPos(t.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else {
            ShowWindow(t.hwnd, SW_HIDE);
        }
    }
}

void EffectsRenderer::clearAndPresentBlank() {
    if (!ready_) return;
    for (auto& t : targets_) {
        if (!t.swapChain || !t.targetBitmap) continue;
        dc_->SetTarget(t.targetBitmap.Get());
        dc_->BeginDraw();
        dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc_->EndDraw();
        dc_->SetTarget(nullptr);
        t.swapChain->Present(0, 0);
    }
    compDevice_->Commit();
}

bool EffectsRenderer::renderFrame(const RenderPacket& pkt, const CollisionScene& collision) {
    if (!ready_) return false;
    if (simulatedLoss_) {
        simulatedLoss_ = false;
        return false;
    }
    double wait = 0, draw = 0, present = 0, commit = 0, t0 = qpcMs();
    const auto lap = [&](double& into) { const double t = qpcMs(); into += t - t0; t0 = t; };
    for (auto& t : targets_) {
        if (!t.swapChain || !t.targetBitmap) continue;
        // Honor SetMaximumFrameLatency(1) waitable object so DWM composition stays tear-free and jitter-free.
        // When pacing itself the leading monitors' wait is the frame clock (the timeout is for displays that are off);
        // a slower monitor that has not taken its last frame yet keeps it, rather than slowing the others down.
        if (t.waitable && pacesItself_ && !t.leads) {
            if (WaitForSingleObjectEx(t.waitable, 0, FALSE) == WAIT_TIMEOUT) continue;
        } else if (t.waitable) {
            WaitForSingleObjectEx(t.waitable, pacesItself_ ? 100 : 16, FALSE);
        }
        lap(wait);
        samplePacing(t);
        dc_->SetTarget(t.targetBitmap.Get());
        dc_->SetDpi(96.f, 96.f);
        dc_->BeginDraw();
        dc_->Clear(D2D1::ColorF(0, 0, 0, 0));

        drawPacketToContext(dc_.Get(), d2dFactory_.Get(), dwrite_.Get(), assets_, pkt, collision,
                            t.bounds, t.monitorIndex, t.dpiScale, 1.0f);

        const HRESULT endHr = dc_->EndDraw();
        dc_->SetTarget(nullptr);
        lap(draw);
        if (endHr == D2DERR_RECREATE_TARGET) return false;

        const HRESULT presHr = t.swapChain->Present(t.syncInterval, 0);
        lap(present);
        if (presHr == DXGI_ERROR_DEVICE_REMOVED || presHr == DXGI_ERROR_DEVICE_RESET) return false;
        samplePacing(t);
    }
    if (FAILED(compDevice_->Commit())) return false;
    lap(commit);
    lastWaitMs_ = wait;
    maxWaitMs_ = std::max(maxWaitMs_, wait);
    maxDrawMs_ = std::max(maxDrawMs_, draw);
    maxPresentMs_ = std::max(maxPresentMs_, present);
    maxCommitMs_ = std::max(maxCommitMs_, commit);
    if (FAILED(d3d_->GetDeviceRemovedReason())) return false;
    return true;
}

void EffectsRenderer::samplePacing(MonitorTarget& t) {
    DXGI_FRAME_STATISTICS st{};
    if (FAILED(t.swapChain->GetFrameStatistics(&st)) || !st.SyncQPCTime.QuadPart) return;
    // The refresh period that Present's sync interval counts in, measured: a laptop panel reported 120 Hz to
    // EnumDisplaySettings while DWM counted its refreshes at 240 Hz. Re-measured every ~120 refreshes.
    if (!t.rateQpc || st.SyncRefreshCount < t.rateRefresh) {
        t.rateQpc = st.SyncQPCTime.QuadPart;
        t.rateRefresh = st.SyncRefreshCount;
    } else if (st.SyncRefreshCount - t.rateRefresh >= 120) {
        LARGE_INTEGER f{};
        QueryPerformanceFrequency(&f);
        const double hz = double(st.SyncRefreshCount - t.rateRefresh) * double(f.QuadPart) / double(st.SyncQPCTime.QuadPart - t.rateQpc);
        t.rateQpc = st.SyncQPCTime.QuadPart;
        t.rateRefresh = st.SyncRefreshCount;
        if (std::abs(hz - t.measuredHz) > 1.0) {
            t.measuredHz = hz;
            setFrameRateCap(fpsCap_);
        }
    }
    // --bench-chrome. Sampled twice per frame: once is not enough when the loop runs in step with the display, as every
    // sample can then fall right on the moment the statistics change, and only frames one present apart are counted.
    if (frame_pacer::measuring() && st.PresentCount != t.statPresent) {
        if (t.statPresent && st.PresentCount - t.statPresent == 1)
            ++t.perFrame[std::min<UINT>(st.PresentRefreshCount - t.statRefresh, 6)];
        t.statPresent = st.PresentCount;
        t.statRefresh = st.PresentRefreshCount;
    }
}

std::string EffectsRenderer::takePacing() {
    std::string out;
    char buf[128];
    for (auto& t : targets_) {
        const unsigned* f = t.perFrame;
        snprintf(buf, sizeof buf, "%sm%d@%.1fHz/%u%s 1:%u 2:%u 3:%u 4:%u 5:%u 6+:%u", out.empty() ? "" : " | ", t.monitorIndex, t.measuredHz, t.syncInterval, t.leads ? "L" : "", f[1], f[2], f[3], f[4], f[5], f[6]);
        out += buf;
        std::fill(std::begin(t.perFrame), std::end(t.perFrame), 0u);
    }
    snprintf(buf, sizeof buf, "; longest wait %.2f draw %.2f present %.2f commit %.2f ms", maxWaitMs_, maxDrawMs_, maxPresentMs_, maxCommitMs_);
    out += buf;
    maxWaitMs_ = maxDrawMs_ = maxPresentMs_ = maxCommitMs_ = 0;
    return out;
}

std::vector<HWND> EffectsRenderer::overlayHandles() const {
    std::vector<HWND> out;
    out.reserve(targets_.size());
    for (const auto& t : targets_) if (t.hwnd) out.push_back(t.hwnd);
    return out;
}

HANDLE EffectsRenderer::primaryFrameLatencyHandle() const {
    return targets_.empty() ? nullptr : targets_.front().waitable;
}

void EffectsRenderer::trim() {
    ComPtr<IDXGIDevice3> dxgi3;
    if (d3d_ && SUCCEEDED(d3d_.As(&dxgi3))) dxgi3->Trim();
}

}  // namespace mc::effects
