#pragma once
// Which frames did DWM really put on screen? Our loop can tick at full rate while DWM drops frames, so bench runs
// count with the compositor's own statistics (Windows 11). Compositor thread only, bench only: not free.
#include <windows.h>
#include <dcomp.h>

#include <utility>
#include <vector>

namespace mc {

class PresentStats {
public:
    struct Result {
        unsigned presented = 0, refreshes = 0;  // on the display that showed the most new frames
        double maxGapMs = 0;                    // longest time without a new frame
        double maxGapAtMs = 0;                  // when it ended, since begin()
        // Pacing: [k] = new frames that came k refreshes after the one before (k = 1..5), [6] = 6 or more. Content at
        // 60 fps on a 240 Hz display is even when all of them sit at [4].
        unsigned perFrame[7] = {};
    };
    void begin();          // forget the past
    void poll();           // call at least every few frames
    Result result() const;

private:
    struct Target {
        COMPOSITION_TARGET_ID id{};
        UINT firstPresent = 0, lastPresent = 0, firstRefresh = 0, lastRefresh = 0;
        UINT64 lastTime = 0;
        double maxGapMs = 0, maxGapAtMs = 0;
        UINT presentRefresh = 0;  // refresh count at the last new frame
        unsigned perFrame[7] = {};
    };
    COMPOSITION_FRAME_ID last_ = 0;
    LONGLONG begin_ = 0;
    std::vector<Target> targets_;
};

}  // namespace mc
