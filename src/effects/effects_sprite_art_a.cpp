#include "effects/effects_sprite_art.h"

#include <algorithm>
#include <cmath>

namespace mc::effects {

using Microsoft::WRL::ComPtr;
using namespace art;

namespace {

constexpr float kPi = 3.14159265358979f;
using Stop = std::pair<float, D2D1_COLOR_F>;
using M = D2D1::Matrix3x2F;

D2D1_POINT_2F P(float x, float y) { return D2D1::Point2F(x, y); }
Stop G(float p, std::uint32_t hex, float a = 1.f) { return {p, rgb(hex, a)}; }

// Small fluent wrapper over ID2D1GeometrySink. Coordinates are in the 100 x 100 design space.
class Pb {
public:
    Pb(ID2D1Factory1* f, D2D1_FILL_MODE fm) {
        if (SUCCEEDED(f->CreatePathGeometry(&geo_)) && SUCCEEDED(geo_->Open(&sink_))) sink_->SetFillMode(fm);
        else sink_.Reset();
    }
    Pb& m(float x, float y, bool filled = true) {
        if (!sink_) return *this;
        if (open_) sink_->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink_->BeginFigure(P(x, y), filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
        open_ = true;
        return *this;
    }
    Pb& l(float x, float y) {
        if (sink_) sink_->AddLine(P(x, y));
        return *this;
    }
    Pb& c(float x1, float y1, float x2, float y2, float x, float y) {
        if (sink_) sink_->AddBezier(D2D1::BezierSegment(P(x1, y1), P(x2, y2), P(x, y)));
        return *this;
    }
    Pb& q(float x1, float y1, float x, float y) {
        if (sink_) sink_->AddQuadraticBezier(D2D1::QuadraticBezierSegment(P(x1, y1), P(x, y)));
        return *this;
    }
    Pb& a(float x, float y, float rx, float ry, bool cw = true, bool large = false) {
        if (sink_)
            sink_->AddArc(D2D1::ArcSegment(P(x, y), D2D1::SizeF(rx, ry), 0.f,
                                           cw ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                                           large ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        return *this;
    }
    Pb& z() {
        if (sink_ && open_) sink_->EndFigure(D2D1_FIGURE_END_CLOSED);
        open_ = false;
        return *this;
    }
    Pb& end() {  // leave the figure open (for strokes)
        if (sink_ && open_) sink_->EndFigure(D2D1_FIGURE_END_OPEN);
        open_ = false;
        return *this;
    }
    ComPtr<ID2D1PathGeometry> done() {
        if (!sink_) return nullptr;
        if (open_) sink_->EndFigure(D2D1_FIGURE_END_CLOSED);
        open_ = false;
        return SUCCEEDED(sink_->Close()) ? geo_ : nullptr;
    }

private:
    ComPtr<ID2D1PathGeometry> geo_;
    ComPtr<ID2D1GeometrySink> sink_;
    bool open_ = false;
};

// Drawing context: everything is designed in a 100 x 100 space scaled to the bitmap.
struct Art {
    ID2D1DeviceContext* dc;
    ID2D1Factory1* f;
    M base;
    ComPtr<ID2D1StrokeStyle> round;

    void xf(const M& m) const { dc->SetTransform(m * base); }
    void at() const { dc->SetTransform(base); }
    Pb path(D2D1_FILL_MODE fm = D2D1_FILL_MODE_WINDING) const { return Pb(f, fm); }
    ComPtr<ID2D1SolidColorBrush> c(std::uint32_t hex, float al = 1.f) const { return solid(dc, hex, al); }
    ComPtr<ID2D1LinearGradientBrush> lin(float x0, float y0, float x1, float y1, std::initializer_list<Stop> s) const {
        return linear(dc, P(x0, y0), P(x1, y1), s);
    }
    ComPtr<ID2D1RadialGradientBrush> rad(float cx, float cy, float rx, float ry, std::initializer_list<Stop> s, float ox = 0.f,
                                         float oy = 0.f) const {
        return radial(dc, P(cx, cy), rx, ry, s, P(ox, oy));
    }
    void fill(ID2D1Geometry* g, ID2D1Brush* b) const {
        if (g && b) dc->FillGeometry(g, b);
    }
    void draw(ID2D1Geometry* g, ID2D1Brush* b, float w) const {
        if (g && b) dc->DrawGeometry(g, b, w, round.Get());
    }
    void ell(float cx, float cy, float rx, float ry, ID2D1Brush* b) const {
        if (b) dc->FillEllipse(D2D1::Ellipse(P(cx, cy), rx, ry), b);
    }
    void ellLine(float cx, float cy, float rx, float ry, ID2D1Brush* b, float w) const {
        if (b) dc->DrawEllipse(D2D1::Ellipse(P(cx, cy), rx, ry), b, w);
    }
    void rr(float l, float t, float r, float b, float rad, ID2D1Brush* br) const {
        if (br) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rad, rad), br);
    }
    void rect(float l, float t, float r, float b, ID2D1Brush* br) const {
        if (br) dc->FillRectangle(D2D1::RectF(l, t, r, b), br);
    }
    void line(float x0, float y0, float x1, float y1, ID2D1Brush* b, float w) const {
        if (b) dc->DrawLine(P(x0, y0), P(x1, y1), b, w, round.Get());
    }
    ComPtr<ID2D1EllipseGeometry> eg(float cx, float cy, float rx, float ry) const {
        ComPtr<ID2D1EllipseGeometry> g;
        f->CreateEllipseGeometry(D2D1::Ellipse(P(cx, cy), rx, ry), &g);
        return g;
    }
    ComPtr<ID2D1RoundedRectangleGeometry> rg(float l, float t, float r, float b, float rad) const {
        ComPtr<ID2D1RoundedRectangleGeometry> g;
        f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rad, rad), &g);
        return g;
    }
    // Soft drop shadow: the shape offset down, with a feathered edge.
    void shadow(ID2D1Geometry* g, float dy = 2.f, float al = .28f) const {
        if (!g) return;
        M cur;
        dc->GetTransform(&cur);
        dc->SetTransform(M::Translation(dy * .25f, dy) * cur);
        draw(g, c(0x000000, al * .35f).Get(), 3.2f);
        fill(g, c(0x000000, al * .6f).Get());
        dc->SetTransform(cur);
    }
    void glow(float cx, float cy, float rx, float ry, std::uint32_t hex, float al) const {
        ell(cx, cy, rx, ry, rad(cx, cy, rx, ry, {G(0.f, hex, al), G(.4f, hex, al * .45f), G(1.f, hex, 0.f)}).Get());
    }
    void clip(ID2D1Geometry* g) const { dc->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), g), nullptr); }
    void unclip() const { dc->PopLayer(); }
};

// ---------- shared shapes ----------

void plumBlossom(const Art& a, float cx, float cy, float r, std::uint32_t petal, std::uint32_t centre, float al = 1.f) {
    auto pb = a.c(petal, al);
    for (int i = 0; i < 5; ++i) {
        const float t = -kPi * .5f + float(i) * 2.f * kPi / 5.f;
        a.ell(cx + std::cos(t) * r * .52f, cy + std::sin(t) * r * .52f, r * .46f, r * .46f, pb.Get());
    }
    a.ell(cx, cy, r * .28f, r * .28f, a.c(centre, al).Get());
}

ComPtr<ID2D1PathGeometry> dropShape(const Art& a, float cx, float top, float bottom, float w) {
    const float h = bottom - top, hw = w * .5f;
    return a.path()
        .m(cx, top)
        .c(cx + hw * .3f, top + h * .3f, cx + hw, top + h * .45f, cx + hw, top + h * .7f)
        .c(cx + hw, top + h * .88f, cx + hw * .55f, bottom, cx, bottom)
        .c(cx - hw * .55f, bottom, cx - hw, top + h * .88f, cx - hw, top + h * .7f)
        .c(cx - hw, top + h * .45f, cx - hw * .3f, top + h * .3f, cx, top)
        .z()
        .done();
}

void flame(const Art& a, float cx, float top, float bottom, float w, bool withGlow = true) {
    const float h = bottom - top;
    if (withGlow) a.glow(cx, top + h * .62f, w * 2.4f, h * 1.15f, 0xFFB000, .4f);
    auto outer = dropShape(a, cx, top, bottom, w);
    a.fill(outer.Get(), a.lin(cx, top, cx, bottom, {G(0.f, 0xFF5A00, .9f), G(.4f, 0xFF9A1A), G(1.f, 0xFFE27A)}).Get());
    auto inner = dropShape(a, cx, top + h * .4f, bottom - h * .05f, w * .52f);
    a.fill(inner.Get(), a.lin(cx, top + h * .4f, cx, bottom, {G(0.f, 0xFFF1A8), G(1.f, 0xFFFFFF)}).Get());
}

// Heart in the box (cx +- w/2, cy +- h/2), point down.
ComPtr<ID2D1PathGeometry> heart(const Art& a, float cx, float cy, float w, float h) {
    const auto X = [&](float x) { return cx + (x - 50.f) * w / 84.f; };
    const auto Y = [&](float y) { return cy + (y - 50.f) * h / 80.f; };
    return a.path()
        .m(X(50), Y(90))
        .c(X(30), Y(74), X(8), Y(58), X(8), Y(36))
        .c(X(8), Y(20), X(20), Y(10), X(33), Y(10))
        .c(X(41), Y(10), X(47), Y(14), X(50), Y(21))
        .c(X(53), Y(14), X(59), Y(10), X(67), Y(10))
        .c(X(80), Y(10), X(92), Y(20), X(92), Y(36))
        .c(X(92), Y(58), X(70), Y(74), X(50), Y(90))
        .z()
        .done();
}

// Four-point sparkle.
void sparkle(const Art& a, float cx, float cy, float r, float al = .95f) {
    auto g = a.path()
                 .m(cx, cy - r)
                 .q(cx + r * .12f, cy - r * .12f, cx + r, cy)
                 .q(cx + r * .12f, cy + r * .12f, cx, cy + r)
                 .q(cx - r * .12f, cy + r * .12f, cx - r, cy)
                 .q(cx - r * .12f, cy - r * .12f, cx, cy - r)
                 .z()
                 .done();
    a.fill(g.Get(), a.c(0xFFFFFF, al).Get());
}

// ---------- falling items ----------

void luckyEnvelope(const Art& a) {
    auto body = a.rg(21, 6, 79, 94, 7);
    a.shadow(body.Get(), 2.5f);
    a.fill(body.Get(), a.lin(21, 6, 79, 94, {G(0, 0xF4473E), G(.55f, 0xD81E22), G(1, 0xA80F17)}).Get());
    // Gold border and blossoms on the lower panel.
    auto gold = a.lin(30, 50, 70, 90, {G(0, 0xFFE58A), G(.5f, 0xF2B636), G(1, 0xC98A12)});
    a.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(26.5f, 50, 73.5f, 88.5f), 4, 4), gold.Get(), 1.4f);
    plumBlossom(a, 36, 76, 7.5f, 0xF6C445, 0xB3121B);
    plumBlossom(a, 64, 76, 7.5f, 0xF6C445, 0xB3121B);
    plumBlossom(a, 50, 68, 5.f, 0xF6C445, 0xB3121B, .9f);
    a.line(30, 84, 70, 84, a.c(0xF2B636, .8f).Get(), 1.1f);
    // Flap.
    auto flap = a.path().m(21, 14).q(21, 6, 29, 6).l(71, 6).q(79, 6, 79, 14).l(79, 22).c(68, 34, 60, 40, 50, 42)
                    .c(40, 40, 32, 34, 21, 22).z().done();
    a.shadow(flap.Get(), 2.f, .35f);
    a.fill(flap.Get(), a.lin(50, 6, 50, 42, {G(0, 0xF0473F), G(1, 0xC21A20)}).Get());
    a.draw(flap.Get(), a.c(0xF5C04A, .55f).Get(), .9f);
    // Gold medallion.
    a.ell(50.6f, 43.4f, 11.f, 11.f, a.c(0x6E0A0E, .35f).Get());
    a.ell(50, 42, 11.f, 11.f, gold.Get());
    a.ell(50, 42, 11.f, 11.f, a.rad(50, 42, 11, 11, {G(0, 0xFFF3B8), G(.6f, 0xF5C445), G(1, 0xC98A12)}, -3, -4).Get());
    a.ellLine(50, 42, 8.3f, 8.3f, a.c(0xB07A10, .8f).Get(), .9f);
    for (int i = 0; i < 4; ++i) {
        a.xf(M::Rotation(45.f + 90.f * float(i), P(50, 42)));
        a.ell(50, 38.2f, 2.f, 3.6f, a.c(0xC0161D).Get());
    }
    a.at();
    a.ell(50, 42, 1.7f, 1.7f, a.c(0xFFF3B8).Get());
    // Sheen and rim.
    a.fill(body.Get(), a.lin(21, 0, 50, 0, {G(0, 0xFFFFFF, .22f), G(.35f, 0xFFFFFF, .06f), G(1, 0xFFFFFF, 0)}).Get());
    a.draw(body.Get(), a.c(0x6E0A0E, .55f).Get(), 1.2f);
}

void lotusPetal(const Art& a) {
    auto g = a.path().m(50, 5).c(64, 20, 82, 46, 79, 68).c(77, 86, 64, 95, 50, 95).c(36, 95, 23, 86, 21, 68)
                 .c(18, 46, 36, 20, 50, 5).z().done();
    a.shadow(g.Get(), 2.5f, .22f);
    a.fill(g.Get(), a.lin(50, 95, 50, 5, {G(0, 0xFFF4F8), G(.45f, 0xFBB8D0), G(1, 0xE84F88)}).Get());
    // Veins fanning from the base.
    auto vein = a.c(0xFFFFFF, .45f);
    auto veins = a.path()
                     .m(50, 92, false).q(48, 50, 50, 10).end()
                     .m(48, 92, false).q(34, 64, 36, 30).end()
                     .m(52, 92, false).q(66, 64, 64, 30).end()
                     .m(45, 92, false).q(28, 76, 27, 56).end()
                     .m(55, 92, false).q(72, 76, 73, 56).end()
                     .done();
    a.draw(veins.Get(), vein.Get(), .9f);
    a.draw(veins.Get(), a.c(0xD0457A, .12f).Get(), 2.2f);
    // Cupped light from the left.
    a.fill(g.Get(), a.lin(21, 0, 79, 0, {G(0, 0xFFFFFF, .3f), G(.45f, 0xFFFFFF, 0), G(1, 0x9C1A4E, .18f)}).Get());
    a.draw(g.Get(), a.c(0xB8235A, .5f).Get(), 1.2f);
}

void bambooLeaf(const Art& a) {
    a.xf(M::Rotation(38.f, P(50, 50)));
    auto g = a.path().m(50, 2).c(57, 16, 63, 32, 62, 48).c(61, 64, 56, 78, 50, 88).c(44, 78, 39, 64, 38, 48)
                 .c(37, 32, 43, 16, 50, 2).z().done();
    a.line(50, 86, 50, 97, a.c(0x6B7F2A).Get(), 2.4f);
    a.shadow(g.Get(), 2.f, .25f);
    a.fill(g.Get(), a.lin(38, 0, 62, 0, {G(0, 0xA5D46A), G(.5f, 0x7CB342), G(1, 0x4E7F23)}).Get());
    a.fill(g.Get(), a.lin(0, 2, 0, 88, {G(0, 0xD7F0A8, .35f), G(.5f, 0xFFFFFF, 0), G(1, 0x2F5512, .25f)}).Get());
    auto veins = a.path()
                     .m(45, 80, false).q(42, 48, 47, 12).end()
                     .m(55, 80, false).q(58, 48, 53, 12).end()
                     .m(42, 70, false).q(39, 48, 44, 22).end()
                     .m(58, 70, false).q(61, 48, 56, 22).end()
                     .done();
    a.draw(veins.Get(), a.c(0x2F5512, .22f).Get(), .7f);
    a.line(50, 6, 50, 88, a.c(0xE6F5C9, .75f).Get(), 1.1f);
    a.draw(g.Get(), a.c(0x2E5214, .55f).Get(), 1.1f);
    a.at();
}

void clover(const Art& a) {
    auto stem = a.path().m(50, 50, false).q(66, 68, 84, 92).end().done();
    a.draw(stem.Get(), a.c(0x2E6B22).Get(), 4.f);
    a.draw(stem.Get(), a.c(0x5DA544).Get(), 2.4f);
    auto leaf = a.path().m(50, 50).c(38, 44, 25, 36, 26, 24).c(27, 13, 40, 10, 50, 19).c(60, 10, 73, 13, 74, 24)
                    .c(75, 36, 62, 44, 50, 50).z().done();
    auto fillB = a.lin(50, 50, 50, 10, {G(0, 0x2F7D32), G(.6f, 0x5DB548), G(1, 0x8BD46A)});
    auto mark = a.path().m(42, 30, false).q(50, 37, 58, 30).end().done();
    for (int i = 0; i < 4; ++i) {
        a.xf(M::Rotation(90.f * float(i), P(50, 50)));
        a.shadow(leaf.Get(), 1.8f, .22f);
    }
    for (int i = 0; i < 4; ++i) {
        a.xf(M::Rotation(90.f * float(i), P(50, 50)));
        a.fill(leaf.Get(), fillB.Get());
        a.fill(leaf.Get(), a.lin(26, 0, 74, 0, {G(0, 0xFFFFFF, .18f), G(.5f, 0xFFFFFF, 0), G(1, 0x0B3D0E, .12f)}).Get());
        a.line(50, 48, 50, 22, a.c(0x1F5E21, .35f).Get(), .9f);
        a.draw(mark.Get(), a.c(0xE8FFD8, .4f).Get(), 1.3f);
        a.draw(leaf.Get(), a.c(0x1B5E20, .55f).Get(), 1.f);
    }
    a.at();
}

void goldCoin(const Art& a) {
    auto coin = a.path(D2D1_FILL_MODE_ALTERNATE).m(5, 50).a(95, 50, 45, 45).a(5, 50, 45, 45).z()
                    .m(41, 41).l(59, 41).l(59, 59).l(41, 59).z().done();
    a.shadow(coin.Get(), 2.5f);
    a.fill(coin.Get(), a.rad(50, 50, 48, 48, {G(0, 0xFFF3B0), G(.45f, 0xF4C542), G(.85f, 0xD89A1C), G(1, 0xB07A10)}, -14, -16).Get());
    // Raised outer rim and the square rim around the hole.
    a.ellLine(50, 50, 38.5f, 38.5f, a.c(0x9A6A06, .55f).Get(), 1.6f);
    a.ellLine(50, 50, 37.f, 37.f, a.c(0xFFF0A0, .55f).Get(), 1.f);
    a.dc->DrawRectangle(D2D1::RectF(37.5f, 37.5f, 62.5f, 62.5f), a.c(0x9A6A06, .55f).Get(), 1.6f);
    a.dc->DrawRectangle(D2D1::RectF(39, 39, 61, 61), a.c(0xFFF0A0, .6f).Get(), 1.f);
    // Four abstract raised marks (not lettering).
    auto mk = a.c(0xA87308, .75f), hi = a.c(0xFFF4B8, .7f);
    for (int i = 0; i < 4; ++i) {
        a.xf(M::Rotation(90.f * float(i), P(50, 50)));
        a.rr(44.4f, 19.4f, 56.4f, 22.4f, 1.f, mk.Get());
        a.rr(46.4f, 25.4f, 54.4f, 28.4f, 1.f, mk.Get());
        a.rr(48.9f, 18.4f, 51.9f, 31.4f, 1.f, mk.Get());
        a.rr(44, 19, 56, 21.4f, 1.f, hi.Get());
    }
    a.at();
    a.xf(M::Rotation(-35.f, P(30, 26)));
    a.ell(30, 26, 12, 5, a.rad(30, 26, 12, 5, {G(0, 0xFFFFFF, .6f), G(1, 0xFFFFFF, 0)}).Get());
    a.at();
    a.draw(coin.Get(), a.c(0x7A5205, .7f).Get(), 1.3f);
}

void goldStar(const Art& a) {
    const D2D1_POINT_2F c = P(50, 53);
    const float r = 41.f, ri = r * .5f;
    auto s = star(a.f, c, r, .5f);
    a.shadow(s.Get(), 2.5f);
    auto body = a.rad(50, 50, 50, 50, {G(0, 0xFFF6C4), G(.5f, 0xFFCF45), G(1, 0xE6960C)}, -6, -8);
    a.draw(s.Get(), body.Get(), 7.f);  // round joins soften the points
    a.fill(s.Get(), body.Get());
    D2D1_POINT_2F outer[5], inner[5];
    for (int i = 0; i < 5; ++i) {
        const float t = -kPi * .5f + float(i) * 2.f * kPi / 5.f;
        outer[i] = P(c.x + std::cos(t) * r, c.y + std::sin(t) * r);
        inner[i] = P(c.x + std::cos(t + kPi / 5.f) * ri, c.y + std::sin(t + kPi / 5.f) * ri);
    }
    auto dark = a.c(0xC46A00, .22f), light = a.c(0xFFFFFF, .22f);
    for (int i = 0; i < 5; ++i) {
        auto rt = polygon(a.f, {c, outer[i], inner[i]});
        a.fill(rt.Get(), dark.Get());
        auto lt = polygon(a.f, {c, inner[(i + 4) % 5], outer[i]});
        if (i == 0 || i == 4) a.fill(lt.Get(), light.Get());
    }
    a.draw(s.Get(), a.c(0xB8730A, .45f).Get(), 1.f);
    a.xf(M::Rotation(-30.f, P(40, 34)));
    a.ell(40, 34, 7, 3, a.rad(40, 34, 7, 3, {G(0, 0xFFFFFF, .85f), G(1, 0xFFFFFF, 0)}).Get());
    a.at();
}

void whiteFeather(const Art& a) {
    a.xf(M::Rotation(32.f, P(50, 50)));
    auto vane = a.path()
                    .m(50, 4).c(60, 11, 68, 28, 68, 46).c(68, 57, 65, 64, 62, 70).l(56, 66).l(59, 75).c(57, 81, 54, 85, 51, 87)
                    .l(49, 87).c(45, 83, 39, 77, 36, 69).l(42, 64).l(34, 60).c(31, 40, 38, 16, 50, 4).z().done();
    a.shadow(vane.Get(), 2.f, .24f);
    a.fill(vane.Get(), a.lin(33, 0, 68, 0, {G(0, 0xFFFFFF), G(.55f, 0xF3F6FA), G(1, 0xD3DAE4)}).Get());
    auto barbs = a.path();
    for (int i = 0; i < 6; ++i) {
        const float y = 22.f + float(i) * 10.f;
        barbs.m(50, y + 6.f, false).q(56, y + 2.f, 62, y - 4.f).end();
        barbs.m(50, y + 6.f, false).q(44, y + 2.f, 39, y - 4.f).end();
    }
    auto bg = barbs.done();
    a.draw(bg.Get(), a.c(0x8D99A8, .25f).Get(), .7f);
    // Downy fluff at the base.
    auto fluff = a.path();
    for (int i = 0; i < 3; ++i) {
        const float y = 84.f + float(i) * 3.f;
        fluff.m(50, y, false).q(46, y - 1.f, 43.f - float(i), y - 5.f).end();
        fluff.m(50, y, false).q(54, y - 1.f, 57.f + float(i), y - 5.f).end();
    }
    auto fg = fluff.done();
    a.draw(fg.Get(), a.c(0x8D99A8, .35f).Get(), 2.f);
    a.draw(fg.Get(), a.c(0xFFFFFF, .9f).Get(), 1.f);
    a.draw(vane.Get(), a.c(0x7C8898, .6f).Get(), 1.1f);
    a.line(50, 8, 50, 96, a.c(0x9AA6B5).Get(), 2.f);
    a.line(49.5f, 10, 49.5f, 94, a.c(0xFFFFFF, .9f).Get(), .8f);
    a.at();
}

void tulipPetal(const Art& a) {
    auto g = a.path().m(50, 95).c(43, 95, 39, 88, 36, 80).c(28, 64, 18, 46, 20, 30).c(22, 14, 34, 5, 49, 5)
                 .c(54, 5, 56, 9, 58, 8).c(70, 6, 80, 16, 80, 32).c(80, 50, 72, 66, 64, 80).c(61, 88, 57, 95, 50, 95).z().done();
    a.shadow(g.Get(), 2.5f, .22f);
    a.fill(g.Get(), a.rad(46, 36, 42, 58, {G(0, 0xF6EDFF), G(.5f, 0xD8BDF5), G(1, 0xA27BD6)}, -6, -6).Get());
    // Pale yellow blotch at the base.
    a.ell(50, 86, 10, 9, a.rad(50, 86, 10, 9, {G(0, 0xFFF3A6, .85f), G(1, 0xFFF3A6, 0)}).Get());
    auto veins = a.path()
                     .m(50, 90, false).q(49, 52, 48, 14).end()
                     .m(46, 90, false).q(34, 56, 30, 24).end()
                     .m(54, 90, false).q(66, 56, 70, 24).end()
                     .done();
    a.draw(veins.Get(), a.c(0x8E63C9, .22f).Get(), 1.f);
    // Curled rim catching light.
    auto rim = a.path().m(22, 30, false).c(24, 14, 36, 6, 49, 6).c(54, 6, 56, 10, 58, 9).c(70, 7, 79, 17, 79, 32).end().done();
    a.draw(rim.Get(), a.c(0xFFFFFF, .6f).Get(), 2.f);
    a.draw(g.Get(), a.c(0x7A54B0, .55f).Get(), 1.2f);
}

void marigoldPetal(const Art& a) {
    auto g = a.path()
                 .m(50, 96).c(42, 90, 20, 62, 15, 36).q(16, 20, 28, 20).q(32, 9, 42, 15).q(50, 5, 58, 15).q(68, 9, 72, 20)
                 .q(84, 20, 85, 36).c(80, 62, 58, 90, 50, 96).z().done();
    a.shadow(g.Get(), 2.5f, .25f);
    a.fill(g.Get(), a.lin(50, 96, 50, 8, {G(0, 0xD84300), G(.35f, 0xF57C00), G(.8f, 0xFFA726), G(1, 0xFFC046)}).Get());
    auto folds = a.path()
                     .m(50, 92, false).q(34, 52, 28, 21).end()
                     .m(50, 92, false).q(42, 50, 42, 16).end()
                     .m(50, 92, false).q(58, 50, 58, 16).end()
                     .m(50, 92, false).q(66, 52, 72, 21).end()
                     .done();
    a.draw(folds.Get(), a.c(0xB33A00, .35f).Get(), 1.f);
    a.draw(folds.Get(), a.c(0xFFE0A0, .18f).Get(), 2.6f);
    auto rim = a.path().m(15, 36, false).q(16, 20, 28, 20).q(32, 9, 42, 15).q(50, 5, 58, 15).q(68, 9, 72, 20).q(84, 20, 85, 36)
                   .end().done();
    a.draw(rim.Get(), a.c(0xFFE7A6, .7f).Get(), 1.6f);
    a.draw(g.Get(), a.c(0xA8380A, .55f).Get(), 1.2f);
}

void candy(const Art& a, int variant) {
    if (variant == 0) {  // wrapped candy
        auto wrapL = a.path().m(32, 45).l(9, 29).l(14, 39).l(6, 50).l(14, 61).l(9, 71).l(32, 55).z().done();
        auto wrapR = a.path().m(68, 45).l(91, 29).l(86, 39).l(94, 50).l(86, 61).l(91, 71).l(68, 55).z().done();
        auto body = a.eg(50, 50, 22, 17);
        a.shadow(wrapL.Get(), 2.f, .22f);
        a.shadow(wrapR.Get(), 2.f, .22f);
        a.shadow(body.Get(), 2.f, .25f);
        auto wb = a.lin(0, 29, 0, 71, {G(0, 0x9FE3FF), G(.5f, 0x4FB8EE), G(1, 0x2A86C6)});
        a.fill(wrapL.Get(), wb.Get());
        a.fill(wrapR.Get(), wb.Get());
        a.line(28, 47, 12, 36, a.c(0xFFFFFF, .55f).Get(), 1.f);
        a.line(72, 47, 88, 36, a.c(0xFFFFFF, .55f).Get(), 1.f);
        a.draw(wrapL.Get(), a.c(0x1C6A9E, .55f).Get(), 1.f);
        a.draw(wrapR.Get(), a.c(0x1C6A9E, .55f).Get(), 1.f);
        a.fill(body.Get(), a.rad(50, 50, 24, 19, {G(0, 0x8EDBFF), G(.6f, 0x33A6E8), G(1, 0x1A73B8)}, -6, -6).Get());
        a.clip(body.Get());
        auto st = a.c(0xFFFFFF, .9f);
        for (int i = -2; i <= 2; ++i) a.line(40.f + float(i) * 11.f, 72, 60.f + float(i) * 11.f, 28, st.Get(), 3.6f);
        a.unclip();
        a.fill(body.Get(), a.rad(50, 50, 22, 17, {G(.6f, 0x000000, 0), G(1, 0x0A3D66, .35f)}).Get());
        a.ell(30.5f, 50, 3.f, 6.5f, a.c(0x2A86C6).Get());
        a.ell(69.5f, 50, 3.f, 6.5f, a.c(0x2A86C6).Get());
        a.xf(M::Rotation(-15.f, P(43, 41)));
        a.ell(43, 41, 9, 3.5f, a.rad(43, 41, 9, 3.5f, {G(0, 0xFFFFFF, .9f), G(1, 0xFFFFFF, 0)}).Get());
        a.at();
        a.draw(body.Get(), a.c(0x125A8E, .6f).Get(), 1.1f);
    } else if (variant == 1) {  // lollipop swirl
        a.rr(46.8f, 56, 53.2f, 97, 3.2f, a.c(0x000000, .2f).Get());
        a.rr(46, 55, 52.4f, 96, 3.2f, a.lin(46, 0, 52.4f, 0, {G(0, 0xFFFFFF), G(1, 0xC9CED6)}).Get());
        auto disc = a.eg(50, 36, 32, 32);
        a.shadow(disc.Get(), 2.5f);
        a.fill(disc.Get(), a.c(0xFF7AAE).Get());
        a.clip(disc.Get());
        for (int arm = 0; arm < 2; ++arm) {
            auto sp = a.path();
            const float off = arm == 0 ? 0.f : kPi;
            sp.m(50, 36, false);
            for (int i = 1; i <= 72; ++i) {
                const float t = float(i) / 72.f, ang = off + t * 3.f * 2.f * kPi, rr = t * 34.f;
                sp.l(50.f + std::cos(ang) * rr, 36.f + std::sin(ang) * rr);
            }
            auto spg = sp.end().done();
            a.draw(spg.Get(), a.c(arm == 0 ? 0xFFFFFF : 0x9C6BE0).Get(), 4.6f);
        }
        a.unclip();
        a.fill(disc.Get(), a.rad(50, 36, 32, 32, {G(0, 0xFFFFFF, 0), G(.7f, 0xFFFFFF, 0), G(1, 0x7A1450, .35f)}).Get());
        a.xf(M::Rotation(-35.f, P(37, 22)));
        a.ell(37, 22, 10, 4, a.rad(37, 22, 10, 4, {G(0, 0xFFFFFF, .85f), G(1, 0xFFFFFF, 0)}).Get());
        a.at();
        a.draw(disc.Get(), a.c(0xA3175A, .55f).Get(), 1.2f);
    } else {  // striped peppermint
        auto disc = a.eg(50, 50, 40, 40);
        a.shadow(disc.Get(), 2.5f);
        a.fill(disc.Get(), a.c(0xFFFDF8).Get());
        a.clip(disc.Get());
        auto red = a.c(0xE53935);
        for (int i = 0; i < 8; ++i) {
            const float t0 = float(i) * kPi / 4.f, t1 = t0 + kPi / 8.f, tc = t0 + .35f;
            auto w = a.path()
                         .m(50, 50)
                         .q(50.f + std::cos(tc) * 24.f, 50.f + std::sin(tc) * 24.f, 50.f + std::cos(t0) * 44.f, 50.f + std::sin(t0) * 44.f)
                         .l(50.f + std::cos(t1) * 44.f, 50.f + std::sin(t1) * 44.f)
                         .q(50.f + std::cos(tc + kPi / 8.f) * 24.f, 50.f + std::sin(tc + kPi / 8.f) * 24.f, 50, 50)
                         .z()
                         .done();
            a.fill(w.Get(), red.Get());
        }
        a.unclip();
        a.ell(50, 50, 7, 7, a.c(0xFFFDF8).Get());
        a.fill(disc.Get(), a.rad(50, 50, 40, 40, {G(0, 0xFFFFFF, 0), G(.72f, 0xFFFFFF, 0), G(1, 0x5A0A0A, .3f)}).Get());
        a.xf(M::Rotation(-35.f, P(34, 30)));
        a.ell(34, 30, 13, 5, a.rad(34, 30, 13, 5, {G(0, 0xFFFFFF, .85f), G(1, 0xFFFFFF, 0)}).Get());
        a.at();
        a.draw(disc.Get(), a.c(0x9E1C1C, .5f).Get(), 1.2f);
    }
}

void paperLetter(const Art& a) {
    auto body = a.rg(7, 20, 93, 80, 5);
    a.shadow(body.Get(), 2.5f);
    a.fill(body.Get(), a.lin(7, 20, 93, 80, {G(0, 0xFFFCF4), G(1, 0xEBDDC2)}).Get());
    auto lines = a.path().m(9, 78, false).l(42, 52).end().m(91, 78, false).l(58, 52).end().done();
    a.draw(lines.Get(), a.c(0xB89C6A, .45f).Get(), 1.1f);
    auto flap = a.path().m(8, 23).q(8, 21, 11, 21).l(89, 21).q(92, 21, 92, 23).l(50, 57).z().done();
    a.shadow(flap.Get(), 1.8f, .2f);
    a.fill(flap.Get(), a.lin(50, 21, 50, 57, {G(0, 0xFFF8EA), G(1, 0xF0E2C6)}).Get());
    a.draw(flap.Get(), a.c(0xB89C6A, .45f).Get(), .9f);
    // Wax seal with an embossed heart.
    a.ell(50.6f, 57.8f, 11.f, 10.5f, a.c(0x000000, .22f).Get());
    a.ell(50, 56.5f, 11.f, 10.5f, a.rad(50, 56.5f, 11, 10.5f, {G(0, 0xF0596A), G(.7f, 0xD12A3E), G(1, 0xA3172B)}, -3, -3).Get());
    auto h = heart(a, 50, 56.5f, 12, 11.5f);
    a.xf(M::Translation(.5f, .6f));
    a.fill(h.Get(), a.c(0x7E0E1E, .45f).Get());
    a.at();
    a.fill(h.Get(), a.lin(44, 51, 56, 62, {G(0, 0xFF8A98), G(1, 0xE23A50)}).Get());
    a.ell(46, 53, 2.2f, 1.4f, a.c(0xFFFFFF, .6f).Get());
    a.draw(body.Get(), a.c(0x9C8050, .7f).Get(), 1.2f);
}

void crystalHeart(const Art& a) {
    auto h = heart(a, 50, 51, 86, 82);
    a.shadow(h.Get(), 2.5f, .18f);
    a.fill(h.Get(), a.lin(10, 10, 90, 92, {G(0, 0xFFD6E5, .82f), G(.5f, 0xFF8DB7, .62f), G(1, 0xD94A85, .82f)}).Get());
    // Facets: a centre vertex joined to the outline.
    const D2D1_POINT_2F cv = P(50, 47);
    const D2D1_POINT_2F rim[] = {P(7, 36), P(19, 15), P(34, 10), P(50, 20), P(66, 10), P(81, 15), P(93, 36), P(78, 66), P(50, 92), P(22, 66)};
    const float shade[] = {.28f, .34f, .16f, .06f, .12f, -.06f, -.12f, -.2f, -.16f, .06f};
    for (int i = 0; i < 10; ++i) {
        auto t = polygon(a.f, {cv, rim[i], rim[(i + 1) % 10]});
        a.clip(h.Get());
        a.fill(t.Get(), shade[i] > 0 ? a.c(0xFFFFFF, shade[i]).Get() : a.c(0x9C1050, -shade[i]).Get());
        a.unclip();
    }
    auto lines = a.c(0xFFFFFF, .55f);
    for (const auto& p : rim) a.line(cv.x, cv.y, p.x, p.y, lines.Get(), .6f);
    auto inner = heart(a, 50, 49, 50, 46);
    a.draw(inner.Get(), a.c(0xFFFFFF, .35f).Get(), .8f);
    a.xf(M::Rotation(-40.f, P(27, 27)));
    a.ell(27, 27, 11, 4, a.rad(27, 27, 11, 4, {G(0, 0xFFFFFF, .95f), G(1, 0xFFFFFF, 0)}).Get());
    a.at();
    sparkle(a, 72, 26, 7);
    a.draw(h.Get(), a.c(0xB0185A, .55f).Get(), 1.4f);
    a.draw(h.Get(), a.c(0xFFFFFF, .5f).Get(), .6f);
}

void glowSpore(const Art& a) {
    a.ell(50, 50, 48, 48,
          a.rad(50, 50, 48, 48, {G(0, 0xEFFFF8), G(.14f, 0xB2FFE2, .95f), G(.32f, 0x45E0B4, .55f), G(.62f, 0x1FB896, .16f),
                                 G(1, 0x139080, 0)})
              .Get());
    auto dot = a.c(0xC8FFEC, .7f);
    for (int i = 0; i < 9; ++i) {
        const float t = float(i) * 2.f * kPi / 9.f + .3f, r = 21.f + float(i % 3) * 3.5f;
        a.ell(50.f + std::cos(t) * r, 50.f + std::sin(t) * r, 1.3f, 1.3f, dot.Get());
    }
    a.ellLine(50, 50, 14, 14, a.c(0xA6FFE0, .35f).Get(), 1.f);
    a.ell(50, 50, 10, 10, a.rad(50, 50, 10, 10, {G(0, 0xFFFFFF), G(.6f, 0xE0FFF4), G(1, 0x9CFFDB, .6f)}, -2, -2).Get());
    a.ell(47, 47, 3, 2.2f, a.c(0xFFFFFF).Get());
}

void whiteChocolate(const Art& a) {
    auto body = a.rg(11, 11, 89, 89, 8);
    a.shadow(body.Get(), 2.5f);
    a.fill(body.Get(), a.lin(11, 11, 89, 89, {G(0, 0xFFF9EA), G(1, 0xE2CFA6)}).Get());
    auto light = a.c(0xFFFFFF, .9f), dark = a.c(0xC2A574, .85f);
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
            const float x = 16.f + float(i) * 35.f, y = 16.f + float(j) * 35.f, s = 33.f;
            a.rr(x, y, x + s, y + s, 4, a.lin(x, y, x + s, y + s, {G(0, 0xFFF6E2), G(1, 0xE6D3AC)}).Get());
            auto tl = a.path().m(x + 2, y + s - 4, false).l(x + 2, y + 4).q(x + 2, y + 2, x + 4, y + 2).l(x + s - 4, y + 2).end().done();
            auto br = a.path().m(x + s - 2, y + 4, false).l(x + s - 2, y + s - 4).q(x + s - 2, y + s - 2, x + s - 4, y + s - 2)
                          .l(x + 4, y + s - 2).end().done();
            a.draw(tl.Get(), light.Get(), 2.2f);
            a.draw(br.Get(), dark.Get(), 2.2f);
            // Raised inner pillow.
            a.rr(x + 8, y + 8, x + s - 8, y + s - 8, 3, a.lin(x, y, x + s, y + s, {G(0, 0xFFFFFF, .7f), G(1, 0xD9C397, .4f)}).Get());
        }
    a.fill(body.Get(), a.lin(11, 11, 50, 50, {G(0, 0xFFFFFF, .3f), G(1, 0xFFFFFF, 0)}).Get());
    a.draw(body.Get(), a.c(0xA2895C, .75f).Get(), 1.4f);
}

void graduationCap(const Art& a) {
    auto skull = a.path().m(25, 46).l(25, 70).c(25, 80, 75, 80, 75, 70).l(75, 46).z().done();
    a.shadow(skull.Get(), 2.5f);
    a.fill(skull.Get(), a.lin(25, 0, 75, 0, {G(0, 0x3C4770), G(.45f, 0x2A3254), G(1, 0x171C33)}).Get());
    a.draw(skull.Get(), a.c(0x8A97C8, .45f).Get(), 1.f);
    auto edge = a.path().m(5, 38).l(50, 59).l(95, 38).l(95, 42).l(50, 63).l(5, 42).z().done();
    auto board = a.path().m(50, 17).l(95, 38).l(50, 59).l(5, 38).z().done();
    a.shadow(edge.Get(), 2.f, .3f);
    a.fill(edge.Get(), a.c(0x10142A).Get());
    a.fill(board.Get(), a.lin(30, 20, 70, 58, {G(0, 0x56639A), G(.5f, 0x343E68), G(1, 0x222A4A)}).Get());
    auto top = a.path().m(5, 38, false).l(50, 17).l(95, 38).end().done();
    a.draw(top.Get(), a.c(0xA9B5E6, .75f).Get(), 1.1f);
    a.draw(edge.Get(), a.c(0x8A97C8, .4f).Get(), .8f);
    // Cord and tassel.
    auto cord = a.path().m(50, 38, false).q(70, 38, 78, 45).l(78, 66).end().done();
    a.draw(cord.Get(), a.c(0x8C5A00, .6f).Get(), 2.6f);
    a.draw(cord.Get(), a.c(0xF5BE3A).Get(), 1.6f);
    a.ell(50, 38, 3.4f, 2.4f, a.rad(50, 38, 3.4f, 2.4f, {G(0, 0xFFE58A), G(1, 0xC98A12)}).Get());
    auto tassel = a.path().m(76, 69).l(72.5f, 87).q(78, 90, 83.5f, 87).l(80, 69).z().done();
    a.fill(tassel.Get(), a.lin(72, 0, 84, 0, {G(0, 0xFFE07A), G(.5f, 0xF2B632), G(1, 0xC98A12)}).Get());
    a.line(76, 74, 75, 86, a.c(0xB07A10, .6f).Get(), .6f);
    a.line(78, 74, 78, 87, a.c(0xB07A10, .6f).Get(), .6f);
    a.rr(75, 65, 81, 70.5f, 1.5f, a.lin(75, 0, 81, 0, {G(0, 0xE0A020), G(1, 0x9C6A08)}).Get());
}

// 8-bit coin on a 16 x 16 grid of whole pixels (drawn without antialiasing so every block is crisp).
void pixelCoin(ID2D1DeviceContext* dc, float size) {
    const int cell = std::max(1, int(size) / 16);
    const float x0 = std::floor((size - 16.f * float(cell)) * .5f);
    dc->SetTransform(M::Identity());
    dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    auto k = solid(dc, 0x6B3A00), o = solid(dc, 0xD98A0A), y = solid(dc, 0xFFC61A), l = solid(dc, 0xFFE98A),
         w = solid(dc, 0xFFFFFF), sh = solid(dc, 0x000000, .3f);
    const auto box = [&](int i, int j, ID2D1Brush* b) {
        const float px = x0 + float(i * cell), py = x0 + float(j * cell);
        dc->FillRectangle(D2D1::RectF(px, py, px + float(cell), py + float(cell)), b);
    };
    const auto dist = [](int i, int j) {
        const float dx = float(i) + .5f - 8.f, dy = float(j) + .5f - 8.f;
        return std::sqrt(dx * dx + dy * dy);
    };
    for (int j = 0; j < 16; ++j)
        for (int i = 0; i < 16; ++i)
            if (i > 0 && j > 0 && dist(i - 1, j - 1) <= 7.1f && dist(i, j) > 7.1f) box(i, j, sh.Get());
    for (int j = 0; j < 16; ++j)
        for (int i = 0; i < 16; ++i) {
            const float d = dist(i, j);
            if (d > 7.1f) continue;
            const int s = i + j - 15;  // < 0 upper-left, > 0 lower-right
            ID2D1Brush* b = y.Get();
            if (d > 6.1f) b = k.Get();
            else if (d > 5.1f) b = s < -2 ? l.Get() : (s > 2 ? o.Get() : y.Get());
            else if (d > 4.1f) b = s < 0 ? o.Get() : l.Get();
            else if (i == 7 && j >= 5 && j <= 10) b = l.Get();
            else if (i == 8 && j >= 5 && j <= 10) b = o.Get();
            box(i, j, b);
        }
    box(4, 4, w.Get());
    box(3, 5, w.Get());
    dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

// ---------- lanterns ----------

void skyLantern(const Art& a, int variant) {
    if (variant == 0) {
        a.glow(50, 48, 50, 50, 0xFFA640, .45f);
        auto body = a.path().m(28, 14).c(36, 6, 64, 6, 72, 14).c(76, 32, 72, 58, 64, 78).l(36, 78).c(28, 58, 24, 32, 28, 14).z().done();
        a.fill(body.Get(),
               a.rad(50, 72, 44, 66, {G(0, 0xFFF8D6), G(.3f, 0xFFD36B), G(.7f, 0xF28E2E), G(1, 0xC8521A)}).Get());
        auto ribs = a.path()
                        .m(40, 9, false).c(37, 30, 38, 56, 42, 78).end()
                        .m(60, 9, false).c(63, 30, 62, 56, 58, 78).end()
                        .m(50, 8, false).l(50, 78).end()
                        .done();
        a.draw(ribs.Get(), a.c(0xB5501A, .2f).Get(), .8f);
        a.fill(body.Get(), a.lin(0, 6, 0, 30, {G(0, 0xFFFFFF, .25f), G(1, 0xFFFFFF, 0)}).Get());
        a.draw(body.Get(), a.c(0xA2461A, .55f).Get(), 1.1f);
        // Bottom ring, wires and the burner flame.
        a.ell(50, 78, 14, 3.4f, a.c(0xFFE7A0).Get());
        a.ellLine(50, 78, 14, 3.4f, a.c(0x7A3B12).Get(), 1.4f);
        a.line(37, 78, 47, 84, a.c(0x5A2A0E, .7f).Get(), .7f);
        a.line(63, 78, 53, 84, a.c(0x5A2A0E, .7f).Get(), .7f);
        flame(a, 50, 70, 86, 8, false);
        a.ell(50, 86, 3.5f, 1.4f, a.c(0x5A2A0E).Get());
    } else {
        a.glow(50, 50, 50, 50, 0xFFC240, .5f);
        const D2D1_POINT_2F c = P(50, 54);
        auto s = star(a.f, c, 38, .5f);
        auto fillB = a.rad(50, 54, 40, 40, {G(0, 0xFFFFF0), G(.35f, 0xFFE680), G(.8f, 0xFFA62B), G(1, 0xE8701A)});
        a.draw(s.Get(), fillB.Get(), 6.f);
        a.fill(s.Get(), fillB.Get());
        auto ribs = a.c(0xB5651D, .35f);
        for (int i = 0; i < 5; ++i) {
            const float t = -kPi * .5f + float(i) * 2.f * kPi / 5.f;
            a.line(c.x, c.y, c.x + std::cos(t) * 40.f, c.y + std::sin(t) * 40.f, ribs.Get(), .9f);
        }
        a.draw(s.Get(), a.c(0xB5501A, .55f).Get(), 1.1f);
        a.ell(50, 54, 10, 10, a.rad(50, 54, 10, 10, {G(0, 0xFFFFFF, .9f), G(1, 0xFFFFFF, 0)}).Get());
        a.ellLine(50, 11, 2.6f, 2.6f, a.c(0x8A4A14).Get(), 1.f);
    }
}

ComPtr<ID2D1PathGeometry> lotusPetalShape(const Art& a, float len, float w) {
    return a.path().m(0, 0).c(-w * .62f, -len * .18f, -w * .6f, -len * .66f, 0, -len).c(w * .6f, -len * .66f, w * .62f, -len * .18f, 0, 0)
        .z()
        .done();
}

void waterLantern(const Art& a, int variant) {
    // Reflection and ripples under the water line (y = 80).
    a.ell(50, 85, 34, 6, a.rad(50, 85, 34, 6, {G(0, 0xFFC45A, .45f), G(1, 0xFFC45A, 0)}).Get());
    a.line(18, 86, 34, 86, a.c(0xBFE6FF, .35f).Get(), .9f);
    a.line(66, 88, 84, 88, a.c(0xBFE6FF, .35f).Get(), .9f);
    if (variant == 0) {
        a.glow(50, 52, 46, 40, 0xFFB648, .4f);
        a.ell(50, 79, 36, 5, a.lin(0, 74, 0, 84, {G(0, 0x6CC070), G(1, 0x2E7D32)}).Get());
        a.ellLine(50, 79, 36, 5, a.c(0x1B5E20, .5f).Get(), .8f);
        auto back = lotusPetalShape(a, 40, 22);
        auto front = lotusPetalShape(a, 30, 22);
        auto pinkB = a.lin(0, 0, 0, -40, {G(0, 0xE25C8D), G(.6f, 0xF7A1C0), G(1, 0xFFE3EE)});
        auto rimB = a.c(0xA8285A, .5f);
        const float backA[] = {-62.f, -34.f, 34.f, 62.f, 0.f};
        for (float ang : backA) {
            a.xf(M::Rotation(ang, P(0, 0)) * M::Translation(50, 78));
            a.fill(back.Get(), pinkB.Get());
            a.draw(back.Get(), rimB.Get(), .9f);
        }
        a.at();
        // Candle and flame in the cup.
        a.rr(45, 50, 55, 66, 2, a.lin(45, 0, 55, 0, {G(0, 0xFFF4DC), G(1, 0xE3CFA8)}).Get());
        flame(a, 50, 34, 50, 7);
        auto pinkF = a.lin(0, 0, 0, -30, {G(0, 0xEF6E9C), G(.6f, 0xFFB6CF), G(1, 0xFFF0F5)});
        const float frontA[] = {-78.f, 78.f, -48.f, 48.f, -16.f, 16.f};
        for (float ang : frontA) {
            a.xf(M::Rotation(ang, P(0, 0)) * M::Translation(50, 80));
            a.shadow(front.Get(), 1.f, .15f);
            a.fill(front.Get(), pinkF.Get());
            a.line(0, -2, 0, -24, a.c(0xFFFFFF, .4f).Get(), .7f);
            a.draw(front.Get(), rimB.Get(), .9f);
        }
        a.at();
    } else {
        a.glow(50, 52, 44, 42, 0xFFB648, .4f);
        // Wooden float board.
        a.rr(20, 74, 80, 80, 1.5f, a.lin(0, 74, 0, 80, {G(0, 0xA0683C), G(1, 0x6A3F1E)}).Get());
        auto front = a.path().m(26, 40).l(64, 40).l(64, 74).l(26, 74).z().done();
        auto side = a.path().m(64, 40).l(76, 33).l(76, 67).l(64, 74).z().done();
        auto topIn = a.path().m(26, 40).l(38, 33).l(76, 33).l(64, 40).z().done();
        a.fill(topIn.Get(), a.c(0xFFE7A6).Get());
        a.fill(front.Get(), a.rad(45, 60, 26, 30, {G(0, 0xFFFBE0), G(.5f, 0xFFD27A), G(1, 0xF39A3A)}).Get());
        a.fill(side.Get(), a.lin(64, 0, 76, 0, {G(0, 0xF6B04A), G(1, 0xD9782A)}).Get());
        plumBlossom(a, 45, 59, 9, 0xE8543A, 0xFFE08A, .55f);
        auto frame = a.c(0x5E3418);
        auto fr = a.path().m(26, 40, false).l(26, 74).l(64, 74).l(64, 40).l(26, 40).l(38, 33).l(76, 33).l(76, 67).l(64, 74).end()
                      .m(64, 40, false).l(76, 33).end()
                      .done();
        a.draw(fr.Get(), frame.Get(), 1.8f);
        flame(a, 51, 24, 37, 6);
    }
}

// ---------- ledge decor (base on y = 92) ----------

void vietnamFlag(const Art& a) {
    const float px = 17.5f;
    a.ell(px, 92, 7, 1.8f, a.c(0x000000, .25f).Get());
    a.rr(px - 1.5f, 10, px + 1.5f, 92, 1.4f, a.lin(px - 1.5f, 0, px + 1.5f, 0, {G(0, 0xF2F2F2), G(.5f, 0xBDBDBD), G(1, 0x7A7A7A)}).Get());
    a.rr(px - 5, 89, px + 5, 92.5f, 1.6f, a.lin(0, 89, 0, 92.5f, {G(0, 0x9E9E9E), G(1, 0x5C5C5C)}).Get());
    a.ell(px, 9, 3.2f, 3.2f, a.rad(px, 9, 3.2f, 3.2f, {G(0, 0xFFF1A8), G(1, 0xC98A12)}, -1, -1).Get());
    // Flag 66 x 44 (2:3), star circumradius = 66 / 5.
    const float x0 = px + 1.5f, x1 = x0 + 66.f, y0 = 13.f, y1 = 57.f;
    auto flag = a.path().m(x0, y0).c(x0 + 22, y0 - 6, x0 + 44, y0 + 6, x1, y0 - 1).l(x1, y1 - 1).c(x0 + 44, y1 + 6, x0 + 22, y1 - 6, x0, y1)
                    .z().done();
    a.shadow(flag.Get(), 2.f, .25f);
    a.fill(flag.Get(), a.c(0xDA251D).Get());
    auto st = star(a.f, P((x0 + x1) * .5f, (y0 + y1) * .5f + .5f), 66.f / 5.f);
    a.fill(st.Get(), a.c(0xFFFF00).Get());
    a.fill(flag.Get(), a.lin(x0, 0, x1, 0,
                             {G(0, 0x000000, .12f), G(.18f, 0xFFFFFF, .14f), G(.42f, 0x000000, .1f), G(.68f, 0xFFFFFF, .12f),
                              G(.9f, 0x000000, .1f), G(1, 0x000000, .14f)})
                       .Get());
    a.draw(flag.Get(), a.c(0x8E0E09, .5f).Get(), .9f);
}

void wishStrip(const Art& a, int variant) {
    struct Pal { std::uint32_t hi, lo, rim, hi2, lo2; };
    const Pal pals[3] = {{0xFFC4DA, 0xEC6E9F, 0xB23C6C, 0xFFF1A6, 0xF5C842},
                         {0xBDE7FF, 0x4AA3E0, 0x1F6AA5, 0xFFD0E2, 0xF07DA8},
                         {0xFFF0A0, 0xF2BC2E, 0xAD7A0A, 0xC9F2C0, 0x6CC46A}};
    const Pal& p = pals[std::clamp(variant, 0, 2)];
    const float sx = 33.f;
    a.ell(sx, 92, 10, 2, a.c(0x000000, .25f).Get());
    // Bamboo stalk with nodes.
    auto stalk = a.rg(sx - 3.5f, 8, sx + 3.5f, 92, 2.5f);
    a.shadow(stalk.Get(), 1.5f, .2f);
    a.fill(stalk.Get(), a.lin(sx - 3.5f, 0, sx + 3.5f, 0, {G(0, 0x9CCC65), G(.4f, 0x7CB342), G(1, 0x3E6E1E)}).Get());
    for (float ny : {30.f, 54.f, 76.f}) {
        a.rr(sx - 4, ny - 1.2f, sx + 4, ny + 1.2f, 1, a.c(0x4E7F23).Get());
        a.line(sx - 3, ny - 1.8f, sx + 3, ny - 1.8f, a.c(0xDDF0B8, .6f).Get(), .6f);
    }
    // Twig with leaves.
    auto twig = a.path().m(sx, 30, false).q(52, 20, 80, 15).end().done();
    a.draw(twig.Get(), a.c(0x5E8A2A).Get(), 2.f);
    auto leaf = a.path().m(0, 0).c(4, -3, 12, -3, 16, 0).c(12, 3, 4, 3, 0, 0).z().done();
    auto leafB = a.lin(0, -3, 0, 3, {G(0, 0x9CCC65), G(1, 0x4E7F23)});
    const float leaves[][3] = {{70, 17, -40}, {78, 15, 10}, {58, 21, -70}, {sx, 9, -60}, {sx, 9, -120}};
    for (const auto& lf : leaves) {
        a.xf(M::Rotation(lf[2], P(0, 0)) * M::Translation(lf[0], lf[1]));
        a.fill(leaf.Get(), leafB.Get());
        a.draw(leaf.Get(), a.c(0x2E5214, .45f).Get(), .6f);
    }
    a.at();
    // Small strip and the main strip on strings.
    auto str = a.c(0xE8E1D0);
    a.line(46, 24, 46, 30, str.Get(), .7f);
    a.line(66, 18, 66, 26, str.Get(), .7f);
    auto smallStrip = a.rg(41, 30, 51, 60, 1.2f);
    a.shadow(smallStrip.Get(), 1.5f, .25f);
    a.fill(smallStrip.Get(), a.lin(41, 0, 51, 0, {G(0, p.hi2), G(1, p.lo2)}).Get());
    a.draw(smallStrip.Get(), a.c(p.rim, .45f).Get(), .7f);
    auto mainStrip = a.rg(57, 26, 75, 82, 1.5f);
    a.shadow(mainStrip.Get(), 2.f, .28f);
    a.fill(mainStrip.Get(), a.lin(57, 0, 75, 0, {G(0, p.hi), G(.55f, p.lo), G(1, p.lo)}).Get());
    a.fill(mainStrip.Get(), a.lin(0, 26, 0, 82, {G(0, 0xFFFFFF, .25f), G(.5f, 0xFFFFFF, 0), G(1, 0x000000, .08f)}).Get());
    auto ink = a.c(p.rim, .45f);
    for (int i = 0; i < 5; ++i) {
        const float y = 38.f + float(i) * 7.5f;
        a.line(62, y, i % 2 ? 68.f : 70.f, y, ink.Get(), 1.2f);
    }
    a.ell(66, 30, 1.2f, 1.2f, a.c(0xFFFFFF, .9f).Get());
    a.draw(mainStrip.Get(), a.c(p.rim, .55f).Get(), .8f);
}

void diyaLamp(const Art& a) {
    a.ell(50, 92, 32, 2.4f, a.c(0x000000, .25f).Get());
    auto bowl = a.path().m(12, 65).c(14, 81, 30, 89, 48, 89).c(64, 89, 76, 82, 81, 71).c(84, 66, 88, 62, 92, 59).c(84, 61, 78, 63, 74, 64)
                    .l(12, 65).z().done();
    a.rr(37, 86, 59, 92, 2, a.lin(0, 86, 0, 92, {G(0, 0xA34A26), G(1, 0x6E2C14)}).Get());
    a.shadow(bowl.Get(), 1.5f, .25f);
    a.fill(bowl.Get(), a.lin(0, 62, 0, 90, {G(0, 0xE58457), G(.5f, 0xC45E34), G(1, 0x8C3A1C)}).Get());
    a.fill(bowl.Get(), a.lin(12, 0, 92, 0, {G(0, 0xFFFFFF, .18f), G(.4f, 0xFFFFFF, 0), G(1, 0x000000, .12f)}).Get());
    // Painted band of dots and petals.
    auto band = a.path().m(17, 72, false).c(28, 80, 62, 81, 77, 72).end().done();
    a.draw(band.Get(), a.c(0xFFD54F, .9f).Get(), 1.3f);
    auto dotW = a.c(0xFFF8E1), dotR = a.c(0xD32F2F);
    for (int i = 0; i < 7; ++i) {
        const float t = float(i) / 6.f, x = 22.f + t * 50.f, y = 76.6f + std::sin(t * kPi) * 3.4f;
        a.ell(x, y + 1.5f, 1.6f, 1.6f, (i % 2 ? dotR : dotW).Get());
    }
    // Oil surface.
    a.ell(44, 65, 31, 4.2f, a.lin(0, 61, 0, 69, {G(0, 0x5A2810), G(1, 0x8C4A1E)}).Get());
    a.ell(40, 64.5f, 16, 1.6f, a.c(0xFFC36B, .45f).Get());
    a.draw(bowl.Get(), a.c(0x6E2C14, .55f).Get(), 1.f);
    a.line(84, 63, 86, 58, a.c(0x3A2A1A).Get(), 1.4f);
    flame(a, 86, 26, 60, 13);
}

void candle(const Art& a) {
    a.glow(50, 30, 34, 36, 0xFFC24D, .45f);
    a.ell(50, 92, 28, 2.4f, a.c(0x000000, .25f).Get());
    a.ell(50, 90, 26, 3.4f, a.lin(0, 86, 0, 94, {G(0, 0xFFE58A), G(1, 0xB07A10)}).Get());
    auto body = a.rg(32, 42, 68, 90, 3);
    a.shadow(body.Get(), 1.5f, .2f);
    a.fill(body.Get(), a.lin(32, 0, 68, 0, {G(0, 0xE9D9BC), G(.35f, 0xFFFBF1), G(.7f, 0xF3E6CC), G(1, 0xCDB78E)}).Get());
    a.fill(body.Get(), a.lin(0, 42, 0, 62, {G(0, 0xFFD27A, .35f), G(1, 0xFFD27A, 0)}).Get());
    a.ell(50, 43, 18, 4, a.c(0xFFF7E4).Get());
    a.ell(50, 43.5f, 12.5f, 2.4f, a.lin(0, 41, 0, 46, {G(0, 0xF0DDB6), G(1, 0xFFF3D6)}).Get());
    // Wax drips.
    auto drip = a.path().m(36, 44).l(43, 45).l(43, 55).q(43, 58, 40.5f, 58).q(38, 58, 38, 55).l(38, 50).q(36, 49, 36, 46).z()
                    .m(57, 46).l(62, 45.5f).l(62, 51).q(62, 53, 60, 53).q(58, 53, 58, 51).z()
                    .done();
    a.fill(drip.Get(), a.lin(36, 0, 62, 0, {G(0, 0xFFFBF1), G(1, 0xEEDDBD)}).Get());
    a.draw(drip.Get(), a.c(0xB59C70, .35f).Get(), .6f);
    a.draw(body.Get(), a.c(0x9C8457, .6f).Get(), 1.f);
    a.line(50, 43, 50, 36, a.c(0x3A2A1A).Get(), 1.4f);
    flame(a, 50, 12, 39, 11, false);
}

void marigoldBlossom(const Art& a, float cx, float cy, float r, bool yellow) {
    const std::uint32_t c0 = yellow ? 0xFFE27A : 0xFFB347, c1 = yellow ? 0xFFC107 : 0xFB8C00, c2 = yellow ? 0xE09A00 : 0xD35400;
    a.ell(cx + .4f, cy + 1.4f, r, r, a.c(0x000000, .25f).Get());
    a.ell(cx, cy, r, r, a.rad(cx, cy, r, r, {G(0, c0), G(.6f, c1), G(1, c2)}, -r * .25f, -r * .3f).Get());
    auto ruffle = a.c(c2, .55f), light = a.c(0xFFFFFF, .35f);
    for (int i = 0; i < 9; ++i) {
        const float t = float(i) * 2.f * kPi / 9.f;
        a.ellLine(cx + std::cos(t) * r * .62f, cy + std::sin(t) * r * .62f, r * .32f, r * .32f, ruffle.Get(), .7f);
    }
    for (int i = 0; i < 5; ++i) {
        const float t = float(i) * 2.f * kPi / 5.f + .4f;
        a.ellLine(cx + std::cos(t) * r * .3f, cy + std::sin(t) * r * .3f, r * .22f, r * .22f, ruffle.Get(), .6f);
    }
    a.ell(cx - r * .3f, cy - r * .35f, r * .3f, r * .22f, light.Get());
}

void marigoldGarland(const Art& a) {
    const auto swagY = [](float x) { const float u = (x - 50.f) / 40.f; return 30.f + 52.f * (1.f - u * u); };
    auto rope = a.path().m(10, 30, false);
    for (int i = 1; i <= 16; ++i) {
        const float x = 10.f + float(i) * 5.f;
        rope.l(x, swagY(x));
    }
    auto rg = rope.end().done();
    a.draw(rg.Get(), a.c(0xC08A2A).Get(), 1.2f);
    // Hanging strands at both ends.
    for (float x : {9.f, 91.f}) {
        a.line(x, 28, x, 84, a.c(0xC08A2A).Get(), 1.f);
        for (int i = 0; i < 4; ++i) marigoldBlossom(a, x, 40.f + float(i) * 10.5f, 5.6f, i % 2 == 1);
        // Small red tassel.
        auto ts = a.path().m(x - 1.6f, 82).l(x - 3.2f, 92).l(x + 3.2f, 92).l(x + 1.6f, 82).z().done();
        a.fill(ts.Get(), a.lin(x - 3, 0, x + 3, 0, {G(0, 0xE53935), G(1, 0x9E1B1B)}).Get());
        a.ell(x, 81.5f, 2.4f, 2.f, a.c(0xF2B636).Get());
    }
    // Leaves between blossoms.
    auto leaf = a.path().m(0, 0).c(3, -2.5f, 8, -2.5f, 10, 0).c(8, 2.5f, 3, 2.5f, 0, 0).z().done();
    auto lb = a.lin(0, -2, 0, 2, {G(0, 0x8BC34A), G(1, 0x33691E)});
    for (int i = 0; i < 11; ++i) {
        const float x = 14.f + float(i) * 7.2f;
        a.xf(M::Rotation(i % 2 ? 60.f : 120.f, P(0, 0)) * M::Translation(x, swagY(x) + 3.f));
        a.fill(leaf.Get(), lb.Get());
    }
    a.at();
    for (int i = 0; i < 12; ++i) {
        const float x = 12.f + float(i) * (76.f / 11.f);
        marigoldBlossom(a, x, swagY(x), 6.4f, i % 2 == 0);
    }
    // Knots at the hanging points.
    for (float x : {9.f, 91.f}) {
        a.ell(x, 28, 4.f, 3.f, a.rad(x, 28, 4, 3, {G(0, 0xFF6F60), G(1, 0xB71C1C)}).Get());
        a.ellLine(x, 28, 4.f, 3.f, a.c(0x7A1010, .5f).Get(), .6f);
    }
}

void easterEgg(const Art& a, int variant) {
    auto egg = a.path().m(50, 16).c(66, 16, 78, 42, 78, 62).c(78, 80, 66, 92, 50, 92).c(34, 92, 22, 80, 22, 62).c(22, 42, 34, 16, 50, 16)
                   .z().done();
    a.ell(50, 92, 24, 2.6f, a.c(0x000000, .25f).Get());
    struct Pal { std::uint32_t hi, base, rim; };
    const Pal pals[3] = {{0xD2ECFF, 0x7DBDF0, 0x2F6FA8}, {0xFFE0EC, 0xF4A3C3, 0xB4466F}, {0xFFF6C8, 0xFFDF6E, 0xB98A10}};
    const Pal& p = pals[std::clamp(variant, 0, 2)];
    a.fill(egg.Get(), a.rad(44, 40, 40, 54, {G(0, p.hi), G(.55f, p.base), G(1, p.base)}, -4, -8).Get());
    a.clip(egg.Get());
    if (variant == 0) {
        a.rect(0, 42, 100, 46, a.c(0xFFD54F).Get());
        a.rect(0, 64, 100, 68, a.c(0xFFD54F).Get());
        auto zz = a.path().m(18, 55, false);
        for (int i = 0; i < 9; ++i) zz.l(23.f + float(i) * 8.f, i % 2 ? 51.f : 59.f);
        auto zg = zz.end().done();
        a.draw(zg.Get(), a.c(0xFFFFFF).Get(), 3.2f);
        auto pink = a.c(0xF06292);
        for (int i = 0; i < 4; ++i) a.ell(35.f + float(i) * 10.f, 33, 2.4f, 2.4f, pink.Get());
        for (int i = 0; i < 5; ++i) a.ell(30.f + float(i) * 10.f, 78, 2.4f, 2.4f, pink.Get());
    } else if (variant == 1) {
        a.rect(0, 38, 100, 46, a.c(0xFFF3C4).Get());
        a.rect(0, 66, 100, 74, a.c(0xA5E6C8).Get());
        auto wv = a.path().m(16, 56, false);
        for (int i = 0; i < 8; ++i) wv.q(20.f + float(i) * 9.f, i % 2 ? 61.f : 51.f, 24.5f + float(i) * 9.f, 56);
        auto wg = wv.end().done();
        a.draw(wg.Get(), a.c(0x8C6BD6).Get(), 2.6f);
        auto w = a.c(0xFFFFFF, .9f);
        a.ell(42, 28, 2, 2, w.Get());
        a.ell(52, 24, 2, 2, w.Get());
        a.ell(60, 31, 2, 2, w.Get());
        a.ell(48, 83, 2, 2, w.Get());
        a.ell(38, 80, 2, 2, w.Get());
        a.ell(60, 81, 2, 2, w.Get());
    } else {
        auto o = a.c(0xFF8A50), g = a.c(0x66BB6A);
        const float dots[][3] = {{34, 34, 3}, {62, 30, 3.5f}, {28, 60, 3}, {72, 60, 3}, {40, 80, 3.2f}, {62, 80, 3}, {50, 22, 2.2f}};
        for (int i = 0; i < 7; ++i) a.ell(dots[i][0], dots[i][1], dots[i][2], dots[i][2], (i % 2 ? g : o).Get());
        plumBlossom(a, 50, 55, 15, 0xFFFFFF, 0xFF9800);
    }
    a.unclip();
    a.fill(egg.Get(), a.rad(42, 44, 42, 52, {G(.6f, 0x000000, 0), G(1, 0x000000, .2f)}).Get());
    a.xf(M::Rotation(20.f, P(38, 33)));
    a.ell(38, 33, 5, 9, a.rad(38, 33, 5, 9, {G(0, 0xFFFFFF, .7f), G(1, 0xFFFFFF, 0)}).Get());
    a.at();
    a.draw(egg.Get(), a.c(p.rim, .55f).Get(), 1.f);
}

void sprout(const Art& a) {
    a.ell(50, 92, 30, 2.2f, a.c(0x000000, .25f).Get());
    auto stem = a.path().m(50, 82, false).c(50, 72, 48, 62, 50, 50).end().done();
    a.draw(stem.Get(), a.c(0x3B7A28).Get(), 3.6f);
    a.draw(stem.Get(), a.c(0x8BCB5A).Get(), 1.6f);
    auto leafL = a.path().m(50, 52).c(42, 40, 30, 34, 16, 36).c(22, 50, 38, 57, 50, 52).z().done();
    auto leafR = a.path().m(50, 48).c(56, 32, 70, 23, 86, 25).c(82, 42, 66, 52, 50, 48).z().done();
    for (auto* lf : {leafL.Get(), leafR.Get()}) {
        a.shadow(lf, 1.5f, .22f);
        a.fill(lf, a.lin(30, 25, 70, 57, {G(0, 0xB4E67A), G(.55f, 0x7CC24E), G(1, 0x3F8E2E)}).Get());
        a.draw(lf, a.c(0x2E6B1E, .55f).Get(), .9f);
    }
    auto ribs = a.path().m(48, 51, false).q(34, 42, 19, 37).end().m(52, 47, false).q(66, 34, 83, 27).end().done();
    a.draw(ribs.Get(), a.c(0xE6FFD0, .6f).Get(), .9f);
    auto soil = a.path().m(20, 92).c(24, 79, 38, 74, 50, 74).c(62, 74, 76, 79, 80, 92).z().done();
    a.fill(soil.Get(), a.lin(0, 74, 0, 92, {G(0, 0x9A6845), G(1, 0x5B3A22)}).Get());
    auto crumb = a.c(0xC79A72, .7f), dark = a.c(0x3E2616, .6f);
    a.ell(36, 84, 1.6f, 1.2f, crumb.Get());
    a.ell(58, 80, 1.4f, 1.f, crumb.Get());
    a.ell(66, 87, 1.6f, 1.2f, crumb.Get());
    a.ell(44, 88, 1.2f, .9f, dark.Get());
    a.ell(72, 84, 1.1f, .8f, dark.Get());
    a.draw(soil.Get(), a.c(0x3E2616, .5f).Get(), .9f);
}

void crystalCluster(const Art& a) {
    a.glow(50, 60, 44, 36, 0xC9A8FF, .3f);
    struct Cr { float x, y, ang, w, h; };
    const Cr list[] = {{30, 90, -46, 9, 16}, {71, 90, 42, 9, 17}, {39, 88, -22, 12, 30}, {62, 88, 20, 13, 32}, {50, 87, 0, 16, 50}};
    for (const Cr& c : list) {
        const float hw = c.w * .5f, tip = c.w * .9f;
        a.xf(M::Rotation(c.ang, P(0, 0)) * M::Translation(c.x, c.y));
        auto all = polygon(a.f, {P(-hw, 0), P(-hw, -c.h), P(0, -c.h - tip), P(hw, -c.h), P(hw, 0)});
        a.shadow(all.Get(), 1.5f, .25f);
        auto left = polygon(a.f, {P(-hw, 0), P(-hw, -c.h), P(0, -c.h - tip), P(0, 0)});
        auto right = polygon(a.f, {P(0, 0), P(0, -c.h - tip), P(hw, -c.h), P(hw, 0)});
        auto tipF = polygon(a.f, {P(-hw, -c.h), P(0, -c.h - tip), P(0, -c.h + c.w * .3f)});
        a.fill(left.Get(), a.lin(0, 0, 0, -c.h - tip, {G(0, 0x9A7BD6), G(1, 0xE9E0FF)}).Get());
        a.fill(right.Get(), a.lin(0, 0, 0, -c.h - tip, {G(0, 0x5B3E9E), G(1, 0xB79CEB)}).Get());
        a.fill(tipF.Get(), a.c(0xFFFFFF, .35f).Get());
        a.line(-hw + 1.f, -2, -hw + 1.f, -c.h + 1.f, a.c(0xFFFFFF, .55f).Get(), .8f);
        a.line(0, 0, 0, -c.h - tip, a.c(0xFFFFFF, .45f).Get(), .6f);
        a.draw(all.Get(), a.c(0x3E2A78, .55f).Get(), .9f);
    }
    a.at();
    auto rock = a.path().m(18, 93).c(20, 85, 34, 81, 50, 82).c(66, 81, 80, 85, 82, 93).z().done();
    a.fill(rock.Get(), a.lin(0, 81, 0, 93, {G(0, 0x9097A6), G(1, 0x555B6A)}).Get());
    a.draw(rock.Get(), a.c(0x30343E, .5f).Get(), .9f);
    sparkle(a, 54, 30, 6);
    sparkle(a, 36, 56, 3.5f, .8f);
}

// ---------- Tet / festive stickers ----------

void banhChung(const Art& a) {
    auto side = a.rg(9, 14, 91, 94, 8);
    auto top = a.rg(9, 8, 91, 88, 8);
    a.shadow(side.Get(), 2.5f, .3f);
    a.fill(side.Get(), a.lin(0, 80, 0, 94, {G(0, 0x2B6A2E), G(1, 0x1A4A1E)}).Get());
    a.fill(top.Get(), a.lin(9, 8, 91, 88, {G(0, 0x6CC46C), G(.55f, 0x3F9A45), G(1, 0x2A7432)}).Get());
    // Leaf folds and veins.
    a.clip(top.Get());
    auto vein = a.c(0xD8F5C8, .16f);
    for (int i = -4; i <= 5; ++i) {
        const float o = float(i) * 12.f;
        a.line(9.f + o, 8, 49.f + o, 88, vein.Get(), .8f);
    }
    auto fold = a.path().m(9, 44, false).q(40, 36, 91, 30).end().m(30, 8, false).q(26, 50, 34, 88).end().done();
    a.draw(fold.Get(), a.c(0x1E5A22, .5f).Get(), 1.4f);
    a.draw(fold.Get(), a.c(0xBFF0A8, .25f).Get(), .6f);
    a.unclip();
    a.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(12, 11, 88, 85), 6, 6), a.c(0xFFFFFF, .18f).Get(), 1.2f);
    // Bamboo strings, crossing in a grid.
    auto sDark = a.c(0x8C7440, .7f);
    for (float x : {34.f, 66.f}) {
        a.rect(x - 2.6f, 8, x + 2.6f, 94, sDark.Get());
        a.rect(x - 1.8f, 8, x + 1.8f, 94, a.lin(x - 1.8f, 0, x + 1.8f, 0, {G(0, 0xF6EBC4), G(1, 0xC9B276)}).Get());
    }
    for (float y : {35.f, 61.f}) {
        a.rect(7, y - 2.6f, 93, y + 2.6f, sDark.Get());
        a.rect(7, y - 1.8f, 93, y + 1.8f, a.lin(0, y - 1.8f, 0, y + 1.8f, {G(0, 0xF6EBC4), G(1, 0xC9B276)}).Get());
    }
    a.draw(side.Get(), a.c(0x10331A, .55f).Get(), 1.2f);
}

void mooncake(const Art& a) {
    const auto scallop = [&](float cx, float cy, float r) {
        auto pb = a.path();
        const int n = 14;
        const float br = r * std::sin(kPi / float(n)) * 1.08f;
        pb.m(cx + r, cy);
        for (int i = 1; i <= n; ++i) {
            const float t = float(i) * 2.f * kPi / float(n);
            pb.a(cx + std::cos(t) * r, cy + std::sin(t) * r, br, br);
        }
        return pb.z().done();
    };
    auto sideG = scallop(50, 54, 40);
    auto topG = scallop(50, 48, 40);
    a.shadow(sideG.Get(), 2.5f, .3f);
    a.fill(sideG.Get(), a.lin(0, 50, 0, 96, {G(0, 0xA8631F), G(1, 0x6E3A10)}).Get());
    a.fill(topG.Get(), a.rad(50, 48, 46, 46, {G(0, 0xF6CF8A), G(.55f, 0xE0A04E), G(1, 0xB8702A)}, -8, -10).Get());
    // Raised centre disc.
    a.ellLine(50.8f, 48.8f, 29, 29, a.c(0x8A4A14, .5f).Get(), 2.f);
    a.ellLine(49.4f, 47.4f, 29, 29, a.c(0xFFE6B0, .45f).Get(), 1.2f);
    // Embossed eight-petal flower.
    const auto petals = [&](float dx, float dy, ID2D1Brush* b) {
        for (int i = 0; i < 8; ++i) {
            a.xf(M::Rotation(45.f * float(i), P(50, 48)) * M::Translation(dx, dy));
            a.ell(50, 34, 5.6f, 10.5f, b);
        }
        a.xf(M::Translation(dx, dy));
        for (int i = 0; i < 8; ++i) {
            const float t = float(i) * kPi / 4.f + kPi / 8.f;
            a.ell(50.f + std::cos(t) * 23.f, 48.f + std::sin(t) * 23.f, 2.f, 2.f, b);
        }
        a.ell(50, 48, 5.5f, 5.5f, b);
        a.at();
    };
    petals(1.f, 1.2f, a.c(0x8A4A14, .55f).Get());
    petals(-.8f, -.8f, a.c(0xFFEBC0, .6f).Get());
    petals(0, 0, a.rad(50, 48, 30, 30, {G(0, 0xF0BE70), G(1, 0xD88F3E)}).Get());
    a.ellLine(50, 48, 3, 3, a.c(0x9C5A1C, .5f).Get(), .8f);
    a.xf(M::Rotation(-35.f, P(30, 26)));
    a.ell(30, 26, 14, 5, a.rad(30, 26, 14, 5, {G(0, 0xFFFFFF, .35f), G(1, 0xFFFFFF, 0)}).Get());
    a.at();
    a.draw(topG.Get(), a.c(0x7A3E12, .5f).Get(), 1.f);
    a.draw(sideG.Get(), a.c(0x4A260A, .55f).Get(), 1.2f);
}

void firecracker(const Art& a) {
    // Cord.
    a.line(50, 12, 50, 84, a.c(0x7A1010).Get(), 2.4f);
    a.line(50, 12, 50, 84, a.c(0xF2B636, .7f).Get(), .8f);
    auto body = a.rg(-15, -6, 15, 6, 2.5f);
    auto red = a.lin(0, -6, 0, 6, {G(0, 0xFF6A5C), G(.45f, 0xE0281E), G(1, 0x8E0F0C)});
    auto gold = a.lin(0, -6, 0, 6, {G(0, 0xFFF0A0), G(.5f, 0xF2B636), G(1, 0xA87308)});
    for (int row = 0; row < 4; ++row) {
        const float y = 20.f + float(row) * 16.f;
        for (int side = 0; side < 2; ++side) {
            const float cx = side == 0 ? 36.5f : 63.5f, ang = side == 0 ? -24.f : 24.f;
            a.xf(M::Rotation(ang, P(0, 0)) * M::Translation(cx, y + 6.f));
            a.shadow(body.Get(), 1.6f, .3f);
            a.fill(body.Get(), red.Get());
            const float outer = side == 0 ? -1.f : 1.f;
            a.rect(outer * 12.f - 1.5f, -6, outer * 12.f + 1.5f, 6, gold.Get());
            a.rect(-outer * 12.f - 1.5f, -6, -outer * 12.f + 1.5f, 6, gold.Get());
            a.xf(M::Rotation(45.f, P(0, 0)) * M::Rotation(ang, P(0, 0)) * M::Translation(cx, y + 6.f));
            a.rect(-2.6f, -2.6f, 2.6f, 2.6f, gold.Get());
            a.xf(M::Rotation(ang, P(0, 0)) * M::Translation(cx, y + 6.f));
            a.ell(outer * 15.f, 0, 1.6f, 5.4f, a.c(0x6E0A08).Get());
            a.line(outer * 15.f, 0, outer * 19.f, -2.f, a.c(0x5A3A1A).Get(), 1.f);
            a.draw(body.Get(), a.c(0x5A0806, .5f).Get(), .8f);
        }
    }
    a.at();
    // Gold knot on top and tassel at the bottom.
    a.xf(M::Rotation(45.f, P(50, 11)));
    a.rr(43, 4, 57, 18, 2.5f, a.lin(43, 4, 57, 18, {G(0, 0xFFF0A0), G(.5f, 0xF2B636), G(1, 0xA87308)}).Get());
    a.rr(46.5f, 7.5f, 53.5f, 14.5f, 1.5f, a.c(0xD32F2F).Get());
    a.at();
    a.ell(50, 85, 4, 3.2f, a.rad(50, 85, 4, 3.2f, {G(0, 0xFFF0A0), G(1, 0xB07A10)}).Get());
    auto tas = a.path().m(47.5f, 87).l(44, 97).q(50, 99, 56, 97).l(52.5f, 87).z().done();
    a.fill(tas.Get(), a.lin(44, 0, 56, 0, {G(0, 0xF0453A), G(1, 0x9E1B1B)}).Get());
    a.line(48.5f, 90, 47.5f, 96.5f, a.c(0xFFB0A0, .5f).Get(), .6f);
    a.line(51.5f, 90, 52.5f, 96.5f, a.c(0x6E0A08, .5f).Get(), .6f);
}

void kumquat(const Art& a) {
    // Trunk.
    auto trunk = a.path().m(50, 70, false).c(50, 60, 47, 54, 49, 44).end().m(49, 58, false).q(42, 52, 38, 48).end()
                     .m(50, 56, false).q(58, 50, 62, 46).end().done();
    a.draw(trunk.Get(), a.c(0x5D3A1E).Get(), 3.4f);
    // Foliage clusters.
    struct C3 { float x, y, r; };
    const C3 fol[] = {{50, 32, 24}, {29, 40, 17}, {71, 40, 17}, {37, 18, 15}, {63, 18, 15}, {40, 52, 15}, {60, 52, 15}};
    for (const C3& f : fol) a.ell(f.x + .5f, f.y + 2.f, f.r, f.r, a.c(0x000000, .22f).Get());
    for (const C3& f : fol) a.ell(f.x, f.y, f.r, f.r, a.c(0x1F5A22).Get());
    for (const C3& f : fol)
        a.ell(f.x, f.y, f.r - 1.5f, f.r - 1.5f,
              a.rad(f.x, f.y, f.r, f.r, {G(0, 0x6CBF5A), G(.6f, 0x3F8E3A), G(1, 0x2A6E2C)}, -f.r * .3f, -f.r * .35f).Get());
    // Leaf highlights.
    auto leaf = a.path().m(0, 0).c(2, -2, 6, -2, 8, 0).c(6, 2, 2, 2, 0, 0).z().done();
    auto lb = a.c(0xA6E07E, .55f);
    const float lv[][3] = {{30, 30, -30}, {44, 12, -10}, {62, 10, 20}, {74, 30, 40}, {20, 42, -70}, {56, 26, 10}, {36, 44, -40},
                           {66, 44, 30}, {48, 40, 80}, {80, 44, 70}, {28, 54, -100}, {58, 58, 120}};
    for (const auto& l : lv) {
        a.xf(M::Rotation(l[2], P(0, 0)) * M::Translation(l[0], l[1]));
        a.fill(leaf.Get(), lb.Get());
    }
    a.at();
    // Fruit.
    const float fr[][2] = {{40, 22}, {57, 16}, {29, 36}, {47, 32}, {66, 30}, {20, 46}, {39, 46}, {58, 42}, {78, 46},
                           {32, 58}, {50, 56}, {68, 57}, {46, 9}};
    for (const auto& f : fr) {
        a.ell(f[0] + .4f, f[1] + 1.f, 4.4f, 4.4f, a.c(0x1A3A10, .45f).Get());
        a.ell(f[0], f[1], 4.4f, 4.4f, a.rad(f[0], f[1], 4.6f, 4.6f, {G(0, 0xFFE08A), G(.5f, 0xFFA000), G(1, 0xE06000)}, -1.4f, -1.6f).Get());
        a.ell(f[0] - 1.4f, f[1] - 1.6f, 1.2f, .9f, a.c(0xFFFFFF, .8f).Get());
        a.ell(f[0], f[1] - 4.f, 1.f, .7f, a.c(0x2E6B1E).Get());
    }
    // Glazed pot.
    auto pot = a.path().m(30, 72).l(70, 72).l(65, 93).q(64.5f, 96, 61.5f, 96).l(38.5f, 96).q(35.5f, 96, 35, 93).z().done();
    a.shadow(pot.Get(), 2.f, .3f);
    a.fill(pot.Get(), a.lin(30, 0, 70, 0, {G(0, 0xF0544A), G(.4f, 0xD32F2F), G(1, 0x8E1414)}).Get());
    a.rect(32.5f, 80, 67.5f, 83, a.c(0xF2B636).Get());
    a.ell(50, 88.5f, 3.4f, 3.4f, a.c(0xF2B636).Get());
    a.ell(50, 88.5f, 1.6f, 1.6f, a.c(0xD32F2F).Get());
    a.draw(pot.Get(), a.c(0x5A0A0A, .55f).Get(), 1.f);
    auto rim = a.rg(26, 67, 74, 73, 2.5f);
    a.shadow(rim.Get(), 1.2f, .25f);
    a.fill(rim.Get(), a.lin(0, 67, 0, 73, {G(0, 0xFF7A6A), G(1, 0xB71C1C)}).Get());
    a.draw(rim.Get(), a.c(0x5A0A0A, .55f).Get(), .8f);
    a.fill(pot.Get(), a.lin(30, 0, 50, 0, {G(0, 0xFFFFFF, .2f), G(1, 0xFFFFFF, 0)}).Get());
}

}  // namespace

bool paintSpriteArtA(ID2D1DeviceContext* dc, ID2D1Factory1* factory, SpriteKind k, int variant, float size) {
    if (!dc || !factory || size <= 0.f) return false;
    Art a{dc, factory, M::Scale(size / 100.f, size / 100.f), nullptr};
    static_cast<ID2D1Factory*>(factory)->CreateStrokeStyle(
        D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0,
        &a.round);
    a.at();
    bool ok = true;
    switch (k) {
    case SpriteKind::LuckyEnvelope: luckyEnvelope(a); break;
    case SpriteKind::LotusPetal: lotusPetal(a); break;
    case SpriteKind::BambooLeaf: bambooLeaf(a); break;
    case SpriteKind::Clover: clover(a); break;
    case SpriteKind::GoldCoin: goldCoin(a); break;
    case SpriteKind::GoldStar: goldStar(a); break;
    case SpriteKind::WhiteFeather: whiteFeather(a); break;
    case SpriteKind::TulipPetal: tulipPetal(a); break;
    case SpriteKind::MarigoldPetal: marigoldPetal(a); break;
    case SpriteKind::Candy: candy(a, variant); break;
    case SpriteKind::PaperLetter: paperLetter(a); break;
    case SpriteKind::CrystalHeart: crystalHeart(a); break;
    case SpriteKind::GlowSpore: glowSpore(a); break;
    case SpriteKind::WhiteChocolate: whiteChocolate(a); break;
    case SpriteKind::GraduationCap: graduationCap(a); break;
    case SpriteKind::PixelCoin: pixelCoin(dc, size); break;
    case SpriteKind::SkyLantern: skyLantern(a, variant); break;
    case SpriteKind::WaterLantern: waterLantern(a, variant); break;
    case SpriteKind::VietnamFlag: vietnamFlag(a); break;
    case SpriteKind::WishStrip: wishStrip(a, variant); break;
    case SpriteKind::DiyaLamp: diyaLamp(a); break;
    case SpriteKind::Candle: candle(a); break;
    case SpriteKind::MarigoldGarland: marigoldGarland(a); break;
    case SpriteKind::EasterEgg: easterEgg(a, variant); break;
    case SpriteKind::Sprout: sprout(a); break;
    case SpriteKind::CrystalCluster: crystalCluster(a); break;
    case SpriteKind::BanhChung: banhChung(a); break;
    case SpriteKind::Mooncake: mooncake(a); break;
    case SpriteKind::Firecracker: firecracker(a); break;
    case SpriteKind::Kumquat: kumquat(a); break;
    default: ok = false; break;
    }
    dc->SetTransform(M::Identity());
    return ok;
}

}  // namespace mc::effects
