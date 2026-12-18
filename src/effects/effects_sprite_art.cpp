#include "effects/effects_sprite_art.h"

#include <cmath>

namespace mc::effects {

using Microsoft::WRL::ComPtr;

unsigned spriteArtSize(SpriteKind k) {
    switch (k) {
    case SpriteKind::SkyWhale:
    case SpriteKind::BronzeDrum: return 256;
    case SpriteKind::ReindeerSleigh:
    case SpriteKind::DragonBoat:
    case SpriteKind::Moon:
    case SpriteKind::AncientCloud:
    case SpriteKind::Halo:
    case SpriteKind::GiftBox:
    case SpriteKind::SantaClaus:
    case SpriteKind::ChristmasTree:
    case SpriteKind::CandyCane:
    case SpriteKind::Bell:
    case SpriteKind::Ornament:
    case SpriteKind::Stocking:
    case SpriteKind::BanhChung:
    case SpriteKind::Mooncake:
    case SpriteKind::Rose:
    case SpriteKind::BirthdayCake:
    case SpriteKind::PartyHat:
    case SpriteKind::BalloonSprite:
    case SpriteKind::Firecracker:
    case SpriteKind::Kumquat: return 128;
    case SpriteKind::MarigoldGarland:
    case SpriteKind::Dove:
    case SpriteKind::PaperPlane:
    case SpriteKind::Bat:
    case SpriteKind::Ghost:
    case SpriteKind::LacBird:
    case SpriteKind::GoldenCarp:
    case SpriteKind::Jellyfish:
    case SpriteKind::Rabbit:
    case SpriteKind::PixelCritter: return 96;
    case SpriteKind::SkyLantern:
    case SpriteKind::WaterLantern:
    case SpriteKind::VietnamFlag:
    case SpriteKind::WishStrip:
    case SpriteKind::DiyaLamp:
    case SpriteKind::Candle:
    case SpriteKind::EasterEgg:
    case SpriteKind::Sprout:
    case SpriteKind::CrystalCluster:
    case SpriteKind::Planet: return 64;
    default: return 48;
    }
}

namespace art {

D2D1_COLOR_F rgb(std::uint32_t hex, float a) {
    return D2D1::ColorF(float((hex >> 16) & 0xFF) / 255.f, float((hex >> 8) & 0xFF) / 255.f, float(hex & 0xFF) / 255.f, a);
}

ComPtr<ID2D1SolidColorBrush> solid(ID2D1DeviceContext* dc, std::uint32_t hex, float a) {
    ComPtr<ID2D1SolidColorBrush> br;
    dc->CreateSolidColorBrush(rgb(hex, a), &br);
    return br;
}

ComPtr<ID2D1LinearGradientBrush> linear(ID2D1DeviceContext* dc, D2D1_POINT_2F a, D2D1_POINT_2F b,
                                        std::initializer_list<std::pair<float, D2D1_COLOR_F>> stops) {
    D2D1_GRADIENT_STOP gs[8];
    UINT n = 0;
    for (const auto& [pos, col] : stops) {
        if (n == 8) break;
        gs[n++] = {pos, col};
    }
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, n, &coll)))
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), coll.Get(), &br);
    return br;
}

ComPtr<ID2D1RadialGradientBrush> radial(ID2D1DeviceContext* dc, D2D1_POINT_2F c, float rx, float ry,
                                        std::initializer_list<std::pair<float, D2D1_COLOR_F>> stops, D2D1_POINT_2F offset) {
    D2D1_GRADIENT_STOP gs[8];
    UINT n = 0;
    for (const auto& [pos, col] : stops) {
        if (n == 8) break;
        gs[n++] = {pos, col};
    }
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, n, &coll)))
        dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(c, offset, rx, ry), coll.Get(), &br);
    return br;
}

ComPtr<ID2D1PathGeometry> polygon(ID2D1Factory1* f, std::initializer_list<D2D1_POINT_2F> pts) {
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    if (pts.size() < 3 || FAILED(f->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) return nullptr;
    auto it = pts.begin();
    sink->BeginFigure(*it, D2D1_FIGURE_BEGIN_FILLED);
    for (++it; it != pts.end(); ++it) sink->AddLine(*it);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    return SUCCEEDED(sink->Close()) ? geo : nullptr;
}

ComPtr<ID2D1PathGeometry> star(ID2D1Factory1* f, D2D1_POINT_2F c, float r, float inner) {
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(f->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) return nullptr;
    constexpr float kPi = 3.14159265358979323846f;
    for (int i = 0; i < 10; ++i) {
        const float a = -kPi * 0.5f + float(i) * kPi / 5.f;
        const float rr = (i % 2 == 0) ? r : r * inner;
        const D2D1_POINT_2F p = D2D1::Point2F(c.x + std::cos(a) * rr, c.y + std::sin(a) * rr);
        if (i == 0) sink->BeginFigure(p, D2D1_FIGURE_BEGIN_FILLED);
        else sink->AddLine(p);
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    return SUCCEEDED(sink->Close()) ? geo : nullptr;
}

}  // namespace art

}  // namespace mc::effects
