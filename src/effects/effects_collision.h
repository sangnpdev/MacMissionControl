#pragma once
// Pure window-aware scene geometry, 2D Z-order occlusion, spatial index, and swept collision engine.
// Free of <windows.h>; operates in physical virtual-screen pixels (Per-Monitor-V2 contract, REN-02).
#include <cstdint>
#include <string>
#include <vector>

#include "core/geometry.h"

namespace mc::effects {

struct SurfaceId {
    std::uint64_t handle = 0;      // HWND cast to uint64_t (or synthetic ID for screen/taskbar)
    std::uint32_t generation = 0;  // Incremented when handle is recreated/reused (COL-04, SEC-01)
    bool operator==(const SurfaceId&) const = default;
    bool operator<(const SurfaceId& o) const {
        return handle != o.handle ? handle < o.handle : generation < o.generation;
    }
    bool valid() const { return handle != 0; }
};

struct MonitorGeom {
    std::string deviceName;  // e.g. "\\\\.\\DISPLAY2"
    Rect bounds;             // Full physical monitor rect (may have negative origin)
    Rect workArea;           // Work area excluding taskbar
    float dpiScale = 1.0f;   // Effective DPI / 96.0f
    int refreshHz = 60;
    bool primary = false;
    bool enabled = true;     // Per-monitor user scope
};

struct WindowGeom {
    SurfaceId id;
    Rect bounds;             // Visible extended frame bounds, physical px
    int zOrder = 0;          // 0 = topmost, increasing downward
    int monitorIndex = 0;
    float dpiScale = 1.0f;
    double vx = 0.0, vy = 0.0;  // Smoothed physical px/s
    double ax = 0.0, ay = 0.0;  // Smoothed physical px/s^2
    bool minimized = false;
    bool maximized = false;
    bool focused = false;
    bool isTaskbar = false;
    bool isExcluded = false;     // Excluded app: never receives effects, STILL occludes lower windows (COL-02)
    bool isOccluderOnly = false; // Tool/owned/popup/elevated opaque window that blocks lower ledges
    bool teleported = false;     // Discontinuous jump/resize (no ballistic shedding)
};

struct SceneSnapshot {
    std::uint64_t revision = 0;
    double timestampSec = 0.0;   // Monotonic clock
    std::uint64_t desktopToken = 0;
    bool desktopValid = true;
    bool fullscreenActive = false;
    std::vector<MonitorGeom> monitors;
    std::vector<WindowGeom> windows;  // Sorted top-to-bottom (increasing zOrder)
};

// Resolves a surface id to its geometry: the window itself, or for a ground id a zero-height strip along the bottom
// of the monitor, written into `ground`. Returns null when the surface no longer exists.
const WindowGeom* resolveSurface(const SceneSnapshot& snap, SurfaceId id, WindowGeom& ground);

enum class EdgeKind : std::uint8_t { Top, Bottom, Left, Right };

struct Span1D {
    double a = 0.0;
    double b = 0.0;
    double length() const { return b - a; }
};

// One exposed, unoccluded linear segment of a window/taskbar edge.
struct ExposedSegment {
    SurfaceId surface;
    EdgeKind kind = EdgeKind::Top;
    int zOrder = 0;
    int monitorIndex = 0;
    float dpiScale = 1.0f;
    double coord = 0.0;     // y for Top/Bottom, x for Left/Right
    double start = 0.0;     // x0 for Top/Bottom, y0 for Left/Right
    double end = 0.0;       // x1 for Top/Bottom, y1 for Left/Right
    double originX = 0.0;   // Stable surface origin (window bounds.x)
    double originY = 0.0;   // Stable surface origin (window bounds.y)
    double vx = 0.0, vy = 0.0;
    double ax = 0.0, ay = 0.0;
    bool isTaskbar = false;
    bool isGround = false;   // Bottom edge of a monitor: the floor everything falls onto
    double surfaceWidth = 0.0;  // width of the whole surface (window or monitor), for Top segments
    bool teleported = false;
    double length() const { return end - start; }
};

// The bottom of each monitor is a surface of its own ("ground"): snow, petals, leaves, snowballs and rain water
// settle there. Its id is synthetic (a tag no HWND uses); it lies in front of the windows that reach down to it.
inline constexpr std::uint64_t kGroundSurfaceTag = 0x4752'4F55'0000'0000ull;  // "GROU"
inline constexpr int kGroundZOrder = 1 << 20;  // marks ground deposits; the ground draws in front of windows
inline SurfaceId groundSurfaceId(int monitorIndex) {
    return {kGroundSurfaceTag | std::uint64_t(std::uint32_t(monitorIndex) + 1u), 1};
}
inline bool isGroundSurface(SurfaceId id) { return (id.handle & 0xFFFF'FFFF'0000'0000ull) == kGroundSurfaceTag; }
inline int groundMonitorIndex(SurfaceId id) { return int(std::uint32_t(id.handle & 0xFFFF'FFFFull)) - 1; }


struct CollisionHit {
    bool hit = false;
    double t = 1.0;          // Normalized sweep fraction in [0, 1]
    double hitX = 0.0, hitY = 0.0;
    double nx = 0.0, ny = -1.0;  // Outward surface normal
    const ExposedSegment* segment = nullptr;
};

// Pure 1D interval subtraction: returns sorted, non-overlapping sub-spans of [start, end]
// remaining after removing all blockers.
std::vector<Span1D> subtractIntervals(double start, double end, const std::vector<Span1D>& blockers);

// Builds exposed top/side/bottom segments for all eligible windows and taskbars in `snap`,
// subtracting all higher Z-order opaque windows (including excluded & occluder-only windows)
// and clipping strictly to eligible monitor bounds.
class CollisionScene {
public:
    void rebuild(const SceneSnapshot& snap, bool includeTaskbar, double depositFootprintDip = 14.0);

    std::uint64_t revision() const { return revision_; }
    const std::vector<ExposedSegment>& topSegments() const { return topSegments_; }
    const std::vector<ExposedSegment>& allSegments() const { return allSegments_; }
    const std::vector<Rect>& excludedRegions() const { return excludedRegions_; }

    // Checks if a point (x, y) is inside an excluded app region.
    bool isExcludedPoint(double x, double y) const;

    // Checks if a point (x, y) on a surface with `zOrder` is occluded by any higher Z-order window.
    bool isOccludedForZ(double x, double y, int zOrder, const SceneSnapshot& snap) const;

    // Each monitor's bottom edge, in front of the windows; a taskbar or an excluded app covering it is cut out.
    // isOccludedForZ and visibleDepositSpans treat kGroundZOrder by these segments.
    const std::vector<ExposedSegment>& groundSegments() const { return groundSegments_; }
    // Swept test against the ground of `monitorIndex` only (the floor is static).
    CollisionHit sweepGround(double x0, double y0, double x1, double y1, double radius, int monitorIndex) const;
    bool groundCovers(double x, int monitorIndex) const;

    // Swept collision query from (x0, y0) to (x1, y1) with radius `r`.
    // When `sideAndBottom` is false, tests only top exposed ledges (fast path for snow/petals/leaves/rain).
    CollisionHit sweep(double x0, double y0, double x1, double y1, double radius, double dt, bool sideAndBottom = false) const;

    // Compute visible horizontal spans of a deposit strip [x0, x1] at y with vertical extent [y - upH, y + downH]
    // for a surface at `zOrder` (used to clip snowbanks/deposits cleanly under overlapping windows).
    std::vector<Span1D> visibleDepositSpans(double x0, double x1, double y, double upH, double downH, int zOrder,
                                            int monitorIndex, const SceneSnapshot& snap) const;

private:
    std::uint64_t revision_ = 0;
    std::vector<ExposedSegment> topSegments_;
    std::vector<ExposedSegment> allSegments_;
    std::vector<ExposedSegment> groundSegments_;
    std::vector<Rect> excludedRegions_;

    // Uniform Y-band spatial index for topSegments_ (avoids O(particles * windows)).
    static constexpr int kGridBands = 64;
    double minY_ = 0.0, maxY_ = 1080.0, bandH_ = 32.0;
    std::vector<std::vector<std::size_t>> topGrid_;
};

}  // namespace mc::effects
