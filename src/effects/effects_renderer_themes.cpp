// Drawing for the Event Theme building blocks E46-E57. Same rules as effects_renderer.cpp: physical pixels, one
// batch of sprites where possible, nothing that flashes (the glitch is opt-in, a few thin slices, never the screen).
#include "effects/effects_renderer_themes.h"

#include <d2d1_1helper.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace mc::effects {

using Microsoft::WRL::ComPtr;

namespace {

constexpr float kPi = 3.14159265358979323846f;

D2D1_COLOR_F rgba(std::uint32_t hex, float a) {
    return D2D1::ColorF(float((hex >> 16) & 0xFF) / 255.f, float((hex >> 8) & 0xFF) / 255.f, float(hex & 0xFF) / 255.f,
                        std::clamp(a, 0.f, 1.f));
}

std::uint32_t mixRgb(std::uint32_t a, std::uint32_t b, float t) {
    auto ch = [&](int s) {
        const float x = float((a >> s) & 0xFF), y = float((b >> s) & 0xFF);
        return std::uint32_t(std::clamp(x + (y - x) * t, 0.f, 255.f)) << s;
    };
    return ch(16) | ch(8) | ch(0);
}

float hash01(std::uint32_t i) {
    i ^= i >> 16; i *= 0x7FEB352Du; i ^= i >> 15; i *= 0x846CA68Bu; i ^= i >> 16;
    return float(i & 0xFFFFFF) / float(0x1000000);
}

std::uint8_t variantOf(SpriteKind k, std::uint32_t v) { return std::uint8_t(v % std::uint32_t(std::max(1, spriteVariantCount(k)))); }

ID2D1Bitmap1* orb(EffectAssets& a) { return a.spriteFor(SpriteKind::FireworkSpark, 0); }

ComPtr<ID2D1Brush> radial(ID2D1DeviceContext* dc, D2D1_POINT_2F c, float rx, float ry, const D2D1_GRADIENT_STOP* s, UINT n) {
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1RadialGradientBrush> br;
    if (FAILED(dc->CreateGradientStopCollection(s, n, &coll)) ||
        FAILED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(c, {}, rx, ry), coll.Get(), &br)))
        return nullptr;
    return br;
}

ComPtr<ID2D1Brush> linear(ID2D1DeviceContext* dc, D2D1_POINT_2F a, D2D1_POINT_2F b, const D2D1_GRADIENT_STOP* s, UINT n) {
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1LinearGradientBrush> br;
    if (FAILED(dc->CreateGradientStopCollection(s, n, &coll)) ||
        FAILED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), coll.Get(), &br)))
        return nullptr;
    return br;
}

ComPtr<ID2D1Factory> factoryOf(ID2D1DeviceContext* dc) {
    ComPtr<ID2D1Factory> f;
    dc->GetFactory(&f);
    return f;
}

// A sine polyline across [x0, x1] as a path (waves and the water surface).
ComPtr<ID2D1PathGeometry> wavePath(ID2D1Factory* f, float x0, float x1, float y, float amp1, float k1, float ph1,
                                   float amp2, float k2, float ph2, float closeToY = NAN) {
    ComPtr<ID2D1PathGeometry> g;
    ComPtr<ID2D1GeometrySink> s;
    if (!f || FAILED(f->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return nullptr;
    const int n = 48;
    auto at = [&](int i) {
        const float x = x0 + (x1 - x0) * float(i) / float(n);
        return D2D1::Point2F(x, y + amp1 * std::sin(x * k1 + ph1) + amp2 * std::sin(x * k2 + ph2));
    };
    const bool closed = !std::isnan(closeToY);
    s->BeginFigure(at(0), closed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
    for (int i = 1; i <= n; ++i) s->AddLine(at(i));
    if (closed) {
        s->AddLine(D2D1::Point2F(x1, closeToY));
        s->AddLine(D2D1::Point2F(x0, closeToY));
    }
    s->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    if (FAILED(s->Close())) return nullptr;
    return g;
}

// ---- E55 banner text: layouts are cached until the text changes (one label can cost milliseconds, ADR-012) ----
struct TextSlot {
    IDWriteFactory* factory = nullptr;
    std::wstring text;
    float size = 0.f;
    ComPtr<IDWriteTextLayout> layout;
};

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(std::size_t(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

IDWriteTextLayout* layoutFor(TextSlot& slot, IDWriteFactory* f, const std::wstring& text, float size, DWRITE_FONT_WEIGHT weight,
                             bool tabular) {
    if (slot.layout && slot.factory == f && slot.text == text && slot.size == size) return slot.layout.Get();
    slot = {};
    ComPtr<IDWriteTextFormat> fmt;
    if (FAILED(f->CreateTextFormat(L"Segoe UI Variable Display", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                   DWRITE_FONT_STRETCH_NORMAL, size, L"", &fmt)))
        return nullptr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (FAILED(f->CreateTextLayout(text.data(), UINT32(text.size()), fmt.Get(), 4000.f, size * 2.f, &slot.layout))) return nullptr;
    if (tabular) {  // digits that do not jump around while they count down
        ComPtr<IDWriteTypography> typo;
        if (SUCCEEDED(f->CreateTypography(&typo))) {
            typo->AddFontFeature({DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1});
            slot.layout->SetTypography(typo.Get(), {0, UINT32(text.size())});
        }
    }
    slot.factory = f;
    slot.text = text;
    slot.size = size;
    return slot.layout.Get();
}

std::wstring countdownText(long long s) {
    wchar_t buf[64];
    if (s >= 86400)
        std::swprintf(buf, 64, L"%lld ng\x00E0y  %02lld:%02lld:%02lld", s / 86400, (s / 3600) % 24, (s / 60) % 60, s % 60);
    else if (s >= 60)
        std::swprintf(buf, 64, L"%02lld:%02lld:%02lld", s / 3600, (s / 60) % 60, s % 60);
    else
        std::swprintf(buf, 64, L"%lld", std::max(0LL, s));
    return buf;
}

}  // namespace

// ---------- E53 backdrops ----------

void drawThemeBackdrops(ID2D1DeviceContext* dc, SpriteRun& sprites, EffectAssets& assets, const AmbientOverlayState& amb,
                        const Rect& mon, float d, double t) {
    const float W = float(mon.w), H = float(mon.h), ox = float(mon.x), oy = float(mon.y);
    const float m = std::min(W, H);
    const float tf = float(t);
    auto op = [&](BackdropStyle s) { return float(amb.backdrop[int(s)]); };

    if (const float a = op(BackdropStyle::GoldenHour); a > 0.01f) {
        sprites.flush();
        const D2D1_GRADIENT_STOP s[] = {{0.f, rgba(0xFB923C, 0.30f * a)}, {0.45f, rgba(0xFBBF24, 0.12f * a)}, {1.f, rgba(0xFDE68A, 0.f)}};
        if (auto br = radial(dc, D2D1::Point2F(ox + W * 0.08f, oy + H * 0.98f), W * 0.85f, H * 0.95f, s, 3))
            dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), br.Get());
    }
    if (const float a = op(BackdropStyle::MilkyWay); a > 0.01f) {
        // A diagonal band: a few soft clouds of colour and a field of small stars that twinkle slowly.
        const float ax = ox + W * 0.04f, ay = oy + H * 0.92f, bx = ox + W * 0.96f, by = oy + H * 0.06f;
        const float len = std::hypot(bx - ax, by - ay), nx = -(by - ay) / len, ny = (bx - ax) / len;
        for (int i = 0; i < 9; ++i) {
            const float s = (float(i) + 0.5f) / 9.f;
            sprites.draw(orb(assets), ax + (bx - ax) * s, ay + (by - ay) * s, m * (0.30f + 0.12f * hash01(i * 7u)), 0.f,
                         0.07f * a, 1.f, 1.f, 1.f, i % 2 ? 0x8B5CF6 : 0x60A5FA);
        }
        for (std::uint32_t i = 0; i < 260; ++i) {
            const float s = hash01(i * 3u + 11u);
            const float off = (hash01(i * 3u + 12u) + hash01(i * 3u + 13u) - 1.f) * m * 0.11f;
            const float x = ax + (bx - ax) * s + nx * off, y = ay + (by - ay) * s + ny * off;
            const float tw = 0.55f + 0.45f * std::sin(tf * (0.6f + 1.4f * hash01(i + 99u)) + float(i));
            const float size = (2.f + 5.f * hash01(i + 400u) * hash01(i + 401u)) * d * 2.4f;
            const std::uint32_t c = hash01(i + 77u) < 0.7f ? 0xFFFFFF : (hash01(i + 78u) < 0.5f ? 0xBFDBFE : 0xFBCFE8);
            sprites.draw(orb(assets), x, y, size, 0.f, a * tw * 0.85f, 1.f, 1.f, 1.f, c);
        }
    }
    if (const float a = op(BackdropStyle::AncientClouds); a > 0.01f) {
        for (int k = 0; k < 4; ++k) {
            const float size = (200.f + 70.f * float(k % 3)) * d;
            const float speed = (6.f + 3.f * float(k)) * d;
            const float span = W + size * 2.f;
            const float x = ox - size + std::fmod(tf * speed + float(k) * W * 0.37f, span);
            const float y = oy + H * (0.07f + 0.08f * float(k));
            sprites.draw(assets.spriteFor(SpriteKind::AncientCloud, 0), x, y, size, 0.f, 0.55f * a, k % 2 ? -1.f : 1.f);
        }
    }
    if (const float a = op(BackdropStyle::BronzeDrum); a > 0.01f) {
        const float size = m * 0.62f;
        sprites.draw(assets.spriteFor(SpriteKind::BronzeDrum, 0), ox + W * 0.90f, oy + H * 0.86f, size, tf * 0.03f, 0.22f * a);
    }
    if (const float a = op(BackdropStyle::Halo); a > 0.01f) {
        sprites.draw(orb(assets), ox + W * 0.5f, oy, H * 0.9f, 0.f, 0.22f * a, 1.f, 1.f, 1.f, 0xFDE68A);
        sprites.draw(assets.spriteFor(SpriteKind::Halo, 0), ox + W * 0.5f, oy + H * 0.02f, H * 0.62f, tf * 0.05f, 0.40f * a);
    }
    if (const float a = op(BackdropStyle::SolarSystem); a > 0.01f) {
        const float cx = ox + W * 0.78f, cy = oy + H * 0.26f, tilt = -0.22f, flat = 0.36f;
        sprites.flush();
        ComPtr<ID2D1SolidColorBrush> ring;
        dc->CreateSolidColorBrush(rgba(0xE2E8F0, 0.16f * a), &ring);
        D2D1_MATRIX_3X2_F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(D2D1::Matrix3x2F::Scale(1.f, flat) * D2D1::Matrix3x2F::Rotation(tilt * 180.f / kPi) *
                         D2D1::Matrix3x2F::Translation(cx, cy) * prev);
        for (int k = 0; k < 8 && ring; ++k) {
            const float r = (46.f + 30.f * float(k)) * d;
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(0.f, 0.f), r, r), ring.Get(), 1.f * d / flat * 0.6f);
        }
        dc->SetTransform(prev);
        sprites.draw(orb(assets), cx, cy, 120.f * d, 0.f, 0.75f * a, 1.f, 1.f, 1.f, 0xFDBA74);
        sprites.draw(orb(assets), cx, cy, 44.f * d, 0.f, a, 1.f, 1.f, 1.f, 0xFFF7D6);
        const float sizes[8] = {10, 13, 14, 12, 26, 24, 18, 18};
        const float ct = std::cos(tilt), st = std::sin(tilt);
        for (int k = 0; k < 8; ++k) {
            const float r = (46.f + 30.f * float(k)) * d;
            const float th = tf * 0.9f / std::pow(1.f + float(k), 1.5f) + float(k) * 1.7f;
            const float lx = r * std::cos(th), ly = r * flat * std::sin(th);
            sprites.draw(assets.spriteFor(SpriteKind::Planet, std::uint8_t(k)), cx + lx * ct - ly * st, cy + lx * st + ly * ct,
                         sizes[k] * d, 0.f, a);
        }
    }
    if (const float a = op(BackdropStyle::BlackHole); a > 0.01f) {
        // Same centre as the simulation's pull (0.70 W, 0.30 H).
        const float cx = ox + W * 0.70f, cy = oy + H * 0.30f, rc = m * 0.045f;
        sprites.flush();
        D2D1_MATRIX_3X2_F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(D2D1::Matrix3x2F::Scale(1.f, 0.30f) * D2D1::Matrix3x2F::Rotation(-18.f) *
                         D2D1::Matrix3x2F::Translation(cx, cy) * prev);
        const D2D1_GRADIENT_STOP disk[] = {{0.f, rgba(0x000000, 0.f)}, {0.22f, rgba(0xFFF7ED, 0.f)}, {0.27f, rgba(0xFFEDD5, 0.95f * a)},
                                           {0.42f, rgba(0xFB923C, 0.70f * a)}, {0.70f, rgba(0x9333EA, 0.28f * a)}, {1.f, rgba(0x4C1D95, 0.f)}};
        if (auto br = radial(dc, D2D1::Point2F(0.f, 0.f), rc * 5.f, rc * 5.f, disk, 6))
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(0.f, 0.f), rc * 5.f, rc * 5.f), br.Get());
        dc->SetTransform(prev);
        // The lensed far side of the disk, bent over the top, and the photon ring.
        const D2D1_GRADIENT_STOP lens[] = {{0.f, rgba(0x000000, 0.f)}, {0.62f, rgba(0x000000, 0.f)}, {0.72f, rgba(0xFED7AA, 0.85f * a)},
                                           {0.86f, rgba(0xF97316, 0.30f * a)}, {1.f, rgba(0xF97316, 0.f)}};
        if (auto br = radial(dc, D2D1::Point2F(cx, cy), rc * 1.6f, rc * 1.6f, lens, 5))
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rc * 1.6f, rc * 1.6f), br.Get());
        ComPtr<ID2D1SolidColorBrush> core;
        dc->CreateSolidColorBrush(rgba(0x030305, 0.96f * a), &core);
        if (core) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rc, rc), core.Get());
        // Hot clumps orbiting in the disk.
        const float c = std::cos(-18.f * kPi / 180.f), s = std::sin(-18.f * kPi / 180.f);
        for (int k = 0; k < 10; ++k) {
            const float r = rc * (1.7f + 2.6f * hash01(k + 5u));
            const float th = tf * (2.2f / (r / rc)) + float(k) * 0.63f;
            const float lx = r * std::cos(th), ly = r * 0.30f * std::sin(th);
            sprites.draw(orb(assets), cx + lx * c - ly * s, cy + lx * s + ly * c, rc * 0.5f, 0.f, 0.6f * a, 1.f, 1.f, 1.f, 0xFED7AA);
        }
    }
    auto moon = [&](std::uint8_t variant, std::uint32_t glow, float glowA, float a) {
        const float cx = ox + W * 0.84f, cy = oy + H * 0.17f, size = 120.f * d;
        sprites.draw(orb(assets), cx, cy, size * 4.2f, 0.f, glowA * a, 1.f, 1.f, 1.f, glow);
        sprites.draw(assets.spriteFor(SpriteKind::Moon, variant), cx, cy, size, 0.f, a);
    };
    if (const float a = op(BackdropStyle::FullMoon); a > 0.01f) moon(0, 0xFFF4D6, 0.34f, a);
    if (const float a = op(BackdropStyle::BloodMoon); a > 0.01f) moon(1, 0xDC2626, 0.28f, a);
    if (const float a = op(BackdropStyle::SolarEclipse); a > 0.01f) {
        const float cx = ox + W * 0.80f, cy = oy + H * 0.20f, r = 48.f * d;
        const float breathe = 0.92f + 0.08f * std::sin(tf * 0.5f);
        sprites.draw(orb(assets), cx, cy, r * 7.5f * breathe, 0.f, 0.40f * a, 1.f, 1.f, 1.f, 0xFFF3C4);
        sprites.draw(assets.spriteFor(SpriteKind::Moon, 2), cx, cy, r * 3.0f, tf * 0.01f, a);
        sprites.flush();
        ComPtr<ID2D1SolidColorBrush> disc, rim;
        dc->CreateSolidColorBrush(rgba(0x07070C, 0.97f * a), &disc);
        dc->CreateSolidColorBrush(rgba(0xFFFFFF, 0.75f * a), &rim);
        if (disc) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), disc.Get());
        if (rim) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), rim.Get(), 1.4f * d);
        // The "diamond ring": one bright bead on the rim.
        sprites.draw(orb(assets), cx + r * std::cos(-0.7f), cy + r * std::sin(-0.7f), 26.f * d, 0.f,
                     a * (0.75f + 0.25f * std::sin(tf * 1.3f)), 1.f, 1.f, 1.f, 0xFFFFFF);
    }
    sprites.flush();
}

// ---------- Water strip ----------

void drawThemeWater(ID2D1DeviceContext* dc, const AmbientOverlayState& amb, const Rect& wa, float d, double t) {
    const float a = float(amb.themeWater);
    if (a < 0.01f || wa.empty()) return;
    const float x0 = float(wa.x), x1 = float(wa.right()), bottom = float(wa.bottom());
    const float line = bottom - 13.f * d;  // the simulation's water line
    auto f = factoryOf(dc);
    const float tf = float(t);
    auto surf = wavePath(f.Get(), x0, x1, line - 5.f * d, 1.6f * d, 0.021f / d, tf * 1.4f, 0.9f * d, 0.047f / d, -tf * 0.9f, bottom);
    const D2D1_GRADIENT_STOP s[] = {{0.f, rgba(0x7DD3FC, 0.50f * a)}, {0.35f, rgba(0x0EA5E9, 0.55f * a)}, {1.f, rgba(0x0C4A6E, 0.72f * a)}};
    auto br = linear(dc, D2D1::Point2F(0.f, line - 8.f * d), D2D1::Point2F(0.f, bottom), s, 3);
    if (surf && br) dc->FillGeometry(surf.Get(), br.Get());
    auto crest = wavePath(f.Get(), x0, x1, line - 5.f * d, 1.6f * d, 0.021f / d, tf * 1.4f, 0.9f * d, 0.047f / d, -tf * 0.9f);
    ComPtr<ID2D1SolidColorBrush> hi;
    dc->CreateSolidColorBrush(rgba(0xFFFFFF, 0.55f * a), &hi);
    if (crest && hi) dc->DrawGeometry(crest.Get(), hi.Get(), 1.2f * d);
}

// ---------- Entities ----------

bool drawThemeEntity(ID2D1DeviceContext* dc, SpriteRun& sprites, EffectAssets& assets, const DesktopEntity& e, double t) {
    (void)dc;
    if (int(e.kind) < int(EntityKind::Flyer)) return false;
    const float S = e.dpiScale * float(e.scale);
    const float x = float(e.x), y = float(e.y), tf = float(t), ph = float(e.seed & 1023u) * 0.013f;
    const float facing = float(e.facing);

    if (e.kind == EntityKind::Flyer) {
        struct F { SpriteKind k; float size; float flapHz; float flapDepth; };
        static constexpr F table[] = {
            {SpriteKind::Dove, 44, 3.2f, 0.30f},       {SpriteKind::PaperPlane, 36, 0, 0},     {SpriteKind::Bat, 34, 6.5f, 0.38f},
            {SpriteKind::Ghost, 46, 0, 0},             {SpriteKind::LacBird, 64, 1.8f, 0.22f}, {SpriteKind::ReindeerSleigh, 120, 0, 0},
            {SpriteKind::GoldenCarp, 58, 0, 0},        {SpriteKind::Jellyfish, 54, 0, 0},      {SpriteKind::SkyWhale, 270, 0, 0}};
        const F& f = table[std::min<int>(e.style, int(std::size(table)) - 1)];
        float angle = std::clamp(float(std::atan2(e.vy, std::abs(e.vx) + 1.0)), -0.5f, 0.5f) * facing * 0.7f;
        float flatY = 1.f;
        if (f.flapHz > 0.f) flatY = 1.f - f.flapDepth * (0.5f + 0.5f * std::sin(float(e.animPhase) * 2.f * kPi * f.flapHz + ph));
        switch (FlyerStyle(e.style)) {
        case FlyerStyle::GoldenCarp: angle += std::sin(float(e.animPhase) * 2.f * kPi * 1.2f + ph) * 0.10f; break;
        case FlyerStyle::Jellyfish: angle = 0.f; flatY = 0.86f + 0.14f * std::sin(float(e.animPhase) * 2.f * kPi * 0.8f + ph); break;
        case FlyerStyle::SkyWhale: angle = std::sin(tf * 0.35f + ph) * 0.04f; break;
        case FlyerStyle::Ghost: angle = std::sin(tf * 1.1f + ph) * 0.09f; break;
        case FlyerStyle::ReindeerSleigh: angle *= 0.5f; break;
        default: break;
        }
        if (FlyerStyle(e.style) == FlyerStyle::Jellyfish)  // a faint glow inside the bell
            sprites.draw(orb(assets), x, y, f.size * S * 1.6f, 0.f, 0.25f * float(e.opacity), 1.f, 1.f, 1.f, 0xC4B5FD);
        sprites.draw(assets.spriteFor(f.k, variantOf(f.k, e.seed)), x, y, f.size * S, angle, float(e.opacity), facing, flatY);
        return true;
    }

    const float appear = float(std::max(0.0, e.appear));
    if (appear < 0.01f) return true;
    const float tilt = float(e.tilt);
    auto standing = [&](SpriteKind k, float size, float lift, float flatY, std::uint8_t variant) {
        // Pivot at the foot (painted at 0.92 of the sprite): it tips over its base when the window is shoved.
        const float h = size * appear;
        const float up = h * 0.42f * flatY + lift;
        const float cx = x + std::sin(tilt) * up, cy = y - std::cos(tilt) * up;
        sprites.draw(assets.spriteFor(k, variant), cx, cy, h, tilt, float(e.opacity), facing, flatY);
        return std::pair<float, float>{cx, cy};
    };
    auto hanging = [&](SpriteKind k, float size, std::uint8_t variant) {
        // Pivot at the top: it swings below the window's top edge like a pendulum.
        const float h = size * appear;
        sprites.draw(assets.spriteFor(k, variant), x - std::sin(tilt) * h * 0.5f, y + std::cos(tilt) * h * 0.5f, h, tilt,
                     float(e.opacity), facing);
    };
    // A warm flicker over a painted flame, at (lx, ly) of the sprite's size from its centre, turned with it.
    auto flame = [&](std::pair<float, float> c, float size, float lx, float ly) {
        const float h = size * appear;
        const float fx = lx * facing * h, fy = ly * h;
        const float px = c.first + fx * std::cos(tilt) - fy * std::sin(tilt), py = c.second + fx * std::sin(tilt) + fy * std::cos(tilt);
        const float flick = 0.42f + 0.12f * std::sin(tf * 9.f + ph) + 0.08f * std::sin(tf * 13.7f + ph * 2.f);
        sprites.draw(orb(assets), px, py, h * 0.9f, 0.f, flick * float(e.opacity), 1.f, 1.f, 1.f, 0xFFB347);
    };

    if (e.kind == EntityKind::LedgeDecor) {
        switch (DecorStyle(std::min<int>(e.style, int(DecorStyle::Count) - 1))) {
        case DecorStyle::VietnamFlag: standing(SpriteKind::VietnamFlag, 40.f * S, 0.f, 1.f, 0); break;
        case DecorStyle::WishStrips: standing(SpriteKind::WishStrip, 40.f * S, 0.f, 1.f, variantOf(SpriteKind::WishStrip, e.id)); break;
        case DecorStyle::DiyaLamp: flame(standing(SpriteKind::DiyaLamp, 34.f * S, 0.f, 1.f, 0), 34.f * S, 0.20f, -0.10f); break;
        case DecorStyle::Candle: flame(standing(SpriteKind::Candle, 32.f * S, 0.f, 1.f, 0), 32.f * S, 0.f, -0.24f); break;
        case DecorStyle::MarigoldGarland: hanging(SpriteKind::MarigoldGarland, 58.f * S, 0); break;
        case DecorStyle::EasterEgg: standing(SpriteKind::EasterEgg, 24.f * S, 0.f, 1.f, variantOf(SpriteKind::EasterEgg, e.id)); break;
        case DecorStyle::Sprout: {
            const float grow = 0.96f + 0.04f * std::sin(tf * 1.2f + ph);  // breathing in the light
            standing(SpriteKind::Sprout, 26.f * S * grow, 0.f, 1.f, 0);
            break;
        }
        case DecorStyle::CrystalCluster: {
            auto c = standing(SpriteKind::CrystalCluster, 32.f * S, 0.f, 1.f, 0);
            sprites.draw(orb(assets), c.first, c.second, 46.f * S * appear, 0.f,
                         (0.22f + 0.10f * std::sin(tf * 1.7f + ph)) * float(e.opacity), 1.f, 1.f, 1.f, 0xA5F3FC);
            break;
        }
        case DecorStyle::Pumpkin:
        case DecorStyle::Count: flame(standing(SpriteKind::Pumpkin, 30.f * S, 0.f, 1.f, 0), 22.f * S, 0.f, 0.f); break;
        }
        return true;
    }

    // Walkers.
    const WalkerStyle ws = WalkerStyle(std::min<int>(e.style, int(WalkerStyle::Count) - 1));
    if (ws == WalkerStyle::DragonBoat) {
        const float size = 130.f * S;
        sprites.draw(assets.spriteFor(SpriteKind::DragonBoat, 0), x + std::sin(tilt) * size * 0.16f, y - size * 0.16f, size, tilt,
                     float(e.opacity), facing);
        return true;
    }
    if (ws == WalkerStyle::Rabbit) {
        const float s = std::sin(float(e.animPhase) * 2.f * kPi * 1.6f);
        const bool walking = e.state == EntityState::Walk;
        const float lift = walking ? std::max(0.f, s) * 9.f * e.dpiScale : 0.f;
        // Squash a little on landing, stretch in the air; breathe when resting.
        const float flatY = walking ? (s < 0.f ? 1.f + 0.10f * s : 1.f + 0.05f * s) : 1.f + 0.02f * std::sin(tf * 2.f + ph);
        standing(SpriteKind::Rabbit, 30.f * S, lift, flatY, 0);
        return true;
    }
    const bool step = e.state == EntityState::Walk && (int(e.animPhase * 8.0) & 1);
    standing(SpriteKind::PixelCritter, 28.f * S, step ? 1.5f * e.dpiScale : 0.f, 1.f, variantOf(SpriteKind::PixelCritter, e.id));
    return true;
}

// ---------- Particles ----------

bool drawThemeParticle(SpriteRun& sprites, EffectAssets& assets, const Particle& p, float alpha, double t) {
    const float x = float(p.x), y = float(p.y), sz = float(p.sizePx);
    switch (p.role) {
    case RoleRocket:
        sprites.draw(orb(assets), x, y, sz * 3.2f, 0.f, float(p.opacity) * 0.9f, 1.f, 1.f, 1.f, p.colorRgb);
        return true;
    case RoleSpark: {
        const float life = float(std::clamp(1.0 - p.age / std::max(0.05, p.lifetime), 0.0, 1.0));
        float a = float(p.opacity) * std::pow(life, 1.3f);
        if (p.variant == std::uint8_t(FireworkStyle::Gold) && life < 0.5f)  // the willow crackles as it dies away
            a *= 0.65f + 0.35f * std::sin(float(t) * 18.f + float(p.phase) * 5.f);
        sprites.draw(orb(assets), x, y, sz * 3.0f, 0.f, a * 0.85f, 1.f, 1.f, 1.f, p.colorRgb);
        sprites.draw(orb(assets), x, y, sz * 1.1f, 0.f, a, 1.f, 1.f, 1.f, mixRgb(p.colorRgb, 0xFFFFFF, 0.6f));
        return true;
    }
    case RoleTwinkle: {
        const float k = float(std::sin(kPi * std::clamp(p.age / std::max(0.05, p.lifetime), 0.0, 1.0)));
        sprites.draw(orb(assets), x, y, sz * 3.0f, 0.f, float(p.opacity) * k, 1.f, 1.f, 1.f, p.colorRgb);
        return true;
    }
    case RoleQuantum: {
        const float pulse = 0.65f + 0.35f * std::sin(float(t) * 1.6f + float(p.phase));
        sprites.draw(orb(assets), x, y, sz * 2.6f, 0.f, alpha * pulse, 1.f, 1.f, 1.f, p.colorRgb);
        return true;
    }
    case RoleMusicMote:
        sprites.draw(orb(assets), x, y, sz * 2.6f, 0.f, alpha, 1.f, 1.f, 1.f, p.colorRgb);
        return true;
    default: break;
    }
    if (p.sprite == SpriteKind::SkyLantern || p.sprite == SpriteKind::WaterLantern) {
        const float flick = 0.30f + 0.06f * std::sin(float(t) * 7.f + float(p.phase)) + 0.04f * std::sin(float(t) * 11.3f + float(p.phase));
        sprites.draw(orb(assets), x, y + sz * 0.1f, sz * 2.6f, 0.f, alpha * flick, 1.f, 1.f, 1.f, 0xFFB347);
        sprites.draw(assets.spriteFor(p.sprite, variantOf(p.sprite, p.variant)), x, y, sz, float(p.angle), alpha);
        return true;
    }
    if (p.sprite == SpriteKind::GlowSpore || p.sprite == SpriteKind::CrystalHeart) {
        sprites.draw(orb(assets), x, y, sz * 2.4f, 0.f, alpha * 0.35f, 1.f, 1.f, 1.f,
                     p.sprite == SpriteKind::GlowSpore ? 0x86EFAC : 0xF9A8D4);
        sprites.draw(assets.spriteFor(p.sprite, 0), x, y, sz, float(p.angle), alpha);
        return true;
    }
    return false;
}

// ---------- Overlays and banner ----------

void drawThemeOverlays(ID2D1DeviceContext* dc, IDWriteFactory* dwrite, const RenderPacket& pkt, const Rect& mon,
                       int monitorIndex, float d, bool bannerHere) {
    const AmbientOverlayState& amb = pkt.ambient;
    const float W = float(mon.w), H = float(mon.h), ox = float(mon.x), oy = float(mon.y);
    const float tf = float(pkt.simTimeSec);
    ComPtr<ID2D1SolidColorBrush> solid;
    dc->CreateSolidColorBrush(rgba(0xFFFFFF, 0.f), &solid);
    if (!solid) return;

    // E56: thin lines between nearby points, fading with distance (at most 128 links).
    if (amb.quantum > 0.01) {
        struct P { float x, y; std::uint32_t c; };
        P pts[64];
        int n = 0;
        for (const auto& p : pkt.particles) {
            if (n >= 64) break;
            if (p.role != RoleQuantum || (monitorIndex >= 0 && p.monitorIndex != monitorIndex)) continue;
            pts[n++] = {float(p.x), float(p.y), p.colorRgb};
        }
        const float reach = 190.f * d;
        int links = 0;
        for (int i = 0; i < n && links < 128; ++i)
            for (int j = i + 1; j < n && links < 128; ++j) {
                const float dist = std::hypot(pts[i].x - pts[j].x, pts[i].y - pts[j].y);
                if (dist >= reach) continue;
                solid->SetColor(rgba(mixRgb(pts[i].c, pts[j].c, 0.5f), float(amb.quantum) * 0.55f * (1.f - dist / reach)));
                dc->DrawLine(D2D1::Point2F(pts[i].x, pts[i].y), D2D1::Point2F(pts[j].x, pts[j].y), solid.Get(), 1.f * d);
                ++links;
            }
    }

    // E57: a glow rising from the bottom edge with the music.
    if (amb.musicGlow > 0.01) {
        const float g = float(amb.musicGlow);
        const float h = H * (0.08f + 0.16f * g);
        const std::uint32_t c = mixRgb(0xA78BFA, 0xF472B6, 0.5f + 0.5f * std::sin(tf * 0.4f));
        const D2D1_GRADIENT_STOP s[] = {{0.f, rgba(c, 0.f)}, {1.f, rgba(c, 0.38f * g)}};
        if (auto br = linear(dc, D2D1::Point2F(0.f, oy + H - h), D2D1::Point2F(0.f, oy + H), s, 2))
            dc->FillRectangle(D2D1::RectF(ox, oy + H - h, ox + W, oy + H), br.Get());
    }

    // E54 atmospheres (each at most 15 % opacity; thin lines may go higher).
    const auto at = [&](AtmosphereStyle s) { return float(amb.atmosphere[int(s)]); };
    if (const float a = at(AtmosphereStyle::TintMist); a > 0.002f) {
        solid->SetColor(rgba(amb.atmosphereTint, a));
        dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + H), solid.Get());
    }
    if (const float a = at(AtmosphereStyle::OceanShimmer); a > 0.002f) {
        const D2D1_GRADIENT_STOP s[] = {{0.f, rgba(0x06B6D4, 0.f)}, {1.f, rgba(0x0891B2, a * 1.6f)}};
        if (auto br = linear(dc, D2D1::Point2F(0.f, oy + H * 0.55f), D2D1::Point2F(0.f, oy + H), s, 2))
            dc->FillRectangle(D2D1::RectF(ox, oy + H * 0.55f, ox + W, oy + H), br.Get());
        for (int k = 0; k < 5; ++k) {  // slow caustic light bands
            const float cx = ox + W * (0.1f + 0.2f * float(k)) + std::sin(tf * 0.3f + float(k)) * 60.f * d;
            const D2D1_GRADIENT_STOP l[] = {{0.f, rgba(0xCFFAFE, a * 1.2f)}, {1.f, rgba(0xCFFAFE, 0.f)}};
            if (auto br = radial(dc, D2D1::Point2F(cx, oy + H * 0.85f), 160.f * d, 26.f * d, l, 2))
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, oy + H * 0.85f), 160.f * d, 26.f * d), br.Get());
        }
    }
    if (const float a = at(AtmosphereStyle::DataWaves); a > 0.002f) {
        auto f = factoryOf(dc);
        for (int k = 0; k < 3; ++k) {
            auto g = wavePath(f.Get(), ox, ox + W, oy + H * (0.70f + 0.07f * float(k)), 18.f * d, 0.006f / d, tf * (0.6f + 0.2f * float(k)),
                              6.f * d, 0.017f / d, -tf * 0.8f + float(k));
            solid->SetColor(rgba(k == 1 ? 0xA78BFA : 0x22D3EE, std::min(0.5f, a * 3.f)));
            if (g) dc->DrawGeometry(g.Get(), solid.Get(), 1.4f * d);
        }
    }
    if (const float a = at(AtmosphereStyle::Scanlines); a > 0.002f) {
        const D2D1_ANTIALIAS_MODE aa = dc->GetAntialiasMode();
        dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
        solid->SetColor(rgba(0x000000, a * 1.4f));
        const float step = std::max(2.f, std::round(3.f * d));
        const float drift = std::fmod(tf * 8.f * d, step);
        for (float y = oy + drift; y < oy + H; y += step) dc->FillRectangle(D2D1::RectF(ox, y, ox + W, y + 1.f), solid.Get());
        dc->SetAntialiasMode(aa);
    }
    if (const float a = at(AtmosphereStyle::NeonEdges); a > 0.002f) {
        const std::uint32_t c = mixRgb(0x22D3EE, 0xF472B6, 0.5f + 0.5f * std::sin(tf * 0.5f));
        const float e = 28.f * d, k = std::min(0.45f, a * 3.f);
        const D2D1_GRADIENT_STOP s[] = {{0.f, rgba(c, k)}, {1.f, rgba(c, 0.f)}};
        if (auto br = linear(dc, D2D1::Point2F(0.f, oy), D2D1::Point2F(0.f, oy + e), s, 2)) dc->FillRectangle(D2D1::RectF(ox, oy, ox + W, oy + e), br.Get());
        if (auto br = linear(dc, D2D1::Point2F(0.f, oy + H), D2D1::Point2F(0.f, oy + H - e), s, 2)) dc->FillRectangle(D2D1::RectF(ox, oy + H - e, ox + W, oy + H), br.Get());
        if (auto br = linear(dc, D2D1::Point2F(ox, 0.f), D2D1::Point2F(ox + e, 0.f), s, 2)) dc->FillRectangle(D2D1::RectF(ox, oy, ox + e, oy + H), br.Get());
        if (auto br = linear(dc, D2D1::Point2F(ox + W, 0.f), D2D1::Point2F(ox + W - e, 0.f), s, 2)) dc->FillRectangle(D2D1::RectF(ox + W - e, oy, ox + W, oy + H), br.Get());
    }
    if (const float a = at(AtmosphereStyle::PrideRibbon); a > 0.002f) {
        static constexpr std::uint32_t bands[6] = {0xE40303, 0xFF8C00, 0xFFED00, 0x008026, 0x24408E, 0x732982};
        const float bh = 2.5f * d, k = std::min(0.75f, a * 5.f);
        for (int i = 0; i < 6; ++i) {
            solid->SetColor(rgba(bands[i], k));
            dc->FillRectangle(D2D1::RectF(ox, oy + bh * float(i), ox + W, oy + bh * float(i + 1)), solid.Get());
        }
    }
    if (amb.glitch > 0.01) {  // opt-in: three thin offset slices for a moment, never the whole screen
        for (int k = 0; k < 3; ++k) {
            const float r = hash01(std::uint32_t(amb.glitchSeed * 1e6) + std::uint32_t(k) * 31u);
            const float y = oy + H * r, h = (4.f + 14.f * hash01(std::uint32_t(k) + 7u + std::uint32_t(amb.glitchSeed * 1e5))) * d;
            const float off = (r - 0.5f) * 24.f * d;
            solid->SetColor(rgba(0x22D3EE, float(amb.glitch) * 0.20f));
            dc->FillRectangle(D2D1::RectF(ox + off, y, ox + W + off, y + h), solid.Get());
            solid->SetColor(rgba(0xF472B6, float(amb.glitch) * 0.16f));
            dc->FillRectangle(D2D1::RectF(ox - off, y + h * 0.4f, ox + W - off, y + h * 1.2f), solid.Get());
        }
    }

    // E55 banner: a frosted pill at the top centre that slides down and fades in, like a macOS notification.
    const BannerState& b = pkt.banner;
    if (!bannerHere || !dwrite || b.alpha < 0.01) return;
    const bool cd = b.countdown && b.remainingSec >= 0;
    if (!cd && b.text.empty()) return;
    thread_local TextSlot captionSlot, timeSlot;
    IDWriteTextLayout* cap = b.text.empty() ? nullptr
        : layoutFor(captionSlot, dwrite, widen(b.text), (cd ? 14.f : 19.f) * d, cd ? DWRITE_FONT_WEIGHT_MEDIUM : DWRITE_FONT_WEIGHT_SEMI_BOLD, false);
    IDWriteTextLayout* tim = cd ? layoutFor(timeSlot, dwrite, countdownText(b.remainingSec), 30.f * d, DWRITE_FONT_WEIGHT_SEMI_BOLD, true) : nullptr;
    DWRITE_TEXT_METRICS mc{}, mt{};
    if (cap) cap->GetMetrics(&mc);
    if (tim) tim->GetMetrics(&mt);
    const float padX = 26.f * d, padY = (cd ? 12.f : 11.f) * d, gap = (cap && tim) ? 2.f * d : 0.f;
    const float w = std::max(mc.widthIncludingTrailingWhitespace, mt.widthIncludingTrailingWhitespace) + padX * 2.f;
    const float h = (cap ? mc.height : 0.f) + (tim ? mt.height : 0.f) + gap + padY * 2.f;
    const float a = float(b.alpha);
    const float rise = float(b.rise);
    const float cx = ox + W * 0.5f;
    const float top = oy + 26.f * d - (1.f - rise) * 26.f * d;
    const float r = std::min(h * 0.5f, 22.f * d);
    const D2D1_RECT_F box = D2D1::RectF(cx - w * 0.5f, top, cx + w * 0.5f, top + h);
    // Soft shadow in two passes, then the glass, its hairline edge and a sheen on the upper half.
    for (int i = 2; i >= 1; --i) {
        const float g = 5.f * d * float(i);
        solid->SetColor(rgba(0x000000, a * (i == 2 ? 0.07f : 0.12f)));
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(box.left - g * 0.6f, box.top + g * 0.5f, box.right + g * 0.6f, box.bottom + g),
                                                   r + g * 0.6f, r + g * 0.6f), solid.Get());
    }
    solid->SetColor(rgba(0x1C1C22, a * 0.72f));
    dc->FillRoundedRectangle(D2D1::RoundedRect(box, r, r), solid.Get());
    const D2D1_GRADIENT_STOP sheen[] = {{0.f, rgba(0xFFFFFF, a * 0.10f)}, {1.f, rgba(0xFFFFFF, 0.f)}};
    if (auto br = linear(dc, D2D1::Point2F(0.f, box.top), D2D1::Point2F(0.f, box.top + h * 0.55f), sheen, 2))
        dc->FillRoundedRectangle(D2D1::RoundedRect(box, r, r), br.Get());
    solid->SetColor(rgba(0xFFFFFF, a * 0.18f));
    dc->DrawRoundedRectangle(D2D1::RoundedRect(box, r, r), solid.Get(), 1.f * d);
    float ty = top + padY;
    if (cap) {
        solid->SetColor(rgba(0xFFFFFF, a * (cd ? 0.78f : 0.96f)));
        dc->DrawTextLayout(D2D1::Point2F(cx - mc.widthIncludingTrailingWhitespace * 0.5f, ty), cap, solid.Get(),
                           D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        ty += mc.height + gap;
    }
    if (tim) {
        solid->SetColor(rgba(b.remainingSec <= 10 ? 0xFDE68A : 0xFFFFFF, a));
        dc->DrawTextLayout(D2D1::Point2F(cx - mt.widthIncludingTrailingWhitespace * 0.5f, ty), tim, solid.Get(),
                           D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    }
}

}  // namespace mc::effects
