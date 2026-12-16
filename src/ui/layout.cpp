#include "ui/layout.h"

#include <algorithm>
#include <numeric>
#include <optional>

namespace mc {

namespace {

using Idx = std::vector<std::size_t>;

struct Ctx {
    const std::vector<Rect>& win;
    const LayoutParams& p;
    std::vector<Rect> cells;     // leaf regions, one per item of `win`
    std::vector<Rect> home{};    // center of each window's group (w = h = 0); its own center without groups
    std::vector<int> group{};    // one id per window, unique without groups
};

Rect sizeOf(const Rect& r) { return {0, 0, std::max(r.w, 1.0), std::max(r.h, 1.0)}; }

// Reading order of the original windows: rows by center y, then x.
void readingOrder(const std::vector<Rect>& win, Idx& v) {
    std::stable_sort(v.begin(), v.end(), [&](std::size_t a, std::size_t b) {
        const Rect &ra = win[a], &rb = win[b];
        if (std::abs(ra.cy() - rb.cy()) > 1.0) return ra.cy() < rb.cy();
        return ra.cx() < rb.cx();
    });
}

// Sort along one axis by original position, ties by the other axis, then index (deterministic). Groups stay together,
// ordered by their common center.
void sortAlong(const Ctx& c, Idx& v, int axis) {
    auto compare = [axis](const Rect& a, const Rect& b) {
        const double pa = axis == 0 ? a.cx() : a.cy(), pb = axis == 0 ? b.cx() : b.cy();
        if (pa != pb) return pa < pb ? -1 : 1;
        const double qa = axis == 0 ? a.cy() : a.cx(), qb = axis == 0 ? b.cy() : b.cx();
        return qa == qb ? 0 : qa < qb ? -1 : 1;
    };
    std::stable_sort(v.begin(), v.end(), [&](std::size_t a, std::size_t b) {
        if (c.group[a] != c.group[b]) {
            const int byHome = compare(c.home[a], c.home[b]);
            return byHome != 0 ? byHome < 0 : c.group[a] < c.group[b];
        }
        const int own = compare(c.win[a], c.win[b]);
        return own != 0 ? own < 0 : a < b;
    });
}

// Estimate: the largest uniform scale at which `idx` fits a W x H region as justified rows.
// Only ranks candidate cuts; each card's final scale comes from its own cell.
double fitScale(const Ctx& c, Idx idx, double W, double H) {
    const LayoutParams& p = c.p;
    W -= p.spacing;
    H -= p.spacing;
    if (W <= 0 || H <= 0) return 0.0;
    readingOrder(c.win, idx);
    const std::size_t n = idx.size();
    double best = 0.0;
    for (std::size_t rows = 1; rows <= n; ++rows) {
        double maxRowW = 0.0, sumRowH = 0.0;
        std::size_t at = 0;
        for (std::size_t r = 0; r < rows; ++r) {
            const std::size_t cnt = n / rows + (r < n % rows ? 1 : 0);
            double rowW = 0.0, rowH = 0.0;
            for (std::size_t k = 0; k < cnt; ++k, ++at) {
                const Rect s = sizeOf(c.win[idx[at]]);
                rowW += s.w;
                rowH = std::max(rowH, s.h);
            }
            const double availW = W - p.spacing * double(cnt - 1);
            if (availW <= 0) { maxRowW = 1e300; break; }
            maxRowW = std::max(maxRowW, rowW / availW);
            sumRowH += rowH;
        }
        const double availH = H - p.spacing * double(rows - 1) - p.labelHeight * double(rows);
        if (availH <= 0 || maxRowW >= 1e300) continue;
        best = std::max(best, std::min({1.0 / maxRowW, availH / sumRowH, p.maxScale}));
    }
    return best;
}

// Recursive binary partition (guillotine cuts). Each cut sorts the windows along one axis by their
// original position, so neighbours on the real desktop stay neighbours, and gives each side a share
// of the region chosen so both can reach the same scale. Axis and cut index maximise that scale. Cells are disjoint by construction, so cards cannot overlap.
// A cut never goes through a group while the region holds more than one.
void partition(Ctx& c, Idx idx, const Rect& region) {
    if (idx.size() == 1) { c.cells[idx[0]] = region; return; }
    const std::size_t n = idx.size();
    const int iterations = n > 40 ? 5 : 10;  // 100 windows: ~35 ms instead of ~80 ms, once per open
    int bestAxis = 0;
    std::size_t bestK = 1;
    double bestF = 0.5, bestScore = -1.0, bestImbalance = 1e300;

    const int axes[2] = {region.w >= region.h ? 0 : 1, region.w >= region.h ? 1 : 0};  // longer side first
    for (int axis : axes) {
        sortAlong(c, idx, axis);
        const bool oneGroup = c.group[idx.front()] == c.group[idx.back()];
        for (std::size_t k = 1; k < n; ++k) {
            if (!oneGroup && c.group[idx[k - 1]] == c.group[idx[k]]) continue;
            const Idx left(idx.begin(), idx.begin() + k), right(idx.begin() + k, idx.end());
            // Cut position f: bisect until both sides can reach the same scale (left grows with f,
            // right shrinks), so no side is squeezed into a thin strip.
            double lo = 0.05, hi = 0.95, f = 0.5, score = 0.0;
            for (int it = 0; it < iterations; ++it) {
                f = (lo + hi) / 2;
                const double sl = fitScale(c, left, axis == 0 ? region.w * f : region.w, axis == 0 ? region.h : region.h * f);
                const double sr = fitScale(c, right, axis == 0 ? region.w * (1 - f) : region.w, axis == 0 ? region.h : region.h * (1 - f));
                score = std::min(sl, sr);
                if (sl < sr) lo = f; else hi = f;
            }
            const double imbalance = std::abs(f - 0.5);
            if (score > bestScore + 1e-9 || (score > bestScore - 1e-9 && imbalance < bestImbalance)) {
                bestScore = score; bestAxis = axis; bestK = k; bestF = f; bestImbalance = imbalance;
            }
        }
    }
    sortAlong(c, idx, bestAxis);
    Rect a = region, b = region;
    if (bestAxis == 0) { a.w = region.w * bestF; b.x = region.x + a.w; b.w = region.w - a.w; }
    else               { a.h = region.h * bestF; b.y = region.y + a.h; b.h = region.h - a.h; }
    partition(c, Idx(idx.begin(), idx.begin() + bestK), a);
    partition(c, Idx(idx.begin() + bestK, idx.end()), b);
}

// Disjoint cells, one per window.
std::vector<Rect> cellsFor(const Rect& region, const std::vector<Rect>& windows, const LayoutParams& p, const std::vector<int>& group) {
    const std::size_t n = windows.size();
    // Exactly two windows of one app are laid out as one wide window and split afterwards, so they are always side by side.
    std::vector<Rect> items;
    std::vector<Idx> members;  // of each item, left to right
    Ctx c{items, p, {}};
    for (std::size_t i = 0; i < n; ++i) {
        Idx mates;
        double x = 0.0, y = 0.0;
        for (std::size_t j = 0; j < n; ++j)
            if (group[j] == group[i]) { mates.push_back(j); x += windows[j].cx(); y += windows[j].cy(); }
        const double count = double(mates.size());
        const Rect home{x / count, y / count, 0, 0};
        if (mates.size() == 2) {
            if (i != mates[0]) continue;
            const Rect a = sizeOf(windows[mates[0]]), b = sizeOf(windows[mates[1]]);
            const double w = a.w + b.w, h = std::max(a.h, b.h);
            if (windows[mates[1]].cx() < windows[mates[0]].cx()) std::swap(mates[0], mates[1]);
            items.push_back({home.x - w / 2, home.y - h / 2, w, h});
            members.push_back(mates);
        } else {
            items.push_back(windows[i]);
            members.push_back({i});
        }
        c.home.push_back(home);
        c.group.push_back(group[i]);
    }
    c.cells.resize(items.size());
    Idx all(items.size());
    std::iota(all.begin(), all.end(), std::size_t{0});
    partition(c, all, region);

    std::vector<Rect> cells(n);
    for (std::size_t k = 0; k < items.size(); ++k) {
        Rect cell = c.cells[k];
        if (members[k].size() == 2) {
            // No wider than the two need, so they stay next to each other instead of in the middle of each half.
            const double sc = std::min((cell.h - p.spacing - p.labelHeight) / items[k].h, p.maxScale);
            const double w = std::min(cell.w, std::max(sc, 0.0) * items[k].w + 2 * p.spacing);
            cell = {cell.cx() - w / 2, cell.y, w, cell.h};
            const double wl = sizeOf(windows[members[k][0]]).w, left = p.spacing + std::max(0.0, w - 2 * p.spacing) * wl / items[k].w;
            const double cut = std::clamp(left, w * 0.1, w * 0.9);
            cells[members[k][1]] = {cell.x + cut, cell.y, w - cut, cell.h};
            cell.w = cut;
        }
        cells[members[k][0]] = cell;
    }
    return cells;
}

// Full layout from scratch.
std::vector<Rect> layoutFresh(const Rect& inner, const std::vector<Rect>& windows, const LayoutParams& p, const std::vector<int>& groups) {
    const std::size_t n = windows.size();
    std::vector<int> group = groups;
    if (group.size() != n) {
        group.resize(n);
        std::iota(group.begin(), group.end(), 0);
    }
    // Cells cover the inner area grown by half a gap; insetting each card by half a gap keeps the margin.
    const auto cells = cellsFor({inner.x - p.spacing / 2, inner.y - p.spacing / 2, inner.w + p.spacing, inner.h + p.spacing}, windows, p, group);

    std::vector<double> scale(n);
    for (std::size_t i = 0; i < n; ++i) {
        const Rect s = sizeOf(windows[i]), &cell = cells[i];
        // shortcut: a cell too small for gap + label falls back to 20% of itself (gap shrinks there), upgrade if 100+ windows matter.
        const double availW = std::max(cell.w - p.spacing, cell.w * 0.2);
        const double availH = std::max(cell.h - p.spacing - p.labelHeight, cell.h * 0.2);
        scale[i] = std::min({availW / s.w, availH / s.h, p.maxScale});
    }
    // Keep sizes comparable: no card more than 1.5x the median card.
    std::vector<double> sorted = scale;
    std::nth_element(sorted.begin(), sorted.begin() + n / 2, sorted.end());
    const double cap = sorted[n / 2] * 1.5;
    std::vector<Rect> out(n);
    for (std::size_t i = 0; i < n; ++i) {
        const Rect s = sizeOf(windows[i]), &cell = cells[i];
        const double sc = std::min(scale[i], cap);
        const double w = s.w * sc, h = s.h * sc;
        out[i] = {cell.cx() - w / 2, cell.cy() - (h + p.labelHeight) / 2, w, h};
    }
    return out;
}

// Free space left by `blocked`, as maximal rectangles (MaxRects split-and-prune).
std::vector<Rect> freeRects(const Rect& inner, const std::vector<Rect>& blocked) {
    std::vector<Rect> free{inner};
    for (const Rect& o : blocked) {
        std::vector<Rect> next;
        for (const Rect& f : free) {
            if (!f.intersects(o)) { next.push_back(f); continue; }
            if (o.x > f.x) next.push_back({f.x, f.y, o.x - f.x, f.h});
            if (o.right() < f.right()) next.push_back({o.right(), f.y, f.right() - o.right(), f.h});
            if (o.y > f.y) next.push_back({f.x, f.y, f.w, o.y - f.y});
            if (o.bottom() < f.bottom()) next.push_back({f.x, o.bottom(), f.w, f.bottom() - o.bottom()});
        }
        free.clear();
        for (std::size_t i = 0; i < next.size(); ++i) {
            if (next[i].empty()) continue;
            bool inside = false;
            for (std::size_t j = 0; j < next.size() && !inside; ++j) {
                const Rect &a = next[i], &b = next[j];
                inside = i != j && a.x >= b.x && a.y >= b.y && a.right() <= b.right() && a.bottom() <= b.bottom() &&
                         (!(a == b) || j < i);  // identical rects: keep the first
            }
            if (!inside) free.push_back(next[i]);
        }
    }
    return free;
}

// Stability: cards that already had a slot keep it; new windows go into free space. Gives up
// (nullopt) when that would look clearly worse than a fresh layout.
std::optional<std::vector<Rect>> keepPrevious(const Rect& inner, const std::vector<Rect>& windows,
                                              const std::vector<Rect>& previous, const std::vector<Rect>& fresh,
                                              const LayoutParams& p, const std::vector<int>& groups) {
    const std::size_t n = windows.size();
    // A new window belongs next to the others of its app, and free space can be anywhere. With one app everything is next to it.
    if (!p.arranged && groups.size() == n && std::any_of(groups.begin(), groups.end(), [&](int g) { return g != groups[0]; }))
        for (std::size_t i = 0; i < n; ++i)
            if (previous[i].empty() && std::count(groups.begin(), groups.end(), groups[i]) > 1) return std::nullopt;
    Idx added;
    std::size_t kept = 0;
    double keptScale = 0.0, freshScale = 0.0;
    std::vector<Rect> blocked, out = previous;
    for (std::size_t i = 0; i < n; ++i) {
        Rect& r = out[i];
        if (r.empty()) { added.push_back(i); continue; }
        const Rect s = sizeOf(windows[i]);
        if (p.arranged && std::abs(r.w / r.h - s.w / s.h) > 0.02 * (s.w / s.h)) {  // resized since: fit it into its old slot
            const double sc = std::min(r.w / s.w, r.h / s.h);
            r = {r.cx() - s.w * sc / 2, r.cy() - s.h * sc / 2, s.w * sc, s.h * sc};
        }
        const bool inside = r.x >= inner.x - 1e-6 && r.y >= inner.y - 1e-6 && r.right() <= inner.right() + 1e-6 &&
                            r.bottom() + p.labelHeight <= inner.bottom() + 1e-6;
        if (!inside || std::abs(r.w / r.h - s.w / s.h) > 0.02 * (s.w / s.h)) return std::nullopt;  // area or window shape changed
        ++kept;
        keptScale += r.w / s.w;
        freshScale += fresh[i].w / s.w;
        blocked.push_back({r.x - p.spacing, r.y - p.spacing, r.w + 2 * p.spacing, r.h + p.labelHeight + 2 * p.spacing});
    }
    if (kept == 0) return std::nullopt;
    for (std::size_t i = 0; i < n; ++i)  // slots the user arranged at different times can collide
        for (std::size_t j = i + 1; j < n; ++j)
            if (!previous[i].empty() && !previous[j].empty() &&
                Rect{previous[i].x, previous[i].y, previous[i].w, previous[i].h + p.labelHeight}.intersects(
                    {previous[j].x, previous[j].y, previous[j].w, previous[j].h + p.labelHeight}))
                return std::nullopt;
    keptScale /= double(kept);
    freshScale /= double(kept);
    if (freshScale > keptScale * (p.arranged ? 2.0 : 1.25)) return std::nullopt;  // closed windows freed enough room to be worth a redistribute

    const double target = std::min(keptScale, p.maxScale);
    for (std::size_t i : added) {
        const Rect s = sizeOf(windows[i]);
        Rect best;
        double bestSc = 0.0, bestFit = 1e300;
        for (const Rect& f : freeRects(inner, blocked)) {
            const double sc = std::min({f.w / s.w, (f.h - p.labelHeight) / s.h, target});
            if (sc <= 0) continue;
            const double fit = std::min(f.w - s.w * sc, f.h - p.labelHeight - s.h * sc);  // best short side fit
            if (sc > bestSc + 1e-9 || (sc > bestSc - 1e-9 && fit < bestFit)) { bestSc = sc; bestFit = fit; best = f; }
        }
        if (bestSc < (p.arranged ? 0.5 : 0.8) * target) return std::nullopt;
        const double w = s.w * bestSc, h = s.h * bestSc;
        out[i] = {best.cx() - w / 2, best.cy() - (h + p.labelHeight) / 2, w, h};
        blocked.push_back({out[i].x - p.spacing, out[i].y - p.spacing, w + 2 * p.spacing, h + p.labelHeight + 2 * p.spacing});
    }
    return out;
}

}  // namespace

std::vector<Rect> layoutOverview(const Rect& area, const std::vector<Rect>& windows, const LayoutParams& p,
                                 const std::vector<Rect>& previous, const std::vector<int>& groups) {
    const std::size_t n = windows.size();
    if (n == 0) return {};
    const Rect inner{area.x + p.padding, area.y + p.padding, area.w - 2 * p.padding, area.h - 2 * p.padding};
    if (inner.empty()) return std::vector<Rect>(n);
    auto fresh = layoutFresh(inner, windows, p, groups);
    if (previous.size() == n)
        if (auto kept = keepPrevious(inner, windows, previous, fresh, p, groups)) return std::move(*kept);
    return fresh;
}

std::vector<Rect> slotPlaces(const Rect& area, const std::vector<Rect>& slots, const LayoutParams& p) {
    std::vector<Rect> out = slots;
    for (auto& r : out) r.h += p.labelHeight;
    const Rect inner{area.x + p.padding, area.y + p.padding, area.w - 2 * p.padding, area.h - 2 * p.padding};
    // First sideways, then up and down, each time halfway to the nearest card in the way.
    for (int axis = 0; axis < 2; ++axis) {
        const std::vector<Rect> in = out;
        for (std::size_t i = 0; i < in.size(); ++i) {
            const Rect& a = in[i];
            double lo = axis == 0 ? std::min(inner.x, a.x) : std::min(inner.y, a.y);
            double hi = axis == 0 ? std::max(inner.right(), a.right()) : std::max(inner.bottom(), a.bottom());
            for (std::size_t j = 0; j < in.size(); ++j) {
                const Rect& b = in[j];
                if (i == j) continue;
                if (axis == 0 && a.y < b.bottom() && b.y < a.bottom()) {
                    if (b.right() <= a.x) lo = std::max(lo, std::min(a.x, (b.right() + a.x + p.spacing) / 2));
                    if (b.x >= a.right()) hi = std::min(hi, std::max(a.right(), (b.x + a.right() - p.spacing) / 2));
                } else if (axis == 1 && a.x < b.right() && b.x < a.right()) {
                    if (b.bottom() <= a.y) lo = std::max(lo, std::min(a.y, (b.bottom() + a.y + p.spacing) / 2));
                    if (b.y >= a.bottom()) hi = std::min(hi, std::max(a.bottom(), (b.y + a.bottom() - p.spacing) / 2));
                }
            }
            if (axis == 0) { out[i].x = lo; out[i].w = hi - lo; }
            else { out[i].y = lo; out[i].h = hi - lo; }
        }
    }
    return out;
}

std::vector<Rect> moveCard(const std::vector<Rect>& slots, const std::vector<Rect>& places, const std::vector<Rect>& windows, const LayoutParams& p,
                           std::size_t from, std::size_t to) {
    const std::size_t n = slots.size();
    std::vector<Rect> out = slots;
    if (from >= n || to >= n || from == to || places.size() != n || windows.size() != n) return out;
    auto put = [&](std::size_t card, std::size_t place) {
        const Rect s = sizeOf(windows[card]), &cell = places[place], &old = slots[place];
        // As large as it was or as the card that was here, if the place has the room.
        const double wanted = std::max(slots[card].w / s.w, old.w / sizeOf(windows[place]).w);
        const double sc = std::min({wanted, cell.w / s.w, std::max(cell.h - p.labelHeight, cell.h * 0.2) / s.h});
        const double w = s.w * sc, h = s.h * sc;
        out[card] = {std::clamp(old.cx() - w / 2, cell.x, std::max(cell.x, cell.right() - w)),
                     std::clamp(old.cy() - h / 2, cell.y, std::max(cell.y, cell.bottom() - h - p.labelHeight)), w, h};
    };
    auto sameRow = [&](const Rect& a, const Rect& b) { return std::abs(a.cy() - b.cy()) < std::min(a.h, b.h) / 2; };
    if (!sameRow(slots[from], slots[to])) {
        put(from, to);
        put(to, from);
        return out;
    }
    Idx row;
    const double lo = std::min(slots[from].cx(), slots[to].cx()), hi = std::max(slots[from].cx(), slots[to].cx());
    for (std::size_t i = 0; i < n; ++i)
        if (i == from || i == to || (slots[i].cx() > lo && slots[i].cx() < hi && sameRow(slots[i], slots[from]))) row.push_back(i);
    std::stable_sort(row.begin(), row.end(), [&](std::size_t a, std::size_t b) { return slots[a].cx() < slots[b].cx(); });
    if (row.front() != from) std::reverse(row.begin(), row.end());  // now from ... to
    if (row.front() != from || row.back() != to) return out;        // exactly the same center: cannot happen without overlap
    for (std::size_t k = 1; k < row.size(); ++k) put(row[k], row[k - 1]);
    put(from, to);
    return out;
}

Rect quickLookRect(const Rect& area, const Rect& real, double padding, double labelHeight) {
    const double w = std::max(1.0, area.w - 2 * padding), h = std::max(1.0, area.h - 2 * padding - labelHeight);
    const double s = std::min({1.0, w / std::max(1.0, real.w), h / std::max(1.0, real.h)});
    return {area.cx() - real.w * s / 2, area.y + padding + (h - real.h * s) / 2, real.w * s, real.h * s};
}

Rect dragRect(const Rect& slot, double grabX, double grabY, double x, double y, const Rect& band, const Rect& tile) {
    if (x < band.x || x >= band.right()) return {x - grabX * slot.w, y - grabY * slot.h, slot.w, slot.h};  // another monitor, or no strip
    const double t = std::clamp((band.bottom() + band.h - y) / std::max(1.0, band.h), 0.0, 1.0);
    const double small = std::min({1.0, 0.8 * tile.w / std::max(1.0, slot.w), 0.8 * tile.h / std::max(1.0, slot.h)});
    const double s = 1.0 + (small - 1.0) * t, w = slot.w * s, h = slot.h * s;
    return {x - grabX * w, y - grabY * h, w, h};
}

StripLayout layoutStrip(const Rect& monitor, int count, double aspect, bool showPlus, const StripParams& p) {
    StripLayout out;
    const double h = std::clamp(monitor.h * p.heightFraction, p.minHeight, p.maxHeight);
    out.band = {monitor.x, monitor.y, monitor.w, h};
    if (count <= 0 || aspect <= 0) return out;
    double tileH = h - 2 * p.padding - p.nameHeight;
    double tileW = tileH * aspect;
    const double plusW = showPlus ? tileH * 0.6 : 0.0;
    const int items = count + (showPlus ? 1 : 0);
    double total = count * tileW + plusW + p.gap * (items - 1);
    const double maxW = monitor.w - 2 * p.padding;
    if (total > maxW) {  // too many desktops: shrink tiles to fit, keep the gaps
        const double k = (maxW - p.gap * (items - 1)) / (total - p.gap * (items - 1));
        tileW *= k;
        tileH *= k;
        total = maxW;
    }
    double x = monitor.cx() - total / 2;
    const double y = monitor.y + p.padding;
    for (int i = 0; i < count; ++i) {
        out.tiles.push_back({x, y, tileW, tileH});
        if (count >= 2) out.closes.push_back({x - p.closeSize / 2, y - p.closeSize / 2, p.closeSize, p.closeSize});
        x += tileW + p.gap;
    }
    if (showPlus) out.plus = {x, y, tileH * 0.6, tileH};
    return out;
}

int navigate(const std::vector<Rect>& rects, int current, NavDir dir) {
    if (rects.empty()) return -1;
    if (current < 0 || current >= int(rects.size())) {
        // Nothing selected yet: start at the top-left card.
        int best = 0;
        for (int i = 1; i < int(rects.size()); ++i) {
            const Rect &a = rects[i], &b = rects[best];
            if (a.cy() < b.cy() - 1 || (std::abs(a.cy() - b.cy()) <= 1 && a.cx() < b.cx())) best = i;
        }
        return best;
    }
    const Rect& c = rects[current];
    int best = current;
    double bestScore = 1e300;
    for (int i = 0; i < int(rects.size()); ++i) {
        if (i == current) continue;
        const double dx = rects[i].cx() - c.cx(), dy = rects[i].cy() - c.cy();
        double along = 0, across = 0;
        switch (dir) {
        case NavDir::Left: along = -dx; across = dy; break;
        case NavDir::Right: along = dx; across = dy; break;
        case NavDir::Up: along = -dy; across = dx; break;
        case NavDir::Down: along = dy; across = dx; break;
        }
        if (along <= 1.0) continue;  // not in that direction
        // Prefer straight ahead: sideways distance counts double.
        const double score = along + 2.0 * std::abs(across);
        if (score < bestScore) { bestScore = score; best = i; }
    }
    return best;
}

}  // namespace mc
