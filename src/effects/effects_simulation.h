#pragma once
// Shared deterministic fixed-step simulation engine for all Velora Effects (E01-E45).
// Pure C++20 (no <windows.h>): drives both production desktop overlay rendering and Effect Studio preview.
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "effects/effects_collision.h"
#include "effects/effects_types.h"

namespace mc::effects {

enum class SpriteKind : std::uint8_t {
    Snowflake = 0,
    GoldenMaiWhole,
    GoldenMaiPetal,
    PeachBlossomWhole,
    PeachBlossomPetal,
    SakuraPetal,
    AutumnLeaf,
    RainStreak,
    RainSplash,
    WaterDroplet,
    HailPellet,
    Firefly,
    StarPoint,
    ShootingStar,
    Ember,
    Bubble,
    SeaCreature,
    MagicMote,
    DigitalGlyph,
    DustMote,
    Confetti,
    RosePetal,
    Heart,
    Balloon,
    DissolveSpark,
    CursorSpark,
    // Entities & Festive decor
    PetCat,
    PetDog,
    Butterfly,
    Penguin,
    Snowman,
    TetLantern,
    StarLantern,
    Pumpkin,
    FestiveLight,
    // Event Themes (E46-E57) and decor stickers. Painted in effects_sprite_art*.cpp.
    LuckyEnvelope,
    LotusPetal,
    BambooLeaf,
    Clover,
    GoldCoin,
    GoldStar,
    WhiteFeather,
    TulipPetal,
    MarigoldPetal,
    Candy,          // 3 variants
    PaperLetter,
    CrystalHeart,
    GlowSpore,
    WhiteChocolate,
    GraduationCap,
    PixelCoin,
    FireworkSpark,  // tinted glow (white glow orb, coloured per particle)
    SkyLantern,     // 0 paper, 1 star
    WaterLantern,   // 0 lotus, 1 candle
    Dove,
    PaperPlane,
    Bat,
    Ghost,
    LacBird,
    ReindeerSleigh,
    GoldenCarp,
    Jellyfish,
    SkyWhale,
    VietnamFlag,
    WishStrip,      // 3 colours
    DiyaLamp,
    Candle,
    MarigoldGarland,
    EasterEgg,      // 3 patterns
    Sprout,
    CrystalCluster,
    Rabbit,
    PixelCritter,   // 3 creatures
    DragonBoat,
    Moon,           // 0 golden full moon, 1 blood moon, 2 eclipse corona, 3 moon with the jade rabbit
    Planet,         // 0..7 Mercury..Neptune
    BronzeDrum,
    AncientCloud,
    Halo,
    GiftBox,        // 3 colours
    SantaClaus,
    ChristmasTree,
    CandyCane,
    Bell,
    Ornament,       // 3 colours
    Stocking,
    BanhChung,
    Mooncake,
    Rose,
    BirthdayCake,
    PartyHat,
    BalloonSprite,  // 3 colours
    Firecracker,
    Kumquat,
    Count
};

inline constexpr int kSpriteKindCount = int(SpriteKind::Count);

// Variants painted for a sprite kind (1 for single-image kinds).
int spriteVariantCount(SpriteKind k);

struct Particle {
    bool active = false;
    EffectId owner = EffectId::E01_WinterSnow;
    SpriteKind sprite = SpriteKind::Snowflake;
    std::uint8_t variant = 0;
    int monitorIndex = 0;
    double x = 0.0, y = 0.0;
    double prevX = 0.0, prevY = 0.0;
    double vx = 0.0, vy = 0.0;
    double angle = 0.0, omega = 0.0;
    // 3D tumble of a flat petal or leaf about its own axis: the sprite is drawn foreshortened by cos(tumble),
    // edge-on at +-pi/2 and showing its back face (mirrored, a little darker) past it.
    double tumble = 0.0, tumbleRate = 0.0;
    double sizePx = 8.0;
    double opacity = 1.0;
    double glow = 0.0;
    double age = 0.0, lifetime = 10.0;
    double phase = 0.0;
    double adhesion = 0.6;
    std::uint32_t seed = 0;
    std::uint32_t colorRgb = 0xFFFFFF;
    std::uint8_t bouncesLeft = 0;
    bool canCollide = false;
    bool canAccumulate = false;
    bool sideCollide = false;
    bool groundLand = false;  // settles on (or, for rain, splashes into) the ground at the bottom of the monitor
    // Resting on the mouse pointer: offset from its hotspot, time left, and a pause before it can land there again.
    bool perched = false;
    double perchDx = 0.0, perchDy = 0.0, perchHold = 0.0, perchCooldown = 0.0;
    // Seconds left as a thrown clump: shaken off a moving window it keeps that window's momentum and falls like a
    // lump (stronger pull, little drag) until it lands or the time runs out, then drifts like a flake again.
    double fling = 0.0;
    // Event-theme bodies: rockets (E46), lanterns on water (E48), quantum points (E56) keep a home line or a fuse here.
    double anchorY = 0.0;
    std::uint8_t role = 0;    // ParticleRole
};

// What a themed particle is doing (Particle::role); 0 for every E01-E45 particle.
enum ParticleRole : std::uint8_t { RoleNone = 0, RoleRocket, RoleSpark, RoleTwinkle, RoleLanternFloat, RoleQuantum, RoleMusicMote };

struct SnowBankState {
    SurfaceId surface;
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double originX = 0.0, originY = 0.0;
    double width = 0.0;
    double binWidthPx = 6.0;
    double maxDepthPx = 12.0;
    bool isTaskbar = false;
    bool visible = true;
    std::vector<float> mass;       // bounded <= kHardMaxSnowBinsPerSegment
    std::vector<float> roughSeed;  // deterministic per-bin irregular crest factor [0.82, 1.18]
    // The layer as a whole slides along its ledge when the window's push beats friction: bin 0 sits slideX px right
    // of the window's left edge ([0, binWidth) between steps), moving at slideV relative to the window.
    double slideX = 0.0, slideV = 0.0;
    Rect lastBounds;  // the window last step: a resize keeps on screen what still has support
    bool hasLast = false;
};

struct DiscreteDeposit {
    SurfaceId surface;
    EffectId owner = EffectId::E02_GoldenMai;
    SpriteKind sprite = SpriteKind::GoldenMaiWhole;
    std::uint8_t variant = 0;
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double localX = 0.0;  // relative to window originX
    double localY = 0.0;  // relative to window originY (<= 0 sits on top ledge)
    double sizePx = 14.0;
    double angle = 0.0;
    double flatY = 1.0;   // lying flat: screen-space vertical squash after the rotation (1 = upright)
    double shade = 1.0;   // light on the face it shows
    double opacity = 1.0;
    double age = 0.0, maxAge = 28.0;
    double adhesion = 0.6;
    std::uint32_t colorRgb = 0xFFD329;
    bool visible = true;
    double slideV = 0.0;               // sliding along the ledge, relative to the window
    double lastWx = 0.0, lastWy = 0.0, lastW = 0.0;  // the window last step (resize, and where to drop it on close)
    bool hasLast = false;
};

struct WaterDropletState {
    SurfaceId surface;
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double localX = 0.0;
    double localY = 0.0;  // slides downward along exposed window border
    double volume = 1.0;  // merges conservatively; radius = k * cbrt(volume)
    double vy = 0.0;
    double age = 0.0, maxAge = 16.0;
    bool visible = true;
};

// A ball of snow rolled up from a snow bank (or dropped from a window), resting on a surface or falling.
// Three stacked balls make a snowman.
struct SnowballState {
    std::uint32_t id = 0;
    SurfaceId surface;        // surface it rests on; invalid while falling
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double localX = 0.0;      // center, relative to the surface origin, while resting
    double x = 0.0, y = 0.0;  // center in physical px (kept current in both states)
    double vx = 0.0, vy = 0.0;
    double radius = 4.0;
    double spin = 0.0;        // rolling angle (rad), for the surface marks
    double hopY = 0.0, hopV = 0.0;  // a snowman's jump when its window is shaken
    double age = 0.0;
    std::uint32_t below = 0;  // id of the ball this one sits on (0: on the surface)
    std::uint8_t level = 0;   // 0 base, 1 middle, 2 head
    std::uint8_t look = 0;    // snowman hat / face variant
    bool falling = false;
    bool visible = true;
};

// What two resting snowballs do when they touch: alike ones merge, a smaller one climbs onto the top of the bigger
// one's stack (three high makes a snowman), anything else bumps apart.
enum class SnowballContact : std::uint8_t { Merge, Climb, Bump };
inline SnowballContact classifySnowballContact(double bigR, double smallR, bool bigHasRider, bool smallHasRider,
                                               double stackTopR, int stackTopLevel) {
    if (!bigHasRider && !smallHasRider && smallR > bigR * 0.8) return SnowballContact::Merge;
    if (!smallHasRider && stackTopLevel < 2 && smallR <= stackTopR * 1.05 && smallR >= stackTopR * 0.4)
        return SnowballContact::Climb;
    return SnowballContact::Bump;
}

// The water at the bottom of a monitor while it rains: the level rises with the rain and drains when it stops.
struct GroundWaterState {
    int monitorIndex = 0;
    float dpiScale = 1.0f;
    double level = 0.0;       // [0, 1] of the full depth
    double depthPx = 18.0;
};

struct WaterRipple {
    int monitorIndex = 0;
    float dpiScale = 1.0f;
    double x = 0.0;
    double maxRadius = 24.0;
    double age = 0.0, lifetime = 0.9;
};

struct FrostSurfaceState {
    SurfaceId surface;
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    Rect bounds;
    double progress = 0.0;  // [0, 1]
    double maxDepthPx = 42.0;
    std::uint32_t seed = 1;
    bool visible = true;
};

enum class EntityKind : std::uint8_t {
    PetCat,
    PetDog,
    Butterfly,
    Penguin,
    Snowman,
    BloomingMaiBranch,
    LivingVine,
    TetLantern,
    StarLantern,
    Pumpkin,
    SeaCreature,
    Flyer,        // E50, style = FlyerStyle
    LedgeDecor,   // E51, style = DecorStyle
    Walker,       // E52, style = WalkerStyle
};

enum class EntityState : std::uint8_t { Idle, Walk, Sleep, Jump, Fall, Fly, Perch, Grow, Hidden };

struct DesktopEntity {
    std::uint32_t id = 0;
    EntityKind kind = EntityKind::PetCat;
    EntityState state = EntityState::Idle;
    SurfaceId anchorSurface;
    int monitorIndex = 0;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double x = 0.0, y = 0.0;
    double localX = 0.0, localY = 0.0;
    double vx = 0.0, vy = 0.0;
    double stateTimer = 0.0;
    double animPhase = 0.0;
    double growth = 0.0;     // [0, 1] for BloomingMai (E23) & LivingNature (E22)
    double scale = 1.0;
    double opacity = 1.0;
    int facing = 1;          // -1 left, +1 right
    std::uint32_t seed = 0;
    bool visible = true;
    std::uint8_t style = 0;  // Flyer / LedgeDecor / Walker material
    // Spring-hung decor and walkers: tilt (rad) and its rate, driven by the window's acceleration; pop-in scale.
    double tilt = 0.0, tiltV = 0.0;
    double appear = 1.0;     // [0, 1] scale-in (spring) when placed, scale-out before it moves
};

struct MotionOutline {
    EffectId owner = EffectId::E33_WindowTrail;
    Rect rect;
    int zOrder = 0;
    float dpiScale = 1.0f;
    double opacity = 0.5;
    double radiusDip = 8.0;
    double strokeDip = 2.0;
    std::uint32_t colorRgb = 0x38BDF8;
    double age = 0.0, lifetime = 0.35;
};

struct RingRipple {
    EffectId owner = EffectId::E43_ClickRipple;
    double x = 0.0, y = 0.0;
    double startRadius = 6.0, endRadius = 48.0;
    double opacity = 0.7;
    std::uint32_t colorRgb = 0x38BDF8;
    double age = 0.0, lifetime = 0.45;
};

struct CursorTrailNode {
    double x = 0.0, y = 0.0;
    double age = 0.0, lifetime = 0.32;
};

struct AmbientOverlayState {
    double summerWarmth = 0.0;
    double summerPhase = 0.0;
    double fogOpacity = 0.0;
    double fogPhase = 0.0;
    double stormGlow = 0.0;       // Always 0 unless E10 flashOptIn && !reduceMotion
    double rainbowOpacity = 0.0;
    double auroraOpacity = 0.0;
    double auroraPhase = 0.0;
    double underwaterOpacity = 0.0;
    double tetGlow = 0.0;
    double moonGlow = 0.0;
    double workspaceVeil = 0.0;
    int workspaceDir = 0;
    bool spotlightActive = false;
    double spotlightRadiusDip = 140.0;
    double spotlightDim = 0.35;
    double cursorX = 0.0, cursorY = 0.0;
    bool cursorValid = false;
    // Event themes (E48, E52, E53, E54, E55, E56, E57): opacities eased toward their layer's setting.
    double themeWater = 0.0;                              // calm water strip at the bottom (E48, E52 dragon boat)
    double backdrop[int(BackdropStyle::Count)] = {};      // E53 per style
    double atmosphere[int(AtmosphereStyle::Count)] = {};  // E54 per style, never above 0.15
    std::uint32_t atmosphereTint = 0x7C3AED;
    double glitch = 0.0;                                  // E54 Glitch, a short slice now and then (opt-in)
    double glitchSeed = 0.0;
    double quantum = 0.0;                                 // E56 link opacity
    double musicLevel = 0.0;                              // E57 smoothed output level [0, 1]
    double musicGlow = 0.0;
};

// E55: what the banner says, eased in and out. Text is UTF-8; the renderer caches its glyphs.
struct BannerState {
    std::string text;               // greeting, or the caption over a countdown
    long long remainingSec = -1;    // >= 0: a countdown is shown
    double alpha = 0.0;             // eased visibility
    double rise = 0.0;              // [0, 1] slide-in progress (eased)
    bool countdown = false;
};

// A Decorate-mode sticker placed by the user (decor.json), in physical px, ready to draw.
struct PlacedSticker {
    SpriteKind sprite = SpriteKind::GiftBox;
    std::uint8_t variant = 0;
    std::string customAsset;  // managed texture id, drawn instead of the sprite when set
    int monitorIndex = 0;
    double x = 0.0, y = 0.0, size = 0.0, angleRad = 0.0;
    bool flipX = false;
    double appear = 1.0;      // pop-in scale (spring, may overshoot a little)
};

struct EphemeralCursorInput {
    double x = 0.0, y = 0.0;
    bool valid = false;
    bool clickedLeft = false;
    bool clickedRight = false;
};

// Immutable render packet consumed by EffectsRenderer on each frame (ARC-03, ARC-04).
struct RenderPacket {
    WindowLayering layering = WindowLayering::OverWindows;
    std::uint64_t snapshotRevision = 0;
    double simTimeSec = 0.0;
    SceneSnapshot scene;
    std::vector<Rect> excludedRegions;
    std::vector<Particle> particles;
    std::vector<SnowBankState> snowBanks;
    std::vector<DiscreteDeposit> discreteDeposits;
    std::vector<WaterDropletState> waterDroplets;
    std::vector<SnowballState> snowballs;
    std::vector<GroundWaterState> groundWater;
    std::vector<WaterRipple> waterRipples;
    std::vector<FrostSurfaceState> frostSurfaces;
    std::vector<DesktopEntity> entities;
    std::vector<MotionOutline> motionOutlines;
    std::vector<RingRipple> ripples;
    std::vector<CursorTrailNode> cursorTrail;
    AmbientOverlayState ambient;
    BannerState banner;
    std::vector<PlacedSticker> stickers;  // filled by the manager, not the simulation
};

// The window rectangles effects must stay out of for a layering mode (empty for OverWindows): every shown window,
// taskbar included, for BehindWindows; only the focused app window for BehindFocused.
std::vector<Rect> layeringHoles(const SceneSnapshot& snap, WindowLayering mode);

// `area` minus the union of `holes`, as disjoint rectangles (horizontal bands, merged down where they repeat).
std::vector<Rect> visibleRegionRects(const Rect& area, const std::vector<Rect>& holes);

// Refreshes each frame stays on a monitor so the display itself keeps the beat (Present's sync interval), or 0 when
// no whole number fits: the rate would go over the cap by more than 5 %, need more than DXGI's 4, or sit between two
// (144 Hz at 60 FPS). A monitor slower than the cap shows every refresh.
// Loose material on a ledge that moves with its window, in the window's frame: inertia pushes it by -windowAx. It
// stays put while that push is within static friction (muS * normal), then slides with kinetic friction until it
// rests on the ledge again. `normal` is the load pressing it down (its stickiness, less the window's downward
// acceleration). Returns the new velocity relative to the ledge.
inline double slideOnLedge(double relV, double windowAx, double normal, double muS, double muK, double h) {
    const double push = -windowAx;
    const double grip = muS * std::max(0.0, normal);
    if (relV == 0.0) {
        if (std::abs(push) <= grip) return 0.0;
        return (push - std::copysign(muK * std::max(0.0, normal), push)) * h;
    }
    const double v = relV + (push - std::copysign(muK * std::max(0.0, normal), relV)) * h;
    if ((v > 0.0) != (relV > 0.0) && std::abs(push) <= grip) return 0.0;  // friction brought it to rest
    return v;
}

inline int pacedSyncInterval(double refreshHz, int fpsCap) {
    if (refreshHz <= 1.0 || fpsCap <= 0) return 0;
    const double ratio = refreshHz / fpsCap;
    if (ratio < 1.05) return 1;
    const long n = std::lround(ratio);
    return (n <= 4 && std::abs(ratio - double(n)) < 0.05) ? int(n) : 0;
}

// Adaptive quality manager with hysteresis (PERF-02).
class PerformancePolicy {
public:
    void configure(QualityLevel userQuality, int userFpsCap, bool batterySaver);
    void recordFrameCostMs(double totalMs);
    QualityLevel effectiveQuality() const { return effective_; }
    int effectiveFpsCap() const { return fpsCap_; }
    double spawnScale() const;
    int globalParticleCap() const;

private:
    QualityLevel userQuality_ = QualityLevel::Balanced;
    QualityLevel effective_ = QualityLevel::Balanced;
    int userFpsCap_ = 60;
    int fpsCap_ = 60;
    bool batterySaver_ = false;
    int highPressureFrames_ = 0;
    int lowPressureFrames_ = 0;
};

class EffectsSimulation {
public:
    static constexpr double kFixedDt = 1.0 / 60.0;
    static constexpr double kMaxElapsedInput = 0.100;
    static constexpr int kMaxStepsPerTick = 4;

    explicit EffectsSimulation(std::uint32_t seed = 0x5EED1234u);

    void resetAll();
    void clearRuntimeDeposits();
    void resetClock() { accumulator_ = 0.0; }

    void setEffectiveLayers(const std::vector<EffectLayerConfig>& layers, bool reduceMotion, bool allowPoc);
    void triggerCelebrationBurst(EffectId id = EffectId::E29_NewYear, const SceneSnapshot* snap = nullptr);
    void notifyDesktopSwitch(int direction);
    // E55 text from the rule engine: greeting text and, for a countdown, the seconds left (-1 = none).
    void setBanner(const std::string& text, long long remainingSec);
    // E57: the system output peak level [0, 1], sampled by the manager only while E57 is on.
    void setAudioLevel(double level) { audioLevel_ = std::clamp(level, 0.0, 1.0); }
    bool wantsAudioLevel() const;
    // Fireworks opened on a monitor during the last second (E46, at most 3).
    int fireworkBurstsLastSecond(int monitorIndex) const;

    // Advances fixed-step simulation by `elapsedSec` (monotonic delta, clamped to kMaxElapsedInput).
    // Returns number of fixed steps executed.
    int update(double elapsedSec, const SceneSnapshot& snap, const EphemeralCursorInput& cursor, const PerformancePolicy& perf);

    // Builds an immutable render packet snapshot for the GPU renderer.
    RenderPacket buildRenderPacket(const SceneSnapshot& snap) const;

    // Aggregate counters (M-06: strictly aggregate, never raw user/window data).
    int activeParticleCount() const { return activeParticleCount_; }
    int perchedOnCursorCount() const;
    int activeDepositCount() const;
    int activeEntityCount() const;
    int snowBinCount() const;
    std::uint64_t droppedSpawns() const { return droppedSpawns_; }
    std::uint64_t shedDeposits() const { return shedDeposits_; }
    double simTime() const { return simTime_; }

    // Exposed for deterministic unit testing of collision scene and surface states.
    const CollisionScene& collision() const { return collision_; }
    const std::vector<SnowBankState>& snowBanks() const { return snowBanks_; }
    const std::vector<DiscreteDeposit>& discreteDeposits() const { return discreteDeposits_; }
    const std::vector<WaterDropletState>& waterDroplets() const { return waterDroplets_; }
    const std::vector<SnowballState>& snowballs() const { return snowballs_; }
    const std::vector<GroundWaterState>& groundWater() const { return groundWater_; }
    const std::vector<WaterRipple>& waterRipples() const { return waterRipples_; }
    const std::vector<Particle>& particlePool() const { return particles_; }

private:
    struct PrevWinState {
        Rect bounds;
        int monitorIndex = 0;
        float dpiScale = 1.0f;
        bool minimized = false;
        bool focused = false;
        std::uint64_t lastSeenRev = 0;
    };

    double rand01();
    double randRange(double lo, double hi);
    bool layerActive(EffectId id, const EffectLayerConfig** out = nullptr) const;
    Particle* allocParticle(int globalCap);
    // Turns `mass` of snow at a spot of a bank into a few falling clumps moving at (vx, vy); returns the mass taken.
    float shedSnowMass(const SnowBankState& b, double x0, double x1, double yTop, float mass, double vx, double vy,
                       int globalCap, int& budget);
    void shedDiscrete(const DiscreteDeposit& d, double x, double y, double vx, double vy, bool fling, int globalCap);

    void syncSceneChanges(const SceneSnapshot& snap);
    void stepFixed(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor, const PerformancePolicy& perf);
    void spawnLayerParticles(const EffectLayerConfig& layer, double h, const SceneSnapshot& snap, const PerformancePolicy& perf, int& burstBudget);
    void depositSnow(const ExposedSegment& seg, double hitX, double massAmt, double maxDepthDip);
    void depositDiscrete(const ExposedSegment& seg, double hitX, const Particle& p);
    void depositWaterDroplet(const ExposedSegment& seg, double hitX, double dpiScale);
    void splashIntoWater(int monitorIndex, double x, double dpiScale);
    SnowballState* spawnSnowball(const SnowBankState& bank, double localX, double radius);
    void updateSurfaces(double h, const SceneSnapshot& snap, const PerformancePolicy& perf, const EphemeralCursorInput& cursor);
    void updateSnowballs(double h, const SceneSnapshot& snap, const PerformancePolicy& perf, const EphemeralCursorInput& cursor);
    void updateGroundWater(double h, const SceneSnapshot& snap);
    void updateEntities(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor);
    void updateAmbientAndMotion(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor);
    void spawnDissolveBurst(const Rect& bounds, int monitorIndex, float dpiScale, const EffectParams& p);
    // Event themes (effects_simulation_themes.cpp).
    void spawnThemeParticles(const EffectLayerConfig& layer, double h, const SceneSnapshot& snap,
                             const PerformancePolicy& perf, int& burstBudget);
    // Material for themed sprites: gravity, drag, turbulence, top speed and side flutter. False for other sprites.
    bool themedMaterial(const Particle& p, const EffectParams& pr, double d, double& grav, double& drag,
                        double& turbAmp, double& maxSpeed, double& flutterX) const;
    // Rockets that open, lanterns that bob on the water, quantum points: true when the particle was handled here.
    bool stepThemedParticle(Particle& p, double h, const SceneSnapshot& snap, const PerformancePolicy& perf);
    void burstFirework(const Particle& rocket, int style, const PerformancePolicy& perf);
    void updateThemeEntities(double h, const SceneSnapshot& snap, const EphemeralCursorInput& cursor);
    void updateThemeAmbient(double h, const SceneSnapshot& snap);

    std::uint32_t rng_ = 0x5EED1234u;
    double accumulator_ = 0.0;
    double simTime_ = 0.0;
    bool reduceMotion_ = false;
    bool allowPoc_ = false;

    std::vector<EffectLayerConfig> layers_;
    std::map<int, double> spawnAccum_;  // per effect and style
    CollisionScene collision_;
    std::uint64_t lastSceneRev_ = 0;
    std::uint64_t lastDesktopToken_ = 0;

    std::vector<Particle> particles_;
    int activeParticleCount_ = 0;
    std::vector<SnowBankState> snowBanks_;
    std::vector<DiscreteDeposit> discreteDeposits_;
    std::vector<WaterDropletState> waterDroplets_;
    std::vector<SnowballState> snowballs_;
    std::vector<GroundWaterState> groundWater_;
    std::vector<WaterRipple> waterRipples_;
    std::uint32_t nextSnowballId_ = 1;
    // Pointer motion between steps, for sweeping leaves and snow (ephemeral, never stored, M-06).
    double cursorPrevX_ = 0.0, cursorPrevY_ = 0.0, cursorVx_ = 0.0, cursorVy_ = 0.0, cursorStillSec_ = 0.0;
    bool cursorPrevValid_ = false;
    std::vector<FrostSurfaceState> frostSurfaces_;
    std::vector<DesktopEntity> entities_;
    std::vector<MotionOutline> motionOutlines_;
    std::vector<RingRipple> ripples_;
    std::vector<CursorTrailNode> cursorTrail_;
    AmbientOverlayState ambient_;

    std::map<SurfaceId, PrevWinState> prevWindows_;
    std::uint32_t nextEntityId_ = 1;
    double lastClickRippleTime_ = -10.0;
    double lastStormFlashTime_ = -10.0;
    double lastBurstTime_ = -10.0;
    std::uint64_t droppedSpawns_ = 0;
    std::uint64_t shedDeposits_ = 0;
    int allocHint_ = 0;  // where the last free particle slot was found
    // Event themes.
    std::string bannerText_;
    long long bannerRemaining_ = -1;
    double bannerShownFor_ = 0.0;     // seconds the current greeting has been on screen
    BannerState banner_;
    double audioLevel_ = 0.0;
    std::vector<std::pair<int, double>> fireworkBursts_;  // (monitor, sim time) of the last second's bursts
    double nextGlitchAt_ = 0.0;
};

}  // namespace mc::effects
