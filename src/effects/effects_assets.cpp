#include "effects/effects_assets.h"

#include <d2d1_1helper.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "diagnostics/log.h"
#include "effects/effects_sprite_art.h"

namespace mc::effects {

using Microsoft::WRL::ComPtr;

namespace {

constexpr float kPiF = 3.14159265358979323846f;
constexpr std::uint64_t kMaxEncodedBytes = 2u * 1024u * 1024u;
constexpr UINT kMaxCustomDim = 512u;

D2D1_COLOR_F rgb(std::uint32_t hex, float a = 1.f) {
    return D2D1::ColorF(float((hex >> 16) & 0xFF) / 255.f, float((hex >> 8) & 0xFF) / 255.f, float(hex & 0xFF) / 255.f, a);
}

ComPtr<ID2D1RadialGradientBrush> makeRadial(ID2D1DeviceContext* dc, float cx, float cy, float rx, float ry,
                                            const D2D1_GRADIENT_STOP* stops, UINT count) {
    ComPtr<ID2D1GradientStopCollection> coll;
    ComPtr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, count, &coll))) {
        dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), rx, ry), coll.Get(), &br);
    }
    return br;
}

}  // namespace

std::wstring EffectAssets::managedAssetsDir() {
    return log::directory() + L"\\effects_assets";
}

ComPtr<ID2D1Bitmap1> EffectAssets::createOffscreen(UINT size, ComPtr<ID2D1DeviceContext>& dc) {
    if (!d2d_) return nullptr;
    if (FAILED(d2d_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) return nullptr;
    const auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                               D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    ComPtr<ID2D1Bitmap1> bmp;
    if (FAILED(dc->CreateBitmap(D2D1::SizeU(size, size), nullptr, 0, props, &bmp))) return nullptr;
    dc->SetDpi(96.f, 96.f);
    dc->SetTarget(bmp.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeSnowflake(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 48;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    if (variant == 0) {
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFFFFFF, 0.98f)}, {0.45f, rgb(0xF1F5F9, 0.85f)}, {1.f, rgb(0xE2E8F0, 0.f)}};
        if (auto br = makeRadial(dc.Get(), c, c, c - 2.f, c - 2.f, stops, 3))
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), c - 2.f, c - 2.f), br.Get());
    } else if (variant == 1) {
        // 6-armed crystalline snowflake
        ComPtr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(rgb(0xFFFFFF, 0.94f), &br);
        ComPtr<ID2D1StrokeStyle> round;
        factory_->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, &round);
        for (int i = 0; i < 6; ++i) {
            const float a = float(i) * kPiF / 3.f;
            const float ex = c + std::cos(a) * 18.f, ey = c + std::sin(a) * 18.f;
            dc->DrawLine(D2D1::Point2F(c, c), D2D1::Point2F(ex, ey), br.Get(), 2.2f, round.Get());
            const float mx = c + std::cos(a) * 11.f, my = c + std::sin(a) * 11.f;
            for (float s : {-0.55f, 0.55f}) {
                dc->DrawLine(D2D1::Point2F(mx, my), D2D1::Point2F(mx + std::cos(a + s) * 6.f, my + std::sin(a + s) * 6.f), br.Get(), 1.6f, round.Get());
            }
        }
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), 3.f, 3.f), br.Get());
    } else {
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFFFFFF, 0.92f)}, {0.6f, rgb(0xDBEAFE, 0.45f)}, {1.f, rgb(0xBFDBFE, 0.f)}};
        if (auto br = makeRadial(dc.Get(), c, c, c - 3.f, c - 3.f, stops, 3))
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), c - 3.f, c - 3.f), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

// E02 Golden Mai (Vietnamese Ochna integerrima): distinct 5-petal rounded-obovate yellow blossom
// with radiating golden-orange stamens & warm amber center (M-13).
ComPtr<ID2D1Bitmap1> EffectAssets::makeGoldenMaiWhole(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 64;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    const std::uint32_t outerHex = variant == 0 ? 0xFFD329 : (variant == 1 ? 0xFFE45C : 0xEAB308);
    const std::uint32_t innerHex = variant == 0 ? 0xFFF2A6 : (variant == 1 ? 0xFEF08A : 0xFDE047);

    // 5 wide rounded-obovate petals slightly overlapping with natural wave.
    const int petals = (variant == 2) ? 6 : 5;  // Traditional 5-petal default (plus rare lucky 6-petal variant)
    for (int i = 0; i < petals; ++i) {
        const float deg = float(i) * (360.f / float(petals)) + float(variant) * 11.f;
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(deg, D2D1::Point2F(c, c)));
        ComPtr<ID2D1PathGeometry> geo;
        ComPtr<ID2D1GeometrySink> sink;
        factory_->CreatePathGeometry(&geo);
        if (geo && SUCCEEDED(geo->Open(&sink))) {
            // Obovate Vietnamese mai petal: narrow claw at base, broad rounded ruffled apex.
            sink->BeginFigure(D2D1::Point2F(c, c - 3.f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - 10.f, c - 10.f), D2D1::Point2F(c - 14.f, c - 26.f), D2D1::Point2F(c, c - 28.f)));
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + 14.f, c - 26.f), D2D1::Point2F(c + 10.f, c - 10.f), D2D1::Point2F(c, c - 3.f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xF59E0B, 0.98f)}, {0.42f, rgb(outerHex, 0.98f)}, {1.f, rgb(innerHex, 0.96f)}};
            if (auto br = makeRadial(dc.Get(), c, c - 6.f, 22.f, 24.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
            ComPtr<ID2D1SolidColorBrush> edge;
            dc->CreateSolidColorBrush(rgb(0xCA8A04, 0.35f), &edge);
            dc->DrawGeometry(geo.Get(), edge.Get(), 0.9f);
        }
    }
    dc->SetTransform(D2D1::Matrix3x2F::Identity());

    // Golden-orange stamen crown (signature visual feature of Vietnamese Ochna integerrima).
    ComPtr<ID2D1SolidColorBrush> filBr, anthBr, coreBr;
    dc->CreateSolidColorBrush(rgb(0xF59E0B, 0.95f), &filBr);
    dc->CreateSolidColorBrush(rgb(0xD97706, 1.0f), &anthBr);
    dc->CreateSolidColorBrush(rgb(0xB45309, 0.95f), &coreBr);
    for (int i = 0; i < 12; ++i) {
        const float a = float(i) * (2.f * kPiF / 12.f);
        const float r = (i % 2 == 0) ? 9.5f : 7.0f;
        const float ex = c + std::cos(a) * r, ey = c + std::sin(a) * r;
        dc->DrawLine(D2D1::Point2F(c, c), D2D1::Point2F(ex, ey), filBr.Get(), 1.1f);
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ex, ey), 1.7f, 1.7f), anthBr.Get());
    }
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), 3.6f, 3.6f), coreBr.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeGoldenMaiPetal(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 40;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        const float w = variant == 0 ? 11.f : (variant == 1 ? 9.5f : 12.5f);
        sink->BeginFigure(D2D1::Point2F(c, c + 12.f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - w, c + 4.f), D2D1::Point2F(c - w * 1.15f, c - 12.f), D2D1::Point2F(c, c - 15.f)));
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + w * 1.15f, c - 12.f), D2D1::Point2F(c + w, c + 4.f), D2D1::Point2F(c, c + 12.f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xEAB308, 0.98f)}, {0.55f, rgb(0xFFD329, 0.98f)}, {1.f, rgb(0xFFF2A6, 0.95f)}};
        if (auto br = makeRadial(dc.Get(), c, c + 8.f, 16.f, 24.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

// E03 Peach Blossom (Vietnamese Hoa Dao): distinct 5-petal slightly pointed-oval rose-pink blossom
// with deep magenta calyx & delicate pink-white stamens (NOT a recolored Mai or Sakura).
ComPtr<ID2D1Bitmap1> EffectAssets::makePeachBlossomWhole(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 64;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    const std::uint32_t midHex = variant == 0 ? 0xF472B6 : (variant == 1 ? 0xFB7185 : 0xEC4899);
    const std::uint32_t tipHex = variant == 0 ? 0xFBCFE8 : (variant == 1 ? 0xFFE4E6 : 0xF9A8D4);

    for (int i = 0; i < 5; ++i) {
        const float deg = float(i) * 72.f + float(variant) * 14.f;
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(deg, D2D1::Point2F(c, c)));
        ComPtr<ID2D1PathGeometry> geo;
        ComPtr<ID2D1GeometrySink> sink;
        factory_->CreatePathGeometry(&geo);
        if (geo && SUCCEEDED(geo->Open(&sink))) {
            // Pointed-oval almond/peach petal silhouette (sharper apex than rounded Mai).
            sink->BeginFigure(D2D1::Point2F(c, c - 2.f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - 10.f, c - 10.f), D2D1::Point2F(c - 9.f, c - 21.f), D2D1::Point2F(c, c - 29.f)));
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + 9.f, c - 21.f), D2D1::Point2F(c + 10.f, c - 10.f), D2D1::Point2F(c, c - 2.f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xBE185D, 0.98f)}, {0.48f, rgb(midHex, 0.96f)}, {1.f, rgb(tipHex, 0.94f)}};
            if (auto br = makeRadial(dc.Get(), c, c - 4.f, 20.f, 26.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
        }
    }
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    ComPtr<ID2D1SolidColorBrush> filBr, tipBr, coreBr;
    dc->CreateSolidColorBrush(rgb(0xFCE7F3, 0.95f), &filBr);
    dc->CreateSolidColorBrush(rgb(0xFDE047, 0.95f), &tipBr);
    dc->CreateSolidColorBrush(rgb(0x9D174D, 0.98f), &coreBr);
    for (int i = 0; i < 10; ++i) {
        const float a = float(i) * (2.f * kPiF / 10.f);
        const float ex = c + std::cos(a) * 8.5f, ey = c + std::sin(a) * 8.5f;
        dc->DrawLine(D2D1::Point2F(c, c), D2D1::Point2F(ex, ey), filBr.Get(), 0.95f);
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ex, ey), 1.3f, 1.3f), tipBr.Get());
    }
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), 3.2f, 3.2f), coreBr.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makePeachBlossomPetal(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 40;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        const float w = variant == 0 ? 7.5f : (variant == 1 ? 8.5f : 6.5f);
        sink->BeginFigure(D2D1::Point2F(c, c + 14.f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - w, c + 4.f), D2D1::Point2F(c - w * 0.9f, c - 7.f), D2D1::Point2F(c, c - 15.f)));
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + w * 0.9f, c - 7.f), D2D1::Point2F(c + w, c + 4.f), D2D1::Point2F(c, c + 14.f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xDB2777, 0.95f)}, {0.55f, rgb(0xF472B6, 0.95f)}, {1.f, rgb(0xFBCFE8, 0.92f)}};
        if (auto br = makeRadial(dc.Get(), c, c + 9.f, 14.f, 24.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

// E04 Sakura (Cherry Blossom): distinct deeply NOTCHED heart-cleft petal silhouette in pale blush pink.
ComPtr<ID2D1Bitmap1> EffectAssets::makeSakuraPetal(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 44;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        const float curl = (variant % 2 == 0) ? 1.f : -1.f;
        const float w = (variant < 2) ? 11.f : 9.f;
        // Characteristic Sakura apical notch at top center!
        sink->BeginFigure(D2D1::Point2F(c, c + 15.f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - w, c + 6.f), D2D1::Point2F(c - w * 1.15f, c - 12.f), D2D1::Point2F(c - 3.5f, c - 16.f)));
        sink->AddLine(D2D1::Point2F(c + curl * 0.5f, c - 10.f));  // Signature Sakura notch
        sink->AddLine(D2D1::Point2F(c + 3.5f, c - 16.f));
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + w * 1.15f, c - 12.f), D2D1::Point2F(c + w, c + 6.f), D2D1::Point2F(c, c + 15.f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xF9A8D4, 0.94f)}, {0.45f, rgb(0xFFC8DD, 0.95f)}, {1.f, rgb(0xFFF1F5, 0.94f)}};
        if (auto br = makeRadial(dc.Get(), c, c + 10.f, 16.f, 24.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

// E06 Autumn Leaves: 4 genuinely distinct botanical silhouettes (Maple, Oak, Ginkgo, Birch).
ComPtr<ID2D1Bitmap1> EffectAssets::makeAutumnLeaf(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 64;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    std::uint32_t colA = 0xEA580C, colB = 0xFACC15;
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        if (variant == 0) {
            // 5-lobed Maple leaf
            colA = 0xDC2626; colB = 0xF59E0B;
            const D2D1_POINT_2F pts[] = {
                {c, c + 18}, {c - 15, c + 12}, {c - 11, c + 4}, {c - 24, c - 2}, {c - 13, c - 8},
                {c - 16, c - 18}, {c - 6, c - 13}, {c, c - 27}, {c + 6, c - 13}, {c + 16, c - 18},
                {c + 13, c - 8}, {c + 24, c - 2}, {c + 11, c + 4}, {c + 15, c + 12}
            };
            sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLines(pts + 1, UINT32(std::size(pts) - 1));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        } else if (variant == 1) {
            // Fan-shaped Ginkgo leaf
            colA = 0xCA8A04; colB = 0xFDE047;
            sink->BeginFigure(D2D1::Point2F(c, c + 18.f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - 16.f, c + 4.f), D2D1::Point2F(c - 24.f, c - 14.f), D2D1::Point2F(c - 3.f, c - 20.f)));
            sink->AddLine(D2D1::Point2F(c, c - 11.f));
            sink->AddLine(D2D1::Point2F(c + 3.f, c - 20.f));
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + 24.f, c - 14.f), D2D1::Point2F(c + 16.f, c + 4.f), D2D1::Point2F(c, c + 18.f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        } else if (variant == 2) {
            // Scalloped Oak leaf
            colA = 0xB45309; colB = 0xEA580C;
            const D2D1_POINT_2F pts[] = {
                {c, c + 20}, {c - 10, c + 10}, {c - 6, c + 4}, {c - 16, c - 3}, {c - 8, c - 9},
                {c - 12, c - 18}, {c, c - 26}, {c + 12, c - 18}, {c + 8, c - 9}, {c + 16, c - 3},
                {c + 6, c + 4}, {c + 10, c + 10}
            };
            sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLines(pts + 1, UINT32(std::size(pts) - 1));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        } else {
            // Tapered Birch leaf
            colA = 0xD97706; colB = 0xFBBF24;
            sink->BeginFigure(D2D1::Point2F(c, c + 20.f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - 16.f, c + 6.f), D2D1::Point2F(c - 12.f, c - 12.f), D2D1::Point2F(c, c - 26.f)));
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + 12.f, c - 12.f), D2D1::Point2F(c + 16.f, c + 6.f), D2D1::Point2F(c, c + 20.f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(colA, 0.96f)}, {1.f, rgb(colB, 0.96f)}};
        if (auto br = makeRadial(dc.Get(), c, c + 8.f, 28.f, 34.f, stops, 2)) dc->FillGeometry(geo.Get(), br.Get());
        ComPtr<ID2D1SolidColorBrush> vein;
        dc->CreateSolidColorBrush(rgb(0x7C2D12, 0.55f), &vein);
        dc->DrawLine(D2D1::Point2F(c, c + 25.f), D2D1::Point2F(c, c - 16.f), vein.Get(), 1.3f);
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeRosePetal(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 40;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        const float w = 11.f + float(variant) * 1.2f;
        sink->BeginFigure(D2D1::Point2F(c, c + 12.f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - w, c + 6.f), D2D1::Point2F(c - w, c - 12.f), D2D1::Point2F(c, c - 14.f)));
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + w, c - 12.f), D2D1::Point2F(c + w, c + 6.f), D2D1::Point2F(c, c + 12.f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0x9F1239, 0.96f)}, {0.6f, rgb(0xE11D48, 0.95f)}, {1.f, rgb(0xFB7185, 0.92f)}};
        if (auto br = makeRadial(dc.Get(), c, c + 8.f, 16.f, 22.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeHeart() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 40;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        sink->BeginFigure(D2D1::Point2F(c, c + 13.f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c - 18.f, c + 1.f), D2D1::Point2F(c - 14.f, c - 16.f), D2D1::Point2F(c, c - 6.f)));
        sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c + 14.f, c - 16.f), D2D1::Point2F(c + 18.f, c + 1.f), D2D1::Point2F(c, c + 13.f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ComPtr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(rgb(0xFB7185, 0.92f), &br);
        dc->FillGeometry(geo.Get(), br.Get());
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeBubble() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 56;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f, r = 24.f;
    const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFFFFFF, 0.04f)}, {0.72f, rgb(0xA5F3FC, 0.14f)}, {0.92f, rgb(0xE0F2FE, 0.55f)}, {1.f, rgb(0xF0ABFC, 0.72f)}};
    if (auto br = makeRadial(dc.Get(), c, c, r, r, stops, 4))
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), r, r), br.Get());
    ComPtr<ID2D1SolidColorBrush> hi;
    dc->CreateSolidColorBrush(rgb(0xFFFFFF, 0.78f), &hi);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 8.f, c - 8.f), 5.5f, 3.2f), hi.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeTetLantern() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 64;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1SolidColorBrush> gold, darkRed;
    dc->CreateSolidColorBrush(rgb(0xFACC15, 0.98f), &gold);
    dc->CreateSolidColorBrush(rgb(0x991B1B, 0.85f), &darkRed);
    dc->DrawLine(D2D1::Point2F(c, 2.f), D2D1::Point2F(c, 12.f), gold.Get(), 2.f);
    const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFDE047, 0.95f)}, {0.45f, rgb(0xEF4444, 0.96f)}, {1.f, rgb(0xB91C1C, 0.96f)}};
    if (auto br = makeRadial(dc.Get(), c, 28.f, 18.f, 16.f, stops, 3))
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, 28.f), 17.f, 14.f), br.Get());
    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(c, 28.f), 9.f, 14.f), darkRed.Get(), 1.2f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c - 7.f, 11.f, c + 7.f, 15.f), 2.f, 2.f), gold.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c - 7.f, 41.f, c + 7.f, 45.f), 2.f, 2.f), gold.Get());
    dc->DrawLine(D2D1::Point2F(c, 45.f), D2D1::Point2F(c, 60.f), gold.Get(), 2.2f);
    dc->DrawLine(D2D1::Point2F(c - 3.f, 45.f), D2D1::Point2F(c - 4.f, 57.f), gold.Get(), 1.4f);
    dc->DrawLine(D2D1::Point2F(c + 3.f, 45.f), D2D1::Point2F(c + 4.f, 57.f), gold.Get(), 1.4f);
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeStarLantern() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 64;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    // Vietnamese Mid-Autumn 5-point star lantern (Den Ong Sao) inside bamboo ring.
    ComPtr<ID2D1SolidColorBrush> gold, rim;
    dc->CreateSolidColorBrush(rgb(0xFACC15, 0.98f), &gold);
    dc->CreateSolidColorBrush(rgb(0xF59E0B, 0.85f), &rim);
    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), 24.f, 24.f), rim.Get(), 2.f);
    ComPtr<ID2D1PathGeometry> geo;
    ComPtr<ID2D1GeometrySink> sink;
    factory_->CreatePathGeometry(&geo);
    if (geo && SUCCEEDED(geo->Open(&sink))) {
        D2D1_POINT_2F pts[10];
        for (int i = 0; i < 10; ++i) {
            const float a = -kPiF * 0.5f + float(i) * kPiF / 5.f;
            const float r = (i % 2 == 0) ? 23.f : 9.5f;
            pts[i] = D2D1::Point2F(c + std::cos(a) * r, c + std::sin(a) * r);
        }
        sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(pts + 1, 9);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFEF08A, 0.98f)}, {0.6f, rgb(0xEF4444, 0.92f)}, {1.f, rgb(0xDC2626, 0.92f)}};
        if (auto br = makeRadial(dc.Get(), c, c, 24.f, 24.f, stops, 3)) dc->FillGeometry(geo.Get(), br.Get());
        dc->DrawGeometry(geo.Get(), gold.Get(), 1.5f);
    }
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makePumpkin() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 48;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1SolidColorBrush> org, dark, stem, glow;
    dc->CreateSolidColorBrush(rgb(0xEA580C, 0.96f), &org);
    dc->CreateSolidColorBrush(rgb(0xC2410C, 0.95f), &dark);
    dc->CreateSolidColorBrush(rgb(0x4D7C0F, 0.96f), &stem);
    dc->CreateSolidColorBrush(rgb(0xFEF08A, 0.95f), &glow);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 7.f, c + 4.f), 11.f, 13.f), dark.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 7.f, c + 4.f), 11.f, 13.f), dark.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c + 4.f), 12.f, 14.f), org.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c - 2.5f, c - 15.f, c + 2.5f, c - 7.f), 1.5f, 1.5f), stem.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 5.f, c + 1.f), 2.5f, 2.5f), glow.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 5.f, c + 1.f), 2.5f, 2.5f), glow.Get());
    dc->DrawLine(D2D1::Point2F(c - 6.f, c + 9.f), D2D1::Point2F(c + 6.f, c + 9.f), glow.Get(), 2.f);
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makePetSprite(bool isCat) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 48;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    ComPtr<ID2D1SolidColorBrush> fur, accent, eye;
    dc->CreateSolidColorBrush(isCat ? rgb(0xF59E0B, 0.96f) : rgb(0xA16207, 0.96f), &fur);
    dc->CreateSolidColorBrush(isCat ? rgb(0xFEF3C7, 0.95f) : rgb(0xFDE68A, 0.95f), &accent);
    dc->CreateSolidColorBrush(rgb(0x1E293B, 1.f), &eye);
    // Body + head + ears + tail resting cleanly at y = 44 (ledge baseline).
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(10.f, 26.f, 32.f, 42.f), 7.f, 7.f), fur.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(32.f, 24.f), 9.f, 8.f), fur.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(34.f, 26.f), 4.f, 3.f), accent.Get());
    if (isCat) {
        ComPtr<ID2D1PathGeometry> ear;
        ComPtr<ID2D1GeometrySink> s;
        factory_->CreatePathGeometry(&ear);
        if (ear && SUCCEEDED(ear->Open(&s))) {
            s->BeginFigure(D2D1::Point2F(26.f, 18.f), D2D1_FIGURE_BEGIN_FILLED);
            s->AddLine(D2D1::Point2F(29.f, 10.f)); s->AddLine(D2D1::Point2F(33.f, 17.f));
            s->EndFigure(D2D1_FIGURE_END_CLOSED);
            s->BeginFigure(D2D1::Point2F(33.f, 17.f), D2D1_FIGURE_BEGIN_FILLED);
            s->AddLine(D2D1::Point2F(37.f, 10.f)); s->AddLine(D2D1::Point2F(39.f, 19.f));
            s->EndFigure(D2D1_FIGURE_END_CLOSED);
            s->Close();
            dc->FillGeometry(ear.Get(), fur.Get());
        }
    } else {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(26.f, 23.f), 3.5f, 6.f), eye.Get());
    }
    dc->DrawLine(D2D1::Point2F(11.f, 31.f), D2D1::Point2F(5.f, 20.f), fur.Get(), 3.f);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(35.f, 22.f), 1.6f, 1.6f), eye.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(13.f, 39.f, 18.f, 45.f), 2.f, 2.f), fur.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(26.f, 39.f, 31.f, 45.f), 2.f, 2.f), fur.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeButterfly(int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 44;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1SolidColorBrush> w1, w2, body;
    dc->CreateSolidColorBrush(variant == 0 ? rgb(0x38BDF8, 0.92f) : rgb(0xF59E0B, 0.92f), &w1);
    dc->CreateSolidColorBrush(variant == 0 ? rgb(0x818CF8, 0.88f) : rgb(0xF43F5E, 0.88f), &w2);
    dc->CreateSolidColorBrush(rgb(0x1E293B, 0.95f), &body);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 9.f, c - 4.f), 9.f, 7.f), w1.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 9.f, c - 4.f), 9.f, 7.f), w1.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 7.f, c + 6.f), 6.f, 5.f), w2.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 7.f, c + 6.f), 6.f, 5.f), w2.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c - 1.8f, c - 10.f, c + 1.8f, c + 11.f), 1.5f, 1.5f), body.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makePenguin() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 44;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1SolidColorBrush> blk, wht, org;
    dc->CreateSolidColorBrush(rgb(0x1E293B, 0.96f), &blk);
    dc->CreateSolidColorBrush(rgb(0xF8FAFC, 0.96f), &wht);
    dc->CreateSolidColorBrush(rgb(0xF97316, 0.98f), &org);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c + 4.f), 10.f, 14.f), blk.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 1.f, c + 6.f), 6.5f, 10.f), wht.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c - 9.f), 7.f, 7.f), blk.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 6.f, c - 9.f), 3.f, 1.8f), org.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 2.f, c - 11.f), 1.3f, 1.3f), wht.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeSnowman() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 44;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    ComPtr<ID2D1SolidColorBrush> wht, red, org, blk;
    dc->CreateSolidColorBrush(rgb(0xF8FAFC, 0.96f), &wht);
    dc->CreateSolidColorBrush(rgb(0xDC2626, 0.96f), &red);
    dc->CreateSolidColorBrush(rgb(0xF97316, 0.98f), &org);
    dc->CreateSolidColorBrush(rgb(0x0F172A, 0.96f), &blk);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c + 9.f), 10.f, 9.f), wht.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c - 4.f), 7.f, 6.5f), wht.Get());
    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(c - 7.f, c + 0.f, c + 7.f, c + 3.f), 1.5f, 1.5f), red.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 5.f, c - 4.f), 3.f, 1.4f), org.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c - 2.f, c - 6.f), 1.2f, 1.2f), blk.Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c + 2.f, c - 6.f), 1.2f, 1.2f), blk.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeGlowOrb() {
    ComPtr<ID2D1DeviceContext> dc;
    constexpr UINT sz = 48;
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const float c = sz * 0.5f;
    const D2D1_GRADIENT_STOP stops[] = {{0.f, rgb(0xFFFFFF, 1.0f)}, {0.35f, rgb(0xFFFFFF, 0.65f)}, {1.f, rgb(0xFFFFFF, 0.0f)}};
    if (auto br = makeRadial(dc.Get(), c, c, c - 1.f, c - 1.f, stops, 3))
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c, c), c - 1.f, c - 1.f), br.Get());
    dc->EndDraw();
    dc->SetTarget(nullptr);
    return bmp;
}

ComPtr<ID2D1Bitmap1> EffectAssets::makeThemed(SpriteKind k, int variant) {
    ComPtr<ID2D1DeviceContext> dc;
    const UINT sz = spriteArtSize(k);
    auto bmp = createOffscreen(sz, dc);
    if (!bmp) return nullptr;
    const bool painted = paintSpriteArtA(dc.Get(), factory_.Get(), k, variant, float(sz)) ||
                         paintSpriteArtB(dc.Get(), factory_.Get(), k, variant, float(sz));
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    const HRESULT hr = dc->EndDraw();
    dc->SetTarget(nullptr);
    if (!painted || FAILED(hr)) return nullptr;
    return bmp;
}

bool EffectAssets::init(ID2D1Device* d2dDevice, ID2D1Factory1* factory) {
    reset();
    if (!d2dDevice || !factory) return false;
    d2d_ = d2dDevice;
    factory_ = factory;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_));

    for (int i = 0; i < 3; ++i) {
        snow_[i] = makeSnowflake(i);
        maiWhole_[i] = makeGoldenMaiWhole(i);
        maiPetal_[i] = makeGoldenMaiPetal(i);
        peachWhole_[i] = makePeachBlossomWhole(i);
        peachPetal_[i] = makePeachBlossomPetal(i);
        rosePetal_[i] = makeRosePetal(i);
    }
    for (int i = 0; i < 4; ++i) {
        sakuraPetal_[i] = makeSakuraPetal(i);
        autumnLeaf_[i] = makeAutumnLeaf(i);
    }
    for (int i = 0; i < 2; ++i) butterfly_[i] = makeButterfly(i);
    heart_ = makeHeart();
    bubble_ = makeBubble();
    tetLantern_ = makeTetLantern();
    starLantern_ = makeStarLantern();
    pumpkin_ = makePumpkin();
    petCat_ = makePetSprite(true);
    petDog_ = makePetSprite(false);
    penguin_ = makePenguin();
    snowman_ = makeSnowman();
    glowOrb_ = makeGlowOrb();
    for (int k = int(SpriteKind::LuckyEnvelope); k < kSpriteKindCount; ++k) {
        if (SpriteKind(k) == SpriteKind::FireworkSpark) continue;  // the glow orb, tinted per particle
        const int n = spriteVariantCount(SpriteKind(k));
        themed_[k].resize(std::size_t(n));
        for (int v = 0; v < n; ++v) themed_[k][v] = makeThemed(SpriteKind(k), v);
    }

    ready_ = snow_[0] && maiWhole_[0] && peachWhole_[0] && sakuraPetal_[0] && autumnLeaf_[0];
    if (ready_) buildAtlas();
    return ready_;
}

void EffectAssets::buildAtlas() {
    std::vector<ID2D1Bitmap1*> all;
    for (auto* arr : {&snow_, &maiWhole_, &maiPetal_, &peachWhole_, &peachPetal_, &rosePetal_})
        for (auto& b : *arr) all.push_back(b.Get());
    for (auto* arr : {&sakuraPetal_, &autumnLeaf_})
        for (auto& b : *arr) all.push_back(b.Get());
    for (auto& b : butterfly_) all.push_back(b.Get());
    for (ID2D1Bitmap1* b : {heart_.Get(), bubble_.Get(), tetLantern_.Get(), starLantern_.Get(), pumpkin_.Get(), petCat_.Get(),
                            petDog_.Get(), penguin_.Get(), snowman_.Get(), glowOrb_.Get()})
        all.push_back(b);
    // Tallest first keeps the shelves tight; the big backdrops and stickers go in their own rows.
    std::vector<ID2D1Bitmap1*> themed;
    for (const auto& kind : themed_)
        for (const auto& b : kind) if (b) themed.push_back(b.Get());
    std::stable_sort(themed.begin(), themed.end(), [](ID2D1Bitmap1* a, ID2D1Bitmap1* b) {
        return a->GetPixelSize().height > b->GetPixelSize().height;
    });
    all.insert(all.end(), themed.begin(), themed.end());

    // Shelf packing; a 2 px transparent gutter keeps linear filtering from pulling in a neighbour's pixels.
    constexpr UINT kWidth = 1024, kGutter = 2;
    UINT x = kGutter, y = kGutter, rowH = 0;
    std::vector<std::pair<ID2D1Bitmap1*, D2D1_RECT_U>> placed;
    for (ID2D1Bitmap1* b : all) {
        if (!b) continue;
        const D2D1_SIZE_U s = b->GetPixelSize();
        if (x + s.width + kGutter > kWidth) { x = kGutter; y += rowH + kGutter; rowH = 0; }
        placed.push_back({b, D2D1::RectU(x, y, x + s.width, y + s.height)});
        x += s.width + kGutter;
        rowH = std::max(rowH, s.height);
    }
    ComPtr<ID2D1DeviceContext> dc;
    ComPtr<ID2D1Bitmap1> atlas;
    const auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                               D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(d2d_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc)) ||
        FAILED(dc->CreateBitmap(D2D1::SizeU(kWidth, y + rowH + kGutter), nullptr, 0, props, &atlas))) {
        log::write("effects: sprite atlas not created, sprites are drawn one by one");
        return;
    }
    dc->SetTarget(atlas.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    dc->EndDraw();
    dc->SetTarget(nullptr);
    for (const auto& [b, r] : placed) {
        const D2D1_POINT_2U at = D2D1::Point2U(r.left, r.top);
        if (FAILED(atlas->CopyFromBitmap(&at, b, nullptr))) return;
    }
    atlas_ = std::move(atlas);
    for (const auto& [b, r] : placed) atlasRects_[b] = r;
}

bool EffectAssets::atlasRect(const ID2D1Bitmap1* sprite, D2D1_RECT_U& out) const {
    const auto it = atlasRects_.find(sprite);
    if (!atlas_ || it == atlasRects_.end()) return false;
    out = it->second;
    return true;
}

ID2D1SpriteBatch* EffectAssets::spriteBatch(ID2D1DeviceContext3* dc) {
    if (!spriteBatch_ && dc) dc->CreateSpriteBatch(&spriteBatch_);
    return spriteBatch_.Get();
}

void EffectAssets::reset() {
    ready_ = false;
    for (auto& b : snow_) b.Reset();
    for (auto& b : maiWhole_) b.Reset();
    for (auto& b : maiPetal_) b.Reset();
    for (auto& b : peachWhole_) b.Reset();
    for (auto& b : peachPetal_) b.Reset();
    for (auto& b : sakuraPetal_) b.Reset();
    for (auto& b : autumnLeaf_) b.Reset();
    for (auto& b : rosePetal_) b.Reset();
    for (auto& b : butterfly_) b.Reset();
    heart_.Reset(); bubble_.Reset(); tetLantern_.Reset(); starLantern_.Reset(); pumpkin_.Reset();
    petCat_.Reset(); petDog_.Reset(); penguin_.Reset(); snowman_.Reset(); glowOrb_.Reset();
    for (auto& kind : themed_) kind.clear();
    customCache_.clear();
    spriteBatch_.Reset();
    atlasRects_.clear();
    atlas_.Reset();
    wic_.Reset();
    factory_.Reset();
    d2d_.Reset();
}

ID2D1Bitmap1* EffectAssets::spriteFor(SpriteKind kind, std::uint8_t variant) const {
    if (!ready_) return nullptr;
    switch (kind) {
    case SpriteKind::Snowflake: return snow_[variant % 3].Get();
    case SpriteKind::GoldenMaiWhole: return maiWhole_[variant % 3].Get();
    case SpriteKind::GoldenMaiPetal: return maiPetal_[variant % 3].Get();
    case SpriteKind::PeachBlossomWhole: return peachWhole_[variant % 3].Get();
    case SpriteKind::PeachBlossomPetal: return peachPetal_[variant % 3].Get();
    case SpriteKind::SakuraPetal: return sakuraPetal_[variant % 4].Get();
    case SpriteKind::AutumnLeaf: return autumnLeaf_[variant % 4].Get();
    case SpriteKind::RosePetal: return rosePetal_[variant % 3].Get();
    case SpriteKind::Heart: return heart_.Get();
    case SpriteKind::Bubble: return bubble_.Get();
    case SpriteKind::TetLantern: return tetLantern_.Get();
    case SpriteKind::StarLantern: return starLantern_.Get();
    case SpriteKind::Pumpkin: return pumpkin_.Get();
    case SpriteKind::PetCat: return petCat_.Get();
    case SpriteKind::PetDog: return petDog_.Get();
    case SpriteKind::Butterfly: return butterfly_[variant % 2].Get();
    case SpriteKind::Penguin: return penguin_.Get();
    case SpriteKind::Snowman: return snowman_.Get();
    default: {
        const int k = int(kind);
        if (k >= int(SpriteKind::LuckyEnvelope) && k < kSpriteKindCount && !themed_[k].empty()) {
            ID2D1Bitmap1* b = themed_[k][variant % themed_[k].size()].Get();
            if (b) return b;
        }
        return glowOrb_.Get();
    }
    }
}

ID2D1Bitmap1* EffectAssets::customSprite(const std::string& assetId) {
    if (!ready_ || !wic_ || !isSafeManagedAssetId(assetId)) return nullptr;
    if (auto it = customCache_.find(assetId); it != customCache_.end()) return it->second.Get();
    if (customCache_.size() >= 16) return nullptr;  // Bounded atlas cache (STD-03)

    std::wstring wide(assetId.begin(), assetId.end());
    const std::wstring path = managedAssetsDir() + L"\\" + wide + L".png";
    ComPtr<IWICBitmapDecoder> dec;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(wic_->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) ||
        FAILED(dec->GetFrame(0, &frame))) return nullptr;
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0 || w > kMaxCustomDim || h > kMaxCustomDim) return nullptr;
    ComPtr<IWICFormatConverter> conv;
    ComPtr<ID2D1DeviceContext> dc;
    ComPtr<ID2D1Bitmap1> bmp;
    if (FAILED(wic_->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(d2d_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc)) ||
        FAILED(dc->CreateBitmapFromWicBitmap(conv.Get(), nullptr, &bmp))) return nullptr;
    customCache_[assetId] = bmp;
    return bmp.Get();
}

ManagedAssetResult EffectAssets::importCustomTexture(const std::wstring& sourceFile) {
    ManagedAssetResult res;
    if (sourceFile.empty()) { res.error = "Empty file path"; return res; }
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(sourceFile.c_str(), GetFileExInfoStandard, &fad)) {
        res.error = "Cannot access source file";
        return res;
    }
    if (fad.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) {
        res.error = "Directories and symlinks are rejected";
        return res;
    }
    const std::uint64_t bytes = (std::uint64_t(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
    if (bytes == 0 || bytes > kMaxEncodedBytes) {
        res.error = "File size must be between 1 byte and 2 MiB";
        return res;
    }

    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        res.error = "WIC unavailable";
        return res;
    }
    ComPtr<IWICBitmapDecoder> dec;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(wic->CreateDecoderFromFilename(sourceFile.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) ||
        FAILED(dec->GetFrame(0, &frame))) {
        res.error = "Unsupported or corrupted raster image";
        return res;
    }
    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0 || w > kMaxCustomDim || h > kMaxCustomDim || std::uint64_t(w) * std::uint64_t(h) * 4u > 2u * 1024u * 1024u) {
        res.error = "Image dimensions exceed safe 512x512 cap";
        return res;
    }
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
        res.error = "Cannot convert image to premultiplied BGRA";
        return res;
    }
    std::vector<BYTE> pixels(std::size_t(w) * std::size_t(h) * 4u);
    if (FAILED(conv->CopyPixels(nullptr, w * 4u, UINT(pixels.size()), pixels.data()))) {
        res.error = "Pixel decode failed";
        return res;
    }

    // FNV-1a content ID hash so managed filenames never contain user paths (STD-03, SEC-01).
    std::uint64_t hash = 14695981039346656037ull;
    for (BYTE b : pixels) { hash ^= b; hash *= 1099511628211ull; }
    char idBuf[32];
    std::snprintf(idBuf, sizeof idBuf, "tex_%016llx", static_cast<unsigned long long>(hash));
    res.assetId = idBuf;

    const std::wstring dir = managedAssetsDir();
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring dst = dir + L"\\" + std::wstring(res.assetId.begin(), res.assetId.end()) + L".png";
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> enc;
    ComPtr<IWICBitmapFrameEncode> outFrame;
    if (FAILED(wic->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(dst.c_str(), GENERIC_WRITE)) ||
        FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) || FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(enc->CreateNewFrame(&outFrame, nullptr)) || FAILED(outFrame->Initialize(nullptr)) ||
        FAILED(outFrame->SetSize(w, h))) {
        res.error = "Failed to write managed PNG";
        return res;
    }
    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppPBGRA;
    outFrame->SetPixelFormat(&fmt);
    if (FAILED(outFrame->WritePixels(h, w * 4u, UINT(pixels.size()), pixels.data())) ||
        FAILED(outFrame->Commit()) || FAILED(enc->Commit())) {
        res.error = "Failed to finalize managed PNG";
        return res;
    }
    res.ok = true;
    return res;
}

}  // namespace mc::effects
