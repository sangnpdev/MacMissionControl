#include "app/focus_dimmer.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

#include <dwmapi.h>

#include "rendering/frame_pacer.h"

namespace mc {

namespace {

constexpr wchar_t kDimmerClass[] = L"VeloraFocusDimmer";
constexpr double kDefaultFadeSec = 0.22;
constexpr UINT kMsgReorder = WM_APP + 61;
constexpr UINT_PTR kTimerReorder = 1;
constexpr UINT kReorderWatchMs = 2500;

bool isCloaked(HWND w) {
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked != 0;
}
FocusDimmer* g_dimmer = nullptr;

}  // namespace

double FocusDimmer::nowSec() const {
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    return freq_.QuadPart > 0 ? double(c.QuadPart) / double(freq_.QuadPart) : 0.0;
}

bool FocusDimmer::reducedMotion() const {
    BOOL anim = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim, 0);
    return anim == FALSE;
}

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
    if (!g_dimmer || !g_dimmer->hwnd_) return;
    if (event == EVENT_OBJECT_REORDER) {  // system-wide and frequent: coalesce into one check
        if (!g_dimmer->reorderPending_) {
            g_dimmer->reorderPending_ = true;
            PostMessageW(g_dimmer->hwnd_, kMsgReorder, 0, 0);
        }
        return;
    }
    if (event != EVENT_SYSTEM_FOREGROUND || idObj != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    // The real foreground, not the event's window: shell popups (volume OSD) raise this event without taking the
    // foreground, and the window the user then clicks is still foreground, so no event would bring the dimmer back.
    const HWND fg = GetForegroundWindow();
    g_dimmer->placeBehind(fg ? fg : hwnd, kDefaultFadeSec);
}

LRESULT CALLBACK FocusDimmer::wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (g_dimmer && g_dimmer->hwnd_ == h) {
        if (msg == kMsgReorder) {
            g_dimmer->reorderPending_ = false;
            g_dimmer->keepBehindTarget();
            return 0;
        }
        if (msg == WM_TIMER && wp == kTimerReorder) {
            g_dimmer->stopReorder();
            return 0;
        }
    }
    if (msg == frame_pacer::kMsgFrame && g_dimmer && g_dimmer->hwnd_ == h) {
        g_dimmer->tick();
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void FocusDimmer::applyAlpha(double a) {
    if (!hwnd_) return;
    const BYTE b = BYTE(std::lround(std::clamp(a, 0.0, 1.0) * 255.0));
    SetLayeredWindowAttributes(hwnd_, 0, b, LWA_ALPHA);
}

void FocusDimmer::fadeTo(double targetOpacity, double durationSec) {
    if (!hwnd_) return;
    targetAlpha_ = std::clamp(targetOpacity, 0.0, 0.75);
    const double now = nowSec();
    if (reducedMotion() || durationSec <= 0.001) {
        alpha_.jump(targetAlpha_);
        applyAlpha(targetAlpha_);
        animating_ = false;
        if (targetAlpha_ <= 0.001 && visible_) {
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = false;
        }
        return;
    }
    const double cur = alpha_.value(now);
    if (animating_ && std::abs(alpha_.target() - targetAlpha_) < 0.002) return;
    if (std::abs(cur - targetAlpha_) < 0.002 && alpha_.settled(now)) {
        applyAlpha(targetAlpha_);
        if (targetAlpha_ <= 0.001 && visible_) {
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = false;
        }
        return;
    }
    // Smooth macOS-like curve: gentle deceleration when appearing, smooth ease-in-out when fading away.
    const auto curve = (targetAlpha_ > cur) ? anim::easing::emphasized : anim::easing::easeInOut;
    alpha_.jump(cur);
    alpha_.easeTo(targetAlpha_, now, durationSec, curve);
    if (!animating_) {
        animating_ = true;
        frame_pacer::request(hwnd_);
    }
}

void FocusDimmer::tick() {
    if (!hwnd_ || !animating_) return;
    const double now = nowSec();
    const double cur = alpha_.value(now);
    applyAlpha(cur);
    if (alpha_.settled(now)) {
        animating_ = false;
        applyAlpha(targetAlpha_);
        if (targetAlpha_ <= 0.001 && visible_) {
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = false;
        }
    } else {
        frame_pacer::request(hwnd_);
    }
}

void FocusDimmer::configure(HINSTANCE inst, bool enabled, double opacity) {
    opacity_ = std::clamp(opacity, 0.05, 0.75);
    if (!enabled) {
        stop();
        return;
    }

    QueryPerformanceFrequency(&freq_);
    const bool fresh = (hwnd_ == nullptr);
    if (fresh) {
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
        alpha_.jump(0.0);
        targetAlpha_ = 0.0;
        visible_ = false;
        animating_ = false;
        applyAlpha(0.0);
        hook_ = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                                &FocusDimmer::winEventProc, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    }

    if (fresh) {
        placeBehind(GetForegroundWindow(), kDefaultFadeSec);
    } else if (visible_ && !suppressed_ && targetAlpha_ > 0.0) {
        // Live slider drag in Control Center: update opacity immediately without lag.
        alpha_.jump(opacity_);
        targetAlpha_ = opacity_;
        applyAlpha(opacity_);
    }
}

void FocusDimmer::setSuppressed(bool suppressed, double durationSec) {
    suppressed_ = suppressed;
    if (!hwnd_) return;
    if (suppressed_) {
        fadeTo(0.0, durationSec);
    } else {
        placeBehind(GetForegroundWindow(), durationSec);
    }
}

void FocusDimmer::fadeInBehind(HWND target, double durationSec) {
    suppressed_ = false;
    if (!hwnd_) return;
    placeBehind(target ? target : GetForegroundWindow(), durationSec);
}

void FocusDimmer::reposition() {
    if (!hwnd_) return;
    placeBehind(GetForegroundWindow(), kDefaultFadeSec);
}

void FocusDimmer::placeBehind(HWND fg, double fadeDurationSec) {
    if (!hwnd_) return;
    if (suppressed_ || shouldSkipTarget(fg)) {
        target_ = nullptr;
        stopReorder();
        fadeTo(0.0, fadeDurationSec);
        return;
    }
    target_ = fg;
    watchReorder();
    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (!visible_) {
        // Ensure first visible frame starts at current alpha (0) before fading in smoothly.
        applyAlpha(alpha_.value(nowSec()));
        visible_ = true;
    }
    SetWindowPos(hwnd_, fg, vx, vy, vw, vh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    fadeTo(opacity_, fadeDurationSec);
}

// Apps raise windows a moment after activation with no foreground event of their own: Edge raises the window it
// activated (0.3-1.2 s later, see EdgeOverlays::watchReorder), a dock raises every window of the clicked app.
// Those windows end up above the dimmer and stay bright. Z-order changes only come as EVENT_OBJECT_REORDER,
// system-wide and constant (about 20 per second while idle), so it is listened to for a short time after a
// foreground change only, never while idle.
void FocusDimmer::watchReorder() {
    if (!hwnd_) return;
    if (!reorderHook_)
        reorderHook_ = SetWinEventHook(EVENT_OBJECT_REORDER, EVENT_OBJECT_REORDER, nullptr, &FocusDimmer::winEventProc, 0, 0,
                                       WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    SetTimer(hwnd_, kTimerReorder, kReorderWatchMs, nullptr);  // restarts the countdown when armed again
}

void FocusDimmer::stopReorder() {
    if (reorderHook_) {
        UnhookWinEvent(reorderHook_);
        reorderHook_ = nullptr;
    }
    if (hwnd_) KillTimer(hwnd_, kTimerReorder);
    reorderPending_ = false;
}

// Re-places the dimmer right behind the target when a visible window got between them. No fade: the alpha is
// already right, only the order was wrong.
void FocusDimmer::keepBehindTarget() {
    if (!hwnd_ || !visible_ || suppressed_ || !target_) return;
    if (!IsWindow(target_) || GetForegroundWindow() != target_) return;  // the foreground event handles a change
    for (HWND w = GetWindow(hwnd_, GW_HWNDPREV); w; w = GetWindow(w, GW_HWNDPREV)) {
        if (w == target_) return;  // nothing visible in between
        if (IsWindowVisible(w) && !isCloaked(w)) break;
    }
    SetWindowPos(hwnd_, target_, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void FocusDimmer::stop() {
    stopReorder();
    target_ = nullptr;
    if (hook_) {
        UnhookWinEvent(hook_);
        hook_ = nullptr;
    }
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (g_dimmer == this) g_dimmer = nullptr;
    visible_ = false;
    animating_ = false;
    targetAlpha_ = 0.0;
    alpha_.jump(0.0);
}

}  // namespace mc
