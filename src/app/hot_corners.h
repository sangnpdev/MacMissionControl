#pragma once
// Zero-idle-CPU Hot Corners: creates tiny 2x2 invisible topmost trigger windows ONLY for enabled corners.
// No timers, no polling, no global mouse hooks. Automatically ignores triggers during fullscreen apps.
#include <windows.h>

#include <array>
#include <functional>
#include <string>

namespace mc {

class HotCorners {
public:
    enum Corner { TopLeft = 0, TopRight = 1, BottomLeft = 2, BottomRight = 3 };

    ~HotCorners() { stop(); }

    void configure(HINSTANCE inst, const std::array<std::string, 4>& actions,
                   std::function<void(const std::string&)> onTrigger);
    void reposition();
    void stop();

private:
    struct Slot {
        HWND hwnd = nullptr;
        std::string action;
        bool armed = true;
        bool tracking = false;
        ULONGLONG lastTrigger = 0;
        HotCorners* owner = nullptr;
    };

    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    static bool isForegroundFullscreen();

    HINSTANCE inst_ = nullptr;
    std::array<Slot, 4> slots_{};
    std::function<void(const std::string&)> onTrigger_;
};

}  // namespace mc
