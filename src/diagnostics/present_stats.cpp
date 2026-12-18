#include "diagnostics/present_stats.h"

#include <algorithm>
#include <iterator>

namespace mc {

namespace {
// Resolved at run time so the binary still loads on Windows 10.
struct Api {
    decltype(&DCompositionGetFrameId) frameId;
    decltype(&DCompositionGetStatistics) statistics;
    decltype(&DCompositionGetTargetStatistics) targetStatistics;
    double ticksPerMs;
    explicit operator bool() const { return frameId && statistics && targetStatistics; }
};
const Api& api() {
    static const Api a = [] {
        const HMODULE m = GetModuleHandleW(L"dcomp.dll");
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return Api{reinterpret_cast<decltype(&DCompositionGetFrameId)>(GetProcAddress(m, "DCompositionGetFrameId")),
                   reinterpret_cast<decltype(&DCompositionGetStatistics)>(GetProcAddress(m, "DCompositionGetStatistics")),
                   reinterpret_cast<decltype(&DCompositionGetTargetStatistics)>(GetProcAddress(m, "DCompositionGetTargetStatistics")),
                   double(f.QuadPart) / 1000.0};
    }();
    return a;
}
}  // namespace

void PresentStats::begin() {
    targets_.clear();
    last_ = 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    begin_ = now.QuadPart;
    if (api()) api().frameId(COMPOSITION_FRAME_ID_COMPLETED, &last_);
}

void PresentStats::poll() {
    COMPOSITION_FRAME_ID id = 0;
    if (!last_ || FAILED(api().frameId(COMPOSITION_FRAME_ID_COMPLETED, &id))) return;
    while (last_ < id) {
        ++last_;
        COMPOSITION_FRAME_STATS frame{};
        COMPOSITION_TARGET_ID ids[8];
        UINT n = 0;
        if (FAILED(api().statistics(last_, &frame, ARRAYSIZE(ids), ids, &n))) continue;
        for (UINT i = 0; i < std::min<UINT>(n, ARRAYSIZE(ids)); ++i) {
            COMPOSITION_TARGET_STATS ts{};
            if (FAILED(api().targetStatistics(last_, &ids[i], &ts)) || !ts.completedStats.time) continue;
            const auto& c = ts.completedStats;
            auto t = std::find_if(targets_.begin(), targets_.end(), [&](const Target& k) { return k.id == ids[i]; });
            if (t == targets_.end()) {
                targets_.push_back({ids[i], c.presentCount, c.presentCount, c.refreshCount, c.refreshCount, c.time, 0, 0, c.refreshCount});
                continue;
            }
            if (c.time <= t->lastTime) continue;
            if (c.presentCount != t->lastPresent) {
                const double perFrame = double(c.time - t->lastTime) / api().ticksPerMs / double(c.presentCount - t->lastPresent);
                if (perFrame > t->maxGapMs) {
                    t->maxGapMs = perFrame;
                    t->maxGapAtMs = double(LONGLONG(c.time) - begin_) / api().ticksPerMs;
                }
                if (c.presentCount - t->lastPresent == 1) ++t->perFrame[std::min<UINT>(c.refreshCount - t->presentRefresh, 6)];
                t->presentRefresh = c.refreshCount;
                t->lastPresent = c.presentCount;
                t->lastTime = c.time;
            }
            t->lastRefresh = c.refreshCount;
        }
    }
}

PresentStats::Result PresentStats::result() const {
    Result best;
    for (const auto& t : targets_)
        if (t.lastPresent - t.firstPresent >= best.presented) {
            best = {t.lastPresent - t.firstPresent, t.lastRefresh - t.firstRefresh, t.maxGapMs, t.maxGapAtMs};
            std::copy(std::begin(t.perFrame), std::end(t.perFrame), best.perFrame);
        }
    return best;
}

}  // namespace mc
