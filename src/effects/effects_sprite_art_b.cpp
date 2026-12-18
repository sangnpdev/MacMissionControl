#include "effects/effects_sprite_art.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

// Painter B: flyers, walkers, sky backdrops and the Christmas / celebration stickers. Every sprite is drawn in a
// 100 x 100 design space (the base transform scales it to the bitmap), except the pixel critters, which are drawn on
// an integer pixel grid with aliasing so the blocks stay crisp.

namespace mc::effects {

using Microsoft::WRL::ComPtr;
using namespace art;

namespace {

constexpr float kPi = 3.14159265358979323846f;
using M3 = D2D1::Matrix3x2F;
using Stops = std::initializer_list<std::pair<float, D2D1_COLOR_F>>;

D2D1_POINT_2F pt(float x, float y) { return D2D1::Point2F(x, y); }

// Path builder: M/L/Q/C like SVG, Z closes, O ends an open figure (for strokes).
class Path {
public:
    explicit Path(ID2D1Factory1* f) {
        if (SUCCEEDED(f->CreatePathGeometry(&geo_)) && SUCCEEDED(geo_->Open(&sink_))) sink_->SetFillMode(D2D1_FILL_MODE_WINDING);
        else sink_.Reset();
    }
    Path& M(float x, float y) {
        Z();
        if (sink_) sink_->BeginFigure(pt(x, y), D2D1_FIGURE_BEGIN_FILLED);
        open_ = true;
        return *this;
    }
    Path& L(float x, float y) {
        if (sink_ && open_) sink_->AddLine(pt(x, y));
        return *this;
    }
    Path& Q(float x1, float y1, float x, float y) {
        if (sink_ && open_) sink_->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pt(x1, y1), pt(x, y)));
        return *this;
    }
    Path& C(float x1, float y1, float x2, float y2, float x, float y) {
        if (sink_ && open_) sink_->AddBezier(D2D1::BezierSegment(pt(x1, y1), pt(x2, y2), pt(x, y)));
        return *this;
    }
    Path& Z() {
        if (sink_ && open_) sink_->EndFigure(D2D1_FIGURE_END_CLOSED);
        open_ = false;
        return *this;
    }
    Path& O() {
        if (sink_ && open_) sink_->EndFigure(D2D1_FIGURE_END_OPEN);
        open_ = false;
        return *this;
    }
    ComPtr<ID2D1PathGeometry> done() {
        if (sink_) {
            Z();
            sink_->Close();
            sink_.Reset();
        }
        return geo_;
    }

private:
    ComPtr<ID2D1PathGeometry> geo_;
    ComPtr<ID2D1GeometrySink> sink_;
    bool open_ = false;
};

struct Ctx {
    ID2D1DeviceContext* dc;
    ID2D1Factory1* f;
    M3 base;
    ComPtr<ID2D1StrokeStyle> round;
    void at(const M3& m) const { dc->SetTransform(m * base); }
    void home() const { dc->SetTransform(base); }
    void shift(float x, float y) {
        base = M3::Translation(x, y) * base;
        home();
    }
    Path path() const { return Path(f); }
};

ComPtr<ID2D1LinearGradientBrush> lin(const Ctx& c, float x0, float y0, float x1, float y1, Stops s) {
    return linear(c.dc, pt(x0, y0), pt(x1, y1), s);
}
ComPtr<ID2D1RadialGradientBrush> rad(const Ctx& c, float x, float y, float rx, float ry, Stops s, float ox = 0.f, float oy = 0.f) {
    return radial(c.dc, pt(x, y), rx, ry, s, pt(ox, oy));
}
ComPtr<ID2D1SolidColorBrush> sol(const Ctx& c, std::uint32_t hex, float a = 1.f) { return solid(c.dc, hex, a); }

ComPtr<ID2D1EllipseGeometry> ell(const Ctx& c, float x, float y, float rx, float ry) {
    ComPtr<ID2D1EllipseGeometry> g;
    c.f->CreateEllipseGeometry(D2D1::Ellipse(pt(x, y), rx, ry), &g);
    return g;
}
ComPtr<ID2D1RoundedRectangleGeometry> rrect(const Ctx& c, float l, float t, float r, float b, float rr) {
    ComPtr<ID2D1RoundedRectangleGeometry> g;
    c.f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rr, rr), &g);
    return g;
}

void fillE(const Ctx& c, float x, float y, float rx, float ry, ID2D1Brush* b) { c.dc->FillEllipse(D2D1::Ellipse(pt(x, y), rx, ry), b); }
void ringE(const Ctx& c, float x, float y, float rx, float ry, ID2D1Brush* b, float w) {
    c.dc->DrawEllipse(D2D1::Ellipse(pt(x, y), rx, ry), b, w);
}
void line(const Ctx& c, float x0, float y0, float x1, float y1, ID2D1Brush* b, float w) {
    c.dc->DrawLine(pt(x0, y0), pt(x1, y1), b, w, c.round.Get());
}
void stroke(const Ctx& c, ID2D1Geometry* g, ID2D1Brush* b, float w) { c.dc->DrawGeometry(g, b, w, c.round.Get()); }

// Soft radial glow that fades to nothing at r.
void glow(const Ctx& c, float x, float y, float r, std::uint32_t hex, float a) {
    auto b = rad(c, x, y, r, r, {{0.f, rgb(hex, a)}, {0.4f, rgb(hex, a * 0.4f)}, {1.f, rgb(hex, 0.f)}});
    fillE(c, x, y, r, r, b.Get());
}
// Soft white highlight.
void gloss(const Ctx& c, float x, float y, float rx, float ry, float a) {
    auto b = rad(c, x, y, rx, ry, {{0.f, rgb(0xFFFFFF, a)}, {1.f, rgb(0xFFFFFF, 0.f)}});
    fillE(c, x, y, rx, ry, b.Get());
}

// Gentle drop shadow under a shape: a translucent offset fill with a few widening strokes for a soft edge.
void shadow(const Ctx& c, ID2D1Geometry* g, float dy = 1.6f, float a = 0.25f) {
    M3 t;
    c.dc->GetTransform(&t);
    c.dc->SetTransform(M3::Translation(0.f, dy) * t);
    auto b = sol(c, 0x000000, a * 0.4f);
    c.dc->FillGeometry(g, b.Get());
    auto e = sol(c, 0x000000, a * 0.16f);
    for (float w : {4.5f, 3.f, 1.5f}) c.dc->DrawGeometry(g, e.Get(), w, c.round.Get());
    c.dc->SetTransform(t);
}

// Shadow, fill and a thin rim so the shape reads on both dark and light backgrounds.
void body(const Ctx& c, ID2D1Geometry* g, ID2D1Brush* fill, std::uint32_t rim, float rimA = 0.4f, float shadowA = 0.25f,
          float rimW = 0.8f) {
    if (shadowA > 0.f) shadow(c, g, 1.5f, shadowA);
    c.dc->FillGeometry(g, fill);
    if (rimA > 0.f) {
        auto r = sol(c, rim, rimA);
        c.dc->DrawGeometry(g, r.Get(), rimW, c.round.Get());
    }
}

ComPtr<ID2D1Geometry> unite(const Ctx& c, std::initializer_list<ID2D1Geometry*> gs) {
    ComPtr<ID2D1Geometry> acc;
    for (ID2D1Geometry* g : gs) {
        if (!acc) {
            acc = g;
            continue;
        }
        ComPtr<ID2D1PathGeometry> out;
        ComPtr<ID2D1GeometrySink> s;
        if (FAILED(c.f->CreatePathGeometry(&out)) || FAILED(out->Open(&s))) return acc;
        acc->CombineWithGeometry(g, D2D1_COMBINE_MODE_UNION, nullptr, 0.02f, s.Get());
        s->Close();
        acc = out;
    }
    return acc;
}

ComPtr<ID2D1Geometry> widen(const Ctx& c, ID2D1Geometry* g, float w) {
    ComPtr<ID2D1PathGeometry> out;
    ComPtr<ID2D1GeometrySink> s;
    if (FAILED(c.f->CreatePathGeometry(&out)) || FAILED(out->Open(&s))) return nullptr;
    s->SetFillMode(D2D1_FILL_MODE_WINDING);
    g->Widen(w, c.round.Get(), nullptr, 0.02f, s.Get());
    s->Close();
    // Widen leaves overlapping pieces; a union with itself cleans them into one outline.
    ComPtr<ID2D1PathGeometry> clean;
    ComPtr<ID2D1GeometrySink> s2;
    if (FAILED(c.f->CreatePathGeometry(&clean)) || FAILED(clean->Open(&s2))) return out;
    out->Outline(nullptr, 0.02f, s2.Get());
    s2->Close();
    return clean;
}

// Clips everything drawn while it lives to a geometry (in the transform current at construction).
class Clip {
public:
    Clip(const Ctx& c, ID2D1Geometry* g) : dc_(c.dc) { dc_->PushLayer(D2D1::LayerParameters1(D2D1::InfiniteRect(), g), nullptr); }
    ~Clip() { dc_->PopLayer(); }
    Clip(const Clip&) = delete;
    Clip& operator=(const Clip&) = delete;

private:
    ID2D1DeviceContext* dc_;
};

// Pointed leaf from (x, y) along angle deg.
void leaf(const Ctx& c, float x, float y, float len, float wid, float deg, ID2D1Brush* fill, ID2D1Brush* vein) {
    c.at(M3::Rotation(deg) * M3::Translation(x, y));
    auto g = c.path().M(0, 0).Q(len * 0.45f, -wid, len, 0).Q(len * 0.55f, wid, 0, 0).done();
    c.dc->FillGeometry(g.Get(), fill);
    if (vein) line(c, len * 0.08f, 0, len * 0.8f, 0, vein, std::max(0.4f, wid * 0.18f));
    c.home();
}

// Star with n points (outer r, inner ri), first point straight up.
ComPtr<ID2D1PathGeometry> starN(const Ctx& c, float x, float y, int n, float r, float ri, float rot = 0.f) {
    Path p(c.f);
    for (int i = 0; i < n * 2; ++i) {
        const float a = -kPi * 0.5f + rot + float(i) * kPi / float(n);
        const float rr = (i % 2 == 0) ? r : ri;
        if (i == 0) p.M(x + std::cos(a) * rr, y + std::sin(a) * rr);
        else p.L(x + std::cos(a) * rr, y + std::sin(a) * rr);
    }
    return p.done();
}

// Open spiral: from radius r at angle a0 inwards over `turns` turns (dir +1 clockwise on screen).
ComPtr<ID2D1PathGeometry> spiral(const Ctx& c, float x, float y, float r, float turns, float a0, float dir) {
    Path p(c.f);
    constexpr int kSteps = 48;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = float(i) / float(kSteps);
        const float a = a0 + dir * t * turns * 2.f * kPi;
        const float rr = r * (1.f - 0.82f * t);
        if (i == 0) p.M(x + std::cos(a) * rr, y + std::sin(a) * rr);
        else p.L(x + std::cos(a) * rr, y + std::sin(a) * rr);
    }
    p.O();
    return p.done();
}

// ===================================================================== flyers

void dove(Ctx& c) {
    c.shift(0.f, 12.f);
    const std::uint32_t rim = 0x5F7790;
    auto feather = lin(c, 50, 0, 50, 72, {{0.f, rgb(0xFFFFFF)}, {0.6f, rgb(0xF4F7FB)}, {1.f, rgb(0xD2DCE8)}});
    auto farWing = c.path().M(62, 46).C(69, 30, 67, 13, 57, 4).Q(51, 9, 49, 15).Q(44, 20, 47, 26).Q(43, 32, 49, 36).Q(49, 42, 55, 46).done();
    body(c, farWing.Get(), sol(c, 0xD5DFEA).Get(), rim, 0.45f, 0.12f);
    auto tail = c.path().M(26, 54).C(18, 50, 10, 46, 3, 46).Q(6, 50, 4, 53).Q(8, 55, 5, 59).Q(10, 61, 7, 65).C(14, 64, 21, 62, 28, 60).done();
    body(c, tail.Get(), feather.Get(), rim);
    auto torso = c.path().M(20, 57).C(32, 46, 56, 41, 72, 43).C(85, 46, 84, 60, 72, 65).C(56, 71, 34, 68, 20, 57).done();
    auto head = ell(c, 77, 46, 10.5f, 9.5f);
    auto whole = unite(c, {torso.Get(), head.Get()});
    body(c, whole.Get(), feather.Get(), rim);
    gloss(c, 74, 41, 7, 4.5f, 0.9f);
    auto beak = c.path().M(85.5f, 43.5f).C(90, 44.5f, 94, 46.5f, 96, 48.5f).C(93, 50, 89, 51, 85.5f, 51).done();
    body(c, beak.Get(), lin(c, 86, 44, 86, 51, {{0.f, rgb(0xFFC766)}, {1.f, rgb(0xE08A2A)}}).Get(), 0x9A5A12, 0.4f, 0.f, 0.6f);
    fillE(c, 80.5f, 44.5f, 1.9f, 2.1f, sol(c, 0x26313D).Get());
    fillE(c, 81.1f, 43.8f, 0.6f, 0.6f, sol(c, 0xFFFFFF).Get());
    auto wing = c.path().M(60, 49).C(62, 30, 52, 12, 36, 2).Q(26, 5, 24, 13).Q(17, 17, 21, 24).Q(16, 30, 25, 34).Q(22, 40, 33, 42).Q(35, 49, 46, 51).done();
    body(c, wing.Get(), lin(c, 30, 0, 60, 50, {{0.f, rgb(0xFFFFFF)}, {1.f, rgb(0xE6ECF3)}}).Get(), rim, 0.45f, 0.18f);
    auto vein = sol(c, rim, 0.3f);
    const D2D1_POINT_2F tips[] = {{28, 12}, {25, 24}, {29, 33}, {37, 41}};
    for (const auto& t : tips) line(c, 55, 46, t.x, t.y, vein.Get(), 0.6f);
    // Olive sprig held in the beak.
    auto stem = c.path().M(91, 49.5f).Q(93, 57, 86, 63).O().done();
    stroke(c, stem.Get(), sol(c, 0x7A6A35).Get(), 1.1f);
    auto green = lin(c, 80, 50, 96, 66, {{0.f, rgb(0x9CC65A)}, {1.f, rgb(0x5E8C2A)}});
    leaf(c, 92, 54, 7, 2.3f, 35, green.Get(), nullptr);
    leaf(c, 90, 58, 7, 2.3f, 150, green.Get(), nullptr);
    leaf(c, 88, 61, 6.5f, 2.2f, 40, green.Get(), nullptr);
    leaf(c, 86, 63, 6, 2.f, 120, green.Get(), nullptr);
}

void paperPlane(Ctx& c) {
    c.shift(0.f, 4.f);
    const std::uint32_t rim = 0x4E6A8A;
    auto trail = sol(c, 0x8FB3DA, 0.55f);
    line(c, 2, 50, 16, 48, trail.Get(), 1.4f);
    line(c, 6, 58, 22, 55, trail.Get(), 1.4f);
    line(c, 0, 42, 10, 41, trail.Get(), 1.2f);
    auto farWing = polygon(c.f, {pt(12, 20), pt(95, 47), pt(34, 42)});
    body(c, farWing.Get(), lin(c, 12, 20, 60, 46, {{0.f, rgb(0xC3D3E6)}, {1.f, rgb(0xE2EAF4)}}).Get(), rim, 0.45f, 0.15f, 0.7f);
    auto keel = polygon(c.f, {pt(36, 53), pt(95, 47), pt(48, 71)});
    body(c, keel.Get(), lin(c, 40, 50, 60, 72, {{0.f, rgb(0xB6C8DC)}, {1.f, rgb(0x8EA6C2)}}).Get(), rim, 0.45f, 0.22f, 0.7f);
    auto wing = polygon(c.f, {pt(6, 31), pt(95, 47), pt(36, 54)});
    body(c, wing.Get(), lin(c, 6, 30, 70, 54, {{0.f, rgb(0xFFFFFF)}, {0.7f, rgb(0xF3F7FC)}, {1.f, rgb(0xDCE6F2)}}).Get(), rim, 0.5f,
         0.2f, 0.7f);
    line(c, 22, 39.5f, 92, 47, sol(c, rim, 0.25f).Get(), 0.6f);
    gloss(c, 40, 40, 16, 4, 0.6f);
}

void bat(Ctx& c) {
    c.shift(0.f, 4.f);
    const std::uint32_t rim = 0xC9B8EE;
    auto wingFill = lin(c, 0, 26, 0, 60, {{0.f, rgb(0x6E52A0)}, {1.f, rgb(0x3E2B63)}});
    auto wingG = c.path().M(43, 47).C(33, 31, 17, 25, 3, 29).Q(8, 37, 5, 46).Q(12, 42, 17, 50).Q(23, 44, 28, 54).Q(35, 48, 42, 58).done();
    auto bone = sol(c, 0xA58BD6, 0.45f);
    for (int side = 0; side < 2; ++side) {
        if (side == 1) c.at(M3::Scale(-1.f, 1.f, pt(50, 0)));
        body(c, wingG.Get(), wingFill.Get(), rim, 0.45f, 0.25f);
        line(c, 40, 47, 6, 31, bone.Get(), 0.8f);
        line(c, 36, 47, 16, 48, bone.Get(), 0.7f);
        line(c, 38, 49, 27, 52, bone.Get(), 0.7f);
        c.home();
    }
    auto earL = c.path().M(39, 43).L(37, 26).Q(45, 30, 47, 38).Z().done();
    auto earR = c.path().M(61, 43).L(63, 26).Q(55, 30, 53, 38).Z().done();
    auto head = ell(c, 50, 51, 14, 13.5f);
    auto all = unite(c, {head.Get(), earL.Get(), earR.Get()});
    body(c, all.Get(), rad(c, 50, 50, 18, 18, {{0.f, rgb(0x8A6BC0)}, {1.f, rgb(0x4A3474)}}, -4, -5).Get(), rim, 0.5f, 0.25f);
    auto pink = sol(c, 0xF4A7C8, 0.85f);
    auto ei = c.path().M(40, 40).L(38.6f, 30).Q(43, 33, 44.5f, 38).Z().done();
    c.dc->FillGeometry(ei.Get(), pink.Get());
    auto er = c.path().M(60, 40).L(61.4f, 30).Q(57, 33, 55.5f, 38).Z().done();
    c.dc->FillGeometry(er.Get(), pink.Get());
    fillE(c, 50, 58, 8, 6, sol(c, 0xA48AD4, 0.5f).Get());
    auto white = sol(c, 0xFFFFFF);
    auto dark = sol(c, 0x1E1430);
    fillE(c, 45.5f, 49.5f, 4.3f, 4.8f, white.Get());
    fillE(c, 56, 49.5f, 4.3f, 4.8f, white.Get());
    fillE(c, 47.2f, 50.3f, 2.5f, 2.9f, dark.Get());
    fillE(c, 57.7f, 50.3f, 2.5f, 2.9f, dark.Get());
    fillE(c, 47.9f, 49.2f, 0.9f, 0.9f, white.Get());
    fillE(c, 58.4f, 49.2f, 0.9f, 0.9f, white.Get());
    fillE(c, 42, 56, 2.8f, 1.8f, sol(c, 0xFF8FB8, 0.6f).Get());
    fillE(c, 59.5f, 56, 2.8f, 1.8f, sol(c, 0xFF8FB8, 0.6f).Get());
    auto mouth = c.path().M(48, 56.5f).Q(51, 59, 54, 56.5f).O().done();
    stroke(c, mouth.Get(), dark.Get(), 0.9f);
    auto fang = polygon(c.f, {pt(52.2f, 57.4f), pt(54, 57), pt(53.3f, 59.6f)});
    c.dc->FillGeometry(fang.Get(), white.Get());
    gloss(c, 45, 44, 6, 3, 0.25f);
}

void ghost(Ctx& c) {
    const std::uint32_t rim = 0x7886B8;
    glow(c, 56, 46, 44, 0xDDE6FF, 0.35f);
    auto g = c.path()
                 .M(89, 46)
                 .C(89, 24, 74, 15, 61, 15)
                 .C(46, 15, 37, 26, 35, 38)
                 .C(28, 46, 18, 51, 4, 49)
                 .C(11, 57, 19, 62, 26, 64)
                 .Q(30, 72, 38, 68)
                 .Q(44, 77, 52, 71)
                 .Q(59, 79, 67, 71)
                 .Q(77, 74, 83, 64)
                 .C(87, 58, 89, 52, 89, 46)
                 .done();
    body(c, g.Get(), lin(c, 40, 15, 50, 78, {{0.f, rgb(0xFFFFFF)}, {0.6f, rgb(0xF4F6FF)}, {1.f, rgb(0xCDD6F4)}}).Get(), rim, 0.5f, 0.22f);
    gloss(c, 58, 26, 14, 7, 0.9f);
    auto dark = sol(c, 0x2A2F4A);
    fillE(c, 67, 39, 2.9f, 4.1f, dark.Get());
    fillE(c, 79, 39, 2.9f, 4.1f, dark.Get());
    auto white = sol(c, 0xFFFFFF);
    fillE(c, 67.9f, 37.6f, 1.f, 1.1f, white.Get());
    fillE(c, 79.9f, 37.6f, 1.f, 1.1f, white.Get());
    fillE(c, 62.5f, 47, 3.3f, 2, sol(c, 0xFF9EC2, 0.55f).Get());
    fillE(c, 84, 46, 2.8f, 2, sol(c, 0xFF9EC2, 0.55f).Get());
    fillE(c, 73.5f, 48, 2.1f, 2.6f, sol(c, 0x4A3050).Get());
    fillE(c, 73.5f, 49.2f, 1.2f, 1.f, sol(c, 0xFF7B9C).Get());
}

void lacBird(Ctx& c) {
    c.shift(0.f, 3.f);
    const std::uint32_t rim = 0x4E3210;
    auto gold = lin(c, 0, 8, 0, 86, {{0.f, rgb(0xF8DA8A)}, {0.45f, rgb(0xDDA94A)}, {1.f, rgb(0x96612A)}});
    auto engr = sol(c, 0x6A4414, 0.6f);
    // Tail plumes trailing behind.
    auto tail = c.path()
                    .M(33, 52).C(23, 47, 13, 39, 2, 36).C(12, 43, 21, 50, 30, 55)
                    .M(33, 54).C(21, 53, 11, 51, 1, 53).C(11, 56, 21, 58, 31, 57)
                    .M(33, 56).C(23, 60, 13, 67, 4, 73).C(15, 67, 23, 62, 33, 59)
                    .done();
    body(c, tail.Get(), gold.Get(), rim, 0.45f, 0.2f);
    auto lower = c.path().M(40, 55).C(40, 66, 34, 76, 24, 85).C(33, 82, 41, 76, 48, 69).C(51, 64, 53, 60, 53, 56).done();
    body(c, lower.Get(), lin(c, 0, 55, 0, 86, {{0.f, rgb(0xC89238)}, {1.f, rgb(0x8A5A22)}}).Get(), rim, 0.45f, 0.15f);
    for (int i = 1; i <= 5; ++i) {
        const float t = float(i) / 6.f;
        line(c, 40 - 15 * t, 56 + 28 * t, 53 - 26 * t, 57 + 26 * t, engr.Get(), 0.7f);
    }
    auto torso = c.path().M(28, 54).C(36, 46, 52, 43, 64, 45).C(70, 46, 72, 52, 66, 56).C(54, 61, 38, 61, 28, 57).done();
    auto neck = c.path().M(60, 47).C(66, 40, 70, 34, 74.5f, 30.5f).L(80, 34.5f).C(76, 40, 71, 47, 68, 54).done();
    auto head = ell(c, 77, 32.5f, 5.4f, 4.7f);
    auto beak = polygon(c.f, {pt(79.5f, 29.8f), pt(99, 42.5f), pt(80.5f, 35.8f)});
    auto all = unite(c, {torso.Get(), neck.Get(), head.Get(), beak.Get()});
    // Crest plumes behind the head.
    auto crest = c.path().M(75, 29).Q(70, 18, 59, 14).O().M(77, 28).Q(75, 16, 67, 8).O().M(74, 30).Q(66, 24, 56, 23).O().done();
    stroke(c, crest.Get(), sol(c, 0x9A6A28).Get(), 1.5f);
    fillE(c, 59, 14, 1.6f, 1.6f, gold.Get());
    fillE(c, 67, 8, 1.6f, 1.6f, gold.Get());
    fillE(c, 56, 23, 1.5f, 1.5f, gold.Get());
    body(c, all.Get(), gold.Get(), rim, 0.45f, 0.22f);
    line(c, 81, 33.4f, 97, 42, engr.Get(), 0.5f);
    auto upper = c.path().M(40, 48).C(38, 36, 32, 22, 21, 9).C(32, 13, 43, 22, 50, 32).C(54, 38, 56, 44, 54, 48).done();
    body(c, upper.Get(), lin(c, 20, 8, 50, 48, {{0.f, rgb(0xFBE2A0)}, {1.f, rgb(0xC48C36)}}).Get(), rim, 0.45f, 0.18f);
    for (int i = 1; i <= 5; ++i) {
        const float t = float(i) / 6.f;
        line(c, 40 - 18 * t, 48 - 38 * t, 54 - 31 * t, 48 - 38 * t, engr.Get(), 0.7f);
    }
    // Engraved circle-and-dot motifs along the body and the eye ring.
    for (float x : {38.f, 46.f, 54.f}) {
        ringE(c, x, 53, 2.1f, 2.1f, engr.Get(), 0.6f);
        fillE(c, x, 53, 0.7f, 0.7f, engr.Get());
    }
    ringE(c, 77.6f, 32, 2.f, 2.f, sol(c, 0x4A2E0C).Get(), 0.7f);
    fillE(c, 77.8f, 32, 1.f, 1.f, sol(c, 0x3A230A).Get());
    gloss(c, 50, 47, 12, 3, 0.45f);
}

void reindeerSleigh(Ctx& c) {
    c.shift(0.f, 2.f);
    const std::uint32_t rim = 0x3A2010;
    // Harness.
    auto harness = c.path().M(40, 52).C(56, 58, 70, 54, 82, 49).O().done();
    stroke(c, harness.Get(), sol(c, 0xE8B64A).Get(), 1.2f);
    // Sleigh.
    auto runner = c.path().M(6, 69).L(40, 69).C(48, 69, 50, 61, 45, 59).C(42, 58, 40, 61, 43, 63).O().done();
    stroke(c, runner.Get(), sol(c, 0x7A4A14).Get(), 3.2f);
    stroke(c, runner.Get(), lin(c, 0, 58, 0, 70, {{0.f, rgb(0xFFE39A)}, {1.f, rgb(0xD49A2E)}}).Get(), 2.f);
    auto gold = sol(c, 0xD9A23A);
    line(c, 14, 62, 14, 69, gold.Get(), 1.6f);
    line(c, 32, 62, 32, 69, gold.Get(), 1.6f);
    // Gifts poking out.
    auto g1 = rrect(c, 12, 37, 23, 49, 1.2f);
    body(c, g1.Get(), lin(c, 12, 37, 23, 49, {{0.f, rgb(0x5CC47A)}, {1.f, rgb(0x2E8A4A)}}).Get(), 0x1D5530, 0.4f, 0.15f, 0.6f);
    line(c, 17.5f, 37, 17.5f, 49, sol(c, 0xFFE08A).Get(), 1.4f);
    auto g2 = rrect(c, 22, 33, 33, 49, 1.2f);
    body(c, g2.Get(), lin(c, 22, 33, 33, 49, {{0.f, rgb(0x6FB6FF)}, {1.f, rgb(0x2F6FD0)}}).Get(), 0x1D3E7A, 0.4f, 0.15f, 0.6f);
    line(c, 27.5f, 33, 27.5f, 49, sol(c, 0xFFFFFF).Get(), 1.4f);
    line(c, 22, 40, 33, 40, sol(c, 0xFFFFFF).Get(), 1.4f);
    auto sl = c.path().M(8, 47).L(38, 47).C(43, 47, 44, 52, 42, 56).C(40, 61, 36, 63, 30, 63).L(16, 63).C(9, 63, 7, 58, 7, 52).C(4, 50, 4, 46, 8, 47).done();
    body(c, sl.Get(), lin(c, 0, 46, 0, 64, {{0.f, rgb(0xF0524A)}, {1.f, rgb(0xA61E22)}}).Get(), 0x5A0E10, 0.5f, 0.25f);
    auto trim = c.path().M(9, 50).L(38, 50).O().done();
    stroke(c, trim.Get(), sol(c, 0xFFD36A).Get(), 1.3f);
    auto curl = spiral(c, 10, 52, 4.2f, 0.9f, kPi, 1.f);
    stroke(c, curl.Get(), sol(c, 0xFFD36A).Get(), 1.f);
    gloss(c, 24, 52, 12, 2.5f, 0.45f);
    // Reindeer.
    auto brown = lin(c, 0, 30, 0, 70, {{0.f, rgb(0xB07A4E)}, {1.f, rgb(0x6E4326)}});
    auto legC = sol(c, 0x5C381E);
    auto hoof = sol(c, 0x2E1B10);
    const float legs[][6] = {{63, 54, 57, 61, 50, 61}, {66, 55, 62, 64, 56, 68}, {81, 54, 88, 59, 95, 57}, {79, 55, 84, 63, 89, 66}};
    for (const auto& l : legs) {
        auto p = c.path().M(l[0], l[1]).L(l[2], l[3]).L(l[4], l[5]).O().done();
        stroke(c, p.Get(), legC.Get(), 2.6f);
        fillE(c, l[4], l[5], 1.5f, 1.3f, hoof.Get());
    }
    auto torso = c.path().M(58, 49).C(60, 42, 77, 40, 84, 44).C(89, 46, 89, 54, 84, 56).C(76, 59, 64, 59, 59, 55).C(57, 53, 57, 51, 58, 49).done();
    auto neck = c.path().M(80, 47).C(82, 40, 85, 35, 88, 32).L(93, 35).C(91, 40, 89, 46, 87, 51).done();
    auto head = c.path().M(86, 33).C(87, 29, 92, 28, 95, 31).C(97, 33, 99, 34, 99, 36).C(99, 38, 96, 39, 93, 38).C(90, 38, 87, 37, 86, 33).done();
    auto deer = unite(c, {torso.Get(), neck.Get(), head.Get()});
    // Antlers.
    auto ant = c.path()
                   .M(89, 30).Q(86, 22, 80, 18).O().M(86, 24).Q(83, 22, 82, 25).O().M(84, 21).Q(84, 16, 86, 13).O()
                   .M(91, 30).Q(91, 22, 95, 17).O().M(92, 24).Q(95, 23, 97, 24).O()
                   .done();
    stroke(c, ant.Get(), sol(c, 0xE3C79A).Get(), 1.5f);
    body(c, deer.Get(), brown.Get(), rim, 0.45f, 0.25f);
    fillE(c, 72, 55, 10, 2.5f, sol(c, 0xE8CFAE, 0.45f).Get());
    fillE(c, 57.5f, 47, 3, 2.2f, sol(c, 0xFFF4E4).Get());
    fillE(c, 87, 30.5f, 2.6f, 1.3f, sol(c, 0x8E5C36).Get());
    fillE(c, 93.5f, 33, 1.1f, 1.2f, sol(c, 0x1E120A).Get());
    fillE(c, 98.6f, 35.6f, 1.3f, 1.1f, sol(c, 0x3A2416).Get());
    auto collar = c.path().M(84, 44).Q(88, 48, 92, 45).O().done();
    stroke(c, collar.Get(), sol(c, 0xC0392B).Get(), 2.f);
    fillE(c, 88.5f, 48.3f, 1.8f, 1.8f, rad(c, 88, 47.8f, 2.f, 2.f, {{0.f, rgb(0xFFF1B0)}, {1.f, rgb(0xD49A2E)}}).Get());
    gloss(c, 72, 45, 10, 2.5f, 0.35f);
}

void goldenCarp(Ctx& c) {
    const std::uint32_t rim = 0x7A3A0A;
    auto finFill = lin(c, 0, 30, 30, 70, {{0.f, rgb(0xFFD27A, 0.9f)}, {1.f, rgb(0xF08A2A, 0.75f)}});
    auto tail = c.path().M(28, 50).C(20, 40, 12, 32, 3, 28).C(8, 38, 10, 45, 8, 50).C(10, 55, 8, 63, 3, 73).C(12, 68, 20, 60, 28, 52).done();
    body(c, tail.Get(), finFill.Get(), rim, 0.35f, 0.15f);
    auto finLine = sol(c, 0xC0601A, 0.35f);
    for (int i = 0; i < 5; ++i) line(c, 26, 50.5f, 6 + float(i) * 0.5f, 31 + float(i) * 10, finLine.Get(), 0.5f);
    auto dorsal = c.path().M(42, 37).C(48, 26, 60, 25, 68, 34).Z().done();
    body(c, dorsal.Get(), finFill.Get(), rim, 0.35f, 0.f);
    auto pelvic = c.path().M(44, 61).C(42, 69, 36, 72, 32, 72).C(36, 68, 39, 64, 41, 60).done();
    body(c, pelvic.Get(), finFill.Get(), rim, 0.3f, 0.f);
    auto fish = c.path().M(93, 50).C(91, 40, 79, 34, 63, 34).C(47, 34, 35, 41, 25, 49).L(25, 52).C(35, 59, 47, 65, 63, 65).C(79, 65, 91, 59, 93, 50).done();
    body(c, fish.Get(), lin(c, 0, 34, 0, 65, {{0.f, rgb(0xF5962E)}, {0.45f, rgb(0xFFC94A)}, {1.f, rgb(0xFFF0B8)}}).Get(), rim, 0.45f,
         0.25f);
    {
        Clip clip(c, fish.Get());
        auto scale = sol(c, 0xB8661A, 0.3f);
        for (int col = 0; col < 7; ++col)
            for (int row = 0; row < 5; ++row) {
                const float x = 38 + float(col) * 6.f, y = 36 + float(row) * 6.f + ((col % 2) ? 3.f : 0.f);
                auto arc = c.path().M(x - 3, y - 2.4f).Q(x + 2.5f, y, x - 3, y + 2.4f).O().done();
                stroke(c, arc.Get(), scale.Get(), 0.55f);
            }
        fillE(c, 56, 42, 22, 3.5f, sol(c, 0xFFFFFF, 0.25f).Get());
        fillE(c, 66, 40, 10, 5, rad(c, 66, 40, 10, 5, {{0.f, rgb(0xE8452A, 0.45f)}, {1.f, rgb(0xE8452A, 0.f)}}).Get());
    }
    auto gill = c.path().M(77, 38).Q(73, 49, 78, 60).O().done();
    stroke(c, gill.Get(), sol(c, 0xC0601A, 0.5f).Get(), 0.8f);
    auto pect = c.path().M(73, 58).C(72, 67, 66, 72, 60, 73).C(64, 68, 67, 63, 69, 58).done();
    body(c, pect.Get(), finFill.Get(), rim, 0.3f, 0.f);
    fillE(c, 84, 46, 2.6f, 2.6f, sol(c, 0xFFFFFF).Get());
    fillE(c, 84.6f, 46, 1.6f, 1.7f, sol(c, 0x2A1606).Get());
    fillE(c, 85, 45.4f, 0.5f, 0.5f, sol(c, 0xFFFFFF).Get());
    auto whisk = c.path().M(91, 53).Q(94, 58, 90, 61).O().M(89, 54).Q(90, 59, 86, 61).O().done();
    stroke(c, whisk.Get(), sol(c, 0xD9822A).Get(), 0.7f);
}

void jellyfish(Ctx& c) {
    glow(c, 50, 34, 40, 0xC9A6FF, 0.4f);
    auto tent = sol(c, 0xE2B6FF, 0.55f);
    for (int i = 0; i < 7; ++i) {
        const float x = 27 + float(i) * 7.6f;
        const float sw = (i % 2) ? 4.f : -4.f;
        auto p = c.path().M(x, 44).C(x + sw, 58, x - sw, 72, x + sw * 0.5f, 95).O().done();
        stroke(c, p.Get(), tent.Get(), 0.9f);
    }
    auto arms = c.path()
                    .M(43, 42).C(38, 56, 47, 64, 42, 82).Q(47, 76, 49, 68).C(51, 58, 47, 50, 50, 42)
                    .M(52, 42).C(56, 54, 51, 62, 58, 78).Q(60, 70, 57, 62).C(55, 54, 59, 48, 57, 42)
                    .done();
    body(c, arms.Get(), lin(c, 0, 40, 0, 82, {{0.f, rgb(0xF7B9FF, 0.85f)}, {1.f, rgb(0xB58CFF, 0.35f)}}).Get(), 0xFFFFFF, 0.3f, 0.f, 0.5f);
    auto bell = c.path()
                    .M(20, 42)
                    .C(17, 6, 83, 6, 80, 42)
                    .Q(76, 46, 72, 42)
                    .Q(67, 47, 62, 43)
                    .Q(56, 48, 50, 43)
                    .Q(44, 48, 38, 43)
                    .Q(33, 47, 28, 42)
                    .Q(24, 46, 20, 42)
                    .done();
    shadow(c, bell.Get(), 1.5f, 0.15f);
    c.dc->FillGeometry(bell.Get(), rad(c, 50, 28, 34, 24, {{0.f, rgb(0xFFE6FF, 0.95f)}, {0.55f, rgb(0xE8A6FF, 0.8f)}, {1.f, rgb(0x8E6CF0, 0.75f)}},
                                      -6, -8)
                                      .Get());
    {
        Clip clip(c, bell.Get());
        auto gon = sol(c, 0xFF8FD8, 0.45f);
        for (float x : {37.f, 50.f, 63.f}) ringE(c, x, 37, 4.2f, 3.2f, gon.Get(), 1.4f);
        fillE(c, 50, 47, 34, 6, sol(c, 0x7A5CE0, 0.25f).Get());
    }
    stroke(c, bell.Get(), sol(c, 0xFFFFFF, 0.55f).Get(), 0.7f);
    gloss(c, 40, 24, 10, 5, 0.85f);
    fillE(c, 36, 22, 1.4f, 1.4f, sol(c, 0xFFFFFF, 0.9f).Get());
}

void skyWhale(Ctx& c) {
    const std::uint32_t rim = 0x23407A;
    glow(c, 55, 50, 48, 0xBFD8FF, 0.25f);
    auto flukes = c.path().M(12, 47).C(8, 42, 8, 37, 9, 33).C(5, 30, 2, 25, 1, 19).C(5, 21, 9, 24, 11, 28).C(13, 24, 17, 21, 22, 20).C(19, 25, 15, 30, 14, 35).C(15, 40, 18, 45, 22, 49).done();
    body(c, flukes.Get(), lin(c, 0, 22, 0, 50, {{0.f, rgb(0x6F9DF2)}, {1.f, rgb(0x3E6BD0)}}).Get(), rim, 0.4f, 0.22f);
    auto whale = c.path()
                     .M(96, 55)
                     .C(96, 38, 82, 28, 62, 28)
                     .C(44, 28, 31, 35, 20, 43)
                     .C(17, 45, 15, 46, 13, 46)
                     .L(16, 51)
                     .C(26, 60, 38, 71, 61, 71)
                     .C(81, 71, 96, 67, 96, 55)
                     .done();
    body(c, whale.Get(), lin(c, 0, 28, 0, 72, {{0.f, rgb(0x5A8CEB)}, {0.5f, rgb(0x86B4F7)}, {1.f, rgb(0xB9D6FF)}}).Get(), rim, 0.45f,
         0.25f);
    {
        Clip clip(c, whale.Get());
        auto belly = c.path().M(40, 64).C(55, 58, 80, 56, 98, 58).L(98, 80).L(30, 80).Z().done();
        c.dc->FillGeometry(belly.Get(), lin(c, 0, 56, 0, 72, {{0.f, rgb(0xEAF3FF)}, {1.f, rgb(0xCFE2FF)}}).Get());
        auto groove = sol(c, 0x8FB0E6, 0.55f);
        for (int i = 0; i < 4; ++i) {
            const float y = 62.5f + float(i) * 2.4f;
            auto g = c.path().M(50 + float(i) * 2, y + 1.5f).C(62, y - 1.5f, 80, y - 2, 94, y - 1).O().done();
            stroke(c, g.Get(), groove.Get(), 0.6f);
        }
        gloss(c, 62, 34, 26, 6, 0.4f);
        auto spot = sol(c, 0xFFFFFF, 0.45f);
        const D2D1_POINT_2F sp[] = {{74, 35}, {79, 33}, {70, 38}, {84, 37}, {78, 39}};
        for (const auto& s : sp) fillE(c, s.x, s.y, 0.9f, 0.9f, spot.Get());
    }
    auto fin = c.path().M(64, 62).C(61, 72, 54, 79, 45, 81).C(49, 75, 53, 69, 57, 62).done();
    body(c, fin.Get(), lin(c, 45, 62, 64, 81, {{0.f, rgb(0x7FA8F2)}, {1.f, rgb(0x4A76D8)}}).Get(), rim, 0.4f, 0.15f);
    fillE(c, 82, 51, 1.9f, 2.1f, sol(c, 0x1A2850).Get());
    fillE(c, 82.6f, 50.4f, 0.6f, 0.6f, sol(c, 0xFFFFFF).Get());
    auto smile = c.path().M(96, 58).C(92, 60, 86, 60.5f, 79, 58.5f).O().done();
    stroke(c, smile.Get(), sol(c, 0x2C4C92, 0.6f).Get(), 0.6f);
    fillE(c, 86, 56, 2.6f, 1.4f, sol(c, 0xFF9EC2, 0.45f).Get());
    // Little spout of sparkles above the head.
    auto sp = sol(c, 0xDDEBFF, 0.8f);
    fillE(c, 76, 22, 1.4f, 1.4f, sp.Get());
    fillE(c, 72, 18, 1.f, 1.f, sp.Get());
    fillE(c, 80, 18, 1.f, 1.f, sp.Get());
}

// ===================================================================== walkers

void rabbit(Ctx& c) {
    const std::uint32_t rim = 0x8C7860;
    auto fur = lin(c, 0, 18, 0, 92, {{0.f, rgb(0xFFFFFF)}, {0.6f, rgb(0xFBF5EC)}, {1.f, rgb(0xE6D6C0)}});
    fillE(c, 50, 92, 32, 2.2f, sol(c, 0x000000, 0.18f).Get());
    auto earBack = ell(c, 0, 0, 5, 17);
    c.at(M3::Rotation(-24) * M3::Translation(59, 31));
    body(c, earBack.Get(), sol(c, 0xEFE3D2).Get(), rim, 0.4f, 0.f);
    c.home();
    auto torso = ell(c, 44, 72, 25, 19);
    auto head = ell(c, 70, 53, 15, 13.5f);
    auto haunch = ell(c, 36, 76, 16, 15);
    auto all = unite(c, {torso.Get(), head.Get(), haunch.Get()});
    auto tail = ell(c, 19, 66, 6.5f, 6.5f);
    body(c, tail.Get(), sol(c, 0xFFFFFF).Get(), rim, 0.4f, 0.15f);
    body(c, all.Get(), fur.Get(), rim, 0.45f, 0.22f);
    auto earFront = ell(c, 0, 0, 5.5f, 18);
    c.at(M3::Rotation(-12) * M3::Translation(67, 30));
    body(c, earFront.Get(), fur.Get(), rim, 0.45f, 0.15f);
    fillE(c, 0.4f, 1.f, 2.8f, 13, sol(c, 0xF6B3C2, 0.8f).Get());
    c.home();
    auto foot = ell(c, 42, 88.5f, 14, 3.8f);
    body(c, foot.Get(), fur.Get(), rim, 0.22f, 0.f);
    auto paw = ell(c, 63, 89, 5.5f, 3.2f);
    body(c, paw.Get(), fur.Get(), rim, 0.45f, 0.f);
    gloss(c, 46, 60, 14, 5, 0.6f);
    fillE(c, 75.5f, 50, 2.2f, 2.5f, sol(c, 0x3A2A24).Get());
    fillE(c, 76.2f, 49.2f, 0.8f, 0.8f, sol(c, 0xFFFFFF).Get());
    fillE(c, 84.3f, 55, 1.7f, 1.3f, sol(c, 0xF28FA6).Get());
    fillE(c, 74, 58, 3.2f, 2, sol(c, 0xFFA8BC, 0.5f).Get());
    auto mouth = c.path().M(84, 56.5f).Q(83.5f, 59, 81, 59).O().done();
    stroke(c, mouth.Get(), sol(c, 0x9A7060).Get(), 0.6f);
}

void pixelCritter(const Ctx& c, int variant, float size) {
    static const char* const kSlime[] = {
        ".....oooo.....",
        "...oowlbbbo...",
        "..owllbbbbbo..",
        ".owlbbbbbbbbo.",
        ".olbbbbbkbbkbo",
        "obbbbbbbkbbkbo",
        "obbbbbbbbkkbbo",
        "odbbbbbbbbbbdo",
        ".oddddddddddo.",
        "..oooooooooo..",
    };
    static const char* const kRobot[] = {
        "......y......",
        "......o......",
        ".ooooooooooo.",
        ".olllmmmmmmo.",
        ".olsssssssmo.",
        ".olssscsscmo.",
        ".olssssskkmo.",
        ".ommmmmmmmmo.",
        "..ooooooooo..",
        "..obbbbbbbo..",
        ".mobbrrgbbom.",
        ".mobbbbbbbom.",
        "..obbbbbbbo..",
        "..ooooooooo..",
        "...oo...oo...",
        "...ooo..ooo..",
    };
    static const char* const kCat[] = {
        "..........o...o.",
        ".o.......opo.opo",
        "obo......obbbbbo",
        "obo......obkbbko",
        ".obo.....obbpbbo",
        "..obooooobbbbbo.",
        "...obbbbbbbbbbo.",
        "...obsbsbbbbwwo.",
        "...obbbbbbbbbbo.",
        "...obbooooobbo..",
        "...obbo...obbo..",
        "...ooo....ooo...",
    };
    struct Pal {
        char ch;
        std::uint32_t hex;
    };
    static const Pal kSlimePal[] = {{'o', 0x1E5A3A}, {'b', 0x4CD07D}, {'l', 0x8EF0A8}, {'w', 0xE8FFF0}, {'d', 0x34A35F}, {'k', 0x163828}};
    static const Pal kRobotPal[] = {{'o', 0x2C3E50}, {'l', 0xE8F1F8}, {'m', 0xA9BCCB}, {'s', 0x1B2A3A}, {'c', 0x5EF2FF},
                                    {'k', 0x3CC7D9}, {'y', 0xFFD166}, {'b', 0x8FB3D1}, {'r', 0xFF5D5D}, {'g', 0x6BE38A}};
    static const Pal kCatPal[] = {{'o', 0x5A2E12}, {'b', 0xF4A340}, {'s', 0xD9792A}, {'w', 0xFFF1DC}, {'p', 0xFF9DB0}, {'k', 0x2A1608}};
    const char* const* rows = kSlime;
    int nRows = int(std::size(kSlime));
    const Pal* pal = kSlimePal;
    int nPal = int(std::size(kSlimePal));
    if (variant == 1) {
        rows = kRobot;
        nRows = int(std::size(kRobot));
        pal = kRobotPal;
        nPal = int(std::size(kRobotPal));
    } else if (variant == 2) {
        rows = kCat;
        nRows = int(std::size(kCat));
        pal = kCatPal;
        nPal = int(std::size(kCatPal));
    }
    const int nCols = int(std::strlen(rows[0]));
    const float cell = std::floor(std::min(size / float(nCols), size * 0.86f / float(nRows)));
    const float x0 = std::floor((size - float(nCols) * cell) * 0.5f);
    const float y0 = std::floor(size * 0.92f) - float(nRows) * cell;
    c.dc->SetTransform(M3::Identity());
    c.dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    ComPtr<ID2D1SolidColorBrush> brushes[16];
    for (int i = 0; i < nPal && i < 16; ++i) brushes[i] = sol(c, pal[i].hex);
    for (int r = 0; r < nRows; ++r)
        for (int col = 0; col < nCols; ++col) {
            const char ch = rows[r][col];
            for (int i = 0; i < nPal && i < 16; ++i)
                if (pal[i].ch == ch) {
                    const float x = x0 + float(col) * cell, y = y0 + float(r) * cell;
                    c.dc->FillRectangle(D2D1::RectF(x, y, x + cell, y + cell), brushes[i].Get());
                    break;
                }
        }
    c.dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    c.home();
}

void dragonBoat(Ctx& c) {
    const std::uint32_t rim = 0x4A0E0E;
    // Rowers (behind the hull rail).
    const float rowers[] = {26, 38, 50, 62};
    const std::uint32_t shirts[] = {0xFFC93C, 0x3FA7F5, 0xFFC93C, 0x3FA7F5};
    auto paddle = sol(c, 0x8A5A2B);
    for (int i = 0; i < 4; ++i) {
        const float x = rowers[i];
        line(c, x + 3, 56, x - 5, 80, paddle.Get(), 1.3f);
        auto torso = c.path().M(x - 4, 66).C(x - 4, 58, x + 4, 56, x + 5, 62).L(x + 5, 66).Z().done();
        body(c, torso.Get(), sol(c, shirts[i]).Get(), 0x3A2A10, 0.35f, 0.f, 0.6f);
        fillE(c, x + 1, 53, 3.6f, 3.6f, sol(c, 0xF2C9A0).Get());
        auto band = c.path().M(x - 2.6f, 51.4f).Q(x + 1, 50, x + 4.6f, 51.4f).O().done();
        stroke(c, band.Get(), sol(c, 0xE53935).Get(), 1.1f);
        line(c, x + 2, 60, x + 6, 62, sol(c, 0xF2C9A0).Get(), 1.4f);
    }
    // Drummer at the stern.
    fillE(c, 14, 61, 3.6f, 2.8f, sol(c, 0xC0392B).Get());
    // Tail curl.
    auto tail = c.path().M(10, 64).C(6, 60, 3, 52, 6, 46).C(8, 42, 13, 44, 11, 48).C(9, 52, 12, 58, 16, 62).done();
    body(c, tail.Get(), lin(c, 0, 44, 0, 64, {{0.f, rgb(0xFFD36A)}, {1.f, rgb(0xE0912A)}}).Get(), rim, 0.45f, 0.15f);
    // Hull.
    auto hull = c.path().M(4, 60).C(10, 63, 14, 65, 20, 65).L(82, 65).C(87, 65, 90, 63, 93, 61).C(91, 71, 84, 79, 72, 81).L(22, 81).C(12, 79, 6, 71, 4, 60).done();
    body(c, hull.Get(), lin(c, 0, 60, 0, 82, {{0.f, rgb(0xE8443A)}, {1.f, rgb(0x8E1B1B)}}).Get(), rim, 0.5f, 0.2f);
    {
        Clip clip(c, hull.Get());
        auto scale = sol(c, 0xFFB14A, 0.45f);
        for (int i = 0; i < 16; ++i) {
            const float x = 10 + float(i) * 5.f;
            auto a = c.path().M(x, 72).Q(x + 2.5f, 69, x + 5, 72).O().done();
            stroke(c, a.Get(), scale.Get(), 0.6f);
        }
        auto gold = sol(c, 0xF5C451);
        auto stripe = c.path().M(2, 66.5f).L(96, 64.5f).O().done();
        stroke(c, stripe.Get(), gold.Get(), 2.2f);
        gloss(c, 48, 67, 34, 2.4f, 0.35f);
    }
    // Dragon neck and head at the bow.
    c.at(M3::Scale(1.3f, 1.3f, pt(84, 66)) * M3::Translation(-5, 0));
    auto mane = c.path().M(83, 62).L(81, 55).L(85, 56).L(84, 49).L(88, 51).L(88, 44).L(91, 47).L(91, 40).L(93, 44).L(90, 60).Z().done();
    body(c, mane.Get(), lin(c, 80, 40, 92, 62, {{0.f, rgb(0x5BD07A)}, {1.f, rgb(0x2E8A4A)}}).Get(), 0x14401F, 0.4f, 0.f);
    auto neck = c.path().M(84, 66).C(83, 56, 90, 52, 90, 42).L(94.5f, 42).C(95, 52, 89, 58, 90, 66).done();
    auto head = c.path().M(88.5f, 40).C(88, 34, 93, 31.5f, 96.5f, 33.5f).L(100, 36.2f).C(100, 37.6f, 98.6f, 38.2f, 97, 38.2f).L(93.5f, 38.8f)
                    .L(98.6f, 41.6f).C(98, 44, 94, 45, 91, 44.5f).C(89.5f, 44, 88.5f, 42, 88.5f, 40).done();
    auto dragon = unite(c, {neck.Get(), head.Get()});
    auto horns = c.path().M(91, 34.5f).Q(87, 30, 84, 29.5f).O().M(93, 33.5f).Q(91, 28, 88, 25).O().done();
    stroke(c, horns.Get(), sol(c, 0xFFD36A).Get(), 1.3f);
    auto beard = c.path().M(90, 44).Q(87, 48, 89, 50).Q(88, 46, 91.5f, 45).Z().done();
    c.dc->FillGeometry(beard.Get(), sol(c, 0x2E8A4A).Get());
    body(c, dragon.Get(), lin(c, 84, 34, 98, 66, {{0.f, rgb(0xFFDE7A)}, {1.f, rgb(0xE09A2A)}}).Get(), rim, 0.5f, 0.2f);
    auto mouth = polygon(c.f, {pt(93.5f, 38.8f), pt(99, 38.1f), pt(98.4f, 41.4f)});
    c.dc->FillGeometry(mouth.Get(), sol(c, 0xB01C1C).Get());
    {
        Clip clip(c, neck.Get());
        auto sc = sol(c, 0xB8661A, 0.5f);
        for (int i = 0; i < 5; ++i) {
            const float y = 47 + float(i) * 3.8f;
            auto a = c.path().M(88, y).Q(91, y + 2, 95, y).O().done();
            stroke(c, a.Get(), sc.Get(), 0.5f);
        }
    }
    auto brow = c.path().M(92, 35.6f).Q(94.5f, 34, 96.5f, 35.2f).O().done();
    stroke(c, brow.Get(), sol(c, 0x8A4A10).Get(), 0.7f);
    fillE(c, 94.6f, 36.6f, 1.1f, 1.1f, sol(c, 0xC62828).Get());
    fillE(c, 94.8f, 36.4f, 0.4f, 0.4f, sol(c, 0xFFFFFF).Get());
    auto whisk = c.path().M(99.2f, 37).Q(100.2f, 33, 97.5f, 31).O().done();
    stroke(c, whisk.Get(), sol(c, 0xC62828).Get(), 0.7f);
    c.home();
    // Water line.
    auto water = c.path().M(0, 80).Q(6, 78, 12, 80).Q(18, 82, 24, 80).Q(30, 78, 36, 80).Q(42, 82, 48, 80).Q(54, 78, 60, 80).Q(66, 82, 72, 80)
                     .Q(78, 78, 84, 80).Q(90, 82, 96, 80).Q(98, 79, 100, 80).L(100, 86).Q(50, 89, 0, 86).Z().done();
    c.dc->FillGeometry(water.Get(), lin(c, 0, 78, 0, 88, {{0.f, rgb(0x6EC6F0, 0.85f)}, {1.f, rgb(0x2D7FC0, 0.0f)}}).Get());
    auto foam = c.path().M(0, 80).Q(6, 78, 12, 80).Q(18, 82, 24, 80).Q(30, 78, 36, 80).Q(42, 82, 48, 80).Q(54, 78, 60, 80).Q(66, 82, 72, 80)
                    .Q(78, 78, 84, 80).Q(90, 82, 96, 80).Q(98, 79, 100, 80).O().done();
    stroke(c, foam.Get(), sol(c, 0xFFFFFF, 0.75f).Get(), 0.9f);
}

// ===================================================================== sky backdrops

void moon(Ctx& c, int variant) {
    const float R = 33.f;
    if (variant == 2) {
        // Total solar eclipse: dark disc, bright corona with streamers.
        glow(c, 50, 50, 50, 0xFFF1C4, 0.55f);
        for (int i = 0; i < 18; ++i) {
            const float a = float(i) * 2.f * kPi / 18.f + ((i % 3) ? 0.12f : 0.f);
            const float len = R + ((i % 2) ? 10.f : 16.f) + float(i % 4) * 1.5f;
            const float ca = std::cos(a), sa = std::sin(a);
            const float w = 4.5f;
            auto ray = polygon(c.f, {pt(50 + ca * R - sa * w, 50 + sa * R + ca * w), pt(50 + ca * len, 50 + sa * len), pt(50 + ca * R + sa * w, 50 + sa * R - ca * w)});
            c.dc->FillGeometry(ray.Get(), rad(c, 50, 50, len, len, {{0.f, rgb(0xFFFFFF, 0.9f)}, {R / len, rgb(0xFFF3CF, 0.75f)}, {1.f, rgb(0xFFD98A, 0.f)}}).Get());
        }
        fillE(c, 50, 50, R + 5, R + 5, rad(c, 50, 50, R + 5, R + 5, {{0.f, rgb(0xFFFFFF, 1.f)}, {0.86f, rgb(0xFFFFFF, 1.f)}, {1.f, rgb(0xFFE8A8, 0.f)}}).Get());
        fillE(c, 50, 50, R, R, rad(c, 50, 50, R, R, {{0.f, rgb(0x14161E)}, {0.9f, rgb(0x0A0B10)}, {1.f, rgb(0x050608)}}, 6, 6).Get());
        ringE(c, 50, 50, R, R, sol(c, 0xFFF6E0, 0.9f).Get(), 0.8f);
        glow(c, 50 + R * 0.62f, 50 - R * 0.78f, 6, 0xFFFFFF, 1.f);
        return;
    }
    std::uint32_t glowC = 0xFFD970, c0 = 0xFFF7D6, c1 = 0xF8DC86, c2 = 0xDDAE4E, mare = 0xB98A35;
    float glowA = 0.5f, mareA = 0.22f;
    if (variant == 1) {
        glowC = 0xFF6A3A;
        c0 = 0xF59A6A;
        c1 = 0xD8582E;
        c2 = 0x8E2414;
        mare = 0x5A1208;
        glowA = 0.55f;
        mareA = 0.3f;
    } else if (variant == 3) {
        glowC = 0xFFE7A8;
        c0 = 0xFFFDF0;
        c1 = 0xFBEBC0;
        c2 = 0xE4C47E;
        mare = 0xC9A35A;
        glowA = 0.45f;
        mareA = 0.12f;
    }
    glow(c, 50, 50, 50, glowC, glowA);
    auto disc = ell(c, 50, 50, R, R);
    c.dc->FillGeometry(disc.Get(), rad(c, 50, 50, R, R, {{0.f, rgb(c0)}, {0.6f, rgb(c1)}, {1.f, rgb(c2)}}, -9, -9).Get());
    {
        Clip clip(c, disc.Get());
        const float blobs[][4] = {{40, 40, 10, 7}, {58, 36, 7, 6}, {62, 54, 11, 8}, {44, 58, 7, 5}, {33, 52, 5, 6}};
        for (const auto& b : blobs) fillE(c, b[0], b[1], b[2], b[3], rad(c, b[0], b[1], b[2], b[3], {{0.f, rgb(mare, mareA)}, {1.f, rgb(mare, 0.f)}}).Get());
        auto crater = sol(c, mare, mareA * 1.4f);
        const float cr[][3] = {{66, 40, 2.4f}, {38, 66, 2.f}, {56, 68, 3.f}, {28, 42, 1.6f}, {70, 62, 1.8f}};
        for (const auto& k : cr) ringE(c, k[0], k[1], k[2], k[2], crater.Get(), 0.6f);
        if (variant == 3) {
            // Jade rabbit pounding the elixir in a mortar.
            auto sil = sol(c, 0xA8823E, 0.42f);
            fillE(c, 42, 56, 7.5f, 9.5f, sil.Get());
            fillE(c, 46, 43, 5.f, 4.6f, sil.Get());
            c.at(M3::Rotation(-25) * M3::Translation(41, 34));
            fillE(c, 0, 0, 1.7f, 6.5f, sil.Get());
            c.at(M3::Rotation(-10) * M3::Translation(45, 33));
            fillE(c, 0, 0, 1.7f, 6.5f, sil.Get());
            c.home();
            fillE(c, 34, 61, 2.6f, 2.6f, sil.Get());
            fillE(c, 45, 65, 5.f, 2.f, sil.Get());
            line(c, 47, 51, 57, 46, sil.Get(), 2.2f);
            line(c, 55, 42, 61, 58, sil.Get(), 2.f);
            auto mortar = polygon(c.f, {pt(54, 57), pt(68, 57), pt(65.5f, 67), pt(56.5f, 67)});
            c.dc->FillGeometry(mortar.Get(), sil.Get());
        }
        fillE(c, 50, 50, R, R, rad(c, 50, 50, R, R, {{0.f, rgb(0x000000, 0.f)}, {0.75f, rgb(0x000000, 0.f)}, {1.f, rgb(0x000000, 0.18f)}}, 6, 6).Get());
    }
    gloss(c, 40, 38, 14, 11, variant == 1 ? 0.25f : 0.45f);
    ringE(c, 50, 50, R, R, sol(c, 0xFFFFFF, 0.35f).Get(), 0.6f);
}

void planet(Ctx& c, int v) {
    const float cx = 50, cy = 50;
    const float R = (v == 5) ? 26.f : 40.f;
    struct Look {
        std::uint32_t lit, mid, dark, atmo;
    };
    static const Look kLooks[] = {
        {0xD6D0CA, 0xA29A92, 0x5E5853, 0xBDB5AE}, {0xFFF1C6, 0xE8C98A, 0xA27C40, 0xFFE6A8}, {0x8FD0FF, 0x2F78D8, 0x123A80, 0x8CC8FF},
        {0xF7A070, 0xD0623A, 0x7A2A16, 0xFF9C70}, {0xF6E2C2, 0xD8AC7C, 0x8E623A, 0xF2D7B0}, {0xFBE7B0, 0xE0BE78, 0x96733A, 0xF6DFA0},
        {0xDFFBFC, 0x9FE3E8, 0x4E9EAE, 0xC8F6FA}, {0x8FB0FF, 0x2B4FD8, 0x0F2178, 0x7FA0FF},
    };
    const Look& L = kLooks[std::clamp(v, 0, 7)];
    glow(c, cx, cy, std::min(49.f, R * 1.25f), L.atmo, 0.35f);
    // Saturn's ring: back half first, then the planet, then the front half.
    const float tilt = -18.f;
    auto ringG = ell(c, 0, 0, 47, 13);
    auto ringFill = rad(c, 0, 0, 47, 13, {{0.f, rgb(0xFFFFFF, 0.f)}, {0.55f, rgb(0xFFFFFF, 0.f)}, {0.6f, rgb(0xE6CF96, 0.85f)}, {0.78f, rgb(0xC9A764, 0.9f)}, {0.82f, rgb(0x8A7044, 0.5f)}, {0.86f, rgb(0xF2E0B0, 0.9f)}, {1.f, rgb(0xD8BC80, 0.7f)}});
    if (v == 5) {
        c.at(M3::Rotation(tilt) * M3::Translation(cx, cy));
        auto back = rrect(c, -50, -20, 50, 0, 0);
        Clip clip(c, back.Get());
        c.dc->FillGeometry(ringG.Get(), ringFill.Get());
    }
    c.home();
    auto disc = ell(c, cx, cy, R, R);
    c.dc->FillGeometry(disc.Get(), rad(c, cx, cy, R, R, {{0.f, rgb(L.lit)}, {0.55f, rgb(L.mid)}, {1.f, rgb(L.dark)}}, -R * 0.35f, -R * 0.35f).Get());
    {
        Clip clip(c, disc.Get());
        const float top = cy - R, h = 2 * R;
        switch (v) {
        case 0: {  // Mercury: craters
            auto cr = sol(c, 0x4A4440, 0.35f);
            auto lt = sol(c, 0xFFFFFF, 0.2f);
            const float k[][3] = {{38, 38, 5}, {60, 34, 3.5f}, {56, 58, 6}, {34, 60, 3}, {70, 50, 3}, {46, 74, 4}, {28, 46, 2.5f}};
            for (const auto& q : k) {
                fillE(c, q[0], q[1], q[2], q[2], cr.Get());
                fillE(c, q[0] - q[2] * 0.25f, q[1] - q[2] * 0.25f, q[2] * 0.7f, q[2] * 0.7f, lt.Get());
            }
            break;
        }
        case 1: {  // Venus: soft cloud swirls
            auto sw = sol(c, 0xFFFFFF, 0.25f);
            for (int i = 0; i < 4; ++i) {
                const float y = top + h * (0.25f + 0.17f * float(i));
                auto p = c.path().M(cx - R, y).C(cx - R * 0.3f, y - 6, cx + R * 0.3f, y + 6, cx + R, y - 2).O().done();
                stroke(c, p.Get(), sw.Get(), 4.f);
            }
            break;
        }
        case 2: {  // Earth: continents and clouds
            auto land = lin(c, 0, top, 0, top + h, {{0.f, rgb(0x7CCB6A)}, {1.f, rgb(0x3E8A3A)}});
            auto a = c.path().M(26, 30).C(38, 22, 52, 26, 50, 36).C(48, 44, 56, 48, 52, 56).C(48, 64, 40, 60, 38, 52).C(36, 44, 22, 42, 26, 30).done();
            auto b = c.path().M(60, 50).C(68, 44, 80, 48, 78, 58).C(76, 68, 66, 78, 60, 72).C(56, 66, 54, 56, 60, 50).done();
            c.dc->FillGeometry(a.Get(), land.Get());
            c.dc->FillGeometry(b.Get(), land.Get());
            fillE(c, 50, top + 3, 22, 6, sol(c, 0xFFFFFF, 0.85f).Get());
            auto cloud = sol(c, 0xFFFFFF, 0.6f);
            auto cl = c.path().M(20, 64).C(32, 58, 42, 70, 56, 64).O().M(46, 24).C(56, 20, 66, 30, 78, 26).O().M(64, 40).C(70, 38, 76, 42, 84, 40).O().done();
            stroke(c, cl.Get(), cloud.Get(), 2.6f);
            break;
        }
        case 3: {  // Mars: dark patches and a polar cap
            auto dk = sol(c, 0x8A3018, 0.4f);
            fillE(c, 40, 46, 12, 6, dk.Get());
            fillE(c, 62, 60, 10, 5, dk.Get());
            fillE(c, 56, 40, 6, 3, dk.Get());
            fillE(c, 50, top + 2, 16, 6, sol(c, 0xFFF6F0, 0.9f).Get());
            break;
        }
        case 4: {  // Jupiter: bands and the great spot
            const std::uint32_t bands[] = {0xC98A56, 0xF3E0C0, 0xB8743E, 0xEAD2AC, 0xA9663A, 0xF0DCB8, 0xC0804C};
            for (int i = 0; i < 7; ++i) {
                const float y0 = top + h * (0.08f + 0.13f * float(i));
                auto p = c.path().M(cx - R, y0).C(cx - R * 0.3f, y0 - 2, cx + R * 0.3f, y0 + 2, cx + R, y0).O().done();
                stroke(c, p.Get(), sol(c, bands[i], 0.75f).Get(), h * 0.07f);
            }
            fillE(c, 60, 62, 7.5f, 4.5f, sol(c, 0xC6502E, 0.9f).Get());
            ringE(c, 60, 62, 7.5f, 4.5f, sol(c, 0xF6D2B0, 0.7f).Get(), 1.2f);
            break;
        }
        case 5: {  // Saturn: soft bands
            const std::uint32_t bands[] = {0xF6E4B8, 0xD8B470, 0xF2DCA8, 0xC9A060, 0xEED6A0};
            for (int i = 0; i < 5; ++i) {
                const float y0 = top + h * (0.15f + 0.17f * float(i));
                line(c, cx - R, y0, cx + R, y0 + 1.f, sol(c, bands[i], 0.6f).Get(), h * 0.08f);
            }
            break;
        }
        case 6: {  // Uranus: faint bands
            auto b = sol(c, 0xFFFFFF, 0.18f);
            line(c, cx - R, cy - 10, cx + R, cy - 10, b.Get(), 5);
            line(c, cx - R, cy + 12, cx + R, cy + 12, b.Get(), 3);
            break;
        }
        default: {  // Neptune: bands and a dark spot
            auto b = sol(c, 0x6F92FF, 0.35f);
            line(c, cx - R, cy - 14, cx + R, cy - 12, b.Get(), 4);
            line(c, cx - R, cy + 10, cx + R, cy + 12, b.Get(), 3);
            fillE(c, 40, 56, 6, 3.5f, sol(c, 0x0A1A5A, 0.6f).Get());
            fillE(c, 58, 40, 4, 1.2f, sol(c, 0xFFFFFF, 0.5f).Get());
            break;
        }
        }
        // Night side.
        fillE(c, cx, cy, R, R, rad(c, cx, cy, R * 1.25f, R * 1.25f, {{0.f, rgb(0x000000, 0.f)}, {0.55f, rgb(0x000000, 0.f)}, {1.f, rgb(0x000010, 0.55f)}}, -R * 0.45f, -R * 0.45f).Get());
    }
    gloss(c, cx - R * 0.38f, cy - R * 0.42f, R * 0.42f, R * 0.3f, 0.45f);
    ringE(c, cx, cy, R, R, sol(c, L.atmo, 0.6f).Get(), 0.9f);
    if (v == 5) {
        c.at(M3::Rotation(tilt) * M3::Translation(cx, cy));
        auto front = rrect(c, -50, 0, 50, 20, 0);
        Clip clip(c, front.Get());
        c.dc->FillGeometry(ringG.Get(), ringFill.Get());
    }
    c.home();
}

// Simple engraved bird for the drum ring, local space facing +x, about 26 units long.
void drumBird(const Ctx& c, const M3& m, ID2D1Brush* fill, ID2D1Brush* line2) {
    c.at(m);
    auto g = c.path()
                 .M(-12, 1).C(-6, -2.5f, 3, -3, 6, -1.5f).L(8, -4).L(10, -3.8f).L(19, 0.2f).L(9, -1.2f).C(8, 1.5f, 5, 2.5f, 0, 2.5f)
                 .C(-5, 2.5f, -9, 2.5f, -12, 1)
                 .M(-12, 0.5f).L(-17, -2.5f).L(-15, 0.8f).L(-17, 3.5f).Z()
                 .M(-4, -1.5f).L(-9, -8).L(-1, -1.8f).Z()
                 .M(-1, 2).L(-6, 7).L(2, 2.2f).Z()
                 .done();
    c.dc->FillGeometry(g.Get(), fill);
    auto crest = c.path().M(8, -3.5f).Q(5, -7, 1, -7.5f).O().done();
    stroke(c, crest.Get(), line2, 0.6f);
    c.home();
}

void bronzeDrum(Ctx& c) {
    const float cx = 50, cy = 50, R = 47;
    auto disc = ell(c, cx, cy, R, R);
    shadow(c, disc.Get(), 1.2f, 0.3f);
    c.dc->FillGeometry(disc.Get(), rad(c, cx, cy, R, R, {{0.f, rgb(0xE6B866)}, {0.75f, rgb(0xCC9444)}, {0.93f, rgb(0xA8732E)}, {1.f, rgb(0x6E4A1E)}}).Get());
    Clip clip(c, disc.Get());
    auto engr = sol(c, 0x5A3A12, 0.55f);
    // Concentric band lines.
    for (float r : {9.f, 15.f, 16.2f, 21.f, 22.2f, 26.f, 27.2f, 39.f, 40.2f, 44.f, 45.2f}) ringE(c, cx, cy, r, r, engr.Get(), 0.45f);
    // Central 14-ray star with feather wedges.
    auto star = starN(c, cx, cy, 14, 13.5f, 4.5f);
    c.dc->FillGeometry(star.Get(), rad(c, cx, cy, 13, 13, {{0.f, rgb(0xFFF4C8)}, {1.f, rgb(0xE8B44E)}}).Get());
    c.dc->DrawGeometry(star.Get(), engr.Get(), 0.4f);
    fillE(c, cx, cy, 3, 3, sol(c, 0xFFF7DC).Get());
    // Circle-and-dot ring.
    for (int i = 0; i < 20; ++i) {
        const float a = float(i) * 2.f * kPi / 20.f;
        const float x = cx + std::cos(a) * 18.6f, y = cy + std::sin(a) * 18.6f;
        ringE(c, x, y, 1.5f, 1.5f, engr.Get(), 0.45f);
        fillE(c, x, y, 0.5f, 0.5f, engr.Get());
    }
    // Hatched ring.
    for (int i = 0; i < 56; ++i) {
        const float a = float(i) * 2.f * kPi / 56.f;
        const float ca = std::cos(a), sa = std::sin(a);
        line(c, cx + ca * 22.6f + sa * 0.8f, cy + sa * 22.6f - ca * 0.8f, cx + ca * 25.6f - sa * 0.8f, cy + sa * 25.6f + ca * 0.8f, engr.Get(), 0.4f);
    }
    // Ring of flying birds.
    auto band = rad(c, cx, cy, 39, 39, {{0.f, rgb(0x5A3A12, 0.f)}, {0.69f, rgb(0x5A3A12, 0.f)}, {0.7f, rgb(0x5A3A12, 0.3f)}, {0.99f, rgb(0x5A3A12, 0.3f)}, {1.f, rgb(0x5A3A12, 0.f)}});
    fillE(c, cx, cy, 39, 39, band.Get());
    auto birdFill = lin(c, 0, 10, 0, 90, {{0.f, rgb(0xFFE6A6)}, {1.f, rgb(0xE8B45A)}});
    for (int i = 0; i < 6; ++i) {
        const float deg = float(i) * 60.f;
        drumBird(c, M3::Scale(1.15f, 1.15f) * M3::Rotation(-90) * M3::Translation(33, 0) * M3::Rotation(deg) * M3::Translation(cx, cy), birdFill.Get(), engr.Get());
    }
    // Outer zigzag band and dot ring.
    {
        Path z(c.f);
        constexpr int kN = 72;
        for (int i = 0; i <= kN; ++i) {
            const float a = float(i) * 2.f * kPi / float(kN);
            const float r = (i % 2) ? 40.8f : 43.4f;
            if (i == 0) z.M(cx + std::cos(a) * r, cy + std::sin(a) * r);
            else z.L(cx + std::cos(a) * r, cy + std::sin(a) * r);
        }
        z.O();
        auto zg = z.done();
        stroke(c, zg.Get(), engr.Get(), 0.45f);
    }
    for (int i = 0; i < 48; ++i) {
        const float a = float(i) * 2.f * kPi / 48.f;
        fillE(c, cx + std::cos(a) * 45.9f, cy + std::sin(a) * 45.9f, 0.55f, 0.55f, engr.Get());
    }
    // Patina blotches and sheen.
    const float pat[][3] = {{30, 70, 9}, {72, 26, 7}, {78, 66, 6}, {22, 36, 5}};
    for (const auto& p : pat) fillE(c, p[0], p[1], p[2], p[2], rad(c, p[0], p[1], p[2], p[2], {{0.f, rgb(0x4FA38A, 0.35f)}, {1.f, rgb(0x4FA38A, 0.f)}}).Get());
    c.dc->FillRectangle(D2D1::RectF(0, 0, 100, 100), lin(c, 10, 10, 90, 90, {{0.f, rgb(0xFFF2C8, 0.28f)}, {0.5f, rgb(0xFFF2C8, 0.f)}, {1.f, rgb(0x000000, 0.12f)}}).Get());
    ringE(c, cx, cy, R - 0.5f, R - 0.5f, sol(c, 0x3E2A0E, 0.6f).Get(), 1.f);
}

void ancientCloud(Ctx& c) {
    const std::uint32_t gold = 0xC9963A;
    auto l1 = ell(c, 31, 55, 14, 13);
    auto l2 = ell(c, 50, 45, 17, 16);
    auto l3 = ell(c, 69, 53, 14, 13);
    auto l4 = ell(c, 18, 63, 9, 8);
    auto l5 = ell(c, 83, 62, 9, 8);
    auto base = rrect(c, 12, 56, 90, 71, 7.5f);
    auto cloud = unite(c, {l1.Get(), l2.Get(), l3.Get(), l4.Get(), l5.Get(), base.Get()});
    glow(c, 50, 56, 44, 0xFFD98A, 0.28f);
    // Tail wisp curling down to the right.
    auto wisp = c.path().M(76, 70).C(86, 74, 92, 80, 90, 86).C(89, 90, 84, 90, 84, 86).C(84, 83, 88, 83, 88, 85).O().done();
    stroke(c, wisp.Get(), sol(c, 0xFFF6E2).Get(), 3.6f);
    stroke(c, wisp.Get(), sol(c, gold, 0.8f).Get(), 1.f);
    body(c, cloud.Get(), lin(c, 0, 28, 0, 72, {{0.f, rgb(0xFFFFFF)}, {0.6f, rgb(0xFFF8E8)}, {1.f, rgb(0xF6E2B8)}}).Get(), gold, 0.75f, 0.18f, 1.1f);
    auto curl = sol(c, gold, 0.85f);
    auto s1 = spiral(c, 50, 46, 10, 1.4f, kPi * 0.9f, 1.f);
    auto s2 = spiral(c, 31, 56, 7.5f, 1.3f, 0.f, -1.f);
    auto s3 = spiral(c, 69, 54, 7.5f, 1.3f, kPi, 1.f);
    stroke(c, s1.Get(), curl.Get(), 1.2f);
    stroke(c, s2.Get(), curl.Get(), 1.1f);
    stroke(c, s3.Get(), curl.Get(), 1.1f);
    auto baseLine = c.path().M(16, 66).L(84, 66).O().done();
    stroke(c, baseLine.Get(), sol(c, gold, 0.5f).Get(), 0.8f);
    gloss(c, 44, 36, 12, 5, 0.8f);
}

void halo(Ctx& c) {
    const float cx = 50, cy = 50, R = 30;
    glow(c, cx, cy, 50, 0xFFE08A, 0.45f);
    auto rayFill = rad(c, cx, cy, 49, 49, {{0.f, rgb(0xFFF2C0, 0.f)}, {0.55f, rgb(0xFFF2C0, 0.75f)}, {1.f, rgb(0xFFD970, 0.f)}});
    for (int i = 0; i < 24; ++i) {
        const float a = float(i) * 2.f * kPi / 24.f;
        const float len = (i % 2) ? 42.f : 49.f;
        const float w = (i % 2) ? 1.2f : 2.f;
        const float ca = std::cos(a), sa = std::sin(a);
        auto ray = polygon(c.f, {pt(cx + ca * (R - 2) - sa * w, cy + sa * (R - 2) + ca * w), pt(cx + ca * len, cy + sa * len),
                                 pt(cx + ca * (R - 2) + sa * w, cy + sa * (R - 2) - ca * w)});
        c.dc->FillGeometry(ray.Get(), rayFill.Get());
    }
    const float widths[] = {16.f, 10.f, 6.f};
    const float alphas[] = {0.14f, 0.25f, 0.45f};
    for (int i = 0; i < 3; ++i) ringE(c, cx, cy, R, R, sol(c, 0xFFD34E, alphas[i]).Get(), widths[i]);
    ringE(c, cx, cy, R, R, lin(c, 20, 20, 80, 80, {{0.f, rgb(0xFFFBE6)}, {0.5f, rgb(0xFFE08A)}, {1.f, rgb(0xF2B640)}}).Get(), 3.2f);
    ringE(c, cx, cy, R, R, sol(c, 0xFFFFFF, 0.9f).Get(), 1.f);
}

// ===================================================================== stickers

void giftBox(Ctx& c, int v) {
    struct Look {
        std::uint32_t box, boxDark, ribbon, ribbonDark;
    };
    static const Look kLooks[] = {{0xF0524A, 0xB2201E, 0xFFD54F, 0xD99A1A}, {0x2EC4A6, 0x13806E, 0xF0524A, 0xA8201E}, {0x9B6CE0, 0x5E36A8, 0xFFB3D1, 0xE06A9A}};
    const Look& L = kLooks[std::clamp(v, 0, 2)];
    const std::uint32_t rim = 0x3A1A10;
    auto box = rrect(c, 19, 44, 81, 92, 4);
    body(c, box.Get(), lin(c, 19, 0, 81, 0, {{0.f, rgb(L.box)}, {0.6f, rgb(L.box)}, {1.f, rgb(L.boxDark)}}).Get(), rim, 0.35f, 0.3f);
    {
        Clip clip(c, box.Get());
        if (v == 1) {
            auto dot = sol(c, 0xFFFFFF, 0.55f);
            for (int r = 0; r < 4; ++r)
                for (int col = 0; col < 5; ++col) fillE(c, 24 + float(col) * 13 + ((r % 2) ? 6.5f : 0.f), 51 + float(r) * 12, 2.2f, 2.2f, dot.Get());
        } else if (v == 2) {
            auto st = sol(c, 0xFFFFFF, 0.22f);
            for (int i = -2; i < 8; ++i) line(c, 10 + float(i) * 12, 96, 40 + float(i) * 12, 40, st.Get(), 4.f);
        }
        fillE(c, 50, 46, 34, 4, sol(c, 0x000000, 0.18f).Get());
    }
    auto rib = lin(c, 44, 0, 56, 0, {{0.f, rgb(L.ribbon)}, {0.5f, rgb(0xFFFFFF, 1.f)}, {0.55f, rgb(L.ribbon)}, {1.f, rgb(L.ribbonDark)}});
    c.dc->FillRectangle(D2D1::RectF(44.5f, 44, 55.5f, 92), rib.Get());
    auto lid = rrect(c, 14, 33, 86, 47, 3.5f);
    body(c, lid.Get(), lin(c, 0, 33, 0, 47, {{0.f, rgb(L.box)}, {1.f, rgb(L.boxDark)}}).Get(), rim, 0.35f, 0.25f);
    c.dc->FillRectangle(D2D1::RectF(44.5f, 33, 55.5f, 47), rib.Get());
    gloss(c, 30, 36, 14, 2.2f, 0.55f);
    // Bow.
    auto loopL = c.path().M(50, 33).C(40, 13, 21, 15, 27, 28).C(31, 34, 43, 35, 50, 33).done();
    auto loopR = c.path().M(50, 33).C(60, 13, 79, 15, 73, 28).C(69, 34, 57, 35, 50, 33).done();
    auto ribFill = lin(c, 0, 14, 0, 36, {{0.f, rgb(L.ribbon)}, {1.f, rgb(L.ribbonDark)}});
    body(c, loopL.Get(), ribFill.Get(), rim, 0.35f, 0.2f);
    body(c, loopR.Get(), ribFill.Get(), rim, 0.35f, 0.2f);
    auto inner = sol(c, L.ribbonDark, 0.55f);
    fillE(c, 36, 26, 5, 2.6f, inner.Get());
    fillE(c, 64, 26, 5, 2.6f, inner.Get());
    auto knot = ell(c, 50, 32, 5.5f, 4.5f);
    body(c, knot.Get(), rad(c, 50, 31, 6, 5, {{0.f, rgb(0xFFFFFF)}, {0.3f, rgb(L.ribbon)}, {1.f, rgb(L.ribbonDark)}}, -2, -2).Get(), rim, 0.35f, 0.f);
}

void santa(Ctx& c) {
    const std::uint32_t rim = 0x4A1010;
    auto red = lin(c, 0, 44, 0, 90, {{0.f, rgb(0xF0524A)}, {1.f, rgb(0xB01C1C)}});
    auto fur = lin(c, 0, 0, 0, 100, {{0.f, rgb(0xFFFFFF)}, {1.f, rgb(0xE8ECF2)}});
    auto boot = sol(c, 0x3E2A22);
    fillE(c, 50, 96, 26, 2.2f, sol(c, 0x000000, 0.18f).Get());
    auto b1 = ell(c, 39, 92, 9, 4.6f);
    auto b2 = ell(c, 61, 92, 9, 4.6f);
    body(c, b1.Get(), boot.Get(), 0x000000, 0.f, 0.f);
    body(c, b2.Get(), boot.Get(), 0x000000, 0.f, 0.f);
    gloss(c, 37, 90, 4, 1.5f, 0.35f);
    gloss(c, 59, 90, 4, 1.5f, 0.35f);
    // Left arm (hanging) and right arm (waving).
    auto armL = c.path().M(32, 56).C(24, 62, 20, 70, 22, 76).L(29, 76).C(30, 70, 33, 66, 36, 62).done();
    body(c, armL.Get(), red.Get(), rim, 0.35f, 0.2f);
    fillE(c, 25, 78, 5.2f, 5, sol(c, 0x2E8A4A).Get());
    auto armR = c.path().M(66, 56).C(74, 52, 80, 44, 82, 36).L(88, 39).C(85, 48, 78, 58, 70, 64).done();
    body(c, armR.Get(), red.Get(), rim, 0.35f, 0.2f);
    auto mit = ell(c, 85.5f, 34.5f, 5.2f, 5.6f);
    body(c, mit.Get(), sol(c, 0x2E8A4A).Get(), 0x0E3A1E, 0.4f, 0.f);
    fillE(c, 80.5f, 39, 4.8f, 2.6f, fur.Get());
    auto suit = c.path().M(29, 86).C(25, 62, 34, 48, 50, 48).C(66, 48, 75, 62, 71, 86).Q(50, 92, 29, 86).done();
    body(c, suit.Get(), red.Get(), rim, 0.4f, 0.28f);
    c.dc->FillRectangle(D2D1::RectF(48, 52, 52, 82), fur.Get());
    auto hem = c.path().M(28, 82).Q(50, 89, 72, 82).L(72.5f, 87.5f).Q(50, 95, 27.5f, 87.5f).Z().done();
    body(c, hem.Get(), fur.Get(), 0x8A96A8, 0.35f, 0.f);
    auto belt = c.path().M(27.5f, 69).Q(50, 74, 72.5f, 69).L(72.5f, 75).Q(50, 80, 27.5f, 75).Z().done();
    c.dc->FillGeometry(belt.Get(), sol(c, 0x3A2826).Get());
    auto buckle = rrect(c, 44.5f, 70.5f, 55.5f, 78.5f, 1.5f);
    c.dc->DrawGeometry(buckle.Get(), lin(c, 0, 70, 0, 79, {{0.f, rgb(0xFFE39A)}, {1.f, rgb(0xD49A2E)}}).Get(), 2.f);
    gloss(c, 40, 56, 7, 4, 0.3f);
    // Head.
    auto face = ell(c, 50, 36, 13.5f, 13);
    body(c, face.Get(), rad(c, 50, 34, 15, 15, {{0.f, rgb(0xFFDCC0)}, {1.f, rgb(0xF0B48C)}}, -3, -3).Get(), 0x8A5A40, 0.35f, 0.2f);
    auto beard = unite(c, {ell(c, 38, 42, 7, 7).Get(), ell(c, 43.5f, 50.5f, 8, 8).Get(), ell(c, 56.5f, 50.5f, 8, 8).Get(),
                           ell(c, 62, 42, 7, 7).Get(), ell(c, 50, 55, 8.5f, 8).Get(), ell(c, 50, 45, 10, 7).Get()});
    body(c, beard.Get(), fur.Get(), 0x8A96A8, 0.45f, 0.18f);
    fillE(c, 50, 45, 8.5f, 4, sol(c, 0xFFFFFF).Get());
    auto stache = sol(c, 0xFFFFFF);
    fillE(c, 45, 41.5f, 5.6f, 3.2f, stache.Get());
    fillE(c, 55, 41.5f, 5.6f, 3.2f, stache.Get());
    ringE(c, 45, 41.5f, 5.6f, 3.2f, sol(c, 0x8A96A8, 0.35f).Get(), 0.5f);
    ringE(c, 55, 41.5f, 5.6f, 3.2f, sol(c, 0x8A96A8, 0.35f).Get(), 0.5f);
    fillE(c, 50, 38.5f, 3.2f, 2.8f, rad(c, 50, 38, 3.4f, 3, {{0.f, rgb(0xFFB0A0)}, {1.f, rgb(0xE07A66)}}, -1, -1).Get());
    auto eye = sol(c, 0x3A2420);
    auto eyes = c.path().M(42.5f, 33.5f).Q(44.5f, 31.2f, 46.5f, 33.5f).O().M(53.5f, 33.5f).Q(55.5f, 31.2f, 57.5f, 33.5f).O().done();
    stroke(c, eyes.Get(), eye.Get(), 1.2f);
    fillE(c, 41, 38, 2.6f, 1.6f, sol(c, 0xFF8A8A, 0.5f).Get());
    fillE(c, 59, 38, 2.6f, 1.6f, sol(c, 0xFF8A8A, 0.5f).Get());
    // Hat.
    auto hat = c.path().M(36.5f, 27).C(37, 12, 50, 4, 63, 9).C(71, 12, 76, 18, 79, 25).C(74, 21, 69, 20, 65, 22).L(63.5f, 27).Z().done();
    body(c, hat.Get(), red.Get(), rim, 0.4f, 0.2f);
    gloss(c, 50, 13, 7, 3, 0.35f);
    auto brim = rrect(c, 34, 23, 66, 31, 4);
    body(c, brim.Get(), fur.Get(), 0x8A96A8, 0.4f, 0.15f);
    auto pom = ell(c, 79.5f, 27, 5, 5);
    body(c, pom.Get(), fur.Get(), 0x8A96A8, 0.4f, 0.15f);
}

void christmasTree(Ctx& c) {
    const std::uint32_t rim = 0x0E3A1E;
    auto pot = polygon(c.f, {pt(38, 84), pt(62, 84), pt(59, 97), pt(41, 97)});
    body(c, pot.Get(), lin(c, 38, 0, 62, 0, {{0.f, rgb(0xE8443A)}, {1.f, rgb(0x9A1E1E)}}).Get(), 0x4A0E0E, 0.4f, 0.25f);
    c.dc->FillRectangle(D2D1::RectF(38, 84, 62, 87), sol(c, 0xF5C451).Get());
    c.dc->FillRectangle(D2D1::RectF(46, 76, 54, 84), sol(c, 0x7A4A24).Get());
    auto green = lin(c, 20, 10, 80, 80, {{0.f, rgb(0x5FD07E)}, {0.5f, rgb(0x2E9A52)}, {1.f, rgb(0x1A6A38)}});
    auto t1 = c.path().M(50, 34).C(56, 46, 70, 62, 86, 74).Q(78, 80, 70, 76).Q(60, 82, 50, 78).Q(40, 82, 30, 76).Q(22, 80, 14, 74).C(30, 62, 44, 46, 50, 34).done();
    auto t2 = c.path().M(50, 20).C(55, 30, 66, 44, 79, 54).Q(71, 59, 63, 55).Q(56, 60, 50, 57).Q(44, 60, 37, 55).Q(29, 59, 21, 54).C(34, 44, 45, 30, 50, 20).done();
    auto t3 = c.path().M(50, 10).C(54, 18, 62, 28, 71, 36).Q(65, 40, 59, 37).Q(54, 41, 50, 39).Q(46, 41, 41, 37).Q(35, 40, 29, 36).C(38, 28, 46, 18, 50, 10).done();
    body(c, t1.Get(), green.Get(), rim, 0.45f, 0.25f);
    body(c, t2.Get(), green.Get(), rim, 0.45f, 0.22f);
    body(c, t3.Get(), green.Get(), rim, 0.45f, 0.2f);
    // Garlands.
    auto garland = sol(c, 0xFFD36A, 0.9f);
    auto gl = c.path().M(36, 34).Q(50, 42, 64, 30).O().M(28, 52).Q(50, 62, 72, 46).O().M(22, 70).Q(50, 80, 80, 64).O().done();
    stroke(c, gl.Get(), garland.Get(), 1.4f);
    // Lights.
    const float lights[][2] = {{42, 36}, {56, 34}, {34, 54}, {46, 57}, {60, 53}, {68, 49}, {28, 71}, {40, 75}, {54, 75}, {66, 71}, {76, 66}, {50, 26}};
    const std::uint32_t cols[] = {0xFF5A5A, 0xFFE066, 0x5AB8FF, 0xFF8AD8, 0xFFFFFF, 0xFFA040};
    for (int i = 0; i < int(std::size(lights)); ++i) {
        const std::uint32_t col = cols[i % 6];
        glow(c, lights[i][0], lights[i][1], 5, col, 0.6f);
        fillE(c, lights[i][0], lights[i][1], 1.9f, 1.9f, sol(c, col).Get());
        fillE(c, lights[i][0] - 0.6f, lights[i][1] - 0.6f, 0.6f, 0.6f, sol(c, 0xFFFFFF, 0.9f).Get());
    }
    glow(c, 50, 10, 14, 0xFFE58A, 0.6f);
    auto st = star(c.f, pt(50, 10), 9, 0.45f);
    body(c, st.Get(), rad(c, 50, 9, 9, 9, {{0.f, rgb(0xFFFBE0)}, {0.5f, rgb(0xFFD54F)}, {1.f, rgb(0xE8A020)}}).Get(), 0x8A5A10, 0.45f, 0.2f);
}

void candyCane(Ctx& c) {
    c.at(M3::Rotation(-12, pt(50, 55)) * M3::Translation(6, 0));
    auto center = c.path().M(58, 92).L(58, 34).C(58, 14, 30, 14, 30, 34).L(30, 41).O().done();
    auto cane = widen(c, center.Get(), 14);
    if (!cane) return;
    body(c, cane.Get(), lin(c, 51, 0, 65, 0, {{0.f, rgb(0xFFFFFF)}, {0.6f, rgb(0xF6F2F2)}, {1.f, rgb(0xD8D0D4)}}).Get(), 0x6A1018, 0.45f, 0.3f);
    {
        Clip clip(c, cane.Get());
        auto redB = sol(c, 0xE0242E);
        auto thin = sol(c, 0x2E9A52, 0.9f);
        for (int i = -6; i < 12; ++i) {
            const float x = float(i) * 13.f;
            line(c, x, 0, x + 100, 100, redB.Get(), 4.5f);
            line(c, x + 5.5f, 0, x + 105.5f, 100, thin.Get(), 1.2f);
        }
        auto shade = lin(c, 51, 0, 65, 0, {{0.f, rgb(0x000000, 0.f)}, {0.6f, rgb(0x000000, 0.f)}, {1.f, rgb(0x000000, 0.22f)}});
        c.dc->FillRectangle(D2D1::RectF(51, 30, 65, 100), shade.Get());
    }
    auto hl = c.path().M(55, 88).L(55, 34).C(55, 19, 35, 18, 33.5f, 30).O().done();
    stroke(c, hl.Get(), sol(c, 0xFFFFFF, 0.55f).Get(), 2.f);
    c.home();
}

void bell(Ctx& c) {
    const std::uint32_t rim = 0x6A4210;
    auto metal = lin(c, 20, 0, 80, 0, {{0.f, rgb(0xB57D22)}, {0.3f, rgb(0xFFE7A0)}, {0.55f, rgb(0xF2C048)}, {1.f, rgb(0x9A6414)}});
    auto clapper = ell(c, 50, 85, 6.5f, 6.5f);
    body(c, clapper.Get(), rad(c, 50, 84, 7, 7, {{0.f, rgb(0xFFF0B8)}, {1.f, rgb(0xB57D22)}}, -2, -2).Get(), rim, 0.45f, 0.25f);
    auto shell = c.path().M(50, 22).C(34, 22, 30, 36, 30, 50).C(30, 63, 26, 71, 19, 77).L(81, 77).C(74, 71, 70, 63, 70, 50).C(70, 36, 66, 22, 50, 22).done();
    body(c, shell.Get(), metal.Get(), rim, 0.45f, 0.3f);
    auto lip = rrect(c, 15, 74, 85, 83, 4.5f);
    body(c, lip.Get(), metal.Get(), rim, 0.45f, 0.2f);
    auto band = sol(c, 0x8A5A14, 0.35f);
    auto b1 = c.path().M(31, 60).Q(50, 64, 69, 60).O().done();
    stroke(c, b1.Get(), band.Get(), 1.f);
    gloss(c, 40, 42, 5, 16, 0.55f);
    // Bow and holly.
    auto leafG = lin(c, 20, 10, 80, 30, {{0.f, rgb(0x5FD07E)}, {1.f, rgb(0x1E7A3E)}});
    leaf(c, 50, 22, 22, 6, -160, leafG.Get(), sol(c, 0x0E4A22, 0.6f).Get());
    leaf(c, 50, 22, 22, 6, -20, leafG.Get(), sol(c, 0x0E4A22, 0.6f).Get());
    auto ribbon = lin(c, 0, 8, 0, 36, {{0.f, rgb(0xF0524A)}, {1.f, rgb(0xA01818)}});
    auto loops = c.path().M(50, 21).C(40, 5, 26, 10, 32, 21).C(36, 25, 44, 24, 50, 21).M(50, 21).C(60, 5, 74, 10, 68, 21).C(64, 25, 56, 24, 50, 21)
                     .M(48, 22).L(40, 36).L(44, 36).L(46.5f, 33).L(50, 23).Z().M(52, 22).L(60, 36).L(56, 36).L(53.5f, 33).L(50, 23).Z()
                     .done();
    body(c, loops.Get(), ribbon.Get(), 0x4A0808, 0.4f, 0.2f);
    auto berry = rad(c, 50, 20, 3, 3, {{0.f, rgb(0xFF8A8A)}, {1.f, rgb(0xC01818)}}, -1, -1);
    fillE(c, 47, 20, 2.8f, 2.8f, berry.Get());
    fillE(c, 53, 20, 2.8f, 2.8f, berry.Get());
    fillE(c, 50, 17, 2.8f, 2.8f, berry.Get());
}

void ornament(Ctx& c, int v) {
    struct Look {
        std::uint32_t lit, base, dark;
    };
    static const Look kLooks[] = {{0xFF8A8A, 0xE0242E, 0x7A0A12}, {0x9AD4FF, 0x2F78D8, 0x0E2A70}, {0x8EF0B0, 0x1E9A52, 0x0A4A26}};
    const Look& L = kLooks[std::clamp(v, 0, 2)];
    const float cx = 50, cy = 58, R = 35;
    auto hook = c.path().M(46, 18).C(44, 8, 56, 8, 54, 18).O().done();
    stroke(c, hook.Get(), sol(c, 0xB8BEC8).Get(), 1.6f);
    auto sphere = ell(c, cx, cy, R, R);
    body(c, sphere.Get(), rad(c, cx, cy, R, R, {{0.f, rgb(L.lit)}, {0.5f, rgb(L.base)}, {1.f, rgb(L.dark)}}, -12, -14).Get(), L.dark, 0.5f, 0.3f);
    {
        Clip clip(c, sphere.Get());
        if (v == 0) {
            auto band = c.path().M(10, 52).Q(50, 64, 90, 52).L(90, 62).Q(50, 74, 10, 62).Z().done();
            c.dc->FillGeometry(band.Get(), lin(c, 0, 52, 0, 72, {{0.f, rgb(0xFFE39A)}, {1.f, rgb(0xD49A2E)}}).Get());
            for (float x : {26.f, 50.f, 74.f}) {
                auto s = star(c.f, pt(x, 62 - std::fabs(x - 50) * 0.18f), 3.6f, 0.45f);
                c.dc->FillGeometry(s.Get(), sol(c, 0xB01C1C).Get());
            }
            auto dot = sol(c, 0xFFD36A, 0.9f);
            for (float x : {30.f, 50.f, 70.f}) {
                fillE(c, x, 42, 1.4f, 1.4f, dot.Get());
                fillE(c, x, 82, 1.4f, 1.4f, dot.Get());
            }
        } else if (v == 1) {
            auto snow = sol(c, 0xFFFFFF, 0.9f);
            for (int i = 0; i < 6; ++i) {
                const float a = float(i) * kPi / 3.f;
                const float ca = std::cos(a), sa = std::sin(a);
                line(c, cx, cy, cx + ca * 17, cy + sa * 17, snow.Get(), 1.8f);
                const float bx = cx + ca * 11, by = cy + sa * 11;
                const float a1 = a + 0.7f, a2 = a - 0.7f;
                line(c, bx, by, bx + std::cos(a1) * 5, by + std::sin(a1) * 5, snow.Get(), 1.4f);
                line(c, bx, by, bx + std::cos(a2) * 5, by + std::sin(a2) * 5, snow.Get(), 1.4f);
            }
            fillE(c, cx, cy, 2.6f, 2.6f, snow.Get());
            auto zig = c.path().M(14, 36).L(22, 32).L(30, 36).L(38, 32).L(46, 36).L(54, 32).L(62, 36).L(70, 32).L(78, 36).L(86, 32).O().done();
            stroke(c, zig.Get(), sol(c, 0xFFFFFF, 0.6f).Get(), 1.4f);
            auto zig2 = c.path().M(14, 82).L(22, 86).L(30, 82).L(38, 86).L(46, 82).L(54, 86).L(62, 82).L(70, 86).L(78, 82).L(86, 86).O().done();
            stroke(c, zig2.Get(), sol(c, 0xFFFFFF, 0.6f).Get(), 1.4f);
        } else {
            auto gold = sol(c, 0xFFD36A, 0.85f);
            for (int i = 0; i < 4; ++i) {
                const float y = 40 + float(i) * 12;
                auto w = c.path().M(10, y).Q(20, y - 5, 30, y).Q(40, y + 5, 50, y).Q(60, y - 5, 70, y).Q(80, y + 5, 90, y).O().done();
                stroke(c, w.Get(), gold.Get(), 1.6f);
            }
        }
        // Glass reflection.
        fillE(c, cx, cy, R, R, rad(c, cx, cy, R, R, {{0.f, rgb(0x000000, 0.f)}, {0.7f, rgb(0x000000, 0.f)}, {1.f, rgb(0x000000, 0.25f)}}, 8, 8).Get());
        auto refl = c.path().M(30, 82).Q(50, 92, 72, 80).O().done();
        stroke(c, refl.Get(), sol(c, 0xFFFFFF, 0.3f).Get(), 2.f);
    }
    c.at(M3::Rotation(-35) * M3::Translation(37, 42));
    fillE(c, 0, 0, 12, 7, rad(c, 0, 0, 12, 7, {{0.f, rgb(0xFFFFFF, 0.75f)}, {1.f, rgb(0xFFFFFF, 0.f)}}).Get());
    c.home();
    fillE(c, 34, 38, 2.6f, 2.6f, sol(c, 0xFFFFFF, 0.9f).Get());
    auto cap = rrect(c, 41, 17, 59, 27, 2);
    body(c, cap.Get(), lin(c, 41, 0, 59, 0, {{0.f, rgb(0xB57D22)}, {0.35f, rgb(0xFFE7A0)}, {1.f, rgb(0x9A6414)}}).Get(), 0x5A3A10, 0.5f, 0.2f);
    auto ridge = sol(c, 0x7A4A10, 0.45f);
    for (float x : {45.f, 50.f, 55.f}) line(c, x, 18.5f, x, 25.5f, ridge.Get(), 0.7f);
}

void stocking(Ctx& c) {
    const std::uint32_t rim = 0x4A0E0E;
    auto sock = c.path().M(30, 26).L(62, 26).L(62, 56).C(62, 63, 66, 66, 73, 68).C(86, 72, 90, 86, 81, 92).C(75, 96, 62, 94, 52, 90).L(40, 84).C(30, 79, 30, 72, 30, 64).Z().done();
    body(c, sock.Get(), lin(c, 30, 0, 90, 0, {{0.f, rgb(0xF0524A)}, {1.f, rgb(0xA61C1C)}}).Get(), rim, 0.45f, 0.3f);
    {
        Clip clip(c, sock.Get());
        auto white = sol(c, 0xFFFFFF, 0.9f);
        c.dc->FillRectangle(D2D1::RectF(20, 40, 80, 44), white.Get());
        c.dc->FillRectangle(D2D1::RectF(20, 50, 80, 54), white.Get());
        auto green = rad(c, 82, 84, 14, 14, {{0.f, rgb(0x5FD07E)}, {1.f, rgb(0x1E7A3E)}});
        fillE(c, 84, 85, 13, 13, green.Get());
        fillE(c, 32, 82, 10, 10, green.Get());
        gloss(c, 40, 60, 6, 18, 0.25f);
    }
    auto cuff = unite(c, {rrect(c, 25, 13, 67, 31, 6).Get(), ell(c, 30, 22, 7, 9).Get(), ell(c, 62, 22, 7, 9).Get()});
    body(c, cuff.Get(), lin(c, 0, 12, 0, 32, {{0.f, rgb(0xFFFFFF)}, {1.f, rgb(0xE2E6EE)}}).Get(), 0x7A8494, 0.45f, 0.25f);
    auto fluff = sol(c, 0xC8CED8, 0.6f);
    const D2D1_POINT_2F dots[] = {{34, 18}, {42, 24}, {50, 17}, {57, 25}, {38, 27}, {60, 17}, {47, 27}};
    for (const auto& d : dots) fillE(c, d.x, d.y, 1.2f, 1.2f, fluff.Get());
    auto loop = c.path().M(29, 15).C(24, 6, 33, 4, 34, 14).O().done();
    stroke(c, loop.Get(), sol(c, 0xC0392B).Get(), 2.f);
    auto st = star(c.f, pt(56, 70), 6, 0.45f);
    c.dc->FillGeometry(st.Get(), sol(c, 0xFFD54F).Get());
}

void rose(Ctx& c) {
    const std::uint32_t rim = 0x4A0610;
    auto stemB = lin(c, 44, 0, 54, 0, {{0.f, rgb(0x6CC46A)}, {1.f, rgb(0x2A7A34)}});
    auto stemP = c.path().M(50, 46).C(52, 62, 46, 76, 49, 96).O().done();
    shadow(c, stemP.Get(), 1.f, 0.f);
    stroke(c, stemP.Get(), sol(c, 0x1E5A26).Get(), 4.4f);
    stroke(c, stemP.Get(), stemB.Get(), 3.f);
    auto thorn = sol(c, 0x2A7A34);
    auto th = c.path().M(50.5f, 63).L(54.5f, 61).L(50.8f, 66).Z().M(48, 80).L(44, 78.5f).L(47.6f, 83).Z().done();
    c.dc->FillGeometry(th.Get(), thorn.Get());
    auto leafB = lin(c, 20, 60, 80, 90, {{0.f, rgb(0x7FD46E)}, {1.f, rgb(0x2E8A3A)}});
    auto vein = sol(c, 0x1E5A26, 0.6f);
    leaf(c, 51, 70, 22, 7, -28, leafB.Get(), vein.Get());
    leaf(c, 48, 82, 20, 6.5f, -158, leafB.Get(), vein.Get());
    // Bloom.
    auto dark = rad(c, 50, 26, 26, 26, {{0.f, rgb(0xD0283A)}, {1.f, rgb(0x7A0A18)}});
    auto mid = rad(c, 50, 30, 22, 22, {{0.f, rgb(0xF0505E)}, {1.f, rgb(0xB0182A)}}, -4, -6);
    auto lite = lin(c, 0, 26, 0, 50, {{0.f, rgb(0xFF6A78)}, {1.f, rgb(0xB81A2C)}});
    auto backL = c.path().M(50, 30).C(36, 34, 24, 26, 26, 14).C(32, 8, 44, 10, 50, 18).done();
    auto backR = c.path().M(50, 30).C(64, 34, 76, 26, 74, 14).C(68, 8, 56, 10, 50, 18).done();
    body(c, backL.Get(), dark.Get(), rim, 0.4f, 0.2f);
    body(c, backR.Get(), dark.Get(), rim, 0.4f, 0.2f);
    auto bud = ell(c, 50, 24, 13, 11);
    body(c, bud.Get(), mid.Get(), rim, 0.35f, 0.f);
    auto sp = c.path().M(50, 26).C(46, 26, 45, 21, 50, 20).C(56, 20, 56, 28, 50, 29).C(42, 29, 40, 19, 48, 16).O().done();
    stroke(c, sp.Get(), sol(c, 0x7A0A18, 0.7f).Get(), 1.f);
    auto frontL = c.path().M(25, 20).C(22, 38, 36, 48, 50, 49).C(44, 42, 38, 32, 25, 20).done();
    auto frontR = c.path().M(75, 20).C(78, 38, 64, 48, 50, 49).C(56, 42, 62, 32, 75, 20).done();
    auto frontC = c.path().M(33, 30).C(36, 46, 64, 46, 67, 30).C(60, 37, 40, 37, 33, 30).done();
    body(c, frontL.Get(), mid.Get(), rim, 0.4f, 0.15f);
    body(c, frontR.Get(), mid.Get(), rim, 0.4f, 0.15f);
    body(c, frontC.Get(), lite.Get(), rim, 0.4f, 0.15f);
    gloss(c, 42, 38, 6, 2.2f, 0.45f);
    auto sepal = sol(c, 0x2E8A3A);
    leaf(c, 50, 47, 9, 2.6f, 140, sepal.Get(), nullptr);
    leaf(c, 50, 47, 9, 2.6f, 40, sepal.Get(), nullptr);
}

void birthdayCake(Ctx& c) {
    const std::uint32_t rim = 0x6A3A2A;
    auto plate = ell(c, 50, 89, 44, 6.5f);
    body(c, plate.Get(), lin(c, 0, 83, 0, 96, {{0.f, rgb(0xFFFFFF)}, {1.f, rgb(0xC8D0DC)}}).Get(), 0x6A7484, 0.45f, 0.28f);
    auto cake = c.path().M(16, 54).L(84, 54).L(84, 84).C(84, 90, 16, 90, 16, 84).Z().done();
    body(c, cake.Get(), lin(c, 16, 0, 84, 0, {{0.f, rgb(0xFFE9C8)}, {0.6f, rgb(0xF6D4A4)}, {1.f, rgb(0xD8A870)}}).Get(), rim, 0.4f, 0.2f);
    {
        Clip clip(c, cake.Get());
        auto fill = c.path().M(10, 70).Q(50, 76, 90, 70).L(90, 74).Q(50, 80, 10, 74).Z().done();
        c.dc->FillGeometry(fill.Get(), sol(c, 0xF06292).Get());
    }
    auto icing = c.path()
                     .M(15, 54)
                     .C(15, 44, 85, 44, 85, 54)
                     .L(85, 60).Q(82, 66, 79, 60).L(79, 58).Q(75, 58, 73, 61).Q(70, 70, 67, 61).Q(62, 59, 58, 62).Q(55, 66, 52, 62)
                     .Q(46, 60, 42, 63).Q(39, 71, 36, 63).Q(31, 60, 27, 62).Q(24, 67, 21, 61).Q(18, 59, 15, 60)
                     .Z()
                     .done();
    body(c, icing.Get(), lin(c, 0, 44, 0, 70, {{0.f, rgb(0xFFC2DA)}, {1.f, rgb(0xF06292)}}).Get(), 0x8A1E48, 0.4f, 0.15f);
    gloss(c, 40, 50, 16, 2.5f, 0.6f);
    const float spr[][3] = {{30, 51, 20}, {40, 49, -30}, {60, 49, 50}, {70, 51, -10}, {50, 53, 70}, {24, 54, -40}, {77, 54, 30}};
    const std::uint32_t sc[] = {0xFFE066, 0x5AB8FF, 0x7EE08A, 0xFFFFFF, 0xB98AFF, 0xFFE066, 0x5AB8FF};
    for (int i = 0; i < 7; ++i) {
        c.at(M3::Rotation(spr[i][2]) * M3::Translation(spr[i][0], spr[i][1]));
        c.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(-1.8f, -0.6f, 1.8f, 0.6f), 0.6f, 0.6f), sol(c, sc[i]).Get());
    }
    c.home();
    const float cxs[] = {36, 50, 64};
    const std::uint32_t candle[] = {0x5AB8FF, 0xFFE066, 0x7EE08A};
    for (int i = 0; i < 3; ++i) {
        const float x = cxs[i];
        auto cd = rrect(c, x - 2.6f, 28, x + 2.6f, 51, 1.2f);
        body(c, cd.Get(), lin(c, x - 3, 0, x + 3, 0, {{0.f, rgb(0xFFFFFF)}, {0.4f, rgb(candle[i])}, {1.f, rgb(candle[i])}}).Get(), 0x3A3A5A, 0.35f, 0.15f, 0.5f);
        {
            Clip clip(c, cd.Get());
            auto st = sol(c, 0xFFFFFF, 0.7f);
            for (int k = 0; k < 4; ++k) line(c, x - 4, 31 + float(k) * 6, x + 4, 27 + float(k) * 6, st.Get(), 1.2f);
        }
        line(c, x, 28, x, 25.5f, sol(c, 0x3A2A20).Get(), 0.7f);
        glow(c, x, 21, 9, 0xFFB040, 0.55f);
        auto flame = c.path().M(x, 14).C(x + 3.5f, 19, x + 3.5f, 25, x, 25.5f).C(x - 3.5f, 25, x - 3.5f, 19, x, 14).done();
        c.dc->FillGeometry(flame.Get(), rad(c, x, 22, 4, 7, {{0.f, rgb(0xFFFFFF)}, {0.4f, rgb(0xFFE066)}, {1.f, rgb(0xFF8A20)}}, 0, 2).Get());
    }
}

void partyHat(Ctx& c) {
    const std::uint32_t rim = 0x3A1A5A;
    auto cone = c.path().M(50, 12).L(79, 82).Q(50, 92, 21, 82).Z().done();
    body(c, cone.Get(), lin(c, 21, 0, 79, 0, {{0.f, rgb(0xB38AFF)}, {0.55f, rgb(0x8A5CE6)}, {1.f, rgb(0x5A34B0)}}).Get(), rim, 0.45f, 0.3f);
    {
        Clip clip(c, cone.Get());
        auto pink = sol(c, 0xFF7AB8);
        auto yel = sol(c, 0xFFD54F);
        for (int i = 0; i < 6; ++i) {
            const float y = 28 + float(i) * 12;
            line(c, 0, y + 16, 100, y - 16, (i % 2) ? yel.Get() : pink.Get(), 4.f);
        }
        auto dot = sol(c, 0xFFFFFF, 0.8f);
        const D2D1_POINT_2F d[] = {{45, 34}, {56, 44}, {40, 52}, {62, 60}, {48, 66}, {34, 74}, {66, 76}};
        for (const auto& p : d) fillE(c, p.x, p.y, 1.6f, 1.6f, dot.Get());
        auto shade = lin(c, 21, 0, 79, 0, {{0.f, rgb(0xFFFFFF, 0.2f)}, {0.5f, rgb(0xFFFFFF, 0.f)}, {1.f, rgb(0x000000, 0.25f)}});
        c.dc->FillRectangle(D2D1::RectF(0, 0, 100, 100), shade.Get());
    }
    // Fringe along the rim.
    auto fr = lin(c, 0, 76, 0, 94, {{0.f, rgb(0xFFF3B0)}, {1.f, rgb(0xF2B32A)}});
    for (int i = 0; i <= 10; ++i) {
        const float t = float(i) / 10.f;
        const float x = (1 - t) * (1 - t) * 21 + 2 * t * (1 - t) * 50 + t * t * 79;
        const float y = (1 - t) * (1 - t) * 82 + 2 * t * (1 - t) * 92 + t * t * 82;
        fillE(c, x, y, 3.6f, 3.6f, fr.Get());
    }
    auto pom = unite(c, {ell(c, 50, 11, 7, 7).Get(), ell(c, 45, 9, 4, 4).Get(), ell(c, 55, 9, 4, 4).Get(), ell(c, 50, 5, 4, 4).Get()});
    body(c, pom.Get(), rad(c, 48, 8, 9, 9, {{0.f, rgb(0xFFFBE0)}, {1.f, rgb(0xF2B32A)}}).Get(), 0x8A5A10, 0.4f, 0.2f);
}

void balloon(Ctx& c, int v) {
    struct Look {
        std::uint32_t lit, base, dark;
    };
    static const Look kLooks[] = {{0xFF9AA4, 0xF0303E, 0x9A0E1A}, {0x9ACBFF, 0x2F80E8, 0x123E90}, {0xFFF0A0, 0xFFC52E, 0xC07E0A}};
    const Look& L = kLooks[std::clamp(v, 0, 2)];
    auto str = c.path().M(50, 74).Q(42, 80, 50, 85).Q(58, 90, 50, 96).O().done();
    stroke(c, str.Get(), sol(c, 0x8A94A4).Get(), 1.f);
    auto b = c.path().M(50, 6).C(72, 6, 81, 24, 81, 38).C(81, 56, 64, 68, 50, 70).C(36, 68, 19, 56, 19, 38).C(19, 24, 28, 6, 50, 6).done();
    body(c, b.Get(), rad(c, 50, 38, 34, 36, {{0.f, rgb(L.lit)}, {0.45f, rgb(L.base)}, {1.f, rgb(L.dark)}}, -10, -14).Get(), L.dark, 0.5f, 0.3f);
    auto knot = polygon(c.f, {pt(50, 69), pt(45.5f, 75.5f), pt(54.5f, 75.5f)});
    body(c, knot.Get(), sol(c, L.base).Get(), L.dark, 0.5f, 0.f);
    c.at(M3::Rotation(25) * M3::Translation(36, 24));
    fillE(c, 0, 0, 6, 11, rad(c, 0, 0, 6, 11, {{0.f, rgb(0xFFFFFF, 0.8f)}, {1.f, rgb(0xFFFFFF, 0.f)}}).Get());
    c.home();
    fillE(c, 33, 19, 2, 2.4f, sol(c, 0xFFFFFF, 0.85f).Get());
    auto rimLight = c.path().M(70, 52).Q(64, 62, 56, 65).O().done();
    stroke(c, rimLight.Get(), sol(c, 0xFFFFFF, 0.3f).Get(), 1.6f);
}

}  // namespace

bool paintSpriteArtB(ID2D1DeviceContext* dc, ID2D1Factory1* factory, SpriteKind k, int variant, float size) {
    switch (k) {
    case SpriteKind::Dove:
    case SpriteKind::PaperPlane:
    case SpriteKind::Bat:
    case SpriteKind::Ghost:
    case SpriteKind::LacBird:
    case SpriteKind::ReindeerSleigh:
    case SpriteKind::GoldenCarp:
    case SpriteKind::Jellyfish:
    case SpriteKind::SkyWhale:
    case SpriteKind::Rabbit:
    case SpriteKind::PixelCritter:
    case SpriteKind::DragonBoat:
    case SpriteKind::Moon:
    case SpriteKind::Planet:
    case SpriteKind::BronzeDrum:
    case SpriteKind::AncientCloud:
    case SpriteKind::Halo:
    case SpriteKind::GiftBox:
    case SpriteKind::SantaClaus:
    case SpriteKind::ChristmasTree:
    case SpriteKind::CandyCane:
    case SpriteKind::Bell:
    case SpriteKind::Ornament:
    case SpriteKind::Stocking:
    case SpriteKind::Rose:
    case SpriteKind::BirthdayCake:
    case SpriteKind::PartyHat:
    case SpriteKind::BalloonSprite: break;
    default: return false;
    }
    Ctx c{dc, factory, M3::Scale(size / 100.f, size / 100.f), nullptr};
    factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND),
                               nullptr, 0, &c.round);
    c.home();
    switch (k) {
    case SpriteKind::Dove: dove(c); break;
    case SpriteKind::PaperPlane: paperPlane(c); break;
    case SpriteKind::Bat: bat(c); break;
    case SpriteKind::Ghost: ghost(c); break;
    case SpriteKind::LacBird: lacBird(c); break;
    case SpriteKind::ReindeerSleigh: reindeerSleigh(c); break;
    case SpriteKind::GoldenCarp: goldenCarp(c); break;
    case SpriteKind::Jellyfish: jellyfish(c); break;
    case SpriteKind::SkyWhale: skyWhale(c); break;
    case SpriteKind::Rabbit: rabbit(c); break;
    case SpriteKind::PixelCritter: pixelCritter(c, variant, size); break;
    case SpriteKind::DragonBoat: dragonBoat(c); break;
    case SpriteKind::Moon: moon(c, variant); break;
    case SpriteKind::Planet: planet(c, variant); break;
    case SpriteKind::BronzeDrum: bronzeDrum(c); break;
    case SpriteKind::AncientCloud: ancientCloud(c); break;
    case SpriteKind::Halo: halo(c); break;
    case SpriteKind::GiftBox: giftBox(c, variant); break;
    case SpriteKind::SantaClaus: santa(c); break;
    case SpriteKind::ChristmasTree: christmasTree(c); break;
    case SpriteKind::CandyCane: candyCane(c); break;
    case SpriteKind::Bell: bell(c); break;
    case SpriteKind::Ornament: ornament(c, variant); break;
    case SpriteKind::Stocking: stocking(c); break;
    case SpriteKind::Rose: rose(c); break;
    case SpriteKind::BirthdayCake: birthdayCake(c); break;
    case SpriteKind::PartyHat: partyHat(c); break;
    case SpriteKind::BalloonSprite: balloon(c, variant); break;
    default: break;
    }
    dc->SetTransform(M3::Identity());
    return true;
}

}  // namespace mc::effects
