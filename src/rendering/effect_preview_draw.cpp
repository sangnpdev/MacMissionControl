#include "rendering/effect_preview_draw.h"

#include <wrl/client.h>

#include <algorithm>
#include <cmath>

namespace mc::ui {

namespace {

constexpr float kPi = 3.14159265f;

D2D1_COLOR_F rgb(int r, int g, int b, float a = 1.f) {
    return D2D1::ColorF(r / 255.f, g / 255.f, b / 255.f, a);
}

struct BgColors {
    D2D1_COLOR_F top;
    D2D1_COLOR_F bottom;
};

BgColors backgroundFor(effects::EffectId id) {
    using E = effects::EffectId;
    switch (id) {
    case E::E01_WinterSnow: return {rgb(18, 32, 58), rgb(38, 66, 108)};
    case E::E02_GoldenMai: return {rgb(68, 20, 24), rgb(120, 42, 22)};
    case E::E03_PeachBlossom: return {rgb(66, 22, 46), rgb(118, 44, 78)};
    case E::E04_Sakura: return {rgb(42, 34, 68), rgb(104, 64, 102)};
    case E::E05_SummerBreeze: return {rgb(24, 96, 146), rgb(78, 168, 206)};
    case E::E06_AutumnLeaves: return {rgb(62, 34, 24), rgb(128, 66, 32)};
    case E::E07_Rain: return {rgb(20, 32, 46), rgb(44, 64, 84)};
    case E::E08_Frost: return {rgb(22, 52, 78), rgb(82, 134, 174)};
    case E::E09_Fog: return {rgb(48, 56, 68), rgb(96, 108, 120)};
    case E::E10_Thunderstorm: return {rgb(18, 20, 34), rgb(52, 46, 78)};
    case E::E11_Hail: return {rgb(28, 40, 58), rgb(64, 86, 114)};
    case E::E12_Rainbow: return {rgb(34, 84, 138), rgb(96, 160, 206)};
    case E::E13_Fireflies: return {rgb(12, 24, 26), rgb(26, 52, 42)};
    case E::E14_Stardust: return {rgb(14, 16, 40), rgb(44, 30, 82)};
    case E::E15_Aurora: return {rgb(10, 20, 42), rgb(18, 64, 72)};
    case E::E16_Embers: return {rgb(36, 14, 14), rgb(94, 32, 16)};
    case E::E17_Bubbles: return {rgb(20, 62, 106), rgb(58, 132, 178)};
    case E::E18_Underwater: return {rgb(10, 48, 86), rgb(18, 104, 134)};
    case E::E19_MagicDust: return {rgb(28, 18, 54), rgb(78, 38, 110)};
    case E::E20_DigitalRain: return {rgb(6, 18, 12), rgb(12, 44, 24)};
    case E::E21_DesktopPets: return {rgb(34, 46, 64), rgb(56, 78, 96)};
    case E::E22_LivingNature: return {rgb(22, 62, 44), rgb(56, 116, 74)};
    case E::E23_BloomingMai: return {rgb(74, 24, 20), rgb(138, 64, 22)};
    case E::E24_Butterflies: return {rgb(34, 68, 92), rgb(78, 128, 116)};
    case E::E25_MiniatureWorld: return {rgb(26, 54, 76), rgb(56, 106, 98)};
    case E::E26_VietnameseTet: return {rgb(92, 14, 18), rgb(154, 32, 24)};
    case E::E27_MidAutumn: return {rgb(18, 24, 58), rgb(58, 46, 96)};
    case E::E28_Christmas: return {rgb(16, 44, 36), rgb(34, 74, 58)};
    case E::E29_NewYear: return {rgb(16, 18, 46), rgb(56, 26, 78)};
    case E::E30_Halloween: return {rgb(30, 18, 44), rgb(88, 38, 22)};
    case E::E31_ValentinesDay: return {rgb(78, 18, 44), rgb(138, 38, 76)};
    case E::E32_Birthday: return {rgb(36, 32, 78), rgb(88, 48, 112)};
    case E::E33_WindowTrail:
    case E::E34_FocusGlow:
    case E::E35_WindowRipple:
    case E::E36_ParticleDissolve:
    case E::E37_MagneticSnap:
    case E::E38_ElasticWindow:
    case E::E39_SpringAnimation:
    case E::E40_SmoothResize:
    case E::E41_WorkspaceTransition:
        return {rgb(24, 30, 48), rgb(44, 58, 86)};
    case E::E42_CursorTrail:
    case E::E43_ClickRipple:
    case E::E44_ParticleAttraction:
    case E::E45_CursorSpotlight:
        return {rgb(20, 26, 42), rgb(46, 42, 78)};
    }
    return {rgb(28, 34, 48), rgb(48, 58, 78)};
}

void drawSnowflake(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float r, float alpha) {
    b->SetColor(rgb(235, 246, 255, alpha));
    for (int i = 0; i < 6; ++i) {
        const float a = i * (kPi / 3.f);
        rt->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx + std::cos(a) * r, cy + std::sin(a) * r), b, std::max(1.f, r * 0.16f));
    }
}

void drawBlossom(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float r,
                 D2D1_COLOR_F petalCol, D2D1_COLOR_F centerCol, int petals = 5) {
    b->SetColor(petalCol);
    const float pr = r * 0.48f;
    const float dist = r * 0.56f;
    for (int i = 0; i < petals; ++i) {
        const float a = -kPi * 0.5f + i * (2.f * kPi / float(petals));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + std::cos(a) * dist, cy + std::sin(a) * dist), pr, pr * 0.85f), b);
    }
    b->SetColor(centerCol);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.28f, r * 0.28f), b);
}

void drawLeaf(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float rx, float ry, float deg, D2D1_COLOR_F col) {
    D2D1::Matrix3x2F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Rotation(deg, D2D1::Point2F(cx, cy)) * prev);
    b->SetColor(col);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rx, ry), b);
    rt->SetTransform(prev);
}

void drawGlowDot(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float r, D2D1_COLOR_F col) {
    D2D1_COLOR_F halo = col;
    halo.a = col.a * 0.26f;
    b->SetColor(halo);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 2.4f, r * 2.4f), b);
    b->SetColor(col);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), b);
}

void drawStarburst(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float cx, float cy, float r, D2D1_COLOR_F col) {
    b->SetColor(col);
    for (int i = 0; i < 10; ++i) {
        const float a = i * (2.f * kPi / 10.f);
        const float r0 = r * 0.28f;
        rt->DrawLine(D2D1::Point2F(cx + std::cos(a) * r0, cy + std::sin(a) * r0),
                     D2D1::Point2F(cx + std::cos(a) * r, cy + std::sin(a) * r), b, std::max(1.2f, r * 0.08f));
    }
    drawGlowDot(rt, b, cx, cy, r * 0.2f, col);
}

void drawMiniWindow(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float x, float y, float w, float h, float alpha) {
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), 4.f, 4.f);
    b->SetColor(rgb(225, 236, 255, alpha * 0.22f));
    rt->FillRoundedRectangle(rr, b);
    b->SetColor(rgb(200, 224, 255, alpha * 0.85f));
    rt->DrawRoundedRectangle(rr, b, 1.3f);
    // Titlebar dots
    b->SetColor(rgb(255, 108, 102, alpha));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 6.f, y + 6.f), 2.f, 2.f), b);
    b->SetColor(rgb(255, 200, 74, alpha));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 12.f, y + 6.f), 2.f, 2.f), b);
    b->SetColor(rgb(78, 212, 118, alpha));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 18.f, y + 6.f), 2.f, 2.f), b);
}

void drawCursorArrow(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* b, float x, float y, float s) {
    b->SetColor(rgb(255, 255, 255, 0.96f));
    rt->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(x, y + 14.f * s), b, 2.f * s);
    rt->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(x + 10.f * s, y + 10.f * s), b, 2.f * s);
    rt->DrawLine(D2D1::Point2F(x, y + 14.f * s), D2D1::Point2F(x + 4.f * s, y + 10.f * s), b, 1.8f * s);
    rt->DrawLine(D2D1::Point2F(x + 4.f * s, y + 10.f * s), D2D1::Point2F(x + 10.f * s, y + 10.f * s), b, 1.8f * s);
}

}  // namespace

void drawEffectPreviewArtwork(ID2D1RenderTarget* rt, ID2D1SolidColorBrush* brush,
                              const Rect& bounds, double radius, effects::EffectId id, bool active,
                              double phase) {
    if (!rt || !brush || bounds.w <= 2.0 || bounds.h <= 2.0) return;

    const float x = float(bounds.x);
    const float y = float(bounds.y);
    const float w = float(bounds.w);
    const float h = float(bounds.h);
    const float u = std::min(w, h) / 64.f;  // normalized scale unit
    const float t = float(phase);
    const float driftX = std::sin(t * 2.1f) * 3.5f * u;
    const float driftY = std::fmod(t * 14.f * u, h * 0.45f);
    const float pulse = 0.85f + 0.15f * std::sin(t * 4.2f);
    const D2D1_RECT_F rc = D2D1::RectF(x, y, x + w, y + h);
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, float(radius), float(radius));

    // Clip to rounded thumbnail rect using axis-aligned clip + rounded background gradient
    rt->PushAxisAlignedClip(rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    const BgColors bg = backgroundFor(id);
    D2D1_GRADIENT_STOP stops[2] = {{0.0f, bg.top}, {1.0f, bg.bottom}};
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> stopCol;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> grad;
    if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &stopCol)) &&
        SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, y), D2D1::Point2F(x, y + h)),
                                                stopCol.Get(), &grad))) {
        rt->FillRoundedRectangle(rr, grad.Get());
    } else {
        brush->SetColor(bg.top);
        rt->FillRoundedRectangle(rr, brush);
    }

    using E = effects::EffectId;
    switch (id) {
    case E::E01_WinterSnow:
        // Soft snowbank at bottom + snowflakes
        brush->SetColor(rgb(235, 246, 255, 0.85f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.25f, y + h * 1.02f), w * 0.36f, h * 0.24f), brush);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.72f, y + h * 1.04f), w * 0.42f, h * 0.26f), brush);
        drawSnowflake(rt, brush, x + w * 0.25f + driftX, y + h * 0.26f + driftY * 0.6f, 8.f * u, 0.95f);
        drawSnowflake(rt, brush, x + w * 0.68f - driftX * 0.8f, y + h * 0.22f + driftY * 0.8f, 6.f * u, 0.85f);
        drawSnowflake(rt, brush, x + w * 0.50f + driftX * 0.5f, y + h * 0.48f + driftY * 0.5f, 5.f * u, 0.8f);
        drawGlowDot(rt, brush, x + w * 0.84f, y + h * 0.56f, 2.2f * u * pulse, rgb(255, 255, 255, 0.8f));
        break;

    case E::E02_GoldenMai:
    case E::E23_BloomingMai:
        // Brown branch + distinct 5-petal golden yellow Hoa Mai with deep orange-red stamen
        brush->SetColor(rgb(92, 54, 34, 0.9f));
        rt->DrawLine(D2D1::Point2F(x + w * 0.05f, y + h * 0.78f), D2D1::Point2F(x + w * 0.78f, y + h * 0.34f), brush, 2.6f * u);
        drawBlossom(rt, brush, x + w * 0.34f, y + h * 0.44f, 11.f * u * pulse, rgb(255, 214, 36, 0.98f), rgb(216, 78, 22, 0.98f));
        drawBlossom(rt, brush, x + w * 0.62f, y + h * 0.32f, 9.f * u, rgb(255, 224, 62, 0.96f), rgb(224, 92, 24, 0.98f));
        drawBlossom(rt, brush, x + w * 0.76f + driftX * 0.7f, y + h * 0.56f + driftY * 0.4f, 7.f * u, rgb(255, 206, 28, 0.92f), rgb(206, 74, 20, 0.95f));
        drawLeaf(rt, brush, x + w * 0.20f + driftX, y + h * 0.62f + driftY * 0.5f, 4.f * u, 2.2f * u, -25.f + t * 28.f, rgb(255, 218, 56, 0.85f));
        break;

    case E::E03_PeachBlossom:
        // Vietnamese Hoa Dao: deep magenta-pink 5-petal blossoms on dark branch
        brush->SetColor(rgb(84, 42, 48, 0.9f));
        rt->DrawLine(D2D1::Point2F(x + w * 0.12f, y + h * 0.82f), D2D1::Point2F(x + w * 0.86f, y + h * 0.26f), brush, 2.5f * u);
        drawBlossom(rt, brush, x + w * 0.38f, y + h * 0.48f, 10.5f * u * pulse, rgb(244, 108, 152, 0.96f), rgb(255, 220, 118, 0.98f));
        drawBlossom(rt, brush, x + w * 0.66f, y + h * 0.34f, 8.5f * u, rgb(236, 86, 138, 0.95f), rgb(255, 214, 108, 0.98f));
        drawLeaf(rt, brush, x + w * 0.78f + driftX, y + h * 0.58f + driftY * 0.5f, 4.5f * u, 2.5f * u, 28.f - t * 26.f, rgb(248, 134, 174, 0.85f));
        break;

    case E::E04_Sakura:
        // Drifting pale pink cherry petals in diagonal wind
        drawBlossom(rt, brush, x + w * 0.30f + driftX * 0.5f, y + h * 0.36f, 8.5f * u, rgb(255, 202, 222, 0.95f), rgb(238, 138, 168, 0.95f));
        drawLeaf(rt, brush, x + w * 0.56f + driftX, y + h * 0.24f + driftY * 0.6f, 5.5f * u, 2.8f * u, -32.f + t * 32.f, rgb(255, 210, 228, 0.92f));
        drawLeaf(rt, brush, x + w * 0.74f - driftX * 0.6f, y + h * 0.46f + driftY * 0.5f, 5.f * u, 2.5f * u, 24.f - t * 24.f, rgb(255, 192, 216, 0.88f));
        drawLeaf(rt, brush, x + w * 0.44f + driftX * 0.8f, y + h * 0.62f + driftY * 0.4f, 4.5f * u, 2.3f * u, -18.f + t * 20.f, rgb(255, 218, 232, 0.85f));
        drawLeaf(rt, brush, x + w * 0.82f, y + h * 0.24f + driftY * 0.4f, 4.f * u, 2.f * u, 42.f, rgb(255, 204, 224, 0.8f));
        break;

    case E::E05_SummerBreeze:
        drawGlowDot(rt, brush, x + w * 0.82f, y + h * 0.24f, 9.f * u, rgb(255, 232, 132, 0.92f));
        brush->SetColor(rgb(255, 255, 255, 0.45f));
        rt->DrawLine(D2D1::Point2F(x + w * 0.10f, y + h * 0.48f), D2D1::Point2F(x + w * 0.58f, y + h * 0.40f), brush, 2.f * u);
        rt->DrawLine(D2D1::Point2F(x + w * 0.22f, y + h * 0.66f), D2D1::Point2F(x + w * 0.74f, y + h * 0.56f), brush, 1.8f * u);
        drawLeaf(rt, brush, x + w * 0.46f, y + h * 0.36f, 5.f * u, 2.6f * u, -16.f, rgb(146, 232, 146, 0.92f));
        drawLeaf(rt, brush, x + w * 0.66f, y + h * 0.70f, 4.5f * u, 2.4f * u, 22.f, rgb(120, 218, 128, 0.88f));
        break;

    case E::E06_AutumnLeaves:
        drawLeaf(rt, brush, x + w * 0.28f, y + h * 0.38f, 8.f * u, 4.8f * u, -28.f, rgb(238, 108, 42, 0.96f));
        drawLeaf(rt, brush, x + w * 0.62f, y + h * 0.30f, 7.f * u, 4.2f * u, 34.f, rgb(246, 174, 48, 0.95f));
        drawLeaf(rt, brush, x + w * 0.48f, y + h * 0.68f, 7.5f * u, 4.4f * u, 16.f, rgb(206, 64, 34, 0.94f));
        drawLeaf(rt, brush, x + w * 0.78f, y + h * 0.62f, 6.f * u, 3.6f * u, -42.f, rgb(232, 140, 38, 0.9f));
        break;

    case E::E07_Rain:
    case E::E11_Hail: {
        const bool hail = (id == E::E11_Hail);
        brush->SetColor(hail ? rgb(210, 234, 255, 0.9f) : rgb(146, 206, 255, 0.85f));
        for (int i = 0; i < 6; ++i) {
            const float drop = std::fmod(t * 42.f * u + i * 9.f * u, h * 0.6f);
            const float rx = x + w * (0.14f + i * 0.145f);
            const float ry = y + h * 0.10f + drop;
            if (hail) {
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rx, ry), 2.8f * u, 2.8f * u), brush);
            } else {
                rt->DrawLine(D2D1::Point2F(rx, ry), D2D1::Point2F(rx - 4.f * u, ry + 13.f * u), brush, 1.8f * u);
            }
        }
        brush->SetColor(rgb(164, 218, 255, 0.48f * pulse));
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.36f, y + h * 0.82f), 12.f * u * pulse, 3.5f * u * pulse), brush, 1.2f * u);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.70f, y + h * 0.86f), 9.f * u * pulse, 2.8f * u * pulse), brush, 1.1f * u);
        break;
    }

    case E::E08_Frost:
        brush->SetColor(rgb(196, 236, 255, 0.32f));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 3.f, y + 3.f, x + w - 3.f, y + h - 3.f), float(radius), float(radius)), brush, 5.f * u);
        drawSnowflake(rt, brush, x + w * 0.22f, y + h * 0.28f, 10.f * u, 0.85f);
        drawSnowflake(rt, brush, x + w * 0.78f, y + h * 0.72f, 11.f * u, 0.85f);
        drawSnowflake(rt, brush, x + w * 0.50f, y + h * 0.50f, 6.f * u, 0.65f);
        break;

    case E::E09_Fog:
        brush->SetColor(rgb(228, 236, 244, 0.24f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.30f, y + h * 0.48f), w * 0.38f, h * 0.22f), brush);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.66f, y + h * 0.60f), w * 0.42f, h * 0.24f), brush);
        brush->SetColor(rgb(240, 246, 252, 0.32f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.48f, y + h * 0.78f), w * 0.46f, h * 0.22f), brush);
        break;

    case E::E10_Thunderstorm:
        brush->SetColor(rgb(138, 192, 244, 0.55f));
        for (int i = 0; i < 4; ++i)
            rt->DrawLine(D2D1::Point2F(x + w * (0.16f + i * 0.22f), y + h * 0.24f),
                         D2D1::Point2F(x + w * (0.12f + i * 0.22f), y + h * 0.46f), brush, 1.5f * u);
        brush->SetColor(rgb(255, 232, 118, 0.96f));
        rt->DrawLine(D2D1::Point2F(x + w * 0.54f, y + h * 0.14f), D2D1::Point2F(x + w * 0.42f, y + h * 0.50f), brush, 2.8f * u);
        rt->DrawLine(D2D1::Point2F(x + w * 0.42f, y + h * 0.50f), D2D1::Point2F(x + w * 0.56f, y + h * 0.50f), brush, 2.6f * u);
        rt->DrawLine(D2D1::Point2F(x + w * 0.56f, y + h * 0.50f), D2D1::Point2F(x + w * 0.44f, y + h * 0.86f), brush, 2.4f * u);
        break;

    case E::E12_Rainbow: {
        const D2D1_COLOR_F cols[5] = {rgb(255, 92, 92, 0.82f), rgb(255, 186, 68, 0.82f), rgb(118, 224, 118, 0.82f),
                                      rgb(88, 188, 255, 0.82f), rgb(176, 122, 255, 0.82f)};
        for (int i = 0; i < 5; ++i) {
            brush->SetColor(cols[i]);
            const float rr2 = h * (0.86f - i * 0.09f);
            rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.50f, y + h * 0.96f), rr2 * 1.15f, rr2), brush, 3.2f * u);
        }
        break;
    }

    case E::E13_Fireflies:
        drawGlowDot(rt, brush, x + w * 0.26f + driftX, y + h * 0.42f + std::cos(t * 2.5f) * 3.f * u, 3.5f * u * pulse, rgb(232, 255, 116, 0.96f));
        drawGlowDot(rt, brush, x + w * 0.54f - driftX * 0.7f, y + h * 0.30f + std::sin(t * 3.1f) * 3.f * u, 2.8f * u, rgb(212, 255, 92, 0.92f));
        drawGlowDot(rt, brush, x + w * 0.72f + driftX * 0.6f, y + h * 0.62f, 4.0f * u * pulse, rgb(246, 255, 138, 0.96f));
        drawGlowDot(rt, brush, x + w * 0.38f, y + h * 0.72f - std::sin(t * 2.8f) * 2.5f * u, 2.4f * u, rgb(196, 250, 96, 0.88f));
        break;

    case E::E14_Stardust:
    case E::E19_MagicDust: {
        const D2D1_COLOR_F c1 = (id == E::E14_Stardust) ? rgb(186, 222, 255, 0.96f) : rgb(232, 162, 255, 0.96f);
        const D2D1_COLOR_F c2 = (id == E::E14_Stardust) ? rgb(255, 232, 152, 0.95f) : rgb(118, 226, 255, 0.95f);
        drawStarburst(rt, brush, x + w * 0.30f, y + h * 0.38f, 7.5f * u * pulse, c1);
        drawStarburst(rt, brush, x + w * 0.70f, y + h * 0.56f, 8.5f * u * (1.85f - pulse), c2);
        drawGlowDot(rt, brush, x + w * 0.52f + driftX * 0.5f, y + h * 0.28f, 2.5f * u, c2);
        drawGlowDot(rt, brush, x + w * 0.44f - driftX * 0.5f, y + h * 0.72f, 2.2f * u, c1);
        break;
    }

    case E::E15_Aurora:
        brush->SetColor(rgb(56, 242, 182, 0.36f * pulse));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.38f + driftX * 1.4f, y + h * 0.46f), w * 0.42f, h * 0.24f), brush);
        brush->SetColor(rgb(142, 92, 255, 0.34f * pulse));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.68f - driftX * 1.2f, y + h * 0.38f), w * 0.36f, h * 0.26f), brush);
        brush->SetColor(rgb(112, 255, 214, 0.65f));
        rt->DrawLine(D2D1::Point2F(x + w * 0.10f, y + h * 0.62f + driftX * 0.4f), D2D1::Point2F(x + w * 0.88f, y + h * 0.26f - driftX * 0.4f), brush, 4.f * u);
        break;

    case E::E16_Embers:
        drawGlowDot(rt, brush, x + w * 0.28f + driftX * 0.6f, y + h * 0.76f - driftY * 0.6f, 3.6f * u * pulse, rgb(255, 134, 48, 0.96f));
        drawGlowDot(rt, brush, x + w * 0.52f - driftX * 0.5f, y + h * 0.56f - driftY * 0.5f, 3.0f * u, rgb(255, 184, 62, 0.95f));
        drawGlowDot(rt, brush, x + w * 0.74f + driftX * 0.4f, y + h * 0.44f - driftY * 0.4f, 2.5f * u, rgb(255, 102, 36, 0.92f));
        drawGlowDot(rt, brush, x + w * 0.42f, y + h * 0.32f - driftY * 0.3f, 2.0f * u * pulse, rgb(255, 214, 92, 0.90f));
        break;

    case E::E17_Bubbles:
    case E::E18_Underwater: {
        const float cx[4] = {0.26f, 0.52f, 0.74f, 0.40f};
        const float cy[4] = {0.66f, 0.40f, 0.60f, 0.82f};
        const float cr[4] = {9.f, 11.f, 7.f, 5.f};
        for (int i = 0; i < 4; ++i) {
            const float rise = std::fmod(t * (10.f + i * 2.f) * u, h * 0.32f);
            brush->SetColor(rgb(180, 234, 255, 0.20f));
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * cx[i] + driftX * (i % 2 ? 0.5f : -0.5f), y + h * cy[i] - rise), cr[i] * u, cr[i] * u), brush);
            brush->SetColor(rgb(214, 246, 255, 0.85f));
            rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * cx[i] + driftX * (i % 2 ? 0.5f : -0.5f), y + h * cy[i] - rise), cr[i] * u, cr[i] * u), brush, 1.4f * u);
        }
        break;
    }

    case E::E20_DigitalRain:
        for (int c = 0; c < 6; ++c) {
            const float cx = x + w * (0.14f + c * 0.145f);
            const int headRow = (c + int(t * 5.f)) % 5;
            for (int r = 0; r < 5; ++r) {
                const float cy = y + h * (0.16f + r * 0.16f);
                const bool head = (r == headRow);
                brush->SetColor(head ? rgb(196, 255, 212, 0.98f) : rgb(42, 218, 104, 0.35f + r * 0.12f));
                rt->FillRectangle(D2D1::RectF(cx - 2.f * u, cy, cx + 2.f * u, cy + 5.f * u), brush);
            }
        }
        break;

    case E::E21_DesktopPets:
    case E::E22_LivingNature:
    case E::E24_Butterflies:
    case E::E25_MiniatureWorld:
        // Friendly stylized butterflies / nature silhouettes
        brush->SetColor(rgb(138, 224, 152, 0.55f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.50f, y + h * 1.05f), w * 0.58f, h * 0.28f), brush);
        drawLeaf(rt, brush, x + w * 0.36f, y + h * 0.42f, 7.f * u, 4.8f * u, -24.f, rgb(255, 198, 92, 0.94f));
        drawLeaf(rt, brush, x + w * 0.44f, y + h * 0.42f, 7.f * u, 4.8f * u, 24.f, rgb(255, 166, 72, 0.94f));
        drawLeaf(rt, brush, x + w * 0.68f, y + h * 0.32f, 5.5f * u, 3.8f * u, -20.f, rgb(126, 216, 255, 0.92f));
        drawLeaf(rt, brush, x + w * 0.74f, y + h * 0.32f, 5.5f * u, 3.8f * u, 20.f, rgb(92, 188, 255, 0.92f));
        break;

    case E::E26_VietnameseTet:
        // Red lantern + golden mai + firework
        brush->SetColor(rgb(238, 46, 46, 0.95f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.28f + driftX * 0.4f, y + h * 0.44f), 9.5f * u, 11.f * u), brush);
        brush->SetColor(rgb(255, 212, 64, 0.95f));
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.28f + driftX * 0.4f, y + h * 0.44f), 9.5f * u, 11.f * u), brush, 1.5f * u);
        rt->DrawLine(D2D1::Point2F(x + w * 0.28f + driftX * 0.4f, y + h * 0.62f), D2D1::Point2F(x + w * 0.28f + driftX * 0.6f, y + h * 0.80f), brush, 2.f * u);
        drawBlossom(rt, brush, x + w * 0.66f, y + h * 0.56f, 9.5f * u * pulse, rgb(255, 216, 42, 0.98f), rgb(218, 72, 22, 0.98f));
        drawStarburst(rt, brush, x + w * 0.74f, y + h * 0.26f, 7.f * u * pulse, rgb(255, 224, 96, 0.92f));
        break;

    case E::E27_MidAutumn:
        drawGlowDot(rt, brush, x + w * 0.68f, y + h * 0.36f, 12.f * u, rgb(255, 232, 148, 0.96f));
        brush->SetColor(rgb(246, 132, 54, 0.94f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.28f, y + h * 0.56f), 8.f * u, 9.5f * u), brush);
        brush->SetColor(rgb(255, 224, 112, 0.95f));
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.28f, y + h * 0.56f), 8.f * u, 9.5f * u), brush, 1.3f * u);
        break;

    case E::E28_Christmas:
        drawStarburst(rt, brush, x + w * 0.50f, y + h * 0.28f, 9.f * u, rgb(255, 222, 92, 0.98f));
        drawGlowDot(rt, brush, x + w * 0.28f, y + h * 0.64f, 4.5f * u, rgb(238, 68, 74, 0.96f));
        drawGlowDot(rt, brush, x + w * 0.72f, y + h * 0.66f, 4.5f * u, rgb(74, 214, 126, 0.96f));
        drawSnowflake(rt, brush, x + w * 0.24f, y + h * 0.30f, 5.f * u, 0.85f);
        drawSnowflake(rt, brush, x + w * 0.78f, y + h * 0.34f, 5.f * u, 0.85f);
        break;

    case E::E29_NewYear:
    case E::E32_Birthday:
        drawStarburst(rt, brush, x + w * 0.34f, y + h * 0.42f, 11.f * u, rgb(255, 214, 78, 0.96f));
        drawStarburst(rt, brush, x + w * 0.70f, y + h * 0.52f, 9.5f * u, rgb(255, 114, 178, 0.96f));
        drawGlowDot(rt, brush, x + w * 0.54f, y + h * 0.24f, 3.f * u, rgb(118, 226, 255, 0.95f));
        break;

    case E::E30_Halloween:
        drawGlowDot(rt, brush, x + w * 0.74f, y + h * 0.28f, 8.f * u, rgb(255, 216, 134, 0.88f));
        brush->SetColor(rgb(244, 126, 36, 0.96f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.42f, y + h * 0.62f), 13.f * u, 10.5f * u), brush);
        brush->SetColor(rgb(42, 18, 12, 0.92f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.37f, y + h * 0.58f), 2.2f * u, 2.2f * u), brush);
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.47f, y + h * 0.58f), 2.2f * u, 2.2f * u), brush);
        break;

    case E::E31_ValentinesDay: {
        auto heart = [&](float cx, float cy, float r, D2D1_COLOR_F col) {
            brush->SetColor(col);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.42f, cy - r * 0.2f), r * 0.55f, r * 0.55f), brush);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.42f, cy - r * 0.2f), r * 0.55f, r * 0.55f), brush);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.25f), r * 0.62f, r * 0.52f), brush);
        };
        heart(x + w * 0.36f, y + h * 0.48f, 10.f * u, rgb(255, 92, 138, 0.96f));
        heart(x + w * 0.68f, y + h * 0.38f, 7.5f * u, rgb(255, 152, 186, 0.92f));
        break;
    }

    case E::E33_WindowTrail:
    case E::E34_FocusGlow:
    case E::E35_WindowRipple:
    case E::E36_ParticleDissolve:
    case E::E37_MagneticSnap:
    case E::E38_ElasticWindow:
    case E::E39_SpringAnimation:
    case E::E40_SmoothResize:
    case E::E41_WorkspaceTransition:
        if (id == E::E33_WindowTrail || id == E::E41_WorkspaceTransition) {
            drawMiniWindow(rt, brush, x + w * 0.14f, y + h * 0.32f, w * 0.40f, h * 0.44f, 0.35f);
            drawMiniWindow(rt, brush, x + w * 0.28f, y + h * 0.26f, w * 0.40f, h * 0.44f, 0.62f);
            drawMiniWindow(rt, brush, x + w * 0.44f, y + h * 0.22f, w * 0.40f, h * 0.44f, 0.98f);
        } else {
            if (id == E::E34_FocusGlow || id == E::E35_WindowRipple) {
                brush->SetColor(rgb(96, 182, 255, 0.34f));
                rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + w * 0.20f, y + h * 0.16f, x + w * 0.80f, y + h * 0.84f), 8.f, 8.f), brush, 5.f * u);
            }
            drawMiniWindow(rt, brush, x + w * 0.26f, y + h * 0.24f, w * 0.48f, h * 0.52f, 0.98f);
            if (id == E::E36_ParticleDissolve) {
                drawGlowDot(rt, brush, x + w * 0.78f, y + h * 0.34f, 2.5f * u, rgb(148, 212, 255, 0.9f));
                drawGlowDot(rt, brush, x + w * 0.84f, y + h * 0.54f, 2.0f * u, rgb(148, 212, 255, 0.8f));
            }
        }
        break;

    case E::E42_CursorTrail:
    case E::E43_ClickRipple:
    case E::E44_ParticleAttraction:
    case E::E45_CursorSpotlight:
        if (id == E::E45_CursorSpotlight) {
            drawGlowDot(rt, brush, x + w * 0.52f + driftX, y + h * 0.50f, 14.f * u * pulse, rgb(156, 212, 255, 0.45f));
        } else if (id == E::E43_ClickRipple) {
            const float rip = 0.75f + 0.5f * std::fmod(t * 1.4f, 1.0f);
            brush->SetColor(rgb(138, 206, 255, 0.78f));
            rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.48f, y + h * 0.48f), 11.f * u * rip, 11.f * u * rip), brush, 1.8f * u);
            brush->SetColor(rgb(138, 206, 255, 0.42f));
            rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x + w * 0.48f, y + h * 0.48f), 18.f * u * rip, 18.f * u * rip), brush, 1.3f * u);
        } else {
            drawGlowDot(rt, brush, x + w * 0.26f + driftX * 0.5f, y + h * 0.66f, 2.6f * u, rgb(146, 210, 255, 0.78f));
            drawGlowDot(rt, brush, x + w * 0.38f + driftX * 0.7f, y + h * 0.56f, 3.2f * u * pulse, rgb(188, 166, 255, 0.88f));
            drawGlowDot(rt, brush, x + w * 0.68f, y + h * 0.40f, 2.4f * u, rgb(146, 210, 255, 0.80f));
        }
        drawCursorArrow(rt, brush, x + w * 0.48f + driftX * 0.6f, y + h * 0.40f, u);
        break;
    }

    // Subtle border highlight when active
    brush->SetColor(active ? rgb(96, 182, 255, 0.90f) : rgb(255, 255, 255, 0.14f));
    rt->DrawRoundedRectangle(rr, brush, active ? 1.8f : 1.f);

    rt->PopAxisAlignedClip();
}

}  // namespace mc::ui
