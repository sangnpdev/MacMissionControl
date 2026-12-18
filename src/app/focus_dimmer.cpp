#include "app/focus_dimmer.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace mc {

namespace {

constexpr wchar_t kDimmerClass[] = L"VeloraFocusDimmer";
FocusDimmer* g_dimmer = nullptr;

}  // namespace

bool FocusDimmer::shouldSkipTarget(HWND fg) {
    if (!fg || !IsWindowVisible(fg) || IsIconic(fg)) return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return true;

    const LONG_PTR ex = GetWindowLongPtrW(fg, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return true;

    wchar_t cls[64] = {};
    GetClassNameW(fg, cls, int(std::size(cls)));
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
        wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
        wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
        return true;
    }

    // Skip fullscreen apps/games so we never interfere with exclusive or borderless fullscreen.
    RECT wr{};
    if (GetWindowRect(fg, &wr)) {
        HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof mi};
        if (GetMonitorInfoW(mon, &mi) &&
            wr.left <= mi.rcMonitor.left && wr.top <= mi.rcMonitor.top &&
            wr.right >= mi.rcMonitor.right && wr.bottom >= mi.rcMonitor.bottom) {
            return true;
        }
    }
    return false;
}

void CALLBACK FocusDimmer::winEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObj, LONG idChild, DWORD, DWORD) {
    if (event != EVENT_SYSTEM_FOREGROUND || idObj != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    if (g_dimmer) g_dimmer->placeBehind(hwnd);
}

LRESULT CALLBACK FocusDimmer::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcW(h, msg, wp, lp);
}

void FocusDimmer::configure(HINSTANCE inst, bool enabled, double opacity) {
    opacity_ = std::clamp(opacity, 0.05, 0.75);
    if (!enabled) {
        stop();
        return;
    }

    if (!hwnd_) {
        WNDCLASSEXW wc{sizeof wc};
        wc.lpfnWndProc = &FocusDimmer::wndProc;
        wc.hInstance = inst;
        wc.lpszClassName = kDimmerClass;
        wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        RegisterClassExW(&wc);

        hwnd_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kDimmerClass, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
        if (!hwnd_) return;
        g_dimmer = this;
        hook_ = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                                &FocusDimmer::winEventProc, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }

    const BYTE alpha = BYTE(std::lround(opacity_ * 255.0));
    SetLayeredWindowAttributes(hwnd_, 0, alpha, LWA_ALPHA);
    reposition();
}

void FocusDimmer::setSuppressed(bool suppressed) {
    suppressed_ = suppressed;
    if (!hwnd_) return;
    if (suppressed_) ShowWindow(hwnd_, SW_HIDE);
    else placeBehind(GetForegroundWindow());
}

void FocusDimmer::reposition() {
    if (!hwnd_) return;
    placeBehind(GetForegroundWindow());
}

void FocusDimmer::placeBehind(HWND fg) {
    if (!hwnd_) return;
    if (suppressed_ || shouldSkipTarget(fg)) {
        ShowWindow(hwnd_, SW_HIDE);
        return;
    }
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    // Place the click-through dim sheet directly behind the active foreground window.
    SetWindowPos(hwnd_, fg, vx, vy, vw, vh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void FocusDimmer::stop() {
    if (hook_) {
        UnhookWinEvent(hook_);
        hook_ = nullptr;
    }
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (g_dimmer == this) g_dimmer = nullptr;
}

}  // namespace mc
