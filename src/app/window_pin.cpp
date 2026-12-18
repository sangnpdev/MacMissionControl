#include "app/window_pin.h"

#include <dwmapi.h>

#include <algorithm>
#include <cmath>
#include <cwchar>

#include "diagnostics/log.h"

namespace mc {

namespace {

constexpr wchar_t kPinBorderClass[] = L"VeloraPinBorder";
WindowPin* g_pin = nullptr;

}  // namespace

bool WindowPin::canPin(HWND w) {
    if (!w || !IsWindow(w) || !IsWindowVisible(w) || IsIconic(w)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId()) return false;
    if (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return false;
    wchar_t cls[64] = {};
    GetClassNameW(w, cls, int(std::size(cls)));
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
        wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0)
        return false;
    return true;
}

void CALLBACK WindowPin::winEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObj, LONG idChild, DWORD, DWORD) {
    if (!g_pin || idObj != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    auto it = g_pin->pinned_.find(hwnd);
    if (it == g_pin->pinned_.end()) return;
    if (event == EVENT_OBJECT_DESTROY) {
        g_pin->removeEntry(hwnd);
    } else {
        g_pin->updateBorder(it->second);
    }
}

LRESULT CALLBACK WindowPin::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(h, msg, wp, lp);
}

bool WindowPin::isPinned(HWND w) const {
    return pinned_.find(w) != pinned_.end();
}

bool WindowPin::toggle(HINSTANCE inst, HWND w) {
    if (!canPin(w)) return false;
    inst_ = inst;

    const bool currentlyTopmost = (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
    if (currentlyTopmost || isPinned(w)) {
        SetWindowPos(w, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        removeEntry(w);
        log::write("pin: unpinned %p", static_cast<void*>(w));
        return false;
    }

    if (!SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)) return false;

    if (!d2d_) {
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr,
                          reinterpret_cast<void**>(d2d_.GetAddressOf()));
    }
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = &WindowPin::wndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kPinBorderClass;
    RegisterClassExW(&wc);

    Entry e;
    e.target = w;
    GetWindowThreadProcessId(w, &e.pid);
    e.border = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        kPinBorderClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    g_pin = this;
    if (e.pid != 0) {
        e.hook = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_UNCLOAKED, nullptr,
                                 &WindowPin::winEventProc, e.pid, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }
    auto [it, _] = pinned_.emplace(w, e);
    updateBorder(it->second);
    log::write("pin: pinned %p", static_cast<void*>(w));
    return true;
}

void WindowPin::paintBorder(Entry& e, int w, int h, double dpiScale) {
    if (!e.border || !d2d_ || w <= 2 || h <= 2) return;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC dc = CreateCompatibleDC(nullptr);
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dc || !bmp) {
        if (dc) DeleteDC(dc);
        if (bmp) DeleteObject(bmp);
        return;
    }
    HGDIOBJ old = SelectObject(dc, bmp);

    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> rt;
    const auto props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (SUCCEEDED(d2d_->CreateDCRenderTarget(&props, &rt))) {
        RECT rc{0, 0, w, h};
        if (SUCCEEDED(rt->BindDC(dc, &rc))) {
            rt->BeginDraw();
            rt->Clear(D2D1::ColorF(0, 0, 0, 0));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(rt->CreateSolidColorBrush(D2D1::ColorF(96 / 255.f, 165 / 255.f, 250 / 255.f, 0.92f), &br))) {
                const float stroke = float(std::max(2.0, std::round(2.5 * dpiScale)));
                const float half = stroke * 0.5f;
                const float rad = float(std::round(8.0 * dpiScale));
                const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
                    D2D1::RectF(half, half, float(w) - half, float(h) - half), rad, rad);
                rt->DrawRoundedRectangle(rr, br.Get(), stroke);
            }
            rt->EndDraw();
        }
    }

    POINT src{0, 0};
    SIZE sz{w, h};
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(e.border, nullptr, nullptr, &sz, dc, &src, 0, &bf, ULW_ALPHA);

    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
}

void WindowPin::updateBorder(Entry& e) {
    if (!e.border) return;
    if (!IsWindow(e.target)) {
        removeEntry(e.target);
        return;
    }
    BOOL cloaked = FALSE;
    DwmGetWindowAttribute(e.target, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
    if (suppressed_ || !IsWindowVisible(e.target) || IsIconic(e.target) || cloaked) {
        ShowWindow(e.border, SW_HIDE);
        return;
    }
    RECT ef{};
    if (FAILED(DwmGetWindowAttribute(e.target, DWMWA_EXTENDED_FRAME_BOUNDS, &ef, sizeof ef))) {
        if (!GetWindowRect(e.target, &ef)) return;
    }
    const double s = double(GetDpiForWindow(e.target)) / 96.0;
    const int pad = int(std::round(2.0 * s));
    const int x = ef.left - pad;
    const int y = ef.top - pad;
    const int w = (ef.right - ef.left) + pad * 2;
    const int h = (ef.bottom - ef.top) + pad * 2;
    if (w <= 4 || h <= 4) {
        ShowWindow(e.border, SW_HIDE);
        return;
    }
    if (w != e.lastW || h != e.lastH) {
        e.lastW = w;
        e.lastH = h;
        paintBorder(e, w, h, s);
    }
    SetWindowPos(e.border, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void WindowPin::setSuppressed(bool suppressed) {
    suppressed_ = suppressed;
    for (auto& [_, e] : pinned_) updateBorder(e);
}

void WindowPin::removeEntry(HWND target) {
    auto it = pinned_.find(target);
    if (it == pinned_.end()) return;
    if (it->second.hook) UnhookWinEvent(it->second.hook);
    if (it->second.border) DestroyWindow(it->second.border);
    pinned_.erase(it);
    if (pinned_.empty()) {
        d2d_.Reset();  // release D2D factory completely when nothing is pinned
        if (g_pin == this) g_pin = nullptr;
    }
}

void WindowPin::clearAll() {
    for (auto& [_, e] : pinned_) {
        if (e.hook) UnhookWinEvent(e.hook);
        if (e.border) DestroyWindow(e.border);
    }
    pinned_.clear();
    d2d_.Reset();
    if (g_pin == this) g_pin = nullptr;
}

}  // namespace mc
