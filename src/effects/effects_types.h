#pragma once
// Pure Velora Effects domain model, 45-effect catalog, configuration schema, and validation.
// Free of <windows.h> so it compiles into mc_core and is exhaustively unit-tested.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mc::effects {

// Hard engine-wide safety ceilings (PAR-04, SUR-01, STD-02, M-08, M-12).
// User presets and imports can NEVER raise these ceilings.
inline constexpr std::size_t kMaxPresetJsonBytes = 256 * 1024;
inline constexpr int kMaxPresetJsonDepth = 16;
inline constexpr std::size_t kMaxPresetLayers = 8;
// Themes on at once by hand, and the layers the overlay draws when several themes stack.
inline constexpr std::size_t kMaxManualThemes = 4;
inline constexpr std::size_t kMaxEffectiveLayers = 16;
inline constexpr std::size_t kMaxStringLen = 256;
inline constexpr std::size_t kMaxRules = 32;
inline constexpr std::size_t kMaxUserPresets = 64;
inline constexpr std::size_t kMaxExcludedApps = 128;

inline constexpr int kHardMaxParticlesGlobal = 4096;
inline constexpr int kHardMaxParticlesPerMonitor = 2048;
inline constexpr int kHardMaxBurstPerStep = 128;
inline constexpr int kHardMaxDepositsGlobal = 8192;
inline constexpr int kHardMaxSnowBinsPerSegment = 256;
inline constexpr int kHardMaxDiscreteDepositsPerSurface = 512;
inline constexpr int kHardMaxEntitiesGlobal = 48;
inline constexpr double kHardMaxSnowDepthDip = 32.0;
inline constexpr int kHardMaxSnowballsGlobal = 24;
inline constexpr int kHardMaxWaterRipplesGlobal = 96;

// 2: style/shootingRatio params, themes, personal events (v1 files still load; the first v2 save keeps a v1 backup).
inline constexpr int kEffectsSchemaVersion = 2;
inline constexpr std::size_t kMaxPersonalEvents = 32;
inline constexpr std::size_t kMaxPersonalLabelBytes = 64;
inline constexpr std::size_t kMaxThemeOverrides = 128;

// Frame caps the user can pick. Each matches a common refresh rate, so the display paces it where the monitor allows.
inline constexpr bool isSupportedFpsCap(int fps) {
    return fps == 30 || fps == 60 || fps == 120 || fps == 144 || fps == 180 || fps == 240;
}

enum class EffectId : std::uint8_t {
    // Seasonal (E01-E06)
    E01_WinterSnow = 1,
    E02_GoldenMai = 2,
    E03_PeachBlossom = 3,
    E04_Sakura = 4,
    E05_SummerBreeze = 5,
    E06_AutumnLeaves = 6,
    // Weather (E07-E12)
    E07_Rain = 7,
    E08_Frost = 8,
    E09_Fog = 9,
    E10_Thunderstorm = 10,
    E11_Hail = 11,
    E12_Rainbow = 12,
    // Ambient (E13-E20)
    E13_Fireflies = 13,
    E14_Stardust = 14,
    E15_Aurora = 15,
    E16_Embers = 16,
    E17_Bubbles = 17,
    E18_Underwater = 18,
    E19_MagicDust = 19,
    E20_DigitalRain = 20,
    // Living Desktop (E21-E25)
    E21_DesktopPets = 21,
    E22_LivingNature = 22,
    E23_BloomingMai = 23,
    E24_Butterflies = 24,
    E25_MiniatureWorld = 25,
    // Festive (E26-E32)
    E26_VietnameseTet = 26,
    E27_MidAutumn = 27,
    E28_Christmas = 28,
    E29_NewYear = 29,
    E30_Halloween = 30,
    E31_ValentinesDay = 31,
    E32_Birthday = 32,
    // Window Motion (E33-E41; E38-E41 are geometry-only POC proxies)
    E33_WindowTrail = 33,
    E34_FocusGlow = 34,
    E35_WindowRipple = 35,
    E36_ParticleDissolve = 36,
    E37_MagneticSnap = 37,
    E38_ElasticWindow = 38,
    E39_SpringAnimation = 39,
    E40_SmoothResize = 40,
    E41_WorkspaceTransition = 41,
    // Cursor (E42-E45)
    E42_CursorTrail = 42,
    E43_ClickRipple = 43,
    E44_ParticleAttraction = 44,
    E45_CursorSpotlight = 45,
    // Event Themes building blocks (E46-E56, docs/docs-effects/26-EVENT-THEMES.md). `EffectParams::style` picks the
    // material set; every style has its own sprites and motion profile.
    E46_Fireworks = 46,
    E47_SkyLanterns = 47,
    E48_WaterLanterns = 48,
    E49_ThemedDrift = 49,
    E50_Flyers = 50,
    E51_LedgeDecor = 51,
    E52_Walkers = 52,
    E53_SkyBackdrop = 53,
    E54_ScreenAtmosphere = 54,
    E55_TextBanner = 55,
    E56_QuantumLinks = 56,
    E57_MusicPulse = 57,
};

inline constexpr std::size_t kEffectCount = 57;

// Styles of the E46-E57 building blocks (and of E20). The value is stored in EffectParams::style.
enum class FireworkStyle : std::uint8_t { Classic, Gold, Peony, Count };
enum class SkyLanternStyle : std::uint8_t { Paper, Star, Count };
enum class WaterLanternStyle : std::uint8_t { Lotus, Candle, Count };
enum class DriftStyle : std::uint8_t {
    LuckyEnvelope, LotusPetal, BambooLeaf, Clover, GoldCoin, GoldStar, WhiteFeather, TulipPetal, MarigoldPetal,
    Candy, PaperLetter, CrystalHeart, GlowSpore, WhiteChocolate, GraduationCap, PixelCoin, Count
};
enum class FlyerStyle : std::uint8_t {
    Dove, PaperPlane, Bat, Ghost, LacBird, ReindeerSleigh, GoldenCarp, Jellyfish, SkyWhale, Count
};
enum class DecorStyle : std::uint8_t {
    VietnamFlag, WishStrips, DiyaLamp, Candle, MarigoldGarland, EasterEgg, Sprout, CrystalCluster, Pumpkin, Count
};
enum class WalkerStyle : std::uint8_t { Rabbit, PixelCritter, DragonBoat, Count };
enum class BackdropStyle : std::uint8_t {
    FullMoon, BloodMoon, SolarEclipse, MilkyWay, SolarSystem, BlackHole, BronzeDrum, AncientClouds, GoldenHour, Halo,
    Count
};
enum class AtmosphereStyle : std::uint8_t {
    TintMist, Scanlines, NeonEdges, PrideRibbon, DataWaves, OceanShimmer, Glitch, Count
};
enum class BannerStyle : std::uint8_t { Countdown, Greeting, Count };
enum class DigitalRainStyle : std::uint8_t { Classic, Terminal, Count };
enum class RainStyle : std::uint8_t { Classic, LiquidGlass, Count };  // E07: LiquidGlass = beads on glass, no streaks

// Number of styles an effect offers (1 for effects without a style choice).
int styleCountOf(EffectId id);

enum class EffectCategory : std::uint8_t {
    Seasonal,
    Weather,
    Ambient,
    LivingDesktop,
    Festive,
    WindowMotion,
    Cursor,
};

enum class EffectPriority : std::uint8_t { P0, P1, P2, P3, POC };

enum EffectCaps : std::uint32_t {
    CapNone = 0,
    CapParticles = 1u << 0,
    CapCollision = 1u << 1,
    CapAccumulation = 1u << 2,
    CapMelt = 1u << 3,
    CapWind = 1u << 4,
    CapCursor = 1u << 5,
    CapLighting = 1u << 6,
    CapEntities = 1u << 7,
    CapWindowMotion = 1u << 8,
    CapBurst = 1u << 9,
    CapFlashesOptIn = 1u << 10,
    CapPocProxy = 1u << 11,
};

struct EffectParams {
    double density = 0.45;           // [0.0, 1.0] (0 => zero new spawns)
    double size = 0.50;              // [0.1, 2.0] normalized particle/entity scale
    double speed = 0.50;             // [0.1, 2.0] normalized fall/motion speed
    double windStrength = 0.25;      // [0.0, 1.0]
    double windDirection = 0.15;     // [-1.0, 1.0] (-1 left, +1 right)
    double gravity = 0.50;           // [0.0, 2.0]
    double opacity = 0.80;           // [0.05, 1.0]
    double glow = 0.25;              // [0.0, 1.0] brightness/glow intensity
    double maxDepthDip = 12.0;       // [2.0, 32.0] max snow/accumulation depth in DIPs
    double meltRate = 0.15;          // [0.0, 1.0] melting / fade rate
    double adhesion = 0.65;          // [0.0, 1.0] deposit stickiness on slow vs fast moves
    double petalRatio = 0.55;        // [0.0, 1.0] whole blossom vs loose petal / mai vs dao mix
    double cursorRadiusDip = 120.0;  // [24.0, 320.0]
    double cursorStrength = 0.50;    // [-1.0, 1.0] negative = repel, positive = attract
    std::uint32_t tintRgb = 0;       // 0 = natural material palette, else 0xRRGGBB
    bool collision = true;
    bool accumulation = true;
    bool taskbarAccumulation = true;
    bool cursorInteraction = true;
    bool flashOptIn = false;         // E10 thunderstorm lightning flashes: OFF by default (M-11)
    std::uint8_t style = 0;          // [0, styleCountOf(effect)) material set of E20 and E46-E57
    double shootingRatio = 0.04;     // [0.0, 0.5] share of shooting stars in E14 Stardust
    std::string customTextureId;     // Managed content ID only (never raw filesystem path)

    bool operator==(const EffectParams&) const = default;
};

struct EffectDescriptor {
    EffectId id = EffectId::E01_WinterSnow;
    const char* code = "E01";
    const char* name = "";
    const char* displayName = "";
    const char* description = "";
    EffectCategory category = EffectCategory::Seasonal;
    EffectPriority priority = EffectPriority::P0;
    std::uint32_t caps = CapNone;
    EffectParams defaults{};
};

const std::vector<EffectDescriptor>& effectCatalog();
const EffectDescriptor& descriptorOf(EffectId id);
std::optional<EffectId> parseEffectId(std::string_view code);
const char* effectCode(EffectId id);
const char* categoryName(EffectCategory c);

enum class QualityLevel : std::uint8_t { Auto, High, Balanced, Low };
enum class MonitorScope : std::uint8_t { All, PrimaryOnly, Selected };

struct EffectLayerConfig {
    EffectId effectId = EffectId::E01_WinterSnow;
    bool enabled = true;
    EffectParams params{};
    bool operator==(const EffectLayerConfig&) const = default;
};

struct EffectsPreset {
    int schemaVersion = kEffectsSchemaVersion;
    std::string id;
    std::string name;
    bool builtIn = false;
    std::vector<EffectLayerConfig> layers;
    int fpsLimit = 60;  // isSupportedFpsCap
    QualityLevel quality = QualityLevel::Balanced;
    bool operator==(const EffectsPreset&) const = default;
};

// Dynamic Effects declarative rule (16-DYNAMIC-EFFECTS.md, DYN-01..03).
enum class RuleTrigger : std::uint8_t {
    TimeMorning,       // 06:00-11:59 -> E05
    TimeEvening,       // 18:00-22:59 -> E13
    TimeMidnight,      // 23:00-04:59 -> E14
    SeasonDecember,    // Dec -> E01
    FestivalChristmas, // Dec 24-26 -> E28
    FestivalTet,       // Vietnamese Lunar New Year (local table / custom date) -> E26
    FestivalMidAutumn, // Vietnamese Mid-Autumn (15th of 8th lunar month) -> E27
    FestivalHalloween, // Oct 29-31 -> E30
    FestivalValentine, // Feb 14 -> E31
    FestivalNewYear,   // Jan 1 -> E29
    UserBirthday,      // User-defined local MM-DD -> E32
    WeatherRain,       // Opt-in live weather reports rain -> E07
    WeatherSnow,       // Opt-in live weather reports snow -> E01
    ExplicitTaskDone,  // Explicit user action / button -> finite E29 burst
};

struct DynamicRule {
    std::string id;
    std::string name;
    bool enabled = true;
    int priority = 50;  // higher wins; ties broken by stable id
    RuleTrigger trigger = RuleTrigger::TimeEvening;
    EffectId actionEffect = EffectId::E13_Fireflies;
    int cooldownSeconds = 60;
    bool operator==(const DynamicRule&) const = default;
};

struct WeatherConfig {
    bool enabled = false;           // Strictly OFF by default (M-18, DYN-03)
    std::string city = "";          // Coarse user-selected region/city
    double latitude = 0.0;          // Coarse lat/lon (optional user input or geocoded once)
    double longitude = 0.0;
    int refreshMinutes = 30;        // Bounded [15, 180]
    bool operator==(const WeatherConfig&) const = default;
};

// A date the user cares about (26-EVENT-THEMES.md, personal events). Stored only in the local effects.json; the
// label is never logged or sent anywhere.
enum class PersonalEventKind : std::uint8_t { Birthday, Anniversary, Graduation, Countdown, Surprise };

struct PersonalEvent {
    std::string id;
    PersonalEventKind kind = PersonalEventKind::Birthday;
    int month = 1, day = 1;
    int year = 0;              // 0 = every year
    int hour = 0, minute = 0;  // Countdown only: the moment it counts down to
    std::string themeId;       // empty = the kind's own theme
    std::string label;         // <= kMaxPersonalLabelBytes UTF-8 bytes
    bool enabled = true;
    bool operator==(const PersonalEvent&) const = default;
};

struct ThemeAutoOverride {
    std::string themeId;
    bool autoOn = true;
    bool operator==(const ThemeAutoOverride&) const = default;
};

// Where effects draw relative to app windows: over everything (default), behind every window, or behind only the
// window in focus (the one being worked in stays clear; the rest of the desktop keeps its weather).
enum class WindowLayering : std::uint8_t { OverWindows, BehindWindows, BehindFocused };

struct EffectsConfig {
    int schemaVersion = kEffectsSchemaVersion;
    bool masterEnabled = false;     // Off by default for existing users (M-08, UX-02)
    int fpsLimit = 60;              // isSupportedFpsCap
    QualityLevel quality = QualityLevel::Balanced;
    MonitorScope monitorScope = MonitorScope::All;
    std::vector<std::string> selectedMonitors;  // Device names (e.g. "\\\\.\\DISPLAY2")
    std::vector<std::string> excludedApps;      // Lowercase exe names (e.g. "vlc.exe")
    bool pauseOnFullscreen = true;
    bool pauseOnBatterySaver = true;
    bool respectReduceMotion = true;
    bool quietMode = false;
    bool allowPocEffects = false;   // E38-E41 opt-in switch
    WindowLayering windowLayering = WindowLayering::OverWindows;

    // Active composition layers (up to kMaxPresetLayers)
    std::string activePresetId = "builtin-winter-snow";
    std::vector<EffectLayerConfig> layers;

    // Independent Motion & Cursor quick-toggle layers (DYN-02)
    std::vector<EffectLayerConfig> motionLayers;
    std::vector<EffectLayerConfig> cursorLayers;

    // Dynamic Effects automation
    bool automationEnabled = false;
    bool manualOverride = false;
    int birthdayMonth = 0;          // 0 = unset, 1..12
    int birthdayDay = 0;            // 1..31
    std::vector<DynamicRule> rules;
    WeatherConfig weather;

    // Event themes: themes picked by hand (oldest first, <= kMaxManualThemes), per-theme calendar switch overrides, personal dates.
    std::vector<std::string> manualThemeIds;
    std::vector<ThemeAutoOverride> themeAuto;
    std::vector<PersonalEvent> personalEvents;
    std::string firstRunDate;       // "YYYY-MM-DD", written once on the first run with schema 2
    int bedtimeHour = -1;           // -1 off, else 0..23: the Midnight theme from this hour until 05:00
    bool morningGreeting = false;   // "Good morning" banner the first time the screen is unlocked after 05:00

    // User-authored presets (Effect Studio)
    std::vector<EffectsPreset> userPresets;

    bool operator==(const EffectsConfig&) const = default;
};

// Independent suspension reasons (DYN-02, MC-02). Multiple bits may be set concurrently.
enum SuppressionBits : std::uint32_t {
    SuppressNone = 0,
    SuppressMasterOff = 1u << 0,
    SuppressOverviewOpen = 1u << 1,
    SuppressSessionLocked = 1u << 2,
    SuppressDesktopUnknown = 1u << 3,
    SuppressFullscreen = 1u << 4,
    SuppressBatterySaver = 1u << 5,
    SuppressQuietMode = 1u << 6,
    SuppressDeviceFault = 1u << 7,
    SuppressNoMonitors = 1u << 8,
};

enum class LifecycleState : std::uint8_t {
    Disabled,
    Starting,
    Running,
    Suspended,
    Stopping,
    Faulted,
};

struct RuntimeMetrics {
    LifecycleState state = LifecycleState::Disabled;
    std::uint32_t suppressionMask = SuppressMasterOff;
    QualityLevel effectiveQuality = QualityLevel::Balanced;
    int effectiveFpsCap = 60;
    int activeParticles = 0;
    int activeDeposits = 0;
    int activeEntities = 0;
    int snowBinCount = 0;
    std::uint64_t droppedSpawns = 0;
    std::uint64_t shedDeposits = 0;
    double lastSimMs = 0.0;
    double lastRenderMs = 0.0;
    double measuredFps = 0.0;
    std::string activeSummary;
    std::string lastError;
};

// Built-in defaults & catalog helpers
std::vector<EffectsPreset> builtInPresets();
std::vector<DynamicRule> defaultDynamicRules();
EffectsConfig defaultEffectsConfig();

// Clamp / validate parameters against engine hard ceilings.
void clampParams(EffectParams& p);
std::vector<std::string> validatePreset(const EffectsPreset& preset);
std::vector<std::string> validateConfig(const EffectsConfig& cfg);

// Strict JSON parsing & serialization (enforces kMaxPresetJsonBytes & kMaxPresetJsonDepth).
std::vector<std::string> parseEffectsConfigJson(std::string_view jsonText, EffectsConfig& out);
std::string serializeEffectsConfigJson(const EffectsConfig& cfg);

std::vector<std::string> parsePresetJson(std::string_view jsonText, EffectsPreset& out);
std::string serializePresetJson(const EffectsPreset& preset);

// Safe managed texture ID validator (rejects path traversal, slashes, absolute paths).
bool isSafeManagedAssetId(std::string_view id);

// Cuts UTF-8 text to at most maxBytes without splitting a character; drops control characters.
std::string clampUtf8(std::string_view text, std::size_t maxBytes);

// Valid month/day pair (29 Feb allowed: it shows on 28 Feb in other years).
bool isValidMonthDay(int month, int day);

}  // namespace mc::effects
