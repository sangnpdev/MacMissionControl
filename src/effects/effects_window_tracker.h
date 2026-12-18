#pragma once
// Geometry-only Win32 window, monitor, taskbar, and fullscreen snapshot provider for Velora Effects.
// Respects M-06 (NEVER reads window titles, icons, or pixels) and COL-01..05 (stable HWND+generation IDs).
#include <windows.h>
#include <shobjidl.h>
#include <wrl/client.h>

#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "effects/effects_collision.h"
#include "effects/effects_types.h"

namespace mc::effects {

class EffectsWindowTracker {
public:
    void init();
    void reset();

    void setConfigScope(MonitorScope scope, const std::vector<std::string>& selectedMonitors,
                        const std::vector<std::string>& excludedApps);
    void setSelfWindows(const std::vector<HWND>& selfOverlays);
    void setDesktopToken(std::uint64_t token, bool valid);

    // Captures a fresh immutable SceneSnapshot on the calling thread (geometry-only, zero title/icon reads).
    SceneSnapshot capture(double monotonicNowSec);

    // Queries current monitor list (for Settings UI per-monitor selector).
    static std::vector<MonitorGeom> enumerateMonitors();

    // Queries battery saver & OS fullscreen state via public Win32 APIs.
    static bool isBatterySaverOn();
    static bool isOsFullscreenActive();

private:
    struct TrackedWin {
        std::uint32_t generation = 1;
        Rect lastBounds;
        double lastTime = 0.0;
        double vx = 0.0, vy = 0.0;
        double ax = 0.0, ay = 0.0;
        std::uint64_t lastSeenRev = 0;
        std::string cachedExeLower;
        DWORD cachedPid = 0;
        bool onCurrentDesktop = false;  // asked once: a window that leaves this desktop is cloaked by the shell
    };

    std::string exeLowerForPid(DWORD pid);

    Microsoft::WRL::ComPtr<IVirtualDesktopManager> vdm_;
    MonitorScope monitorScope_ = MonitorScope::All;
    std::set<std::string> selectedMonitors_;
    std::set<std::string> excludedApps_;
    std::set<HWND> selfWindows_;
    std::uint64_t desktopToken_ = 1;
    bool desktopValid_ = true;
    std::uint64_t revision_ = 0;
    double fullscreenCheckedAt_ = -10.0;
    bool osFullscreen_ = false;
    std::uint32_t nextGen_ = 1;
    std::unordered_map<HWND, TrackedWin> tracked_;
    std::unordered_map<DWORD, std::string> pidExeCache_;
};

}  // namespace mc::effects
