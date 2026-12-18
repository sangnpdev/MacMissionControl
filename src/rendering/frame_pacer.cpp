#include "rendering/frame_pacer.h"

#include <dwmapi.h>

#include <algorithm>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "diagnostics/log.h"
#include "diagnostics/present_stats.h"

namespace mc::frame_pacer {
namespace {

std::atomic<bool> g_measure{false};

class Pacer {
public:
    ~Pacer() {
        if (!thread_.joinable()) return;
        quit_ = true;
        SetEvent(wake_);
        thread_.join();
        CloseHandle(wake_);
    }

    void request(HWND w) {
        {
            std::lock_guard l(mutex_);
            if (std::find(waiting_.begin(), waiting_.end(), w) != waiting_.end()) return;
            waiting_.push_back(w);
            if (!thread_.joinable()) {
                wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (!wake_) { waiting_.clear(); return; }
                thread_ = std::thread([this] { run(); });
            }
        }
        SetEvent(wake_);
    }

private:
    void run() {
        // Windows 11 API; resolved at runtime so the binary still loads where it is missing (as the compositor thread does).
        using WaitClockFn = DWORD(WINAPI*)(UINT, const HANDLE*, DWORD);
        const auto waitClock =
            reinterpret_cast<WaitClockFn>(GetProcAddress(GetModuleHandleW(L"dcomp.dll"), "DCompositionWaitForCompositorClock"));
        PresentStats stats;
        PresentStats::Result atQuiet;
        bool burst = false;
        int quietFrames = 0;
        std::vector<HWND> posting;
        while (!quit_) {
            bool empty;
            { std::lock_guard l(mutex_); empty = waiting_.empty(); }
            if (empty && !burst) { WaitForSingleObject(wake_, INFINITE); continue; }  // idle: no CPU
            if (!empty && !burst && g_measure) { stats.begin(); burst = true; quietFrames = 0; }
            // The timeout is for displays that are off.
            if (!waitClock || waitClock(0, nullptr, 100) == WAIT_FAILED) DwmFlush();
            if (burst) stats.poll();
            { std::lock_guard l(mutex_); posting.swap(waiting_); }
            // Counted after a whole frame: right after a post the window has not asked for the next one yet.
            // The result is taken two frames after the last request (the statistics lag a frame or two); the burst ends
            // only after ~10 quiet frames, so a slower requester (a 15 ms timer) still counts as one burst.
            if (!posting.empty()) quietFrames = 0;
            else if (burst && ++quietFrames == 2) atQuiet = stats.result();
            else if (burst && quietFrames > 10) {
                log::write("chrome frames: %u presented of %u refreshes, longest gap %.2f ms", atQuiet.presented, atQuiet.refreshes, atQuiet.maxGapMs);
                burst = false;
            }
            for (HWND w : posting) PostMessageW(w, kMsgFrame, 0, 0);  // fails harmlessly for a window that is gone
            posting.clear();
        }
    }

    std::mutex mutex_;
    std::vector<HWND> waiting_;
    std::thread thread_;
    HANDLE wake_ = nullptr;
    std::atomic<bool> quit_{false};
};

Pacer& pacer() {
    static Pacer p;
    return p;
}

}  // namespace

void request(HWND w) {
    if (w) pacer().request(w);
}

void setMeasure(bool on) { g_measure = on; }
bool measuring() { return g_measure; }

}  // namespace mc::frame_pacer
