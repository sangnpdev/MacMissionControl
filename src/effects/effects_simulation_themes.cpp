// Event Theme building blocks E46-E57 (26-EVENT-THEMES.md): the parts of EffectsSimulation that only themes use.
// Same contract as effects_simulation.cpp: pure, fixed step, bounded, Reduce Motion respected, never a flash.
#include "effects/effects_simulation.h"

#include <algorithm>
#include <cmath>

namespace mc::effects {

namespace {

constexpr double kPi = 3.14159265358979323846;

constexpr std::uint32_t kFireworkClassic[] = {0xF43F5E, 0xF59E0B, 0x22D3EE, 0xA3E635, 0xC084FC, 0xF472B6, 0x60A5FA};
constexpr std::uint32_t kFireworkGold[] = {0xFDE68A, 0xFBBF24, 0xFCD34D, 0xFFF7D6};
constexpr std::uint32_t kQuantumColors[] = {0x22D3EE, 0xA78BFA, 0x60A5FA, 0xF0ABFC};
constexpr std::uint32_t kMusicColors[] = {0xF472B6, 0xA78BFA, 0x22D3EE, 0xFBBF24};

double noise1(double t, std::uint32_t seed) {
    const double s = double(seed & 1023u) * 0.031;
    return std::sin(t * 1.3 + s) * 0.6 + std::sin(t * 2.9 + s * 1.7) * 0.4;
}

// Water line of the calm strip at the bottom of the work area (E48 lanterns, E52 dragon boat).
double waterLineY(const MonitorGeom& m) { return m.workArea.bottom() - 13.0 * m.dpiScale; }

struct DriftSpec {
    SpriteKind sprite;
    double sizeLo, sizeHi;   // DIP
    double vyLo, vyHi;       // DIP/s, negative rises
    double tumbleLo, tumbleHi;
    double lifeLo, lifeHi;
    int variants;
    bool fromBottom;
};

DriftSpec driftSpec(DriftStyle s) {
    switch (s) {
    case DriftStyle::LuckyEnvelope: return {SpriteKind::LuckyEnvelope, 16, 24, 40, 80, 1.6, 3.2, 16, 26, 1, false};
    case DriftStyle::LotusPetal: return {SpriteKind::LotusPetal, 12, 18, 28, 60, 3.4, 5.8, 18, 30, 1, false};
    case DriftStyle::BambooLeaf: return {SpriteKind::BambooLeaf, 16, 26, 45, 90, 2.2, 4.2, 16, 26, 1, false};
    case DriftStyle::Clover: return {SpriteKind::Clover, 12, 18, 35, 70, 2.4, 4.4, 16, 28, 1, false};
    case DriftStyle::GoldCoin: return {SpriteKind::GoldCoin, 10, 16, 90, 160, 6.0, 10.0, 10, 16, 1, false};
    case DriftStyle::GoldStar: return {SpriteKind::GoldStar, 10, 16, 30, 60, 1.0, 2.0, 18, 30, 1, false};
    case DriftStyle::WhiteFeather: return {SpriteKind::WhiteFeather, 18, 28, 18, 36, 0.5, 1.2, 26, 40, 1, false};
    case DriftStyle::TulipPetal: return {SpriteKind::TulipPetal, 12, 18, 30, 62, 3.4, 5.6, 18, 30, 1, false};
    case DriftStyle::MarigoldPetal: return {SpriteKind::MarigoldPetal, 9, 14, 30, 62, 3.8, 6.2, 18, 30, 1, false};
    case DriftStyle::Candy: return {SpriteKind::Candy, 12, 18, 60, 110, 2.0, 4.0, 12, 20, 3, false};
    case DriftStyle::PaperLetter: return {SpriteKind::PaperLetter, 16, 22, 40, 80, 1.6, 3.0, 16, 26, 1, false};
    case DriftStyle::CrystalHeart: return {SpriteKind::CrystalHeart, 12, 20, -60, -30, 0.0, 0.0, 16, 26, 1, true};
    case DriftStyle::GlowSpore: return {SpriteKind::GlowSpore, 6, 12, -30, -12, 0.0, 0.0, 14, 24, 1, true};
    case DriftStyle::WhiteChocolate: return {SpriteKind::WhiteChocolate, 10, 15, 60, 100, 2.0, 3.6, 12, 20, 1, false};
    case DriftStyle::GraduationCap: return {SpriteKind::GraduationCap, 18, 26, -520, -380, 2.5, 5.0, 10, 16, 1, true};
    case DriftStyle::PixelCoin: return {SpriteKind::PixelCoin, 12, 18, 80, 140, 5.0, 8.0, 10, 18, 1, false};
    case DriftStyle::Count: break;
    }
    return {SpriteKind::GoldStar, 10, 16, 30, 60, 1.0, 2.0, 18, 30, 1, false};
}

struct FlyerSpec {
    SpriteKind sprite;
    double sizeDip, speedDip;
    double bandLo, bandHi;   // vertical band, fraction of the work area height
    double bobAmp, bobHz;    // DIP, Hz
    double flapHz;           // wing beat (drawn as a vertical squash)
};

FlyerSpec flyerSpec(FlyerStyle s) {
    switch (s) {
    case FlyerStyle::Dove: return {SpriteKind::Dove, 44, 95, 0.10, 0.45, 14, 0.35, 3.2};
    case FlyerStyle::PaperPlane: return {SpriteKind::PaperPlane, 36, 140, 0.12, 0.55, 26, 0.22, 0.0};
    case FlyerStyle::Bat: return {SpriteKind::Bat, 34, 120, 0.08, 0.40, 22, 0.9, 6.5};
    case FlyerStyle::Ghost: return {SpriteKind::Ghost, 46, 42, 0.20, 0.65, 18, 0.25, 0.0};
    case FlyerStyle::LacBird: return {SpriteKind::LacBird, 64, 100, 0.08, 0.35, 12, 0.3, 1.8};
    case FlyerStyle::ReindeerSleigh: return {SpriteKind::ReindeerSleigh, 120, 165, 0.06, 0.22, 16, 0.4, 0.0};
    case FlyerStyle::GoldenCarp: return {SpriteKind::GoldenCarp, 58, 62, 0.35, 0.85, 10, 0.5, 1.2};
    case FlyerStyle::Jellyfish: return {SpriteKind::Jellyfish, 54, 26, 0.10, 0.90, 0, 0.0, 0.8};
    case FlyerStyle::SkyWhale: return {SpriteKind::SkyWhale, 270, 34, 0.22, 0.50, 18, 0.12, 0.0};
    case FlyerStyle::Count: break;
    }
    return {SpriteKind::Dove, 44, 95, 0.10, 0.45, 14, 0.35, 3.2};
}

}  // namespace

// ---------- Banner, audio, counters ----------

void EffectsSimulation::setBanner(const std::string& text, long long remainingSec) {
    if (text != bannerText_) {
        bannerText_ = text;
        bannerShownFor_ = 0.0;
    }
    if (remainingSec < 0 && bannerRemaining_ >= 0) bannerShownFor_ = 0.0;  // the countdown just reached zero
    bannerRemaining_ = remainingSec;
}

bool EffectsSimulation::wantsAudioLevel() const { return layerActive(EffectId::E57_MusicPulse); }

int EffectsSimulation::fireworkBurstsLastSecond(int monitorIndex) const {
    int n = 0;
    for (const auto& [mi, t] : fireworkBursts_)
        if (mi == monitorIndex && simTime_ - t < 1.0) ++n;
    return n;
}

// ---------- Spawning ----------

void EffectsSimulation::spawnThemeParticles(const EffectLayerConfig& layer, double h, const SceneSnapshot& snap,
                                            const PerformancePolicy& perf, int& burstBudget) {
    const auto& pr = layer.params;
    if (snap.monitors.empty() || burstBudget <= 0) return;
    std::vector<int> mons;
    for (int m = 0; m < int(snap.monitors.size()); ++m)
        if (snap.monitors[m].enabled && !snap.monitors[m].bounds.empty()) mons.push_back(m);
    if (mons.empty()) return;
    const double qScale = perf.spawnScale() * (reduceMotion_ ? 0.35 : 1.0);
    const int globalCap = perf.globalParticleCap();
    double& acc = spawnAccum_[int(layer.effectId) * 256 + int(pr.style)];
    auto take = [&](double ratePerMonitor) {
        acc += ratePerMonitor * double(mons.size()) * h;
        int n = int(std::floor(acc));
        acc -= double(n);
        if (n > burstBudget) { n = burstBudget; acc = 0.0; }
        return n;
    };
    auto pickMon = [&]() { return mons[std::size_t(rand01() * double(mons.size())) % mons.size()]; };
    auto start = [&](Particle* p, int mi) {
        --burstBudget;
        p->owner = layer.effectId;
        p->monitorIndex = mi;
        p->opacity = pr.opacity;
        p->glow = pr.glow;
        p->adhesion = pr.adhesion;
        p->phase = randRange(0.0, 2.0 * kPi);
        p->canCollide = false;
        p->canAccumulate = false;
    };

    switch (layer.effectId) {
    case EffectId::E07_Rain: {  // Liquid Glass: beads appear on the windows and slide down slowly
        const int n = take(5.0 * pr.density * qScale);
        const auto& tops = collision_.topSegments();
        for (int i = 0; i < n && !tops.empty() && waterDroplets_.size() < 512; ++i) {
            const auto& seg = tops[std::size_t(rand01() * double(tops.size())) % tops.size()];
            if (seg.isGround || seg.isTaskbar) continue;
            WindowGeom ground;
            const WindowGeom* w = resolveSurface(snap, seg.surface, ground);
            if (!w || w->minimized || w->bounds.h < 80.0) continue;
            WaterDropletState d;
            d.surface = seg.surface;
            d.monitorIndex = seg.monitorIndex;
            d.zOrder = seg.zOrder;
            d.dpiScale = seg.dpiScale;
            d.localX = randRange(seg.start, seg.end) - w->bounds.x;
            d.localY = randRange(10.0, w->bounds.h * 0.7);
            d.volume = randRange(0.25, 0.9);
            d.vy = 0.0;
            d.maxAge = randRange(8.0, 16.0);
            waterDroplets_.push_back(d);
            --burstBudget;
        }
        return;
    }

    case EffectId::E46_Fireworks: {
        if (reduceMotion_) {
            // Reduce Motion: no rockets, no opening bursts; a few sparkles fade in and out where they are.
            const int n = take(4.0 * pr.density * perf.spawnScale());
            for (int i = 0; i < n; ++i) {
                const int mi = pickMon();
                const auto& mon = snap.monitors[mi];
                Particle* p = allocParticle(globalCap);
                if (!p) break;
                start(p, mi);
                p->role = RoleTwinkle;
                p->sprite = SpriteKind::FireworkSpark;
                p->x = p->prevX = randRange(mon.bounds.x + mon.bounds.w * 0.1, mon.bounds.right() - mon.bounds.w * 0.1);
                p->y = p->prevY = randRange(mon.bounds.y + mon.bounds.h * 0.08, mon.bounds.y + mon.bounds.h * 0.5);
                p->sizePx = randRange(4.0, 8.0) * mon.dpiScale * pr.size;
                p->lifetime = randRange(1.4, 2.4);
                p->colorRgb = pr.style == std::uint8_t(FireworkStyle::Gold) ? kFireworkGold[i % 4] : kFireworkClassic[i % 7];
            }
            return;
        }
        const int n = take(1.6 * pr.density * qScale);
        for (int i = 0; i < n; ++i) {
            const int mi = pickMon();
            if (fireworkBurstsLastSecond(mi) >= 3) continue;
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            p->role = RoleRocket;
            p->sprite = SpriteKind::FireworkSpark;
            p->variant = pr.style;
            const double g = 380.0 * d;
            const double apex = randRange(mon.bounds.y + mon.bounds.h * 0.15, mon.bounds.y + mon.bounds.h * 0.45);
            p->x = p->prevX = randRange(mon.bounds.x + mon.bounds.w * 0.15, mon.bounds.right() - mon.bounds.w * 0.15);
            p->y = p->prevY = mon.bounds.bottom() + 6.0 * d;
            p->vx = randRange(-40.0, 40.0) * d;
            p->vy = -std::sqrt(2.0 * g * std::max(40.0, p->y - apex));
            p->sizePx = 4.5 * d * pr.size;
            p->lifetime = 6.0;
            p->colorRgb = 0xFFF1D6;
            p->glow = 0.9;
        }
        return;
    }

    case EffectId::E47_SkyLanterns: {
        const int n = take(0.9 * pr.density * qScale);
        for (int i = 0; i < n; ++i) {
            const int mi = pickMon();
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            const double depth = rand01();  // far ones are smaller and slower
            p->sprite = SpriteKind::SkyLantern;
            p->variant = pr.style;
            p->x = p->prevX = randRange(mon.bounds.x + 30.0 * d, mon.bounds.right() - 30.0 * d);
            p->y = p->prevY = mon.bounds.bottom() + 30.0 * d;
            p->vx = randRange(-8.0, 8.0) * d;
            p->vy = -randRange(34.0, 58.0) * d * pr.speed * (0.55 + 0.45 * depth);
            p->sizePx = randRange(26.0, 38.0) * d * pr.size * (0.5 + 0.5 * depth);
            p->omega = 0.0;
            p->angle = randRange(-0.08, 0.08);
            p->lifetime = (mon.bounds.h + 80.0 * d) / std::max(1.0, -p->vy) + 1.0;
            p->colorRgb = 0xFFB347;
        }
        return;
    }

    case EffectId::E48_WaterLanterns: {
        for (int mi : mons) {
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            // About (3 + 9 density) lanterns on the water at once: arrivals match the time one takes to cross.
            const double crossSec = mon.workArea.w / (17.0 * d);
            acc += (3.0 + 9.0 * pr.density) / std::max(20.0, crossSec) * qScale * h;
        }
        int n = int(std::floor(acc));
        acc -= double(n);
        n = std::min(n, burstBudget);
        for (int i = 0; i < n; ++i) {
            const int mi = pickMon();
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            p->role = RoleLanternFloat;
            p->sprite = SpriteKind::WaterLantern;
            p->variant = pr.style;
            const bool fromLeft = rand01() < 0.5;
            p->sizePx = randRange(30.0, 42.0) * d * pr.size;
            p->x = p->prevX = fromLeft ? mon.workArea.x - p->sizePx : mon.workArea.right() + p->sizePx;
            p->vx = (fromLeft ? 1.0 : -1.0) * randRange(10.0, 24.0) * d * pr.speed;
            p->anchorY = waterLineY(mon) - p->sizePx * 0.30 + randRange(-3.0, 3.0) * d;
            p->y = p->prevY = p->anchorY;
            p->lifetime = (mon.workArea.w + 2.0 * p->sizePx) / std::abs(p->vx) + 0.5;
            p->colorRgb = 0xFFC76B;
        }
        return;
    }

    case EffectId::E49_ThemedDrift: {
        const DriftStyle style = DriftStyle(std::min<int>(pr.style, int(DriftStyle::Count) - 1));
        const DriftSpec sp = driftSpec(style);
        const double rate = (style == DriftStyle::GraduationCap ? 2.0 : 22.0) * pr.density * qScale;
        const int n = take(rate);
        for (int i = 0; i < n; ++i) {
            const int mi = pickMon();
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            const bool foreground = rand01() < 0.55;
            p->sprite = sp.sprite;
            p->variant = std::uint8_t(int(rand01() * sp.variants) % sp.variants);
            p->x = p->prevX = randRange(mon.bounds.x - 40.0 * d, mon.bounds.right() + 40.0 * d);
            p->y = p->prevY = sp.fromBottom ? mon.bounds.bottom() + randRange(8.0, 30.0) * d : mon.bounds.y - randRange(4.0, 24.0) * d;
            p->vx = randRange(-26.0, 26.0) * d;
            p->vy = randRange(sp.vyLo, sp.vyHi) * d * (sp.vyHi < -200.0 ? 1.0 : pr.speed);
            p->omega = randRange(-2.4, 2.4);
            p->angle = randRange(-kPi, kPi);
            p->sizePx = randRange(sp.sizeLo, sp.sizeHi) * d * pr.size * (foreground ? 1.08 : 0.94);
            p->lifetime = randRange(sp.lifeLo, sp.lifeHi);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : 0xFFFFFF;
            const bool falls = style != DriftStyle::CrystalHeart && style != DriftStyle::GlowSpore;
            p->canCollide = falls && pr.collision && !foreground;
            p->canAccumulate = falls && pr.accumulation && !foreground;
            p->groundLand = falls && pr.accumulation;
            if (style == DriftStyle::GlowSpore) p->glow = 0.8;
            if (style == DriftStyle::GraduationCap) {
                p->x = p->prevX = randRange(mon.bounds.x + mon.bounds.w * 0.1, mon.bounds.right() - mon.bounds.w * 0.1);
                p->vx = randRange(-90.0, 90.0) * d;
                p->omega = randRange(-5.0, 5.0);
            }
            if (sp.tumbleHi > 0.0) {
                p->tumble = randRange(-kPi, kPi);
                p->tumbleRate = randRange(sp.tumbleLo, sp.tumbleHi) * (rand01() < 0.5 ? -1.0 : 1.0) * (reduceMotion_ ? 0.35 : 1.0);
            }
        }
        return;
    }

    case EffectId::E56_QuantumLinks: {
        int have = 0;
        for (const auto& p : particles_) if (p.active && p.role == RoleQuantum) ++have;
        const int target = std::min(64, int(std::lround((16.0 + 40.0 * pr.density) * double(mons.size()))));
        for (int i = have; i < target && burstBudget > 0 && i - have < 8; ++i) {
            const int mi = pickMon();
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            p->role = RoleQuantum;
            p->sprite = SpriteKind::FireworkSpark;
            p->x = p->prevX = randRange(mon.bounds.x, mon.bounds.right());
            p->y = p->prevY = randRange(mon.bounds.y, mon.bounds.bottom());
            const double a = randRange(0.0, 2.0 * kPi);
            p->vx = std::cos(a) * randRange(8.0, 22.0) * d * pr.speed;
            p->vy = std::sin(a) * randRange(8.0, 22.0) * d * pr.speed;
            p->sizePx = randRange(5.0, 9.0) * d * pr.size;
            p->lifetime = randRange(30.0, 60.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kQuantumColors[std::size_t(rand01() * 4.0) % 4];
            p->glow = 0.8;
        }
        return;
    }

    case EffectId::E57_MusicPulse: {
        const double level = ambient_.musicLevel;
        const int n = take((1.5 + 38.0 * level) * pr.density * qScale);
        for (int i = 0; i < n; ++i) {
            const int mi = pickMon();
            const auto& mon = snap.monitors[mi];
            const double d = mon.dpiScale;
            Particle* p = allocParticle(globalCap);
            if (!p) break;
            start(p, mi);
            p->role = RoleMusicMote;
            p->sprite = SpriteKind::FireworkSpark;
            p->x = p->prevX = randRange(mon.bounds.x, mon.bounds.right());
            p->y = p->prevY = mon.bounds.bottom() + 6.0 * d;
            p->vx = randRange(-14.0, 14.0) * d;
            p->vy = -(60.0 + 260.0 * level) * randRange(0.7, 1.2) * d * pr.speed;
            p->sizePx = (4.0 + 12.0 * level) * randRange(0.7, 1.2) * d * pr.size;
            p->lifetime = randRange(2.0, 4.0);
            p->colorRgb = pr.tintRgb ? pr.tintRgb : kMusicColors[std::size_t(rand01() * 4.0) % 4];
            p->glow = 0.9;
        }
        return;
    }

    default:
        return;  // E50-E55 are entities and overlays, not particles
    }
}

// ---------- Materials ----------

bool EffectsSimulation::themedMaterial(const Particle& p, const EffectParams& pr, double d, double& grav, double& drag,
                                       double& turbAmp, double& maxSpeed, double& flutterX) const {
    const double g = pr.gravity * pr.speed * d;
    const double t = simTime_;
    switch (p.sprite) {
    case SpriteKind::LotusPetal:
    case SpriteKind::TulipPetal:
    case SpriteKind::MarigoldPetal:
        grav = 160.0 * g; drag = 2.1; turbAmp = 110.0 * d; maxSpeed = 195.0 * d;
        flutterX = std::sin(t * 3.4 + p.phase) * 90.0 * d;
        return true;
    case SpriteKind::BambooLeaf:
    case SpriteKind::Clover:
        grav = 200.0 * g; drag = 1.4; turbAmp = 100.0 * d; maxSpeed = 280.0 * d;
        flutterX = std::sin(t * 2.2 + p.phase) * 85.0 * d;
        return true;
    case SpriteKind::LuckyEnvelope:
    case SpriteKind::PaperLetter:
        grav = 180.0 * g; drag = 1.7; turbAmp = 80.0 * d; maxSpeed = 240.0 * d;
        flutterX = std::sin(t * 1.8 + p.phase) * 70.0 * d;
        return true;
    case SpriteKind::GoldCoin:
    case SpriteKind::PixelCoin:
        grav = 420.0 * g; drag = 0.7; turbAmp = 20.0 * d; maxSpeed = 520.0 * d;
        return true;
    case SpriteKind::GoldStar:
        grav = 110.0 * g; drag = 2.0; turbAmp = 60.0 * d; maxSpeed = 150.0 * d;
        flutterX = std::sin(t * 1.5 + p.phase) * 40.0 * d;
        return true;
    case SpriteKind::WhiteFeather:  // a pendulum glide, slower than anything else
        grav = 70.0 * g; drag = 2.6; turbAmp = 70.0 * d; maxSpeed = 90.0 * d;
        flutterX = std::sin(t * 1.2 + p.phase) * 120.0 * d;
        return true;
    case SpriteKind::Candy:
    case SpriteKind::WhiteChocolate:
        grav = 300.0 * g; drag = 1.0; turbAmp = 40.0 * d; maxSpeed = 380.0 * d;
        return true;
    case SpriteKind::CrystalHeart:
        grav = -80.0 * pr.speed * d; drag = 1.6; turbAmp = 40.0 * d; maxSpeed = 140.0 * d;
        flutterX = std::sin(t * 1.1 + p.phase) * 30.0 * d;
        return true;
    case SpriteKind::GlowSpore:
        grav = -35.0 * pr.speed * d; drag = 1.9; turbAmp = 55.0 * d; maxSpeed = 70.0 * d;
        return true;
    case SpriteKind::GraduationCap:  // thrown up, then falls back turning over
        grav = 620.0 * pr.gravity * d; drag = 0.6; turbAmp = 20.0 * d; maxSpeed = 900.0 * d;
        return true;
    case SpriteKind::SkyLantern:     // rises at its own steady pace with a slow sway
        grav = 0.0; drag = 0.0; turbAmp = 12.0 * d; maxSpeed = 120.0 * d;
        flutterX = std::sin(t * 0.7 + p.phase) * 10.0 * d;
        return true;
    default:
        return false;
    }
}

// ---------- Themed particle motion ----------

bool EffectsSimulation::stepThemedParticle(Particle& p, double h, const SceneSnapshot& snap, const PerformancePolicy& perf) {
    const bool onMon = p.monitorIndex >= 0 && p.monitorIndex < int(snap.monitors.size());
    const double d = onMon ? snap.monitors[p.monitorIndex].dpiScale : 1.0;
    auto kill = [&] {
        p.active = false;
        --activeParticleCount_;
    };
    auto offscreen = [&](double pad) {
        if (!onMon) return true;
        const Rect& mb = snap.monitors[p.monitorIndex].bounds;
        return p.x < mb.x - pad || p.x > mb.right() + pad || p.y < mb.y - pad || p.y > mb.bottom() + pad;
    };

    switch (p.role) {
    case RoleRocket: {
        const double g = 380.0 * d;
        p.vy += g * h;
        p.vx *= std::exp(-0.4 * h);
        p.x += p.vx * h;
        p.y += p.vy * h;
        // A faint trail of embers behind the rising rocket.
        if (rand01() < 0.6) {
            if (Particle* s = allocParticle(perf.globalParticleCap())) {
                s->owner = p.owner;
                s->role = RoleSpark;
                s->sprite = SpriteKind::FireworkSpark;
                s->variant = 255;  // trail ember: no gravity style
                s->monitorIndex = p.monitorIndex;
                s->x = s->prevX = p.x + randRange(-1.0, 1.0) * d;
                s->y = s->prevY = p.y + randRange(2.0, 5.0) * d;
                s->vx = randRange(-10.0, 10.0) * d;
                s->vy = randRange(10.0, 40.0) * d;
                s->sizePx = randRange(2.0, 3.4) * d;
                s->opacity = p.opacity * 0.7;
                s->glow = 0.6;
                s->lifetime = randRange(0.3, 0.6);
                s->colorRgb = 0xFFD8A8;
            }
        }
        if (p.vy > -30.0 * d) {
            if (fireworkBurstsLastSecond(p.monitorIndex) < 3) burstFirework(p, p.variant, perf);
            kill();
        } else if (offscreen(200.0 * d)) {
            kill();
        }
        return true;
    }
    case RoleSpark: {
        const bool trail = p.variant == 255;
        const bool gold = p.variant == std::uint8_t(FireworkStyle::Gold);
        const double g = (trail ? 0.0 : gold ? 70.0 : 110.0) * d;
        const double drag = trail ? 3.0 : gold ? 1.9 : 1.25;
        const double damp = std::exp(-drag * h);
        p.vx *= damp;
        p.vy = p.vy * damp + g * h;
        p.x += p.vx * h;
        p.y += p.vy * h;
        if (offscreen(60.0 * d)) kill();
        return true;
    }
    case RoleTwinkle:
        return true;
    case RoleLanternFloat: {
        p.x += p.vx * h;
        const double bob = reduceMotion_ ? 0.0 : std::sin(simTime_ * 1.3 + p.phase) * 2.6 * d;
        p.y = p.anchorY + bob;
        p.vy = reduceMotion_ ? 0.0 : std::cos(simTime_ * 1.3 + p.phase) * 1.3 * 2.6 * d;
        p.angle = reduceMotion_ ? 0.0 : std::sin(simTime_ * 0.9 + p.phase * 1.7) * 0.06;
        p.omega = 0.0;
        if (offscreen(120.0 * d)) kill();
        return true;
    }
    case RoleQuantum: {
        if (!onMon) { kill(); return true; }
        const Rect& mb = snap.monitors[p.monitorIndex].bounds;
        if (!reduceMotion_) {
            p.vx += noise1(simTime_ * 0.4, p.seed) * 14.0 * d * h;
            p.vy += noise1(simTime_ * 0.4 + 11.0, p.seed + 3u) * 14.0 * d * h;
        }
        const double cap = (reduceMotion_ ? 8.0 : 26.0) * d;
        const double sp = std::hypot(p.vx, p.vy);
        if (sp > cap) { p.vx *= cap / sp; p.vy *= cap / sp; }
        p.x += p.vx * h;
        p.y += p.vy * h;
        if (p.x < mb.x) { p.x = mb.x; p.vx = std::abs(p.vx); }
        if (p.x > mb.right()) { p.x = mb.right(); p.vx = -std::abs(p.vx); }
        if (p.y < mb.y) { p.y = mb.y; p.vy = std::abs(p.vy); }
        if (p.y > mb.bottom()) { p.y = mb.bottom(); p.vy = -std::abs(p.vy); }
        return true;
    }
    case RoleMusicMote: {
        p.vx += std::sin(simTime_ * 2.0 + p.phase) * 20.0 * d * h;
        p.vy *= std::exp(-0.25 * h);
        p.x += p.vx * h;
        p.y += p.vy * h;
        if (offscreen(60.0 * d)) kill();
        return true;
    }
    default:
        return false;
    }
}

void EffectsSimulation::burstFirework(const Particle& rocket, int style, const PerformancePolicy& perf) {
    fireworkBursts_.erase(std::remove_if(fireworkBursts_.begin(), fireworkBursts_.end(),
                                         [&](const auto& b) { return simTime_ - b.second >= 1.0; }),
                          fireworkBursts_.end());
    fireworkBursts_.push_back({rocket.monitorIndex, simTime_});
    const EffectLayerConfig* layer = nullptr;
    layerActive(EffectId::E46_Fireworks, &layer);
    const double density = layer ? layer->params.density : 0.5;
    const double sizeK = layer ? layer->params.size : 1.0;
    const double d = std::max(0.5, rocket.sizePx / 4.5);
    const FireworkStyle fs = FireworkStyle(std::min(style, int(FireworkStyle::Count) - 1));
    const int count = std::clamp(int(std::lround((40.0 + 50.0 * density) * perf.spawnScale())), 24, 90);
    const std::uint32_t c1 = kFireworkClassic[std::size_t(rand01() * 7.0) % 7];
    const std::uint32_t c2 = kFireworkClassic[std::size_t(rand01() * 7.0) % 7];
    const double speed = randRange(150.0, 230.0) * d;
    for (int i = 0; i < count; ++i) {
        Particle* s = allocParticle(perf.globalParticleCap());
        if (!s) break;
        s->owner = rocket.owner;
        s->role = RoleSpark;
        s->sprite = SpriteKind::FireworkSpark;
        s->variant = std::uint8_t(fs);
        s->monitorIndex = rocket.monitorIndex;
        s->x = s->prevX = rocket.x;
        s->y = s->prevY = rocket.y;
        const double a = (double(i) + rand01() * 0.6) / double(count) * 2.0 * kPi;
        double v = speed;
        switch (fs) {
        case FireworkStyle::Peony: v *= randRange(0.88, 1.0); break;               // a clean round shell
        case FireworkStyle::Gold: v *= randRange(0.55, 1.0); break;                // a soft willow
        default: v *= (i % 3 == 0) ? randRange(0.45, 0.6) : randRange(0.85, 1.0); // two rings
        }
        s->vx = std::cos(a) * v + rocket.vx * 0.2;
        s->vy = std::sin(a) * v + rocket.vy * 0.2;
        s->sizePx = randRange(3.4, 5.6) * d * sizeK;
        s->opacity = rocket.opacity;
        s->glow = 0.9;
        s->lifetime = fs == FireworkStyle::Gold ? randRange(2.0, 2.8) : randRange(1.0, 1.7);
        s->phase = randRange(0.0, 2.0 * kPi);
        s->colorRgb = fs == FireworkStyle::Gold ? kFireworkGold[i % 4]
                    : fs == FireworkStyle::Peony ? (i % 5 == 0 ? 0xFFFFFF : c1)
                                                 : (i % 3 == 0 ? c2 : c1);
    }
}

// ---------- Entities: flyers, ledge decor, walkers ----------

void EffectsSimulation::updateThemeEntities(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor) {
    // Wanted entities per (kind, style), from the active layers.
    struct Want { EntityKind kind; std::uint8_t style; int count; double scale; };
    std::vector<Want> wants;
    for (const auto& l : layers_) {
        const auto& pr = l.params;
        switch (l.effectId) {
        case EffectId::E50_Flyers: {
            const FlyerStyle fs = FlyerStyle(std::min<int>(pr.style, int(FlyerStyle::Count) - 1));
            const bool single = fs == FlyerStyle::SkyWhale || fs == FlyerStyle::ReindeerSleigh;
            wants.push_back({EntityKind::Flyer, pr.style, single ? 1 : std::clamp(int(std::lround(1.0 + 3.0 * pr.density)), 1, 4), pr.size});
            break;
        }
        case EffectId::E51_LedgeDecor:
            wants.push_back({EntityKind::LedgeDecor, pr.style, std::clamp(int(std::lround(2.0 + 5.0 * pr.density)), 1, 8), pr.size});
            break;
        case EffectId::E52_Walkers: {
            const bool boat = pr.style == std::uint8_t(WalkerStyle::DragonBoat);
            wants.push_back({EntityKind::Walker, pr.style, boat ? 1 : std::clamp(int(std::lround(1.0 + 3.0 * pr.density)), 1, 4), pr.size});
            break;
        }
        default: break;
        }
    }
    // Drop entities nobody wants any more, and trim extra ones.
    for (auto it = entities_.begin(); it != entities_.end();) {
        if (int(it->kind) < int(EntityKind::Flyer)) { ++it; continue; }
        int allowed = 0;
        for (const auto& w : wants) if (w.kind == it->kind && w.style == it->style) allowed = w.count;
        int seen = 0;
        for (auto jt = entities_.begin(); jt != it; ++jt) if (jt->kind == it->kind && jt->style == it->style) ++seen;
        if (seen >= allowed) it = entities_.erase(it);
        else ++it;
    }
    for (const auto& w : wants) {
        int have = 0;
        for (const auto& e : entities_) if (e.kind == w.kind && e.style == w.style) ++have;
        for (; have < w.count && int(entities_.size()) < kHardMaxEntitiesGlobal; ++have) {
            DesktopEntity e;
            e.id = nextEntityId_++;
            e.kind = w.kind;
            e.style = w.style;
            e.scale = w.scale;
            e.seed = rng_;
            rand01();
            e.state = EntityState::Hidden;
            e.visible = false;
            e.appear = 0.0;
            e.stateTimer = w.kind == EntityKind::Flyer ? randRange(0.4, 3.0) + double(have) * randRange(2.0, 5.0) : 0.0;
            entities_.push_back(e);
        }
    }

    std::vector<int> mons;
    for (int m = 0; m < int(snap.monitors.size()); ++m)
        if (snap.monitors[m].enabled && !snap.monitors[m].bounds.empty()) mons.push_back(m);
    const auto& tops = collision_.topSegments();
    const double motion = reduceMotion_ ? 0.35 : 1.0;

    // Window top edges that can hold decor: wide enough, not the taskbar or the ground, not at the screen top.
    auto eligible = [&](const ExposedSegment& seg) {
        if (seg.isGround || seg.isTaskbar) return false;
        const double d = seg.dpiScale;
        if (seg.surfaceWidth < 220.0 * d) return false;
        if (seg.monitorIndex < 0 || seg.monitorIndex >= int(snap.monitors.size())) return false;
        if (seg.coord <= snap.monitors[seg.monitorIndex].bounds.y + 24.0 * d) return false;
        // Keep clear of the caption buttons: the right 140 DIP of the window, and the left 24 DIP.
        const double lo = std::max(seg.start, seg.originX + 24.0 * d);
        const double hi = std::min(seg.end, seg.originX + seg.surfaceWidth - 140.0 * d);
        return hi - lo > 40.0 * d;
    };
    auto anchor = [&](DesktopEntity& e) {
        std::vector<const ExposedSegment*> ok;
        for (const auto& seg : tops) if (eligible(seg)) ok.push_back(&seg);
        if (ok.empty()) return false;
        // Spread decor over windows: the k-th entity of a kind starts from a different segment.
        const auto& seg = *ok[std::size_t(e.id * 2654435761u + std::uint32_t(simTime_ * 7.0)) % ok.size()];
        const double d = seg.dpiScale;
        const double lo = std::max(seg.start, seg.originX + 24.0 * d);
        const double hi = std::min(seg.end, seg.originX + seg.surfaceWidth - 140.0 * d);
        e.anchorSurface = seg.surface;
        e.monitorIndex = seg.monitorIndex;
        e.zOrder = seg.zOrder;
        e.dpiScale = seg.dpiScale;
        e.localX = randRange(lo, hi) - seg.originX;
        e.x = seg.originX + e.localX;
        e.y = seg.coord;
        e.tilt = e.tiltV = 0.0;
        e.appear = 0.0;
        e.vy = 0.0;
        e.facing = rand01() < 0.5 ? -1 : 1;
        return true;
    };
    // Under-damped spring toward a target: a pop-in that overshoots a little and settles (like a macOS dock bounce).
    auto springTo = [&](double& v, double& vel, double target, double k, double c) {
        if (reduceMotion_) { v = target; vel = 0.0; return; }
        vel += ((target - v) * k - vel * c) * h;
        v += vel * h;
    };

    for (auto& e : entities_) {
        if (int(e.kind) < int(EntityKind::Flyer)) continue;
        e.animPhase += h * motion;

        if (e.kind == EntityKind::Flyer) {
            const FlyerStyle fs = FlyerStyle(std::min<int>(e.style, int(FlyerStyle::Count) - 1));
            const FlyerSpec sp = flyerSpec(fs);
            if (e.state == EntityState::Hidden) {
                e.visible = false;
                e.stateTimer -= h;
                if (e.stateTimer > 0.0 || mons.empty()) continue;
                const int mi = mons[std::size_t(e.id + std::uint32_t(simTime_)) % mons.size()];
                const auto& mon = snap.monitors[mi];
                const double d = mon.dpiScale;
                const Rect& wa = mon.workArea;
                e.monitorIndex = mi;
                e.dpiScale = float(d);
                e.state = EntityState::Fly;
                e.visible = true;
                e.opacity = 1.0;
                e.facing = rand01() < 0.5 ? -1 : 1;
                const double size = sp.sizeDip * d * e.scale;
                e.localY = wa.y + wa.h * randRange(sp.bandLo, sp.bandHi);  // the line it flies along
                if (fs == FlyerStyle::Jellyfish) {                          // rises from the bottom
                    e.x = randRange(wa.x + wa.w * 0.1, wa.right() - wa.w * 0.1);
                    e.localX = e.x;
                    e.y = wa.bottom() + size;
                    e.vx = 0.0;
                    e.vy = -sp.speedDip * d * motion;
                } else {
                    e.x = e.facing > 0 ? wa.x - size : wa.right() + size;
                    e.y = e.localY;
                    e.vx = double(e.facing) * sp.speedDip * d * randRange(0.85, 1.15) * motion;
                    e.vy = fs == FlyerStyle::GoldenCarp ? -0.45 * std::abs(e.vx) : 0.0;  // the carp swims up to the sky
                    if (fs == FlyerStyle::GoldenCarp) e.localY = wa.bottom() - wa.h * 0.05;
                }
                continue;
            }
            if (e.monitorIndex < 0 || e.monitorIndex >= int(snap.monitors.size()) || !snap.monitors[e.monitorIndex].enabled) {
                e.state = EntityState::Hidden;
                e.stateTimer = 2.0;
                continue;
            }
            const auto& mon = snap.monitors[e.monitorIndex];
            const double d = mon.dpiScale;
            const Rect& wa = mon.workArea;
            const double size = sp.sizeDip * d * e.scale;
            const double prevX = e.x, prevY = e.y;
            if (fs == FlyerStyle::Jellyfish) {
                // Pulses up: quick push on each beat, drifting between beats.
                const double beat = 0.5 + 0.5 * std::sin(e.animPhase * 2.0 * kPi * sp.flapHz);
                e.y += e.vy * (0.4 + 1.2 * beat) * h;
                e.x = e.localX + std::sin(e.animPhase * 0.6 + double(e.seed & 63u)) * 18.0 * d;
                if (e.y < wa.y - size) { e.state = EntityState::Hidden; e.stateTimer = randRange(2.0, 7.0); }
            } else {
                e.localY += e.vy * h;
                e.x += e.vx * h;
                double bob = std::sin(e.animPhase * 2.0 * kPi * sp.bobHz + double(e.seed & 255u)) * sp.bobAmp * d * motion;
                if (fs == FlyerStyle::Bat) bob += noise1(e.animPhase * 1.7, e.seed) * 26.0 * d * motion;
                if (fs == FlyerStyle::PaperPlane) bob += std::sin(e.animPhase * 0.5) * 30.0 * d * motion;
                // Shy of the pointer: veer a little away from it.
                if (cursor.valid && !reduceMotion_) {
                    const double dx = e.x - cursor.x, dy = (e.localY + bob) - cursor.y;
                    const double dist = std::hypot(dx, dy);
                    if (dist < 140.0 * d && dist > 1.0) e.localY += (dy / dist) * 60.0 * d * h;
                }
                e.y = e.localY + bob;
                if ((e.facing > 0 && e.x > wa.right() + size) || (e.facing < 0 && e.x < wa.x - size) || e.localY < wa.y - size) {
                    e.state = EntityState::Hidden;
                    e.stateTimer = fs == FlyerStyle::SkyWhale ? randRange(18.0, 40.0) : randRange(3.0, 12.0);
                }
            }
            if (h > 0.0) { e.vx = e.state == EntityState::Hidden ? 0.0 : (e.x - prevX) / h; e.vy = (e.y - prevY) / h; }
            if (fs == FlyerStyle::Ghost) e.opacity = 0.65 + 0.25 * std::sin(e.animPhase * 1.4 + double(e.seed & 31u));
            // The sleigh leaves a trail of tiny gold sparkles.
            if (fs == FlyerStyle::ReindeerSleigh && e.state == EntityState::Fly && !reduceMotion_ && rand01() < 18.0 * h) {
                if (Particle* s = allocParticle(kHardMaxParticlesGlobal)) {
                    s->owner = EffectId::E50_Flyers;
                    s->role = RoleSpark;
                    s->sprite = SpriteKind::FireworkSpark;
                    s->variant = 255;
                    s->monitorIndex = e.monitorIndex;
                    s->x = s->prevX = e.x - double(e.facing) * size * 0.45;
                    s->y = s->prevY = e.y + size * 0.1 + randRange(-4.0, 4.0) * d;
                    s->vx = -double(e.facing) * randRange(5.0, 20.0) * d;
                    s->vy = randRange(8.0, 24.0) * d;
                    s->sizePx = randRange(2.2, 4.0) * d;
                    s->opacity = 0.9;
                    s->glow = 0.7;
                    s->lifetime = randRange(0.8, 1.4);
                    s->colorRgb = kFireworkGold[std::size_t(rand01() * 4.0) % 4];
                }
            }
            continue;
        }

        if (e.kind == EntityKind::Walker && e.style == std::uint8_t(WalkerStyle::DragonBoat)) {
            if (mons.empty()) { e.visible = false; continue; }
            if (e.state == EntityState::Hidden) {
                e.visible = false;
                e.stateTimer -= h;
                if (e.stateTimer > 0.0) continue;
                const int mi = mons[std::size_t(e.id) % mons.size()];
                const auto& mon = snap.monitors[mi];
                e.monitorIndex = mi;
                e.dpiScale = mon.dpiScale;
                e.facing = rand01() < 0.5 ? -1 : 1;
                const double size = 130.0 * mon.dpiScale * e.scale;
                e.x = e.facing > 0 ? mon.workArea.x - size : mon.workArea.right() + size;
                e.state = EntityState::Walk;
                e.visible = true;
            }
            if (e.monitorIndex < 0 || e.monitorIndex >= int(snap.monitors.size())) { e.state = EntityState::Hidden; continue; }
            const auto& mon = snap.monitors[e.monitorIndex];
            const double d = mon.dpiScale;
            const double size = 130.0 * d * e.scale;
            // The rowers pull in strokes: the boat surges on each stroke and glides between them.
            const double stroke = 0.6 + 0.4 * std::max(0.0, std::sin(e.animPhase * 2.0 * kPi * 0.8));
            e.vx = double(e.facing) * 55.0 * d * stroke * motion;
            e.x += e.vx * h;
            e.y = waterLineY(mon) + (reduceMotion_ ? 0.0 : std::sin(e.animPhase * 1.6) * 1.5 * d);
            e.tilt = reduceMotion_ ? 0.0 : std::sin(e.animPhase * 1.1) * 0.025;
            if ((e.facing > 0 && e.x > mon.workArea.right() + size) || (e.facing < 0 && e.x < mon.workArea.x - size)) {
                e.state = EntityState::Hidden;
                e.stateTimer = randRange(4.0, 10.0);
            }
            continue;
        }

        // Ledge decor and walkers ride a window's top edge.
        WindowGeom ground;
        const WindowGeom* w = e.anchorSurface.valid() ? resolveSurface(snap, e.anchorSurface, ground) : nullptr;
        bool lost = !w || w->minimized || w->isExcluded || w->isTaskbar;
        if (!lost && w->monitorIndex >= 0 && w->monitorIndex < int(snap.monitors.size()) &&
            w->bounds.y <= snap.monitors[w->monitorIndex].bounds.y + 24.0 * w->dpiScale)
            lost = true;  // maximized or pushed to the top of the screen: nowhere to stand
        if (lost) {
            if (e.visible && e.appear > 0.05 && w && !w->minimized) {
                springTo(e.appear, e.vy, 0.0, 120.0, 16.0);  // shrink away before moving on
                e.x = w->bounds.x + e.localX;
                e.y = w->bounds.y;
                continue;
            }
            e.visible = false;
            e.anchorSurface = {};
            if (!anchor(e)) continue;
            e.visible = true;
            continue;
        }
        e.visible = true;
        e.zOrder = w->zOrder;
        e.dpiScale = w->dpiScale;
        const double d = w->dpiScale;
        springTo(e.appear, e.vy, 1.0, 140.0, 11.0);
        // Hanging things swing when their window is shoved, then settle: a damped spring on the tilt.
        const double push = std::clamp(-w->ax / (2400.0 * d), -1.2, 1.2);
        const double k = e.kind == EntityKind::Walker ? 90.0 : 60.0;
        if (!reduceMotion_) {
            e.tiltV += (-e.tilt * k - e.tiltV * 6.5 + push * k * 0.5) * h;
            e.tilt = std::clamp(e.tilt + e.tiltV * h, -0.7, 0.7);
        } else {
            e.tilt = e.tiltV = 0.0;
        }
        const double minX = 24.0 * d, maxX = std::max(minX + 1.0, w->bounds.w - 140.0 * d);
        if (e.localX > maxX + 1.0 || e.localX < minX - 1.0) {  // the window got narrower: step back in
            e.localX = std::clamp(e.localX, minX, maxX);
        }

        if (e.kind == EntityKind::Walker) {
            const bool rabbit = e.style == std::uint8_t(WalkerStyle::Rabbit);
            e.stateTimer -= h;
            if (cursor.valid && !reduceMotion_ && std::hypot(cursor.x - e.x, cursor.y - (e.y - 14.0 * d)) < 70.0 * d) {
                e.facing = cursor.x < e.x ? 1 : -1;  // startled: off the other way
                e.state = EntityState::Walk;
                e.stateTimer = std::max(e.stateTimer, 1.5);
            }
            if (e.stateTimer <= 0.0) {
                const double r = rand01();
                if (r < 0.6) { e.state = EntityState::Walk; if (rand01() < 0.35) e.facing = -e.facing; e.stateTimer = randRange(2.5, 6.0); }
                else { e.state = EntityState::Idle; e.stateTimer = randRange(1.5, 4.5); }
            }
            if (e.state == EntityState::Walk && !reduceMotion_) {
                // A rabbit moves only while in the air; a pixel critter steps steadily.
                const double hop = rabbit ? std::max(0.0, std::sin(e.animPhase * 2.0 * kPi * 1.6)) : 1.0;
                e.localX += double(e.facing) * (rabbit ? 70.0 : 30.0) * d * hop * h;
            }
            if (e.localX < minX) { e.localX = minX; e.facing = 1; }
            if (e.localX > maxX) { e.localX = maxX; e.facing = -1; }
        }
        e.x = w->bounds.x + e.localX;
        e.y = w->bounds.y;
    }
}

// ---------- Overlays: water strip, backdrop, atmosphere, quantum, music, banner ----------

void EffectsSimulation::updateThemeAmbient(double h, const SceneSnapshot& snap) {
    (void)snap;
    auto approach = [&](double& val, double target, double rate) { val += (target - val) * std::min(1.0, rate * h); };
    double water = 0.0, quantum = 0.0;
    double backdrop[int(BackdropStyle::Count)] = {};
    double atmos[int(AtmosphereStyle::Count)] = {};
    bool glitchAllowed = false;
    const EffectLayerConfig* banner = nullptr;
    for (const auto& l : layers_) {
        const auto& pr = l.params;
        switch (l.effectId) {
        case EffectId::E48_WaterLanterns: water = std::max(water, pr.opacity); break;
        case EffectId::E52_Walkers:
            if (pr.style == std::uint8_t(WalkerStyle::DragonBoat)) water = std::max(water, pr.opacity);
            break;
        case EffectId::E53_SkyBackdrop:
            backdrop[std::min<int>(pr.style, int(BackdropStyle::Count) - 1)] = pr.opacity;
            break;
        case EffectId::E54_ScreenAtmosphere: {
            const int s = std::min<int>(pr.style, int(AtmosphereStyle::Count) - 1);
            atmos[s] = std::min(0.15, 0.15 * pr.opacity / 0.6);  // never stronger than 15 %
            if (s == int(AtmosphereStyle::TintMist) && pr.tintRgb) ambient_.atmosphereTint = pr.tintRgb;
            if (s == int(AtmosphereStyle::Glitch)) glitchAllowed = pr.flashOptIn && !reduceMotion_;
            break;
        }
        case EffectId::E55_TextBanner: banner = &l; break;
        case EffectId::E56_QuantumLinks: quantum = pr.opacity; break;
        default: break;
        }
    }
    approach(ambient_.themeWater, water, 1.2);
    for (int i = 0; i < int(BackdropStyle::Count); ++i) approach(ambient_.backdrop[i], backdrop[i], 0.8);
    for (int i = 0; i < int(AtmosphereStyle::Count); ++i) approach(ambient_.atmosphere[i], atmos[i], 1.0);
    approach(ambient_.quantum, quantum, 1.5);

    // E54 Glitch (opt-in): one short slice now and then, never faster than every 4 s.
    if (glitchAllowed && simTime_ >= nextGlitchAt_) {
        ambient_.glitch = 1.0;
        ambient_.glitchSeed = rand01();
        nextGlitchAt_ = simTime_ + randRange(4.0, 9.0);
    }
    ambient_.glitch = glitchAllowed ? std::max(0.0, ambient_.glitch - h / 0.14) : 0.0;

    // E57: fast attack, slower release, like a VU meter.
    const double target = layerActive(EffectId::E57_MusicPulse) ? audioLevel_ : 0.0;
    approach(ambient_.musicLevel, target, target > ambient_.musicLevel ? 18.0 : 4.0);
    approach(ambient_.musicGlow, ambient_.musicLevel, 6.0);

    // E55 banner.
    bool show = false;
    banner_.countdown = false;
    if (banner) {
        const bool countdownStyle = banner->params.style == std::uint8_t(BannerStyle::Countdown);
        if (countdownStyle && bannerRemaining_ >= 0) {
            banner_.countdown = true;
            // The last hour stays on screen; before that it shows for 12 s every 10 minutes.
            show = bannerRemaining_ <= 3600 || std::fmod(simTime_, 600.0) < 12.0;
            banner_.remainingSec = bannerRemaining_;
        } else {
            banner_.remainingSec = -1;
            show = !bannerText_.empty() && bannerShownFor_ < (countdownStyle ? 20.0 : 10.0);
        }
        banner_.text = bannerText_;
    }
    if (show) bannerShownFor_ += h;
    approach(banner_.alpha, show ? 1.0 : 0.0, show ? 5.0 : 3.0);
    if (reduceMotion_) banner_.rise = 1.0;
    else approach(banner_.rise, show ? 1.0 : 0.0, show ? 6.0 : 2.5);
    if (banner_.alpha < 0.002 && !show) banner_.text.clear();
}

}  // namespace mc::effects
