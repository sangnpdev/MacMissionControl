#pragma once
// HazeOver-style Focus Dimmer: dims everything behind the active foreground window.
// Strictly opt-in (off by default): zero HWND, zero hooks, zero CPU when disabled.
// While enabled, reacts only to EVENT_SYSTEM_FOREGROUND (no timers, no polling).
#include <windows.h>

namespace mc {

class FocusDimmer {
public:
    ~FocusDimmer() { stop(); }

    void configure(HINSTANCE inst, bool enabled, double opacity);
    void setSuppressed(bool suppressed);
    void reposition();
    void stop();
    bool running() const { return hwnd_ != nullptr; }

private:
    static void CALLBACK winEventProc(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    static bool shouldSkipTarget(HWND fg);

    void placeBehind(HWND fg);

    HWND hwnd_ = nullptr;
    HWINEVENTHOOK hook_ = nullptr;
    double opacity_ = 0.28;
    bool suppressed_ = false;
};

}  // namespace mc
