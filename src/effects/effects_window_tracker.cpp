#include "effects/effects_window_tracker.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>

#include <algorithm>
#include <cmath>

namespace mc::effects {

namespace {

Rect toRect(const RECT& r) {
    return {double(r.left), double(r.top), double(r.right - r.left), double(r.bottom - r.top)};
}

std::string narrowAscii(const wchar_t* ws) {
    if (!ws) return {};
    std::string out;
    for (const wchar_t* p = ws; *p; ++p) out.push_back(*p < 128 ? char(*p) : '?');
    return out;
}

std::string toLowerAscii(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}

}  // namespace

void EffectsWindowTracker::init() {
    if (!vdm_) CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&vdm_));
}

void EffectsWindowTracker::reset() {
    tracked_.clear();
    pidExeCache_.clear();
    fullscreenCheckedAt_ = -10.0;
    vdm_.Reset();
}

void EffectsWindowTracker::setConfigScope(MonitorScope scope, const std::vector<std::string>& selectedMonitors,
                                          const std::vector<std::string>& excludedApps) {
    monitorScope_ = scope;
    selectedMonitors_.clear();
    for (const auto& s : selectedMonitors) selectedMonitors_.insert(s);
    excludedApps_.clear();
    for (const auto& s : excludedApps) excludedApps_.insert(toLowerAscii(s));
}

void EffectsWindowTracker::setSelfWindows(const std::vector<HWND>& selfOverlays) {
    selfWindows_.clear();
    for (HWND h : selfOverlays) if (h) selfWindows_.insert(h);
}

void EffectsWindowTracker::setDesktopToken(std::uint64_t token, bool valid) {
    desktopToken_ = token;
    desktopValid_ = valid;
}

std::vector<MonitorGeom> EffectsWindowTracker::enumerateMonitors() {
    std::vector<MonitorGeom> out;
    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR mon, HDC, LPRECT, LPARAM lp) -> BOOL {
        auto& list = *reinterpret_cast<std::vector<MonitorGeom>*>(lp);
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof mi;
        if (!GetMonitorInfoW(mon, &mi)) return TRUE;
        MonitorGeom g;
        g.deviceName = narrowAscii(mi.szDevice);
        g.bounds = toRect(mi.rcMonitor);
        g.workArea = toRect(mi.rcWork);
        g.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
        UINT dx = 96, dy = 96;
        if (SUCCEEDED(GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &dx, &dy))) g.dpiScale = float(dx) / 96.0f;
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 0)
            g.refreshHz = int(dm.dmDisplayFrequency);
        list.push_back(std::move(g));
        return TRUE;
    }, reinterpret_cast<LPARAM>(&out));
    return out;
}

bool EffectsWindowTracker::isBatterySaverOn() {
    SYSTEM_POWER_STATUS sps{};
    if (!GetSystemPowerStatus(&sps)) return false;
    return sps.SystemStatusFlag != 0 || (sps.ACLineStatus == 0 && sps.BatteryLifePercent <= 20 && sps.BatteryLifePercent != 255);
}

bool EffectsWindowTracker::isOsFullscreenActive() {
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    if (FAILED(SHQueryUserNotificationState(&state))) return false;
    // Do NOT treat QUNS_BUSY as fullscreen: Windows 11 returns QUNS_BUSY for full-monitor
    // topmost overlays (including our own VeloraEffectsOverlay) and desktop shell utilities,
    // which causes a hide/show flicker loop. Borderless fullscreen foreground apps are
    // already detected accurately in capture() below while excluding our own windows.
    return state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_PRESENTATION_MODE;
}

std::string EffectsWindowTracker::exeLowerForPid(DWORD pid) {
    if (excludedApps_.empty()) return {};  // Zero OpenProcess overhead when no exclusions configured!
    if (auto it = pidExeCache_.find(pid); it != pidExeCache_.end()) return it->second;
    std::string out;
    if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t buf[MAX_PATH * 2];
        DWORD n = DWORD(std::size(buf));
        if (QueryFullProcessImageNameW(h, 0, buf, &n) && n > 0) {
            std::wstring full(buf, n);
            const auto pos = full.find_last_of(L'\\');
            const std::wstring base = (pos != std::wstring::npos) ? full.substr(pos + 1) : full;
            out = toLowerAscii(narrowAscii(base.c_str()));
        }
        CloseHandle(h);
    }
    if (pidExeCache_.size() > 256) pidExeCache_.clear();
    pidExeCache_[pid] = out;
    return out;
}

SceneSnapshot EffectsWindowTracker::capture(double monotonicNowSec) {
    SceneSnapshot snap;
    snap.revision = ++revision_;
    snap.timestampSec = monotonicNowSec;
    snap.desktopToken = desktopToken_;
    snap.desktopValid = desktopValid_;
    snap.monitors = enumerateMonitors();
    for (auto& m : snap.monitors) {
        if (monitorScope_ == MonitorScope::PrimaryOnly) m.enabled = m.primary;
        else if (monitorScope_ == MonitorScope::Selected) m.enabled = selectedMonitors_.contains(m.deviceName);
        else m.enabled = true;
    }

    // The shell query took up to 8 ms on the render thread: once a second. Borderless fullscreen is checked every capture below.
    if (monotonicNowSec - fullscreenCheckedAt_ >= 1.0) {
        osFullscreen_ = isOsFullscreenActive();
        fullscreenCheckedAt_ = monotonicNowSec;
    }
    snap.fullscreenActive = osFullscreen_;
    const HWND fg = GetForegroundWindow();
    const DWORD ownPid = GetCurrentProcessId();

    struct EnumCtx {
        EffectsWindowTracker* self;
        SceneSnapshot* snap;
        HWND fg;
        DWORD ownPid;
        double now;
        int z;
    } ctx{this, &snap, fg, ownPid, monotonicNowSec, 0};

    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        auto& c = *reinterpret_cast<EnumCtx*>(lp);
        if (!IsWindowVisible(hwnd)) return TRUE;
        if (c.self->selfWindows_.contains(hwnd)) return TRUE;

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == c.ownPid) return TRUE;  // Never track Velora's own overlay or settings windows

        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof cloaked)) && cloaked != 0)
            return TRUE;

        wchar_t cls[64];
        const int clen = GetClassNameW(hwnd, cls, 64);
        const std::wstring_view clsView(cls, clen > 0 ? clen : 0);
        if (clsView == L"Progman" || clsView == L"WorkerW" || clsView == L"Windows.UI.Core.CoreWindow")
            return TRUE;

        const bool isTaskbar = (clsView == L"Shell_TrayWnd" || clsView == L"Shell_SecondaryTrayWnd");

        const bool minimized = IsIconic(hwnd) != FALSE;
        RECT efb{};
        if (minimized) {
            // Minimized windows stay in snapshot only to signal minimize transition; zero bounds.
            efb = {0, 0, 0, 0};
        } else {
            if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &efb, sizeof efb)))
                GetWindowRect(hwnd, &efb);
            if (efb.right - efb.left < 16 || efb.bottom - efb.top < 16) return TRUE;
        }

        const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        const bool toolWin = (ex & WS_EX_TOOLWINDOW) != 0;
        const bool appWin = (ex & WS_EX_APPWINDOW) != 0;
        const bool noAct = (ex & WS_EX_NOACTIVATE) != 0;
        const bool hasOwner = GetWindow(hwnd, GW_OWNER) != nullptr;
        const bool transparentClick = (ex & WS_EX_TRANSPARENT) != 0 && (ex & WS_EX_LAYERED) != 0;
        const bool transparentWidget = noAct && toolWin && !appWin && ((ex & (WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED)) != 0);
        if ((transparentClick || transparentWidget) && !isTaskbar) return TRUE;  // Ignore click-through overlays & transparent desktop widgets (e.g. Notch/OSD)

        // Once per window: the call goes to Explorer and took up to 27 ms on the render thread. Windows on other
        // desktops are cloaked by the shell and skipped above; this catches a new window the shell has not adopted yet.
        if (const auto known = c.self->tracked_.find(hwnd);
            !isTaskbar && c.self->vdm_ && (known == c.self->tracked_.end() || !known->second.onCurrentDesktop || known->second.cachedPid != pid)) {
            BOOL onCurrent = TRUE;
            if (SUCCEEDED(c.self->vdm_->IsWindowOnCurrentVirtualDesktop(hwnd, &onCurrent)) && !onCurrent)
                return TRUE;
        }

        const Rect bounds = toRect(efb);
        int monIdx = 0;
        float dpiScale = 1.0f;
        if (!minimized && !c.snap->monitors.empty()) {
            double bestArea = -1.0;
            for (int mi = 0; mi < int(c.snap->monitors.size()); ++mi) {
                const Rect& mb = c.snap->monitors[mi].bounds;
                const double ix = std::max(0.0, std::min(bounds.right(), mb.right()) - std::max(bounds.x, mb.x));
                const double iy = std::max(0.0, std::min(bounds.bottom(), mb.bottom()) - std::max(bounds.y, mb.y));
                if (ix * iy > bestArea) {
                    bestArea = ix * iy;
                    monIdx = mi;
                    dpiScale = c.snap->monitors[mi].dpiScale;
                }
            }
        }

        // Borderless fullscreen check on foreground window (non-zoomed, non-tool covering full monitor rect).
        const bool isOccluderOnly = !isTaskbar && ((toolWin || hasOwner || noAct) && !appWin);
        const bool zoomed = !minimized && (IsZoomed(hwnd) != FALSE);
        if (!minimized && !isTaskbar && !isOccluderOnly && !zoomed && hwnd == c.fg && monIdx < int(c.snap->monitors.size())) {
            const Rect& mb = c.snap->monitors[monIdx].bounds;
            if (bounds.x <= mb.x + 1.0 && bounds.y <= mb.y + 1.0 &&
                bounds.right() >= mb.right() - 1.0 && bounds.bottom() >= mb.bottom() - 1.0) {
                c.snap->fullscreenActive = true;
            }
        }

        // Stable logical identity (HWND + generation) & smoothed velocity/acceleration (COL-01, COL-04).
        auto& tr = c.self->tracked_[hwnd];
        if (tr.lastSeenRev == 0) {
            tr.generation = c.self->nextGen_++;
            tr.lastBounds = bounds;
            tr.lastTime = c.now;
            tr.cachedPid = pid;
        } else if (tr.cachedPid != pid) {
            // HWND reused by a different process -> bump generation immediately (SEC-01, COL-04)!
            tr.generation = c.self->nextGen_++;
            tr.lastBounds = bounds;
            tr.lastTime = c.now;
            tr.vx = tr.vy = tr.ax = tr.ay = 0.0;
            tr.cachedPid = pid;
            tr.cachedExeLower.clear();
        }

        bool teleported = false;
        const double dt = c.now - tr.lastTime;
        // While a window is dragged the scene is read every frame, often faster than the window itself moves. A
        // repeated position says nothing new yet: keep the last real sample so the speed is not halved and doubled.
        const bool samePos = bounds.x == tr.lastBounds.x && bounds.y == tr.lastBounds.y && bounds.w == tr.lastBounds.w &&
                             bounds.h == tr.lastBounds.h;
        const bool holdSample = samePos && dt < 0.034 && (tr.vx != 0.0 || tr.vy != 0.0) && !minimized;
        if (holdSample) {
            // keep lastBounds / lastTime
        } else if (dt > 0.004 && dt < 0.35 && !minimized && !tr.lastBounds.empty()) {
            const double dx = bounds.x - tr.lastBounds.x;
            const double dy = bounds.y - tr.lastBounds.y;
            const bool bigResize = std::abs(bounds.w - tr.lastBounds.w) > 120.0 || std::abs(bounds.h - tr.lastBounds.h) > 120.0;
            const double jump = std::hypot(dx, dy);
            if (jump > 450.0 * dpiScale || bigResize) {
                teleported = true;
                tr.vx = tr.vy = tr.ax = tr.ay = 0.0;
            } else {
                const double instVx = std::clamp(dx / dt, -3000.0, 3000.0);
                const double instVy = std::clamp(dy / dt, -3000.0, 3000.0);
                const double alpha = std::min(1.0, dt / 0.045);
                const double newVx = tr.vx + (instVx - tr.vx) * alpha;
                const double newVy = tr.vy + (instVy - tr.vy) * alpha;
                // Acceleration is smoothed again (~60 ms): what loose snow feels is the push, not one frame's jitter.
                const double rawAx = std::clamp((newVx - tr.vx) / dt, -15000.0, 15000.0);
                const double rawAy = std::clamp((newVy - tr.vy) / dt, -15000.0, 15000.0);
                const double beta = std::min(1.0, dt / 0.06);
                tr.ax += (rawAx - tr.ax) * beta;
                tr.ay += (rawAy - tr.ay) * beta;
                if (std::abs(tr.ax) < 1.0) tr.ax = 0.0;
                if (std::abs(tr.ay) < 1.0) tr.ay = 0.0;
                tr.vx = std::abs(newVx) < 0.5 ? 0.0 : newVx;  // settle exactly, so a still window reads as still
                tr.vy = std::abs(newVy) < 0.5 ? 0.0 : newVy;
            }
        } else if (dt >= 0.35) {
            tr.vx *= 0.2; tr.vy *= 0.2; tr.ax = tr.ay = 0.0;
        }
        if (!holdSample) {
            tr.lastBounds = bounds;
            tr.lastTime = c.now;
        }
        tr.lastSeenRev = c.snap->revision;
        tr.onCurrentDesktop = true;

        bool excluded = false;
        if (!isTaskbar && !c.self->excludedApps_.empty()) {
            if (tr.cachedExeLower.empty()) tr.cachedExeLower = c.self->exeLowerForPid(pid);
            excluded = !tr.cachedExeLower.empty() && c.self->excludedApps_.contains(tr.cachedExeLower);
        }

        WindowGeom wg;
        wg.id = {reinterpret_cast<std::uintptr_t>(hwnd), tr.generation};
        wg.bounds = bounds;
        wg.zOrder = c.z++;
        wg.monitorIndex = monIdx;
        wg.dpiScale = dpiScale;
        wg.vx = tr.vx;
        wg.vy = tr.vy;
        wg.ax = tr.ax;
        wg.ay = tr.ay;
        wg.minimized = minimized;
        wg.maximized = zoomed;
        wg.focused = (hwnd == c.fg);
        wg.isTaskbar = isTaskbar;
        wg.isExcluded = excluded;
        wg.isOccluderOnly = isOccluderOnly;
        wg.teleported = teleported;
        c.snap->windows.push_back(wg);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    // Prune closed/destroyed windows so reused HWNDs always receive a fresh generation ID.
    for (auto it = tracked_.begin(); it != tracked_.end();) {
        if (it->second.lastSeenRev != snap.revision && !IsWindow(it->first)) it = tracked_.erase(it);
        else ++it;
    }

    return snap;
}

}  // namespace mc::effects
