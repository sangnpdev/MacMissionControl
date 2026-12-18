#include "app/tray_flyout.h"

#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>

#include "core/windows_build.h"

namespace mc {

namespace {

constexpr wchar_t kFlyoutClass[] = L"VeloraTrayFlyout";
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
constexpr DWORD DWMWA_WINDOW_CORNER_PREFERENCE = 33;
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
constexpr DWORD DWMWA_SYSTEMBACKDROP_TYPE = 38;
#endif
constexpr DWORD kBackdropTransient = 3;  // DWMSBT_TRANSIENTWINDOW (Acrylic)
constexpr DWORD kCornerRound = 2;

enum FlyoutId { ID_OPEN_MC = 1, ID_TOGGLE_TRAFFIC, ID_TOGGLE_EFFECTS, ID_TOGGLE_DIMMER, ID_OPEN_CC, ID_QUIT, ID_CELEBRATE };

D2D1_COLOR_F toCol(const ui::ColorRGBA& c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }
D2D1_RECT_F toRc(const Rect& r) { return D2D1::RectF(float(r.x), float(r.y), float(r.right()), float(r.bottom())); }
D2D1_ROUNDED_RECT rr(const Rect& r, double rad) { return D2D1::RoundedRect(toRc(r), float(rad), float(rad)); }

bool readDarkTheme() {
    DWORD val = 0, sz = sizeof val;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &val, &sz) == ERROR_SUCCESS)
        return val == 0;
    return true;
}

}  // namespace

void TrayFlyout::showAt(HINSTANCE inst, int anchorX, int anchorY, TrayFlyoutHost host) {
    if (hwnd_) close();
    inst_ = inst;
    host_ = std::move(host);
    hover_ = -1;

    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = &TrayFlyout::wndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kFlyoutClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    const HMONITOR mon = MonitorFromPoint({anchorX, anchorY}, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(mon, &mi);
    dpi_ = int(GetDpiForSystem());
    width_ = MulDiv(292, dpi_, 96);
    height_ = MulDiv(330, dpi_, 96);
    const int margin = MulDiv(10, dpi_, 96);

    int x = anchorX - width_ / 2;
    int y = anchorY - height_ - margin;
    if (y < mi.rcWork.top + margin) y = anchorY + margin;
    x = std::clamp(x, int(mi.rcWork.left) + margin, std::max(int(mi.rcWork.left) + margin, int(mi.rcWork.right) - width_ - margin));
    y = std::clamp(y, int(mi.rcWork.top) + margin, std::max(int(mi.rcWork.top) + margin, int(mi.rcWork.bottom) - height_ - margin));

    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kFlyoutClass, L"", WS_POPUP,
                            x, y, width_, height_, nullptr, nullptr, inst, this);
    if (!hwnd_) return;
    ShowWindow(hwnd_, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd_);
}

void TrayFlyout::close() {
    if (hwnd_) DestroyWindow(hwnd_);
}

LRESULT CALLBACK TrayFlyout::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    TrayFlyout* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<TrayFlyout*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = h;
    } else {
        self = reinterpret_cast<TrayFlyout*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    }
    return self ? self->onMessage(msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

void TrayFlyout::initTheme() {
    const bool dark = readDarkTheme();
    const BOOL d = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE, &d, sizeof d);
    const DWORD c = kCornerRound;
    DwmSetWindowAttribute(hwnd_, DWMWA_WINDOW_CORNER_PREFERENCE, &c, sizeof c);
    bool mica = false;
    if (windowsBuild() >= 22621) {
        const DWORD b = kBackdropTransient;
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd_, DWMWA_SYSTEMBACKDROP_TYPE, &b, sizeof b))) {
            const MARGINS m{-1, -1, -1, -1};
            if (SUCCEEDED(DwmExtendFrameIntoClientArea(hwnd_, &m))) mica = true;
        }
    }
    theme_ = ui::makeThemePalette(dark, mica);
}

bool TrayFlyout::ensureD2D() {
    if (!hwnd_ || width_ <= 0 || height_ <= 0) return false;
    if (!d2dFactory_)
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr,
                                     reinterpret_cast<void**>(d2dFactory_.GetAddressOf())))) return false;
    if (!dwrite_)
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown**>(dwrite_.GetAddressOf())))) return false;
    if (!rt_) {
        const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
        const auto hprops = D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(UINT32(width_), UINT32(height_)), D2D1_PRESENT_OPTIONS_IMMEDIATELY);
        if (FAILED(d2dFactory_->CreateHwndRenderTarget(props, hprops, &rt_))) return false;
        rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt_->CreateSolidColorBrush(D2D1::ColorF(1.f, 1.f, 1.f, 1.f), &brush_);
    }
    if (!fmtHead_) {
        const float s = float(dpi_) / 96.f;
        auto mk = [&](float dip, DWRITE_FONT_WEIGHT w, DWRITE_TEXT_ALIGNMENT a = DWRITE_TEXT_ALIGNMENT_LEADING) {
            Microsoft::WRL::ComPtr<IDWriteTextFormat> f;
            dwrite_->CreateTextFormat(L"Segoe UI Variable Text", nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, dip * s, L"en-us", &f);
            if (!f) dwrite_->CreateTextFormat(L"Segoe UI", nullptr, w, DWRITE_FONT_STYLE_NORMAL,
                                              DWRITE_FONT_STRETCH_NORMAL, dip * s, L"en-us", &f);
            if (f) {
                f->SetTextAlignment(a);
                f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            }
            return f;
        };
        fmtHead_ = mk(14.f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        fmtBody_ = mk(13.f, DWRITE_FONT_WEIGHT_REGULAR);
        fmtBtn_ = mk(12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    return rt_ && brush_ && fmtBody_;
}

void TrayFlyout::discardD2D() {
    brush_.Reset();
    fmtHead_.Reset();
    fmtBody_.Reset();
    fmtBtn_.Reset();
    rt_.Reset();
    dwrite_.Reset();
    d2dFactory_.Reset();
}

void TrayFlyout::rebuildItems() {
    items_.clear();
    const double s = double(dpi_) / 96.0;
    auto px = [&](double d) { return std::round(d * s); };
    const bool vi = host_.vietnamese;
    const double pad = px(14.0);
    const double cw = std::max(0.0, double(width_) - pad * 2);
    double y = px(42.0);

    items_.push_back({ID_OPEN_MC, {pad, y, cw, px(36.0)}, vi ? L"Mở Mission Control" : L"Open Mission Control", false, false, true, false});
    y += px(44.0);

    const bool tlOn = host_.trafficOn ? host_.trafficOn() : false;
    const bool fxOn = host_.effectsOn ? host_.effectsOn() : false;
    const bool dmOn = host_.dimmerOn ? host_.dimmerOn() : false;
    items_.push_back({ID_TOGGLE_TRAFFIC, {pad, y, cw, px(38.0)}, vi ? L"Nút đèn giao thông" : L"Traffic Lights", true, tlOn, false, false});
    y += px(40.0);
    items_.push_back({ID_TOGGLE_EFFECTS, {pad, y, cw, px(38.0)}, L"Velora Effects", true, fxOn, false, false});
    y += px(40.0);
    items_.push_back({ID_TOGGLE_DIMMER, {pad, y, cw, px(38.0)}, vi ? L"Làm dịu cửa sổ nền" : L"Focus Dimmer", true, dmOn, false, false});
    y += px(46.0);
    items_.push_back({ID_CELEBRATE, {pad, y, cw, px(34.0)}, vi ? L"\U0001F389  Ăn mừng!" : L"\U0001F389  Celebrate!", false, false, false, false});
    y += px(42.0);

    const double qW = px(74.0);
    items_.push_back({ID_OPEN_CC, {pad, y, cw - qW - px(8.0), px(34.0)}, vi ? L"Bảng điều khiển..." : L"Control Center...", false, false, false, false});
    items_.push_back({ID_QUIT, {pad + cw - qW, y, qW, px(34.0)}, vi ? L"Thoát" : L"Quit", false, false, false, true});
}

void TrayFlyout::render() {
    if (!ensureD2D()) return;
    const double s = double(dpi_) / 96.0;
    auto px = [&](double d) { return std::round(d * s); };

    rt_->BeginDraw();
    rt_->Clear(toCol(theme_.windowBg));

    // Subtle border around popup
    brush_->SetColor(toCol(theme_.border));
    rt_->DrawRoundedRectangle(rr({0.5, 0.5, double(width_) - 1.0, double(height_) - 1.0}, px(8.0)), brush_.Get(), 1.f);

    // Header
    brush_->SetColor(toCol(theme_.textPrimary));
    rt_->DrawTextW(L"VeloraLumina", 12, fmtHead_.Get(), toRc({px(14.0), px(10.0), double(width_) - px(28.0), px(24.0)}), brush_.Get());

    for (int i = 0; i < int(items_.size()); ++i) {
        const auto& it = items_[std::size_t(i)];
        const bool hot = (i == hover_);
        if (it.isToggle) {
            if (hot) {
                brush_->SetColor(toCol(theme_.cardHover));
                rt_->FillRoundedRectangle(rr(it.rect, px(7.0)), brush_.Get());
            }
            brush_->SetColor(toCol(theme_.textPrimary));
            rt_->DrawTextW(it.label.c_str(), UINT32(it.label.size()), fmtBody_.Get(),
                           toRc({it.rect.x + px(8.0), it.rect.y, it.rect.w - px(58.0), it.rect.h}), brush_.Get());
            const double swW = px(38.0), swH = px(20.0);
            const Rect sw{it.rect.right() - swW - px(6.0), it.rect.y + std::round((it.rect.h - swH) * 0.5), swW, swH};
            brush_->SetColor(toCol(it.checked ? theme_.accent : theme_.switchTrackOff));
            rt_->FillRoundedRectangle(rr(sw, swH * 0.5), brush_.Get());
            const double r = swH * 0.36;
            const double cx = it.checked ? (sw.right() - swH * 0.5) : (sw.x + swH * 0.5);
            brush_->SetColor(toCol(theme_.switchKnob));
            rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(float(cx), float(sw.y + swH * 0.5)), float(r), float(r)), brush_.Get());
        } else {
            ui::ColorRGBA bg = it.primary ? (hot ? theme_.accentHover : theme_.accent)
                                          : (hot ? theme_.cardHover : theme_.keycapBg);
            brush_->SetColor(toCol(bg));
            rt_->FillRoundedRectangle(rr(it.rect, px(7.0)), brush_.Get());
            if (!it.primary) {
                brush_->SetColor(toCol(theme_.border));
                rt_->DrawRoundedRectangle(rr(it.rect, px(7.0)), brush_.Get(), 1.f);
            }
            brush_->SetColor(toCol(it.primary ? theme_.accentText : theme_.textPrimary));
            rt_->DrawTextW(it.label.c_str(), UINT32(it.label.size()), fmtBtn_.Get(), toRc(it.rect), brush_.Get());
        }
    }

    if (rt_->EndDraw() == D2DERR_RECREATE_TARGET) {
        rt_.Reset();
        brush_.Reset();
    }
}

LRESULT TrayFlyout::onMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        dpi_ = int(GetDpiForWindow(hwnd_));
        initTheme();
        rebuildItems();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd_, &ps);
        render();
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!tracking_) {
            TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, hwnd_, 0};
            TrackMouseEvent(&tme);
            tracking_ = true;
        }
        const double x = double(GET_X_LPARAM(lp)), y = double(GET_Y_LPARAM(lp));
        int next = -1;
        for (int i = 0; i < int(items_.size()); ++i)
            if (items_[std::size_t(i)].rect.contains(x, y)) { next = i; break; }
        if (next != hover_) { hover_ = next; InvalidateRect(hwnd_, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE:
        tracking_ = false;
        if (hover_ != -1) { hover_ = -1; InvalidateRect(hwnd_, nullptr, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: {
        const double x = double(GET_X_LPARAM(lp)), y = double(GET_Y_LPARAM(lp));
        for (const auto& it : items_) {
            if (!it.rect.contains(x, y)) continue;
            if (it.id == ID_OPEN_MC) { auto fn = host_.openOverview; close(); if (fn) fn(); }
            else if (it.id == ID_OPEN_CC) { auto fn = host_.openControlCenter; close(); if (fn) fn(); }
            else if (it.id == ID_QUIT) { auto fn = host_.quitApp; close(); if (fn) fn(); }
            else if (it.id == ID_CELEBRATE) { auto fn = host_.celebrate; close(); if (fn) fn(); }
            else if (it.id == ID_TOGGLE_TRAFFIC) {
                if (host_.setTraffic) host_.setTraffic(!it.checked);
                rebuildItems();
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (it.id == ID_TOGGLE_EFFECTS) {
                if (host_.setEffects) host_.setEffects(!it.checked);
                rebuildItems();
                InvalidateRect(hwnd_, nullptr, FALSE);
            } else if (it.id == ID_TOGGLE_DIMMER) {
                if (host_.setDimmer) host_.setDimmer(!it.checked);
                rebuildItems();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) { close(); return 0; }
        return 0;
    case WM_NCDESTROY:
        discardD2D();
        items_.clear();
        hwnd_ = nullptr;
        tracking_ = false;
        hover_ = -1;
        if (host_.onClosed) host_.onClosed();
        return 0;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace mc
