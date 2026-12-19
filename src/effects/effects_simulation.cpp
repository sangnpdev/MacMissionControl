#include "effects/effects_simulation.h"

#include <algorithm>
#include <cmath>

namespace mc::effects {

namespace {

constexpr double kPi = 3.14159265358979323846;

// Distinct botanical color palettes (E02 Golden Mai != E03 Peach Blossom != E04 Sakura).
constexpr std::uint32_t kGoldenMaiColors[] = {0xFFF2A6, 0xFFE45C, 0xFFD329, 0xEAB308, 0xF59E0B};
constexpr std::uint32_t kPeachBlossomColors[] = {0xF472B6, 0xFB7185, 0xEC4899, 0xFDA4AF, 0xE11D48};
constexpr std::uint32_t kSakuraColors[] = {0xFFF1F5, 0xFFE4EC, 0xFFC8DD, 0xFFB3C6, 0xF9A8D4};
constexpr std::uint32_t kAutumnColors[] = {0xD97706, 0xEA580C, 0xDC2626, 0xCA8A04, 0xB45309};
constexpr std::uint32_t kConfettiColors[] = {0xF59E0B, 0xEF4444, 0x10B981, 0x3B82F6, 0xEC4899, 0xFACC15};
constexpr std::uint32_t kBalloonColors[] = {0xEF4444, 0x3B82F6, 0xF59E0B, 0x10B981, 0xA855F7, 0xEC4899};

double coherentNoise(double x, double y, double t, std::uint32_t seed) {
    const double s = double(seed & 1023u) * 0.017;
    return std::sin(x * 0.006 + t * 0.9 + s) * 0.55 + std::cos(y * 0.008 - t * 0.7 + s * 1.7) * 0.45;
}

double wrapAngle(double a) {
    while (a > kPi) a -= 2.0 * kPi;
    while (a < -kPi) a += 2.0 * kPi;
    return a;
}

const WindowGeom* findWindow(const SceneSnapshot& snap, SurfaceId id) {
    for (const auto& w : snap.windows)
        if (w.id == id) return &w;
    return nullptr;
}

// Light flat things that drift down, play with the pointer and settle on ledges piece by piece (petals, leaves, and
// the falling Event Theme items of E49).
bool isBotanical(SpriteKind k) {
    switch (k) {
    case SpriteKind::GoldenMaiWhole: case SpriteKind::GoldenMaiPetal: case SpriteKind::PeachBlossomWhole:
    case SpriteKind::PeachBlossomPetal: case SpriteKind::SakuraPetal: case SpriteKind::AutumnLeaf: case SpriteKind::RosePetal:
    case SpriteKind::LuckyEnvelope: case SpriteKind::LotusPetal: case SpriteKind::BambooLeaf: case SpriteKind::Clover:
    case SpriteKind::GoldCoin: case SpriteKind::GoldStar: case SpriteKind::WhiteFeather: case SpriteKind::TulipPetal:
    case SpriteKind::MarigoldPetal: case SpriteKind::Candy: case SpriteKind::PaperLetter: case SpriteKind::WhiteChocolate:
    case SpriteKind::GraduationCap: case SpriteKind::PixelCoin:
        return true;
    default:
        return false;
    }
}

// Height of the snow on a bank at a local x, in px (0 off the bank).
double bankHeightAt(const SnowBankState& b, double localX) {
    const int i = int(std::floor(localX / b.binWidthPx));
    if (i < 0 || i >= int(b.mass.size())) return 0.0;
    return std::min(double(b.mass[i]) * double(b.roughSeed[i]), b.maxDepthPx);
}

}  // namespace

std::vector<Rect> layeringHoles(const SceneSnapshot& snap, WindowLayering mode) {
    std::vector<Rect> holes;
    if (mode == WindowLayering::OverWindows) return holes;
    for (const auto& w : snap.windows) {
        if (w.minimized || w.bounds.empty()) continue;
        if (mode == WindowLayering::BehindWindows || (w.focused && !w.isTaskbar)) holes.push_back(w.bounds);
    }
    return holes;
}

std::vector<Rect> visibleRegionRects(const Rect& area, const std::vector<Rect>& holes) {
    std::vector<Rect> out;
    if (area.empty()) return out;
    std::vector<double> ys{area.y, area.bottom()};
    for (const auto& h : holes) {
        if (h.empty() || !h.intersects(area)) continue;
        ys.push_back(std::clamp(h.y, area.y, area.bottom()));
        ys.push_back(std::clamp(h.bottom(), area.y, area.bottom()));
    }
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    std::vector<Span1D> prev;
    std::size_t prevFirst = 0;
    for (std::size_t i = 0; i + 1 < ys.size(); ++i) {
        const double y0 = ys[i], y1 = ys[i + 1];
        if (y1 <= y0) continue;
        std::vector<Span1D> blockers;
        for (const auto& h : holes)
            if (!h.empty() && h.y < y1 && h.bottom() > y0) blockers.push_back({h.x, h.right()});
        const auto spans = subtractIntervals(area.x, area.right(), blockers);
        const bool same = !out.empty() && spans.size() == prev.size() &&
                          std::equal(spans.begin(), spans.end(), prev.begin(),
                                     [](const Span1D& a, const Span1D& b) { return a.a == b.a && a.b == b.b; });
        if (same) {
            for (std::size_t k = prevFirst; k < out.size(); ++k) out[k].h = y1 - out[k].y;  // extend the band down
            continue;
        }
        prevFirst = out.size();
        for (const auto& sp : spans) out.push_back({sp.a, y0, sp.b - sp.a, y1 - y0});
        prev = spans;
    }
    return out;
}

int spriteVariantCount(SpriteKind k) {
    switch (k) {
    case SpriteKind::Snowflake:
    case SpriteKind::GoldenMaiWhole:
    case SpriteKind::GoldenMaiPetal:
    case SpriteKind::PeachBlossomWhole:
    case SpriteKind::PeachBlossomPetal:
    case SpriteKind::RosePetal:
    case SpriteKind::Candy:
    case SpriteKind::WishStrip:
    case SpriteKind::EasterEgg:
    case SpriteKind::PixelCritter:
    case SpriteKind::GiftBox:
    case SpriteKind::Ornament:
    case SpriteKind::BalloonSprite: return 3;
    case SpriteKind::SakuraPetal:
    case SpriteKind::AutumnLeaf:
    case SpriteKind::Moon: return 4;
    case SpriteKind::Butterfly:
    case SpriteKind::SkyLantern:
    case SpriteKind::WaterLantern: return 2;
    case SpriteKind::Planet: return 8;
    default: return 1;
    }
}

// ---------- PerformancePolicy ----------

void PerformancePolicy::configure(QualityLevel userQuality, int userFpsCap, bool batterySaver) {
    userQuality_ = userQuality;
    userFpsCap_ = isSupportedFpsCap(userFpsCap) ? userFpsCap : 60;
    batterySaver_ = batterySaver;
    if (batterySaver_) {
        effective_ = QualityLevel::Low;
        fpsCap_ = 30;
    } else if (userQuality_ != QualityLevel::Auto) {
        effective_ = userQuality_;
        fpsCap_ = userFpsCap_;
    } else {
        fpsCap_ = userFpsCap_;
    }
}

void PerformancePolicy::recordFrameCostMs(double totalMs) {
    if (batterySaver_ || userQuality_ != QualityLevel::Auto) return;
    const double budget = 1000.0 / double(std::max(30, fpsCap_));
    if (totalMs > budget * 0.65) {
        ++highPressureFrames_;
        lowPressureFrames_ = 0;
        if (highPressureFrames_ >= 45) {
            highPressureFrames_ = 0;
            if (effective_ == QualityLevel::High) effective_ = QualityLevel::Balanced;
            else if (effective_ == QualityLevel::Balanced) effective_ = QualityLevel::Low;
            else if (fpsCap_ > 30) fpsCap_ = 30;
        }
    } else if (totalMs < budget * 0.30) {
        ++lowPressureFrames_;
        highPressureFrames_ = 0;
        if (lowPressureFrames_ >= 180) {
            lowPressureFrames_ = 0;
            if (fpsCap_ < userFpsCap_) fpsCap_ = std::min(userFpsCap_, fpsCap_ * 2);
            else if (effective_ == QualityLevel::Low) effective_ = QualityLevel::Balanced;
            else if (effective_ == QualityLevel::Balanced) effective_ = QualityLevel::High;
        }
    }
}

double PerformancePolicy::spawnScale() const {
    switch (effective_) {
    case QualityLevel::High: return 1.0;
    case QualityLevel::Balanced: return 0.72;
    case QualityLevel::Low: return 0.40;
    case QualityLevel::Auto: return 0.72;
    }
    return 0.72;
}

int PerformancePolicy::globalParticleCap() const {
    switch (effective_) {
    case QualityLevel::High: return kHardMaxParticlesGlobal;
    case QualityLevel::Balanced: return 2048;
    case QualityLevel::Low: return 768;
    case QualityLevel::Auto: return 2048;
    }
    return 2048;
}

// ---------- EffectsSimulation ----------

EffectsSimulation::EffectsSimulation(std::uint32_t seed) : rng_(seed ? seed : 0x5EED1234u) {
    particles_.resize(kHardMaxParticlesGlobal);
}

double EffectsSimulation::rand01() {
    std::uint32_t x = rng_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_ = x;
    return double(x & 0x00FFFFFFu) / double(0x01000000u);
}

double EffectsSimulation::randRange(double lo, double hi) { return lo + (hi - lo) * rand01(); }

void EffectsSimulation::resetAll() {
    for (auto& p : particles_) p.active = false;
    activeParticleCount_ = 0;
    clearRuntimeDeposits();
    entities_.clear();
    motionOutlines_.clear();
    ripples_.clear();
    cursorTrail_.clear();
    prevWindows_.clear();
    spawnAccum_.clear();
    cursorPrevValid_ = false;
    cursorVx_ = cursorVy_ = cursorStillSec_ = 0.0;
    ambient_ = {};
    accumulator_ = 0.0;
    lastSceneRev_ = 0;
}

void EffectsSimulation::clearRuntimeDeposits() {
    snowBanks_.clear();
    discreteDeposits_.clear();
    waterDroplets_.clear();
    snowballs_.clear();
    groundWater_.clear();
    waterRipples_.clear();
    frostSurfaces_.clear();
}

void EffectsSimulation::setEffectiveLayers(const std::vector<EffectLayerConfig>& layers, bool reduceMotion, bool allowPoc) {
    reduceMotion_ = reduceMotion;
    allowPoc_ = allowPoc;
    layers_.clear();
    for (const auto& l : layers) {
        if (!l.enabled) continue;
        const auto& desc = descriptorOf(l.effectId);
        if ((desc.caps & CapPocProxy) && !allowPoc_) continue;
        EffectLayerConfig clean = l;
        clampParams(clean.params);
        if (reduceMotion_) clean.params.flashOptIn = false;  // M-11 unconditional
        layers_.push_back(std::move(clean));
    }
}

bool EffectsSimulation::layerActive(EffectId id, const EffectLayerConfig** out) const {
    for (const auto& l : layers_) {
        if (l.effectId == id && l.enabled) {
            if (out) *out = &l;
            return true;
        }
    }
    return false;
}

Particle* EffectsSimulation::allocParticle(int globalCap) {
    const int cap = std::clamp(globalCap, 0, kHardMaxParticlesGlobal);
    if (activeParticleCount_ >= cap) {
        ++droppedSpawns_;
        return nullptr;
    }
    for (int k = 0; k < cap; ++k) {
        const int i = (allocHint_ + k) % cap;
        if (!particles_[i].active) {
            allocHint_ = (i + 1) % cap;
            particles_[i] = Particle{};
            particles_[i].active = true;
            particles_[i].seed = rng_;
            rand01();
            ++activeParticleCount_;
            return &particles_[i];
        }
    }
    ++droppedSpawns_;
    return nullptr;
}

int EffectsSimulation::perchedOnCursorCount() const {
    int n = 0;
    for (const auto& p : particles_) if (p.active && p.perched) ++n;
    return n;
}

int EffectsSimulation::activeDepositCount() const {
    return int(discreteDeposits_.size() + waterDroplets_.size() + frostSurfaces_.size() + snowballs_.size() +
               waterRipples_.size());
}

int EffectsSimulation::activeEntityCount() const {
    int n = 0;
    for (const auto& e : entities_) if (e.visible) ++n;
    return n;
}

int EffectsSimulation::snowBinCount() const {
    int n = 0;
    for (const auto& b : snowBanks_) n += int(b.mass.size());
    return n;
}

void EffectsSimulation::triggerCelebrationBurst(EffectId id, const SceneSnapshot* snap) {
    if (simTime_ - lastBurstTime_ < 1.5) return;  // Rate-limited burst (E29-AC, E32-AC)
    lastBurstTime_ = simTime_;
    std::vector<int> enabledMons;
    if (snap) {
        for (int mi = 0; mi < int(snap->monitors.size()); ++mi)
            if (snap->monitors[mi].enabled && !snap->monitors[mi].bounds.empty()) enabledMons.push_back(mi);
    }
    const int budget = 80;
    for (int i = 0; i < budget; ++i) {
        Particle* p = allocParticle(kHardMaxParticlesGlobal);
        if (!p) break;
        int mi = 0;
        Rect mb{0.0, 0.0, 1920.0, 1080.0};
        double d = 1.0;
        if (!enabledMons.empty()) {
            mi = enabledMons[std::size_t(i) % enabledMons.size()];
            mb = snap->monitors[mi].bounds;
            d = snap->monitors[mi].dpiScale;
        }
        p->owner = id;
        p->monitorIndex = mi;
        p->sprite = (i % 5 == 0) ? SpriteKind::StarPoint : SpriteKind::Confetti;
        p->variant = std::uint8_t(i % 4);
        p->x = randRange(mb.x + mb.w * 0.08, mb.right() - mb.w * 0.08);
        p->y = randRange(mb.y + mb.h * 0.04, mb.y + mb.h * 0.28);
        p->prevX = p->x;
        p->prevY = p->y;
        p->vx = randRange(-180.0, 180.0) * d;
        p->vy = randRange(-220.0, -40.0) * d;
        p->omega = randRange(-7.0, 7.0);
        p->sizePx = randRange(7.0, 14.0) * d;
        p->opacity = 0.92;
        p->glow = p->sprite == SpriteKind::StarPoint ? 0.65 : 0.1;
        p->lifetime = randRange(2.4, 4.5);
        p->colorRgb = kConfettiColors[i % 6];
    }
}

void EffectsSimulation::notifyDesktopSwitch(int direction) {
    if (layerActive(EffectId::E41_WorkspaceTransition)) {
        ambient_.workspaceVeil = 1.0;
        ambient_.workspaceDir = direction >= 0 ? 1 : -1;
    }
    // Strict virtual desktop isolation (COL-04, SUR-05, T12): clear stale non-current desktop state.
    clearRuntimeDeposits();
    motionOutlines_.clear();
}

void EffectsSimulation::spawnDissolveBurst(const Rect& bounds, int monitorIndex, float dpiScale, const EffectParams& pr) {
    if (bounds.empty()) return;
    const int count = std::clamp(int(std::lround(28 + 44 * pr.density)), 8, 72);
    for (int i = 0; i < count; ++i) {
        Particle* p = allocParticle(kHardMaxParticlesGlobal);
        if (!p) break;
        p->owner = EffectId::E36_ParticleDissolve;
        p->sprite = SpriteKind::DissolveSpark;
        p->monitorIndex = monitorIndex;
        // Abstract particles along and inside the last known geometry outline (ZERO pixel capture, M-15).
        const double edge = rand01();
        if (edge < 0.25) { p->x = randRange(bounds.x, bounds.right()); p->y = bounds.y; }
        else if (edge < 0.50) { p->x = randRange(bounds.x, bounds.right()); p->y = bounds.bottom(); }
        else if (edge < 0.75) { p->x = bounds.x; p->y = randRange(bounds.y, bounds.bottom()); }
        else { p->x = bounds.right(); p->y = randRange(bounds.y, bounds.bottom()); }
        p->prevX = p->x;
        p->prevY = p->y;
        const double dx = p->x - bounds.cx(), dy = p->y - bounds.cy();
        const double len = std::max(1.0, std::hypot(dx, dy));
        const double spd = randRange(45.0, 160.0) * dpiScale * pr.speed;
        p->vx = (dx / len) * spd + randRange(-25.0, 25.0);
        p->vy = (dy / len) * spd - randRange(10.0, 45.0);
        p->sizePx = randRange(3.5, 7.5) * dpiScale * pr.size;
        p->opacity = pr.opacity;
        p->glow = pr.glow;
        p->lifetime = randRange(0.35, 0.75);
        p->colorRgb = pr.tintRgb ? pr.tintRgb : 0x60A5FA;
    }
}

void EffectsSimulation::syncSceneChanges(const SceneSnapshot& snap) {
    if (!snap.desktopValid) {
        clearRuntimeDeposits();
        return;
    }
    if (lastDesktopToken_ != 0 && snap.desktopToken != lastDesktopToken_) {
        notifyDesktopSwitch(1);
    }
    lastDesktopToken_ = snap.desktopToken;

    if (snap.revision == lastSceneRev_) return;
    lastSceneRev_ = snap.revision;

    // Determine whether taskbar accumulation is requested by any active layer.
    bool includeTaskbar = false;
    double maxFootprintDip = 12.0;
    for (const auto& l : layers_) {
        if (l.params.taskbarAccumulation) includeTaskbar = true;
        maxFootprintDip = std::max(maxFootprintDip, l.params.maxDepthDip);
    }
    collision_.rebuild(snap, includeTaskbar, maxFootprintDip);

    const EffectLayerConfig* trailLayer = nullptr;
    const EffectLayerConfig* rippleLayer = nullptr;
    const EffectLayerConfig* dissolveLayer = nullptr;
    const EffectLayerConfig* snapLayer = nullptr;
    const EffectLayerConfig* elasticLayer = nullptr;
    const EffectLayerConfig* springLayer = nullptr;
    const EffectLayerConfig* resizeLayer = nullptr;
    layerActive(EffectId::E33_WindowTrail, &trailLayer);
    layerActive(EffectId::E35_WindowRipple, &rippleLayer);
    layerActive(EffectId::E36_ParticleDissolve, &dissolveLayer);
    layerActive(EffectId::E37_MagneticSnap, &snapLayer);
    layerActive(EffectId::E38_ElasticWindow, &elasticLayer);
    layerActive(EffectId::E39_SpringAnimation, &springLayer);
    layerActive(EffectId::E40_SmoothResize, &resizeLayer);

    // Compare against previous window states for Window Motion effects (E33, E35, E36, E37, E38-E40).
    for (const auto& w : snap.windows) {
        if (w.isTaskbar || w.isExcluded || w.isOccluderOnly) continue;
        auto it = prevWindows_.find(w.id);
        if (it != prevWindows_.end()) {
            const auto& prev = it->second;
            if (!w.minimized && !prev.minimized) {
                const double speed = std::hypot(w.vx, w.vy);
                const double movedDist = std::hypot(w.bounds.x - prev.bounds.x, w.bounds.y - prev.bounds.y);
                const bool resized = std::abs(w.bounds.w - prev.bounds.w) > 3.0 || std::abs(w.bounds.h - prev.bounds.h) > 3.0;

                // E33 Window Trail: geometry-only fading outline ring buffer on rapid moves.
                if (trailLayer && !reduceMotion_ && speed > 180.0 * w.dpiScale && movedDist > 6.0 && motionOutlines_.size() < 48) {
                    motionOutlines_.push_back({EffectId::E33_WindowTrail, prev.bounds, w.zOrder, w.dpiScale,
                                               trailLayer->params.opacity * 0.55, 8.0, 2.0,
                                               trailLayer->params.tintRgb ? trailLayer->params.tintRgb : 0x38BDF8, 0.0, 0.28});
                }
                // E38 Elastic Window POC Proxy: subtle elastic outer frame proportional to drag acceleration.
                if (elasticLayer && !reduceMotion_ && speed > 120.0 * w.dpiScale && motionOutlines_.size() < 48) {
                    const double stretchX = std::clamp(w.vx * 0.015, -18.0 * w.dpiScale, 18.0 * w.dpiScale);
                    const double stretchY = std::clamp(w.vy * 0.015, -14.0 * w.dpiScale, 14.0 * w.dpiScale);
                    Rect elastic = w.bounds;
                    elastic.x -= stretchX * 0.5;
                    elastic.w += std::abs(stretchX);
                    elastic.y -= stretchY * 0.5;
                    elastic.h += std::abs(stretchY);
                    motionOutlines_.push_back({EffectId::E38_ElasticWindow, elastic, w.zOrder, w.dpiScale,
                                               elasticLayer->params.opacity * 0.45, 10.0, 2.0, 0xA855F7, 0.0, 0.14});
                }
                // E39 Spring Animation POC Proxy: soft spring guide on fast move/snap.
                if (springLayer && !reduceMotion_ && movedDist > 24.0 && motionOutlines_.size() < 48) {
                    motionOutlines_.push_back({EffectId::E39_SpringAnimation, lerp(prev.bounds, w.bounds, 0.5), w.zOrder, w.dpiScale,
                                               springLayer->params.opacity * 0.45, 9.0, 2.0, 0x22D3EE, 0.0, 0.22});
                }
                // E40 Smooth Resize POC Proxy: damped edge guide while resizing.
                if (resizeLayer && !reduceMotion_ && resized && motionOutlines_.size() < 48) {
                    motionOutlines_.push_back({EffectId::E40_SmoothResize, w.bounds, w.zOrder, w.dpiScale,
                                               resizeLayer->params.opacity * 0.55, 8.0, 2.5, 0x34D399, 0.0, 0.18});
                }
                // E37 Magnetic Snap: detect confirmed snap to monitor work-area edge/half.
                if (snapLayer && !reduceMotion_ && (movedDist > 16.0 || resized) &&
                    w.monitorIndex >= 0 && w.monitorIndex < int(snap.monitors.size())) {
                    const Rect& wa = snap.monitors[w.monitorIndex].workArea;
                    const bool nearLeft = std::abs(w.bounds.x - wa.x) <= 4.0 * w.dpiScale;
                    const bool nearRight = std::abs(w.bounds.right() - wa.right()) <= 4.0 * w.dpiScale;
                    const bool nearTop = std::abs(w.bounds.y - wa.y) <= 4.0 * w.dpiScale;
                    const bool halfHeight = std::abs(w.bounds.h - wa.h) <= 8.0 * w.dpiScale || std::abs(w.bounds.h - wa.h * 0.5) <= 8.0 * w.dpiScale;
                    if ((nearLeft || nearRight) && nearTop && halfHeight && motionOutlines_.size() < 48) {
                        motionOutlines_.push_back({EffectId::E37_MagneticSnap, w.bounds, w.zOrder, w.dpiScale,
                                                   snapLayer->params.opacity, 8.0, 3.5,
                                                   snapLayer->params.tintRgb ? snapLayer->params.tintRgb : 0x60A5FA, 0.0, 0.35});
                    }
                }
            }
            // E35 Window Ripple on newly focused eligible window.
            if (rippleLayer && !reduceMotion_ && w.focused && !prev.focused && !w.minimized && ripples_.size() < 16) {
                ripples_.push_back({EffectId::E35_WindowRipple, w.bounds.cx(), w.bounds.y + 18.0 * w.dpiScale,
                                    14.0 * w.dpiScale, 90.0 * w.dpiScale * rippleLayer->params.size,
                                    rippleLayer->params.opacity,
                                    rippleLayer->params.tintRgb ? rippleLayer->params.tintRgb : 0x38BDF8, 0.0, 0.42});
            }
            // E36 Particle Dissolve on minimize.
            if (dissolveLayer && !reduceMotion_ && w.minimized && !prev.minimized) {
                spawnDissolveBurst(prev.bounds, prev.monitorIndex, prev.dpiScale, dissolveLayer->params);
            }
            it->second = {w.bounds, w.monitorIndex, w.dpiScale, w.minimized, w.focused, snap.revision};
        } else {
            prevWindows_[w.id] = {w.bounds, w.monitorIndex, w.dpiScale, w.minimized, w.focused, snap.revision};
        }
    }

    // Closed/destroyed windows: trigger E36 Particle Dissolve if enabled, and remove stale PrevWinState.
    for (auto it = prevWindows_.begin(); it != prevWindows_.end();) {
        if (it->second.lastSeenRev != snap.revision) {
            if (dissolveLayer && !reduceMotion_ && !it->second.minimized) {
                spawnDissolveBurst(it->second.bounds, it->second.monitorIndex, it->second.dpiScale, dissolveLayer->params);
            }
            it = prevWindows_.erase(it);
        } else {
            ++it;
        }
    }
}

void EffectsSimulation::depositSnow(const ExposedSegment& seg, double hitX, double massAmt, double maxDepthDip) {
    SnowBankState* bank = nullptr;
    for (auto& b : snowBanks_) {
        if (b.surface == seg.surface && b.monitorIndex == seg.monitorIndex) {
            bank = &b;
            break;
        }
    }
    if (!bank) {
        if (snowBanks_.size() >= 64) return;
        SnowBankState nb;
        nb.surface = seg.surface;
        nb.monitorIndex = seg.monitorIndex;
        nb.zOrder = seg.zOrder;
        nb.dpiScale = seg.dpiScale;
        nb.originX = seg.originX;
        nb.originY = seg.originY;
        nb.isTaskbar = seg.isTaskbar;
        nb.width = std::max({seg.end - seg.originX, seg.length(), seg.surfaceWidth});
        // Wide surfaces (the ground, ultrawide windows) get wider bins so the whole edge fits the bin cap.
        nb.binWidthPx = std::max({4.0, std::round(6.0 * seg.dpiScale), std::ceil(nb.width / kHardMaxSnowBinsPerSegment)});
        const int bins = std::clamp(int(std::ceil(nb.width / nb.binWidthPx)), 4, kHardMaxSnowBinsPerSegment);
        nb.mass.assign(std::size_t(bins), 0.0f);
        nb.roughSeed.resize(std::size_t(bins));
        for (int i = 0; i < bins; ++i) {
            const double wave = std::sin(double(i) * 0.43 + double(seg.surface.handle & 255u)) * 0.14 +
                                std::cos(double(i) * 0.91) * 0.08;
            nb.roughSeed[i] = float(1.0 + wave);
        }
        snowBanks_.push_back(std::move(nb));
        bank = &snowBanks_.back();
    }

    // The ground collects everything that misses the windows, so it holds a deeper layer.
    const double depthDip = seg.isGround ? std::min(kHardMaxSnowDepthDip, maxDepthDip * 1.6) : maxDepthDip;
    bank->maxDepthPx = std::clamp(depthDip, 2.0, kHardMaxSnowDepthDip) * seg.dpiScale;
    const double localX = hitX - bank->originX;
    const int idx = int(std::floor(localX / bank->binWidthPx));
    if (idx < 0 || idx >= int(bank->mass.size())) return;

    const float cap = float(bank->maxDepthPx);
    // Distribute mass to hit bin + adjacent bins for natural smooth snow mound (SUR-02).
    auto addBin = [&](int i, float amt) {
        if (i >= 0 && i < int(bank->mass.size())) bank->mass[i] = std::min(cap, bank->mass[i] + amt);
    };
    addBin(idx, float(massAmt * 0.62));
    addBin(idx - 1, float(massAmt * 0.19));
    addBin(idx + 1, float(massAmt * 0.19));

    // Bounded angle-of-repose relaxation so snow crests organically instead of spiky sawtooth.
    const float maxSlope = float(2.2 * bank->dpiScale);
    for (int i = std::max(0, idx - 2); i <= std::min(int(bank->mass.size()) - 2, idx + 2); ++i) {
        const float diff = bank->mass[i] - bank->mass[i + 1];
        if (std::abs(diff) > maxSlope) {
            const float transfer = (diff - (diff > 0 ? maxSlope : -maxSlope)) * 0.35f;
            bank->mass[i] -= transfer;
            bank->mass[i + 1] += transfer;
        }
    }
}

void EffectsSimulation::depositDiscrete(const ExposedSegment& seg, double hitX, const Particle& p) {
    if (int(discreteDeposits_.size()) >= kHardMaxDepositsGlobal) return;
    int perSurface = 0;
    for (const auto& d : discreteDeposits_)
        if (d.surface == seg.surface) ++perSurface;
    if (perSurface >= kHardMaxDiscreteDepositsPerSurface) return;

    DiscreteDeposit d;
    d.surface = seg.surface;
    d.owner = p.owner;
    d.sprite = p.sprite;
    d.variant = p.variant;
    d.monitorIndex = seg.monitorIndex;
    d.zOrder = seg.zOrder;
    d.dpiScale = seg.dpiScale;
    d.localX = hitX - seg.originX;
    // Slight natural vertical clustering variation (never a uniform flat strip, SUR-03).
    d.localY = -randRange(0.5, 4.5) * seg.dpiScale;
    d.sizePx = p.sizePx;
    // Lands lying on the ledge: any heading, seen from the side, so squashed vertically; the face it shows is lit.
    d.angle = p.angle;
    d.flatY = randRange(0.40, 0.62);
    d.shade = randRange(0.88, 1.0);
    d.opacity = p.opacity;
    d.maxAge = seg.isGround ? randRange(45.0, 90.0) : randRange(18.0, 42.0);
    d.adhesion = p.adhesion;
    d.colorRgb = p.colorRgb;
    discreteDeposits_.push_back(d);
}

void EffectsSimulation::depositWaterDroplet(const ExposedSegment& seg, double hitX, double dpiScale) {
    if (seg.isTaskbar || int(waterDroplets_.size()) >= 512) return;
    const double lx = hitX - seg.originX;
    const double mergeDist = 10.0 * dpiScale;
    for (auto& d : waterDroplets_) {
        if (d.surface == seg.surface && std::abs(d.localX - lx) < mergeDist && d.localY < 16.0 * dpiScale) {
            d.volume = std::min(6.0, d.volume + 0.85);  // Volume-conserving merge with cap (SUR-04)
            d.age *= 0.5;
            return;
        }
    }
    WaterDropletState d;
    d.surface = seg.surface;
    d.monitorIndex = seg.monitorIndex;
    d.zOrder = seg.zOrder;
    d.dpiScale = float(dpiScale);
    d.localX = lx;
    d.localY = 2.0 * dpiScale;
    d.volume = randRange(0.6, 1.3);
    d.vy = randRange(12.0, 28.0) * dpiScale;
    d.maxAge = randRange(7.0, 15.0);
    waterDroplets_.push_back(d);
}

void EffectsSimulation::spawnLayerParticles(const EffectLayerConfig& layer, double h, const SceneSnapshot& snap,
                                            const PerformancePolicy& perf, int& burstBudget) {
    const auto& pr = layer.params;
    if (pr.density <= 0.0 || snap.monitors.empty() || burstBudget <= 0) return;

    const double qScale = perf.spawnScale() * (reduceMotion_ ? 0.35 : 1.0);
    double baseRate = 0.0;  // particles/s per monitor at density=1
    switch (layer.effectId) {
    case EffectId::E01_WinterSnow: baseRate = 68.0; break;
    case EffectId::E02_GoldenMai: baseRate = 28.0; break;
    case EffectId::E03_PeachBlossom: baseRate = 28.0; break;
    case EffectId::E04_Sakura: baseRate = 34.0; break;
    case EffectId::E05_SummerBreeze: baseRate = 12.0; break;
    case EffectId::E06_AutumnLeaves: baseRate = 20.0; break;
    case EffectId::E07_Rain: baseRate = 165.0; break;
    case EffectId::E10_Thunderstorm: baseRate = 210.0; break;
    case EffectId::E11_Hail: baseRate = 75.0; break;
    case EffectId::E13_Fireflies: baseRate = 6.0; break;
    case EffectId::E14_Stardust: baseRate = 10.0; break;
    case EffectId::E16_Embers: baseRate = 24.0; break;
    case EffectId::E17_Bubbles: baseRate = 10.0; break;
    case EffectId::E18_Underwater: baseRate = 14.0; break;
    case EffectId::E19_MagicDust: baseRate = 22.0; break;
    case EffectId::E20_DigitalRain: baseRate = 48.0; break;
    case EffectId::E26_VietnameseTet: baseRate = 32.0; break;
    case EffectId::E27_MidAutumn: baseRate = 12.0; break;
    case EffectId::E28_Christmas: baseRate = 55.0; break;
    case EffectId::E29_NewYear: baseRate = 18.0; break;
    case EffectId::E30_Halloween: baseRate = 18.0; break;
    case EffectId::E31_ValentinesDay: baseRate = 24.0; break;
    case EffectId::E32_Birthday: baseRate = 16.0; break;
    default: spawnThemeParticles(layer, h, snap, perf, burstBudget); return;
    }
    if (layer.effectId == EffectId::E07_Rain && pr.style == std::uint8_t(RainStyle::LiquidGlass)) {
        spawnThemeParticles(layer, h, snap, perf, burstBudget);  // beads on the glass instead of falling streaks
        return;
    }

    int enabledMonitors = 0;
    for (const auto& m : snap.monitors) if (m.enabled) ++enabledMonitors;
    if (enabledMonitors == 0) return;

    double& acc = spawnAccum_[int(layer.effectId) * 256 + int(pr.style)];
    acc += baseRate * pr.density * qScale * double(enabledMonitors) * h;
    int toSpawn = int(std::floor(acc));
    acc -= double(toSpawn);
    if (toSpawn > burstBudget) {
        toSpawn = burstBudget;
        acc = 0.0;  // Discard surplus debt when throttled (PAR-02)
    }

    const int globalCap = perf.globalParticleCap();
    for (int i = 0; i < toSpawn && burstBudget > 0; ++i) {
        // Pick an enabled monitor uniformly.
        int pick = int(rand01() * enabledMonitors);
        int mi = 0;
        for (int m = 0; m < int(snap.monitors.size()); ++m) {
            if (!snap.monitors[m].enabled) continue;
            if (pick-- == 0) { mi = m; break; }
        }
        const auto& mon = snap.monitors[mi];
        const double d = mon.dpiScale;

        Particle* p = allocParticle(globalCap);
        if (!p) break;
        --burstBudget;
        p->owner = layer.effectId;
        p->monitorIndex = mi;
        p->opacity = pr.opacity;
        p->glow = pr.glow;
        p->adhesion = pr.adhesion;
        p->canCollide = pr.collision;
        p->canAccumulate = pr.accumulation;
        p->phase = randRange(0.0, 2.0 * kPi);

        // Spawn coordinates and material-specific parameters (PHY-02).
        const double topX = randRange(mon.bounds.x - 40.0 * d, mon.bounds.right() + 40.0 * d);
        const double topY = mon.bounds.y - randRange(4.0, 24.0) * d;

        switch (layer.effectId) {
        case EffectId::E01_WinterSnow:
        case EffectId::E28_Christmas: {
            const bool foreground = rand01() < 0.45;
            p->sprite = SpriteKind::Snowflake;
            p->variant = std::uint8_t(rand01() * 3.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-18.0, 18.0) * d;
            p->vy = randRange(36.0, 92.0) * d * pr.speed;
            p->omega = randRange(-1.2, 1.2);
            p->sizePx = randRange(4.0, 11.5) * d * pr.size * (foreground ? 1.12 : 0.94);
            p->lifetime = randRange(18.0, 32.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : 0xF8FAFC;
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E02_GoldenMai: {
            const bool foreground = rand01() < 0.65;
            const bool whole = rand01() < pr.petalRatio;
            p->sprite = whole ? SpriteKind::GoldenMaiWhole : SpriteKind::GoldenMaiPetal;
            p->variant = std::uint8_t(rand01() * 3.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-26.0, 26.0) * d;
            p->vy = (whole ? randRange(52.0, 96.0) : randRange(34.0, 68.0)) * d * pr.speed;
            p->omega = whole ? randRange(-2.2, 2.2) : randRange(-4.2, 4.2);
            p->sizePx = (whole ? randRange(15.0, 24.0) : randRange(9.0, 15.0)) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(18.0, 32.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kGoldenMaiColors[int(rand01() * 5.0) % 5];
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E03_PeachBlossom: {
            const bool foreground = rand01() < 0.65;
            const bool whole = rand01() < pr.petalRatio;
            p->sprite = whole ? SpriteKind::PeachBlossomWhole : SpriteKind::PeachBlossomPetal;
            p->variant = std::uint8_t(rand01() * 3.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-32.0, 32.0) * d;
            p->vy = (whole ? randRange(44.0, 82.0) : randRange(30.0, 58.0)) * d * pr.speed;
            p->omega = randRange(-3.2, 3.2);
            p->sizePx = (whole ? randRange(14.0, 22.0) : randRange(8.5, 14.0)) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(18.0, 32.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kPeachBlossomColors[int(rand01() * 5.0) % 5];
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E04_Sakura: {
            const bool foreground = rand01() < 0.65;
            p->sprite = SpriteKind::SakuraPetal;
            p->variant = std::uint8_t(rand01() * 4.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-40.0, 40.0) * d;
            p->vy = randRange(28.0, 62.0) * d * pr.speed;
            p->omega = randRange(-4.8, 4.8);
            p->sizePx = randRange(9.0, 16.0) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(18.0, 32.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kSakuraColors[int(rand01() * 5.0) % 5];
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E26_VietnameseTet: {
            // Composes distinct E02 Golden Mai & E03 Peach Blossom according to petalRatio (mai vs dao mix).
            const bool foreground = rand01() < 0.65;
            const bool isMai = rand01() < pr.petalRatio;
            const bool whole = rand01() < 0.50;
            p->sprite = isMai ? (whole ? SpriteKind::GoldenMaiWhole : SpriteKind::GoldenMaiPetal)
                              : (whole ? SpriteKind::PeachBlossomWhole : SpriteKind::PeachBlossomPetal);
            p->variant = std::uint8_t(rand01() * 3.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-28.0, 28.0) * d;
            p->vy = randRange(36.0, 84.0) * d * pr.speed;
            p->omega = randRange(-3.5, 3.5);
            p->sizePx = (whole ? randRange(15.0, 23.0) : randRange(9.0, 14.5)) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(18.0, 32.0);
            p->colorRgb = isMai ? kGoldenMaiColors[int(rand01() * 5.0) % 5]
                                : kPeachBlossomColors[int(rand01() * 5.0) % 5];
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E06_AutumnLeaves:
        case EffectId::E30_Halloween: {
            const bool foreground = rand01() < 0.62;
            p->sprite = SpriteKind::AutumnLeaf;
            p->variant = std::uint8_t(rand01() * 4.0);  // Maple, Oak, Ginkgo, Birch
            p->x = topX; p->y = topY;
            p->vx = randRange(-36.0, 36.0) * d;
            p->vy = randRange(50.0, 105.0) * d * pr.speed;
            p->omega = randRange(-3.8, 3.8);
            p->sizePx = randRange(15.0, 28.0) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(16.0, 28.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kAutumnColors[int(rand01() * 5.0) % 5];
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E05_SummerBreeze:
            p->sprite = SpriteKind::DustMote;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = randRange(mon.bounds.y, mon.bounds.bottom());
            p->vx = randRange(12.0, 38.0) * d * pr.speed;
            p->vy = randRange(-10.0, 14.0) * d;
            p->sizePx = randRange(3.0, 7.0) * d * pr.size;
            p->lifetime = randRange(6.0, 13.0);
            p->colorRgb = 0xFEF3C7;
            p->canCollide = false;
            p->canAccumulate = false;
            break;

        case EffectId::E07_Rain:
        case EffectId::E10_Thunderstorm: {
            const bool foreground = rand01() < 0.55;
            p->sprite = SpriteKind::RainStreak;
            p->x = topX; p->y = topY;
            p->vx = (pr.windDirection * 220.0 * pr.windStrength + randRange(-15.0, 15.0)) * d;
            p->vy = randRange(520.0, 820.0) * d * pr.speed;
            p->sizePx = randRange(14.0, 26.0) * d * pr.size;
            p->lifetime = 3.5;
            p->colorRgb = 0xBAE6FD;
            if (foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E11_Hail:
            p->sprite = SpriteKind::HailPellet;
            p->x = topX; p->y = topY;
            p->vx = randRange(-40.0, 40.0) * d;
            p->vy = randRange(460.0, 680.0) * d * pr.speed;
            p->sizePx = randRange(4.5, 8.0) * d * pr.size;
            p->lifetime = 4.5;
            p->bouncesLeft = 3;
            p->canAccumulate = false;
            p->sideCollide = true;
            p->colorRgb = 0xE2E8F0;
            break;

        case EffectId::E13_Fireflies:
            p->sprite = SpriteKind::Firefly;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = randRange(mon.bounds.y + mon.bounds.h * 0.2, mon.bounds.bottom() - 20.0 * d);
            p->vx = randRange(-22.0, 22.0) * d;
            p->vy = randRange(-16.0, 16.0) * d;
            p->sizePx = randRange(4.5, 9.5) * d * pr.size;
            p->lifetime = randRange(7.0, 15.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : 0xD9F99D;
            p->canCollide = false; p->canAccumulate = false;
            break;

        case EffectId::E14_Stardust:
        case EffectId::E27_MidAutumn: {
            const bool shooting = (layer.effectId == EffectId::E14_Stardust) && (rand01() < pr.shootingRatio) && !reduceMotion_;
            p->sprite = shooting ? SpriteKind::ShootingStar : SpriteKind::StarPoint;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = randRange(mon.bounds.y, mon.bounds.y + mon.bounds.h * (shooting ? 0.45 : 0.95));
            p->vx = shooting ? randRange(320.0, 560.0) * d : randRange(-6.0, 6.0) * d;
            p->vy = shooting ? randRange(120.0, 240.0) * d : randRange(-6.0, 6.0) * d;
            p->sizePx = (shooting ? randRange(24.0, 42.0) : randRange(2.5, 6.5)) * d * pr.size;
            p->lifetime = shooting ? randRange(0.7, 1.3) : randRange(6.0, 14.0);
            p->colorRgb = (layer.effectId == EffectId::E27_MidAutumn) ? 0xFDE68A : 0xF8FAFC;
            p->canCollide = false; p->canAccumulate = false;
            break;
        }

        case EffectId::E16_Embers:
            p->sprite = SpriteKind::Ember;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = mon.bounds.bottom() + randRange(2.0, 18.0) * d;
            p->vx = randRange(-25.0, 25.0) * d;
            p->vy = -randRange(55.0, 130.0) * d * pr.speed;
            p->sizePx = randRange(3.5, 8.0) * d * pr.size;
            p->lifetime = randRange(3.5, 8.5);
            p->colorRgb = (rand01() < 0.5) ? 0xF97316 : 0xFBBF24;
            p->canCollide = false; p->canAccumulate = false;
            break;

        case EffectId::E17_Bubbles:
        case EffectId::E18_Underwater:
            p->sprite = SpriteKind::Bubble;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = mon.bounds.bottom() + randRange(4.0, 24.0) * d;
            p->vx = randRange(-18.0, 18.0) * d;
            p->vy = -randRange(35.0, 82.0) * d * pr.speed;
            p->sizePx = randRange(10.0, 28.0) * d * pr.size;
            p->lifetime = randRange(9.0, 18.0);
            p->bouncesLeft = 2;
            p->sideCollide = true;
            p->canAccumulate = false;
            p->colorRgb = 0xA5F3FC;
            break;

        case EffectId::E19_MagicDust:
            p->sprite = SpriteKind::MagicMote;
            p->x = randRange(mon.bounds.x, mon.bounds.right());
            p->y = randRange(mon.bounds.y, mon.bounds.bottom());
            p->vx = randRange(-28.0, 28.0) * d;
            p->vy = randRange(-28.0, 28.0) * d;
            p->sizePx = randRange(4.0, 9.0) * d * pr.size;
            p->lifetime = randRange(4.0, 9.0);
            p->colorRgb = (rand01() < 0.5) ? 0xC084FC : 0x38BDF8;
            p->canCollide = false; p->canAccumulate = false;
            break;

        case EffectId::E20_DigitalRain: {
            p->sprite = SpriteKind::DigitalGlyph;
            if (pr.style == std::uint8_t(DigitalRainStyle::Terminal)) {
                // Lines of made-up code sliding sideways along fixed rows, amber or green like an old terminal.
                const double rowH = std::max(16.0, 20.0 * d * pr.size);
                const int rows = std::max(1, int(mon.bounds.h / rowH));
                p->x = mon.bounds.x - randRange(4.0, 40.0) * d;
                p->y = mon.bounds.y + (int(rand01() * rows) + 0.5) * rowH;
                p->vx = randRange(90.0, 170.0) * d * pr.speed;
                p->vy = 0.0;
                p->sizePx = rowH * 0.8;
                p->variant = std::uint8_t(rand01() * 36.0);
                p->lifetime = mon.bounds.w / std::max(1.0, p->vx) + 0.5;
                p->colorRgb = pr.tintRgb ? pr.tintRgb : (rand01() < 0.7 ? 0x4ADE80 : 0xFBBF24);
                p->canCollide = false; p->canAccumulate = false;
                break;
            }
            const double colW = std::max(14.0, 18.0 * d * pr.size);
            const int cols = std::max(1, int(mon.bounds.w / colW));
            p->x = mon.bounds.x + (int(rand01() * cols) + 0.5) * colW;
            p->y = mon.bounds.y - randRange(4.0, 30.0) * d;
            p->vx = 0.0;
            p->vy = randRange(120.0, 260.0) * d * pr.speed;
            p->sizePx = colW * 0.85;
            p->variant = std::uint8_t(rand01() * 36.0);  // Synthetic alphanumeric/symbol index (M-06)
            p->lifetime = randRange(3.5, 8.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : 0x22C55E;
            p->canCollide = false; p->canAccumulate = false;
            break;
        }

        case EffectId::E29_NewYear:
            p->sprite = SpriteKind::Confetti;
            p->variant = std::uint8_t(rand01() * 4.0);
            p->x = topX; p->y = topY;
            p->vx = randRange(-60.0, 60.0) * d;
            p->vy = randRange(65.0, 140.0) * d * pr.speed;
            p->omega = randRange(-6.0, 6.0);
            p->sizePx = randRange(7.0, 13.0) * d * pr.size;
            p->lifetime = randRange(5.0, 10.0);
            p->colorRgb = kConfettiColors[int(rand01() * 6.0) % 6];
            p->canAccumulate = false;
            break;

        case EffectId::E31_ValentinesDay: {
            const bool heart = rand01() < (1.0 - pr.petalRatio);
            const bool foreground = !heart && (rand01() < 0.65);
            p->sprite = heart ? SpriteKind::Heart : SpriteKind::RosePetal;
            p->variant = std::uint8_t(rand01() * 3.0);
            p->x = topX;
            p->y = heart ? mon.bounds.bottom() + 12.0 * d : topY;
            p->vx = randRange(-25.0, 25.0) * d;
            p->vy = (heart ? -randRange(34.0, 72.0) : randRange(36.0, 74.0)) * d * pr.speed;
            p->omega = randRange(-2.5, 2.5);
            p->sizePx = randRange(10.0, 18.0) * d * pr.size;
            p->lifetime = randRange(16.0, 28.0);
            p->colorRgb = heart ? 0xFB7185 : 0xE11D48;
            if (heart || foreground) { p->canCollide = false; p->canAccumulate = false; }
            break;
        }

        case EffectId::E32_Birthday: {
            const bool balloon = rand01() < 0.25;
            p->sprite = balloon ? SpriteKind::Balloon : SpriteKind::Confetti;
            p->variant = std::uint8_t(rand01() * 4.0);
            p->x = randRange(mon.bounds.x + 20.0 * d, mon.bounds.right() - 20.0 * d);
            p->y = balloon ? mon.bounds.bottom() + 26.0 * d : topY;
            p->vx = randRange(-30.0, 30.0) * d;
            p->vy = (balloon ? -randRange(42.0, 78.0) : randRange(65.0, 125.0)) * d * pr.speed;
            p->omega = balloon ? 0.0 : randRange(-5.5, 5.5);
            p->sizePx = (balloon ? randRange(24.0, 38.0) : randRange(7.0, 13.0)) * d * pr.size;
            p->lifetime = randRange(7.0, 16.0);
            p->colorRgb = balloon ? kBalloonColors[int(rand01() * 6.0) % 6] : kConfettiColors[int(rand01() * 6.0) % 6];
            p->canCollide = false; p->canAccumulate = false;
            break;
        }

        default:
            p->active = false;
            --activeParticleCount_;
            break;
        }
        if (!p->active) continue;
        // 3D tumble: each material turns over at its own pace (a loose petal about once a second, a whole blossom
        // or a heavy leaf slower); Reduce Motion keeps a slow turn instead of freezing them edge-on.
        double tumbleLo = 0.0, tumbleHi = 0.0;
        switch (p->sprite) {
        case SpriteKind::SakuraPetal: tumbleLo = 4.6; tumbleHi = 7.4; break;
        case SpriteKind::PeachBlossomPetal: tumbleLo = 4.0; tumbleHi = 6.4; break;
        case SpriteKind::GoldenMaiPetal: tumbleLo = 3.4; tumbleHi = 5.8; break;
        case SpriteKind::RosePetal: tumbleLo = 3.0; tumbleHi = 5.4; break;
        case SpriteKind::AutumnLeaf: tumbleLo = 2.2; tumbleHi = 4.2; break;
        case SpriteKind::GoldenMaiWhole:
        case SpriteKind::PeachBlossomWhole: tumbleLo = 1.4; tumbleHi = 3.0; break;
        default: break;
        }
        if (tumbleHi > 0.0) {
            p->tumble = randRange(-kPi, kPi);
            p->tumbleRate = randRange(tumbleLo, tumbleHi) * (rand01() < 0.5 ? -1.0 : 1.0) * (reduceMotion_ ? 0.35 : 1.0);
        }
        // Whatever misses the windows settles at the bottom of the screen (rain lands in the water there).
        if (isBotanical(p->sprite) || p->sprite == SpriteKind::Snowflake || p->sprite == SpriteKind::RainStreak)
            p->groundLand = pr.accumulation;
        // Shooting stars burst into sparks on the window they hit.
        if (p->sprite == SpriteKind::ShootingStar) p->canCollide = true;
        p->prevX = p->x;
        p->prevY = p->y;
    }
}

float EffectsSimulation::shedSnowMass(const SnowBankState& b, double x0, double x1, double yTop, float mass, double vx,
                                      double vy, int globalCap, int& budget) {
    if (mass <= 0.05f || budget <= 0) return 0.0f;
    const double d = b.dpiScale;
    const double ledge = yTop + double(mass);
    const int count = std::clamp(int(std::lround(double(mass) / (0.45 * 5.5 * d))), 1, 3);
    const float part = mass / float(count);
    float taken = 0.0f;
    for (int n = 0; n < count && budget > 0; ++n) {
        Particle* p = allocParticle(globalCap);
        if (!p) break;
        --budget;
        taken += part;
        p->owner = EffectId::E01_WinterSnow;
        p->sprite = SpriteKind::Snowflake;
        p->monitorIndex = b.monitorIndex;
        p->x = p->prevX = randRange(x0, x1);
        p->y = p->prevY = std::min(yTop + randRange(0.0, 1.0) * double(mass), ledge - 1.5 * d);
        p->vx = vx + randRange(-18.0, 18.0) * d;  // a little spread, so the band loosens as it goes
        p->vy = vy + randRange(-14.0, 14.0) * d;
        p->sizePx = std::clamp(double(part) / 0.45, 3.5 * d, 11.0 * d);  // lands back as the snow it was
        p->opacity = 0.95;
        p->lifetime = randRange(6.0, 10.0);
        p->fling = 2.5;
        p->canCollide = true;
        p->canAccumulate = true;
        p->groundLand = true;
        p->colorRgb = 0xF8FAFC;
    }
    if (taken > 0.0f) ++shedDeposits_;
    return taken;
}

void EffectsSimulation::shedDiscrete(const DiscreteDeposit& d, double x, double y, double vx, double vy, bool fling,
                                     int globalCap) {
    ++shedDeposits_;
    Particle* p = allocParticle(globalCap);
    if (!p) return;
    p->owner = d.owner;
    p->sprite = d.sprite;
    p->variant = d.variant;
    p->monitorIndex = d.monitorIndex;
    p->x = p->prevX = x;
    p->y = p->prevY = y;
    p->vx = vx;
    p->vy = vy;
    p->angle = d.angle;
    p->omega = randRange(-4.5, 4.5);
    p->tumble = randRange(-kPi, kPi);
    p->tumbleRate = randRange(2.5, 6.0) * (rand01() < 0.5 ? -1.0 : 1.0) * (reduceMotion_ ? 0.35 : 1.0);
    p->groundLand = true;
    p->sizePx = d.sizePx;
    p->opacity = d.opacity;
    p->lifetime = randRange(5.0, 11.0);
    p->adhesion = d.adhesion;
    p->fling = fling ? 0.7 : 0.0;
    p->canCollide = true;
    p->canAccumulate = true;
    p->colorRgb = d.colorRgb;
}

void EffectsSimulation::updateSurfaces(double h, const SceneSnapshot& snap, const PerformancePolicy& perf,
                                       const EphemeralCursorInput& cursor) {
    const EffectLayerConfig* snowLayer = nullptr;
    layerActive(EffectId::E01_WinterSnow, &snowLayer);
    if (!snowLayer) layerActive(EffectId::E28_Christmas, &snowLayer);
    const double snowMelt = snowLayer ? (0.05 + 1.6 * snowLayer->params.meltRate) : 1.2;
    const double snowAdhesion = snowLayer ? snowLayer->params.adhesion : 0.65;
    const bool snowCursor = snowLayer && snowLayer->params.cursorInteraction && cursor.valid && !reduceMotion_;
    const double cursorSpeed = std::hypot(cursorVx_, cursorVy_);

    const int globalCap = perf.globalParticleCap();
    WindowGeom groundGeom;

    // 1. Update SnowBanks. The layer rides its window and reacts to the window's push like loose snow: it holds on a
    // steady drag, slides along the ledge when the window starts or stops sharply (what runs off an end falls), and
    // when the window drops faster than the snow can follow, or brakes hard on the way up, the whole band leaves it
    // keeping its momentum and lands again on whatever ledge it meets, the same window included. A resize keeps what
    // still has support where it is on screen; a closed window drops its snow from where it was.
    int shedBudget = 420;  // clumps per step, all banks together
    for (auto it = snowBanks_.begin(); it != snowBanks_.end();) {
        auto& b = *it;
        const WindowGeom* w = resolveSurface(snap, b.surface, groundGeom);
        if (!w || w->isExcluded) {
            if (!w && b.visible && b.hasLast && !isGroundSurface(b.surface) && !reduceMotion_) {
                for (std::size_t i = 0; i < b.mass.size(); ++i) {
                    const double bx = b.originX + double(i) * b.binWidthPx;
                    shedSnowMass(b, bx, bx + b.binWidthPx, b.originY - b.mass[i], b.mass[i], 0.0, 0.0, globalCap, shedBudget);
                }
            }
            it = snowBanks_.erase(it);
            continue;
        }
        const bool wasVisible = b.visible;
        b.visible = !w->minimized && (!w->maximized || w->isTaskbar || w->bounds.y > 2.0);
        b.zOrder = w->zOrder;
        b.dpiScale = w->dpiScale;
        const double d = b.dpiScale;
        const bool movable = !isGroundSurface(b.surface) && !w->isTaskbar;

        const bool resizing = b.hasLast && std::abs(w->bounds.w - b.lastBounds.w) > 0.5;
        if (movable && resizing && !w->teleported)
            b.slideX -= w->bounds.x - b.lastBounds.x;  // a moved left edge: the rest stays where it is on screen

        float totalMass = 0.0f;
        for (float m : b.mass) totalMass += m;
        if (movable && b.visible && wasVisible && b.hasLast && !w->teleported && !reduceMotion_ && totalMass > 0.0f) {
            const double grip = (1800.0 + 1600.0 * snowAdhesion) * d;  // how firmly the layer is pressed on
            if (w->ay > grip * 0.9) {
                // The window falls away (or brakes going up) faster than the snow can follow: the band takes off.
                const double vx = (w->vx + b.slideV) * 0.92, vy = w->vy * 0.92;
                for (std::size_t i = 0; i < b.mass.size(); ++i) {
                    if (b.mass[i] <= 0.05f) continue;
                    const double bx = b.originX + double(i) * b.binWidthPx;
                    b.mass[i] -= shedSnowMass(b, bx, bx + b.binWidthPx, b.originY - b.mass[i], b.mass[i], vx, vy, globalCap, shedBudget);
                }
                b.slideV = 0.0;
            } else if (!resizing) {
                b.slideV = std::clamp(slideOnLedge(b.slideV, w->ax, grip - std::max(0.0, w->ay), 1.1, 0.8, h), -1100.0 * d, 1100.0 * d);
                b.slideX += b.slideV * h;
            }
        } else if (!movable || w->teleported || !b.visible) {
            b.slideV = 0.0;
        }

        // Whole bins the layer slid by: what passes an end of the ledge falls off it, moving as the layer did.
        const int binCount = int(b.mass.size());
        const int shift = int(std::floor(b.slideX / b.binWidthPx));
        if (shift != 0 && binCount > 0) {
            std::vector<float> moved(std::size_t(binCount), 0.0f);
            for (int i = 0; i < binCount; ++i) {
                if (b.mass[i] <= 0.0f) continue;
                const int j = i + shift;
                if (j >= 0 && j < binCount) {
                    moved[j] = b.mass[i];
                } else {
                    const double bx = w->bounds.x + double(j) * b.binWidthPx;
                    shedSnowMass(b, bx, bx + b.binWidthPx, w->bounds.y - b.mass[i], b.mass[i], resizing ? 0.0 : w->vx + b.slideV,
                                 std::min(w->vy, 0.0) + 20.0 * d, globalCap, shedBudget);
                }
            }
            b.mass.swap(moved);
            b.slideX -= double(shift) * b.binWidthPx;
        }
        b.originX = w->bounds.x + b.slideX;
        b.originY = w->bounds.y;

        // Resize policy (SUR-05): bins past the new width lose their support.
        const int targetBins = std::clamp(int(std::ceil(w->bounds.w / b.binWidthPx)), 4, kHardMaxSnowBinsPerSegment);
        if (targetBins != int(b.mass.size())) {
            const std::size_t oldSz = b.mass.size();
            for (std::size_t i = std::size_t(targetBins); i < oldSz; ++i) {
                if (b.mass[i] <= 0.05f || !movable || !b.visible) continue;
                const double bx = b.originX + double(i) * b.binWidthPx;
                shedSnowMass(b, bx, bx + b.binWidthPx, b.originY - b.mass[i], b.mass[i], 0.0, 20.0 * d, globalCap, shedBudget);
            }
            b.mass.resize(std::size_t(targetBins), 0.0f);
            b.roughSeed.resize(std::size_t(targetBins), 1.0f);
            for (std::size_t i = oldSz; i < b.roughSeed.size(); ++i)
                b.roughSeed[i] = float(1.0 + std::sin(double(i) * 0.43) * 0.14);
        }
        b.lastBounds = w->bounds;
        b.hasLast = true;

        totalMass = 0.0f;
        for (std::size_t i = 0; i < b.mass.size(); ++i) {
            if (b.mass[i] <= 0.0f) continue;
            // Gradual melt (no negative mass, SUR-02). The ground keeps its layer much longer than a window ledge.
            const double meltScale = (b.visible ? 1.0 : 2.5) * (isGroundSurface(b.surface) ? 0.3 : 1.0);
            b.mass[i] = std::max(0.0f, b.mass[i] - float(snowMelt * meltScale * b.dpiScale * h));
            totalMass += b.mass[i];
        }

        // A fast sweep of the pointer through the snow throws it up (a slow one rolls a snowball, see updateSnowballs).
        if (snowCursor && b.visible && cursorSpeed > 650.0 * b.dpiScale) {
            const double lx = cursor.x - b.originX;
            const int i = int(std::floor(lx / b.binWidthPx));
            const double crest = b.originY - bankHeightAt(b, lx);
            if (i >= 0 && i < int(b.mass.size()) && b.mass[i] > 1.0f && cursor.y > crest - 10.0 * b.dpiScale &&
                cursor.y < b.originY + 3.0 * b.dpiScale && !collision_.isOccludedForZ(cursor.x, crest, b.zOrder, snap)) {
                for (int k = i - 1; k <= i + 1; ++k) {
                    if (k < 0 || k >= int(b.mass.size()) || b.mass[k] <= 0.5f) continue;
                    const float lost = b.mass[k] * 0.55f;
                    b.mass[k] -= lost;
                    totalMass -= lost;
                    for (int n = 0; n < 2; ++n) {
                        Particle* p = allocParticle(globalCap);
                        if (!p) break;
                        p->owner = EffectId::E01_WinterSnow;
                        p->sprite = SpriteKind::Snowflake;
                        p->monitorIndex = b.monitorIndex;
                        p->x = p->prevX = b.originX + (double(k) + randRange(0.0, 1.0)) * b.binWidthPx;
                        p->y = p->prevY = b.originY - double(b.mass[k]) - randRange(1.0, 4.0) * b.dpiScale;
                        p->vx = std::clamp(cursorVx_ * 0.30, -420.0, 420.0) * randRange(0.6, 1.2);
                        p->vy = -randRange(90.0, 220.0) * b.dpiScale;
                        p->sizePx = randRange(4.0, 8.0) * b.dpiScale;
                        p->opacity = 0.92;
                        p->lifetime = randRange(4.0, 8.0);
                        p->canCollide = true;
                        p->canAccumulate = true;
                        p->groundLand = true;
                        p->colorRgb = 0xF8FAFC;
                    }
                }
            }
        }
        if (totalMass <= 0.01f && !snowLayer) it = snowBanks_.erase(it);
        else ++it;
    }

    // 2. Discrete Botanical & Leaf Deposits (E02, E03, E04, E06, E26, E30, E31): the same as the snow, piece by
    // piece, each gripping a little differently so a shaken window loses them over a moment, not all at once.
    for (auto it = discreteDeposits_.begin(); it != discreteDeposits_.end();) {
        auto& d = *it;
        const WindowGeom* w = resolveSurface(snap, d.surface, groundGeom);
        if (!w || w->isExcluded) {
            if (!w && d.visible && d.hasLast && !isGroundSurface(d.surface) && !reduceMotion_)
                shedDiscrete(d, d.lastWx + d.localX, d.lastWy + d.localY, 0.0, 0.0, false, globalCap);
            it = discreteDeposits_.erase(it);
            continue;
        }
        const bool wasVisible = d.visible;
        d.visible = !w->minimized;
        d.zOrder = w->zOrder;
        d.dpiScale = w->dpiScale;
        d.age += h * (d.visible ? 1.0 : 2.5);
        if (d.age >= d.maxAge) {
            it = discreteDeposits_.erase(it);
            continue;
        }
        const double dd = d.dpiScale;
        const bool movable = !isGroundSurface(d.surface) && !w->isTaskbar;
        const bool resizing = d.hasLast && std::abs(w->bounds.w - d.lastW) > 0.5;
        if (movable && resizing && !w->teleported) d.localX -= w->bounds.x - d.lastWx;  // stays put on screen
        d.lastWx = w->bounds.x;
        d.lastWy = w->bounds.y;
        d.lastW = w->bounds.w;
        d.hasLast = true;

        // A brisk pointer sweep through a pile scatters it, leaf by leaf, in the sweep's direction.
        const EffectLayerConfig* ownerLayer = nullptr;
        layerActive(d.owner, &ownerLayer);
        const double px = w->bounds.x + d.localX, py = w->bounds.y + d.localY;
        const bool swept = cursor.valid && !reduceMotion_ && ownerLayer && ownerLayer->params.cursorInteraction &&
                           cursorSpeed > 380.0 * dd &&
                           std::hypot(cursor.x - px, cursor.y - py) < std::max(14.0 * dd, d.sizePx * 1.2) &&
                           !collision_.isOccludedForZ(px, py, d.zOrder, snap);
        if (swept) {
            shedDiscrete(d, px, py - 3.0 * dd, std::clamp(cursorVx_ * 0.45, -520.0, 520.0) + randRange(-40.0, 40.0) * dd,
                         std::min(0.0, cursorVy_ * 0.2) - randRange(80.0, 200.0) * dd, false, globalCap);
            it = discreteDeposits_.erase(it);
            continue;
        }
        if (movable && d.visible && wasVisible && !w->teleported && !reduceMotion_) {
            const double jitter = 0.85 + 0.3 * (0.5 + 0.5 * std::sin(d.angle * 7.3 + d.sizePx));
            const double grip = (1300.0 + 1700.0 * d.adhesion) * dd * jitter;
            if (w->ay > grip * 0.9) {  // the window drops away from it (or brakes going up): off it goes
                shedDiscrete(d, px, py, (w->vx + d.slideV) * 0.92, w->vy * 0.92, true, globalCap);
                it = discreteDeposits_.erase(it);
                continue;
            }
            if (!resizing) {
                d.slideV = std::clamp(slideOnLedge(d.slideV, w->ax, grip - std::max(0.0, w->ay), 0.9, 0.6, h), -1100.0 * dd, 1100.0 * dd);
                d.localX += d.slideV * h;
            }
        } else {
            d.slideV = 0.0;
        }
        if (d.localX < 0.0 || d.localX > w->bounds.w) {  // slid off an end, or the ledge under it is gone
            if (movable && d.visible)
                shedDiscrete(d, w->bounds.x + d.localX, w->bounds.y + d.localY + 2.0 * dd,
                             resizing ? 0.0 : w->vx + d.slideV, std::min(w->vy, 0.0) + 15.0 * dd, !resizing, globalCap);
            it = discreteDeposits_.erase(it);
            continue;
        }
        ++it;
    }

    // 3. Update Water Droplets (E07 / E10: gravity slide along exposed window border + evaporation).
    for (auto it = waterDroplets_.begin(); it != waterDroplets_.end();) {
        auto& d = *it;
        const WindowGeom* w = findWindow(snap, d.surface);
        if (!w || w->minimized || w->isExcluded || d.localX < 0.0 || d.localX > w->bounds.w) {
            it = waterDroplets_.erase(it);
            continue;
        }
        d.visible = true;
        d.zOrder = w->zOrder;
        d.age += h;
        const double radius = (2.2 + 1.8 * std::cbrt(d.volume)) * d.dpiScale;
        const double accel = (18.0 + 32.0 * d.volume) * d.dpiScale;
        d.vy = std::min(160.0 * d.dpiScale, d.vy + accel * h);
        d.localY += d.vy * h;
        if (d.age >= d.maxAge || d.localY > w->bounds.h - radius) {
            it = waterDroplets_.erase(it);
            continue;
        }
        ++it;
    }

    // 4. Update Frost Surfaces (E08 / E28: incremental corner/edge crystal growth & melt).
    const EffectLayerConfig* frostLayer = nullptr;
    layerActive(EffectId::E08_Frost, &frostLayer);
    if (!frostLayer) layerActive(EffectId::E28_Christmas, &frostLayer);
    if (frostLayer) {
        for (const auto& w : snap.windows) {
            if (w.minimized || w.isTaskbar || w.isExcluded || w.isOccluderOnly || w.bounds.empty()) continue;
            FrostSurfaceState* fs = nullptr;
            for (auto& existing : frostSurfaces_)
                if (existing.surface == w.id) { fs = &existing; break; }
            if (!fs && frostSurfaces_.size() < 24) {
                frostSurfaces_.push_back({w.id, w.monitorIndex, w.zOrder, w.dpiScale, w.bounds, 0.0,
                                          (26.0 + 48.0 * frostLayer->params.size) * w.dpiScale,
                                          std::uint32_t(w.id.handle ^ (w.id.generation * 2654435761u)), true});
                fs = &frostSurfaces_.back();
            }
            if (fs) {
                fs->bounds = w.bounds;
                fs->zOrder = w.zOrder;
                fs->dpiScale = w.dpiScale;
                fs->maxDepthPx = (26.0 + 48.0 * frostLayer->params.size) * w.dpiScale;
                fs->progress = std::min(1.0, fs->progress + (0.04 + 0.14 * frostLayer->params.speed) * h);
                fs->visible = true;
            }
        }
    }
    for (auto it = frostSurfaces_.begin(); it != frostSurfaces_.end();) {
        const WindowGeom* w = findWindow(snap, it->surface);
        if (!w || w->isExcluded) { it = frostSurfaces_.erase(it); continue; }
        it->visible = !w->minimized;
        if (!frostLayer) {
            it->progress = std::max(0.0, it->progress - 0.35 * h);
            if (it->progress <= 0.001) { it = frostSurfaces_.erase(it); continue; }
        }
        ++it;
    }
}

// ---------- Snowballs and snowmen ----------
// Balls roll up out of deep snow (on their own now and then, or under a slow pointer sweep), gather snow as they
// roll, merge with a ball of about their size and climb onto a bigger one: three stacked make a snowman. A quick
// window move throws a loose ball off; a snowman stays and hops. Falling balls land on lower ledges or the ground,
// and break when they hit it hard.

SnowballState* EffectsSimulation::spawnSnowball(const SnowBankState& bank, double localX, double radius) {
    if (int(snowballs_.size()) >= kHardMaxSnowballsGlobal) return nullptr;
    SnowballState b;
    b.id = nextSnowballId_++;
    b.surface = bank.surface;
    b.monitorIndex = bank.monitorIndex;
    b.zOrder = bank.zOrder;
    b.dpiScale = bank.dpiScale;
    b.localX = localX;
    b.radius = radius;
    b.x = bank.originX + localX;
    b.y = bank.originY - radius;
    b.look = std::uint8_t(rand01() * 4.0);
    snowballs_.push_back(b);
    return &snowballs_.back();
}

void EffectsSimulation::updateSnowballs(double h, const SceneSnapshot& snap, const PerformancePolicy& perf,
                                        const EphemeralCursorInput& cursor) {
    const EffectLayerConfig* snowLayer = nullptr;
    layerActive(EffectId::E01_WinterSnow, &snowLayer);
    if (!snowLayer) layerActive(EffectId::E28_Christmas, &snowLayer);
    const bool forming = snowLayer && snowLayer->params.accumulation;
    const double adhesion = snowLayer ? snowLayer->params.adhesion : 0.65;
    const double cursorSpeed = std::hypot(cursorVx_, cursorVy_);
    const bool rollCursor = forming && snowLayer->params.cursorInteraction && cursor.valid && !reduceMotion_;

    auto bankOf = [&](SurfaceId id) -> SnowBankState* {
        for (auto& b : snowBanks_) if (b.surface == id) return &b;
        return nullptr;
    };
    auto byId = [&](std::uint32_t id) -> SnowballState* {
        if (id == 0) return nullptr;
        for (auto& b : snowballs_) if (b.id == id) return &b;
        return nullptr;
    };
    auto hasRider = [&](std::uint32_t id) {
        for (const auto& b : snowballs_) if (b.below == id) return true;
        return false;
    };
    auto countOn = [&](SurfaceId id) {
        int n = 0;
        for (const auto& b : snowballs_) if (!b.falling && b.surface == id) ++n;
        return n;
    };

    // 1. New balls: deep snow rolls into a ball now and then; a slow pointer sweep along the crest starts one.
    if (forming) {
        for (auto& bank : snowBanks_) {
            if (!bank.visible || bank.mass.size() < 4) continue;
            const bool ground = isGroundSurface(bank.surface);
            const int cap = ground ? 8 : 3;
            if (countOn(bank.surface) >= cap) continue;
            const double d = bank.dpiScale;
            double startLx = -1.0;
            if (rollCursor && cursorSpeed > 40.0 * d && cursorSpeed < 450.0 * d) {
                const double lx = cursor.x - bank.originX;
                const double hgt = bankHeightAt(bank, lx);
                if (hgt > 2.0 * d && cursor.y > bank.originY - hgt - 12.0 * d && cursor.y < bank.originY + 3.0 * d) {
                    bool near = false;
                    for (const auto& b : snowballs_)
                        if (!b.falling && b.surface == bank.surface && std::abs(b.localX - lx) < b.radius + 10.0 * d) near = true;
                    if (!near) startLx = lx;
                }
            }
            if (startLx < 0.0 && rand01() < (ground ? 0.10 : 0.05) * h) {
                const int i = int(rand01() * double(bank.mass.size()));
                if (bank.mass[i] >= float(bank.maxDepthPx * 0.75)) startLx = (double(i) + 0.5) * bank.binWidthPx;
            }
            if (startLx < 0.0) continue;
            const int i = int(std::floor(startLx / bank.binWidthPx));
            for (int k = std::max(0, i - 1); k <= std::min(int(bank.mass.size()) - 1, i + 1); ++k) bank.mass[k] *= 0.45f;
            if (SnowballState* b = spawnSnowball(bank, startLx, 3.5 * d)) {
                if (rollCursor && cursorSpeed < 450.0 * d) b->vx = std::clamp(cursorVx_, -120.0 * d, 120.0 * d);
            }
        }
    }

    WindowGeom groundGeom;
    // 2. Resting balls: follow the surface, roll and gather snow; leave it when it goes or is shaken hard.
    for (auto& b : snowballs_) {
        if (b.falling) continue;
        b.age += h;
        const double d = b.dpiScale;
        const WindowGeom* w = resolveSurface(snap, b.surface, groundGeom);
        const SnowballState* base = byId(b.below);
        if (b.below != 0 && !base) {  // what it sat on is gone
            b.below = 0;
            b.level = 0;
            b.falling = true;
            b.vx = 0.0; b.vy = 0.0;
            continue;
        }
        if (!w || w->isExcluded || w->minimized) {  // window closed or hidden: the snow falls off
            b.falling = true;
            b.below = 0;
            b.level = 0;
            b.vx = 0.0; b.vy = -40.0 * d;
            continue;
        }
        b.zOrder = w->zOrder;
        b.visible = true;
        SnowBankState* bank = bankOf(b.surface);
        const bool riders = hasRider(b.id);
        const bool ground = isGroundSurface(b.surface);

        // Melt slowly while no snow effect runs (the ground keeps its snowmen longer).
        if (!snowLayer) b.radius -= (ground ? 0.25 : 0.8) * d * h;

        if (b.below == 0) {
            const double speed = w->teleported ? 0.0 : std::hypot(w->vx, w->vy);
            const double shedThresh = (260.0 + 380.0 * adhesion) * d;
            if (riders) {
                // A snowman rides its window; shaking it makes it hop.
                if (speed > shedThresh * 1.3 && b.hopY == 0.0 && !reduceMotion_) b.hopV = -randRange(180.0, 260.0) * d;
            } else if (!ground && speed > shedThresh) {
                if (speed > shedThresh * 2.5 || w->vy < -shedThresh) {
                    // Flung: it leaves the ledge with part of the window's speed.
                    b.falling = true;
                    b.x = w->bounds.x + b.localX;
                    b.vx = std::clamp(w->vx * 0.6, -900.0 * d, 900.0 * d);
                    b.vy = std::min(0.0, w->vy * 0.4) - randRange(160.0, 280.0) * d;
                    continue;
                }
                // Inertia: a quick drag slides the window out from under the ball, which may roll off its edge.
                b.localX -= w->vx * h * 0.85;
            }
            if (b.hopV != 0.0 || b.hopY < 0.0) {
                b.hopV += 1500.0 * d * h;
                b.hopY += b.hopV * h;
                if (b.hopY >= 0.0) { b.hopY = 0.0; b.hopV = 0.0; }
            }

            if (!riders) {
                // Roll: downhill on the snow, a slow wander, the pointer's push, rolling friction.
                double ax = 0.0;
                if (bank) {
                    const double slope = (bankHeightAt(*bank, b.localX + b.radius) - bankHeightAt(*bank, b.localX - b.radius)) /
                                         std::max(1.0, 2.0 * b.radius);
                    ax -= slope * 260.0 * d;
                }
                if (!reduceMotion_) ax += coherentNoise(b.localX, double(b.id) * 37.0, simTime_ * 0.35, b.id) * 10.0 * d;
                if (rollCursor && std::abs(cursor.x - b.x) < b.radius + 8.0 * d &&
                    std::abs(cursor.y - b.y) < b.radius + 8.0 * d && cursorSpeed < 450.0 * d)
                    b.vx += (std::clamp(cursorVx_, -160.0 * d, 160.0 * d) - b.vx) * std::min(1.0, 8.0 * h);
                b.vx = (b.vx + ax * h) * std::exp(-1.1 * h);
                b.vx = std::clamp(b.vx, -180.0 * d, 180.0 * d);
                const double dx = b.vx * h;
                b.localX += dx;
                b.spin = wrapAngle(b.spin + dx / std::max(1.0, b.radius));

                // Gather the snow it rolls over (area kept: pi r^2 grows by what leaves the bank).
                const double maxR = (ground ? 34.0 : 22.0) * d;
                if (bank && std::abs(dx) > 1e-3 && b.radius < maxR) {
                    const int i = int(std::floor(b.localX / bank->binWidthPx));
                    if (i >= 0 && i < int(bank->mass.size()) && bank->mass[i] > 0.0f) {
                        const float take = bank->mass[i] * float(std::min(1.0, std::abs(dx) / bank->binWidthPx)) * 0.6f;
                        bank->mass[i] -= take;
                        b.radius = std::min(maxR, std::sqrt(b.radius * b.radius + double(take) * bank->binWidthPx / kPi));
                    }
                }

                // Ends: off a window's edge it falls; the screen's sides stop it.
                if (b.localX < 0.0 || b.localX > w->bounds.w) {
                    if (ground) {
                        b.localX = std::clamp(b.localX, 0.0, w->bounds.w);
                        b.vx = -b.vx * 0.3;
                    } else {
                        b.falling = true;
                        b.x = w->bounds.x + b.localX;
                        b.vy = 0.0;
                        continue;
                    }
                }
            }
            const double snowTop = bank ? bankHeightAt(*bank, b.localX) : 0.0;
            b.x = w->bounds.x + b.localX;
            b.y = w->bounds.y - std::min(snowTop * 0.55, b.radius * 0.6) - b.radius * 0.96 + b.hopY;
        }
    }
    // Stacked balls sit on the one below (bases are placed above, so one pass per level keeps them current).
    for (int level = 1; level <= 2; ++level) {
        for (auto& b : snowballs_) {
            if (b.falling || b.level != level) continue;
            if (const SnowballState* base = byId(b.below)) {
                b.surface = base->surface;
                b.localX = base->localX;
                b.zOrder = base->zOrder;
                b.x = base->x;
                b.y = base->y - base->radius * 0.80 - b.radius * 0.84;
            }
        }
    }

    // 3. Contacts between resting bases on one surface: merge when alike, the smaller climbs a bigger one's stack.
    for (std::size_t i = 0; i < snowballs_.size(); ++i) {
        auto& a = snowballs_[i];
        if (a.falling || a.below != 0 || a.radius <= 0.0) continue;
        for (std::size_t j = i + 1; j < snowballs_.size(); ++j) {
            if (a.radius <= 0.0 || a.below != 0) break;
            auto& c = snowballs_[j];
            if (c.falling || c.below != 0 || c.radius <= 0.0 || !(c.surface == a.surface)) continue;
            const double gap = std::abs(a.localX - c.localX) - (a.radius + c.radius) * 0.9;
            if (gap > 0.0) continue;
            const bool aRiders = hasRider(a.id), cRiders = hasRider(c.id);
            SnowballState& big = (a.radius >= c.radius) ? a : c;
            SnowballState& small = (a.radius >= c.radius) ? c : a;
            const bool bigRiders = (&big == &a) ? aRiders : cRiders;
            const bool smallRiders = (&small == &a) ? aRiders : cRiders;
            SnowballState* top = &big;
            for (int guard = 0; guard < 3; ++guard) {
                SnowballState* next = nullptr;
                for (auto& r : snowballs_) if (r.below == top->id) next = &r;
                if (!next) break;
                top = next;
            }
            const auto contact = classifySnowballContact(big.radius, small.radius, bigRiders, smallRiders, top->radius, top->level);
            if (contact == SnowballContact::Merge) {
                const double r2 = big.radius * big.radius + small.radius * small.radius;
                big.localX = (big.localX * big.radius * big.radius + small.localX * small.radius * small.radius) / r2;
                big.radius = std::min(34.0 * big.dpiScale, std::sqrt(r2));
                big.vx = (big.vx + small.vx) * 0.5;
                small.radius = 0.0;  // removed below
                continue;
            }
            if (contact == SnowballContact::Climb) {
                small.below = top->id;
                small.level = std::uint8_t(top->level + 1);
                small.vx = 0.0;
                big.vx = 0.0;
                continue;
            }
            // Otherwise they bump apart.
            const double push = (-gap) * 0.5 + 0.5;
            const double dir = (a.localX < c.localX) ? -1.0 : 1.0;
            a.localX += dir * push;
            c.localX -= dir * push;
            std::swap(a.vx, c.vx);
            a.vx *= 0.5; c.vx *= 0.5;
        }
    }

    // 4. Falling balls: gravity, then the first ledge, a resting stack top, or the ground.
    for (auto& b : snowballs_) {
        if (!b.falling || b.radius <= 0.0) continue;
        const double d = b.dpiScale;
        b.age += h;
        b.zOrder = 0;
        b.vy = std::min(b.vy + 1300.0 * d * h, 1800.0 * d);
        b.vx *= std::exp(-0.4 * h);
        const double nx = b.x + b.vx * h, ny = b.y + b.vy * h;
        b.spin = wrapAngle(b.spin + b.vx * h / std::max(1.0, b.radius));

        // Onto a stack top: becomes its next level when it fits.
        bool landed = false;
        for (auto& top : snowballs_) {
            if (&top == &b || top.falling || top.level >= 2 || top.radius <= 0.0 || hasRider(top.id)) continue;
            const double topY = top.y - top.radius;
            if (b.y + b.radius <= topY && ny + b.radius >= topY && std::abs(nx - top.x) < top.radius * 0.7 &&
                b.radius <= top.radius * 1.05 && b.vy < 1100.0 * d) {
                b.falling = false;
                b.below = top.id;
                b.level = std::uint8_t(top.level + 1);
                b.surface = top.surface;
                b.vx = b.vy = 0.0;
                landed = true;
                break;
            }
        }
        if (landed) continue;

        CollisionHit hit = collision_.sweep(b.x, b.y, nx, ny, b.radius * 0.6, h);
        if (!hit.hit) hit = collision_.sweepGround(b.x, b.y, nx, ny, b.radius * 0.6, b.monitorIndex);
        if (hit.hit && hit.segment) {
            const auto& seg = *hit.segment;
            if (b.vy > 1150.0 * d) {
                // Hit hard: it breaks into a puff of snow and leaves a little drift.
                if (forming) depositSnow(seg, hit.hitX, b.radius * 0.9, snowLayer->params.maxDepthDip);
                for (int k = 0; k < 8; ++k) {
                    Particle* p = allocParticle(perf.globalParticleCap());
                    if (!p) break;
                    p->owner = EffectId::E01_WinterSnow;
                    p->sprite = SpriteKind::Snowflake;
                    p->monitorIndex = b.monitorIndex;
                    p->x = p->prevX = hit.hitX + randRange(-b.radius, b.radius);
                    p->y = p->prevY = hit.hitY - randRange(2.0, 6.0) * d;
                    p->vx = randRange(-160.0, 160.0) * d + b.vx * 0.2;
                    p->vy = -randRange(80.0, 220.0) * d;
                    p->sizePx = randRange(4.0, 8.5) * d;
                    p->opacity = 0.92;
                    p->lifetime = randRange(2.5, 5.0);
                    p->canCollide = true;
                    p->canAccumulate = true;
                    p->groundLand = true;
                    p->colorRgb = 0xF8FAFC;
                }
                b.radius = 0.0;
                continue;
            }
            b.falling = false;
            b.surface = seg.surface;
            b.monitorIndex = seg.monitorIndex;
            b.zOrder = seg.zOrder;
            b.dpiScale = seg.dpiScale;
            b.localX = hit.hitX - seg.originX;
            b.vx *= 0.35;
            b.vy = 0.0;
            b.x = hit.hitX;
            b.y = hit.hitY - b.radius;
            continue;
        }
        b.x = nx;
        b.y = ny;
        if (b.monitorIndex >= 0 && b.monitorIndex < int(snap.monitors.size())) {
            const Rect& mb = snap.monitors[b.monitorIndex].bounds;
            if (b.y > mb.bottom() + 80.0 * d || b.x < mb.x - 120.0 * d || b.x > mb.right() + 120.0 * d) b.radius = 0.0;
        }
    }

    // 5. Drop the merged, broken and melted ones; what sat on them falls next step.
    snowballs_.erase(std::remove_if(snowballs_.begin(), snowballs_.end(),
                                    [](const SnowballState& b) { return b.radius < 1.5 * b.dpiScale; }),
                     snowballs_.end());
}

// ---------- Rain water at the bottom of the screen ----------

void EffectsSimulation::splashIntoWater(int monitorIndex, double x, double dpiScale) {
    if (int(waterRipples_.size()) >= kHardMaxWaterRipplesGlobal || rand01() > 0.45) return;
    WaterRipple r;
    r.monitorIndex = monitorIndex;
    r.dpiScale = float(dpiScale);
    r.x = x;
    r.maxRadius = randRange(10.0, 28.0) * dpiScale;
    r.lifetime = randRange(0.7, 1.15);
    waterRipples_.push_back(r);
}

void EffectsSimulation::updateGroundWater(double h, const SceneSnapshot& snap) {
    const EffectLayerConfig* rainLayer = nullptr;
    if (!layerActive(EffectId::E07_Rain, &rainLayer)) layerActive(EffectId::E10_Thunderstorm, &rainLayer);
    const bool raining = rainLayer && rainLayer->params.accumulation && rainLayer->params.density > 0.0;

    if (raining) {
        for (int mi = 0; mi < int(snap.monitors.size()); ++mi) {
            const auto& mon = snap.monitors[mi];
            if (!mon.enabled) continue;
            bool have = false;
            for (const auto& g : groundWater_) if (g.monitorIndex == mi) have = true;
            if (!have) groundWater_.push_back({mi, mon.dpiScale, 0.0, 18.0 * mon.dpiScale});
        }
    }
    for (auto it = groundWater_.begin(); it != groundWater_.end();) {
        auto& g = *it;
        const bool live = g.monitorIndex >= 0 && g.monitorIndex < int(snap.monitors.size()) && snap.monitors[g.monitorIndex].enabled;
        if (live) {
            g.dpiScale = snap.monitors[g.monitorIndex].dpiScale;
            if (raining) g.depthPx = (12.0 + 10.0 * rainLayer->params.size) * g.dpiScale;
        }
        // Fills over about ten seconds of rain and drains in about fifteen once it stops.
        g.level = (raining && live) ? std::min(1.0, g.level + 0.10 * h) : g.level - 0.07 * h;
        if (g.level <= 0.0) { it = groundWater_.erase(it); continue; }
        ++it;
    }
    for (auto it = waterRipples_.begin(); it != waterRipples_.end();) {
        it->age += h;
        if (it->age >= it->lifetime) it = waterRipples_.erase(it);
        else ++it;
    }
}

void EffectsSimulation::updateEntities(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor) {
    const auto& tops = collision_.topSegments();
    auto ensureCount = [&](EntityKind kind, int desired, double scale) {
        int cur = 0;
        for (const auto& e : entities_) if (e.kind == kind) ++cur;
        while (cur < desired && int(entities_.size()) < kHardMaxEntitiesGlobal && !snap.monitors.empty()) {
            DesktopEntity e;
            e.id = nextEntityId_++;
            e.kind = kind;
            e.scale = scale;
            e.seed = rng_;
            rand01();
            e.monitorIndex = 0;
            for (int m = 0; m < int(snap.monitors.size()); ++m)
                if (snap.monitors[m].enabled) { e.monitorIndex = m; break; }
            const auto& mon = snap.monitors[e.monitorIndex];
            e.dpiScale = mon.dpiScale;
            if (!tops.empty()) {
                const auto& seg = tops[e.id % tops.size()];
                e.anchorSurface = seg.surface;
                e.monitorIndex = seg.monitorIndex;
                e.zOrder = seg.zOrder;
                e.dpiScale = seg.dpiScale;
                e.x = lerp(seg.start, seg.end, randRange(0.15, 0.85));
                e.y = seg.coord;
                e.localX = e.x - seg.originX;
                e.localY = 0.0;
                e.state = (kind == EntityKind::Butterfly || kind == EntityKind::SeaCreature) ? EntityState::Fly : EntityState::Walk;
            } else {
                e.x = randRange(mon.workArea.x + 40.0, mon.workArea.right() - 40.0);
                e.y = mon.workArea.bottom();
                e.state = (kind == EntityKind::Butterfly || kind == EntityKind::SeaCreature) ? EntityState::Fly : EntityState::Idle;
            }
            e.stateTimer = randRange(2.0, 6.0);
            entities_.push_back(e);
            ++cur;
        }
        if (cur > desired) {
            int excess = cur - desired;
            for (auto it = entities_.begin(); it != entities_.end() && excess > 0;) {
                if (it->kind == kind) { it = entities_.erase(it); --excess; }
                else ++it;
            }
        }
    };

    const EffectLayerConfig* lp = nullptr;
    ensureCount(EntityKind::PetCat, layerActive(EffectId::E21_DesktopPets, &lp) ? std::max(1, int(std::round(1 + 2 * lp->params.density))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::PetDog, layerActive(EffectId::E21_DesktopPets, &lp) && lp->params.density > 0.3 ? 1 : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::LivingVine, layerActive(EffectId::E22_LivingNature, &lp) ? std::min(6, std::max(1, int(std::round(2 + 4 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::BloomingMaiBranch, layerActive(EffectId::E23_BloomingMai, &lp) ? std::min(4, std::max(1, int(std::round(1 + 3 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::Butterfly, layerActive(EffectId::E24_Butterflies, &lp) ? std::min(10, std::max(1, int(std::round(2 + 6 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::Penguin, layerActive(EffectId::E25_MiniatureWorld, &lp) ? std::min(4, std::max(1, int(std::round(1 + 2 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::Snowman, layerActive(EffectId::E25_MiniatureWorld, &lp) ? std::min(3, std::max(1, int(std::round(1 + 2 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    // Hanging lanterns line the top of every enabled monitor, the same row on each.
    std::vector<int> lanternMons;
    for (int m = 0; m < int(snap.monitors.size()); ++m)
        if (snap.monitors[m].enabled && !snap.monitors[m].bounds.empty()) lanternMons.push_back(m);
    const int lanternMonCount = std::max(1, int(lanternMons.size()));
    ensureCount(EntityKind::TetLantern, layerActive(EffectId::E26_VietnameseTet, &lp) ? lanternMonCount * std::min(6, std::max(2, int(std::round(2 + 4 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::StarLantern, layerActive(EffectId::E27_MidAutumn, &lp) ? lanternMonCount * std::min(5, std::max(2, int(std::round(2 + 3 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    int lanternTotal[2] = {0, 0};
    for (const auto& e : entities_) {
        if (e.kind == EntityKind::TetLantern) ++lanternTotal[0];
        else if (e.kind == EntityKind::StarLantern) ++lanternTotal[1];
    }
    int lanternRank[2] = {0, 0};
    ensureCount(EntityKind::Pumpkin, layerActive(EffectId::E30_Halloween, &lp) ? std::min(5, std::max(1, int(std::round(1 + 4 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);
    ensureCount(EntityKind::SeaCreature, layerActive(EffectId::E18_Underwater, &lp) ? std::min(5, std::max(1, int(std::round(1 + 4 * lp->params.density)))) : 0, lp ? lp->params.size : 1.0);

    updateThemeEntities(h, snap, cursor);

    // Step entity FSMs (E21-E25, E26, E27, E30, E18).
    for (auto& e : entities_) {
        if (int(e.kind) >= int(EntityKind::Flyer)) continue;  // event-theme entities: updateThemeEntities
        e.animPhase += h * (reduceMotion_ ? 0.3 : 2.8);
        e.stateTimer -= h;

        if (e.kind == EntityKind::Butterfly || e.kind == EntityKind::SeaCreature) {
            if (e.monitorIndex < 0 || e.monitorIndex >= int(snap.monitors.size()) || !snap.monitors[e.monitorIndex].enabled) {
                e.visible = false;
                continue;
            }
            e.visible = true;
            const Rect& b = snap.monitors[e.monitorIndex].workArea;
            if (e.state == EntityState::Perch && e.kind == EntityKind::Butterfly) {
                const WindowGeom* w = findWindow(snap, e.anchorSurface);
                if (!w || w->minimized || w->isExcluded || e.stateTimer <= 0.0 ||
                    (cursor.valid && std::hypot(cursor.x - e.x, cursor.y - e.y) < 90.0 * e.dpiScale)) {
                    e.state = EntityState::Fly;
                    e.vy = -65.0 * e.dpiScale;
                    e.stateTimer = randRange(4.0, 9.0);
                } else {
                    e.x = w->bounds.x + e.localX;
                    e.y = w->bounds.y;
                }
            } else {
                const double speed = (e.kind == EntityKind::Butterfly ? 68.0 : 34.0) * e.dpiScale;
                const double n = coherentNoise(e.x, e.y, simTime_, e.seed);
                e.vx += std::cos(n * kPi) * speed * 1.4 * h;
                e.vy += std::sin(n * kPi * 1.3) * speed * 1.2 * h;
                if (cursor.valid && e.kind == EntityKind::Butterfly) {
                    const double dx = e.x - cursor.x, dy = e.y - cursor.y;
                    const double dist = std::hypot(dx, dy);
                    if (dist < 110.0 * e.dpiScale && dist > 1.0) {
                        e.vx += (dx / dist) * 260.0 * h;
                        e.vy += (dy / dist) * 260.0 * h;
                    }
                }
                const double vlen = std::hypot(e.vx, e.vy);
                if (vlen > speed) { e.vx *= speed / vlen; e.vy *= speed / vlen; }
                e.x += e.vx * h;
                e.y += e.vy * h;
                e.facing = e.vx >= 0 ? 1 : -1;
                if (e.x < b.x + 20.0) { e.x = b.x + 20.0; e.vx = std::abs(e.vx); }
                if (e.x > b.right() - 20.0) { e.x = b.right() - 20.0; e.vx = -std::abs(e.vx); }
                if (e.y < b.y + 20.0) { e.y = b.y + 20.0; e.vy = std::abs(e.vy); }
                if (e.y > b.bottom() - 20.0) { e.y = b.bottom() - 20.0; e.vy = -std::abs(e.vy); }
                // Butterflies occasionally perch on exposed ledges (E24-AC).
                if (e.kind == EntityKind::Butterfly && e.stateTimer <= 0.0 && !tops.empty()) {
                    const auto hit = collision_.sweep(e.x, e.y - 12.0, e.x, e.y + 18.0, 4.0, h, false);
                    if (hit.hit && hit.segment) {
                        e.state = EntityState::Perch;
                        e.anchorSurface = hit.segment->surface;
                        e.localX = hit.hitX - hit.segment->originX;
                        e.zOrder = hit.segment->zOrder;
                        e.stateTimer = randRange(2.5, 6.0);
                    }
                }
            }
            continue;
        }

        if (e.kind == EntityKind::TetLantern || e.kind == EntityKind::StarLantern) {
            const int k = e.kind == EntityKind::TetLantern ? 0 : 1;
            const int rank = lanternRank[k]++;
            if (lanternMons.empty()) { e.visible = false; continue; }
            // The n-th lantern goes to monitor n % M, at slot n / M of that monitor's row.
            const int nm = int(lanternMons.size());
            e.monitorIndex = lanternMons[std::size_t(rank % nm)];
            const int slotIdx = rank / nm;
            const int perMon = (lanternTotal[k] + nm - 1) / nm;
            e.visible = true;
            const auto& mon = snap.monitors[e.monitorIndex];
            const double slot = double(slotIdx + 1) / double(perMon + 1);
            e.x = mon.workArea.x + mon.workArea.w * slot;
            e.y = mon.workArea.y + (26.0 + (slotIdx % 2) * 14.0) * mon.dpiScale;
            e.dpiScale = mon.dpiScale;
            continue;
        }

        if (e.kind == EntityKind::BloomingMaiBranch || e.kind == EntityKind::LivingVine) {
            const WindowGeom* w = findWindow(snap, e.anchorSurface);
            if (!w || w->minimized || w->isExcluded || w->isTaskbar || w->isOccluderOnly) {
                // Re-anchor to an eligible visible non-taskbar window.
                e.visible = false;
                for (const auto& cand : snap.windows) {
                    if (!cand.minimized && !cand.isExcluded && !cand.isTaskbar && !cand.isOccluderOnly && !cand.bounds.empty()) {
                        e.anchorSurface = cand.id;
                        e.monitorIndex = cand.monitorIndex;
                        e.zOrder = cand.zOrder;
                        e.dpiScale = cand.dpiScale;
                        e.growth = 0.0;
                        w = &cand;
                        break;
                    }
                }
            }
            if (w && !w->minimized && !w->isExcluded) {
                e.visible = true;
                e.zOrder = w->zOrder;
                e.dpiScale = w->dpiScale;
                const bool rightCorner = (e.id % 2) == 1;
                e.facing = rightCorner ? -1 : 1;
                e.x = rightCorner ? w->bounds.right() : w->bounds.x;
                e.y = w->bounds.y;
                e.growth = std::min(1.0, e.growth + 0.08 * h);
                // Blooming Mai periodically sheds a genuine E02 loose golden petal once bloomed (E23).
                if (e.kind == EntityKind::BloomingMaiBranch && e.growth > 0.75 && !reduceMotion_ && rand01() < 0.45 * h) {
                    if (Particle* p = allocParticle(kHardMaxParticlesGlobal)) {
                        p->owner = EffectId::E02_GoldenMai;
                        p->sprite = SpriteKind::GoldenMaiPetal;
                        p->variant = std::uint8_t(rand01() * 3.0);
                        p->monitorIndex = e.monitorIndex;
                        p->x = e.x + double(e.facing) * randRange(12.0, 56.0) * e.dpiScale;
                        p->y = e.y + randRange(4.0, 24.0) * e.dpiScale;
                        p->prevX = p->x; p->prevY = p->y;
                        p->vx = randRange(-24.0, 24.0) * e.dpiScale;
                        p->vy = randRange(30.0, 56.0) * e.dpiScale;
                        p->omega = randRange(-3.5, 3.5);
                        p->sizePx = randRange(9.0, 14.0) * e.dpiScale;
                        p->opacity = 0.92;
                        p->lifetime = randRange(8.0, 16.0);
                        p->canCollide = true; p->canAccumulate = true;
                        p->colorRgb = kGoldenMaiColors[int(rand01() * 5.0) % 5];
                    }
                }
            }
            continue;
        }

        // Surface-anchored ledge entities: E21 Desktop Pets, E25 Miniature World, E30 Halloween Pumpkins.
        const WindowGeom* w = findWindow(snap, e.anchorSurface);
        if (!w || w->minimized || w->isExcluded) {
            if (e.kind == EntityKind::Pumpkin || e.kind == EntityKind::Snowman) {
                e.visible = false;
                if (!tops.empty()) {
                    const auto& seg = tops[(e.id + std::size_t(simTime_)) % tops.size()];
                    e.anchorSurface = seg.surface;
                    e.monitorIndex = seg.monitorIndex;
                    e.zOrder = seg.zOrder;
                    e.dpiScale = seg.dpiScale;
                    e.localX = lerp(seg.start, seg.end, randRange(0.15, 0.85)) - seg.originX;
                    e.x = seg.originX + e.localX;
                    e.y = seg.coord;
                    e.visible = true;
                }
            } else {
                // Pet or penguin falls safely to find another exposed ledge below (E21-AC).
                e.state = EntityState::Fall;
                e.vy = std::min(380.0 * e.dpiScale, e.vy + 520.0 * e.dpiScale * h);
                const double ny = e.y + e.vy * h;
                const auto hit = collision_.sweep(e.x, e.y, e.x, ny, 4.0, h, false);
                if (hit.hit && hit.segment) {
                    e.anchorSurface = hit.segment->surface;
                    e.monitorIndex = hit.segment->monitorIndex;
                    e.zOrder = hit.segment->zOrder;
                    e.dpiScale = hit.segment->dpiScale;
                    e.x = hit.hitX;
                    e.y = hit.hitY;
                    e.localX = e.x - hit.segment->originX;
                    e.vy = 0.0;
                    e.state = EntityState::Idle;
                    e.stateTimer = randRange(1.5, 4.0);
                    e.visible = true;
                } else {
                    e.y = ny;
                    const int mi = (e.monitorIndex >= 0 && e.monitorIndex < int(snap.monitors.size())) ? e.monitorIndex : 0;
                    if (!snap.monitors.empty() && e.y > snap.monitors[mi].bounds.bottom() + 40.0) {
                        e.visible = false;
                        if (!tops.empty()) {
                            const auto& seg = tops[e.id % tops.size()];
                            e.anchorSurface = seg.surface;
                            e.x = lerp(seg.start, seg.end, 0.5);
                            e.y = seg.coord;
                            e.localX = e.x - seg.originX;
                            e.vy = 0.0;
                            e.visible = true;
                        }
                    }
                }
            }
            continue;
        }

        e.visible = true;
        e.zOrder = w->zOrder;
        e.dpiScale = w->dpiScale;
        if (e.kind == EntityKind::Pumpkin || e.kind == EntityKind::Snowman) {
            e.localX = std::clamp(e.localX, 18.0 * e.dpiScale, std::max(18.0 * e.dpiScale, w->bounds.w - 18.0 * e.dpiScale));
            e.x = w->bounds.x + e.localX;
            e.y = w->bounds.y;
            continue;
        }

        // Pet / Penguin walking, idling, sleeping, gentle cursor proximity hop.
        if (e.state == EntityState::Walk && !reduceMotion_) {
            const double walkSpeed = (e.kind == EntityKind::Penguin ? 28.0 : 48.0) * e.dpiScale;
            e.localX += double(e.facing) * walkSpeed * h;
            if (e.localX < 20.0 * e.dpiScale) { e.localX = 20.0 * e.dpiScale; e.facing = 1; }
            if (e.localX > w->bounds.w - 20.0 * e.dpiScale) { e.localX = std::max(20.0 * e.dpiScale, w->bounds.w - 20.0 * e.dpiScale); e.facing = -1; }
        }
        e.x = w->bounds.x + e.localX;
        e.y = w->bounds.y;
        if (cursor.valid && std::hypot(cursor.x - e.x, cursor.y - e.y) < 64.0 * e.dpiScale && e.state == EntityState::Sleep) {
            e.state = EntityState::Idle;
            e.stateTimer = 2.0;
        }
        if (e.stateTimer <= 0.0) {
            const double r = rand01();
            if (r < 0.50) { e.state = EntityState::Walk; if (rand01() < 0.4) e.facing = -e.facing; e.stateTimer = randRange(3.0, 7.0); }
            else if (r < 0.80) { e.state = EntityState::Idle; e.stateTimer = randRange(2.0, 5.0); }
            else { e.state = EntityState::Sleep; e.stateTimer = randRange(4.0, 9.0); }
        }
    }
}

void EffectsSimulation::updateAmbientAndMotion(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor) {
    const EffectLayerConfig* lp = nullptr;
    auto approach = [&](double& val, double target, double rate) {
        val += (target - val) * std::min(1.0, rate * h);
    };

    approach(ambient_.summerWarmth, layerActive(EffectId::E05_SummerBreeze, &lp) ? lp->params.opacity * lp->params.glow : 0.0, 2.5);
    ambient_.summerPhase += h * (reduceMotion_ ? 0.0 : 0.8);

    approach(ambient_.fogOpacity, (layerActive(EffectId::E09_Fog, &lp) || layerActive(EffectId::E30_Halloween, &lp)) ? lp->params.opacity * 0.75 : 0.0, 1.8);
    ambient_.fogPhase += h * (reduceMotion_ ? 0.0 : 0.35);

    approach(ambient_.rainbowOpacity, layerActive(EffectId::E12_Rainbow, &lp) ? lp->params.opacity : 0.0, 1.2);
    approach(ambient_.auroraOpacity, layerActive(EffectId::E15_Aurora, &lp) ? lp->params.opacity : 0.0, 1.4);
    ambient_.auroraPhase += h * (reduceMotion_ ? 0.0 : 0.45);

    approach(ambient_.underwaterOpacity, layerActive(EffectId::E18_Underwater, &lp) ? lp->params.opacity * 0.35 : 0.0, 1.8);
    approach(ambient_.tetGlow, layerActive(EffectId::E26_VietnameseTet, &lp) ? lp->params.glow * 0.45 : 0.0, 2.0);
    approach(ambient_.moonGlow, layerActive(EffectId::E27_MidAutumn, &lp) ? lp->params.glow * 0.65 : 0.0, 2.0);

    // E10 Thunderstorm optional muted single lightning glow (M-11: strictly OFF by default & blocked under Reduce Motion).
    if (layerActive(EffectId::E10_Thunderstorm, &lp) && lp->params.flashOptIn && !reduceMotion_) {
        if (ambient_.stormGlow <= 0.01 && (simTime_ - lastStormFlashTime_) > 6.5 && rand01() < 0.12 * h) {
            ambient_.stormGlow = std::min(0.28, 0.25 * lp->params.glow);  // Muted, never strobe
            lastStormFlashTime_ = simTime_;
        }
    }
    ambient_.stormGlow = std::max(0.0, ambient_.stormGlow - 0.65 * h);

    updateThemeAmbient(h, snap);

    // E41 Workspace Transition veil decay.
    ambient_.workspaceVeil = std::max(0.0, ambient_.workspaceVeil - 3.2 * h);

    // E34 Focus Glow: refresh single outline on focused eligible window.
    motionOutlines_.erase(std::remove_if(motionOutlines_.begin(), motionOutlines_.end(),
                                         [](const MotionOutline& m) { return m.owner == EffectId::E34_FocusGlow; }),
                          motionOutlines_.end());
    if (layerActive(EffectId::E34_FocusGlow, &lp)) {
        for (const auto& w : snap.windows) {
            if (w.focused && !w.minimized && !w.isExcluded && !w.isTaskbar && !w.isOccluderOnly && !w.bounds.empty()) {
                motionOutlines_.push_back({EffectId::E34_FocusGlow, w.bounds, w.zOrder, w.dpiScale,
                                           lp->params.opacity, 8.0, 2.0 + 3.0 * lp->params.size,
                                           lp->params.tintRgb ? lp->params.tintRgb : 0x38BDF8, 0.0, 1.0});
                break;
            }
        }
    }

    // Age transient motion outlines & ripples.
    for (auto it = motionOutlines_.begin(); it != motionOutlines_.end();) {
        if (it->owner != EffectId::E34_FocusGlow) it->age += h;
        if (it->age >= it->lifetime) it = motionOutlines_.erase(it);
        else ++it;
    }
    for (auto it = ripples_.begin(); it != ripples_.end();) {
        it->age += h;
        if (it->age >= it->lifetime) it = ripples_.erase(it);
        else ++it;
    }

    // Cursor Effects (E42, E43, E45): strictly volatile, never persisted.
    ambient_.cursorValid = cursor.valid;
    ambient_.cursorX = cursor.x;
    ambient_.cursorY = cursor.y;
    if (layerActive(EffectId::E45_CursorSpotlight, &lp) && cursor.valid) {
        ambient_.spotlightActive = true;
        ambient_.spotlightRadiusDip = 80.0 + 140.0 * lp->params.size;
        ambient_.spotlightDim = std::clamp(lp->params.opacity * 0.55, 0.05, 0.55);
    } else {
        ambient_.spotlightActive = false;
    }

    if (layerActive(EffectId::E42_CursorTrail, &lp) && cursor.valid && !reduceMotion_) {
        const bool moved = cursorTrail_.empty() || std::hypot(cursor.x - cursorTrail_.back().x, cursor.y - cursorTrail_.back().y) > 3.0;
        if (moved) {
            if (cursorTrail_.size() >= 28) cursorTrail_.erase(cursorTrail_.begin());
            cursorTrail_.push_back({cursor.x, cursor.y, 0.0, 0.20 + 0.25 * lp->params.size});
        }
    }
    for (auto it = cursorTrail_.begin(); it != cursorTrail_.end();) {
        it->age += h;
        if (it->age >= it->lifetime) it = cursorTrail_.erase(it);
        else ++it;
    }

    if (layerActive(EffectId::E43_ClickRipple, &lp) && cursor.valid && !reduceMotion_ &&
        (cursor.clickedLeft || cursor.clickedRight) && (simTime_ - lastClickRippleTime_) >= 0.08 && ripples_.size() < 16) {
        lastClickRippleTime_ = simTime_;
        ripples_.push_back({EffectId::E43_ClickRipple, cursor.x, cursor.y, 5.0,
                            32.0 + 48.0 * lp->params.size, lp->params.opacity,
                            cursor.clickedRight ? 0xF59E0B : (lp->params.tintRgb ? lp->params.tintRgb : 0x38BDF8),
                            0.0, 0.36});
    }
}

void EffectsSimulation::stepFixed(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor, const PerformancePolicy& perf) {
    simTime_ += h;
    int burstBudget = kHardMaxBurstPerStep;
    for (const auto& layer : layers_) {
        spawnLayerParticles(layer, h, snap, perf, burstBudget);
    }

    // Cursor attraction/repulsion settings (E44 or E19 or active layer cursorInteraction).
    const EffectLayerConfig* attractLayer = nullptr;
    const bool hasE44 = layerActive(EffectId::E44_ParticleAttraction, &attractLayer);

    // Pointer play with falling snow and petals: at most a few rest on the pointer at once.
    constexpr int kMaxPerched = 8;
    int perchedCount = perchedOnCursorCount();
    const double cursorSpeed = std::hypot(cursorVx_, cursorVy_);

    // Integrate active particles with semi-implicit Euler (PHY-01) & swept collision (COL-03, PHY-03).
    for (auto& p : particles_) {
        if (!p.active) continue;
        p.age += h;
        if (p.age >= p.lifetime) {
            p.active = false;
            --activeParticleCount_;
            continue;
        }
        p.prevX = p.x;
        p.prevY = p.y;

        const EffectLayerConfig* ownerLayer = nullptr;
        layerActive(p.owner, &ownerLayer);
        const EffectParams& pr = ownerLayer ? ownerLayer->params : descriptorOf(p.owner).defaults;
        const double d = (p.monitorIndex >= 0 && p.monitorIndex < int(snap.monitors.size())) ? snap.monitors[p.monitorIndex].dpiScale : 1.0;

        // Snowflakes, petals and leaves play with the pointer (unless E44 drives a field of its own).
        const bool cursorPlay = (p.sprite == SpriteKind::Snowflake || isBotanical(p.sprite)) && cursor.valid &&
                                pr.cursorInteraction && !hasE44;
        if (p.perchCooldown > 0.0) p.perchCooldown -= h;
        if (p.perched) {
            // Resting on the pointer: balanced on the tip for a while, or sliding down the arrow's slanted edge.
            p.perchHold -= h;
            if (p.perchDx > 1.5 * d) p.perchDx += 14.0 * d * h;
            p.perchDy = std::max(0.0, p.perchDx) * 0.9 - p.sizePx * 0.32;
            const bool shaken = cursorSpeed > 380.0 * d;
            if (!cursorPlay || shaken || p.perchHold <= 0.0 || p.perchDx > 13.0 * d) {
                p.perched = false;
                --perchedCount;
                p.perchCooldown = 0.7;
                if (shaken) {  // flicked off with part of the pointer's swing
                    p.vx = std::clamp(cursorVx_ * 0.6, -700.0 * d, 700.0 * d) + randRange(-40.0, 40.0) * d;
                    p.vy = std::min(0.0, cursorVy_ * 0.5) - randRange(40.0, 120.0) * d;
                } else {       // slips off the edge
                    p.vx = (p.perchDx >= 0.0 ? 1.0 : -1.0) * randRange(20.0, 45.0) * d;
                    p.vy = randRange(10.0, 30.0) * d;
                }
            } else {
                p.age = std::min(p.age, p.lifetime * 0.6);
                p.x = cursor.x + p.perchDx;
                p.y = cursor.y + p.perchDy;
                p.vx = cursorVx_;
                p.vy = cursorVy_;
                continue;
            }
        }

        if (p.role != RoleNone && stepThemedParticle(p, h, snap, perf)) continue;

        // Material-specific aerodynamic parameters (PHY-02): terminal velocity v_term = grav / drag.
        double grav = 160.0 * pr.gravity * pr.speed * d;
        double themeFlutter = 0.0;
        double drag = 1.6;
        double turbAmp = 45.0 * d;
        double maxSpeed = 480.0 * d;

        switch (p.sprite) {
        case SpriteKind::Snowflake: grav = 150.0 * pr.gravity * pr.speed * d; drag = 1.6; turbAmp = 55.0 * d; maxSpeed = 220.0 * d; break;
        case SpriteKind::GoldenMaiWhole: grav = 210.0 * pr.gravity * pr.speed * d; drag = 1.4; turbAmp = 72.0 * d; maxSpeed = 260.0 * d; break;
        case SpriteKind::GoldenMaiPetal: grav = 175.0 * pr.gravity * pr.speed * d; drag = 2.0; turbAmp = 95.0 * d; maxSpeed = 200.0 * d; break;
        case SpriteKind::PeachBlossomWhole: grav = 185.0 * pr.gravity * pr.speed * d; drag = 1.5; turbAmp = 82.0 * d; maxSpeed = 240.0 * d; break;
        case SpriteKind::PeachBlossomPetal: grav = 165.0 * pr.gravity * pr.speed * d; drag = 2.2; turbAmp = 105.0 * d; maxSpeed = 190.0 * d; break;
        case SpriteKind::SakuraPetal: grav = 155.0 * pr.gravity * pr.speed * d; drag = 2.1; turbAmp = 135.0 * d; maxSpeed = 195.0 * d; break;
        case SpriteKind::AutumnLeaf: grav = 225.0 * pr.gravity * pr.speed * d; drag = 1.3; turbAmp = 110.0 * d; maxSpeed = 300.0 * d; break;
        case SpriteKind::RainStreak: grav = 420.0 * pr.speed * d; drag = 0.2; turbAmp = 0.0; maxSpeed = 1200.0 * d; break;
        case SpriteKind::HailPellet: grav = 520.0 * pr.speed * d; drag = 0.15; turbAmp = 0.0; maxSpeed = 1100.0 * d; break;
        case SpriteKind::Bubble:
        case SpriteKind::Balloon: grav = -110.0 * pr.speed * d; drag = 1.4; turbAmp = 48.0 * d; maxSpeed = 180.0 * d; break;
        case SpriteKind::Ember: grav = -145.0 * pr.speed * d; drag = 1.1; turbAmp = 85.0 * d; maxSpeed = 260.0 * d; break;
        case SpriteKind::Firefly:
        case SpriteKind::StarPoint:
        case SpriteKind::MagicMote:
        case SpriteKind::DustMote: grav = 0.0; drag = 1.8; turbAmp = 64.0 * d; maxSpeed = 140.0 * d; break;
        case SpriteKind::DigitalGlyph:
        case SpriteKind::ShootingStar: grav = 0.0; drag = 0.0; turbAmp = 0.0; maxSpeed = 900.0 * d; break;
        case SpriteKind::Heart: grav = -95.0 * pr.speed * d; drag = 1.7; turbAmp = 42.0 * d; maxSpeed = 160.0 * d; break;
        default: themedMaterial(p, pr, d, grav, drag, turbAmp, maxSpeed, themeFlutter); break;
        }
        // Thrown off a moving window: snow falls as a lump (a strong pull, little air drag) and a petal keeps most of
        // its throw, so what the window flung carries on as it was moving and then drops, instead of stopping dead.
        const bool flung = p.fling > 0.0;
        if (flung) {
            p.fling = std::max(0.0, p.fling - h);
            const bool lump = p.sprite == SpriteKind::Snowflake;
            grav = std::max(grav, (lump ? 4400.0 : 1300.0) * pr.gravity * d);
            drag = lump ? 0.35 : 0.9;
            turbAmp *= 0.25;
            maxSpeed = std::max(maxSpeed, 2000.0 * d);
        }

        const double windTargetVx = pr.windDirection * 180.0 * pr.windStrength * d;
        const double windForceX = (p.sprite == SpriteKind::DigitalGlyph || p.sprite == SpriteKind::ShootingStar)
            ? 0.0 : 1.4 * (windTargetVx - p.vx);

        // Distinct flutter oscillation for Sakura vs Golden Mai vs Peach Blossom.
        double flutterX = 0.0;
        if (!reduceMotion_ && !flung) {
            if (p.sprite == SpriteKind::SakuraPetal) flutterX = std::sin(simTime_ * 3.8 + p.phase) * 110.0 * d;
            else if (p.sprite == SpriteKind::GoldenMaiPetal || p.sprite == SpriteKind::GoldenMaiWhole)
                flutterX = std::sin(simTime_ * 2.4 + p.phase) * 65.0 * d;
            else if (p.sprite == SpriteKind::PeachBlossomPetal || p.sprite == SpriteKind::PeachBlossomWhole)
                flutterX = std::sin(simTime_ * 3.1 + p.phase) * 82.0 * d;
            else if (p.sprite == SpriteKind::AutumnLeaf)
                flutterX = std::sin(simTime_ * 2.0 + p.phase) * 95.0 * d;
        }

        if (!reduceMotion_ && !flung) flutterX += themeFlutter;
        const double turb = reduceMotion_ ? 0.0 : coherentNoise(p.x, p.y, simTime_, p.seed) * turbAmp;
        double ax = windForceX + flutterX + turb;
        // A tumbling flat body falls slower face-down than edge-on (same mean rate), and glides sideways while tilted.
        double gravFace = 1.0;
        if (p.tumbleRate != 0.0) {
            p.tumble = wrapAngle(p.tumble + p.tumbleRate * h);
            const double c = std::cos(p.tumble);
            gravFace = 1.25 - 0.5 * c * c;
            ax += std::sin(2.0 * p.tumble) * (p.sprite == SpriteKind::AutumnLeaf ? 70.0 : 46.0) * d;
        }
        double ay = grav * gravFace + (p.sprite == SpriteKind::Firefly || p.sprite == SpriteKind::MagicMote ? coherentNoise(p.y, p.x, simTime_, p.seed + 7u) * turbAmp : 0.0);

        // Pointer wake: a moving pointer drags the air around it, so nearby items are carried along its path and
        // then drift back to their fall; just ahead of the tip the air parts around it.
        double wakeCap = 0.0;
        if (cursorPlay) {
            const double R = std::max(24.0, pr.cursorRadiusDip * 0.75) * d;
            const double dx = p.x - cursor.x, dy = p.y - cursor.y;
            const double dist = std::sqrt(dx * dx + dy * dy + 16.0);
            if (dist < R) {
                const double f = (1.0 - dist / R) * (1.0 - dist / R) * (reduceMotion_ ? 0.4 : 1.0);
                const double cvx = std::clamp(cursorVx_, -1600.0 * d, 1600.0 * d);
                const double cvy = std::clamp(cursorVy_, -1600.0 * d, 1600.0 * d);
                ax += (cvx - p.vx) * 5.0 * f + (dx / dist) * 90.0 * d * f;
                ay += (cvy - p.vy) * 5.0 * f + (dy / dist) * 45.0 * d * f;
                p.omega = std::clamp(p.omega + (cvx * dy - cvy * dx) / (dist * R) * 6.0 * f * h, -9.0, 9.0);
                wakeCap = f * std::hypot(cvx, cvy) * 0.9;
            }
        }

        // Cursor radial field (PHY-03, E44, E19, E17 bubble pop): softened near zero so never NaN.
        if (!cursorPlay && cursor.valid && (hasE44 || pr.cursorInteraction || p.sprite == SpriteKind::MagicMote || p.sprite == SpriteKind::Bubble)) {
            const double rad = (hasE44 ? attractLayer->params.cursorRadiusDip : pr.cursorRadiusDip) * d;
            const double dx = cursor.x - p.x, dy = cursor.y - p.y;
            const double distSq = dx * dx + dy * dy;
            if (distSq < rad * rad) {
                if (p.sprite == SpriteKind::Bubble && distSq < (p.sizePx * 0.7) * (p.sizePx * 0.7)) {
                    // Bubble pops softly on cursor contact (E17-AC).
                    p.active = false;
                    --activeParticleCount_;
                    continue;
                }
                const double dist = std::sqrt(distSq + 64.0);  // Softening prevents zero-divide / NaN
                const double falloff = 1.0 - std::sqrt(distSq) / std::max(1.0, rad);
                // Fireflies shy away from a moving pointer and gather around one left still.
                const double fireflyPull = cursorStillSec_ > 1.2 ? 0.45 : -0.55;
                const double strength = hasE44 ? attractLayer->params.cursorStrength : (p.sprite == SpriteKind::Firefly ? fireflyPull : pr.cursorStrength * 0.5);
                const double forceMag = std::clamp(strength * 420.0 * falloff * d, -500.0 * d, 500.0 * d);
                ax += (dx / dist) * forceMag;
                ay += (dy / dist) * forceMag;
            }
        }

        // E53 Black Hole: everything nearby spirals in and is gone at the centre.
        if (ambient_.backdrop[int(BackdropStyle::BlackHole)] > 0.05 && p.monitorIndex >= 0 && p.monitorIndex < int(snap.monitors.size())) {
            const Rect& mb = snap.monitors[p.monitorIndex].bounds;
            const double cx = mb.x + mb.w * 0.70, cy = mb.y + mb.h * 0.30;
            const double R = std::min(mb.w, mb.h) * 0.42;
            const double dx = cx - p.x, dy = cy - p.y;
            const double dist = std::sqrt(dx * dx + dy * dy + 1.0);
            if (dist < 16.0 * d) {
                p.active = false;
                --activeParticleCount_;
                continue;
            }
            if (dist < R) {
                const double f = (1.0 - dist / R) * ambient_.backdrop[int(BackdropStyle::BlackHole)] * 900.0 * d;
                ax += (dx / dist) * f - (dy / dist) * f * 0.8;  // inward plus a swirl
                ay += (dy / dist) * f + (dx / dist) * f * 0.8;
                p.omega += 3.0 * h;
            }
        }

        const double damp = std::exp(-drag * h);
        p.vx = (p.vx + ax * h) * damp;
        p.vy = (p.vy + ay * h) * damp;
        const double spd = std::hypot(p.vx, p.vy);
        maxSpeed = std::max(maxSpeed, wakeCap);
        if (spd > maxSpeed && spd > 1e-6) { p.vx *= maxSpeed / spd; p.vy *= maxSpeed / spd; }

        double nx = p.x + p.vx * h;
        double ny = p.y + p.vy * h;
        p.angle = wrapAngle(p.angle + p.omega * h);

        // Landing on the pointer: the tip and the arrow's slanted right edge catch what falls onto them.
        if (cursorPlay && p.perchCooldown <= 0.0 && perchedCount < kMaxPerched && cursorSpeed < 380.0 * d && ny > p.y) {
            const double lx = nx - cursor.x;
            if (lx > -2.0 * d && lx < 10.0 * d) {
                const double surf = cursor.y + std::max(0.0, lx) * 0.9 - p.sizePx * 0.32;
                if (p.y <= surf + 2.0 * d && ny >= surf) {
                    p.perched = true;
                    ++perchedCount;
                    p.perchDx = lx;
                    p.perchDy = surf - cursor.y;
                    p.perchHold = p.sprite == SpriteKind::Snowflake ? randRange(2.0, 5.0) : randRange(3.0, 8.0);
                    p.x = nx;
                    p.y = surf;
                    p.vx = p.vy = 0.0;
                    if (p.tumbleRate != 0.0) p.tumble = std::cos(p.tumble) < 0.0 ? kPi - 1.1 : 1.1;  // lying, seen aslant
                    continue;
                }
            }
        }

        // Swept window-aware collision (COL-03, PHY-03).
        if (p.canCollide) {
            const auto hit = collision_.sweep(p.x, p.y, nx, ny, std::max(1.5, p.sizePx * 0.25), h, p.sideCollide);
            if (hit.hit && hit.segment) {
                if (p.sprite == SpriteKind::ShootingStar) {
                    // Bursts into a handful of sparks that fall away from the ledge.
                    for (int k = 0; k < 9; ++k) {
                        Particle* s = allocParticle(perf.globalParticleCap());
                        if (!s) break;
                        s->owner = p.owner;
                        s->sprite = SpriteKind::DissolveSpark;
                        s->monitorIndex = p.monitorIndex;
                        s->x = s->prevX = hit.hitX;
                        s->y = s->prevY = hit.hitY - 2.0 * d;
                        const double a = randRange(-kPi * 0.95, -kPi * 0.05);
                        const double v = randRange(60.0, 220.0) * d;
                        s->vx = std::cos(a) * v + p.vx * 0.15;
                        s->vy = std::sin(a) * v;
                        s->sizePx = randRange(2.0, 4.0) * d;
                        s->opacity = p.opacity;
                        s->glow = 0.8;
                        s->lifetime = randRange(0.5, 1.1);
                        s->colorRgb = p.colorRgb;
                    }
                    p.active = false;
                    --activeParticleCount_;
                    continue;
                }
                if (p.sprite == SpriteKind::Snowflake && p.canAccumulate && hit.segment->kind == EdgeKind::Top) {
                    depositSnow(*hit.segment, hit.hitX, 0.45 * p.sizePx, pr.maxDepthDip);
                    p.active = false;
                    --activeParticleCount_;
                    continue;
                }
                if (isBotanical(p.sprite) && p.canAccumulate && hit.segment->kind == EdgeKind::Top) {
                    if (rand01() < 0.65) {
                        depositDiscrete(*hit.segment, hit.hitX, p);
                        p.active = false;
                        --activeParticleCount_;
                        continue;
                    }
                    // Glide cleanly past this ledge instead of re-rolling collision on the next 10 frames.
                    p.canCollide = false;
                    p.vx += randRange(-28.0, 28.0) * d;
                }
                if (p.sprite == SpriteKind::RainStreak) {
                    if (p.canAccumulate && hit.segment->kind == EdgeKind::Top && rand01() < 0.28)
                        depositWaterDroplet(*hit.segment, hit.hitX, d);
                    // Spawn tiny splash droplet on ledge impact.
                    p.sprite = SpriteKind::RainSplash;
                    p.x = hit.hitX; p.y = hit.hitY - 1.5 * d;
                    p.vx = randRange(-65.0, 65.0) * d;
                    p.vy = -randRange(35.0, 90.0) * d;
                    p.sizePx = randRange(2.5, 4.5) * d;
                    p.age = 0.0; p.lifetime = 0.22;
                    p.canCollide = false;
                    continue;
                }
                if ((p.sprite == SpriteKind::HailPellet || p.sprite == SpriteKind::Bubble) && p.bouncesLeft > 0) {
                    // Restitution e <= 1 and tangential friction (PHY-03).
                    const double e = (p.sprite == SpriteKind::HailPellet) ? 0.42 : 0.65;
                    const double relVx = p.vx - hit.segment->vx;
                    const double relVy = p.vy - hit.segment->vy;
                    const double vn = relVx * hit.nx + relVy * hit.ny;
                    if (vn < 0.0) {
                        const double rvx = relVx - (1.0 + e) * vn * hit.nx;
                        const double rvy = relVy - (1.0 + e) * vn * hit.ny;
                        p.vx = rvx * 0.85 + hit.segment->vx;
                        p.vy = rvy * 0.85 + hit.segment->vy;
                        nx = hit.hitX + hit.nx * 2.0;
                        ny = hit.hitY + hit.ny * 2.0;
                        --p.bouncesLeft;
                    }
                }
            }
        }

        // The ground at the bottom of the monitor catches what the windows did not (rain lands in the water there).
        if (p.groundLand) {
            double waterTop = 0.0;
            for (const auto& gw : groundWater_)
                if (gw.monitorIndex == p.monitorIndex) waterTop = gw.level * gw.depthPx;
            const double r = std::max(1.5, p.sizePx * 0.25);
            const auto g = collision_.sweepGround(p.x, p.y, nx, ny, r + waterTop, p.monitorIndex);
            if (g.hit && g.segment) {
                if (p.sprite == SpriteKind::Snowflake) {
                    depositSnow(*g.segment, g.hitX, 0.45 * p.sizePx, pr.maxDepthDip);
                    p.active = false;
                    --activeParticleCount_;
                    continue;
                }
                if (isBotanical(p.sprite)) {
                    depositDiscrete(*g.segment, g.hitX, p);
                    p.active = false;
                    --activeParticleCount_;
                    continue;
                }
                if (p.sprite == SpriteKind::RainStreak) {
                    splashIntoWater(p.monitorIndex, g.hitX, d);
                    p.sprite = SpriteKind::RainSplash;
                    p.x = g.hitX; p.y = g.hitY - waterTop - 1.0 * d;
                    p.vx = randRange(-55.0, 55.0) * d;
                    p.vy = -randRange(50.0, 120.0) * d;
                    p.sizePx = randRange(2.2, 4.0) * d;
                    p.age = 0.0; p.lifetime = 0.26;
                    p.canCollide = false;
                    p.groundLand = false;
                    continue;
                }
            }
        }

        p.x = nx;
        p.y = ny;

        // Free off-screen particles cleanly (PAR-02).
        if (p.monitorIndex >= 0 && p.monitorIndex < int(snap.monitors.size())) {
            const Rect& mb = snap.monitors[p.monitorIndex].bounds;
            const double pad = 90.0 * d;
            if (p.x < mb.x - pad || p.x > mb.right() + pad || p.y < mb.y - pad || p.y > mb.bottom() + pad) {
                p.active = false;
                --activeParticleCount_;
            }
        }
    }

    updateSurfaces(h, snap, perf, cursor);
    updateSnowballs(h, snap, perf, cursor);
    updateGroundWater(h, snap);
    updateEntities(h, snap, cursor);
    updateAmbientAndMotion(h, snap, cursor);
}

int EffectsSimulation::update(double elapsedSec, const SceneSnapshot& snap, const EphemeralCursorInput& cursor, const PerformancePolicy& perf) {
    if (!std::isfinite(elapsedSec) || elapsedSec < 0.0) elapsedSec = 0.0;
    syncSceneChanges(snap);

    // Pointer velocity (smoothed) and how long it has rested: only the last position is kept, never a history.
    if (cursor.valid && cursorPrevValid_ && elapsedSec > 1e-4) {
        const double k = std::min(1.0, elapsedSec / 0.05);
        cursorVx_ += ((cursor.x - cursorPrevX_) / elapsedSec - cursorVx_) * k;
        cursorVy_ += ((cursor.y - cursorPrevY_) / elapsedSec - cursorVy_) * k;
    } else {
        cursorVx_ = cursorVy_ = 0.0;
    }
    cursorStillSec_ = (cursor.valid && std::hypot(cursorVx_, cursorVy_) < 20.0) ? cursorStillSec_ + std::min(elapsedSec, kMaxElapsedInput) : 0.0;
    cursorPrevValid_ = cursor.valid;
    cursorPrevX_ = cursor.x;
    cursorPrevY_ = cursor.y;

    // Cap elapsed input & catch-up steps to prevent post-sleep burst/backlog (PHY-01).
    accumulator_ += std::min(elapsedSec, kMaxElapsedInput);
    int steps = 0;
    while (accumulator_ >= kFixedDt && steps < kMaxStepsPerTick) {
        stepFixed(kFixedDt, snap, cursor, perf);
        accumulator_ -= kFixedDt;
        ++steps;
    }
    if (steps == kMaxStepsPerTick && accumulator_ > kFixedDt) accumulator_ = 0.0;
    return steps;
}

RenderPacket EffectsSimulation::buildRenderPacket(const SceneSnapshot& snap) const {
    RenderPacket pkt;
    pkt.snapshotRevision = snap.revision;
    pkt.simTimeSec = simTime_;
    pkt.scene = snap;
    pkt.excludedRegions = collision_.excludedRegions();

    const double rem = std::clamp(accumulator_, 0.0, kFixedDt);
    pkt.particles.reserve(std::size_t(activeParticleCount_));
    for (const auto& p : particles_) {
        if (!p.active) continue;
        Particle interp = p;
        if (p.perched && cursorPrevValid_) {  // pinned to the latest pointer position, not extrapolated
            interp.x = cursorPrevX_ + p.perchDx;
            interp.y = cursorPrevY_ + p.perchDy;
        } else if (rem > 0.0) {
            interp.x += p.vx * rem;
            interp.y += p.vy * rem;
            interp.angle = wrapAngle(p.angle + p.omega * rem);
            interp.tumble = wrapAngle(p.tumble + p.tumbleRate * rem);
        }
        if (collision_.isExcludedPoint(interp.x, interp.y)) continue;  // Never paint inside excluded app (COL-02, M-14)
        pkt.particles.push_back(interp);
    }
    pkt.snowBanks = snowBanks_;
    pkt.discreteDeposits = discreteDeposits_;
    // What lies on a window is drawn where the window is this frame (the scene is read every frame while windows
    // move), not where it was at the last 60 Hz step: otherwise it trails a dragged window in steps.
    {
        WindowGeom groundGeom;
        for (auto& b : pkt.snowBanks) {
            const WindowGeom* w = resolveSurface(snap, b.surface, groundGeom);
            if (!w || isGroundSurface(b.surface)) continue;
            b.originX = w->bounds.x + b.slideX + b.slideV * rem;
            b.originY = w->bounds.y;
        }
        for (auto& dep : pkt.discreteDeposits) dep.localX += dep.slideV * rem;
    }
    pkt.waterDroplets = waterDroplets_;
    if (rem > 0.0) {
        for (auto& dr : pkt.waterDroplets) dr.localY += dr.vy * rem;
    }
    pkt.snowballs = snowballs_;
    if (rem > 0.0) {
        for (auto& b : pkt.snowballs)
            if (b.falling) { b.x += b.vx * rem; b.y += b.vy * rem; }
    }
    {
        WindowGeom groundGeom;
        for (auto& ball : pkt.snowballs) {  // resting balls and snowmen ride along the same way
            if (ball.falling || isGroundSurface(ball.surface)) continue;
            const WindowGeom* w = resolveSurface(snap, ball.surface, groundGeom);
            if (!w) continue;
            for (const auto& b : snowBanks_) {
                if (b.surface != ball.surface || !b.hasLast) continue;
                ball.x += w->bounds.x - b.lastBounds.x;
                ball.y += w->bounds.y - b.lastBounds.y;
                break;
            }
        }
    }
    pkt.groundWater = groundWater_;
    pkt.waterRipples = waterRipples_;
    if (rem > 0.0) {
        for (auto& r : pkt.waterRipples) r.age = std::min(r.lifetime, r.age + rem);
    }
    pkt.frostSurfaces = frostSurfaces_;
    pkt.entities = entities_;
    if (rem > 0.0) {
        for (auto& e : pkt.entities) {
            if (e.kind == EntityKind::Butterfly || e.kind == EntityKind::SeaCreature || e.kind == EntityKind::Flyer) {
                if (e.state != EntityState::Perch && e.state != EntityState::Hidden) { e.x += e.vx * rem; e.y += e.vy * rem; }
            } else if (e.state == EntityState::Fall) {
                e.y += e.vy * rem;
            }
        }
    }
    pkt.motionOutlines = motionOutlines_;
    pkt.ripples = ripples_;
    if (rem > 0.0) {
        for (auto& r : pkt.ripples) r.age = std::min(r.lifetime, r.age + rem);
    }
    pkt.cursorTrail = cursorTrail_;
    pkt.ambient = ambient_;
    pkt.banner = banner_;
    return pkt;
}

}  // namespace mc::effects
