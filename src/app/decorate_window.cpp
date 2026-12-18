#include "app/decorate_window.h"

#include <commdlg.h>
#include <d2d1_1helper.h>
#include <shellscalingapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>

#include "diagnostics/log.h"
#include "effects/effects_renderer.h"
#include "effects/effects_themes.h"
#include "rendering/frame_pacer.h"

namespace mc {

using Microsoft::WRL::ComPtr;
using effects::DecorItem;

namespace {

constexpr wchar_t kDecorClass[] = L"VeloraDecorate";
constexpr double kPi = 3.14159265358979323846;
constexpr std::size_t kMaxDockStickers = 14;
// Springs: a sticker pops in with a small overshoot, turns and sizes smoothly, lifts while held.
const anim::SpringParams kPop{420.0, 0.62, 1.0, 0.0};
const anim::SpringParams kTurn{380.0, 0.80, 1.0, 0.0};
const anim::SpringParams kLift{520.0, 0.70, 1.0, 0.0};
const anim::SpringParams kDock{620.0, 0.90, 1.0, 0.0};
const anim::SpringParams kFade{260.0, 1.0, 1.0, 0.0};

std::string utf8(const wchar_t* w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(std::size_t(std::max(1, n)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    s.resize(std::size_t(std::max(0, n - 1)));
    return s;
}

std::wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring w(std::size_t(std::max(0, n)), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}

D2D1_COLOR_F rgba(std::uint32_t hex, float a) {
    return D2D1::ColorF(float((hex >> 16) & 0xFF) / 255.f, float((hex >> 8) & 0xFF) / 255.f, float(hex & 0xFF) / 255.f,
                        std::clamp(a, 0.f, 1.f));
}

// Shortest turn from `from` to `to` in degrees, so a display angle never spins the long way round.
double shortestDelta(double from, double to) { return effects::normalizeAngleDeg(to - from); }

struct MonitorList {
    std::vector<HMONITOR> list;
};
BOOL CALLBACK collectMonitor(HMONITOR m, HDC, LPRECT, LPARAM p) {
    reinterpret_cast<MonitorList*>(p)->list.push_back(m);
    return TRUE;
}

}  // namespace

double DecorateWindow::now() const {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return double(c.QuadPart) / double(freq_.QuadPart ? freq_.QuadPart : 1);
}

bool DecorateWindow::reducedMotion() const {
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return !on;
}

void DecorateWindow::show(HINSTANCE inst, DecorateHost host, const std::string& themeId) {
    if (hwnd_) {
        SetForegroundWindow(hwnd_);
        return;
    }
    inst_ = inst;
    host_ = std::move(host);
    themeId_ = themeId;
    QueryPerformanceFrequency(&freq_);
    doc_ = host_.load ? host_.load() : effects::DecorDocument{};
    selected_ = 0;
    drag_ = Drag::None;
    closing_ = false;
    live_.clear();
    ghosts_.clear();
    POINT pt{};
    GetCursorPos(&pt);
    if (!openOnMonitor(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY))) {
        log::write("decorate: could not open the editor");
        close();
        return;
    }
    if (host_.setEditing) host_.setEditing(true);
}

bool DecorateWindow::createDevices() {
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels,
                                 ARRAYSIZE(levels), D3D11_SDK_VERSION, &d3d_, nullptr, nullptr)) ||
        FAILED(d3d_.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&dxgiFactory_))) ||
        FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr,
                                 reinterpret_cast<void**>(d2dFactory_.GetAddressOf()))) ||
        FAILED(d2dFactory_->CreateDevice(dxgi.Get(), &d2d_)) ||
        FAILED(d2d_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc_)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf()))) ||
        FAILED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&comp_))))
        return false;
    return assets_.init(d2d_.Get(), d2dFactory_.Get());
}

void DecorateWindow::releaseTarget() {
    if (dc_) dc_->SetTarget(nullptr);
    target_.Reset();
    visual_.Reset();
    compTarget_.Reset();
    swap_.Reset();
}

bool DecorateWindow::openOnMonitor(HMONITOR mon) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(mon, &mi)) return false;
    UINT dx = 96, dy = 96;
    GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy);
    dpi_ = double(dx) / 96.0;
    monitorName_ = utf8(mi.szDevice);
    monitorPrimary_ = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    const RECT r = mi.rcMonitor;
    bounds_ = {0.0, 0.0, double(r.right - r.left), double(r.bottom - r.top)};

    if (!hwnd_) {
        WNDCLASSEXW wc{sizeof wc};
        if (!GetClassInfoExW(inst_, kDecorClass, &wc)) {
            wc = {sizeof wc};
            wc.lpfnWndProc = &DecorateWindow::wndProc;
            wc.hInstance = inst_;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = kDecorClass;
            RegisterClassExW(&wc);
        }
        hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP, kDecorClass, L"Velora Decorate",
                                WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst_, this);
        if (!hwnd_) return false;
    } else {
        releaseTarget();
        SetWindowPos(hwnd_, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE);
    }
    if (!d3d_ && !createDevices()) return false;

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = UINT(bounds_.w);
    desc.Height = UINT(bounds_.h);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    ComPtr<IDXGISurface> surface;
    const auto bp = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dxgiFactory_->CreateSwapChainForComposition(d3d_.Get(), &desc, nullptr, &swap_)) ||
        FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&surface))) || FAILED(dc_->CreateBitmapFromDxgiSurface(surface.Get(), &bp, &target_)) ||
        FAILED(comp_->CreateTargetForHwnd(hwnd_, TRUE, &compTarget_)) || FAILED(comp_->CreateVisual(&visual_)) ||
        FAILED(visual_->SetContent(swap_.Get())) || FAILED(compTarget_->SetRoot(visual_.Get())) || FAILED(comp_->Commit()))
        return false;

    auto mkFmt = [&](float size, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& out) {
        out.Reset();
        if (SUCCEEDED(dwrite_->CreateTextFormat(L"Segoe UI Variable Text", nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                                DWRITE_FONT_STRETCH_NORMAL, size, L"", &out))) {
            out->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    };
    mkFmt(float(px(13.0)), DWRITE_FONT_WEIGHT_MEDIUM, fmtHint_);
    mkFmt(float(px(26.0)), DWRITE_FONT_WEIGHT_SEMI_BOLD, fmtLabel_);

    const double t = now();
    const bool rm = reducedMotion();
    live_.clear();
    ghosts_.clear();
    std::size_t i = 0;
    const auto here = itemsHere();
    for (DecorItem* it : here) {
        Live& L = live(*it);
        if (!rm) {
            L.appear.jump(0.0);
            L.appear.springTo(1.0, t, kPop, 0.002, anim::staggerDelay(i++, here.size(), 0.05, 0.45));
        }
    }
    shown_.jump(rm ? 1.0 : 0.0);
    if (!rm) shown_.springTo(1.0, t, kFade, 0.002);
    layoutDock();
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    requestFrame();
    return true;
}

void DecorateWindow::close() {
    if (!hwnd_ && !d3d_) return;
    if (host_.setEditing) host_.setEditing(false);
    releaseTarget();
    assets_.reset();
    fmtHint_.Reset();
    fmtLabel_.Reset();
    comp_.Reset();
    dwrite_.Reset();
    dc_.Reset();
    d2d_.Reset();
    d2dFactory_.Reset();
    dxgiFactory_.Reset();
    d3d_.Reset();
    live_.clear();
    ghosts_.clear();
    dock_.clear();
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;
        DestroyWindow(h);
    }
    auto done = std::move(host_.onClosed);
    host_ = {};
    if (done) done();
}

std::vector<DecorItem*> DecorateWindow::itemsHere() {
    std::vector<DecorItem*> out;
    effects::DecorScene* s = effects::decorSceneFor(doc_, themeId_);
    if (!s) return out;
    for (auto& it : s->items)
        if (it.monitor == monitorName_ || (it.monitor.empty() && monitorPrimary_)) out.push_back(&it);
    return out;
}

DecorItem* DecorateWindow::itemById(std::uint32_t id) {
    if (!id) return nullptr;
    effects::DecorScene* s = effects::decorSceneFor(doc_, themeId_);
    if (!s) return nullptr;
    for (auto& it : s->items)
        if (it.id == id) return &it;
    return nullptr;
}

DecorateWindow::Live& DecorateWindow::live(const DecorItem& it) {
    auto [pos, added] = live_.try_emplace(it.id);
    if (added) {
        pos->second.appear.jump(1.0);
        pos->second.angle.jump(it.angleDeg);
        pos->second.size.jump(it.sizeDip);
        pos->second.lift.jump(1.0);
    }
    return pos->second;
}

void DecorateWindow::layoutDock() {
    dock_.clear();
    if (const auto* t = effects::themeById(themeId_)) {
        for (auto k : t->stickers) {
            const int vars = std::max(1, effects::spriteVariantCount(k));
            for (int v = 0; v < vars && dock_.size() < kMaxDockStickers; ++v) {
                DockSlot s;
                s.sprite = k;
                s.variant = std::uint8_t(v);
                dock_.push_back(std::move(s));
            }
        }
    }
    auto action = [&](int a) {
        DockSlot s;
        s.action = a;
        dock_.push_back(std::move(s));
    };
    action(1);  // import a picture
    MonitorList ml;
    EnumDisplayMonitors(nullptr, nullptr, collectMonitor, LPARAM(&ml));
    if (ml.list.size() > 1) action(2);
    action(3);  // done
    const double icon = px(48.0), gap = px(10.0), pad = px(14.0);
    const double w = double(dock_.size()) * icon + double(dock_.size() - 1) * gap + pad * 2.0;
    dockRect_ = {bounds_.w * 0.5 - w * 0.5, bounds_.h - px(28.0) - (icon + pad * 2.0), w, icon + pad * 2.0};
    for (std::size_t i = 0; i < dock_.size(); ++i) dock_[i].cx = dockRect_.x + pad + icon * 0.5 + double(i) * (icon + gap);
}

int DecorateWindow::dockHit(double x, double y) const {
    if (y < dockRect_.y - px(24.0) || y > dockRect_.bottom()) return -1;
    const double half = px(48.0) * 0.5 + px(5.0);
    for (int i = 0; i < int(dock_.size()); ++i)
        if (std::abs(x - dock_[std::size_t(i)].cx) <= half) return i;
    return -1;
}

bool DecorateWindow::handleHit(const DecorItem& it, double x, double y, Drag& which) const {
    const auto p = effects::placeDecorItem(it, bounds_, dpi_);
    const double a = it.angleDeg * kPi / 180.0;
    const double half = p.size * 0.5;
    // Turn handle: a dot above the top edge; size handle: the lower right corner (both turned with the sticker).
    const double rx = p.cx + std::sin(a) * (half + px(26.0)), ry = p.cy - std::cos(a) * (half + px(26.0));
    if (std::hypot(x - rx, y - ry) <= px(13.0)) { which = Drag::Rotate; return true; }
    const double cx = p.cx + (half * std::cos(a) - half * std::sin(a)), cy = p.cy + (half * std::sin(a) + half * std::cos(a));
    if (std::hypot(x - cx, y - cy) <= px(12.0)) { which = Drag::Resize; return true; }
    return false;
}

void DecorateWindow::requestFrame() {
    if (!hwnd_ || framePending_) return;
    framePending_ = true;
    frame_pacer::request(hwnd_);
}

void DecorateWindow::commit() {
    if (host_.save && !host_.save(doc_)) {
        toast_ = host_.vietnamese ? "Không lưu được decor.json" : "Could not save decor.json";
        toastUntil_ = now() + 2.5;
    }
}

void DecorateWindow::addSticker(effects::SpriteKind sprite, std::uint8_t variant, const std::string& texture) {
    effects::DecorScene* s = effects::decorSceneFor(doc_, themeId_);
    if (!s || s->items.size() >= effects::kMaxDecorItemsPerTheme) {
        toast_ = host_.vietnamese ? "Mỗi chủ đề tối đa 64 hình" : "At most 64 stickers per theme";
        toastUntil_ = now() + 2.5;
        requestFrame();
        return;
    }
    DecorItem it;
    it.id = effects::nextDecorItemId(*s);
    it.sprite = sprite;
    it.variant = variant;
    it.customAsset = texture;
    it.monitor = monitorName_;
    const double k = double(itemsHere().size() % 8);
    it.fx = 0.5 + (k - 3.5) * 0.035;
    it.fy = 0.42 + std::fmod(k * 0.37, 1.0) * 0.06;
    it.sizeDip = 120.0;
    effects::clampDecorItem(it);
    s->items.push_back(it);
    selected_ = it.id;
    Live& L = live(it);
    if (!reducedMotion()) {
        L.appear.jump(0.0);
        L.appear.springTo(1.0, now(), kPop, 0.002);
    }
    commit();
    requestFrame();
}

void DecorateWindow::removeSelected() {
    effects::DecorScene* s = effects::decorSceneFor(doc_, themeId_);
    if (!s || !selected_) return;
    auto pos = std::find_if(s->items.begin(), s->items.end(), [&](const DecorItem& i) { return i.id == selected_; });
    if (pos == s->items.end()) return;
    // It shrinks away as a ghost; the model forgets it now.
    Live L = live(*pos);
    if (!reducedMotion()) {
        L.appear.springTo(0.0, now(), {520.0, 0.95, 1.0, 0.0}, 0.002);
        ghosts_.push_back({*pos, L});
    }
    live_.erase(pos->id);
    s->items.erase(pos);
    selected_ = 0;
    commit();
    requestFrame();
}

void DecorateWindow::turnSelected(double deg) {
    DecorItem* it = itemById(selected_);
    if (!it) return;
    Live& L = live(*it);
    const double t = now();
    const double target = L.angle.target() + deg;
    it->angleDeg = effects::normalizeAngleDeg(target);
    if (reducedMotion()) L.angle.jump(target);
    else L.angle.springTo(target, t, kTurn, 0.01);
    commit();
    requestFrame();
}

void DecorateWindow::scaleSelected(double k) {
    DecorItem* it = itemById(selected_);
    if (!it) return;
    Live& L = live(*it);
    it->sizeDip = std::clamp(it->sizeDip * k, effects::kDecorMinSizeDip, effects::kDecorMaxSizeDip);
    if (reducedMotion()) L.size.jump(it->sizeDip);
    else L.size.springTo(it->sizeDip, now(), kTurn, 0.05);
    commit();
    requestFrame();
}

void DecorateWindow::finish() {
    if (closing_) return;
    closing_ = true;
    drag_ = Drag::None;
    commit();
    const effects::DecorScene* s = effects::findDecorScene(doc_, themeId_);
    if (s && !s->items.empty() && host_.useTheme) host_.useTheme(themeId_);
    if (reducedMotion()) {
        close();
        return;
    }
    selected_ = 0;
    shown_.springTo(0.0, now(), kFade, 0.004);
    requestFrame();
}

void DecorateWindow::render() {
    if (!dc_ || !target_ || !swap_) return;
    const double t = now();
    bool moving = false;
    auto val = [&](const anim::AnimatedValue& v) {
        if (!v.settled(t)) moving = true;
        return v.value(t);
    };
    const float sh = float(std::clamp(val(shown_), 0.0, 1.0));
    if (closing_ && shown_.settled(t)) {
        close();
        return;
    }

    dc_->SetTarget(target_.Get());
    dc_->BeginDraw();
    dc_->SetTransform(D2D1::Matrix3x2F::Identity());
    dc_->Clear(D2D1::ColorF(0, 0, 0, 0));
    ComPtr<ID2D1SolidColorBrush> br;
    dc_->CreateSolidColorBrush(rgba(0x000000, 0.f), &br);
    if (!br) {
        dc_->EndDraw();
        return;
    }
    const float W = float(bounds_.w), H = float(bounds_.h);
    br->SetColor(rgba(0x0B0B12, 0.30f * sh));
    dc_->FillRectangle(D2D1::RectF(0, 0, W, H), br.Get());

    // Stickers: a soft shadow under a lifted one, then the picture.
    {
        effects::SpriteRun sprites(dc_.Get(), assets_);
        auto drawItem = [&](const DecorItem& it, Live& L) {
            const double a = val(L.appear);
            const double lift = val(L.lift);
            const double size = val(L.size) * dpi_ * std::max(0.0, a) * lift;
            if (size < 1.0) return;
            const auto p = effects::placeDecorItem(it, bounds_, dpi_);
            const float ang = float(val(L.angle) * kPi / 180.0);
            ID2D1Bitmap1* bmp = it.customAsset.empty() ? assets_.spriteFor(it.sprite, it.variant) : assets_.customSprite(it.customAsset);
            const float flip = it.flipX ? -1.f : 1.f;
            const double up = (lift - 1.0) / 0.06;  // 0 at rest, 1 when held
            sprites.draw(bmp, float(p.cx + px(2.0)), float(p.cy + px(4.0) + px(10.0) * up), float(size * 0.98), ang,
                         float((0.16 + 0.18 * up) * sh), flip, 1.f, 1.f, 0x000000);
            sprites.draw(bmp, float(p.cx), float(p.cy - px(6.0) * up), float(size), ang, sh, flip);
        };
        for (DecorItem* it : itemsHere()) drawItem(*it, live(*it));
        for (auto g = ghosts_.begin(); g != ghosts_.end();) {
            drawItem(g->first, g->second);
            if (g->second.appear.settled(t)) g = ghosts_.erase(g);
            else ++g;
        }
        sprites.flush();
    }

    // Selection: a hairline frame turned with the sticker, a turn handle above it and a size handle at its corner.
    if (DecorItem* it = itemById(selected_)) {
        Live& L = live(*it);
        const auto p = effects::placeDecorItem(*it, bounds_, dpi_);
        const double half = val(L.size) * dpi_ * 0.5 * std::max(0.0, val(L.appear));
        dc_->SetTransform(D2D1::Matrix3x2F::Rotation(float(val(L.angle))) * D2D1::Matrix3x2F::Translation(float(p.cx), float(p.cy)));
        const float h = float(half);
        br->SetColor(rgba(0xFFFFFF, 0.85f * sh));
        dc_->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(-h, -h, h, h), float(px(8.0)), float(px(8.0))), br.Get(), float(px(1.4)));
        dc_->DrawLine(D2D1::Point2F(0, -h), D2D1::Point2F(0, -h - float(px(18.0))), br.Get(), float(px(1.4)));
        br->SetColor(rgba(0x0A84FF, sh));
        dc_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(0, -h - float(px(26.0))), float(px(8.0)), float(px(8.0))), br.Get());
        dc_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(h - float(px(7.0)), h - float(px(7.0)), h + float(px(7.0)), h + float(px(7.0))),
                                                    float(px(3.0)), float(px(3.0))), br.Get());
        br->SetColor(rgba(0xFFFFFF, sh));
        dc_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(0, -h - float(px(26.0))), float(px(8.0)), float(px(8.0))), br.Get(), float(px(1.5)));
        dc_->SetTransform(D2D1::Matrix3x2F::Identity());
        if (drag_ == Drag::Rotate) {  // the angle while turning
            wchar_t buf[16];
            swprintf_s(buf, L"%.0f\x00B0", it->angleDeg);
            const D2D1_RECT_F r = D2D1::RectF(float(p.cx - px(36.0)), float(p.cy - px(16.0)), float(p.cx + px(36.0)), float(p.cy + px(16.0)));
            br->SetColor(rgba(0x1C1C22, 0.78f * sh));
            dc_->FillRoundedRectangle(D2D1::RoundedRect(r, float(px(16.0)), float(px(16.0))), br.Get());
            br->SetColor(rgba(0xFFFFFF, sh));
            dc_->DrawTextW(buf, UINT32(wcslen(buf)), fmtHint_.Get(), r, br.Get());
        }
    }

    // Hint pill at the top.
    {
        const wchar_t* hint = host_.vietnamese
            ? L"Kéo để di chuyển  •  Lăn chuột để xoay (Ctrl: từng 5°)  •  Shift+lăn để đổi cỡ  •  Chuột phải để xóa  •  F lật  •  Esc xong"
            : L"Drag to move  •  Scroll to turn (Ctrl: 5° steps)  •  Shift+scroll to size  •  Right-click to remove  •  F flips  •  Esc done";
        ComPtr<IDWriteTextLayout> lay;
        if (fmtHint_ && SUCCEEDED(dwrite_->CreateTextLayout(hint, UINT32(wcslen(hint)), fmtHint_.Get(), W, float(px(36.0)), &lay))) {
            DWRITE_TEXT_METRICS m{};
            lay->GetMetrics(&m);
            const float w = m.width + float(px(36.0)), top = float(px(22.0) - (1.0 - sh) * px(14.0));
            const D2D1_RECT_F r = D2D1::RectF(W * 0.5f - w * 0.5f, top, W * 0.5f + w * 0.5f, top + float(px(36.0)));
            br->SetColor(rgba(0x1C1C22, 0.74f * sh));
            dc_->FillRoundedRectangle(D2D1::RoundedRect(r, float(px(18.0)), float(px(18.0))), br.Get());
            br->SetColor(rgba(0xFFFFFF, 0.16f * sh));
            dc_->DrawRoundedRectangle(D2D1::RoundedRect(r, float(px(18.0)), float(px(18.0))), br.Get(), 1.f);
            br->SetColor(rgba(0xFFFFFF, 0.92f * sh));
            dc_->DrawTextLayout(D2D1::Point2F(0.f, top), lay.Get(), br.Get());
        }
        if (!toast_.empty() && t < toastUntil_) {
            const std::wstring msg = wide(toast_);
            const D2D1_RECT_F r = D2D1::RectF(W * 0.5f - float(px(180.0)), float(px(66.0)), W * 0.5f + float(px(180.0)), float(px(98.0)));
            br->SetColor(rgba(0x7F1D1D, 0.85f * sh));
            dc_->FillRoundedRectangle(D2D1::RoundedRect(r, float(px(16.0)), float(px(16.0))), br.Get());
            br->SetColor(rgba(0xFFFFFF, sh));
            dc_->DrawTextW(msg.c_str(), UINT32(msg.size()), fmtHint_.Get(), r, br.Get());
            moving = true;
        } else {
            toast_.clear();
        }
    }

    // The dock: a frosted shelf at the bottom; icons grow toward the pointer like the macOS Dock.
    {
        const float rise = float((1.0 - sh) * px(40.0));
        D2D1_RECT_F r = D2D1::RectF(float(dockRect_.x), float(dockRect_.y) + rise, float(dockRect_.right()), float(dockRect_.bottom()) + rise);
        br->SetColor(rgba(0x000000, 0.18f * sh));
        dc_->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left - 4, r.top + 4, r.right + 4, r.bottom + 10), float(px(26.0)), float(px(26.0))), br.Get());
        br->SetColor(rgba(0x1C1C22, 0.70f * sh));
        dc_->FillRoundedRectangle(D2D1::RoundedRect(r, float(px(22.0)), float(px(22.0))), br.Get());
        br->SetColor(rgba(0xFFFFFF, 0.18f * sh));
        dc_->DrawRoundedRectangle(D2D1::RoundedRect(r, float(px(22.0)), float(px(22.0))), br.Get(), 1.f);
        effects::SpriteRun sprites(dc_.Get(), assets_);
        const double icon = px(48.0);
        const double base = dockRect_.bottom() - px(14.0) + rise;
        for (int i = 0; i < int(dock_.size()); ++i) {
            auto& s = dock_[std::size_t(i)];
            const double k = val(s.scale);
            const double size = icon * k;
            const double cy = base - size * 0.5;
            if (s.action == 0) {
                sprites.draw(assets_.spriteFor(s.sprite, s.variant), float(s.cx), float(cy), float(size), 0.f, sh);
            } else {
                sprites.flush();
                const D2D1_RECT_F ir = D2D1::RectF(float(s.cx - size * 0.5), float(cy - size * 0.5), float(s.cx + size * 0.5), float(cy + size * 0.5));
                const std::uint32_t fill = s.action == 3 ? 0x0A84FF : 0x3A3A44;
                br->SetColor(rgba(fill, 0.95f * sh));
                dc_->FillRoundedRectangle(D2D1::RoundedRect(ir, float(size * 0.26), float(size * 0.26)), br.Get());
                const wchar_t* glyph = s.action == 1 ? L"+" : (s.action == 2 ? L"\x21C6" : L"\x2713");
                br->SetColor(rgba(0xFFFFFF, sh));
                D2D1_MATRIX_3X2_F prev;
                dc_->GetTransform(&prev);
                const float g = float(k);
                dc_->SetTransform(D2D1::Matrix3x2F::Scale(g, g, D2D1::Point2F(float(s.cx), float(cy))) * prev);
                dc_->DrawTextW(glyph, 1, fmtLabel_.Get(),
                               D2D1::RectF(float(s.cx - icon * 0.5), float(cy - icon * 0.5), float(s.cx + icon * 0.5), float(cy + icon * 0.5)), br.Get());
                dc_->SetTransform(prev);
            }
            if (i == hoverDock_ && sh > 0.5f) {  // label above the hovered icon
                sprites.flush();
                std::wstring label;
                if (s.action == 1) label = host_.vietnamese ? L"Thêm ảnh của bạn (PNG/JPG)" : L"Add your picture (PNG/JPG)";
                else if (s.action == 2) label = host_.vietnamese ? L"Sang màn hình kế" : L"Next monitor";
                else if (s.action == 3) label = host_.vietnamese ? L"Xong" : L"Done";
                else label = host_.vietnamese ? L"Thêm hình này" : L"Add this sticker";
                const D2D1_RECT_F lr = D2D1::RectF(float(s.cx - px(110.0)), float(cy - size * 0.5 - px(40.0)), float(s.cx + px(110.0)),
                                                   float(cy - size * 0.5 - px(12.0)));
                ComPtr<IDWriteTextLayout> lay;
                if (SUCCEEDED(dwrite_->CreateTextLayout(label.c_str(), UINT32(label.size()), fmtHint_.Get(), lr.right - lr.left, lr.bottom - lr.top, &lay))) {
                    DWRITE_TEXT_METRICS m{};
                    lay->GetMetrics(&m);
                    const float cxm = float(s.cx), w = m.width + float(px(24.0));
                    const D2D1_RECT_F pill = D2D1::RectF(cxm - w * 0.5f, lr.top, cxm + w * 0.5f, lr.bottom);
                    br->SetColor(rgba(0x1C1C22, 0.86f));
                    dc_->FillRoundedRectangle(D2D1::RoundedRect(pill, float(px(8.0)), float(px(8.0))), br.Get());
                    br->SetColor(rgba(0xFFFFFF, 0.95f));
                    dc_->DrawTextLayout(D2D1::Point2F(lr.left, lr.top), lay.Get(), br.Get());
                }
            }
        }
        sprites.flush();
    }

    const HRESULT hr = dc_->EndDraw();
    dc_->SetTarget(nullptr);
    if (hr == D2DERR_RECREATE_TARGET) {
        finish();
        return;
    }
    swap_->Present(1, 0);
    for (auto& [id, L] : live_)
        if (!L.appear.settled(t) || !L.angle.settled(t) || !L.size.settled(t) || !L.lift.settled(t)) moving = true;
    if (!ghosts_.empty()) moving = true;
    if (moving || closing_) requestFrame();
}

LRESULT CALLBACK DecorateWindow::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<DecorateWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (self && self->hwnd_ == h) return self->onMessage(msg, wp, lp);
    return DefWindowProcW(h, msg, wp, lp);
}

LRESULT DecorateWindow::onMessage(UINT msg, WPARAM wp, LPARAM lp) {
    const double t = now();
    switch (msg) {
    case frame_pacer::kMsgFrame:
        framePending_ = false;
        render();
        return 0;
    case WM_PAINT:
        ValidateRect(hwnd_, nullptr);
        render();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DPICHANGED:
        return 0;  // the window is placed by hand on its monitor
    case WM_DISPLAYCHANGE:
        finish();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !modal_) finish();  // never trap the screen behind an inactive editor
        return 0;
    case WM_SETCURSOR: {
        LPCWSTR cur = IDC_ARROW;
        Drag which = Drag::None;
        DecorItem* sel = itemById(selected_);
        if (drag_ == Drag::Move) cur = IDC_SIZEALL;
        else if (drag_ != Drag::None || (sel && handleHit(*sel, mouseX_, mouseY_, which))) cur = IDC_HAND;
        else if (dockHit(mouseX_, mouseY_) >= 0) cur = IDC_HAND;
        else {
            for (DecorItem* it : itemsHere())
                if (effects::decorItemHit(*it, bounds_, dpi_, mouseX_, mouseY_)) { cur = IDC_SIZEALL; break; }
        }
        SetCursor(LoadCursorW(nullptr, cur));
        return TRUE;
    }
    case WM_MOUSEMOVE: {
        mouseX_ = GET_X_LPARAM(lp);
        mouseY_ = GET_Y_LPARAM(lp);
        if (closing_) return 0;
        DecorItem* sel = itemById(selected_);
        if (sel && drag_ == Drag::Move) {
            effects::moveDecorItemTo(*sel, bounds_, mouseX_ - grabDx_, mouseY_ - grabDy_);
            requestFrame();
        } else if (sel && drag_ == Drag::Rotate) {
            const auto p = effects::placeDecorItem(*sel, bounds_, dpi_);
            double ang = std::atan2(mouseY_ - p.cy, mouseX_ - p.cx) * 180.0 / kPi + 90.0;
            if (GetKeyState(VK_SHIFT) < 0) ang = std::round(ang / 15.0) * 15.0;
            Live& L = live(*sel);
            const double display = L.angle.value(t);
            L.angle.jump(display + shortestDelta(display, ang));
            sel->angleDeg = effects::normalizeAngleDeg(ang);
            requestFrame();
        } else if (sel && drag_ == Drag::Resize) {
            const auto p = effects::placeDecorItem(*sel, bounds_, dpi_);
            sel->sizeDip = std::clamp(std::hypot(mouseX_ - p.cx, mouseY_ - p.cy) / 0.70710678 / dpi_, effects::kDecorMinSizeDip,
                                      effects::kDecorMaxSizeDip);
            live(*sel).size.jump(sel->sizeDip);
            requestFrame();
        }
        // Dock magnification: icons near the pointer grow, smoothly.
        const bool nearDock = mouseY_ >= dockRect_.y - px(60.0) && mouseY_ <= dockRect_.bottom() + px(10.0) &&
                              mouseX_ >= dockRect_.x - px(40.0) && mouseX_ <= dockRect_.right() + px(40.0) && drag_ == Drag::None;
        const int hov = nearDock ? dockHit(mouseX_, mouseY_) : -1;
        bool changed = hov != hoverDock_;
        hoverDock_ = hov;
        for (auto& s : dock_) {
            const double d = std::abs(mouseX_ - s.cx) / px(120.0);
            const double target = nearDock && !reducedMotion() ? 1.0 + 0.5 * std::pow(std::max(0.0, 1.0 - d), 2.0) : 1.0;
            if (std::abs(s.scale.target() - target) > 0.01) {
                s.scale.springTo(target, t, kDock, 0.002);
                changed = true;
            }
        }
        if (changed) requestFrame();
        TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&tme);
        return 0;
    }
    case WM_MOUSELEAVE:
        mouseX_ = mouseY_ = -1e9;
        hoverDock_ = -1;
        for (auto& s : dock_) s.scale.springTo(1.0, t, kDock, 0.002);
        requestFrame();
        return 0;
    case WM_LBUTTONDOWN: {
        if (closing_) return 0;
        SetCapture(hwnd_);
        const double x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (const int d = dockHit(x, y); d >= 0) {
            drag_ = Drag::None;
            pressedDock_ = d;
            return 0;
        }
        pressedDock_ = -1;
        if (DecorItem* sel = itemById(selected_)) {
            Drag which = Drag::None;
            if (handleHit(*sel, x, y, which)) {
                drag_ = which;
                requestFrame();
                return 0;
            }
        }
        effects::DecorScene* s = effects::decorSceneFor(doc_, themeId_);
        const auto here = itemsHere();
        DecorItem* hit = nullptr;
        for (auto it = here.rbegin(); it != here.rend(); ++it)
            if (effects::decorItemHit(**it, bounds_, dpi_, x, y)) { hit = *it; break; }
        if (hit && s) {
            // Bring it to the front, then hold it: it lifts a little off the screen.
            const std::uint32_t id = hit->id;
            auto pos = std::find_if(s->items.begin(), s->items.end(), [&](const DecorItem& i) { return i.id == id; });
            if (pos != s->items.end() && pos + 1 != s->items.end()) std::rotate(pos, pos + 1, s->items.end());
            DecorItem* it = itemById(id);
            selected_ = id;
            const auto p = effects::placeDecorItem(*it, bounds_, dpi_);
            grabDx_ = x - p.cx;
            grabDy_ = y - p.cy;
            drag_ = Drag::Move;
            Live& L = live(*it);
            if (reducedMotion()) L.lift.jump(1.0);
            else L.lift.springTo(1.06, t, kLift, 0.0005);
        } else {
            selected_ = 0;
            drag_ = Drag::None;
        }
        requestFrame();
        return 0;
    }
    case WM_LBUTTONUP: {
        ReleaseCapture();
        const double x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        if (pressedDock_ >= 0) {
            const int d = dockHit(x, y);
            const int pressed = pressedDock_;
            pressedDock_ = -1;
            if (d == pressed && d < int(dock_.size())) {
                const DockSlot s = dock_[std::size_t(d)];
                if (s.action == 0) {
                    addSticker(s.sprite, s.variant, {});
                } else if (s.action == 1) {
                    wchar_t file[MAX_PATH] = L"";
                    OPENFILENAMEW ofn{sizeof ofn};
                    ofn.hwndOwner = hwnd_;
                    ofn.lpstrFilter = L"PNG / JPG\0*.png;*.jpg;*.jpeg\0";
                    ofn.lpstrFile = file;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                    modal_ = true;
                    const BOOL ok = GetOpenFileNameW(&ofn);
                    modal_ = false;
                    SetForegroundWindow(hwnd_);
                    if (ok) {
                        const auto res = effects::EffectAssets::importCustomTexture(file);
                        if (res.ok) addSticker(effects::SpriteKind::GiftBox, 0, res.assetId);
                        else {
                            toast_ = res.error;
                            toastUntil_ = now() + 3.0;
                            requestFrame();
                        }
                    }
                } else if (s.action == 2) {
                    MonitorList ml;
                    EnumDisplayMonitors(nullptr, nullptr, collectMonitor, LPARAM(&ml));
                    const HMONITOR cur = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY);
                    auto pos = std::find(ml.list.begin(), ml.list.end(), cur);
                    if (!ml.list.empty()) {
                        const HMONITOR next = (pos == ml.list.end() || pos + 1 == ml.list.end()) ? ml.list.front() : *(pos + 1);
                        selected_ = 0;
                        if (!openOnMonitor(next)) finish();
                    }
                } else {
                    finish();
                }
            }
            return 0;
        }
        if (drag_ != Drag::None) {
            if (DecorItem* it = itemById(selected_)) {
                Live& L = live(*it);
                if (reducedMotion()) L.lift.jump(1.0);
                else L.lift.springTo(1.0, t, kLift, 0.0005);
            }
            drag_ = Drag::None;
            commit();
            requestFrame();
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        if (closing_) return 0;
        const double x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        const auto here = itemsHere();
        for (auto it = here.rbegin(); it != here.rend(); ++it)
            if (effects::decorItemHit(**it, bounds_, dpi_, x, y)) {
                selected_ = (*it)->id;
                removeSelected();
                break;
            }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (closing_) return 0;
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd_, &pt);
        const double notches = double(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA;
        for (DecorItem* it : itemsHere())  // the sticker under the pointer, else the selected one
            if (effects::decorItemHit(*it, bounds_, dpi_, pt.x, pt.y)) selected_ = it->id;
        if (!itemById(selected_)) return 0;
        const WORD keys = GET_KEYSTATE_WPARAM(wp);
        if (keys & MK_SHIFT) scaleSelected(std::pow(1.08, notches));
        else turnSelected(notches * ((keys & MK_CONTROL) ? 5.0 : 15.0));
        return 0;
    }
    case WM_MOUSEHWHEEL: {  // a tilt wheel or touchpad swipe turns it too
        if (closing_ || !itemById(selected_)) return 0;
        turnSelected(double(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA * 15.0);
        return 0;
    }
    case WM_KEYDOWN: {
        if (closing_) return 0;
        const bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
        switch (wp) {
        case VK_ESCAPE:
        case VK_RETURN: finish(); return 0;
        case VK_DELETE:
        case VK_BACK: removeSelected(); return 0;
        case 'R': turnSelected(shift ? -15.0 : 15.0); return 0;
        case VK_OEM_PLUS:
        case VK_ADD: scaleSelected(1.1); return 0;
        case VK_OEM_MINUS:
        case VK_SUBTRACT: scaleSelected(1.0 / 1.1); return 0;
        case 'F':
            if (DecorItem* it = itemById(selected_)) {
                it->flipX = !it->flipX;
                commit();
                requestFrame();
            }
            return 0;
        case 'D':
            if (ctrl)
                if (DecorItem* it = itemById(selected_)) {
                    const DecorItem copy = *it;
                    addSticker(copy.sprite, copy.variant, copy.customAsset);
                    if (DecorItem* n = itemById(selected_)) {
                        n->sizeDip = copy.sizeDip;
                        n->angleDeg = copy.angleDeg;
                        n->flipX = copy.flipX;
                        n->fx = std::min(1.0, copy.fx + 0.02);
                        n->fy = std::min(1.0, copy.fy + 0.02);
                        Live& L = live(*n);
                        L.size.jump(n->sizeDip);
                        L.angle.jump(n->angleDeg);
                        commit();
                    }
                }
            return 0;
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
            if (DecorItem* it = itemById(selected_)) {
                const double step = shift ? 10.0 : 1.0;
                auto p = effects::placeDecorItem(*it, bounds_, dpi_);
                if (wp == VK_LEFT) p.cx -= step;
                if (wp == VK_RIGHT) p.cx += step;
                if (wp == VK_UP) p.cy -= step;
                if (wp == VK_DOWN) p.cy += step;
                effects::moveDecorItemTo(*it, bounds_, p.cx, p.cy);
                commit();
                requestFrame();
            }
            return 0;
        default: break;
        }
        break;
    }
    case WM_CLOSE:
        finish();
        return 0;
    default: break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace mc
