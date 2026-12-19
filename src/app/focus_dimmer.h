#pragma once
// HazeOver-style Focus Dimmer: dims everything behind the active foreground window with smooth
// compositor-paced fades (mc::anim + FramePacer).
// Strictly opt-in (off by default): zero HWND, zero hooks, zero CPU when disabled.
// While enabled and at rest, uses 0% CPU (only animates during ~200-280 ms transitions).
#include <windows.h>

#include "animation/animation.h"

namespace mc {

class FocusDimmer {
public:
    ~FocusDimmer() { stop(); }

    void configure(HINSTANCE inst, bool enabled, double opacity);
    // Smoothly fades out when suppressed (e.g. Mission Control opening) or fades back in when unsuppressed.
    void setSuppressed(bool suppressed, double durationSec = 0.24);
    // Cross-fade helper for Mission Control exit: unsuppresses and smoothly fades in directly behind `target`
    // while the overview backdrop is fading out, eliminating any bright flash between the two layers.
    void fadeInBehind(HWND target, double durationSec = 0.24);
    void reposition();
    void stop();
    bool running() const { return hwnd_ != nullptr; }
    double shownAlpha() const { return visible_ ? alpha_.value(nowSec()) : 0.0; }  // what the screen shows now
    double opacity() const { return opacity_; }
    bool wouldDim(HWND fg) const { return hwnd_ && !shouldSkipTarget(fg); }

private:
    static void CALLBACK winEventProc(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
    static LRESULT CALLBACK wndProc(HWND, UINT, WPARAM, LPARAM);
    static bool shouldSkipTarget(HWND fg);

    double nowSec() const;
    bool reducedMotion() const;
    void placeBehind(HWND fg, double fadeDurationSec);
    void fadeTo(double targetOpacity, double durationSec);
    void applyAlpha(double a);
    void tick();
    void watchReorder();
    void stopReorder();
    void keepBehindTarget();

    HWND hwnd_ = nullptr;
    HWND target_ = nullptr;  // the window the dimmer sits right behind (null while hidden)
    HWINEVENTHOOK hook_ = nullptr;
    HWINEVENTHOOK reorderHook_ = nullptr;  // only for a short time after a foreground change
    bool reorderPending_ = false;
    LARGE_INTEGER freq_{};
    double opacity_ = 0.28;
    double targetAlpha_ = 0.0;
    bool suppressed_ = false;
    bool visible_ = false;
    bool animating_ = false;
    anim::AnimatedValue alpha_{0.0};
};

}  // namespace mc
