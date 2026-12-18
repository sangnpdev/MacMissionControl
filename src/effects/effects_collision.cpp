#include "effects/effects_collision.h"

#include <algorithm>
#include <cmath>

namespace mc::effects {

std::vector<Span1D> subtractIntervals(double start, double end, const std::vector<Span1D>& blockers) {
    if (!std::isfinite(start) || !std::isfinite(end) || end <= start) return {};
    std::vector<Span1D> clipped;
    clipped.reserve(blockers.size());
    for (const auto& b : blockers) {
        if (!std::isfinite(b.a) || !std::isfinite(b.b)) continue;
        const double lo = std::max(start, b.a);
        const double hi = std::min(end, b.b);
        if (hi > lo) clipped.push_back({lo, hi});
    }
    if (clipped.empty()) return {{start, end}};
    std::sort(clipped.begin(), clipped.end(), [](const Span1D& l, const Span1D& r) {
        return l.a != r.a ? l.a < r.a : l.b < r.b;
    });
    std::vector<Span1D> merged;
    merged.reserve(clipped.size());
    for (const auto& c : clipped) {
        if (merged.empty() || c.a > merged.back().b) merged.push_back(c);
        else merged.back().b = std::max(merged.back().b, c.b);
    }
    std::vector<Span1D> out;
    double cursor = start;
    for (const auto& m : merged) {
        if (m.a > cursor) out.push_back({cursor, m.a});
        cursor = std::max(cursor, m.b);
    }
    if (end > cursor) out.push_back({cursor, end});
    return out;
}

const WindowGeom* resolveSurface(const SceneSnapshot& snap, SurfaceId id, WindowGeom& ground) {
    if (isGroundSurface(id)) {
        const int mi = groundMonitorIndex(id);
        if (mi < 0 || mi >= int(snap.monitors.size()) || !snap.monitors[mi].enabled) return nullptr;
        const auto& mon = snap.monitors[mi];
        ground = {};
        ground.id = id;
        ground.bounds = {mon.bounds.x, mon.bounds.bottom(), mon.bounds.w, 0.0};
        ground.zOrder = kGroundZOrder;
        ground.monitorIndex = mi;
        ground.dpiScale = mon.dpiScale;
        return &ground;
    }
    for (const auto& w : snap.windows)
        if (w.id == id) return &w;
    return nullptr;
}

void CollisionScene::rebuild(const SceneSnapshot& snap, bool includeTaskbar, double depositFootprintDip) {
    revision_ = snap.revision;
    topSegments_.clear();
    allSegments_.clear();
    groundSegments_.clear();
    excludedRegions_.clear();
    topGrid_.assign(kGridBands, {});

    if (!snap.desktopValid || snap.monitors.empty()) return;

    // Collect excluded app rectangles so particles/overlays never paint inside them.
    for (const auto& w : snap.windows) {
        if (w.isExcluded && !w.minimized && !w.bounds.empty()) excludedRegions_.push_back(w.bounds);
    }

    // Track virtual-screen Y extent for spatial grid.
    minY_ = 1e9;
    maxY_ = -1e9;
    for (const auto& m : snap.monitors) {
        if (!m.enabled) continue;
        minY_ = std::min(minY_, m.bounds.y);
        maxY_ = std::max(maxY_, m.bounds.bottom());
    }
    if (maxY_ <= minY_) { minY_ = 0.0; maxY_ = 1080.0; }
    bandH_ = std::max(16.0, (maxY_ - minY_) / double(kGridBands));

    // Process every eligible window and taskbar surface.
    for (std::size_t wi = 0; wi < snap.windows.size(); ++wi) {
        const auto& w = snap.windows[wi];
        if (w.minimized || w.bounds.empty()) continue;
        if (w.isExcluded || w.isOccluderOnly) continue;
        if (w.isTaskbar && !includeTaskbar) continue;

        const double trimMargin = w.isTaskbar ? 0.0 : std::round(6.0 * w.dpiScale);  // trim rounded window corners safely
        const double footH = std::max(4.0, depositFootprintDip * w.dpiScale);

        for (int mi = 0; mi < int(snap.monitors.size()); ++mi) {
            const auto& mon = snap.monitors[mi];
            if (!mon.enabled) continue;
            if (!w.bounds.intersects(mon.bounds)) continue;

            // --- Top edge ---
            // Do not create an invisible ledge above the monitor top edge (e.g., maximized window flush at top).
            const double topY = w.bounds.y;
            const bool hasRoomAbove = w.isTaskbar ? (topY >= mon.bounds.y + 4.0) : (topY >= mon.bounds.y + 3.0);
            if (hasRoomAbove && topY <= mon.bounds.bottom() - 2.0) {
                const double x0 = std::max(mon.bounds.x, w.bounds.x + trimMargin);
                const double x1 = std::min(mon.bounds.right(), w.bounds.right() - trimMargin);
                if (x1 - x0 >= 12.0 * w.dpiScale) {
                    std::vector<Span1D> blockers;
                    for (std::size_t oi = 0; oi < wi; ++oi) {
                        const auto& occ = snap.windows[oi];
                        if (occ.minimized || occ.bounds.empty()) continue;
                        // Occluder blocks the ledge if it covers the edge line or the immediate deposit footprint above it.
                        if (occ.bounds.y < topY + 2.0 && occ.bounds.bottom() > topY - footH * 0.4) {
                            blockers.push_back({occ.bounds.x, occ.bounds.right()});
                        }
                    }
                    // Also subtract any excluded app even if lower? No: lower excluded app is behind this window;
                    // higher excluded apps are already in [0..wi-1].
                    for (const auto& sp : subtractIntervals(x0, x1, blockers)) {
                        if (sp.length() < 8.0 * w.dpiScale) continue;
                        ExposedSegment seg;
                        seg.surface = w.id;
                        seg.kind = EdgeKind::Top;
                        seg.zOrder = w.zOrder;
                        seg.monitorIndex = mi;
                        seg.dpiScale = w.dpiScale;
                        seg.coord = topY;
                        seg.start = sp.a;
                        seg.end = sp.b;
                        seg.originX = w.bounds.x;
                        seg.originY = w.bounds.y;
                        seg.vx = w.vx;
                        seg.vy = w.vy;
                        seg.ax = w.ax;
                        seg.ay = w.ay;
                        seg.isTaskbar = w.isTaskbar;
                        seg.teleported = w.teleported;
                        seg.surfaceWidth = w.bounds.w;
                        const std::size_t idx = topSegments_.size();
                        topSegments_.push_back(seg);
                        allSegments_.push_back(seg);

                        const int b0 = std::clamp(int(std::floor((topY - 8.0 - minY_) / bandH_)), 0, kGridBands - 1);
                        const int b1 = std::clamp(int(std::floor((topY + 8.0 - minY_) / bandH_)), 0, kGridBands - 1);
                        for (int b = b0; b <= b1; ++b) topGrid_[b].push_back(idx);
                    }
                }
            }

            // --- Side & bottom edges (for bubbles, hail, frost, water droplets) ---
            if (!w.isTaskbar) {
                const double y0 = std::max(mon.bounds.y, w.bounds.y + trimMargin);
                const double y1 = std::min(mon.bounds.bottom(), w.bounds.bottom() - trimMargin);
                if (y1 - y0 >= 16.0 * w.dpiScale) {
                    auto addVert = [&](EdgeKind kind, double xCoord) {
                        if (xCoord < mon.bounds.x || xCoord > mon.bounds.right()) return;
                        std::vector<Span1D> blockers;
                        for (std::size_t oi = 0; oi < wi; ++oi) {
                            const auto& occ = snap.windows[oi];
                            if (occ.minimized || occ.bounds.empty()) continue;
                            if (occ.bounds.x < xCoord + 2.0 && occ.bounds.right() > xCoord - 2.0) {
                                blockers.push_back({occ.bounds.y, occ.bounds.bottom()});
                            }
                        }
                        for (const auto& sp : subtractIntervals(y0, y1, blockers)) {
                            if (sp.length() < 12.0 * w.dpiScale) continue;
                            ExposedSegment seg;
                            seg.surface = w.id;
                            seg.kind = kind;
                            seg.zOrder = w.zOrder;
                            seg.monitorIndex = mi;
                            seg.dpiScale = w.dpiScale;
                            seg.coord = xCoord;
                            seg.start = sp.a;
                            seg.end = sp.b;
                            seg.originX = w.bounds.x;
                            seg.originY = w.bounds.y;
                            seg.vx = w.vx;
                            seg.vy = w.vy;
                            seg.ax = w.ax;
                            seg.ay = w.ay;
                            seg.teleported = w.teleported;
                            allSegments_.push_back(seg);
                        }
                    };
                    addVert(EdgeKind::Left, w.bounds.x);
                    addVert(EdgeKind::Right, w.bounds.right());
                }
                const double botY = w.bounds.bottom();
                if (botY >= mon.bounds.y + 4.0 && botY <= mon.bounds.bottom() - 4.0) {
                    const double bx0 = std::max(mon.bounds.x, w.bounds.x + trimMargin);
                    const double bx1 = std::min(mon.bounds.right(), w.bounds.right() - trimMargin);
                    if (bx1 - bx0 >= 16.0 * w.dpiScale) {
                        std::vector<Span1D> blockers;
                        for (std::size_t oi = 0; oi < wi; ++oi) {
                            const auto& occ = snap.windows[oi];
                            if (occ.minimized || occ.bounds.empty()) continue;
                            if (occ.bounds.y < botY + 2.0 && occ.bounds.bottom() > botY - 2.0)
                                blockers.push_back({occ.bounds.x, occ.bounds.right()});
                        }
                        for (const auto& sp : subtractIntervals(bx0, bx1, blockers)) {
                            if (sp.length() < 12.0 * w.dpiScale) continue;
                            ExposedSegment seg;
                            seg.surface = w.id;
                            seg.kind = EdgeKind::Bottom;
                            seg.zOrder = w.zOrder;
                            seg.monitorIndex = mi;
                            seg.dpiScale = w.dpiScale;
                            seg.coord = botY;
                            seg.start = sp.a;
                            seg.end = sp.b;
                            seg.originX = w.bounds.x;
                            seg.originY = w.bounds.y;
                            seg.vx = w.vx;
                            seg.vy = w.vy;
                            seg.ax = w.ax;
                            seg.ay = w.ay;
                            seg.teleported = w.teleported;
                            allSegments_.push_back(seg);
                        }
                    }
                }
            }
        }
    }

    // Ground: the bottom edge of every enabled monitor. Like the floor of a snow globe it lies in front of the windows
    // that reach down to it (a maximized window keeps its snow at the bottom); only a taskbar, whose controls must stay
    // clear, and an excluded app, which never gets effects (COL-02), cut it out.
    for (int mi = 0; mi < int(snap.monitors.size()); ++mi) {
        const auto& mon = snap.monitors[mi];
        if (!mon.enabled || mon.bounds.empty()) continue;
        const double gy = mon.bounds.bottom();
        const double footH = std::max(4.0, depositFootprintDip * mon.dpiScale) * 1.6;
        std::vector<Span1D> blockers;
        for (const auto& occ : snap.windows) {
            if (occ.minimized || occ.bounds.empty() || !(occ.isTaskbar || occ.isExcluded)) continue;
            // An auto-hidden taskbar keeps a sliver of its window on screen: only a shown one clears the ground.
            if (occ.isTaskbar && std::min(occ.bounds.bottom(), gy) - std::max(occ.bounds.y, mon.bounds.y) < 8.0 * mon.dpiScale) continue;
            if (occ.bounds.y < gy + 2.0 && occ.bounds.bottom() > gy - footH)
                blockers.push_back({occ.bounds.x, occ.bounds.right()});
        }
        for (const auto& sp : subtractIntervals(mon.bounds.x, mon.bounds.right(), blockers)) {
            if (sp.length() < 8.0 * mon.dpiScale) continue;
            ExposedSegment seg;
            seg.surface = groundSurfaceId(mi);
            seg.kind = EdgeKind::Top;
            seg.zOrder = kGroundZOrder;
            seg.monitorIndex = mi;
            seg.dpiScale = mon.dpiScale;
            seg.coord = gy;
            seg.start = sp.a;
            seg.end = sp.b;
            seg.originX = mon.bounds.x;
            seg.originY = gy;
            seg.isGround = true;
            seg.surfaceWidth = mon.bounds.w;
            groundSegments_.push_back(seg);
        }
    }
}

CollisionHit CollisionScene::sweepGround(double x0, double y0, double x1, double y1, double radius, int monitorIndex) const {
    CollisionHit best;
    const double dy = y1 - y0;
    if (dy <= 1e-4) return best;
    for (const auto& seg : groundSegments_) {
        if (seg.monitorIndex != monitorIndex) continue;
        const double num = seg.coord - radius - y0;
        if (num < -radius - 2.0) continue;
        const double t = num <= 0.0 ? 0.0 : num / dy;
        if (t > 1.0) continue;
        const double hx = x0 + (x1 - x0) * t;
        if (hx < seg.start || hx > seg.end) continue;
        if (!best.hit || t < best.t) best = {true, t, hx, seg.coord, 0.0, -1.0, &seg};
    }
    return best;
}

bool CollisionScene::isExcludedPoint(double x, double y) const {
    for (const auto& r : excludedRegions_)
        if (r.contains(x, y)) return true;
    return false;
}

bool CollisionScene::groundCovers(double x, int monitorIndex) const {
    for (const auto& g : groundSegments_)
        if (g.monitorIndex == monitorIndex && x >= g.start && x <= g.end) return true;
    return false;
}

bool CollisionScene::isOccludedForZ(double x, double y, int zOrder, const SceneSnapshot& snap) const {
    if (zOrder == kGroundZOrder) {  // the ground is in front of windows: hidden only where it was cut out
        for (const auto& g : groundSegments_)
            if (x >= g.start && x <= g.end && std::abs(y - g.coord) < 96.0 * g.dpiScale) return false;
        return true;
    }
    for (const auto& w : snap.windows) {
        if (w.zOrder >= zOrder) break;
        if (w.minimized || w.bounds.empty()) continue;
        if (w.bounds.contains(x, y)) return true;
    }
    return false;
}

CollisionHit CollisionScene::sweep(double x0, double y0, double x1, double y1, double radius, double dt, bool sideAndBottom) const {
    CollisionHit best;
    constexpr double kEps = 1e-4;
    const double dy = y1 - y0;
    const double dx = x1 - x0;

    auto testTop = [&](const ExposedSegment& seg) {
        const double segDy = seg.teleported ? 0.0 : seg.vy * dt;
        const double relDy = dy - segDy;
        if (relDy <= kEps) return;  // Must approach top ledge downward
        const double s0 = seg.coord - radius;
        const double num = s0 - y0;
        if (num < -radius - 2.0) return;  // Already far below
        const double t = num <= 0.0 ? 0.0 : num / relDy;
        if (t < 0.0 || t > 1.0) return;
        const double hx = x0 + dx * t;
        const double segDx = seg.teleported ? 0.0 : seg.vx * dt * t;
        if (hx < seg.start + segDx - radius || hx > seg.end + segDx + radius) return;
        const bool better = !best.hit || t < best.t - 1e-5 ||
            (std::abs(t - best.t) <= 1e-5 && (seg.zOrder < best.segment->zOrder ||
                (seg.zOrder == best.segment->zOrder && seg.surface < best.segment->surface)));
        if (better) {
            best.hit = true;
            best.t = t;
            best.hitX = std::clamp(hx, seg.start + segDx, seg.end + segDx);
            best.hitY = seg.coord + segDy * t;
            best.nx = 0.0;
            best.ny = -1.0;
            best.segment = &seg;
        }
    };

    if (!sideAndBottom) {
        if (dy <= kEps && topSegments_.empty()) return best;
        const double loY = std::min(y0, y1) - radius - 4.0;
        const double hiY = std::max(y0, y1) + radius + 4.0;
        const int b0 = std::clamp(int(std::floor((loY - minY_) / bandH_)), 0, kGridBands - 1);
        const int b1 = std::clamp(int(std::floor((hiY - minY_) / bandH_)), 0, kGridBands - 1);
        for (int b = b0; b <= b1; ++b) {
            for (std::size_t idx : topGrid_[b]) {
                testTop(topSegments_[idx]);
            }
        }
        return best;
    }

    for (const auto& seg : allSegments_) {
        if (seg.kind == EdgeKind::Top) {
            testTop(seg);
        } else if (seg.kind == EdgeKind::Bottom && dy < -kEps) {
            const double s0 = seg.coord + radius;
            const double t = (s0 - y0) / dy;
            if (t >= 0.0 && t <= 1.0) {
                const double hx = x0 + dx * t;
                if (hx >= seg.start - radius && hx <= seg.end + radius && (!best.hit || t < best.t)) {
                    best = {true, t, hx, seg.coord, 0.0, 1.0, &seg};
                }
            }
        } else if (seg.kind == EdgeKind::Left && dx > kEps) {
            const double s0 = seg.coord - radius;
            const double t = (s0 - x0) / dx;
            if (t >= 0.0 && t <= 1.0) {
                const double hy = y0 + dy * t;
                if (hy >= seg.start - radius && hy <= seg.end + radius && (!best.hit || t < best.t)) {
                    best = {true, t, seg.coord, hy, -1.0, 0.0, &seg};
                }
            }
        } else if (seg.kind == EdgeKind::Right && dx < -kEps) {
            const double s0 = seg.coord + radius;
            const double t = (s0 - x0) / dx;
            if (t >= 0.0 && t <= 1.0) {
                const double hy = y0 + dy * t;
                if (hy >= seg.start - radius && hy <= seg.end + radius && (!best.hit || t < best.t)) {
                    best = {true, t, seg.coord, hy, 1.0, 0.0, &seg};
                }
            }
        }
    }
    return best;
}

std::vector<Span1D> CollisionScene::visibleDepositSpans(double x0, double x1, double y, double upH, double downH,
                                                        int zOrder, int monitorIndex, const SceneSnapshot& snap) const {
    if (monitorIndex < 0 || monitorIndex >= int(snap.monitors.size())) return {};
    const auto& mon = snap.monitors[monitorIndex];
    if (!mon.enabled) return {};
    const double cx0 = std::max(x0, mon.bounds.x);
    const double cx1 = std::min(x1, mon.bounds.right());
    if (cx1 <= cx0) return {};

    if (zOrder == kGroundZOrder) {
        std::vector<Span1D> out;
        for (const auto& g : groundSegments_) {
            if (g.monitorIndex != monitorIndex) continue;
            const double a = std::max(cx0, g.start), b = std::min(cx1, g.end);
            if (b > a) out.push_back({a, b});
        }
        return out;
    }

    std::vector<Span1D> blockers;
    for (const auto& w : snap.windows) {
        if (w.zOrder >= zOrder) break;
        if (w.minimized || w.bounds.empty()) continue;
        if (w.bounds.y < y + downH && w.bounds.bottom() > y - upH) {
            blockers.push_back({w.bounds.x, w.bounds.right()});
        }
    }
    return subtractIntervals(cx0, cx1, blockers);
}

}  // namespace mc::effects
